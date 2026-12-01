#include "wallet_aead_stream.h"

#include <algorithm>
#include <array>
#include <limits>
#include <stdexcept>
#include <vector>

#include <openssl/crypto.h>
#include <openssl/evp.h>

namespace tools
{
  namespace
  {
    constexpr size_t record_capacity = 64 * 1024;
    constexpr char aad_prefix[] = "PDC wallet body v3";

    struct stream_state
    {
      wallet_file_crypto::key_type key{};
      wallet_file_crypto::salt_type salt{};
      wallet_file_crypto::nonce_type base_nonce{};
      wallet_file_crypto::tag_type previous_tag{};
      uint64_t sequence = 0;
      uint64_t total_bytes = 0;
      bool finalized = false;
      const void* owner = nullptr;
      const void* device = nullptr;

      ~stream_state()
      {
        OPENSSL_cleanse(key.data(), key.size());
        OPENSSL_cleanse(previous_tag.data(), previous_tag.size());
      }
    };

    struct cipher_context
    {
      EVP_CIPHER_CTX* value = EVP_CIPHER_CTX_new();
      ~cipher_context() { EVP_CIPHER_CTX_free(value); }
    };

    void require_crypto(bool ok, const char* message)
    {
      if (!ok)
        throw std::runtime_error(message);
    }

    void claim_stream(stream_state& state, const void* owner, const void* device)
    {
      if (state.owner == nullptr)
      {
        state.owner = owner;
        state.device = device;
      }
      else if (state.owner != owner || state.device != device)
        throw std::runtime_error("authenticated wallet stream filter cannot be reused");
    }

    void write_exact(const std::function<std::streamsize(const char*, std::streamsize)>& write,
                     const char* data,
                     std::streamsize size)
    {
      while (size > 0)
      {
        const std::streamsize written = write(data, size);
        if (written <= 0)
          throw std::runtime_error("wallet body write failed");
        data += written;
        size -= written;
      }
    }

    void read_exact(const std::function<std::streamsize(char*, std::streamsize)>& read,
                    char* data,
                    std::streamsize size)
    {
      while (size > 0)
      {
        const std::streamsize count = read(data, size);
        if (count <= 0)
          throw std::runtime_error("truncated authenticated wallet body");
        data += count;
        size -= count;
      }
    }

    wallet_file_crypto::nonce_type record_nonce(const stream_state& state)
    {
      auto nonce = state.base_nonce;
      for (size_t i = 0; i < sizeof(state.sequence); ++i)
        nonce[nonce.size() - 1 - i] ^= static_cast<unsigned char>(state.sequence >> (i * 8));
      return nonce;
    }

    std::array<unsigned char, sizeof(aad_prefix) - 1 + 16 + 12 + 8 + 8 + 4 + 16>
    make_aad(const stream_state& state, uint32_t length)
    {
      std::array<unsigned char, sizeof(aad_prefix) - 1 + 16 + 12 + 8 + 8 + 4 + 16> aad{};
      size_t offset = 0;
      std::copy(aad_prefix, aad_prefix + sizeof(aad_prefix) - 1, aad.begin());
      offset += sizeof(aad_prefix) - 1;
      std::copy(state.salt.begin(), state.salt.end(), aad.begin() + offset);
      offset += state.salt.size();
      std::copy(state.base_nonce.begin(), state.base_nonce.end(), aad.begin() + offset);
      offset += state.base_nonce.size();
      for (size_t i = 0; i < sizeof(state.sequence); ++i)
        aad[offset++] = static_cast<unsigned char>(state.sequence >> (i * 8));
      for (size_t i = 0; i < sizeof(state.total_bytes); ++i)
        aad[offset++] = static_cast<unsigned char>(state.total_bytes >> (i * 8));
      for (size_t i = 0; i < sizeof(length); ++i)
        aad[offset++] = static_cast<unsigned char>(length >> (i * 8));
      std::copy(state.previous_tag.begin(), state.previous_tag.end(), aad.begin() + offset);
      return aad;
    }

    wallet_file_crypto::tag_type encrypt_record(stream_state& state,
                                                 const char* plaintext,
                                                 uint32_t length,
                                                 std::string& ciphertext)
    {
      cipher_context context;
      require_crypto(context.value != nullptr, "wallet body cipher allocation failed");
      const auto nonce = record_nonce(state);
      const auto aad = make_aad(state, length);
      require_crypto(EVP_EncryptInit_ex(context.value, EVP_aes_256_gcm(), nullptr, nullptr, nullptr) == 1,
                     "wallet body cipher initialization failed");
      require_crypto(EVP_CIPHER_CTX_ctrl(context.value, EVP_CTRL_GCM_SET_IVLEN,
                                         static_cast<int>(nonce.size()), nullptr) == 1,
                     "wallet body nonce initialization failed");
      require_crypto(EVP_EncryptInit_ex(context.value, nullptr, nullptr, state.key.data(), nonce.data()) == 1,
                     "wallet body key initialization failed");
      int written = 0;
      require_crypto(EVP_EncryptUpdate(context.value, nullptr, &written, aad.data(),
                                       static_cast<int>(aad.size())) == 1,
                     "wallet body header authentication failed");
      ciphertext.resize(length + EVP_MAX_BLOCK_LENGTH);
      if (length)
        require_crypto(EVP_EncryptUpdate(context.value,
                                         reinterpret_cast<unsigned char*>(&ciphertext[0]), &written,
                                         reinterpret_cast<const unsigned char*>(plaintext),
                                         static_cast<int>(length)) == 1,
                       "wallet body encryption failed");
      else
        written = 0;
      int final_size = 0;
      require_crypto(EVP_EncryptFinal_ex(context.value,
                                         reinterpret_cast<unsigned char*>(&ciphertext[0]) + written,
                                         &final_size) == 1,
                     "wallet body encryption finalization failed");
      ciphertext.resize(static_cast<size_t>(written + final_size));
      wallet_file_crypto::tag_type tag{};
      require_crypto(EVP_CIPHER_CTX_ctrl(context.value, EVP_CTRL_GCM_GET_TAG,
                                         static_cast<int>(tag.size()), tag.data()) == 1,
                     "wallet body authentication tag generation failed");
      return tag;
    }

    bool decrypt_record(stream_state& state,
                        const char* ciphertext,
                        uint32_t length,
                        const wallet_file_crypto::tag_type& tag,
                        std::string& plaintext)
    {
      cipher_context context;
      require_crypto(context.value != nullptr, "wallet body cipher allocation failed");
      const auto nonce = record_nonce(state);
      const auto aad = make_aad(state, length);
      require_crypto(EVP_DecryptInit_ex(context.value, EVP_aes_256_gcm(), nullptr, nullptr, nullptr) == 1,
                     "wallet body cipher initialization failed");
      require_crypto(EVP_CIPHER_CTX_ctrl(context.value, EVP_CTRL_GCM_SET_IVLEN,
                                         static_cast<int>(nonce.size()), nullptr) == 1,
                     "wallet body nonce initialization failed");
      require_crypto(EVP_DecryptInit_ex(context.value, nullptr, nullptr, state.key.data(), nonce.data()) == 1,
                     "wallet body key initialization failed");
      int written = 0;
      require_crypto(EVP_DecryptUpdate(context.value, nullptr, &written, aad.data(),
                                       static_cast<int>(aad.size())) == 1,
                     "wallet body header authentication failed");
      plaintext.resize(length + EVP_MAX_BLOCK_LENGTH);
      if (length)
        require_crypto(EVP_DecryptUpdate(context.value,
                                         reinterpret_cast<unsigned char*>(&plaintext[0]), &written,
                                         reinterpret_cast<const unsigned char*>(ciphertext),
                                         static_cast<int>(length)) == 1,
                       "wallet body decryption failed");
      else
        written = 0;
      auto supplied_tag = tag;
      require_crypto(EVP_CIPHER_CTX_ctrl(context.value, EVP_CTRL_GCM_SET_TAG,
                                         static_cast<int>(supplied_tag.size()), supplied_tag.data()) == 1,
                     "wallet body authentication tag initialization failed");
      int final_size = 0;
      if (EVP_DecryptFinal_ex(context.value,
                              reinterpret_cast<unsigned char*>(&plaintext[0]) + written,
                              &final_size) != 1)
      {
        OPENSSL_cleanse(plaintext.data(), plaintext.size());
        plaintext.clear();
        return false;
      }
      plaintext.resize(static_cast<size_t>(written + final_size));
      return true;
    }

    void write_record(const std::function<std::streamsize(const char*, std::streamsize)>& write,
                      stream_state& state,
                      const char* plaintext,
                      uint32_t length)
    {
      std::string ciphertext;
      auto tag = encrypt_record(state, plaintext, length, ciphertext);
      std::array<char, 4> frame_length{};
      for (size_t i = 0; i < frame_length.size(); ++i)
        frame_length[i] = static_cast<char>(length >> (i * 8));
      write_exact(write, frame_length.data(), frame_length.size());
      if (!ciphertext.empty())
        write_exact(write, ciphertext.data(), static_cast<std::streamsize>(ciphertext.size()));
      write_exact(write, reinterpret_cast<const char*>(tag.data()), tag.size());
      state.previous_tag = tag;
      if (length > std::numeric_limits<uint64_t>::max() - state.total_bytes ||
          state.sequence == std::numeric_limits<uint64_t>::max())
        throw std::length_error("authenticated wallet body is too large");
      state.total_bytes += length;
      ++state.sequence;
    }

    uint32_t read_frame_length(const std::function<std::streamsize(char*, std::streamsize)>& read)
    {
      std::array<unsigned char, 4> frame_length{};
      read_exact(read, reinterpret_cast<char*>(frame_length.data()), frame_length.size());
      uint32_t length = 0;
      for (size_t i = 0; i < frame_length.size(); ++i)
        length |= static_cast<uint32_t>(frame_length[i]) << (i * 8);
      if (length > record_capacity)
        throw std::runtime_error("invalid authenticated wallet body frame size");
      return length;
    }
  }

  struct wallet_aead_out_filter::state : stream_state
  {
    std::string pending;
    ~state()
    {
      if (!pending.empty())
        OPENSSL_cleanse(&pending[0], pending.size());
    }
  };

  wallet_aead_out_filter::wallet_aead_out_filter(const std::string& password,
                                                 const wallet_file_crypto::salt_type& salt,
                                                 const wallet_file_crypto::nonce_type& nonce)
    : m_state(std::make_shared<state>())
  {
    m_state->salt = salt;
    m_state->base_nonce = nonce;
    wallet_file_crypto::derive_body_key(password, salt, m_state->key);
    m_state->pending.reserve(record_capacity);
  }

  std::streamsize wallet_aead_out_filter::write_impl(
    const void* owner,
    const void* device,
    const char* data,
    std::streamsize size,
    const std::function<std::streamsize(const char*, std::streamsize)>& write)
  {
    claim_stream(*m_state, owner, device);
    if (m_state->finalized || size < 0)
      throw std::runtime_error("invalid write to finalized wallet body");
    const std::streamsize original_size = size;
    while (size > 0)
    {
      const size_t available = record_capacity - m_state->pending.size();
      const size_t count = std::min(static_cast<size_t>(size), available);
      m_state->pending.append(data, count);
      data += count;
      size -= static_cast<std::streamsize>(count);
      if (m_state->pending.size() == record_capacity)
      {
        write_record(write, *m_state, m_state->pending.data(), static_cast<uint32_t>(m_state->pending.size()));
        OPENSSL_cleanse(&m_state->pending[0], m_state->pending.size());
        m_state->pending.clear();
      }
    }
    return original_size;
  }

  bool wallet_aead_out_filter::flush_impl(
    const void* owner,
    const void* device,
    const std::function<std::streamsize(const char*, std::streamsize)>& write,
    const std::function<bool()>& flush)
  {
    claim_stream(*m_state, owner, device);
    if (!m_state->finalized)
    {
      if (!m_state->pending.empty())
      {
        write_record(write, *m_state, m_state->pending.data(), static_cast<uint32_t>(m_state->pending.size()));
        OPENSSL_cleanse(&m_state->pending[0], m_state->pending.size());
        m_state->pending.clear();
      }
      write_record(write, *m_state, nullptr, 0);
      m_state->finalized = true;
    }
    return flush();
  }

  struct wallet_aead_in_filter::state : stream_state
  {
    std::string pending;
    size_t pending_offset = 0;
    ~state()
    {
      if (!pending.empty())
        OPENSSL_cleanse(&pending[0], pending.size());
    }
  };

  wallet_aead_in_filter::wallet_aead_in_filter(const std::string& password,
                                               const wallet_file_crypto::salt_type& salt,
                                               const wallet_file_crypto::nonce_type& nonce)
    : m_state(std::make_shared<state>())
  {
    m_state->salt = salt;
    m_state->base_nonce = nonce;
    wallet_file_crypto::derive_body_key(password, salt, m_state->key);
  }

  std::streamsize wallet_aead_in_filter::read_impl(
    const void* owner,
    const void* device,
    char* data,
    std::streamsize size,
    const std::function<std::streamsize(char*, std::streamsize)>& read)
  {
    claim_stream(*m_state, owner, device);
    if (size <= 0)
      return 0;
    std::streamsize copied = 0;
    while (copied < size)
    {
      if (m_state->pending_offset < m_state->pending.size())
      {
        const size_t available = m_state->pending.size() - m_state->pending_offset;
        const size_t count = std::min(static_cast<size_t>(size - copied), available);
        std::copy_n(m_state->pending.data() + m_state->pending_offset, count, data + copied);
        m_state->pending_offset += count;
        copied += static_cast<std::streamsize>(count);
        continue;
      }
      if (m_state->finalized)
        break;

      const uint32_t length = read_frame_length(read);
      wallet_file_crypto::tag_type tag{};
      std::string ciphertext(length, '\0');
      if (length)
        read_exact(read, &ciphertext[0], length);
      read_exact(read, reinterpret_cast<char*>(tag.data()), tag.size());
      if (!m_state->pending.empty())
        OPENSSL_cleanse(&m_state->pending[0], m_state->pending.size());
      m_state->pending.clear();
      if (!decrypt_record(*m_state, ciphertext.data(), length, tag, m_state->pending))
        throw std::runtime_error("authenticated wallet body verification failed");
      if (length == 0)
      {
        char trailing_byte;
        if (read(&trailing_byte, 1) != -1)
          throw std::runtime_error("trailing data after authenticated wallet body");
        m_state->finalized = true;
        m_state->pending.clear();
        break;
      }
      if (length > std::numeric_limits<uint64_t>::max() - m_state->total_bytes ||
          m_state->sequence == std::numeric_limits<uint64_t>::max())
        throw std::length_error("authenticated wallet body is too large");
      m_state->previous_tag = tag;
      m_state->total_bytes += length;
      ++m_state->sequence;
      m_state->pending_offset = 0;
    }
    return copied == 0 ? -1 : copied;
  }
}
