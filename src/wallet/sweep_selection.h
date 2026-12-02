#pragma once

#include <cstddef>

namespace tools
{
namespace detail
{
enum class sweep_trial_result { ok, too_few, too_many };

// Conservative unsigned-tx size bound for sweep_below trials (especially
// watch-only wallets, which cannot call finalize_transaction before export).
// Input side keeps the historical estimated_bytes_per_input * (mixin + 1.5)
// model. Outputs use the ZC serialization floor (four keys + encrypted_amount
// + mix_attr = 137 B) plus a proofs/headers floor so oversized blobs are
// rejected before UTXO reservation / rc_ok.
inline constexpr size_t sweep_estimated_bytes_per_input = 85;
inline constexpr size_t sweep_estimated_bytes_per_zc_output = 137;
inline constexpr size_t sweep_estimated_tx_proofs_overhead_floor = 2048;

inline size_t estimate_sweep_tx_bytes(size_t sources_count, size_t destinations_count, size_t max_fake_outs_count)
{
  return static_cast<size_t>(sources_count * sweep_estimated_bytes_per_input * (max_fake_outs_count + 1.5))
       + destinations_count * sweep_estimated_bytes_per_zc_output
       + sweep_estimated_tx_proofs_overhead_floor;
}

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
