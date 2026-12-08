#include <algorithm>
#include <cstdint>

#include "gtest/gtest.h"
#include "currency_core/currency_config.h"
#include "wallet/sweep_selection.h"

// Mirror of the wallet2::sweep_below prefix clamp used with optional max_inputs.
static size_t clamp_sweep_prefix(size_t selected_count, uint64_t inputs_max, size_t estimated_max_inputs)
{
  size_t selected_prefix = selected_count;
  if (selected_prefix > CURRENCY_TX_MAX_ALLOWED_INPUTS)
    selected_prefix = CURRENCY_TX_MAX_ALLOWED_INPUTS;
  if (inputs_max > 0 && selected_prefix > inputs_max)
    selected_prefix = static_cast<size_t>(inputs_max);
  return std::min(selected_prefix, estimated_max_inputs);
}

TEST(sweep_max_inputs, respects_practical_cap_and_optional_max)
{
  EXPECT_EQ(80u, clamp_sweep_prefix(448, CURRENCY_TX_PRACTICAL_MAX_INPUTS, 87));
  EXPECT_EQ(87u, clamp_sweep_prefix(448, 0, 87));
  EXPECT_EQ(10u, clamp_sweep_prefix(448, 10, 87));
  EXPECT_EQ(CURRENCY_TX_MAX_ALLOWED_INPUTS, clamp_sweep_prefix(1000, 0, 1000));
  EXPECT_EQ(1u, clamp_sweep_prefix(1, 0, 87));
}

TEST(sweep_max_inputs, conservative_size_floor_rejects_oversized_outs)
{
  // Copilot example: 1 HF4 input with 15 decoys and min_outputs=900.
  // Optimistic 128 B/out estimate was under the blob limit; ZC outs alone are
  // >=900*137 and cannot be signed — conservative bound must reject.
  const size_t sources = 1;
  const size_t decoys = 15;
  const size_t destinations = 900;

  const size_t optimistic_legacy =
      static_cast<size_t>(sources * 85 * (decoys + 1.5)) + destinations * 128;
  EXPECT_LT(optimistic_legacy, CURRENCY_MAX_TRANSACTION_BLOB_SIZE);

  const size_t conservative =
      tools::detail::estimate_sweep_tx_bytes(sources, destinations, decoys);
  EXPECT_GE(conservative, CURRENCY_MAX_TRANSACTION_BLOB_SIZE);
  EXPECT_GE(destinations * tools::detail::sweep_estimated_bytes_per_zc_output,
            destinations * 137u);

  // Small sweeps must still fit under the blob limit.
  EXPECT_LT(tools::detail::estimate_sweep_tx_bytes(1, 2, decoys),
            CURRENCY_MAX_TRANSACTION_BLOB_SIZE);
}
