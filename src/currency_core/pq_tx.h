// Copyright (c) 2026 PrivacyDataCoin Project
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.
#pragma once

#include "currency_basic.h"
#include "crypto/pq.h"

namespace currency
{
  static constexpr const char PQ_TX_DIGEST_DOMAIN[] = "PDC_HDS_PQ_TX_V3_";
  static constexpr const char PQ_SLH_SEED_HKDF_INFO[] = "PDC_PQ_SLH_SEED_v1";

  crypto::hash make_pq_out_script_root(const crypto::public_key& classical_pk,
                                       const crypto::slh_dsa_public_key& slh_pk) noexcept;

  bool fill_tx_out_pq(tx_out_pq& out,
                      uint64_t amount,
                      const crypto::public_key& classical_pk,
                      const crypto::slh_dsa_public_key& slh_pk) noexcept;

  // Digest over a canonical prefix blob (caller supplies serialized prefix without sig fields).
  crypto::hash make_pq_tx_digest(const crypto::hash& tx_prefix_hash,
                                 const crypto::hash& network_id) noexcept;

  bool verify_txin_pq_hybrid(const txin_pq& in,
                             const tx_out_pq& referenced_out,
                             const crypto::hash& pq_tx_digest) noexcept;

  // HF10+ tripwire: SLH-DSA only (classical signature ignored).
  bool verify_txin_pq_slh_only(const txin_pq& in,
                               const tx_out_pq& referenced_out,
                               const crypto::hash& pq_tx_digest) noexcept;

  // hf10_tripwire_active: false => hybrid AND; true => SLH-only.
  bool verify_txin_pq(const txin_pq& in,
                      const tx_out_pq& referenced_out,
                      const crypto::hash& pq_tx_digest,
                      bool hf10_tripwire_active) noexcept;

  bool sign_txin_pq_hybrid(txin_pq& in,
                           const tx_out_pq& referenced_out,
                           const crypto::hash& pq_tx_digest,
                           const crypto::secret_key& classical_sk,
                           const crypto::slh_dsa_secret_key& slh_sk) noexcept;

  bool sign_txin_pq_slh_only(txin_pq& in,
                             const tx_out_pq& referenced_out,
                             const crypto::hash& pq_tx_digest,
                             const crypto::slh_dsa_secret_key& slh_sk) noexcept;

  bool tx_all_outs_are_pq(const transaction& tx) noexcept;
  bool tx_has_legacy_user_input(const transaction& tx) noexcept;

  // HKDF-SHA256 style expansion via OpenSSL EVP_KDF or HMAC chain fallback.
  bool derive_slh_seed_from_spend_seed(const crypto::secret_key& spend_seed,
                                       crypto::slh_dsa_seed& out_seed) noexcept;

  bool tx_contains_pq_types(const transaction& tx) noexcept;
  uint64_t pq_slh_fee_surcharge(const transaction& tx) noexcept;

  // Prefix hash for hybrid PQ signing: zeros embedded PQ signatures before hashing.
  crypto::hash get_pq_unsigned_tx_prefix_hash(const transaction& tx);

  crypto::hash get_pq_network_id_hash() noexcept;
}
