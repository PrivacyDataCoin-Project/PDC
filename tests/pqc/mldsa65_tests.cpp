#include <array>
#include <memory>
#include <string>
#include <vector>

#include <openssl/core_names.h>
#include <openssl/evp.h>
#include "gtest/gtest.h"

namespace
{
  using key_context = std::unique_ptr<EVP_PKEY_CTX, decltype(&EVP_PKEY_CTX_free)>;
  using key_handle = std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)>;
  using signature_algorithm = std::unique_ptr<EVP_SIGNATURE, decltype(&EVP_SIGNATURE_free)>;

  key_handle generate_key()
  {
    key_context context(EVP_PKEY_CTX_new_from_name(nullptr, "ML-DSA-65", nullptr), EVP_PKEY_CTX_free);
    if (!context || EVP_PKEY_keygen_init(context.get()) <= 0)
      return key_handle(nullptr, EVP_PKEY_free);

    EVP_PKEY* key = nullptr;
    if (EVP_PKEY_generate(context.get(), &key) <= 0)
      return key_handle(nullptr, EVP_PKEY_free);

    return key_handle(key, EVP_PKEY_free);
  }
}

TEST(pqc_mldsa65, nist_acvp_key_generation_vector)
{
  // NIST ACVP ML-DSA-keyGen-FIPS204, tcId26; compare SHA-256 of the full public key.
  std::array<unsigned char, 32> seed = {
    0x8a, 0xb6, 0x44, 0x8b, 0xf5, 0x8f, 0x89, 0x7d, 0x52, 0x8a, 0x8d, 0xe9, 0xf8, 0xe5, 0x93, 0x29,
    0xac, 0x92, 0x9a, 0x9c, 0xde, 0x7e, 0xdf, 0x3e, 0x27, 0xe0, 0x1b, 0xc9, 0xef, 0x12, 0x8a, 0x67
  };
  const std::array<unsigned char, 32> expected = {
    0xb0, 0xcc, 0x1d, 0x64, 0x64, 0xe1, 0x52, 0x8a, 0x47, 0x81, 0x08, 0xd4, 0xbe, 0x94, 0xbe, 0x4a,
    0xca, 0x4c, 0x7a, 0xe6, 0x9d, 0x95, 0x95, 0xb1, 0xe6, 0xb7, 0x52, 0x71, 0x34, 0x42, 0x02, 0x2a
  };
  key_context context(EVP_PKEY_CTX_new_from_name(nullptr, "ML-DSA-65", nullptr), EVP_PKEY_CTX_free);
  ASSERT_NE(context, nullptr);
  ASSERT_EQ(EVP_PKEY_keygen_init(context.get()), 1);
  OSSL_PARAM params[] = {
    OSSL_PARAM_construct_octet_string(OSSL_PKEY_PARAM_ML_DSA_SEED, seed.data(), seed.size()),
    OSSL_PARAM_construct_end()
  };
  ASSERT_EQ(EVP_PKEY_CTX_set_params(context.get(), params), 1);
  EVP_PKEY* raw_key = nullptr;
  ASSERT_EQ(EVP_PKEY_generate(context.get(), &raw_key), 1);
  key_handle key(raw_key, EVP_PKEY_free);

  std::vector<unsigned char> public_bytes(1952);
  size_t public_size = 0;
  ASSERT_EQ(EVP_PKEY_get_octet_string_param(key.get(), OSSL_PKEY_PARAM_PUB_KEY,
                                           public_bytes.data(), public_bytes.size(), &public_size), 1);
  ASSERT_EQ(public_size, public_bytes.size());
  std::array<unsigned char, 32> digest{};
  size_t digest_size = 0;
  ASSERT_EQ(EVP_Q_digest(nullptr, "SHA256", nullptr, public_bytes.data(), public_bytes.size(),
                         digest.data(), &digest_size), 1);
  ASSERT_EQ(digest_size, digest.size());
  EXPECT_EQ(digest, expected);
}

TEST(pqc_mldsa65, signs_and_rejects_modified_messages_and_signatures)
{
  key_handle key = generate_key();
  ASSERT_NE(key, nullptr) << "OpenSSL ML-DSA-65 provider is unavailable";
  signature_algorithm algorithm(EVP_SIGNATURE_fetch(nullptr, "ML-DSA-65", nullptr), EVP_SIGNATURE_free);
  ASSERT_NE(algorithm, nullptr) << "OpenSSL ML-DSA-65 signature provider is unavailable";

  std::vector<unsigned char> public_bytes(1952);
  size_t public_size = 0;
  ASSERT_EQ(EVP_PKEY_get_octet_string_param(key.get(), OSSL_PKEY_PARAM_PUB_KEY,
                                           public_bytes.data(), public_bytes.size(), &public_size), 1);
  ASSERT_EQ(public_size, public_bytes.size());
  key_context importer(EVP_PKEY_CTX_new_from_name(nullptr, "ML-DSA-65", nullptr), EVP_PKEY_CTX_free);
  ASSERT_NE(importer, nullptr);
  ASSERT_EQ(EVP_PKEY_fromdata_init(importer.get()), 1);
  OSSL_PARAM params[] = {
    OSSL_PARAM_construct_octet_string(OSSL_PKEY_PARAM_PUB_KEY, public_bytes.data(), public_bytes.size()),
    OSSL_PARAM_construct_end()
  };
  EVP_PKEY* imported_key = nullptr;
  ASSERT_EQ(EVP_PKEY_fromdata(importer.get(), &imported_key, EVP_PKEY_PUBLIC_KEY, params), 1);
  key_handle public_key(imported_key, EVP_PKEY_free);

  const std::string message = "PDC PQ research test vector";
  key_context signer(EVP_PKEY_CTX_new(key.get(), nullptr), EVP_PKEY_CTX_free);
  ASSERT_NE(signer, nullptr);
  ASSERT_EQ(EVP_PKEY_sign_message_init(signer.get(), algorithm.get(), nullptr), 1);

  size_t signature_size = 0;
  ASSERT_EQ(EVP_PKEY_sign(signer.get(), nullptr, &signature_size,
                          reinterpret_cast<const unsigned char*>(message.data()), message.size()), 1);
  ASSERT_EQ(signature_size, 3309u);

  std::vector<unsigned char> signature(signature_size);
  ASSERT_EQ(EVP_PKEY_sign(signer.get(), signature.data(), &signature_size,
                          reinterpret_cast<const unsigned char*>(message.data()), message.size()), 1);
  signature.resize(signature_size);

  const auto verify = [&](EVP_PKEY* verify_key, const std::string& signed_message) {
    key_context verifier(EVP_PKEY_CTX_new(verify_key, nullptr), EVP_PKEY_CTX_free);
    if (!verifier || EVP_PKEY_verify_message_init(verifier.get(), algorithm.get(), nullptr) != 1)
      return -1;
    return EVP_PKEY_verify(verifier.get(), signature.data(), signature.size(),
                           reinterpret_cast<const unsigned char*>(signed_message.data()), signed_message.size());
  };
  EXPECT_EQ(verify(public_key.get(), message), 1);

  std::string altered_message = message;
  altered_message[0] ^= 1;
  EXPECT_EQ(verify(public_key.get(), altered_message), 0);

  key_handle another_key = generate_key();
  ASSERT_NE(another_key, nullptr);
  EXPECT_EQ(verify(another_key.get(), message), 0);

  signature[0] ^= 1;
  EXPECT_EQ(verify(public_key.get(), message), 0);
}
