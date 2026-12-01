#include "gtest/gtest.h"

#include "common/wallet_aead_stream.h"
#include "common/wallet_file_crypto.h"

#include <boost/iostreams/filtering_stream.hpp>

#include <openssl/crypto.h>

#include <sstream>

TEST(wallet_file_crypto, encrypts_and_authenticates_wallet_keys)
{
  const std::string plaintext("wallet key data\0with binary", 27);
  const std::string password = "test password";
  tools::wallet_file_crypto::salt_type salt;
  tools::wallet_file_crypto::nonce_type nonce;
  tools::wallet_file_crypto::tag_type tag;
  tools::wallet_file_crypto::generate_salt(salt);
  tools::wallet_file_crypto::generate_nonce(nonce);

  std::string ciphertext;
  tools::wallet_file_crypto::encrypt_keys(password, salt, nonce, plaintext, ciphertext, tag);
  ASSERT_NE(ciphertext, plaintext);

  std::string recovered;
  ASSERT_TRUE(tools::wallet_file_crypto::decrypt_keys(password, salt, nonce, ciphertext, tag, recovered));
  EXPECT_EQ(recovered, plaintext);

  recovered = "unchanged";
  EXPECT_FALSE(tools::wallet_file_crypto::decrypt_keys("wrong password", salt, nonce, ciphertext, tag, recovered));
  EXPECT_EQ(recovered, "unchanged");
}

TEST(wallet_file_crypto, rejects_modified_ciphertext_and_metadata)
{
  const std::string plaintext = "wallet key data";
  const std::string password = "test password";
  tools::wallet_file_crypto::salt_type salt;
  tools::wallet_file_crypto::nonce_type nonce;
  tools::wallet_file_crypto::tag_type tag;
  tools::wallet_file_crypto::generate_salt(salt);
  tools::wallet_file_crypto::generate_nonce(nonce);

  std::string ciphertext;
  tools::wallet_file_crypto::encrypt_keys(password, salt, nonce, plaintext, ciphertext, tag);
  ASSERT_FALSE(ciphertext.empty());

  std::string recovered;
  std::string changed_ciphertext = ciphertext;
  changed_ciphertext[0] ^= 1;
  EXPECT_FALSE(tools::wallet_file_crypto::decrypt_keys(password, salt, nonce, changed_ciphertext, tag, recovered));

  auto changed_tag = tag;
  changed_tag[0] ^= 1;
  EXPECT_FALSE(tools::wallet_file_crypto::decrypt_keys(password, salt, nonce, ciphertext, changed_tag, recovered));

  auto changed_salt = salt;
  changed_salt[0] ^= 1;
  EXPECT_FALSE(tools::wallet_file_crypto::decrypt_keys(password, changed_salt, nonce, ciphertext, tag, recovered));
}

TEST(wallet_file_crypto, supports_empty_and_randomized_key_data)
{
  const std::string password = "test password";
  tools::wallet_file_crypto::salt_type salt_a, salt_b;
  tools::wallet_file_crypto::nonce_type nonce_a, nonce_b;
  tools::wallet_file_crypto::tag_type tag_a, tag_b;
  tools::wallet_file_crypto::generate_salt(salt_a);
  tools::wallet_file_crypto::generate_salt(salt_b);
  tools::wallet_file_crypto::generate_nonce(nonce_a);
  tools::wallet_file_crypto::generate_nonce(nonce_b);

  std::string cipher_a, cipher_b;
  tools::wallet_file_crypto::encrypt_keys(password, salt_a, nonce_a, "", cipher_a, tag_a);
  tools::wallet_file_crypto::encrypt_keys(password, salt_b, nonce_b, "", cipher_b, tag_b);
  EXPECT_TRUE(cipher_a.empty());
  EXPECT_TRUE(cipher_b.empty());
  EXPECT_NE(salt_a, salt_b);
  EXPECT_NE(nonce_a, nonce_b);
  EXPECT_NE(tag_a, tag_b);

  std::string recovered = "not empty";
  ASSERT_TRUE(tools::wallet_file_crypto::decrypt_keys(password, salt_a, nonce_a, cipher_a, tag_a, recovered));
  EXPECT_TRUE(recovered.empty());
}

TEST(wallet_file_crypto, derives_body_key_from_password_and_salt)
{
  tools::wallet_file_crypto::salt_type salt;
  tools::wallet_file_crypto::generate_salt(salt);
  tools::wallet_file_crypto::key_type body_key{};
  tools::wallet_file_crypto::derive_body_key("test password", salt, body_key);
  tools::wallet_file_crypto::key_type repeated_key{};
  tools::wallet_file_crypto::derive_body_key("test password", salt, repeated_key);
  EXPECT_EQ(body_key, repeated_key);
  tools::wallet_file_crypto::key_type wrong_password_key{};
  tools::wallet_file_crypto::derive_body_key("wrong password", salt, wrong_password_key);
  EXPECT_NE(body_key, wrong_password_key);
  OPENSSL_cleanse(body_key.data(), body_key.size());
  OPENSSL_cleanse(repeated_key.data(), repeated_key.size());
  OPENSSL_cleanse(wrong_password_key.data(), wrong_password_key.size());
}

TEST(wallet_file_crypto, authenticates_streamed_wallet_body_and_rejects_tampering)
{
  const std::string password = "test password";
  tools::wallet_file_crypto::salt_type salt;
  tools::wallet_file_crypto::nonce_type nonce;
  tools::wallet_file_crypto::generate_salt(salt);
  tools::wallet_file_crypto::generate_nonce(nonce);

  const std::string plaintext(70000, 'x');
  std::stringstream storage;
  {
    tools::wallet_aead_out_filter filter(password, salt, nonce);
    boost::iostreams::filtering_ostream out;
    out.push(filter);
    out.push(storage);
    out.write(plaintext.data(), static_cast<std::streamsize>(plaintext.size()));
    out.flush();
    ASSERT_TRUE(out.good());

    std::stringstream duplicate_storage;
    boost::iostreams::filtering_ostream duplicate_out;
    duplicate_out.push(filter);
    duplicate_out.push(duplicate_storage);
    bool duplicate_rejected = false;
    try
    {
      duplicate_out.write("duplicate", 9);
      duplicate_out.flush();
    }
    catch (const std::exception&)
    {
      duplicate_rejected = true;
    }
    EXPECT_TRUE(duplicate_rejected || duplicate_out.fail());
  }
  const std::string encrypted = storage.str();
  ASSERT_GT(encrypted.size(), plaintext.size());

  std::stringstream valid_source(encrypted);
  tools::wallet_aead_in_filter decrypt_filter(password, salt, nonce);
  boost::iostreams::filtering_istream in;
  in.push(decrypt_filter);
  in.push(valid_source);
  std::string recovered((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  EXPECT_EQ(recovered, plaintext);

  std::string modified = encrypted;
  modified[4] ^= 1;
  std::stringstream modified_source(modified);
  tools::wallet_aead_in_filter modified_filter(password, salt, nonce);
  boost::iostreams::filtering_istream modified_in;
  modified_in.push(modified_filter);
  modified_in.push(modified_source);
  EXPECT_THROW({
    std::string discard((std::istreambuf_iterator<char>(modified_in)), std::istreambuf_iterator<char>());
  }, std::exception);

  std::string truncated = encrypted.substr(0, encrypted.size() - 3);
  std::stringstream truncated_source(truncated);
  tools::wallet_aead_in_filter truncated_filter(password, salt, nonce);
  boost::iostreams::filtering_istream truncated_in;
  truncated_in.push(truncated_filter);
  truncated_in.push(truncated_source);
  EXPECT_THROW({
    std::string discard((std::istreambuf_iterator<char>(truncated_in)), std::istreambuf_iterator<char>());
  }, std::exception);

  std::stringstream extended_source(encrypted + "x");
  tools::wallet_aead_in_filter extended_filter(password, salt, nonce);
  boost::iostreams::filtering_istream extended_in;
  extended_in.push(extended_filter);
  extended_in.push(extended_source);
  EXPECT_THROW({
    std::string discard((std::istreambuf_iterator<char>(extended_in)), std::istreambuf_iterator<char>());
  }, std::exception);
}
