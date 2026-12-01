#include <algorithm>
#include <cstdint>

#include "gtest/gtest.h"
#include "currency_core/currency_config.h"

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
