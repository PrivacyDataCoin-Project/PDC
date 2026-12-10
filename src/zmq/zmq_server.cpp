// Copyright (c) 2026 PrivacyDataCoin Project
//
// Optional ZeroMQ support. The request/reply and PUB topic layout follows the
// daemon interfaces of the Monero and Zano projects; the implementation is PDC's.
// Distributed under the MIT/X11 software license, see the accompanying
// file LICENSE or http://www.opensource.org/licenses/mit-license.php.

#include "include_base_utils.h"
#include "zmq_server.h"

#include <cerrno>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <utility>
#include <zmq.h>

namespace
{
  void check(int result, const char* operation)
  {
    if (result < 0)
      throw std::runtime_error(std::string(operation) + ": " + zmq_strerror(zmq_errno()));
  }

  struct context_deleter
  {
    void operator()(void* context) const { zmq_ctx_term(context); }
  };

  struct socket_deleter
  {
    void operator()(void* socket) const { zmq_close(socket); }
  };

  using socket_ptr = std::unique_ptr<void, socket_deleter>;

  socket_ptr make_socket(void* context, int type)
  {
    socket_ptr socket(zmq_socket(context, type));
    if (!socket)
      throw std::runtime_error(std::string("zmq_socket: ") + zmq_strerror(zmq_errno()));
    // PDC is IPv4-only. ZMQ_IPV6 stays off; IPv6 endpoints are rejected before bind.
    const int zero = 0, timeout = 100, hwm = 1000, ipv6 = 0;
    const int64_t max_size = currency::zmq_server::max_message_size;
    check(zmq_setsockopt(socket.get(), ZMQ_LINGER, &zero, sizeof(zero)), "ZMQ_LINGER");
    check(zmq_setsockopt(socket.get(), ZMQ_SNDTIMEO, &timeout, sizeof(timeout)), "ZMQ_SNDTIMEO");
    check(zmq_setsockopt(socket.get(), ZMQ_RCVTIMEO, &timeout, sizeof(timeout)), "ZMQ_RCVTIMEO");
    check(zmq_setsockopt(socket.get(), ZMQ_SNDHWM, &hwm, sizeof(hwm)), "ZMQ_SNDHWM");
    check(zmq_setsockopt(socket.get(), ZMQ_RCVHWM, &hwm, sizeof(hwm)), "ZMQ_RCVHWM");
    check(zmq_setsockopt(socket.get(), ZMQ_MAXMSGSIZE, &max_size, sizeof(max_size)), "ZMQ_MAXMSGSIZE");
    check(zmq_setsockopt(socket.get(), ZMQ_IPV6, &ipv6, sizeof(ipv6)), "ZMQ_IPV6");
    return socket;
  }

  std::string bind_endpoint(void* socket, const std::string& endpoint)
  {
    check(zmq_bind(socket, endpoint.c_str()), ("zmq_bind " + endpoint).c_str());
    char actual[1024];
    size_t size = sizeof(actual);
    check(zmq_getsockopt(socket, ZMQ_LAST_ENDPOINT, actual, &size), "ZMQ_LAST_ENDPOINT");
    return std::string(actual);
  }

  struct message
  {
    zmq_msg_t value;
    message() { check(zmq_msg_init(&value), "zmq_msg_init"); }
    ~message() { zmq_msg_close(&value); }
  };

  std::string json_rpc_error(int code, const char* text)
  {
    return std::string("{\"jsonrpc\":\"2.0\",\"id\":null,\"error\":{\"code\":") +
      std::to_string(code) + ",\"message\":\"" + text + "\"}}";
  }
}

namespace currency
{
  zmq_server::zmq_server(rpc_handler rpc, error_handler error, std::function<void()> fatal_error)
    : m_rpc(std::move(rpc)), m_error(std::move(error)), m_fatal_error(std::move(fatal_error))
  {
    if (!m_error)
      throw std::invalid_argument("ZMQ requires an error handler");
  }

  zmq_server::~zmq_server()
  {
    stop();
  }

  void zmq_server::start(const std::string& rpc_endpoint, const std::vector<std::string>& pub_endpoints)
  {
    if (m_thread.joinable())
      throw std::logic_error("ZMQ server already started");
    if (rpc_endpoint.empty() && pub_endpoints.empty())
      throw std::invalid_argument("ZMQ requires an RPC or PUB endpoint");
    if (!rpc_endpoint.empty() && !m_rpc)
      throw std::invalid_argument("ZMQ RPC requires a request handler");
    m_stopping = false;
    m_publishing = !pub_endpoints.empty();
    std::promise<void> ready;
    auto result = ready.get_future();
    m_thread = std::thread(&zmq_server::serve, this, rpc_endpoint, pub_endpoints, std::move(ready));
    try
    {
      result.get();
    }
    catch (...)
    {
      stop();
      throw;
    }
  }

  void zmq_server::stop()
  {
    m_stopping = true;
    if (m_thread.joinable())
      m_thread.join();
    std::lock_guard<std::mutex> lock(m_mutex);
    m_queue.clear();
    m_queue_bytes = 0;
  }

  bool zmq_server::enqueue(outbound item)
  {
    std::unique_lock<std::mutex> lock(m_mutex);
    if (m_stopping || !m_publishing)
      return false;
    if (item.cost == 0)
      item.cost = 1;
    if (item.cost > max_message_size || item.cost > max_queue_bytes - m_queue_bytes)
    {
      lock.unlock();
      m_error("ZMQ notification queue/message limit exceeded; subscribers must resynchronize");
      return false;
    }
    m_queue_bytes += item.cost;
    m_queue.push_back(std::move(item));
    return true;
  }

  bool zmq_server::publish(std::string message)
  {
    outbound item;
    item.cost = message.size();
    item.ready = std::move(message);
    return enqueue(std::move(item));
  }

  bool zmq_server::publish_deferred(size_t cost, message_builder build)
  {
    if (!build)
      return false;
    outbound item;
    item.cost = cost;
    item.build = std::move(build);
    return enqueue(std::move(item));
  }

  void zmq_server::serve(std::string rpc_endpoint, std::vector<std::string> pub_endpoints, std::promise<void> ready)
  {
    bool started = false;
    try
    {
      std::unique_ptr<void, context_deleter> context(zmq_ctx_new());
      if (!context)
        throw std::runtime_error("Unable to create ZMQ context");
      socket_ptr rep, pub;
      m_pub_endpoints.clear();
      m_rpc_endpoint.clear();
      if (!rpc_endpoint.empty())
      {
        rep = make_socket(context.get(), ZMQ_REP);
        m_rpc_endpoint = bind_endpoint(rep.get(), rpc_endpoint);
      }
      if (!pub_endpoints.empty())
      {
        pub = make_socket(context.get(), ZMQ_PUB);
        for (const auto& endpoint : pub_endpoints)
          m_pub_endpoints.push_back(bind_endpoint(pub.get(), endpoint));
      }
      ready.set_value();
      started = true;

      // A failed reply leaves the REP socket in the "must send" state. Retry a
      // short timeout, then rebind so one client cannot wedge the worker.
      auto send_reply = [&](void* socket, const std::string& response) -> bool
      {
        for (int attempt = 0; attempt < 3 && !m_stopping; ++attempt)
        {
          const int sent = zmq_send(socket, response.data(), response.size(), 0);
          if (sent >= 0)
            return true;
          const int err = zmq_errno();
          if (err == EINTR)
          {
            --attempt;
            continue;
          }
          if (err == ETERM)
            throw std::runtime_error(std::string("ZMQ RPC reply: ") + zmq_strerror(err));
          if (err != EAGAIN)
          {
            m_error(std::string("ZMQ RPC reply failed: ") + zmq_strerror(err));
            return false;
          }
        }
        if (!m_stopping)
          m_error("ZMQ RPC reply timed out");
        return false;
      };

      while (!m_stopping)
      {
        if (rep)
        {
          zmq_pollitem_t item{rep.get(), 0, ZMQ_POLLIN, 0};
          int polled = zmq_poll(&item, 1, 20);
          if (polled < 0 && zmq_errno() == EINTR)
            continue;
          check(polled, "zmq_poll");
          if (item.revents & ZMQ_POLLIN)
          {
            std::string request;
            bool multipart = false, more = false;
            do
            {
              message frame;
              int received;
              do
                received = zmq_msg_recv(&frame.value, rep.get(), 0);
              while (received < 0 && zmq_errno() == EINTR && !m_stopping);
              check(received, "zmq_msg_recv");
              more = zmq_msg_more(&frame.value) != 0;
              multipart = multipart || more;
              if (!multipart)
                request.assign(static_cast<const char*>(zmq_msg_data(&frame.value)), zmq_msg_size(&frame.value));
            } while (more && !m_stopping);
            if (m_stopping)
              break;

            std::string response;
            if (multipart)
              response = json_rpc_error(-32600, "Expected one ZMQ frame");
            else
            {
              try
              {
                response = m_rpc(request);
              }
              catch (const std::exception& ex)
              {
                m_error(std::string("ZMQ RPC request failed: ") + ex.what());
                response = json_rpc_error(-32603, "Internal error");
              }
              catch (...)
              {
                m_error("ZMQ RPC request failed");
                response = json_rpc_error(-32603, "Internal error");
              }
            }

            if (!send_reply(rep.get(), response) && !m_stopping)
            {
              m_error("Rebinding ZMQ RPC socket after a failed reply");
              const std::string endpoint = m_rpc_endpoint;
              rep.reset();
              rep = make_socket(context.get(), ZMQ_REP);
              const std::string rebound = bind_endpoint(rep.get(), endpoint);
              if (rebound != m_rpc_endpoint)
                m_rpc_endpoint = rebound;
            }
          }
        }
        else
          std::this_thread::sleep_for(std::chrono::milliseconds(20));

        // Bound each batch so a busy publisher cannot starve RPC or shutdown.
        // Frames that belong to one queued item are sent together so a chain
        // event is not split across the batch limit.
        for (size_t sent_count = 0, items = 0; pub && sent_count < 100 && items < 100 && !m_stopping; ++items)
        {
          outbound item;
          {
            std::lock_guard<std::mutex> lock(m_mutex);
            if (m_queue.empty())
              break;
            item = std::move(m_queue.front());
            m_queue.pop_front();
            if (m_queue_bytes >= item.cost)
              m_queue_bytes -= item.cost;
            else
              m_queue_bytes = 0;
          }

          std::vector<std::string> frames;
          try
          {
            if (item.build)
              frames = item.build();
            else
              frames.push_back(std::move(item.ready));
          }
          catch (const std::exception& ex)
          {
            m_error(std::string("ZMQ notification build failed: ") + ex.what());
            continue;
          }
          catch (...)
          {
            m_error("ZMQ notification build failed");
            continue;
          }

          for (const auto& event : frames)
          {
            if (m_stopping)
              break;
            if (event.size() > max_message_size)
            {
              m_error("ZMQ notification message limit exceeded; subscribers must resynchronize");
              continue;
            }
            const int sent = zmq_send(pub.get(), event.data(), event.size(), ZMQ_DONTWAIT);
            if (sent < 0)
            {
              const int err = zmq_errno();
              if (err == EAGAIN || err == EINTR)
              {
                m_error("ZMQ PUB send would block; dropping notification so subscribers can resynchronize");
                continue;
              }
              check(sent, "ZMQ PUB send");
            }
            LOG_PRINT_L2("ZMQ published topic=" <<
              (event.find(':') < 64 ? event.substr(0, event.find(':')) : "<unknown>") <<
              " bytes=" << event.size());
            ++sent_count;
          }
        }
      }
    }
    catch (const std::exception& ex)
    {
      m_stopping = true;
      if (!started)
        ready.set_exception(std::current_exception());
      else
      {
        m_error(std::string("ZMQ server stopped unexpectedly: ") + ex.what());
        if (m_fatal_error)
          m_fatal_error();
      }
    }
  }
}
