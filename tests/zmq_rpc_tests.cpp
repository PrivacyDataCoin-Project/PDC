#include "include_base_utils.h"
#include "gtest/gtest.h"
#include "rpc/core_rpc_server.h"
#include "zmq/zmq_daemon.h"
#include "zmq/zmq_server.h"
#include "common/db_backend_selector.h"

#include <zmq.h>
#include <picojson/picojson.h>

namespace
{
  struct zmq_context_deleter
  {
    void operator()(void* context) const { zmq_ctx_term(context); }
  };
  struct zmq_socket_deleter
  {
    void operator()(void* socket) const { zmq_close(socket); }
  };

  std::string receive_frame(void* socket)
  {
    zmq_msg_t frame;
    if (zmq_msg_init(&frame) != 0)
      throw std::runtime_error(zmq_strerror(zmq_errno()));
    const int result = zmq_msg_recv(&frame, socket, 0);
    std::string value;
    if (result >= 0)
      value.assign(static_cast<const char*>(zmq_msg_data(&frame)), zmq_msg_size(&frame));
    zmq_msg_close(&frame);
    if (result < 0)
      throw std::runtime_error(zmq_strerror(zmq_errno()));
    return value;
  }

  std::string notification_blob(const std::string& json, const crypto::hash& expected_id)
  {
    picojson::value parsed;
    if (!picojson::parse(parsed, json).empty() || !parsed.is<picojson::array>() ||
        parsed.get<picojson::array>().size() != 1)
      throw std::runtime_error("Expected one full event record");
    const auto& record = parsed.get<picojson::array>().front();
    if (!record.is<picojson::object>() || !record.get("id").is<std::string>() ||
        !record.get("blob").is<std::string>())
      throw std::runtime_error("Expected full event id and blob strings");
    EXPECT_EQ(epee::string_tools::pod_to_hex(expected_id), record.get("id").get<std::string>());
    std::string blob;
    if (!epee::string_tools::parse_hexstr_to_binbuff(record.get("blob").get<std::string>(), blob))
      throw std::runtime_error("Invalid full event blob encoding");
    return blob;
  }

  class zmq_rpc : public ::testing::Test
  {
  protected:
    currency::core core{nullptr};
    currency::t_currency_protocol_handler<currency::core> protocol{core, nullptr};
    nodetool::node_server<decltype(protocol)> p2p{protocol};
    bc_services::bc_offers_service offers{nullptr};
    currency::core_rpc_server rpc{core, p2p, offers};
    boost::filesystem::path data_dir;
    bool initialized = false;

    void initialize_core()
    {
      data_dir = boost::filesystem::temp_directory_path() / boost::filesystem::unique_path("pdc-zmq-%%%%-%%%%-%%%%");
      ASSERT_TRUE(boost::filesystem::create_directory(data_dir));
      boost::program_options::options_description desc;
      command_line::add_arg(desc, command_line::arg_data_dir, data_dir.string());
      command_line::add_arg(desc, command_line::arg_stop_after_height);
      currency::core::init_options(desc);
      currency::miner::init_options(desc);
      tools::db::db_backend_selector::init_options(desc);
      boost::program_options::variables_map vm;
      boost::program_options::store(boost::program_options::command_line_parser(std::vector<std::string>{}).options(desc).run(), vm);
      boost::program_options::notify(vm);
      initialized = core.init(vm);
      ASSERT_TRUE(initialized);
      rpc.set_ignore_connectivity_status(true);
    }

    void TearDown() override
    {
      core.get_blockchain_storage().set_block_notify({});
      core.get_tx_pool().set_txpool_notify({});
      if (initialized)
        core.deinit();
      if (!data_dir.empty())
        boost::filesystem::remove_all(data_dir);
    }

    boost::program_options::variables_map options(const std::vector<std::string>& args)
    {
      boost::program_options::options_description desc;
      currency::init_zmq_options(desc);
      boost::program_options::variables_map vm;
      boost::program_options::store(boost::program_options::command_line_parser(args).options(desc).run(), vm);
      boost::program_options::notify(vm);
      return vm;
    }

    void expect_error(const std::string& request, bool restricted, int code, const std::string& id)
    {
      epee::serialization::portable_storage response;
      ASSERT_TRUE(response.load_from_json(rpc.handle_zmq_request(request, restricted)));
      std::string actual_id;
      ASSERT_TRUE(response.get_value("id", actual_id, nullptr));
      EXPECT_EQ(id, actual_id);
      auto section = response.open_section("error", nullptr, false);
      ASSERT_TRUE(section != nullptr);
      int64_t actual_code = 0;
      ASSERT_TRUE(response.get_value("code", actual_code, section));
      EXPECT_EQ(code, actual_code);
    }
  };
}

TEST_F(zmq_rpc, validation_unknown_method_and_restrictions_preserve_id)
{
  expect_error("{", false, -32700, "");
  expect_error("{} trailing", false, -32700, "");
  expect_error("[]", false, -32600, "");
  expect_error(R"({"jsonrpc":"1.0","id":"invalid","method":"getinfo","params":{}})", false, -32600, "invalid");
  expect_error(R"({"jsonrpc":"2.0","id":"unknown","method":"not_a_method","params":{}})", false, -32601, "unknown");
  expect_error(R"({"jsonrpc":"2.0","id":"restricted","method":"reset_transaction_pool","params":{}})", true, -32601, "restricted");
}

TEST_F(zmq_rpc, interfaces_are_opt_in_and_no_zmq_overrides_options)
{
  EXPECT_EQ(nullptr, currency::start_zmq(options({}), core, rpc, [] {}));
  EXPECT_EQ(nullptr, currency::start_zmq(options({"--no-zmq", "--zmq-rpc-bind-port", "19112",
    "--zmq-pub", "invalid://ignored"}), core, rpc, [] {}));
  auto publisher = currency::start_zmq(options({"--zmq-pub", "tcp://127.0.0.1:*",
    "--zmq-pub", "tcp://127.0.0.1:*"}), core, rpc, [] {});
  ASSERT_TRUE(publisher != nullptr);
  EXPECT_EQ(2u, publisher->pub_endpoints().size());
}

TEST_F(zmq_rpc, reject_external_and_invalid_binds_before_starting)
{
  EXPECT_THROW(currency::start_zmq(options({"--zmq-rpc-bind-port", "19112", "--zmq-rpc-bind-ip", "0.0.0.0"}),
    core, rpc, [] {}), std::invalid_argument);
  EXPECT_THROW(currency::start_zmq(options({"--zmq-rpc-bind-port", "19112", "--zmq-rpc-bind-ip", "[::]"}),
    core, rpc, [] {}), std::invalid_argument);
  EXPECT_THROW(currency::start_zmq(options({"--zmq-rpc-bind-port", "19112", "--zmq-rpc-bind-ip", "invalid"}),
    core, rpc, [] {}), std::invalid_argument);
}

TEST_F(zmq_rpc, committed_block_and_pool_hooks_skip_duplicates_and_rejections)
{
  initialize_core();
  ASSERT_TRUE(initialized);
  currency::block genesis{};
  ASSERT_TRUE(core.get_blockchain_storage().get_top_block(genesis));
  unsigned block_events = 0, pool_events = 0;
  core.get_blockchain_storage().set_block_notify([&](const std::vector<currency::block>& blocks)
  {
    ASSERT_EQ(1u, blocks.size());
    EXPECT_EQ(currency::get_block_hash(genesis), currency::get_block_hash(blocks.front()));
    EXPECT_EQ(currency::get_block_hash(genesis), core.get_block_id_by_height(0));
    ++block_events;
  });
  ASSERT_TRUE(core.set_genesis_block(genesis));
  EXPECT_EQ(1u, block_events);
  currency::block_verification_context bvc{};
  core.handle_incoming_block(genesis, bvc);
  EXPECT_TRUE(bvc.m_already_exists);
  EXPECT_EQ(1u, block_events);
  auto invalid_block = genesis;
  invalid_block.prev_id = currency::get_block_hash(genesis);
  bvc = {};
  EXPECT_FALSE(core.handle_incoming_block(invalid_block, bvc));
  EXPECT_EQ(1u, block_events);

  auto& pool = core.get_tx_pool();
  pool.set_txpool_notify([&](const currency::transaction& tx, const crypto::hash& id, uint64_t size, uint64_t fee)
  {
    EXPECT_TRUE(pool.have_tx(id));
    EXPECT_EQ(currency::get_transaction_hash(tx), id);
    EXPECT_EQ(currency::get_object_blobsize(tx), size);
    EXPECT_EQ(123u, fee);
    ++pool_events;
  });
  const auto id = currency::get_transaction_hash(genesis.miner_tx);
  const auto size = currency::get_object_blobsize(genesis.miner_tx);
  ASSERT_TRUE(pool.do_insert_transaction(genesis.miner_tx, id, size, false, 123, currency::null_hash, 0));
  ASSERT_TRUE(pool.do_insert_transaction(genesis.miner_tx, id, size, false, 123, currency::null_hash, 0));
  EXPECT_EQ(1u, pool_events);
  auto kept_id = id;
  kept_id.data[0] ^= 1;
  ASSERT_TRUE(pool.do_insert_transaction(genesis.miner_tx, kept_id, size, true, 123, currency::null_hash, 0));
  EXPECT_EQ(1u, pool_events);
  currency::transaction invalid_tx{};
  currency::tx_verification_context tvc{};
  EXPECT_FALSE(core.handle_incoming_tx(invalid_tx, tvc, false));
  EXPECT_EQ(1u, pool_events);
}

TEST_F(zmq_rpc, existing_rpc_success_has_native_result_and_numeric_id)
{
  initialize_core();
  ASSERT_TRUE(initialized);
  epee::serialization::portable_storage response;
  ASSERT_TRUE(response.load_from_json(rpc.handle_zmq_request(
    R"({"jsonrpc":"2.0","id":42,"method":"getblockcount","params":{}})", true)));
  uint64_t id = 0;
  ASSERT_TRUE(response.get_value("id", id, nullptr));
  EXPECT_EQ(42u, id);
  auto result = response.open_section("result", nullptr, false);
  ASSERT_TRUE(result != nullptr);
  uint64_t count = 0;
  ASSERT_TRUE(response.get_value("count", count, result));
  EXPECT_EQ(core.get_current_blockchain_size(), count);
}

TEST_F(zmq_rpc, native_chain_pool_and_mining_notifications_over_pub)
{
  initialize_core();
  ASSERT_TRUE(initialized);
  std::atomic<unsigned> failures{0};
  auto server = currency::start_zmq(options({"--zmq-pub", "tcp://127.0.0.1:*"}),
    core, rpc, [&] { ++failures; });
  ASSERT_TRUE(server != nullptr);
  std::unique_ptr<void, zmq_context_deleter> context(zmq_ctx_new());
  ASSERT_TRUE(context != nullptr);
  std::unique_ptr<void, zmq_socket_deleter> sub(zmq_socket(context.get(), ZMQ_SUB));
  ASSERT_TRUE(sub != nullptr);
  const int timeout = 1000, linger = 0;
  ASSERT_EQ(0, zmq_setsockopt(sub.get(), ZMQ_RCVTIMEO, &timeout, sizeof(timeout)));
  ASSERT_EQ(0, zmq_setsockopt(sub.get(), ZMQ_LINGER, &linger, sizeof(linger)));
  ASSERT_EQ(0, zmq_setsockopt(sub.get(), ZMQ_SUBSCRIBE, "", 0));
  ASSERT_EQ(0, zmq_connect(sub.get(), server->pub_endpoints().front().c_str()));
  bool connected = false;
  for (unsigned attempt = 0; attempt < 30 && !connected; ++attempt)
  {
    ASSERT_TRUE(server->publish("ready:{}"));
    zmq_pollitem_t item{sub.get(), 0, ZMQ_POLLIN, 0};
    ASSERT_GE(zmq_poll(&item, 1, 50), 0);
    if (item.revents)
    {
      EXPECT_EQ("ready:{}", receive_frame(sub.get()));
      connected = true;
    }
  }
  ASSERT_TRUE(connected);
  while (true)
  {
    zmq_pollitem_t item{sub.get(), 0, ZMQ_POLLIN, 0};
    ASSERT_GE(zmq_poll(&item, 1, 50), 0);
    if (!item.revents)
      break;
    receive_frame(sub.get());
  }

  auto expect_event = [&](const std::string& topic, bool array)
  {
    const auto frame = receive_frame(sub.get());
    EXPECT_EQ(topic + ":", frame.substr(0, topic.size() + 1));
    const auto json = frame.substr(topic.size() + 1);
    EXPECT_FALSE(json.empty());
    EXPECT_EQ(array ? '[' : '{', json.front());
    picojson::value parsed;
    EXPECT_EQ(std::string(), picojson::parse(parsed, json)) << topic << ": " << json;
    EXPECT_TRUE(array ? parsed.is<picojson::array>() : parsed.is<picojson::object>()) << topic;
    return json;
  };

  currency::block genesis{};
  ASSERT_TRUE(core.get_blockchain_storage().get_top_block(genesis));
  ASSERT_TRUE(core.set_genesis_block(genesis));
  const auto chain_json = expect_event("json-minimal-chain_main", false);
  EXPECT_NE(std::string::npos, chain_json.find("\"first_height\":0"));
  EXPECT_NE(std::string::npos, chain_json.find(epee::string_tools::pod_to_hex(currency::get_block_hash(genesis))));
  const auto full_chain = expect_event("json-full-chain_main", true);
  currency::block decoded_block{};
  ASSERT_TRUE(currency::parse_and_validate_block_from_blob(
    notification_blob(full_chain, currency::get_block_hash(genesis)), decoded_block));
  EXPECT_EQ(genesis, decoded_block);
  const auto miner_json = expect_event("json-full-miner_data", false);
  EXPECT_NE(std::string::npos, miner_json.find("\"height\":1"));
  EXPECT_NE(std::string::npos, miner_json.find("\"pos_difficulty\":"));

  auto& pool = core.get_tx_pool();
  const auto id = currency::get_transaction_hash(genesis.miner_tx);
  ASSERT_TRUE(pool.do_insert_transaction(genesis.miner_tx, id, currency::get_object_blobsize(genesis.miner_tx),
    false, 123, currency::null_hash, 0));
  const auto pool_json = expect_event("json-minimal-txpool_add", true);
  EXPECT_NE(std::string::npos, pool_json.find("\"fee\":123"));
  const auto full_pool = expect_event("json-full-txpool_add", true);
  currency::transaction decoded_tx{};
  ASSERT_TRUE(currency::parse_and_validate_tx_from_blob(notification_blob(full_pool, id), decoded_tx));
  EXPECT_EQ(genesis.miner_tx, decoded_tx);
  server->stop();
  EXPECT_EQ(0u, failures);
}
