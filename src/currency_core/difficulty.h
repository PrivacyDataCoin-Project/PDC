// Copyright (c) 2014-2018 Zano Project
// Copyright (c) 2014-2018 The Louisdor Project
// Copyright (c) 2012-2013 The Cryptonote developers
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#pragma once

#include <cstdint>
#include <vector>

#include <boost/multiprecision/cpp_int.hpp>

#include "crypto/hash.h"

namespace currency
{
      
    typedef boost::multiprecision::uint128_t wide_difficulty_type;

    bool check_hash(const crypto::hash &hash, wide_difficulty_type difficulty);
    // RandomARQ / XMRig PoW predicate: most-significant 64 bits of the LE hash
    // (bytes [24..31]) vs (2^64-1)/difficulty. Used for shares and consensus PoW.
    // Legacy check_hash() (byte-reversed 256-bit) remains for PoS kernels only.
    bool check_hash_64(const crypto::hash &hash, wide_difficulty_type difficulty);
    // HF9: blake2b_512(rx_hash || header_hash || height_le64 || "PDC_POW_HF9") MS64 vs difficulty boundary.
    bool check_pow_hash_hf9(const crypto::hash& rx_hash,
                            const crypto::hash& header_hash,
                            uint64_t height,
                            wide_difficulty_type difficulty);
    wide_difficulty_type next_difficulty_1(std::vector<std::uint64_t>& timestamps, std::vector<wide_difficulty_type>& cumulative_difficulties, size_t target_seconds, const wide_difficulty_type& difficulty_starter);
    wide_difficulty_type next_difficulty_2(std::vector<std::uint64_t>& timestamps, std::vector<wide_difficulty_type>& cumulative_difficulties, size_t target_seconds, const wide_difficulty_type& difficulty_starter);
    uint64_t difficulty_to_boundary(wide_difficulty_type difficulty);
    void difficulty_to_boundary_long(wide_difficulty_type difficulty, crypto::hash& result);
}
