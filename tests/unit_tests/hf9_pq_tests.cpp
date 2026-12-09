// Copyright (c) 2026 PrivacyDataCoin Project
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "gtest/gtest.h"

#include <cstring>
#include <iostream>
#include <limits>
#include <vector>

#include "crypto/crypto.h"
#include "crypto/pq.h"
#include "currency_core/currency_basic.h"
#include "currency_core/currency_config.h"
#include "currency_core/currency_format_utils.h"
#include "currency_core/difficulty.h"
#include "currency_core/pq_tx.h"

TEST(hf9_pq, script_root_and_digest_domain_separation)
{
  crypto::public_key classical{};
  crypto::slh_dsa_public_key slh{};
  std::memset(&classical, 0x11, sizeof(classical));
  std::memset(&slh, 0x22, sizeof(slh));

  const crypto::hash root = currency::make_pq_out_script_root(classical, slh);
  currency::tx_out_pq out{};
  ASSERT_TRUE(currency::fill_tx_out_pq(out, 1000, classical, slh));
  EXPECT_EQ(root, out.script_root);

  crypto::hash prefix{};
  std::memset(&prefix, 0x33, sizeof(prefix));
  const crypto::hash net = currency::get_pq_network_id_hash();
  const crypto::hash d1 = currency::make_pq_tx_digest(prefix, net);
  const crypto::hash d2 = currency::make_pq_tx_digest(prefix, net);
  EXPECT_EQ(d1, d2);

  crypto::hash other_net{};
  std::memset(&other_net, 0x44, sizeof(other_net));
  EXPECT_NE(d1, currency::make_pq_tx_digest(prefix, other_net));
}

TEST(hf9_pq, hybrid_sign_verify_and_failures)
{
  crypto::secret_key classical_sk{};
  crypto::public_key classical_pk{};
  crypto::generate_keys(classical_pk, classical_sk);

  crypto::slh_dsa_secret_key slh_sk{};
  crypto::slh_dsa_public_key slh_pk{};
  if (!crypto::generate_slh_dsa_keypair(slh_sk, slh_pk))
  {
    std::cout << "[  SKIPPED ] OpenSSL SLH-DSA-SHAKE-128s unavailable" << std::endl;
    return;
  }

  currency::tx_out_pq out{};
  ASSERT_TRUE(currency::fill_tx_out_pq(out, 42, classical_pk, slh_pk));

  crypto::hash prefix{};
  std::memset(&prefix, 0x55, sizeof(prefix));
  const crypto::hash digest = currency::make_pq_tx_digest(prefix, currency::get_pq_network_id_hash());

  currency::txin_pq in{};
  in.out_ref.tx_id = prefix;
  in.out_ref.n = 0;
  ASSERT_TRUE(currency::sign_txin_pq_hybrid(in, out, digest, classical_sk, slh_sk));
  EXPECT_TRUE(currency::verify_txin_pq_hybrid(in, out, digest));

  currency::txin_pq bad_classical = in;
  bad_classical.classical_sig.c.data[0] ^= 1;
  EXPECT_FALSE(currency::verify_txin_pq_hybrid(bad_classical, out, digest));

  currency::txin_pq bad_slh = in;
  bad_slh.slh_sig.data[0] ^= 1;
  EXPECT_FALSE(currency::verify_txin_pq_hybrid(bad_slh, out, digest));
}

TEST(hf9_pq, hkdf_slh_seed_deterministic)
{
  crypto::secret_key spend{};
  std::memset(&spend, 0x7a, sizeof(spend));
  crypto::slh_dsa_seed a{}, b{};
  ASSERT_TRUE(currency::derive_slh_seed_from_spend_seed(spend, a));
  ASSERT_TRUE(currency::derive_slh_seed_from_spend_seed(spend, b));
  EXPECT_EQ(0, std::memcmp(a.data, b.data, sizeof(a.data)));

  spend.data[0] ^= 1;
  crypto::slh_dsa_seed c{};
  ASSERT_TRUE(currency::derive_slh_seed_from_spend_seed(spend, c));
  EXPECT_NE(0, std::memcmp(a.data, c.data, sizeof(a.data)));
}

TEST(hf9_pq, pow_hf9_vector_shape)
{
  crypto::hash rx{}, header{};
  std::memset(&rx, 0x01, sizeof(rx));
  std::memset(&header, 0x02, sizeof(header));
  // difficulty 1 => boundary max; any digest MS64 < max (almost always true unless all 0xff)
  EXPECT_TRUE(currency::check_pow_hash_hf9(rx, header, 16001, 1));
  // difficulty insanely high => boundary 0 => only all-zero MS64 passes (vanishingly rare)
  EXPECT_FALSE(currency::check_pow_hash_hf9(rx, header, 16001, currency::wide_difficulty_type(std::numeric_limits<uint64_t>::max())));
}

TEST(hf9_pq, pq_address_roundtrip_and_classical_reject)
{
  currency::pq_account_public_address addr{};
  std::memset(&addr.classical_pk, 0xab, sizeof(addr.classical_pk));
  std::memset(&addr.slh_pk, 0xcd, sizeof(addr.slh_pk));
  const std::string enc = currency::get_pq_account_address_as_str(addr);
  ASSERT_FALSE(enc.empty());
  EXPECT_TRUE(currency::is_pq_address_str(enc));

  currency::pq_account_public_address decoded{};
  ASSERT_TRUE(currency::get_pq_account_address_from_str(decoded, enc));
  EXPECT_EQ(0, std::memcmp(&addr, &decoded, sizeof(addr)));

  currency::account_public_address classical{};
  EXPECT_FALSE(currency::get_account_address_from_str(classical, enc));
}
