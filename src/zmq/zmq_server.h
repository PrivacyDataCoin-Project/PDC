// Copyright (c) 2026 PrivacyDataCoin Project
//
// Optional ZeroMQ support. The request/reply and PUB topic layout follows the
// daemon interfaces of the Monero and Zano projects; the implementation is PDC's.
// Distributed under the MIT/X11 software license, see the accompanying
// file LICENSE or http://www.opensource.org/licenses/mit-license.php.

#pragma once

#include <atomic>
#include <deque>
#include <functional>
#include <future>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace currency
{
  class zmq_server
  {
  public:
    using rpc_handler = std::function<std::string(const std::string&)>;
    using error_handler = std::function<void(const std::string&)>;
    using message_builder = std::function<std::vector<std::string>()>;

    zmq_server(rpc_handler rpc, error_handler error, std::function<void()> fatal_error = {});
    ~zmq_server();
    zmq_server(const zmq_server&) = delete;
    zmq_server& operator=(const zmq_server&) = delete;

    void start(const std::string& rpc_endpoint, const std::vector<std::string>& pub_endpoints);
    void stop();
    bool publish(std::string message);
    // Queue a notification whose payload is built on the ZMQ thread.
    // cost is an upper bound used only for the application queue limit.
    bool publish_deferred(size_t cost, message_builder build);
    bool publishing() const { return m_publishing; }
    const std::string& rpc_endpoint() const { return m_rpc_endpoint; }
    const std::vector<std::string>& pub_endpoints() const { return m_pub_endpoints; }

    static constexpr size_t max_message_size = 16 * 1024 * 1024;
    static constexpr size_t max_queue_bytes = 32 * 1024 * 1024;

  private:
    struct outbound
    {
      size_t cost = 0;
      std::string ready;
      message_builder build;
    };

    void serve(std::string rpc_endpoint, std::vector<std::string> pub_endpoints, std::promise<void> ready);
    bool enqueue(outbound item);

    rpc_handler m_rpc;
    error_handler m_error;
    std::function<void()> m_fatal_error;
    std::atomic<bool> m_stopping{true};
    bool m_publishing = false;
    std::thread m_thread;
    std::mutex m_mutex;
    std::deque<outbound> m_queue;
    size_t m_queue_bytes = 0;
    std::string m_rpc_endpoint;
    std::vector<std::string> m_pub_endpoints;
  };
}
