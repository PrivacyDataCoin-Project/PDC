// Copyright (c) 2026 PrivacyDataCoin Project
//
// Optional ZeroMQ support. The request/reply and PUB topic layout follows the
// daemon interfaces of the Monero and Zano projects; the implementation is PDC's.
// Distributed under the MIT/X11 software license, see the accompanying
// file LICENSE or http://www.opensource.org/licenses/mit-license.php.

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include "serialization/keyvalue_serialization.h"

namespace currency
{
  namespace zmq_wallet_rpc
  {
    constexpr char prefix[] = "PDCWRPC1";
    constexpr size_t prefix_size = sizeof(prefix) - 1;
    constexpr size_t max_request_size = 16 * 1024 * 1024;
    constexpr size_t max_response_size = 64 * 1024 * 1024;
    // JSON-RPC bodies are much smaller than binary block batches. The cap
    // bounds the single epee parse; nesting is limited separately.
    constexpr size_t max_json_request_size = 1 * 1024 * 1024;
    constexpr unsigned max_json_depth = 32;

    struct request
    {
      std::string uri;
      std::string body;

      BEGIN_KV_SERIALIZE_MAP()
        KV_SERIALIZE(uri)
        KV_SERIALIZE(body)
      END_KV_SERIALIZE_MAP()
    };

    struct response
    {
      uint32_t code = 0;
      std::string body;

      BEGIN_KV_SERIALIZE_MAP()
        KV_SERIALIZE(code)
        KV_SERIALIZE(body)
      END_KV_SERIALIZE_MAP()
    };
  }
}
