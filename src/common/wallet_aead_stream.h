#pragma once

#include "wallet_file_crypto.h"

#include <boost/iostreams/categories.hpp>
#include <boost/iostreams/operations.hpp>

#include <memory>
#include <functional>

namespace tools
{
  class wallet_aead_out_filter
  {
  public:
    using char_type = char;
    struct category : boost::iostreams::multichar_output_filter_tag, boost::iostreams::flushable_tag {};

    wallet_aead_out_filter(const std::string& password,
                           const wallet_file_crypto::salt_type& salt,
                           const wallet_file_crypto::nonce_type& nonce);
    template<typename Sink>
    std::streamsize write(Sink& sink, const char* data, std::streamsize size)
    {
      return write_impl(this, &sink, data, size, [&sink](const char* output, std::streamsize output_size) {
        return boost::iostreams::write(sink, output, output_size);
      });
    }

    template<typename Sink>
    bool flush(Sink& sink)
    {
      return flush_impl(
        this,
        &sink,
        [&sink](const char* output, std::streamsize output_size) {
          return boost::iostreams::write(sink, output, output_size);
        },
        [&sink]() { return boost::iostreams::flush(sink); });
    }

  private:
    struct state;
    std::shared_ptr<state> m_state;
    std::streamsize write_impl(const void* owner, const void* device,
                               const char* data, std::streamsize size,
                               const std::function<std::streamsize(const char*, std::streamsize)>& write);
    bool flush_impl(const void* owner,
                    const void* device,
                    const std::function<std::streamsize(const char*, std::streamsize)>& write,
                    const std::function<bool()>& flush);
  };

  class wallet_aead_in_filter
  {
  public:
    using char_type = char;
    struct category : boost::iostreams::multichar_input_filter_tag {};

    wallet_aead_in_filter(const std::string& password,
                          const wallet_file_crypto::salt_type& salt,
                          const wallet_file_crypto::nonce_type& nonce);
    template<typename Source>
    std::streamsize read(Source& source, char* data, std::streamsize size)
    {
      return read_impl(this, &source, data, size, [&source](char* input, std::streamsize input_size) {
        return boost::iostreams::read(source, input, input_size);
      });
    }

  private:
    struct state;
    std::shared_ptr<state> m_state;
    std::streamsize read_impl(const void* owner, const void* device,
                              char* data, std::streamsize size,
                              const std::function<std::streamsize(char*, std::streamsize)>& read);
  };
}
