// Copyright (c) 2026 PrivacyDataCoin Project
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "pq_tx.h"

#include <cstring>
#include <vector>

#include <openssl/evp.h>
#include <openssl/hmac.h>

#include "crypto/crypto.h"
#include "crypto/hash.h"
#include "currency_config.h"
#include "serialization/binary_utils.h"

namespace currency
{
  namespace
  {
    crypto::hash hash_concat(const void* a, size_t a_len, const void* b, size_t b_len, const void* c = nullptr, size_t c_len = 0) noexcept
    {
      std::string buf;
      buf.reserve(a_len + b_len + c_len);
      buf.append(reinterpret_cast<const char*>(a), a_len);
      buf.append(reinterpret_cast<const char*>(b), b_len);
      if (c && c_len)
        buf.append(reinterpret_cast<const char*>(c), c_len);
      return crypto::cn_fast_hash(buf.data(), buf.size());
    }
  }

  crypto::hash make_pq_out_script_root(const crypto::public_key& classical_pk,
                                       const crypto::slh_dsa_public_key& slh_pk) noexcept
  {
    return hash_concat(crypto::PQ_OUT_SCRIPT_DOMAIN, sizeof(crypto::PQ_OUT_SCRIPT_DOMAIN),
                       &classical_pk, sizeof(classical_pk),
                       &slh_pk, sizeof(slh_pk));
  }

  bool fill_tx_out_pq(tx_out_pq& out,
                      uint64_t amount,
                      const crypto::public_key& classical_pk,
                      const crypto::slh_dsa_public_key& slh_pk) noexcept
  {
    out.amount = amount;
    out.classical_pk = classical_pk;
    out.slh_pk = slh_pk;
    out.script_root = make_pq_out_script_root(classical_pk, slh_pk);
    return true;
  }

  crypto::hash make_pq_tx_digest(const crypto::hash& tx_prefix_hash,
                                 const crypto::hash& network_id) noexcept
  {
    return hash_concat(PQ_TX_DIGEST_DOMAIN, sizeof(PQ_TX_DIGEST_DOMAIN),
                       &network_id, sizeof(network_id),
                       &tx_prefix_hash, sizeof(tx_prefix_hash));
  }

  bool verify_txin_pq_hybrid(const txin_pq& in,
                             const tx_out_pq& referenced_out,
                             const crypto::hash& pq_tx_digest) noexcept
  {
    if (in.amount != referenced_out.amount)
      return false;
    if (make_pq_out_script_root(referenced_out.classical_pk, referenced_out.slh_pk) != referenced_out.script_root)
      return false;

    if (!crypto::check_signature(pq_tx_digest, referenced_out.classical_pk, in.classical_sig))
      return false;

    return crypto::verify_slh_dsa_signature_ex(
      &pq_tx_digest, sizeof(pq_tx_digest),
      crypto::SLH_DSA_DOMAIN_TX_V3, sizeof(crypto::SLH_DSA_DOMAIN_TX_V3),
      referenced_out.slh_pk, in.slh_sig);
  }

  bool verify_txin_pq_slh_only(const txin_pq& in,
                               const tx_out_pq& referenced_out,
                               const crypto::hash& pq_tx_digest) noexcept
  {
    if (in.amount != referenced_out.amount)
      return false;
    if (make_pq_out_script_root(referenced_out.classical_pk, referenced_out.slh_pk) != referenced_out.script_root)
      return false;

    return crypto::verify_slh_dsa_signature_ex(
      &pq_tx_digest, sizeof(pq_tx_digest),
      crypto::SLH_DSA_DOMAIN_TX_V3, sizeof(crypto::SLH_DSA_DOMAIN_TX_V3),
      referenced_out.slh_pk, in.slh_sig);
  }

  bool verify_txin_pq(const txin_pq& in,
                      const tx_out_pq& referenced_out,
                      const crypto::hash& pq_tx_digest,
                      bool hf10_tripwire_active) noexcept
  {
    if (hf10_tripwire_active)
      return verify_txin_pq_slh_only(in, referenced_out, pq_tx_digest);
    return verify_txin_pq_hybrid(in, referenced_out, pq_tx_digest);
  }

  bool sign_txin_pq_hybrid(txin_pq& in,
                           const tx_out_pq& referenced_out,
                           const crypto::hash& pq_tx_digest,
                           const crypto::secret_key& classical_sk,
                           const crypto::slh_dsa_secret_key& slh_sk) noexcept
  {
    in.amount = referenced_out.amount;
    crypto::generate_signature(pq_tx_digest, referenced_out.classical_pk, classical_sk, in.classical_sig);
    if (!crypto::generate_slh_dsa_signature_ex(
          &pq_tx_digest, sizeof(pq_tx_digest),
          crypto::SLH_DSA_DOMAIN_TX_V3, sizeof(crypto::SLH_DSA_DOMAIN_TX_V3),
          slh_sk, in.slh_sig, nullptr, false))
      return false;
    return verify_txin_pq_hybrid(in, referenced_out, pq_tx_digest);
  }

  bool sign_txin_pq_slh_only(txin_pq& in,
                             const tx_out_pq& referenced_out,
                             const crypto::hash& pq_tx_digest,
                             const crypto::slh_dsa_secret_key& slh_sk) noexcept
  {
    in.amount = referenced_out.amount;
    std::memset(&in.classical_sig, 0, sizeof(in.classical_sig));
    if (!crypto::generate_slh_dsa_signature_ex(
          &pq_tx_digest, sizeof(pq_tx_digest),
          crypto::SLH_DSA_DOMAIN_TX_V3, sizeof(crypto::SLH_DSA_DOMAIN_TX_V3),
          slh_sk, in.slh_sig, nullptr, false))
      return false;
    return verify_txin_pq_slh_only(in, referenced_out, pq_tx_digest);
  }

  bool derive_slh_seed_from_spend_seed(const crypto::secret_key& spend_seed,
                                       crypto::slh_dsa_seed& out_seed) noexcept
  {
    // HKDF-Extract(salt="", IKM=spend_seed) then HKDF-Expand to 48 bytes.
    static const unsigned char salt[1] = {0};
    unsigned char prk[EVP_MAX_MD_SIZE] = {};
    unsigned int prk_len = 0;
    if (HMAC(EVP_sha256(), salt, 0, reinterpret_cast<const unsigned char*>(&spend_seed), sizeof(spend_seed), prk, &prk_len) == nullptr)
      return false;

    // Expand: T(1) = HMAC(PRK, info || 0x01)
    const size_t info_len = sizeof(PQ_SLH_SEED_HKDF_INFO) - 1;
    unsigned char info_block[sizeof(PQ_SLH_SEED_HKDF_INFO)];
    std::memcpy(info_block, PQ_SLH_SEED_HKDF_INFO, info_len);
    info_block[info_len] = 0x01;
    unsigned char t1[EVP_MAX_MD_SIZE] = {};
    unsigned int t1_len = 0;
    if (HMAC(EVP_sha256(), prk, prk_len, info_block, info_len + 1, t1, &t1_len) == nullptr)
      return false;

    // T(2) for remaining bytes
    unsigned char info2[EVP_MAX_MD_SIZE + sizeof(PQ_SLH_SEED_HKDF_INFO)];
    std::memcpy(info2, t1, t1_len);
    std::memcpy(info2 + t1_len, PQ_SLH_SEED_HKDF_INFO, info_len);
    info2[t1_len + info_len] = 0x02;
    unsigned char t2[EVP_MAX_MD_SIZE] = {};
    unsigned int t2_len = 0;
    if (HMAC(EVP_sha256(), prk, prk_len, info2, t1_len + info_len + 1, t2, &t2_len) == nullptr)
      return false;

    if (t1_len < 32 || t2_len < 16)
      return false;
    std::memcpy(out_seed.data, t1, 32);
    std::memcpy(out_seed.data + 32, t2, 16);
    OPENSSL_cleanse(prk, sizeof(prk));
    OPENSSL_cleanse(t1, sizeof(t1));
    OPENSSL_cleanse(t2, sizeof(t2));
    return true;
  }

  bool tx_contains_pq_types(const transaction& tx) noexcept
  {
    for (const auto& in : tx.vin)
      if (in.type() == typeid(txin_pq))
        return true;
    for (const auto& out : tx.vout)
      if (out.type() == typeid(tx_out_pq))
        return true;
    return false;
  }

  uint64_t pq_slh_fee_surcharge(const transaction& tx) noexcept
  {
    uint64_t n = 0;
    for (const auto& in : tx.vin)
      if (in.type() == typeid(txin_pq))
        ++n;
    return n * CURRENCY_PQ_SLH_FEE_PER_INPUT;
  }

  bool tx_all_outs_are_pq(const transaction& tx) noexcept
  {
    if (tx.vout.empty())
      return false;
    for (const auto& out : tx.vout)
      if (out.type() != typeid(tx_out_pq))
        return false;
    return true;
  }

  bool tx_has_legacy_user_input(const transaction& tx) noexcept
  {
    for (const auto& in : tx.vin)
    {
      if (in.type() == typeid(txin_gen) || in.type() == typeid(txin_pq))
        continue;
      return true;
    }
    return false;
  }

  crypto::hash get_pq_network_id_hash() noexcept
  {
#if defined(TESTNET)
    static const char tag[] = "PDC_TESTNET_PQ";
#else
    static const char tag[] = "PDC_MAINNET_PQ";
#endif
    return crypto::cn_fast_hash(tag, sizeof(tag));
  }

  crypto::hash get_pq_unsigned_tx_prefix_hash(const transaction& tx)
  {
    transaction_prefix local = static_cast<const transaction_prefix&>(tx);
    for (auto& in_v : local.vin)
    {
      if (in_v.type() == typeid(txin_pq))
      {
        txin_pq& in = boost::get<txin_pq>(in_v);
        std::memset(&in.classical_sig, 0, sizeof(in.classical_sig));
        std::memset(&in.slh_sig, 0, sizeof(in.slh_sig));
      }
    }
    std::string bd;
    if (!t_serializable_object_to_blob(local, bd))
      return null_hash;
    return crypto::cn_fast_hash(bd.data(), bd.size());
  }
}
