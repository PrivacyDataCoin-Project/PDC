#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace pdc_wallet_experiment
{
  using bytes = std::vector<std::uint8_t>;

  bytes seal(const bytes& plaintext, const std::string& password);
  bool open(const bytes& envelope, const std::string& password, bytes& plaintext);
}
