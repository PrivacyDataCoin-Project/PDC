// Copyright (c) 2014-2018 Zano Project
// Copyright (c) 2014-2018 The Louisdor Project
// Copyright (c) 2012-2013 The Cryptonote developers
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.


#pragma once
#include "include_base_utils.h"
#include "net/http_client.h"
#include "core_rpc_proxy.h"
#include "storages/http_abstract_invoke.h"
#include "daemon_rpc_transport.h"

#ifdef NDEBUG
#define WALLET_RCP_CONNECTION_TIMEOUT                          5000
#else 
#define WALLET_RCP_CONNECTION_TIMEOUT                          100000
#endif
#define WALLET_RCP_COUNT_ATTEMNTS                              3



namespace tools
{
  class default_http_core_proxy final : public i_core_proxy
  {
  public:


    bool set_connection_addr(const std::string& url) override;
    void set_connectivity(unsigned int connection_timeout, size_t repeats_count) override;
    bool call_COMMAND_RPC_GET_TX_GLOBAL_OUTPUTS_INDEXES(const currency::COMMAND_RPC_GET_TX_GLOBAL_OUTPUTS_INDEXES::request& rqt, currency::COMMAND_RPC_GET_TX_GLOBAL_OUTPUTS_INDEXES::response& rsp) override;
    bool call_COMMAND_RPC_GET_BLOCKS_FAST(const currency::COMMAND_RPC_GET_BLOCKS_FAST::request& rqt, currency::COMMAND_RPC_GET_BLOCKS_FAST::response& rsp) override;
    bool call_COMMAND_RPC_GET_BLOCKS_DIRECT(const currency::COMMAND_RPC_GET_BLOCKS_DIRECT::request& rqt, currency::COMMAND_RPC_GET_BLOCKS_DIRECT::response& rsp) override;
    bool call_COMMAND_RPC_GET_EST_HEIGHT_FROM_DATE(const currency::COMMAND_RPC_GET_EST_HEIGHT_FROM_DATE::request& rqt, currency::COMMAND_RPC_GET_EST_HEIGHT_FROM_DATE::response& rsp) override;
    bool call_COMMAND_RPC_GET_INFO(const currency::COMMAND_RPC_GET_INFO::request& rqt, currency::COMMAND_RPC_GET_INFO::response& rsp) override;
    bool call_COMMAND_RPC_GET_TX_POOL(const currency::COMMAND_RPC_GET_TX_POOL::request& rqt, currency::COMMAND_RPC_GET_TX_POOL::response& rsp) override;
    bool call_COMMAND_RPC_GET_ALIASES_BY_ADDRESS(const currency::COMMAND_RPC_GET_ALIASES_BY_ADDRESS::request& rqt, currency::COMMAND_RPC_GET_ALIASES_BY_ADDRESS::response& rsp) override;
    bool call_COMMAND_RPC_GET_RANDOM_OUTPUTS_FOR_AMOUNTS(const currency::COMMAND_RPC_GET_RANDOM_OUTPUTS_FOR_AMOUNTS::request& rqt, currency::COMMAND_RPC_GET_RANDOM_OUTPUTS_FOR_AMOUNTS::response& rsp) override;
    bool call_COMMAND_RPC_GET_RANDOM_OUTPUTS_FOR_AMOUNTS3(const currency::COMMAND_RPC_GET_RANDOM_OUTPUTS_FOR_AMOUNTS3::request& rqt, currency::COMMAND_RPC_GET_RANDOM_OUTPUTS_FOR_AMOUNTS3::response& rsp) override;
    bool call_COMMAND_RPC_GET_RANDOM_OUTPUTS_FOR_AMOUNTS4(const currency::COMMAND_RPC_GET_RANDOM_OUTPUTS_FOR_AMOUNTS4::request& rqt, currency::COMMAND_RPC_GET_RANDOM_OUTPUTS_FOR_AMOUNTS4::response& rsp) override;
    bool call_COMMAND_RPC_SEND_RAW_TX(const currency::COMMAND_RPC_SEND_RAW_TX::request& rqt, currency::COMMAND_RPC_SEND_RAW_TX::response& rsp) override;
    bool call_COMMAND_RPC_FORCE_RELAY_RAW_TXS(const currency::COMMAND_RPC_FORCE_RELAY_RAW_TXS::request& rqt, currency::COMMAND_RPC_FORCE_RELAY_RAW_TXS::response& rsp) override;
    bool call_COMMAND_RPC_GET_ALL_ALIASES(currency::COMMAND_RPC_GET_ALL_ALIASES::response& rsp) override;
    bool call_COMMAND_RPC_GET_ALIAS_DETAILS(const currency::COMMAND_RPC_GET_ALIAS_DETAILS::request& req, currency::COMMAND_RPC_GET_ALIAS_DETAILS::response& rsp) override;
    bool call_COMMAND_RPC_GET_ALIAS_REWARD(const currency::COMMAND_RPC_GET_ALIAS_REWARD::request& req, currency::COMMAND_RPC_GET_ALIAS_REWARD::response& rsp) override;
    bool call_COMMAND_RPC_GET_TRANSACTIONS(const currency::COMMAND_RPC_GET_TRANSACTIONS::request& req, currency::COMMAND_RPC_GET_TRANSACTIONS::response& rsp) override;
    bool call_COMMAND_RPC_COMMAND_RPC_CHECK_KEYIMAGES(const currency::COMMAND_RPC_CHECK_KEYIMAGES::request& req, currency::COMMAND_RPC_CHECK_KEYIMAGES::response& rsp) override;
    bool call_COMMAND_RPC_GETBLOCKTEMPLATE(const currency::COMMAND_RPC_GETBLOCKTEMPLATE::request& req, currency::COMMAND_RPC_GETBLOCKTEMPLATE::response& rsp) override;
    bool call_COMMAND_RPC_SUBMITBLOCK(const currency::COMMAND_RPC_SUBMITBLOCK::request& req, currency::COMMAND_RPC_SUBMITBLOCK::response& rsp) override;
    bool call_COMMAND_RPC_SUBMITBLOCK2(const currency::COMMAND_RPC_SUBMITBLOCK2::request& req, currency::COMMAND_RPC_SUBMITBLOCK2::response& rsp) override;
    bool call_COMMAND_RPC_GET_POS_MINING_DETAILS(const currency::COMMAND_RPC_GET_POS_MINING_DETAILS::request& req, currency::COMMAND_RPC_GET_POS_MINING_DETAILS::response& rsp) override;
    bool call_COMMAND_RPC_GET_BLOCKS_DETAILS(const currency::COMMAND_RPC_GET_BLOCKS_DETAILS::request& req, currency::COMMAND_RPC_GET_BLOCKS_DETAILS::response& res) override;
    bool call_COMMAND_RPC_GET_CURRENT_CORE_TX_EXPIRATION_MEDIAN(const currency::COMMAND_RPC_GET_CURRENT_CORE_TX_EXPIRATION_MEDIAN::request& req, currency::COMMAND_RPC_GET_CURRENT_CORE_TX_EXPIRATION_MEDIAN::response& res) override;
    bool call_COMMAND_RPC_GET_POOL_INFO(const currency::COMMAND_RPC_GET_POOL_INFO::request& req, currency::COMMAND_RPC_GET_POOL_INFO::response& res) override;
    bool call_COMMAND_RPC_GET_ASSET_INFO(const currency::COMMAND_RPC_GET_ASSET_INFO::request& req, currency::COMMAND_RPC_GET_ASSET_INFO::response& res) override;
    bool call_COMMAND_RPC_INVOKE(const std::string& uri, const std::string& body, int& response_code, std::string& response_body) override;

    bool check_connection() override;
    void cancel_pending_requests() override;
    bool get_transfer_address(const std::string& adr_str, currency::account_public_address& addr, std::string& payment_id) override;

    void set_plast_daemon_is_disconnected(std::atomic<bool> *plast_daemon_is_disconnected);   
    explicit default_http_core_proxy(std::shared_ptr<i_daemon_rpc_transport> transport = nullptr);
  private:

    template<class t_request, class t_response>
    bool invoke_transport(const std::string& uri, const t_request& req, t_response& res, bool binary)
    {
      std::string request, response;
      const bool encoded = binary ? epee::serialization::store_t_to_binary(req, request)
        : epee::serialization::store_t_to_json(req, request);
      if (!encoded)
      {
        LOG_ERROR("Cannot encode daemon RPC request: " << uri);
        return false;
      }
      int code = 0;
      if (!m_transport->invoke(uri, request, code, response, m_connection_timeout))
        return false;
      if (code != 200)
      {
        m_pdiganostic_info->last_success_interract_time = time(nullptr);
        m_pdiganostic_info->last_daemon_is_disconnected = false;
        const std::string message = "Daemon RPC rejected " + uri + " with code " +
          std::to_string(code) + ": " + response;
        LOG_ERROR(message);
        throw std::runtime_error(message);
      }
      const bool decoded = binary ? epee::serialization::load_t_from_binary(res, response)
        : epee::serialization::load_t_from_json(res, response);
      if (!decoded)
        LOG_ERROR("Cannot decode daemon RPC response: " << uri);
      return decoded;
    }

    template <class t_method>
    bool call_request(t_method request)
    {
      CRITICAL_REGION_LOCAL(m_lock);

      bool ret = false;
      for(size_t i = m_transport ? 1 : m_attempts_count; i && !ret; --i)
      {
        ret = request();
      }

      if (ret)
      {
        m_pdiganostic_info->last_success_interract_time = time(nullptr);
        m_pdiganostic_info->last_daemon_is_disconnected = false;
      }
      else
        m_pdiganostic_info->last_daemon_is_disconnected = true;
      return ret;
    }

    template<class t_request, class t_response>
    inline bool invoke_http_json_rpc_update_is_disconnect(const std::string& method_name, const t_request& req, t_response& res)
    {
      return call_request([&](){
        if (m_transport)
        {
          epee::json_rpc::request<t_request> request = AUTO_VAL_INIT(request);
          request.jsonrpc = "2.0";
          request.id = std::string("0");
          request.method = method_name;
          request.params = req;
          epee::json_rpc::response<t_response, epee::json_rpc::error> response = AUTO_VAL_INIT(response);
          if (!invoke_transport("/json_rpc", request, response, false))
            return false;
          if (response.error.code || !response.error.message.empty())
          {
            LOG_ERROR("Daemon RPC method " << method_name << " failed: " << response.error.message);
            return false;
          }
          res = std::move(response.result);
          return true;
        }
#ifdef MOBILE_WALLET_BUILD
        LOG_PRINT_L0("[INVOKE_JSON_METHOD] ---> " << method_name)
#endif
        bool r = epee::net_utils::invoke_http_json_rpc("/json_rpc", method_name, req, res, m_http_client);
#ifdef MOBILE_WALLET_BUILD
        LOG_PRINT_L0("[INVOKE_JSON_METHOD] <---" << method_name)
#endif
        return r;
      });
    }

    template<class t_request, class t_response>
    inline bool invoke_http_bin_remote_command2_update_is_disconnect(const std::string& url, const t_request& req, t_response& res)
    {
      return call_request([&](){
        if (m_transport)
          return invoke_transport(url, req, res, true);
#ifdef MOBILE_WALLET_BUILD
        LOG_PRINT_L0("[INVOKE_BIN] --->" << typeid(t_request).name())
#endif
        bool r = epee::net_utils::invoke_http_bin_remote_command2(m_daemon_address + url, req, res, m_http_client, m_connection_timeout);
#ifdef MOBILE_WALLET_BUILD
        LOG_PRINT_L0("[INVOKE_BIN] <---" << typeid(t_request).name())
#endif
        return r;
      });
    }

    template<class t_request, class t_response>
    inline bool invoke_http_json_remote_command2_update_is_disconnect(const std::string& url, const t_request& req, t_response& res)
    {
      return call_request([&](){
        if (m_transport)
          return invoke_transport(url, req, res, false);
#ifdef MOBILE_WALLET_BUILD
        LOG_PRINT_L0("[INVOKE_JSON_URL] --->" << typeid(t_request).name() )
#endif
        bool r = epee::net_utils::invoke_http_json_remote_command2(m_daemon_address + url, req, res, m_http_client, m_connection_timeout);
#ifdef MOBILE_WALLET_BUILD
        LOG_PRINT_L0("[INVOKE_JSON_URL] <---" << typeid(t_request).name())
#endif
        return r;
      });
    }
    //------------------------------------------------------------------------------------------------------------------------------
    virtual time_t get_last_success_interract_time() override
    {
      return m_pdiganostic_info->last_success_interract_time;
    }

    epee::critical_section m_lock;
    epee::net_utils::http::http_simple_client m_http_client;
    std::string m_daemon_address;

    unsigned int m_connection_timeout;
    size_t m_attempts_count;
    std::shared_ptr<i_daemon_rpc_transport> m_transport;

  };
}

