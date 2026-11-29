#include "gtest/gtest.h"
#include "wallet/sweep_selection.h"

using tools::detail::find_sweep_subset;
using tools::detail::sweep_trial_result;

TEST(sweep_selection, retains_largest_valid_subset)
{
  size_t saved_count = 0;
  EXPECT_TRUE(find_sweep_subset(20, [&](size_t count) {
    if (count < 4)
      return sweep_trial_result::too_few;
    if (count > 7)
      return sweep_trial_result::too_many;
    saved_count = count;
    return sweep_trial_result::ok;
  }));
  EXPECT_EQ(7u, saved_count);

  saved_count = 0;
  EXPECT_TRUE(find_sweep_subset(20, [&](size_t count) {
    if (count < 14)
      return sweep_trial_result::too_few;
    if (count > 16)
      return sweep_trial_result::too_many;
    saved_count = count;
    return sweep_trial_result::ok;
  }));
  EXPECT_EQ(16u, saved_count);
}

TEST(sweep_selection, handles_no_valid_subset)
{
  EXPECT_FALSE(find_sweep_subset(1, [](size_t) {
    ADD_FAILURE() << "A zero-input transaction must not be attempted";
    return sweep_trial_result::ok;
  }));
  EXPECT_FALSE(find_sweep_subset(8, [](size_t count) {
    return count < 4 ? sweep_trial_result::too_few : sweep_trial_result::too_many;
  }));
}
