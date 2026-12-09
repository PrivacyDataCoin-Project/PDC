// Copyright (c) 2026 PrivacyDataCoin Project
//
// Optional ZeroMQ support. The request/reply and PUB topic layout follows the
// daemon interfaces of the Monero and Zano projects; the implementation is PDC's.
// Distributed under the MIT/X11 software license, see the accompanying
// file LICENSE or http://www.opensource.org/licenses/mit-license.php.

#pragma once

#include <functional>
#include <memory>
#include <boost/program_options/options_description.hpp>
#include <boost/program_options/variables_map.hpp>

namespace currency
{
  class core;
  class core_rpc_server;
  class zmq_server;

  void init_zmq_options(boost::program_options::options_description& desc);
  std::shared_ptr<zmq_server> start_zmq(const boost::program_options::variables_map& vm,
    core& cr, core_rpc_server& rpc, std::function<void()> fatal_error);
}
