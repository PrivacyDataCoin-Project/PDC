// Copyright (c) 2026 PrivacyDataCoin Project
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "gtest/gtest.h"

#include <cstring>
#include <iostream>
#include <set>

#include "crypto/crypto.h"
#include "crypto/pq.h"
#include "currency_core/account.h"
#include "currency_core/currency_basic.h"
#include "currency_core/currency_config.h"
#include "currency_core/currency_format_utils.h"
#include "currency_core/currency_format_utils_transactions.h"
#include "currency_core/pq_tx.h"

namespace
{
  bool make_slh_pair(crypto::slh_dsa_secret_key& sk, crypto::slh_dsa_public_key& pk)
  {
    if (!crypto::generate_slh_dsa_keypair(sk, pk))
    {
      std::cout << "[  SKIPPED ] OpenSSL SLH-DSA-SHAKE-128s unavailable" << std::endl;
      return false;
    }
    return true;
  }
}

TEST(hf10_hf12_pq, slh_only_accepts_without_classical)
{
  crypto::secret_key classical_sk{};
  crypto::public_key classical_pk{};
  crypto::generate_keys(classical_pk, classical_sk);

  crypto::slh_dsa_secret_key slh_sk{};
  crypto::slh_dsa_public_key slh_pk{};
  if (!make_slh_pair(slh_sk, slh_pk))
    return;

  currency::tx_out_pq out{};
  ASSERT_TRUE(currency::fill_tx_out_pq(out, 77, classical_pk, slh_pk));

  crypto::hash prefix{};
  std::memset(&prefix, 0xaa, sizeof(prefix));
  const crypto::hash digest = currency::make_pq_tx_digest(prefix, currency::get_pq_network_id_hash());

  currency::txin_pq in{};
  in.out_ref.tx_id = prefix;
  in.out_ref.n = 0;
  ASSERT_TRUE(currency::sign_txin_pq_slh_only(in, out, digest, slh_sk));

  EXPECT_TRUE(currency::verify_txin_pq_slh_only(in, out, digest));
  EXPECT_TRUE(currency::verify_txin_pq(in, out, digest, /*hf10=*/true));
  // Pre-HF10 hybrid must still require classical; zeroed classical fails hybrid.
  EXPECT_FALSE(currency::verify_txin_pq(in, out, digest, /*hf10=*/false));
  EXPECT_FALSE(currency::verify_txin_pq_hybrid(in, out, digest));
}

TEST(hf10_hf12_pq, hybrid_still_required_pre_hf10)
{
  crypto::secret_key classical_sk{};
  crypto::public_key classical_pk{};
  crypto::generate_keys(classical_pk, classical_sk);

  crypto::slh_dsa_secret_key slh_sk{};
  crypto::slh_dsa_public_key slh_pk{};
  if (!make_slh_pair(slh_sk, slh_pk))
    return;

  currency::tx_out_pq out{};
  ASSERT_TRUE(currency::fill_tx_out_pq(out, 99, classical_pk, slh_pk));

  crypto::hash prefix{};
  std::memset(&prefix, 0xbb, sizeof(prefix));
  const crypto::hash digest = currency::make_pq_tx_digest(prefix, currency::get_pq_network_id_hash());

  currency::txin_pq in{};
  ASSERT_TRUE(currency::sign_txin_pq_hybrid(in, out, digest, classical_sk, slh_sk));
  EXPECT_TRUE(currency::verify_txin_pq(in, out, digest, /*hf10=*/false));
  // Tripwire still accepts hybrid signatures (classical ignored).
  EXPECT_TRUE(currency::verify_txin_pq(in, out, digest, /*hf10=*/true));
}

TEST(hf10_hf12_pq, helpers_outs_and_legacy_inputs)
{
  currency::transaction tx{};
  currency::tx_out_pq op{};
  crypto::public_key pk{};
  crypto::slh_dsa_public_key slh{};
  std::memset(&pk, 1, sizeof(pk));
  std::memset(&slh, 2, sizeof(slh));
  ASSERT_TRUE(currency::fill_tx_out_pq(op, 5, pk, slh));
  tx.vout.push_back(op);
  EXPECT_TRUE(currency::tx_all_outs_are_pq(tx));

  currency::tx_out_zarcanum zc{};
  tx.vout.push_back(zc);
  EXPECT_FALSE(currency::tx_all_outs_are_pq(tx));

  currency::transaction legacy{};
  legacy.vin.push_back(currency::txin_zc_input{});
  EXPECT_TRUE(currency::tx_has_legacy_user_input(legacy));

  currency::transaction pq_only{};
  pq_only.vin.push_back(currency::txin_pq{});
  EXPECT_FALSE(currency::tx_has_legacy_user_input(pq_only));

  currency::transaction coinbase{};
  coinbase.vin.push_back(currency::txin_gen{});
  EXPECT_FALSE(currency::tx_has_legacy_user_input(coinbase));
}

TEST(hf10_hf12_pq, construct_tx_out_pq_flag)
{
  crypto::slh_dsa_secret_key slh_sk{};
  crypto::slh_dsa_public_key slh_pk{};
  if (!make_slh_pair(slh_sk, slh_pk))
    return;

  currency::account_base acc;
  acc.generate(false);

  currency::tx_destination_entry de(12345, acc.get_public_address());
  de.flags |= currency::tx_destination_entry_flags::tdef_create_pq_out;
  de.flags |= currency::tx_destination_entry_flags::tdef_explicit_native_asset_id;
  de.pq_slh_pk = slh_pk;

  currency::transaction tx{};
  tx.version = TRANSACTION_VERSION_POST_HF4;
  std::set<uint16_t> hints;
  crypto::scalar_t asset_mask{}, amount_mask{};
  crypto::point_t blinded_id{}, amount_commitment{};
  currency::finalized_tx result{};
  crypto::secret_key tx_sec = currency::keypair::generate().sec;

  ASSERT_TRUE(currency::construct_tx_out(de, tx_sec, 0, tx, hints, acc.get_keys(),
    asset_mask, amount_mask, blinded_id, amount_commitment, result, CURRENCY_TO_KEY_OUT_RELAXED));
  ASSERT_EQ(1u, tx.vout.size());
  ASSERT_TRUE(tx.vout[0].type() == typeid(currency::tx_out_pq));
  const auto& op = boost::get<currency::tx_out_pq>(tx.vout[0]);
  EXPECT_EQ(12345u, op.amount);
  EXPECT_EQ(0, std::memcmp(&op.slh_pk, &slh_pk, sizeof(slh_pk)));
  EXPECT_TRUE(amount_commitment == crypto::c_point_0);
  EXPECT_TRUE(blinded_id == currency::native_coin_asset_id_pt);
  EXPECT_TRUE(currency::tx_all_outs_are_pq(tx));
}

TEST(hf10_hf12_pq, hardfork_height_constants_testnet_order)
{
#if defined(TESTNET)
  EXPECT_LT(ZANO_HARDFORK_09_AFTER_HEIGHT, ZANO_HARDFORK_10_AFTER_HEIGHT);
  EXPECT_LT(ZANO_HARDFORK_10_AFTER_HEIGHT, ZANO_HARDFORK_11_AFTER_HEIGHT);
  EXPECT_LT(ZANO_HARDFORK_11_AFTER_HEIGHT, ZANO_HARDFORK_12_AFTER_HEIGHT);
  EXPECT_EQ(16000u, ZANO_HARDFORK_09_AFTER_HEIGHT);
  EXPECT_EQ(17000u, ZANO_HARDFORK_10_AFTER_HEIGHT);
  EXPECT_EQ(18000u, ZANO_HARDFORK_11_AFTER_HEIGHT);
  EXPECT_EQ(20000u, ZANO_HARDFORK_12_AFTER_HEIGHT);
#else
  EXPECT_EQ(CURRENCY_MAX_BLOCK_NUMBER, ZANO_HARDFORK_10_AFTER_HEIGHT);
  EXPECT_EQ(CURRENCY_MAX_BLOCK_NUMBER, ZANO_HARDFORK_11_AFTER_HEIGHT);
  EXPECT_EQ(CURRENCY_MAX_BLOCK_NUMBER, ZANO_HARDFORK_12_AFTER_HEIGHT);
#endif
  EXPECT_EQ(13, ZANO_HARDFORKS_TOTAL);
}
