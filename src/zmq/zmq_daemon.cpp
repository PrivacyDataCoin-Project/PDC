// Copyright (c) 2026 PrivacyDataCoin Project
//
// Optional ZeroMQ support. The request/reply and PUB topic layout follows the
// daemon interfaces of the Monero and Zano projects; the implementation is PDC's.
// Distributed under the MIT/X11 software license, see the accompanying
// file LICENSE or http://www.opensource.org/licenses/mit-license.php.

#include "include_base_utils.h"
#include "zmq_daemon.h"
#include "zmq_server.h"
#include "common/command_line.h"
#include "currency_core/currency_core.h"
#include "rpc/core_rpc_server.h"

#include <boost/asio/ip/address.hpp>
#include <algorithm>
#include <stdexcept>

namespace currency
{
  namespace
  {
    const command_line::arg_descriptor<bool> arg_no_zmq("no-zmq", "Disable both ZMQ interfaces");
    const command_line::arg_descriptor<std::string> arg_bind_ip("zmq-rpc-bind-ip", "ZMQ RPC IP literal", "127.0.0.1");
    const command_line::arg_descriptor<uint16_t> arg_bind_port("zmq-rpc-bind-port", "Enable ZMQ RPC on this port (0 disables RPC)", 0);
    const command_line::arg_descriptor<std::vector<std::string>> arg_pub("zmq-pub", "Publish events at this ZMQ endpoint (repeatable)");
    const command_line::arg_descriptor<bool> arg_pub_full("zmq-pub-full", "Also publish json-full-* topics (hex blobs / miner_data). Default: minimal topics only");
    const command_line::arg_descriptor<bool> arg_external("confirm-zmq-rpc-external-bind", "Confirm unauthenticated external ZMQ RPC access");
    const command_line::arg_descriptor<bool> arg_restricted("restricted-zmq-rpc", "Only allow read-only ZMQ RPC methods");

    std::string hash_hex(const crypto::hash& hash)
    {
      return epee::string_tools::pod_to_hex(hash);
    }

    template<typename T>
    std::string full_record(const T& object, const crypto::hash& id)
    {
      std::string blob;
      if (!t_serializable_object_to_blob(object, blob))
        throw std::runtime_error("PDC object serialization failed");
      return "{\"id\":\"" + hash_hex(id) + "\",\"blob\":\"" +
        epee::string_tools::buff_to_hex_nodelimer(blob) + "\"}";
    }

    // Upper bound for queue accounting only. Hex wire is ~2x the binary blob.
    size_t estimate_transaction_bytes(const transaction& tx)
    {
      return 256
        + tx.vin.size() * 128
        + tx.vout.size() * 160
        + tx.extra.size() * 64
        + tx.attachment.size() * 64
        + tx.signatures.size() * 96
        + tx.proofs.size() * 128;
    }

    size_t estimate_block_bytes(const block& bl)
    {
      return estimate_transaction_bytes(bl.miner_tx) + bl.tx_hashes.size() * sizeof(crypto::hash) + 64;
    }

    // Snapshots are copied under the caller's lock; every wire frame is built
    // once on the ZMQ thread. The application queue is FIFO, so a pool notify
    // that runs before a chain notify keeps Monero-style pool-then-chain order.
    struct chain_snapshot
    {
      std::vector<block> blocks;
      std::string pow_difficulty;
      std::string pos_difficulty;
      bool publish_full = false;
    };

    struct txpool_snapshot
    {
      transaction tx;
      crypto::hash id = null_hash;
      uint64_t blob_size = 0;
      uint64_t fee = 0;
      bool publish_full = false;
    };

    std::vector<std::string> chain_messages(const chain_snapshot& snap)
    {
      std::string ids;
      std::string full;
      for (const auto& block : snap.blocks)
      {
        if (!ids.empty())
          ids += ',';
        const auto id = get_block_hash(block);
        ids += '"' + hash_hex(id) + '"';
        if (snap.publish_full)
        {
          if (!full.empty())
            full += ',';
          full += full_record(block, id);
        }
      }
      const auto& first = snap.blocks.front();
      std::vector<std::string> out;
      out.push_back("json-minimal-chain_main:{\"first_height\":" + std::to_string(get_block_height(first)) +
        ",\"first_prev_id\":\"" + hash_hex(first.prev_id) + "\",\"ids\":[" + ids + "]}");
      if (snap.publish_full)
      {
        const auto& tip = snap.blocks.back();
        out.push_back("json-full-chain_main:[" + full + "]");
        out.push_back("json-full-miner_data:{\"height\":" + std::to_string(get_block_height(tip) + 1) +
          ",\"prev_id\":\"" + hash_hex(get_block_hash(tip)) +
          "\",\"pow_difficulty\":\"" + snap.pow_difficulty +
          "\",\"pos_difficulty\":\"" + snap.pos_difficulty + "\"}");
      }
      return out;
    }

    std::vector<std::string> txpool_messages(const txpool_snapshot& snap)
    {
      std::vector<std::string> out;
      out.push_back("json-minimal-txpool_add:[{\"id\":\"" + hash_hex(snap.id) +
        "\",\"blob_size\":" + std::to_string(snap.blob_size) +
        ",\"fee\":" + std::to_string(snap.fee) + "}]");
      if (snap.publish_full)
        out.push_back("json-full-txpool_add:[" + full_record(snap.tx, snap.id) + "]");
      return out;
    }

    void reject_ipv6_pub_endpoint(const std::string& endpoint)
    {
      const auto scheme = endpoint.find("://");
      if (scheme == std::string::npos)
        return;
      const std::string transport = endpoint.substr(0, scheme);
      if (transport != "tcp" && transport != "udp")
        return;
      const std::string rest = endpoint.substr(scheme + 3);
      if (rest.empty())
        return;

      // hostname:port and ipv4:port have one colon. Any other colon is IPv6
      // (bracketed or not), including fe80:: and ::1, which "://[" misses.
      bool ipv6 = static_cast<size_t>(std::count(rest.begin(), rest.end(), ':')) > 1;
      if (!ipv6 && rest.front() == '[')
      {
        const auto end = rest.find(']');
        std::string host = end == std::string::npos ? rest.substr(1) : rest.substr(1, end - 1);
        const auto zone = host.find('%');
        if (zone != std::string::npos)
          host.resize(zone);
        boost::system::error_code error;
        const auto address = boost::asio::ip::make_address(host, error);
        ipv6 = end == std::string::npos || error || address.is_v6() || host.find(':') != std::string::npos;
      }
      if (ipv6)
        throw std::invalid_argument("IPv6 is not supported in --zmq-pub; use an IPv4 or hostname TCP endpoint");
    }
  }

  void init_zmq_options(boost::program_options::options_description& desc)
  {
    command_line::add_arg(desc, arg_no_zmq);
    command_line::add_arg(desc, arg_bind_ip);
    command_line::add_arg(desc, arg_bind_port);
    command_line::add_arg(desc, arg_pub);
    command_line::add_arg(desc, arg_pub_full);
    command_line::add_arg(desc, arg_external);
    command_line::add_arg(desc, arg_restricted);
  }

  std::shared_ptr<zmq_server> start_zmq(const boost::program_options::variables_map& vm,
    core& cr, core_rpc_server& rpc, std::function<void()> fatal_error)
  {
    const auto port = command_line::get_arg(vm, arg_bind_port);
    const auto endpoints = command_line::get_arg(vm, arg_pub);
    if (command_line::get_arg(vm, arg_no_zmq))
    {
      if (port || !endpoints.empty())
        LOG_PRINT_L0("--no-zmq overrides --zmq-rpc-bind-port and --zmq-pub");
      return nullptr;
    }
    if (!port && endpoints.empty())
      return nullptr;

    std::string endpoint;
    bool external_rpc = false;
    if (port)
    {
      std::string ip = command_line::get_arg(vm, arg_bind_ip);
      if (ip.size() >= 2 && ip.front() == '[' && ip.back() == ']')
        ip = ip.substr(1, ip.size() - 2);
      if (ip.find(':') != std::string::npos)
        throw std::invalid_argument("IPv6 is not supported; use an IPv4 --zmq-rpc-bind-ip");
      boost::system::error_code error;
      auto address = boost::asio::ip::make_address(ip, error);
      if (error || !address.is_v4())
        throw std::invalid_argument("Invalid --zmq-rpc-bind-ip; expected an IPv4 literal");
      if (!address.is_loopback() && !command_line::get_arg(vm, arg_external))
        throw std::invalid_argument("External ZMQ RPC requires --confirm-zmq-rpc-external-bind; use a trusted network or SSH tunnel");
      external_rpc = !address.is_loopback();
      if (external_rpc)
        LOG_PRINT_L0("WARNING: ZMQ RPC has no encryption or authentication; do not expose it to untrusted clients");
      endpoint = "tcp://" + ip + ":" + std::to_string(port);
    }
    for (const auto& pub : endpoints)
    {
      if (pub.empty() || pub.find('\0') != std::string::npos)
        throw std::invalid_argument("Invalid --zmq-pub endpoint");
      reject_ipv6_pub_endpoint(pub);
      LOG_PRINT_L0("WARNING: ZMQ PUB exposes public chain/mempool events without encryption or authentication: " << pub);
    }

    bool restricted = command_line::get_arg(vm, arg_restricted);
    if (external_rpc)
    {
      if (!restricted)
        LOG_PRINT_L0("ZMQ RPC is bound outside loopback; restricted mode is forced and cannot be disabled");
      restricted = true;
    }
    const bool publish_full = command_line::get_arg(vm, arg_pub_full);
    auto report_error = [](const std::string& error) { LOG_ERROR(error); };
    auto server = std::make_shared<zmq_server>(
      [&rpc, restricted](const std::string& request) { return rpc.handle_zmq_request(request, restricted); },
      report_error, fatal_error);
    server->start(endpoint, endpoints);
    if (!server->rpc_endpoint().empty())
      LOG_PRINT_L0("ZMQ RPC listening at " << server->rpc_endpoint());
    for (const auto& pub : server->pub_endpoints())
      LOG_PRINT_L0("ZMQ PUB listening at " << pub);
    if (server->publishing())
    {
      LOG_PRINT_L0("ZMQ PUB topics: json-minimal-*" <<
        (publish_full ? " and json-full-* (--zmq-pub-full)" : " only (pass --zmq-pub-full for hex blobs)"));
    }

    if (server->publishing())
    {
      std::weak_ptr<zmq_server> weak = server;
      auto& chain = cr.get_blockchain_storage();
      // Pool notifies must remain able to enqueue before a later chain notify
      // on the same FIFO queue (Monero: txpool_add before chain_main).
      cr.get_tx_pool().set_txpool_notify([weak, report_error, publish_full](const transaction& tx, const crypto::hash& id, uint64_t size, uint64_t fee)
      {
        if (auto server = weak.lock())
        {
          try
          {
            txpool_snapshot snap;
            snap.id = id;
            snap.blob_size = size;
            snap.fee = fee;
            snap.publish_full = publish_full;
            size_t cost = 128 + sizeof(crypto::hash);
            if (publish_full)
            {
              snap.tx = tx;
              cost += estimate_transaction_bytes(tx) * 2;
            }
            server->publish_deferred(cost, [snap = std::move(snap)]() { return txpool_messages(snap); });
          }
          catch (const std::exception& error)
          {
            report_error(std::string("ZMQ transaction notification failed: ") + error.what());
          }
        }
      });
      chain.set_block_notify([weak, &chain, report_error, publish_full](const std::vector<block>& blocks)
      {
        if (blocks.empty())
          return;
        if (auto server = weak.lock())
        {
          try
          {
            // Snapshot under the caller lock. Frames are built once on the ZMQ
            // thread so initial sync does not hex-encode under the pool lock.
            chain_snapshot snap;
            snap.blocks = blocks;
            snap.publish_full = publish_full;
            size_t cost = 256 + blocks.size() * (sizeof(crypto::hash) + 32);
            if (publish_full)
            {
              snap.pow_difficulty = chain.get_cached_next_difficulty(false).convert_to<std::string>();
              snap.pos_difficulty = chain.get_cached_next_difficulty(true).convert_to<std::string>();
              for (const auto& block : blocks)
                cost += estimate_block_bytes(block) * 2 + 128;
            }
            server->publish_deferred(cost, [snap = std::move(snap)]() { return chain_messages(snap); });
          }
          catch (const std::exception& error)
          {
            report_error(std::string("ZMQ block notification failed: ") + error.what());
          }
        }
      });
    }
    return server;
  }
}
