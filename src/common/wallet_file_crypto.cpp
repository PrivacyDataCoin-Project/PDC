#include "wallet_file_crypto.h"

#include <algorithm>
#include <limits>
#include <stdexcept>

#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>

namespace tools
{
  namespace wallet_file_crypto
  {
    namespace
    {
      constexpr uint64_t scrypt_n = 32768;
      constexpr uint64_t scrypt_r = 8;
      constexpr uint64_t scrypt_p = 1;
      constexpr uint64_t scrypt_max_memory = 64 * 1024 * 1024;
      constexpr char aad_prefix[] = "PDC wallet keys v2";

      struct derived_key
      {
        std::array<unsigned char, 32> bytes{};
        ~derived_key() { OPENSSL_cleanse(bytes.data(), bytes.size()); }
      };

      struct cipher_context
      {
        EVP_CIPHER_CTX* value = EVP_CIPHER_CTX_new();
        ~cipher_context() { EVP_CIPHER_CTX_free(value); }
      };

      struct string_wiper
      {
        explicit string_wiper(std::string& value) : value(value) {}
        ~string_wiper()
        {
          if (!value.empty())
            OPENSSL_cleanse(&value[0], value.size());
        }
        std::string& value;
      };

      void require_crypto(bool ok, const char* message)
      {
        if (!ok)
          throw std::runtime_error(message);
      }

      void derive_key(const std::string& password, const salt_type& salt, unsigned int key_index, derived_key& key)
      {
        std::array<unsigned char, 64> material{};
        if (EVP_PBE_scrypt(password.data(), password.size(), salt.data(), salt.size(),
                           scrypt_n, scrypt_r, scrypt_p, scrypt_max_memory,
                           material.data(), material.size()) != 1)
        {
          OPENSSL_cleanse(material.data(), material.size());
          throw std::runtime_error("wallet key derivation failed");
        }
        if (key_index > 1)
        {
          OPENSSL_cleanse(material.data(), material.size());
          throw std::invalid_argument("invalid wallet subkey index");
        }
        std::copy(material.begin() + key_index * key.bytes.size(),
                  material.begin() + (key_index + 1) * key.bytes.size(),
                  key.bytes.begin());
        OPENSSL_cleanse(material.data(), material.size());
      }

      void authenticate_header(EVP_CIPHER_CTX* context,
                               const salt_type& salt,
                               const nonce_type& nonce,
                               bool decrypt)
      {
        static_assert(sizeof(aad_prefix) - 1 < 32, "wallet AAD prefix is unexpectedly long");
        std::array<unsigned char, sizeof(aad_prefix) - 1 + 16 + 12> aad{};
        size_t offset = 0;
        std::copy(aad_prefix, aad_prefix + sizeof(aad_prefix) - 1, aad.begin());
        offset += sizeof(aad_prefix) - 1;
        std::copy(salt.begin(), salt.end(), aad.begin() + offset);
        offset += salt.size();
        std::copy(nonce.begin(), nonce.end(), aad.begin() + offset);
        int written = 0;
        const int result = decrypt
          ? EVP_DecryptUpdate(context, nullptr, &written, aad.data(), static_cast<int>(aad.size()))
          : EVP_EncryptUpdate(context, nullptr, &written, aad.data(), static_cast<int>(aad.size()));
        require_crypto(result == 1, "wallet key header authentication failed");
      }
    }

    void generate_salt(salt_type& salt)
    {
      require_crypto(RAND_bytes(salt.data(), static_cast<int>(salt.size())) == 1,
                     "wallet salt generation failed");
    }

    void generate_nonce(nonce_type& nonce)
    {
      require_crypto(RAND_bytes(nonce.data(), static_cast<int>(nonce.size())) == 1,
                     "wallet nonce generation failed");
    }

    void derive_body_key(const std::string& password, const salt_type& salt, key_type& key)
    {
      derived_key derived;
      derive_key(password, salt, 1, derived);
      key = derived.bytes;
    }

    void encrypt_keys(const std::string& password,
                      const salt_type& salt,
                      const nonce_type& nonce,
                      const std::string& plaintext,
                      std::string& ciphertext,
                      tag_type& tag)
    {
      if (plaintext.size() > static_cast<size_t>(std::numeric_limits<int>::max()))
        throw std::length_error("wallet key data exceeds encryption limit");

      derived_key key;
      derive_key(password, salt, 0, key);
      cipher_context context;
      require_crypto(context.value != nullptr, "wallet cipher allocation failed");
      require_crypto(EVP_EncryptInit_ex(context.value, EVP_aes_256_gcm(), nullptr, nullptr, nullptr) == 1,
                     "wallet cipher initialization failed");
      require_crypto(EVP_CIPHER_CTX_ctrl(context.value, EVP_CTRL_GCM_SET_IVLEN,
                                         static_cast<int>(nonce.size()), nullptr) == 1,
                     "wallet nonce initialization failed");
      require_crypto(EVP_EncryptInit_ex(context.value, nullptr, nullptr, key.bytes.data(), nonce.data()) == 1,
                     "wallet cipher key initialization failed");
      authenticate_header(context.value, salt, nonce, false);

      ciphertext.resize(plaintext.size() + EVP_MAX_BLOCK_LENGTH);
      int written = 0;
      if (!plaintext.empty())
        require_crypto(EVP_EncryptUpdate(context.value,
                                         reinterpret_cast<unsigned char*>(&ciphertext[0]), &written,
                                         reinterpret_cast<const unsigned char*>(plaintext.data()),
                                         static_cast<int>(plaintext.size())) == 1,
                       "wallet key encryption failed");
      int final_size = 0;
      require_crypto(EVP_EncryptFinal_ex(context.value,
                                         reinterpret_cast<unsigned char*>(&ciphertext[0]) + written,
                                         &final_size) == 1,
                     "wallet key encryption finalization failed");
      ciphertext.resize(static_cast<size_t>(written + final_size));
      require_crypto(EVP_CIPHER_CTX_ctrl(context.value, EVP_CTRL_GCM_GET_TAG,
                                         static_cast<int>(tag.size()), tag.data()) == 1,
                     "wallet authentication tag generation failed");
    }

    bool decrypt_keys(const std::string& password,
                      const salt_type& salt,
                      const nonce_type& nonce,
                      const std::string& ciphertext,
                      const tag_type& tag,
                      std::string& plaintext)
    {
      if (ciphertext.size() > static_cast<size_t>(std::numeric_limits<int>::max()))
        return false;

      derived_key key;
      derive_key(password, salt, 0, key);
      cipher_context context;
      require_crypto(context.value != nullptr, "wallet cipher allocation failed");
      require_crypto(EVP_DecryptInit_ex(context.value, EVP_aes_256_gcm(), nullptr, nullptr, nullptr) == 1,
                     "wallet cipher initialization failed");
      require_crypto(EVP_CIPHER_CTX_ctrl(context.value, EVP_CTRL_GCM_SET_IVLEN,
                                         static_cast<int>(nonce.size()), nullptr) == 1,
                     "wallet nonce initialization failed");
      require_crypto(EVP_DecryptInit_ex(context.value, nullptr, nullptr, key.bytes.data(), nonce.data()) == 1,
                     "wallet cipher key initialization failed");
      authenticate_header(context.value, salt, nonce, true);

      std::string candidate(ciphertext.size() + EVP_MAX_BLOCK_LENGTH, '\0');
      string_wiper wipe_candidate{candidate};
      int written = 0;
      if (!ciphertext.empty())
        require_crypto(EVP_DecryptUpdate(context.value,
                                         reinterpret_cast<unsigned char*>(&candidate[0]), &written,
                                         reinterpret_cast<const unsigned char*>(ciphertext.data()),
                                         static_cast<int>(ciphertext.size())) == 1,
                       "wallet key decryption failed");
      tag_type supplied_tag = tag;
      require_crypto(EVP_CIPHER_CTX_ctrl(context.value, EVP_CTRL_GCM_SET_TAG,
                                         static_cast<int>(supplied_tag.size()), supplied_tag.data()) == 1,
                     "wallet authentication tag initialization failed");
      int final_size = 0;
      if (EVP_DecryptFinal_ex(context.value,
                              reinterpret_cast<unsigned char*>(&candidate[0]) + written,
                              &final_size) != 1)
      {
        OPENSSL_cleanse(&candidate[0], candidate.size());
        return false;
      }
      candidate.resize(static_cast<size_t>(written + final_size));
      plaintext.swap(candidate);
      return true;
    }
  }
}
