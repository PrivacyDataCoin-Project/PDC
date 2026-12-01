#pragma once

#include <array>
#include <string>
#include <vector>

namespace tools
{
  namespace wallet_file_crypto
  {
    using salt_type = std::array<unsigned char, 16>;
    using nonce_type = std::array<unsigned char, 12>;
    using tag_type = std::array<unsigned char, 16>;
    using key_type = std::array<unsigned char, 32>;

    void generate_salt(salt_type& salt);
    void generate_nonce(nonce_type& nonce);
    void derive_body_key(const std::string& password, const salt_type& salt, key_type& key);

    void encrypt_keys(const std::string& password,
                      const salt_type& salt,
                      const nonce_type& nonce,
                      const std::string& plaintext,
                      std::string& ciphertext,
                      tag_type& tag);

    bool decrypt_keys(const std::string& password,
                      const salt_type& salt,
                      const nonce_type& nonce,
                      const std::string& ciphertext,
                      const tag_type& tag,
                      std::string& plaintext);
  }
}
