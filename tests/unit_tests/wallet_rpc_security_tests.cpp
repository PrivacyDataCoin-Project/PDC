#include "gtest/gtest.h"

#include "wallet/wallet_rpc_security.h"

TEST(wallet_rpc_security, accepts_loopback_addresses_only)
{
  EXPECT_TRUE(tools::wallet_rpc_security::is_loopback_bind_ip("127.0.0.1"));
  EXPECT_TRUE(tools::wallet_rpc_security::is_loopback_bind_ip("127.42.1.9"));
  EXPECT_TRUE(tools::wallet_rpc_security::is_loopback_bind_ip("::1"));

  EXPECT_FALSE(tools::wallet_rpc_security::is_loopback_bind_ip("0.0.0.0"));
  EXPECT_FALSE(tools::wallet_rpc_security::is_loopback_bind_ip("192.168.1.2"));
  EXPECT_FALSE(tools::wallet_rpc_security::is_loopback_bind_ip("::"));
  EXPECT_FALSE(tools::wallet_rpc_security::is_loopback_bind_ip("not-an-ip"));
}
