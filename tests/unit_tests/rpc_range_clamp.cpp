// Copyright (c) 2014-2024 Zano Project
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <cstdint>
#include <limits>

#include "gtest/gtest.h"

#include "currency_core/blockchain_storage.h"
#include "rpc/core_rpc_server_commands_defs.h"

TEST(clamp_rpc_range_count, leaves_in_range_window)
{
  EXPECT_EQ(3u, currency::clamp_rpc_range_count(2, 3, 10));
}

TEST(clamp_rpc_range_count, saturates_at_end)
{
  EXPECT_EQ(4u, currency::clamp_rpc_range_count(6, 100, 10));
  EXPECT_EQ(10u, currency::clamp_rpc_range_count(0, 10, 10));
}

TEST(clamp_rpc_range_count, empty_when_offset_past_end_or_count_zero)
{
  EXPECT_EQ(0u, currency::clamp_rpc_range_count(10, 1, 10));
  EXPECT_EQ(0u, currency::clamp_rpc_range_count(0, 0, 10));
}

TEST(clamp_rpc_range_count, does_not_wrap_uint64_sum)
{
  const uint64_t size = 10;
  const uint64_t offset = 1;
  const uint64_t count = std::numeric_limits<uint64_t>::max();
  EXPECT_EQ(size - offset, currency::clamp_rpc_range_count(offset, count, size));
}

TEST(find_outs_mempool_scan_limit, scans_up_to_512_transactions)
{
  EXPECT_TRUE(currency::COMMAND_RPC_FIND_OUTS_IN_RECENT_BLOCKS::should_scan_mempool(512));
  EXPECT_FALSE(currency::COMMAND_RPC_FIND_OUTS_IN_RECENT_BLOCKS::should_scan_mempool(513));
}

TEST(get_assets_list_request, omitted_cursor_keeps_legacy_offset_paging)
{
  currency::COMMAND_RPC_GET_ASSETS_LIST::request req = AUTO_VAL_INIT(req);
  ASSERT_TRUE(epee::serialization::load_t_from_json(req, R"({"offset":0,"count":100})"));
  EXPECT_EQ(0u, req.offset);
  EXPECT_EQ(100u, req.count);
  EXPECT_FALSE(req.after_asset_id.has_value());
}

TEST(get_assets_list_request, rejects_count_above_limit_constant)
{
  EXPECT_EQ(1000u, currency::COMMAND_RPC_GET_ASSETS_LIST::max_count);
}
