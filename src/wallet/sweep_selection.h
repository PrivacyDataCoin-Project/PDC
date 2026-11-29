#pragma once

#include <cstddef>

namespace tools
{
namespace detail
{
enum class sweep_trial_result { ok, too_few, too_many };

template<typename TrySubset>
bool find_sweep_subset(size_t too_many, TrySubset try_subset)
{
  size_t low = 0;
  size_t high = too_many;
  bool found = false;
  while (low + 1 < high)
  {
    const size_t count = low + (high - low) / 2;
    const sweep_trial_result result = try_subset(count);
    if (result == sweep_trial_result::too_many)
      high = count;
    else
    {
      low = count;
      found = found || result == sweep_trial_result::ok;
    }
  }
  return found;
}
}
}
