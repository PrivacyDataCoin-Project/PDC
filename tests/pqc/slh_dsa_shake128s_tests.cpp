#include <cctype>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include <openssl/core_names.h>
#include <openssl/evp.h>
#include "gtest/gtest.h"

#include "fixtures/slh_dsa_shake128s_siggen_tc214.h"

namespace
{
  using key_context = std::unique_ptr<EVP_PKEY_CTX, decltype(&EVP_PKEY_CTX_free)>;
  using key_handle = std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)>;
  using signature_algorithm = std::unique_ptr<EVP_SIGNATURE, decltype(&EVP_SIGNATURE_free)>;

  constexpr const char* kAlgorithm = "SLH-DSA-SHAKE-128s";

  std::vector<unsigned char> from_hex(const char* hex)
  {
    std::string compact;
    for (const char* p = hex; *p; ++p)
    {
      if (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t' || *p == '"')
        continue;
      compact.push_back(static_cast<char>(tolower(*p)));
    }
    EXPECT_EQ(compact.size() % 2, 0u);
    std::vector<unsigned char> out(compact.size() / 2);
    auto nibble = [](char c) -> int {
      if (c >= '0' && c <= '9') return c - '0';
      if (c >= 'a' && c <= 'f') return c - 'a' + 10;
      return -1;
    };
    for (size_t i = 0; i < out.size(); ++i)
    {
      int hi = nibble(compact[2 * i]);
      int lo = nibble(compact[2 * i + 1]);
      EXPECT_GE(hi, 0);
      EXPECT_GE(lo, 0);
      out[i] = static_cast<unsigned char>((hi << 4) | lo);
    }
    return out;
  }

  key_handle load_secret(const std::vector<unsigned char>& sk)
  {
    key_context context(EVP_PKEY_CTX_new_from_name(nullptr, kAlgorithm, nullptr), EVP_PKEY_CTX_free);
    if (!context || EVP_PKEY_fromdata_init(context.get()) != 1)
      return key_handle(nullptr, EVP_PKEY_free);
    OSSL_PARAM params[] = {
      OSSL_PARAM_construct_octet_string(OSSL_PKEY_PARAM_PRIV_KEY, const_cast<unsigned char*>(sk.data()), sk.size()),
      OSSL_PARAM_construct_end()
    };
    EVP_PKEY* key = nullptr;
    if (EVP_PKEY_fromdata(context.get(), &key, EVP_PKEY_KEYPAIR, params) != 1)
      return key_handle(nullptr, EVP_PKEY_free);
    return key_handle(key, EVP_PKEY_free);
  }

  key_handle load_public(const std::vector<unsigned char>& pk)
  {
    key_context context(EVP_PKEY_CTX_new_from_name(nullptr, kAlgorithm, nullptr), EVP_PKEY_CTX_free);
    if (!context || EVP_PKEY_fromdata_init(context.get()) != 1)
      return key_handle(nullptr, EVP_PKEY_free);
    OSSL_PARAM params[] = {
      OSSL_PARAM_construct_octet_string(OSSL_PKEY_PARAM_PUB_KEY, const_cast<unsigned char*>(pk.data()), pk.size()),
      OSSL_PARAM_construct_end()
    };
    EVP_PKEY* key = nullptr;
    if (EVP_PKEY_fromdata(context.get(), &key, EVP_PKEY_KEYPAIR, params) != 1)
      return key_handle(nullptr, EVP_PKEY_free);
    return key_handle(key, EVP_PKEY_free);
  }
}

TEST(pqc_slh_dsa_shake128s, nist_acvp_deterministic_external_pure_siggen_tc214)
{
  const auto sk = from_hex(kSlhDsaShake128sSkHex);
  const auto pk = from_hex(kSlhDsaShake128sPkHex);
  const auto msg = from_hex(kSlhDsaShake128sMsgHex);
  const auto ctx = from_hex(kSlhDsaShake128sCtxHex);
  const auto expected_sig = from_hex(kSlhDsaShake128sSigHex);
  ASSERT_EQ(sk.size(), 64u);
  ASSERT_EQ(pk.size(), 32u);
  ASSERT_EQ(expected_sig.size(), 7856u);

  key_handle secret = load_secret(sk);
  ASSERT_NE(secret, nullptr) << "OpenSSL SLH-DSA-SHAKE-128s provider is unavailable";
  signature_algorithm algorithm(EVP_SIGNATURE_fetch(nullptr, kAlgorithm, nullptr), EVP_SIGNATURE_free);
  ASSERT_NE(algorithm, nullptr);

  key_context sign_ctx(EVP_PKEY_CTX_new_from_pkey(nullptr, secret.get(), nullptr), EVP_PKEY_CTX_free);
  ASSERT_NE(sign_ctx, nullptr);
  int deterministic = 1;
  OSSL_PARAM params[] = {
    OSSL_PARAM_construct_octet_string(OSSL_SIGNATURE_PARAM_CONTEXT_STRING,
                                      const_cast<unsigned char*>(ctx.data()), ctx.size()),
    OSSL_PARAM_construct_int(OSSL_SIGNATURE_PARAM_DETERMINISTIC, &deterministic),
    OSSL_PARAM_construct_end()
  };
  ASSERT_EQ(EVP_PKEY_sign_message_init(sign_ctx.get(), algorithm.get(), params), 1);
  std::vector<unsigned char> signature(7856);
  size_t signature_len = signature.size();
  ASSERT_EQ(EVP_PKEY_sign(sign_ctx.get(), signature.data(), &signature_len, msg.data(), msg.size()), 1);
  ASSERT_EQ(signature_len, signature.size());
  EXPECT_EQ(signature, expected_sig);

  key_handle pub = load_public(pk);
  ASSERT_NE(pub, nullptr);
  key_context verify_ctx(EVP_PKEY_CTX_new_from_pkey(nullptr, pub.get(), nullptr), EVP_PKEY_CTX_free);
  ASSERT_NE(verify_ctx, nullptr);
  OSSL_PARAM verify_params[] = {
    OSSL_PARAM_construct_octet_string(OSSL_SIGNATURE_PARAM_CONTEXT_STRING,
                                      const_cast<unsigned char*>(ctx.data()), ctx.size()),
    OSSL_PARAM_construct_end()
  };
  ASSERT_EQ(EVP_PKEY_verify_message_init(verify_ctx.get(), algorithm.get(), verify_params), 1);
  EXPECT_EQ(EVP_PKEY_verify(verify_ctx.get(), expected_sig.data(), expected_sig.size(), msg.data(), msg.size()), 1);
}
