#include "include_base_utils.h"
#include "gtest/gtest.h"
#include "rpc/core_rpc_server.h"
#include "zmq/zmq_daemon.h"
#include "zmq/zmq_server.h"
#include "common/db_backend_selector.h"
#include "rpc/zmq_wallet_rpc.h"
#include "wallet/wallet2.h"
#include "wallet/wallet_rpc_server.h"
#include "wallet/wallet_rpc_server_error_codes.h"

#include <zmq.h>
#include <picojson/picojson.h>
#include <future>
#include <boost/asio/ip/tcp.hpp>

namespace
{
  class failing_wallet_provider : public tools::i_wallet_provider
  {
  public:
    explicit failing_wallet_provider(const std::string& error_code) : m_error_code(error_code) {}

    std::shared_ptr<tools::wallet2> get_wallet() override
    {
      if (m_error_code.empty())
        throw tools::error::no_connection_to_daemon("test", "sendrawtransaction");
      throw tools::error::wallet_error("test", "Wallet transfer failed", m_error_code);
    }

  private:
    std::string m_error_code;
  };

  struct zmq_context_deleter
  {
    void operator()(void* context) const { zmq_ctx_term(context); }
  };
  struct zmq_socket_deleter
  {
    void operator()(void* socket) const { zmq_close(socket); }
  };

  std::string receive_frame(void* socket)
  {
    zmq_msg_t frame;
    if (zmq_msg_init(&frame) != 0)
      throw std::runtime_error(zmq_strerror(zmq_errno()));
    const int result = zmq_msg_recv(&frame, socket, 0);
    std::string value;
    if (result >= 0)
      value.assign(static_cast<const char*>(zmq_msg_data(&frame)), zmq_msg_size(&frame));
    zmq_msg_close(&frame);
    if (result < 0)
      throw std::runtime_error(zmq_strerror(zmq_errno()));
    return value;
  }

  std::string notification_blob(const std::string& json, const crypto::hash& expected_id)
  {
    picojson::value parsed;
    if (!picojson::parse(parsed, json).empty() || !parsed.is<picojson::array>() ||
        parsed.get<picojson::array>().size() != 1)
      throw std::runtime_error("Expected one full event record");
    const auto& record = parsed.get<picojson::array>().front();
    if (!record.is<picojson::object>() || !record.get("id").is<std::string>() ||
        !record.get("blob").is<std::string>())
      throw std::runtime_error("Expected full event id and blob strings");
    EXPECT_EQ(epee::string_tools::pod_to_hex(expected_id), record.get("id").get<std::string>());
    std::string blob;
    if (!epee::string_tools::parse_hexstr_to_binbuff(record.get("blob").get<std::string>(), blob))
      throw std::runtime_error("Invalid full event blob encoding");
    return blob;
  }

  std::string wallet_request(const std::string& uri, const std::string& body)
  {
    currency::zmq_wallet_rpc::request request{uri, body};
    std::string encoded;
    if (!epee::serialization::store_t_to_binary(request, encoded))
      throw std::runtime_error("Cannot encode test wallet request");
    return std::string(currency::zmq_wallet_rpc::prefix) + encoded;
  }

  currency::zmq_wallet_rpc::response wallet_response(const std::string& frame)
  {
    currency::zmq_wallet_rpc::response response;
    if (frame.compare(0, currency::zmq_wallet_rpc::prefix_size, currency::zmq_wallet_rpc::prefix) ||
        !epee::serialization::load_t_from_binary(response, frame.substr(currency::zmq_wallet_rpc::prefix_size)))
      throw std::runtime_error("Invalid test wallet response");
    return response;
  }

  class zmq_rpc : public ::testing::Test
  {
  protected:
    currency::core core{nullptr};
    currency::t_currency_protocol_handler<currency::core> protocol{core, nullptr};
    nodetool::node_server<decltype(protocol)> p2p{protocol};
    bc_services::bc_offers_service offers{nullptr};
    currency::core_rpc_server rpc{core, p2p, offers};
    boost::filesystem::path data_dir;
    bool initialized = false;

    void initialize_core()
    {
      data_dir = boost::filesystem::temp_directory_path() / boost::filesystem::unique_path("pdc-zmq-%%%%-%%%%-%%%%");
      ASSERT_TRUE(boost::filesystem::create_directory(data_dir));
      boost::program_options::options_description desc;
      command_line::add_arg(desc, command_line::arg_data_dir, data_dir.string());
      command_line::add_arg(desc, command_line::arg_stop_after_height);
      currency::core::init_options(desc);
      currency::miner::init_options(desc);
      tools::db::db_backend_selector::init_options(desc);
      boost::program_options::variables_map vm;
      boost::program_options::store(boost::program_options::command_line_parser(std::vector<std::string>{}).options(desc).run(), vm);
      boost::program_options::notify(vm);
      initialized = core.init(vm);
      ASSERT_TRUE(initialized);
      rpc.set_ignore_connectivity_status(true);
    }

    void TearDown() override
    {
      core.get_blockchain_storage().set_block_notify({});
      core.get_tx_pool().set_txpool_notify({});
      if (initialized)
        core.deinit();
      if (!data_dir.empty())
        boost::filesystem::remove_all(data_dir);
    }

    boost::program_options::variables_map options(const std::vector<std::string>& args)
    {
      boost::program_options::options_description desc;
      currency::init_zmq_options(desc);
      boost::program_options::variables_map vm;
      boost::program_options::store(boost::program_options::command_line_parser(args).options(desc).run(), vm);
      boost::program_options::notify(vm);
      return vm;
    }

    uint16_t ephemeral_port()
    {
      boost::asio::io_context io;
      boost::asio::ip::tcp::acceptor acceptor(io);
      acceptor.open(boost::asio::ip::tcp::v4());
      acceptor.set_option(boost::asio::ip::tcp::acceptor::reuse_address(true));
      acceptor.bind(boost::asio::ip::tcp::endpoint(boost::asio::ip::tcp::v4(), 0));
      return acceptor.local_endpoint().port();
    }

    std::string rpc_roundtrip(currency::zmq_server& server, const std::string& request, const std::string& endpoint = {})
    {
      std::unique_ptr<void, zmq_context_deleter> context(zmq_ctx_new());
      if (!context)
        throw std::runtime_error("zmq_ctx_new failed");
      std::unique_ptr<void, zmq_socket_deleter> socket(zmq_socket(context.get(), ZMQ_REQ));
      if (!socket)
        throw std::runtime_error(zmq_strerror(zmq_errno()));
      const int timeout = 2000, linger = 0;
      const std::string target = endpoint.empty() ? server.rpc_endpoint() : endpoint;
      if (zmq_setsockopt(socket.get(), ZMQ_RCVTIMEO, &timeout, sizeof(timeout)) ||
          zmq_setsockopt(socket.get(), ZMQ_SNDTIMEO, &timeout, sizeof(timeout)) ||
          zmq_setsockopt(socket.get(), ZMQ_LINGER, &linger, sizeof(linger)) ||
          zmq_connect(socket.get(), target.c_str()) ||
          zmq_send(socket.get(), request.data(), request.size(), 0) < 0)
        throw std::runtime_error(zmq_strerror(zmq_errno()));
      return receive_frame(socket.get());
    }

    static int64_t json_rpc_code(const std::string& body, std::string* message = nullptr, std::string* id = nullptr)
    {
      epee::serialization::portable_storage response;
      if (!response.load_from_json(body))
        return 999999;
      if (id)
        response.get_value("id", *id, nullptr);
      auto section = response.open_section("error", nullptr, false);
      int64_t code = 999998;
      if (!section || !response.get_value("code", code, section))
        return 999998;
      if (message)
        response.get_value("message", *message, section);
      return code;
    }

    static std::string nested_json(unsigned depth)
    {
      std::string value;
      value.reserve(depth * 6 + 1);
      for (unsigned i = 0; i < depth; ++i)
        value += "{\"a\":";
      value += "1";
      for (unsigned i = 0; i < depth; ++i)
        value += '}';
      return value;
    }

    void expect_error(const std::string& request, bool restricted, int code, const std::string& id)
    {
      epee::serialization::portable_storage response;
      ASSERT_TRUE(response.load_from_json(rpc.handle_zmq_request(request, restricted)));
      std::string actual_id;
      ASSERT_TRUE(response.get_value("id", actual_id, nullptr));
      EXPECT_EQ(id, actual_id);
      auto section = response.open_section("error", nullptr, false);
      ASSERT_TRUE(section != nullptr);
      int64_t actual_code = 0;
      ASSERT_TRUE(response.get_value("code", actual_code, section));
      EXPECT_EQ(code, actual_code);
    }
  };
}

TEST_F(zmq_rpc, validation_unknown_method_and_restrictions_preserve_id)
{
  expect_error("{", false, -32700, "");
  expect_error("{} trailing", false, -32700, "");
  expect_error("[]", false, -32600, "");
  expect_error(R"({"jsonrpc":"1.0","id":"invalid","method":"getinfo","params":{}})", false, -32600, "invalid");
  expect_error(R"({"jsonrpc":"2.0","id":"unknown","method":"not_a_method","params":{}})", false, -32601, "unknown");
  expect_error(R"({"jsonrpc":"2.0","id":"restricted","method":"reset_transaction_pool","params":{}})", true, -32601, "restricted");
}

TEST_F(zmq_rpc, interfaces_are_opt_in_and_no_zmq_overrides_options)
{
  EXPECT_EQ(nullptr, currency::start_zmq(options({}), core, rpc, [] {}));
  EXPECT_EQ(nullptr, currency::start_zmq(options({"--no-zmq", "--zmq-rpc-bind-port", "19112",
    "--zmq-pub", "invalid://ignored"}), core, rpc, [] {}));
  auto publisher = currency::start_zmq(options({"--zmq-pub", "tcp://127.0.0.1:*",
    "--zmq-pub", "tcp://127.0.0.1:*"}), core, rpc, [] {});
  ASSERT_TRUE(publisher != nullptr);
  EXPECT_EQ(2u, publisher->pub_endpoints().size());
}

TEST_F(zmq_rpc, reject_external_and_invalid_binds_before_starting)
{
  EXPECT_THROW(currency::start_zmq(options({"--zmq-rpc-bind-port", "19112", "--zmq-rpc-bind-ip", "0.0.0.0"}),
    core, rpc, [] {}), std::invalid_argument);
  EXPECT_THROW(currency::start_zmq(options({"--zmq-rpc-bind-port", "19112", "--zmq-rpc-bind-ip", "[::]"}),
    core, rpc, [] {}), std::invalid_argument);
  EXPECT_THROW(currency::start_zmq(options({"--zmq-rpc-bind-port", "19112", "--zmq-rpc-bind-ip", "invalid"}),
    core, rpc, [] {}), std::invalid_argument);
}

TEST_F(zmq_rpc, external_bind_forces_restricted_mode)
{
  const std::string sensitive = R"({"jsonrpc":"2.0","id":"pool","method":"reset_transaction_pool","params":{}})";
  const auto external_port = std::to_string(ephemeral_port());
  EXPECT_THROW(currency::start_zmq(options({"--zmq-rpc-bind-port", external_port, "--zmq-rpc-bind-ip", "0.0.0.0"}),
    core, rpc, [] {}), std::invalid_argument);

  std::atomic<unsigned> fatal{0};
  auto external = currency::start_zmq(options({"--zmq-rpc-bind-port", external_port, "--zmq-rpc-bind-ip", "0.0.0.0",
    "--confirm-zmq-rpc-external-bind"}), core, rpc, [&] { ++fatal; });
  ASSERT_TRUE(external != nullptr);
  const auto colon = external->rpc_endpoint().rfind(':');
  ASSERT_NE(std::string::npos, colon);
  const auto forced = rpc_roundtrip(*external, sensitive, "tcp://127.0.0.1:" + external->rpc_endpoint().substr(colon + 1));
  std::string forced_message;
  EXPECT_EQ(-32601, json_rpc_code(forced, &forced_message)) << forced;
  EXPECT_NE(std::string::npos, forced_message.find("restricted")) << forced;
  external->stop();
  EXPECT_EQ(0u, fatal);

  initialize_core();
  ASSERT_TRUE(initialized);
  auto loopback = currency::start_zmq(options({"--zmq-rpc-bind-port", std::to_string(ephemeral_port()),
    "--zmq-rpc-bind-ip", "127.0.0.1"}), core, rpc, [&] { ++fatal; });
  ASSERT_TRUE(loopback != nullptr);
  const auto open = rpc_roundtrip(*loopback, sensitive);
  std::string open_message;
  EXPECT_NE(-32601, json_rpc_code(open, &open_message)) << open;
  EXPECT_EQ(std::string::npos, open_message.find("restricted")) << open;
  EXPECT_NE(std::string::npos, open.find("status")) << open;
  loopback->stop();
  EXPECT_EQ(0u, fatal);
}

TEST_F(zmq_rpc, ipv6_endpoints_are_rejected)
{
  for (const char* ip : {"::1", "fe80::1", "fe80::abcd", "[::1]", "0:0:0:0:0:0:0:1"})
  {
    EXPECT_THROW(currency::start_zmq(options({"--zmq-rpc-bind-port", "19112", "--zmq-rpc-bind-ip", ip}),
      core, rpc, [] {}), std::invalid_argument) << ip;
  }
  for (const char* pub : {"tcp://[::1]:19113", "tcp://::1:19113", "tcp://fe80::1:19113",
      "tcp://[fe80::abcd]:19113", "tcp://[fe80::1%eth0]:19113"})
  {
    EXPECT_THROW(currency::start_zmq(options({"--zmq-pub", pub}), core, rpc, [] {}), std::invalid_argument) << pub;
  }

  std::atomic<unsigned> fatal{0};
  auto server = currency::start_zmq(options({"--zmq-rpc-bind-port", std::to_string(ephemeral_port()),
    "--zmq-rpc-bind-ip", "127.0.0.1", "--zmq-pub", "tcp://127.0.0.1:*", "--zmq-pub", "tcp://localhost:*"}),
    core, rpc, [&] { ++fatal; });
  ASSERT_TRUE(server != nullptr);
  EXPECT_EQ(2u, server->pub_endpoints().size());
  const auto colon = server->rpc_endpoint().rfind(':');
  ASSERT_NE(std::string::npos, colon);
  const auto reply = rpc_roundtrip(*server, R"({"jsonrpc":"2.0","id":"v4","method":"not_a_method","params":{}})",
    "tcp://localhost:" + server->rpc_endpoint().substr(colon + 1));
  std::string reply_id;
  EXPECT_EQ(-32601, json_rpc_code(reply, nullptr, &reply_id)) << reply;
  EXPECT_EQ("v4", reply_id) << reply;
  server->stop();
  EXPECT_EQ(0u, fatal);
}

TEST_F(zmq_rpc, json_depth_and_size_limits)
{
  expect_error(nested_json(currency::zmq_wallet_rpc::max_json_depth), false, -32600, "");
  const auto too_deep = rpc.handle_zmq_request(nested_json(currency::zmq_wallet_rpc::max_json_depth + 1), false);
  std::string deep_message;
  EXPECT_EQ(-32700, json_rpc_code(too_deep, &deep_message)) << too_deep;
  EXPECT_NE(std::string::npos, deep_message.find("nesting")) << too_deep;

  std::string oversized(currency::zmq_wallet_rpc::max_json_request_size + 1, ' ');
  oversized += "{}";
  const auto too_big = rpc.handle_zmq_request(oversized, false);
  std::string big_message;
  EXPECT_EQ(-32600, json_rpc_code(too_big, &big_message)) << too_big;
  EXPECT_NE(std::string::npos, big_message.find("1 MiB")) << too_big;

  expect_error(std::string("  ") + R"({"jsonrpc":"2.0","id":"pad","method":"not_a_method","params":{"a":{"b":1}}})" + "\n",
    false, -32601, "pad");
}

TEST_F(zmq_rpc, committed_block_and_pool_hooks_skip_duplicates_and_rejections)
{
  initialize_core();
  ASSERT_TRUE(initialized);
  currency::block genesis{};
  ASSERT_TRUE(core.get_blockchain_storage().get_top_block(genesis));
  unsigned block_events = 0, pool_events = 0;
  core.get_blockchain_storage().set_block_notify([&](const std::vector<currency::block>& blocks)
  {
    ASSERT_EQ(1u, blocks.size());
    EXPECT_EQ(currency::get_block_hash(genesis), currency::get_block_hash(blocks.front()));
    EXPECT_EQ(currency::get_block_hash(genesis), core.get_block_id_by_height(0));
    ++block_events;
  });
  ASSERT_TRUE(core.set_genesis_block(genesis));
  EXPECT_EQ(1u, block_events);
  currency::block_verification_context bvc{};
  core.handle_incoming_block(genesis, bvc);
  EXPECT_TRUE(bvc.m_already_exists);
  EXPECT_EQ(1u, block_events);
  auto invalid_block = genesis;
  invalid_block.prev_id = currency::get_block_hash(genesis);
  bvc = {};
  EXPECT_FALSE(core.handle_incoming_block(invalid_block, bvc));
  EXPECT_EQ(1u, block_events);

  auto& pool = core.get_tx_pool();
  pool.set_txpool_notify([&](const currency::transaction& tx, const crypto::hash& id, uint64_t size, uint64_t fee)
  {
    EXPECT_TRUE(pool.have_tx(id));
    EXPECT_EQ(currency::get_transaction_hash(tx), id);
    EXPECT_EQ(currency::get_object_blobsize(tx), size);
    EXPECT_EQ(123u, fee);
    ++pool_events;
  });
  const auto id = currency::get_transaction_hash(genesis.miner_tx);
  const auto size = currency::get_object_blobsize(genesis.miner_tx);
  currency::tx_verification_context tvc{};
  ASSERT_TRUE(pool.do_insert_transaction(genesis.miner_tx, id, size, false, 123, currency::null_hash, 0, false, tvc));
  ASSERT_TRUE(pool.do_insert_transaction(genesis.miner_tx, id, size, false, 123, currency::null_hash, 0, false, tvc));
  EXPECT_EQ(1u, pool_events);
  auto kept_id = id;
  kept_id.data[0] ^= 1;
  ASSERT_TRUE(pool.do_insert_transaction(genesis.miner_tx, kept_id, size, true, 123, currency::null_hash, 0, false, tvc));
  EXPECT_EQ(1u, pool_events);
  currency::transaction invalid_tx{};
  EXPECT_FALSE(core.handle_incoming_tx(invalid_tx, tvc, false));
  EXPECT_EQ(1u, pool_events);
}

TEST_F(zmq_rpc, existing_rpc_success_has_native_result_and_numeric_id)
{
  initialize_core();
  ASSERT_TRUE(initialized);
  epee::serialization::portable_storage response;
  ASSERT_TRUE(response.load_from_json(rpc.handle_zmq_request(
    R"({"jsonrpc":"2.0","id":42,"method":"getblockcount","params":{}})", true)));
  uint64_t id = 0;
  ASSERT_TRUE(response.get_value("id", id, nullptr));
  EXPECT_EQ(42u, id);
  auto result = response.open_section("result", nullptr, false);
  ASSERT_TRUE(result != nullptr);
  uint64_t count = 0;
  ASSERT_TRUE(response.get_value("count", count, result));
  EXPECT_EQ(core.get_current_blockchain_size(), count);
}

TEST_F(zmq_rpc, binary_wallet_envelope_rejects_malformed_and_restricted_operations)
{
  EXPECT_EQ(400u, wallet_response(rpc.handle_zmq_request("PDCWRPC1invalid", true)).code);
  for (const auto& uri : {"/start_mining", "/sendrawtransaction", "/set_maintainers_info.bin", "/unknown"})
    EXPECT_EQ(403u, wallet_response(rpc.handle_zmq_request(wallet_request(uri, "{}"), true)).code);
  const auto nested = wallet_request("/json_rpc", wallet_request("/getheight", "{}"));
  EXPECT_EQ(400u, wallet_response(rpc.handle_zmq_request(nested, false)).code);
  const auto denied = wallet_response(rpc.handle_zmq_request(wallet_request("/json_rpc",
    R"({"jsonrpc":"2.0","id":9,"method":"reset_transaction_pool","params":{}})"), true));
  ASSERT_EQ(200u, denied.code);
  picojson::value json;
  ASSERT_TRUE(picojson::parse(json, denied.body).empty());
  EXPECT_EQ(-32601, json.get("error").get("code").get<double>());
  EXPECT_EQ(400u, wallet_response(rpc.handle_zmq_request(wallet_request("/getblocks.bin", "bad"), true)).code);
}

TEST_F(zmq_rpc, wallet_binary_blocks_and_pool_match_native_handlers_without_http)
{
  initialize_core();
  ASSERT_TRUE(initialized);
  currency::zmq_server server([&](const std::string& request) { return rpc.handle_zmq_request(request, true); },
    [](const std::string& message) { ADD_FAILURE() << message; });
  server.start("tcp://127.0.0.1:*", {});
  tools::default_http_core_proxy proxy(tools::make_zmq_rpc_transport(server.rpc_endpoint()));
  ASSERT_TRUE(proxy.set_connection_addr("http://127.0.0.1:1"));
  proxy.set_connectivity(2000, 3);
  ASSERT_TRUE(proxy.check_connection());
  currency::COMMAND_RPC_GET_INFO::request info_req{};
  currency::COMMAND_RPC_GET_INFO::response info_res{};
  ASSERT_TRUE(proxy.call_COMMAND_RPC_GET_INFO(info_req, info_res));
  EXPECT_EQ(API_RETURN_CODE_OK, info_res.status);
  EXPECT_EQ(core.get_current_blockchain_size(), info_res.height);

  currency::COMMAND_RPC_GET_BLOCKS_FAST::request req{};
  req.block_ids.push_back(core.get_block_id_by_height(0));
  req.m_return_compact = true;
  currency::COMMAND_RPC_GET_BLOCKS_FAST::response actual{}, expected{};
  currency::core_rpc_server::connection_context context{};
  ASSERT_TRUE(rpc.on_get_blocks(req, expected, context));
  ASSERT_TRUE(proxy.call_COMMAND_RPC_GET_BLOCKS_FAST(req, actual));
  EXPECT_EQ(epee::serialization::store_t_to_binary(expected), epee::serialization::store_t_to_binary(actual));
  currency::COMMAND_RPC_GET_TX_POOL::request pool_req{};
  currency::COMMAND_RPC_GET_TX_POOL::response pool_actual{}, pool_expected{};
  ASSERT_TRUE(rpc.on_get_tx_pool(pool_req, pool_expected, context));
  ASSERT_TRUE(proxy.call_COMMAND_RPC_GET_TX_POOL(pool_req, pool_actual));
  EXPECT_EQ(epee::serialization::store_t_to_binary(pool_expected), epee::serialization::store_t_to_binary(pool_actual));
}

TEST(wallet_rpc, uncoded_transfer_failure_reports_exception_instead_of_empty_message)
{
  failing_wallet_provider provider("");
  tools::wallet_rpc_server server(&provider);
  tools::wallet_public::COMMAND_RPC_TRANSFER::request req{};
  tools::wallet_public::COMMAND_RPC_TRANSFER::response res{};
  epee::json_rpc::error error{};
  tools::wallet_rpc_server::connection_context context{};
  ASSERT_FALSE(server.on_transfer(req, res, error, context));
  EXPECT_EQ(WALLET_RPC_ERROR_CODE_GENERIC_TRANSFER_ERROR, error.code);
  EXPECT_NE(std::string::npos, error.message.find("no connection to daemon"));
}

TEST(wallet_rpc, coded_transfer_failure_preserves_error_code_message)
{
  failing_wallet_provider provider("TRANSFER_REJECTED");
  tools::wallet_rpc_server server(&provider);
  tools::wallet_public::COMMAND_RPC_TRANSFER::request req{};
  tools::wallet_public::COMMAND_RPC_TRANSFER::response res{};
  epee::json_rpc::error error{};
  tools::wallet_rpc_server::connection_context context{};
  ASSERT_FALSE(server.on_transfer(req, res, error, context));
  EXPECT_EQ(WALLET_RPC_ERROR_CODE_GENERIC_TRANSFER_ERROR, error.code);
  EXPECT_EQ("TRANSFER_REJECTED", error.message);
}

TEST_F(zmq_rpc, restricted_transaction_submission_reports_rejection_not_disconnection)
{
  currency::zmq_server server([&](const std::string& request) { return rpc.handle_zmq_request(request, true); },
    [](const std::string& message) { ADD_FAILURE() << message; });
  server.start("tcp://127.0.0.1:*", {});
  tools::default_http_core_proxy proxy(tools::make_zmq_rpc_transport(server.rpc_endpoint()));
  proxy.set_connectivity(2000, 3);
  proxy.get_editable_proxy_diagnostic_info()->last_daemon_is_disconnected = true;
  currency::COMMAND_RPC_SEND_RAW_TX::request req{};
  currency::COMMAND_RPC_SEND_RAW_TX::response res{};
  try
  {
    proxy.call_COMMAND_RPC_SEND_RAW_TX(req, res);
    FAIL() << "Expected an explicit daemon rejection";
  }
  catch (const std::runtime_error& e)
  {
    const std::string message = e.what();
    EXPECT_NE(std::string::npos, message.find("/sendrawtransaction"));
    EXPECT_NE(std::string::npos, message.find("403"));
    EXPECT_NE(std::string::npos, message.find("--restricted-zmq-rpc"));
    EXPECT_NE(std::string::npos, message.find("remove this flag"));
  }
  EXPECT_FALSE(proxy.get_proxy_diagnostic_info()->last_daemon_is_disconnected.load());
}

TEST_F(zmq_rpc, new_wallet_initial_sync_and_pool_scan_use_zmq_with_http_unavailable)
{
  initialize_core();
  ASSERT_TRUE(initialized);
  std::atomic<unsigned> block_requests{0}, pool_requests{0};
  currency::zmq_server server([&](const std::string& frame) {
    currency::zmq_wallet_rpc::request request;
    if (epee::serialization::load_t_from_binary(request, frame.substr(currency::zmq_wallet_rpc::prefix_size)))
    {
      if (request.uri == "/getblocks.bin")
        ++block_requests;
      if (request.uri == "/get_tx_pool.bin")
        ++pool_requests;
    }
    return rpc.handle_zmq_request(frame, true);
  }, [](const std::string& message) { ADD_FAILURE() << message; });
  server.start("tcp://127.0.0.1:*", {});
  tools::wallet2 wallet;
  wallet.generate(epee::string_encoding::utf8_to_wstring((data_dir / "wallet").string()), "test-password", false);
  wallet.reset_creation_time(0);
  wallet.set_core_proxy(std::make_shared<tools::default_http_core_proxy>(
    tools::make_zmq_rpc_transport(server.rpc_endpoint())));
  wallet.init("http://127.0.0.1:1");
  wallet.set_connectivity_options(2000);
  wallet.refresh();
  bool related_alias = false;
  wallet.scan_tx_pool(related_alias);
  EXPECT_GT(block_requests.load(), 0u);
  EXPECT_GT(pool_requests.load(), 0u);
  EXPECT_EQ(core.get_current_blockchain_size(), wallet.get_blockchain_current_size());
}

TEST_F(zmq_rpc, wallet_timeout_resets_req_socket_without_automatic_replay)
{
  initialize_core();
  ASSERT_TRUE(initialized);
  std::atomic<unsigned> requests{0};
  currency::zmq_server server([&](const std::string& request) {
    if (++requests == 1)
      std::this_thread::sleep_for(std::chrono::milliseconds(200));
    return rpc.handle_zmq_request(request, true);
  }, [](const std::string& message) { ADD_FAILURE() << message; });
  server.start("tcp://127.0.0.1:*", {});
  tools::default_http_core_proxy proxy(tools::make_zmq_rpc_transport(server.rpc_endpoint()));
  proxy.set_connectivity(3000, 3);
  ASSERT_TRUE(proxy.check_connection());
  requests.store(0);
  proxy.set_connectivity(100, 3);
  currency::COMMAND_RPC_GET_INFO::request req{};
  currency::COMMAND_RPC_GET_INFO::response res{};
  EXPECT_FALSE(proxy.call_COMMAND_RPC_GET_INFO(req, res));
  EXPECT_LE(requests.load(), 1u);
  proxy.set_connectivity(3000, 3);
  EXPECT_TRUE(proxy.call_COMMAND_RPC_GET_INFO(req, res));
  EXPECT_EQ(API_RETURN_CODE_OK, res.status);
  EXPECT_EQ(2u, requests.load());
}

TEST_F(zmq_rpc, wallet_stop_cancels_pending_zmq_request)
{
  initialize_core();
  ASSERT_TRUE(initialized);
  std::atomic<bool> received{false};
  currency::zmq_server server([&](const std::string& request) {
    received.store(true);
    std::this_thread::sleep_for(std::chrono::milliseconds(800));
    return rpc.handle_zmq_request(request, true);
  }, [](const std::string& message) { ADD_FAILURE() << message; });
  server.start("tcp://127.0.0.1:*", {});
  tools::wallet2 wallet;
  auto proxy = std::make_shared<tools::default_http_core_proxy>(
    tools::make_zmq_rpc_transport(server.rpc_endpoint()));
  proxy->set_connectivity(10000, 3);
  wallet.set_core_proxy(proxy);
  auto call = std::async(std::launch::async, [&] {
    currency::COMMAND_RPC_GET_INFO::request req{};
    currency::COMMAND_RPC_GET_INFO::response res{};
    return proxy->call_COMMAND_RPC_GET_INFO(req, res);
  });
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
  while (!received.load() && std::chrono::steady_clock::now() < deadline)
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  ASSERT_TRUE(received.load());
  wallet.stop();
  EXPECT_EQ(std::future_status::ready, call.wait_for(std::chrono::milliseconds(500)));
  EXPECT_FALSE(call.get());
}

namespace
{
  bool wait_for_subscriber(currency::zmq_server& server, void* sub)
  {
    for (unsigned attempt = 0; attempt < 30; ++attempt)
    {
      if (!server.publish("ready:{}"))
        return false;
      zmq_pollitem_t item{sub, 0, ZMQ_POLLIN, 0};
      if (zmq_poll(&item, 1, 50) < 0)
        return false;
      if (item.revents)
      {
        EXPECT_EQ("ready:{}", receive_frame(sub));
        while (true)
        {
          zmq_pollitem_t drain{sub, 0, ZMQ_POLLIN, 0};
          if (zmq_poll(&drain, 1, 50) < 0 || !drain.revents)
            break;
          receive_frame(sub);
        }
        return true;
      }
    }
    return false;
  }

  std::string expect_pub_event(void* sub, const std::string& topic, bool array)
  {
    const auto frame = receive_frame(sub);
    EXPECT_EQ(topic + ":", frame.substr(0, topic.size() + 1));
    const auto json = frame.substr(topic.size() + 1);
    EXPECT_FALSE(json.empty());
    EXPECT_EQ(array ? '[' : '{', json.front());
    picojson::value parsed;
    EXPECT_EQ(std::string(), picojson::parse(parsed, json)) << topic << ": " << json;
    EXPECT_TRUE(array ? parsed.is<picojson::array>() : parsed.is<picojson::object>()) << topic;
    return json;
  }
}

TEST_F(zmq_rpc, native_chain_pool_and_mining_notifications_over_pub)
{
  initialize_core();
  ASSERT_TRUE(initialized);
  std::atomic<unsigned> failures{0};
  auto server = currency::start_zmq(options({"--zmq-pub", "tcp://127.0.0.1:*", "--zmq-pub-full"}),
    core, rpc, [&] { ++failures; });
  ASSERT_TRUE(server != nullptr);
  std::unique_ptr<void, zmq_context_deleter> context(zmq_ctx_new());
  ASSERT_TRUE(context != nullptr);
  std::unique_ptr<void, zmq_socket_deleter> sub(zmq_socket(context.get(), ZMQ_SUB));
  ASSERT_TRUE(sub != nullptr);
  const int timeout = 1000, linger = 0;
  ASSERT_EQ(0, zmq_setsockopt(sub.get(), ZMQ_RCVTIMEO, &timeout, sizeof(timeout)));
  ASSERT_EQ(0, zmq_setsockopt(sub.get(), ZMQ_LINGER, &linger, sizeof(linger)));
  ASSERT_EQ(0, zmq_setsockopt(sub.get(), ZMQ_SUBSCRIBE, "", 0));
  ASSERT_EQ(0, zmq_connect(sub.get(), server->pub_endpoints().front().c_str()));
  ASSERT_TRUE(wait_for_subscriber(*server, sub.get()));

  currency::block genesis{};
  ASSERT_TRUE(core.get_blockchain_storage().get_top_block(genesis));
  ASSERT_TRUE(core.set_genesis_block(genesis));
  const auto chain_json = expect_pub_event(sub.get(), "json-minimal-chain_main", false);
  EXPECT_NE(std::string::npos, chain_json.find("\"first_height\":0"));
  EXPECT_NE(std::string::npos, chain_json.find(epee::string_tools::pod_to_hex(currency::get_block_hash(genesis))));
  const auto full_chain = expect_pub_event(sub.get(), "json-full-chain_main", true);
  currency::block decoded_block{};
  ASSERT_TRUE(currency::parse_and_validate_block_from_blob(
    notification_blob(full_chain, currency::get_block_hash(genesis)), decoded_block));
  EXPECT_EQ(genesis, decoded_block);
  const auto miner_json = expect_pub_event(sub.get(), "json-full-miner_data", false);
  EXPECT_NE(std::string::npos, miner_json.find("\"height\":1"));
  EXPECT_NE(std::string::npos, miner_json.find("\"pos_difficulty\":"));

  auto& pool = core.get_tx_pool();
  const auto id = currency::get_transaction_hash(genesis.miner_tx);
  currency::tx_verification_context tvc{};
  ASSERT_TRUE(pool.do_insert_transaction(genesis.miner_tx, id, currency::get_object_blobsize(genesis.miner_tx),
    false, 123, currency::null_hash, 0, false, tvc));
  const auto pool_json = expect_pub_event(sub.get(), "json-minimal-txpool_add", true);
  EXPECT_NE(std::string::npos, pool_json.find("\"fee\":123"));
  const auto full_pool = expect_pub_event(sub.get(), "json-full-txpool_add", true);
  currency::transaction decoded_tx{};
  ASSERT_TRUE(currency::parse_and_validate_tx_from_blob(notification_blob(full_pool, id), decoded_tx));
  EXPECT_EQ(genesis.miner_tx, decoded_tx);
  server->stop();
  EXPECT_EQ(0u, failures);
}

TEST_F(zmq_rpc, pub_defaults_to_minimal_topics_without_full_flag)
{
  initialize_core();
  ASSERT_TRUE(initialized);
  std::atomic<unsigned> failures{0};
  auto server = currency::start_zmq(options({"--zmq-pub", "tcp://127.0.0.1:*"}),
    core, rpc, [&] { ++failures; });
  ASSERT_TRUE(server != nullptr);
  std::unique_ptr<void, zmq_context_deleter> context(zmq_ctx_new());
  std::unique_ptr<void, zmq_socket_deleter> sub(zmq_socket(context.get(), ZMQ_SUB));
  const int timeout = 1000, linger = 0;
  ASSERT_EQ(0, zmq_setsockopt(sub.get(), ZMQ_RCVTIMEO, &timeout, sizeof(timeout)));
  ASSERT_EQ(0, zmq_setsockopt(sub.get(), ZMQ_LINGER, &linger, sizeof(linger)));
  ASSERT_EQ(0, zmq_setsockopt(sub.get(), ZMQ_SUBSCRIBE, "", 0));
  ASSERT_EQ(0, zmq_connect(sub.get(), server->pub_endpoints().front().c_str()));
  ASSERT_TRUE(wait_for_subscriber(*server, sub.get()));

  currency::block genesis{};
  ASSERT_TRUE(core.get_blockchain_storage().get_top_block(genesis));
  ASSERT_TRUE(core.set_genesis_block(genesis));
  const auto chain_json = expect_pub_event(sub.get(), "json-minimal-chain_main", false);
  EXPECT_NE(std::string::npos, chain_json.find("\"first_height\":0"));

  auto& pool = core.get_tx_pool();
  const auto id = currency::get_transaction_hash(genesis.miner_tx);
  currency::tx_verification_context tvc{};
  ASSERT_TRUE(pool.do_insert_transaction(genesis.miner_tx, id, currency::get_object_blobsize(genesis.miner_tx),
    false, 123, currency::null_hash, 0, false, tvc));
  const auto pool_json = expect_pub_event(sub.get(), "json-minimal-txpool_add", true);
  EXPECT_NE(std::string::npos, pool_json.find("\"fee\":123"));

  // No full topics follow: the next frame must not be a json-full-* event.
  zmq_pollitem_t item{sub.get(), 0, ZMQ_POLLIN, 0};
  ASSERT_GE(zmq_poll(&item, 1, 200), 0);
  EXPECT_EQ(0, item.revents);
  server->stop();
  EXPECT_EQ(0u, failures);
}

TEST_F(zmq_rpc, pub_queue_keeps_pool_before_chain_order)
{
  std::atomic<unsigned> failures{0};
  std::promise<void> entered, release;
  auto entered_future = entered.get_future();
  auto release_future = release.get_future();
  currency::zmq_server server([&](const std::string&)
  {
    entered.set_value();
    release_future.wait();
    return "{}";
  }, [&](const std::string&) { ++failures; });
  server.start("tcp://127.0.0.1:*", {"tcp://127.0.0.1:*"});
  std::unique_ptr<void, zmq_context_deleter> context(zmq_ctx_new());
  std::unique_ptr<void, zmq_socket_deleter> req(zmq_socket(context.get(), ZMQ_REQ));
  std::unique_ptr<void, zmq_socket_deleter> sub(zmq_socket(context.get(), ZMQ_SUB));
  const int timeout = 2000, linger = 0;
  ASSERT_EQ(0, zmq_setsockopt(req.get(), ZMQ_RCVTIMEO, &timeout, sizeof(timeout)));
  ASSERT_EQ(0, zmq_setsockopt(req.get(), ZMQ_SNDTIMEO, &timeout, sizeof(timeout)));
  ASSERT_EQ(0, zmq_setsockopt(req.get(), ZMQ_LINGER, &linger, sizeof(linger)));
  ASSERT_EQ(0, zmq_setsockopt(sub.get(), ZMQ_RCVTIMEO, &timeout, sizeof(timeout)));
  ASSERT_EQ(0, zmq_setsockopt(sub.get(), ZMQ_LINGER, &linger, sizeof(linger)));
  ASSERT_EQ(0, zmq_setsockopt(sub.get(), ZMQ_SUBSCRIBE, "", 0));
  ASSERT_EQ(0, zmq_connect(req.get(), server.rpc_endpoint().c_str()));
  ASSERT_EQ(0, zmq_connect(sub.get(), server.pub_endpoints().front().c_str()));
  ASSERT_TRUE(wait_for_subscriber(server, sub.get()));

  // Hold the ZMQ worker in RPC so deferred pool/chain items stay queued in order.
  ASSERT_EQ(2, zmq_send(req.get(), "{}", 2, 0));
  ASSERT_EQ(std::future_status::ready, entered_future.wait_for(std::chrono::seconds(2)));
  ASSERT_TRUE(server.publish_deferred(8, [] {
    return std::vector<std::string>{"json-minimal-txpool_add:[]", "json-full-txpool_add:[]"};
  }));
  ASSERT_TRUE(server.publish_deferred(8, [] {
    return std::vector<std::string>{"json-minimal-chain_main:{}", "json-full-chain_main:[]"};
  }));
  release.set_value();
  EXPECT_EQ("{}", receive_frame(req.get()));
  EXPECT_EQ("json-minimal-txpool_add:[]", receive_frame(sub.get()));
  EXPECT_EQ("json-full-txpool_add:[]", receive_frame(sub.get()));
  EXPECT_EQ("json-minimal-chain_main:{}", receive_frame(sub.get()));
  EXPECT_EQ("json-full-chain_main:[]", receive_frame(sub.get()));
  server.stop();
  EXPECT_EQ(0u, failures);
}
