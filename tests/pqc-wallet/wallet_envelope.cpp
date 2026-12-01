#include "wallet_envelope.h"

#include <algorithm>
#include <array>
#include <memory>
#include <stdexcept>

#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>

namespace pdc_wallet_experiment
{
  namespace
  {
    constexpr std::array<std::uint8_t, 8> magic = {'P', 'D', 'C', 'E', 'X', 'P', 'W', 1};
    constexpr std::size_t salt_size = 16;
    constexpr std::size_t nonce_size = 12;
    constexpr std::size_t tag_size = 16;
    constexpr std::size_t header_size = magic.size() + salt_size + nonce_size;
    constexpr std::size_t max_plaintext_size = 64 * 1024 * 1024;
    constexpr std::uint64_t scrypt_n = 32768;
    constexpr std::uint64_t scrypt_r = 8;
    constexpr std::uint64_t scrypt_p = 1;
    constexpr std::uint64_t scrypt_max_memory = 64 * 1024 * 1024;

    struct secret_key
    {
      std::array<unsigned char, 32> value{};
      ~secret_key() { OPENSSL_cleanse(value.data(), value.size()); }
    };

    struct wipe_bytes
    {
      bytes& value;
      ~wipe_bytes()
      {
        if (!value.empty())
          OPENSSL_cleanse(value.data(), value.size());
      }
    };

    using cipher_context = std::unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)>;

    void require(bool result, const char* message)
    {
      if (!result)
        throw std::runtime_error(message);
    }

    void derive_key(const std::string& password, const unsigned char* salt, secret_key& key)
    {
      require(EVP_PBE_scrypt(password.data(), password.size(), salt, salt_size,
                             scrypt_n, scrypt_r, scrypt_p, scrypt_max_memory,
                             key.value.data(), key.value.size()) == 1,
              "scrypt key derivation failed");
    }
  }

  bytes seal(const bytes& plaintext, const std::string& password)
  {
    if (plaintext.size() > max_plaintext_size)
      throw std::length_error("experimental wallet envelope exceeds size limit");

    bytes envelope(header_size + plaintext.size() + tag_size);
    std::copy(magic.begin(), magic.end(), envelope.begin());
    unsigned char* const salt = envelope.data() + magic.size();
    unsigned char* const nonce = salt + salt_size;
    require(RAND_bytes(salt, salt_size) == 1 && RAND_bytes(nonce, nonce_size) == 1,
            "wallet envelope random generation failed");

    secret_key key;
    derive_key(password, salt, key);
    cipher_context context(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);
    require(context != nullptr, "wallet envelope cipher allocation failed");
    require(EVP_EncryptInit_ex(context.get(), EVP_aes_256_gcm(), nullptr, key.value.data(), nonce) == 1,
            "wallet envelope cipher initialization failed");
    int size = 0;
    require(EVP_EncryptUpdate(context.get(), nullptr, &size, envelope.data(), header_size) == 1,
            "wallet envelope authentication failed");
    int written = 0;
    if (!plaintext.empty())
      require(EVP_EncryptUpdate(context.get(), envelope.data() + header_size, &written,
                                plaintext.data(), static_cast<int>(plaintext.size())) == 1,
              "wallet envelope encryption failed");
    int final_size = 0;
    require(EVP_EncryptFinal_ex(context.get(), envelope.data() + header_size + written, &final_size) == 1,
            "wallet envelope encryption finalization failed");
    require(static_cast<std::size_t>(written + final_size) == plaintext.size(),
            "wallet envelope unexpected ciphertext length");
    require(EVP_CIPHER_CTX_ctrl(context.get(), EVP_CTRL_GCM_GET_TAG, tag_size,
                               envelope.data() + header_size + plaintext.size()) == 1,
            "wallet envelope tag generation failed");
    return envelope;
  }

  bool open(const bytes& envelope, const std::string& password, bytes& plaintext)
  {
    if (envelope.size() < header_size + tag_size ||
        envelope.size() > header_size + max_plaintext_size + tag_size ||
        !std::equal(magic.begin(), magic.end(), envelope.begin()))
      return false;

    const unsigned char* const salt = envelope.data() + magic.size();
    const unsigned char* const nonce = salt + salt_size;
    const std::size_t ciphertext_size = envelope.size() - header_size - tag_size;
    secret_key key;
    derive_key(password, salt, key);
    cipher_context context(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);
    require(context != nullptr, "wallet envelope cipher allocation failed");
    require(EVP_DecryptInit_ex(context.get(), EVP_aes_256_gcm(), nullptr, key.value.data(), nonce) == 1,
            "wallet envelope cipher initialization failed");
    int size = 0;
    require(EVP_DecryptUpdate(context.get(), nullptr, &size, envelope.data(), header_size) == 1,
            "wallet envelope authentication failed");
    bytes candidate(ciphertext_size + EVP_MAX_BLOCK_LENGTH);
    wipe_bytes wipe_candidate{candidate};
    int written = 0;
    if (ciphertext_size != 0)
      require(EVP_DecryptUpdate(context.get(), candidate.data(), &written,
                                envelope.data() + header_size, static_cast<int>(ciphertext_size)) == 1,
              "wallet envelope decryption failed");
    std::array<unsigned char, tag_size> tag{};
    std::copy(envelope.end() - tag_size, envelope.end(), tag.begin());
    require(EVP_CIPHER_CTX_ctrl(context.get(), EVP_CTRL_GCM_SET_TAG, tag_size, tag.data()) == 1,
            "wallet envelope tag initialization failed");
    int final_size = 0;
    if (EVP_DecryptFinal_ex(context.get(), candidate.data() + written, &final_size) != 1)
      return false;
    candidate.resize(written + final_size);
    plaintext.swap(candidate);
    return true;
  }
}
