// Copyright (c) 2026 PrivacyDataCoin Project
//
// Optional ZeroMQ support. The request/reply and PUB topic layout follows the
// daemon interfaces of the Monero and Zano projects; the implementation is PDC's.
// Distributed under the MIT/X11 software license, see the accompanying
// file LICENSE or http://www.opensource.org/licenses/mit-license.php.

#pragma once

#include <memory>
#include <string>

namespace tools
{
  struct i_daemon_rpc_transport
  {
    virtual ~i_daemon_rpc_transport() = default;
    virtual bool invoke(const std::string& uri, const std::string& request,
      int& code, std::string& response, unsigned timeout_ms) = 0;
    virtual bool check_connection(unsigned timeout_ms) = 0;
    virtual void cancel_pending_requests() = 0;
  };

  bool zmq_rpc_available();
  std::shared_ptr<i_daemon_rpc_transport> make_zmq_rpc_transport(const std::string& endpoint);
}
