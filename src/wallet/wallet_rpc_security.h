#pragma once

#include <string>

#include <boost/asio/ip/address.hpp>

namespace tools
{
  namespace wallet_rpc_security
  {
    inline bool is_loopback_bind_ip(const std::string& ip)
    {
      boost::system::error_code ec;
      const boost::asio::ip::address address = boost::asio::ip::address::from_string(ip, ec);
      return !ec && address.is_loopback();
    }
  }
}
