# Daemon ZeroMQ interfaces

PDC provides optional ZeroMQ request/reply RPC and block/mempool notifications.
Both are disabled by default, independently of HTTP RPC. This is a PDC protocol:
topic names and single-frame framing follow Monero, but block, transaction,
mining, and RPC payloads are **not** interchangeable with Monero.

## Build

libzmq is vendored as the `contrib/zeromq` Git submodule, pinned to upstream
v4.3.5 (`622fc6dde99ee172ebaa9c8628d85a7a1995a21d`). Initialize it before enabling ZMQ:

```sh
git submodule update --init contrib/zeromq
cmake -S . -B build -DENABLE_ZMQ=ON # plus your normal PDC build options
cmake --build build --target daemon
```

`ENABLE_ZMQ` defaults to `OFF`; existing builds and wallet/mobile dependencies
are unchanged. A ZMQ-enabled daemon does not require ZMQ support in simplewallet.
CMake builds and links the vendored static library on all supported desktop
platforms. No system libzmq, cppzmq, pkg-config, or libsodium installation is
required. Optional libzmq transports, CURVE, upstream tests, tools, and docs are
disabled; PDC's own tests remain controlled by PDC's `BUILD_TESTS` option.
Recursive clones and the existing recursive CI checkout initialize this submodule
alongside the other dependencies.

## Run

```sh
build/src/pdcd --zmq-rpc-bind-port 19112 \
  --zmq-pub tcp://127.0.0.1:19113
```

Options are also accepted in the daemon configuration file, without the `--`:

| Option | Default | Meaning |
|---|---|---|
| `zmq-rpc-bind-port` | `0` | RPC TCP port; zero disables request/reply |
| `zmq-rpc-bind-ip` | `127.0.0.1` | IPv4 or IPv6 literal |
| `zmq-pub` | none | Publication endpoint; repeat for multiple endpoints |
| `no-zmq` | false | Overrides both interfaces |
| `restricted-zmq-rpc` | false | Restricts ZMQ RPC to the read-only methods below |
| `confirm-zmq-rpc-external-bind` | false | Required for non-loopback RPC binds |

Use explicit ports for either network; example ports above are not reserved or
automatically selected by PDC. PUB can run without request/reply and vice versa.
Endpoint bind failures are fatal startup errors.

**Neither interface provides encryption or authentication.** Keep endpoints on
loopback, or use firewall restrictions and an SSH tunnel to trusted clients.
External RPC requires explicit confirmation, even in restricted mode. PUB exposes
public blockchain and accepted mempool data. It does not publish private wallet
data or transactions kept only for block processing.

## Request/reply RPC

Connect a ZeroMQ `REQ` socket to the RPC endpoint. Send a **single frame** containing
a JSON-RPC 2.0 request and receive a single JSON response frame:

```json
{"jsonrpc":"2.0","id":1,"method":"getblockcount","params":{}}
```

Methods, parameter types, results, errors, and synchronization checks are those
of PDC's existing HTTP `/json_rpc` interface. Legacy HTTP paths and binary HTTP
RPCs are not exposed through this transport. JSON-RPC batches and no-response
notifications are not supported; every REQ receives a reply. Include `jsonrpc`,
`id`, `method`, and `params` in requests. Unknown methods return `-32601`,
malformed JSON returns `-32700`, and invalid requests return `-32600`.
Multipart requests are rejected without preventing subsequent requests.

Restricted mode allows only:

* `getblockcount`, `getlastblockheader`, `getblockheaderbyhash`,
  `getblockheaderbyheight`
* `getinfo`, `get_pool_info`, `get_all_pool_tx_list`, `get_tx_details`,
  `get_pool_txs_brief_details`, `get_current_core_tx_expiration_median`

These are PDC method names, not Monero's separate ZMQ RPC method catalog.
Restricted mode applies only to ZMQ and does not change HTTP RPC policy.

## Event subscriptions

Connect a ZeroMQ `SUB` socket to a PUB endpoint and subscribe to a topic prefix,
for example `json-minimal-chain_main:`. Each message is **one frame**:

```text
topic-name:JSON
```

There is no multipart topic frame, NUL terminator, or Bitcoin-style sequence
frame. Split on the **first** colon. All hashes are lowercase hexadecimal.

| Topic | PDC JSON payload |
|---|---|
| `json-minimal-chain_main` | `{"first_height":123,"first_prev_id":"<hash>","ids":["<hash>"]}` |
| `json-full-chain_main` | Array of `{"id":"<block hash>","blob":"<canonical PDC block hex>"}` |
| `json-minimal-txpool_add` | Array of `{"id":"<hash>","blob_size":1234,"fee":1000000000}` |
| `json-full-txpool_add` | Array of `{"id":"<transaction hash>","blob":"<canonical PDC transaction hex>"}` |
| `json-full-miner_data` | `{"height":124,"prev_id":"<hash>","pow_difficulty":"123","pos_difficulty":"456"}` |

`chain_main` is published after successful database commit, for new main-chain
blocks only. A successful reorganization reports the replacement blocks in
ascending height order, starting at the fork height. Uncommitted/invalid blocks
and alternative blocks that do not become main-chain blocks are not published.
`first_height` is zero-based; `first_prev_id` is the predecessor of the first
replacement block. It can therefore identify a reorganization.

`txpool_add` reports newly committed, non-`kept_by_block` transactions, not failed
submissions or duplicate insertions. Fees use atomic PDC units. PDC does not
define Monero transaction weight, so minimal events do not include `weight`.
Full events carry lossless canonical PDC binary objects encoded as hexadecimal,
not Monero transaction/block JSON. Decode `blob` with PDC's block/transaction
deserializer. This avoids PDC's diagnostic JSON serializer, which is not a valid
wire format for all transaction extras.
There are no transaction-removal or chain-detachment topics.

`miner_data` follows main-chain changes and describes the next height and tip.
Both difficulties are decimal strings, since PDC has separate PoW and PoS
difficulties. It is an invalidation hint, **not** a Monero mining template:
it does not contain Monero's seed hash, backlog, or reward/weight fields.
Fetch a PDC block template through RPC when needed. Mempool changes are signaled
by `txpool_add`, not by an additional `miner_data` event.

## Delivery, resource limits, and shutdown

ZeroMQ PUB/SUB is best-effort, not a durable event log. Initial subscription
setup, slow subscribers, reconnects, and shutdown can lose notifications.
There is no replay or initial-state message. Fetch an initial snapshot through
RPC and periodically reconcile height/tip and mempool state; never treat an event
as independently verified blockchain or wallet state. A wallet can use events
to trigger RPC refreshes, but must retain catch-up/recovery logic.
Do not assume a total ordering between concurrently processed chain and pool
events.

One worker owns all ZMQ sockets. Core callbacks enqueue notifications without
waiting for subscribers. The application queue is limited to 32 MiB, individual
notifications/incoming request frames to 16 MiB, and socket high-water marks to
1,000 messages.
Oversized incoming frames are disconnected by libzmq. Oversized notifications
and application-queue overflow drop the affected event and log a resynchronization
warning; blockchain processing continues. Unexpected transport failures are
logged and request daemon shutdown rather than silently abandoning the service.
Normal shutdown stops ZMQ before core deinitialization and discards pending
notifications without waiting for disconnected clients.

## Tests

```sh
cmake -S . -B build -DENABLE_ZMQ=ON -DBUILD_TESTS=ON
cmake --build build --target zmq_tests zmq_rpc_tests
ctest --test-dir build -R '^zmq(_rpc)?_tests$' --output-on-failure
```
