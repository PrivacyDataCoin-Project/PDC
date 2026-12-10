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
cmake --build build --target daemon simplewallet
```

`ENABLE_ZMQ` defaults to `OFF` for local configures; release CI passes
`-DENABLE_ZMQ=ON` and links static `libzmq` from this submodule. Disabled builds and mobile dependencies
are unchanged. A ZMQ-enabled daemon does not require ZMQ support in simplewallet.
CMake builds and links the vendored static library on all supported desktop
platforms. No system libzmq, cppzmq, pkg-config, or libsodium installation is
required. Optional libzmq transports, CURVE, upstream tests, tools, and docs are
disabled; PDC's own tests remain controlled by PDC's `BUILD_TESTS` option.
libzmq itself remains under the Mozilla Public License 2.0 (`contrib/zeromq/LICENSE`);
linking it does not relicense PDC's MIT code.
Recursive clones and the existing recursive CI checkout initialize this submodule
alongside the other dependencies.

## Run

```sh
build/src/pdcd --zmq-rpc-bind-port 19112 \
  --zmq-pub tcp://127.0.0.1:19113
# optional: also emit json-full-* hex payloads
# build/src/pdcd ... --zmq-pub-full
```

Options are also accepted in the daemon configuration file, without the `--`:

| Option | Default | Meaning |
|---|---|---|
| `zmq-rpc-bind-port` | `0` | RPC TCP port; zero disables request/reply |
| `zmq-rpc-bind-ip` | `127.0.0.1` | IPv4 literal only. IPv6, including `::1` and `fe80::`, is rejected |
| `zmq-pub` | none | Publication endpoint; repeat for multiple endpoints. IPv6 endpoints are rejected |
| `zmq-pub-full` | false | Also publish `json-full-*` (hex blobs and `miner_data`). Default is minimal topics only |
| `no-zmq` | false | Overrides both interfaces |
| `restricted-zmq-rpc` | false on loopback; forced on any non-loopback bind | Restricts ZMQ RPC to the read-only methods below |
| `confirm-zmq-rpc-external-bind` | false | Required to bind RPC outside loopback. Restricted mode is still forced |

Use explicit ports for either network; example ports above are not reserved or
automatically selected by PDC. PUB can run without request/reply and vice versa.
Endpoint bind failures are fatal startup errors.

**Neither interface provides encryption or authentication.** Keep endpoints on
loopback, or use firewall restrictions and an SSH tunnel to trusted clients.
External RPC requires explicit confirmation. Any non-loopback RPC bind is forced
into restricted mode; `--restricted-zmq-rpc` cannot be turned off for that bind.
`ZMQ_IPV6` is left disabled. Bracketed and bare IPv6 endpoints are rejected with
an error before bind, including forms such as `tcp://fe80::1:port` and `tcp://::1:port`
that do not contain `://[`. `127.0.0.1` and `localhost` clients continue to work
against an IPv4 loopback socket. PUB exposes public blockchain and accepted
mempool data. It does not publish private wallet data or transactions kept only
for block processing.

## Simplewallet synchronization over ZMQ

HTTP stays the daemon data transport by default, including builds with
`ENABLE_ZMQ=ON`. A default wallet therefore still syncs with a default daemon
and with public HTTP nodes. ZMQ is used only when requested explicitly:

* `--daemon-transport zmq`
* `--daemon-address tcp://host:port`
* `--daemon-zmq-rpc tcp://host:port`

The existing wallet RPC codecs, block processing, and validation are reused;
the data travels over ZMQ REQ/REP, not HTTP. There is **no automatic HTTP
fallback** once ZMQ is selected.

The wallet also subscribes to
`json-minimal-chain_main:` and `json-minimal-txpool_add:` at
`tcp://<daemon-host>:19113`. This is a wallet connection default, not an
automatically enabled daemon port: start the daemon with `--zmq-pub` as above.
ZMQ request/reply must also be enabled on the daemon for synchronization.

```sh
build/src/simplewallet --wallet-file my.wallet \
  --daemon-transport zmq \
  --daemon-address tcp://127.0.0.1:19112 \
  --daemon-zmq-pub tcp://127.0.0.1:19113
```

`--daemon-address tcp://host:port` selects the ZMQ request/reply endpoint.
An existing HTTP-style daemon address can still supply the host; in ZMQ mode
the default RPC endpoint is then `tcp://<host>:19112`, not the HTTP port.
`--daemon-zmq-rpc tcp://host:port` overrides that RPC endpoint explicitly.
`--daemon-zmq-pub` independently overrides the PUB endpoint. Only IPv4/hostname
TCP ZMQ endpoints are supported (IPv6 is not implemented in PDC).

HTTP remains the default, including when the daemon address is omitted
(`http://localhost:<rpc-port>`):

```sh
build/src/simplewallet --wallet-file my.wallet \
  --daemon-address http://127.0.0.1:19211
```

Builds without ZMQ support keep that HTTP default; explicitly requesting
`--daemon-transport zmq` in such a build reports an error. PUB payloads are only
refresh hints and never directly modify wallet state. Wallet transaction relay
privacy/Tor settings are unchanged by selection of the synchronization transport.

While connected, a block or mempool event schedules a refresh and mempool scan.
Bursts are coalesced, with at most one automatic refresh every two seconds.
A 60-second reconciliation refresh recovers missed events, including mempool
removals and subscription setup races. Connecting or reconnecting also schedules
a catch-up refresh. An idle notification connection does not poll the daemon
every two seconds; only the local scheduler is checked every 200 milliseconds.

An unavailable/disconnected publisher, `--no-daemon-zmq`, or a build without
ZMQ support uses two-second refresh polling, with an explicit log message.
Polling uses the selected data transport: losing PUB does **not** switch a
ZMQ wallet to HTTP. If ZMQ RPC itself is unavailable, the wallet reports failure
and retries; HTTP must be explicitly selected.
Connection interruptions are retried automatically; failed wallet refreshes
retry after two seconds even if the notification connection remains healthy.
PoS mining retains its independent two-second iteration schedule.

Console commands and background refreshes are serialized against the same
wallet; refresh pauses while a command (including a password prompt) holds it.
Manual `refresh` remains available. In console mode, `--no-refresh` now disables
both startup and background refresh; it does not disable a manual refresh.
Offline mode never starts a subscriber or automatic refresh worker. One-shot
console commands do not start a background worker either.

PUB connections are unencrypted and unauthenticated. Use only a trusted endpoint
and network or an SSH tunnel, just as for other daemon interfaces.

## Logging

In the daemon console, `set_log 2` enables a `ZMQ published` entry after each
successful PUB send, containing only the topic and frame size in bytes.
This confirms submission to the PUB socket, not delivery to any subscriber.

In the simplewallet console, `set_log 2` logs received
notification topics and frame sizes, plus automatic refresh start/completion,
blocks fetched, and wallet height. Receipt confirms arrival at the wallet;
refresh completion confirms that block refresh and mempool scanning finished.
These messages do not log notification payloads or wallet secrets.

Simplewallet writes these entries to its log file (`--log-file`). Run
`enable_console_logger` to also show them in its console; it follows the current
`set_log` level. For startup diagnostics or wallet-RPC mode, use `--log-level 2`.
The daemon accepts `--log-level 2` as well. Levels 0 and 1 omit routine
publication, receipt, and refresh diagnostics. Existing connection/disconnection,
fallback notices, and errors retain their normal visibility.

## Request/reply RPC

Connect a ZeroMQ `REQ` socket to the RPC endpoint. Send a **single frame** containing
a JSON-RPC 2.0 request and receive a single JSON response frame:

```json
{"jsonrpc":"2.0","id":1,"method":"getblockcount","params":{}}
```

Methods, parameter types, results, errors, and synchronization checks are those
of PDC's existing HTTP `/json_rpc` interface. Legacy/binary wallet operations
use the separate binary envelope below, not JSON-RPC method aliases.
JSON-RPC batches and no-response
notifications are not supported; every REQ receives a reply. Include `jsonrpc`,
`id`, `method`, and `params` in requests. Unknown methods return `-32601`,
malformed JSON returns `-32700`, and invalid requests return `-32600`.
Multipart requests are rejected without preventing subsequent requests.

Restricted mode allows only:

* `getblockcount`, `getlastblockheader`, `getblockheaderbyhash`,
  `getblockheaderbyheight`
* `getinfo`, `get_pool_info`, `get_all_pool_tx_list`, `get_tx_details`,
  `get_pool_txs_brief_details`, `get_current_core_tx_expiration_median`
* Wallet synchronization reads: `get_est_height_from_date`, `get_alias_details`,
  `get_alias_by_address`, `get_alias_reward`, `get_all_alias_details`,
  `get_aliases`, `get_blocks_details`, `get_asset_info`, `getrandom_outs1`,
  `getrandom_outs3`, `getrandom_outs4`

These are PDC method names, not Monero's separate ZMQ RPC method catalog.
Restricted mode applies only to ZMQ and does not change HTTP RPC policy.

### Binary wallet RPC envelope

The PDC wallet extension uses the same REQ/REP socket and single-frame framing.
Both requests and replies start with the eight ASCII bytes `PDCWRPC1`, without
a terminating NUL, followed by PDC/epee portable-storage binary serialization:

* Request: `uri` (string), `body` (binary string).
* Reply: `code` (uint32), `body` (binary string).

The body retains the existing operation's exact binary or JSON encoding. Codes
use HTTP-style values (`200`, `400`, `403`, `413`, `500`) for compatibility with
the existing codecs; no HTTP connection or HTTP wire headers are involved.
Nested binary envelopes are rejected.

Read-only routes available in restricted mode:

* `/getheight`, `/getinfo`, `/gettransactions`
* `/getblocks.bin`, `/get_o_indexes.bin`, `/get_tx_pool.bin`
* `/getrandom_outs1.bin`, `/getrandom_outs3.bin`, `/getrandom_outs4.bin`
* `/check_keyimages.bin`, `/get_pos_details.bin`
* `/json_rpc`, subject to the same restricted JSON-RPC method allowlist above

Unrestricted mode additionally supports `/sendrawtransaction`, `/force_relay`,
`/start_mining`, and `/stop_mining`; other legacy routes are not exposed.
Restricted mode permits wallet synchronization but not transaction submission
or staking/block submission. On loopback, remove the restricted flag only when
those write operations are needed. A non-loopback bind stays restricted.
Blocked writes report code `403` with the `--restricted-zmq-rpc` flag and guidance
to remove it on a trusted endpoint. Wallets surface this daemon rejection rather
than reporting a lost connection.
Wallet RPC transfer failures with code `-4` report the wallet error code when
available, or the exception description otherwise, rather than an empty message.

JSON-RPC requests are limited to 1 MiB and 32 levels of nesting. A non-recursive
scan enforces those limits, then the epee JSON reader parses the object once.
Binary wallet RPC frames stay limited to 16 MiB and replies to 64 MiB. Block synchronization
batches are shortened to fit; the next request resumes from the returned chain
history, without changing block contents. An individual block or another
operation's response that exceeds the limit returns `413` explicitly.

One client worker owns the persistent REQ socket, including across interactive
and automatic refresh calls. Timed-out or malformed replies cause socket
replacement before another request. A failed operation is not automatically
replayed by the transport, avoiding ambiguous duplicate write requests.
Wallet shutdown cancels a pending ZMQ request rather than waiting for its full
connection timeout.

## Event subscriptions

Connect a ZeroMQ `SUB` socket to a PUB endpoint and subscribe to a topic prefix,
for example `json-minimal-chain_main:`. Each message is **one frame**:

```text
topic-name:JSON
```

There is no multipart topic frame, NUL terminator, or Bitcoin-style sequence
frame. Split on the **first** colon. All hashes are lowercase hexadecimal.

| Topic | When | PDC JSON payload |
|---|---|---|
| `json-minimal-chain_main` | always with `--zmq-pub` | `{"first_height":123,"first_prev_id":"<hash>","ids":["<hash>"]}` |
| `json-minimal-txpool_add` | always with `--zmq-pub` | Array of `{"id":"<hash>","blob_size":1234,"fee":1000000000}` |
| `json-full-chain_main` | only with `--zmq-pub-full` | Array of `{"id":"<block hash>","blob":"<canonical PDC block hex>"}` |
| `json-full-txpool_add` | only with `--zmq-pub-full` | Array of `{"id":"<transaction hash>","blob":"<canonical PDC transaction hex>"}` |
| `json-full-miner_data` | only with `--zmq-pub-full` | `{"height":124,"prev_id":"<hash>","pow_difficulty":"123","pos_difficulty":"456"}` |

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

One worker owns all ZMQ sockets. Core callbacks only enqueue a snapshot under
the caller's lock: for the pool, id/fee/size (and the transaction object only
when `--zmq-pub-full` is set); for the chain, the committed blocks (and next
difficulties only when full topics are enabled). Every PUB frame for an event
is built **once** on the ZMQ thread. The application queue is strictly FIFO, so
a mempool notify that runs before a later chain notify keeps pool-then-chain
order (same rule clients use in Monero). By default only `json-minimal-*`
topics are published; `--zmq-pub-full` adds `json-full-chain_main`,
`json-full-txpool_add`, and `json-full-miner_data` without changing their wire
shape. Enabling PUB therefore does not hex-encode every block under the pool
lock during initial sync unless full topics are requested.
The application queue is limited to 32 MiB, individual
notifications/incoming request frames to 16 MiB, and socket high-water marks to
1,000 messages.
Oversized incoming frames are disconnected by libzmq. Oversized notifications
and application-queue overflow drop the affected event and log a resynchronization
warning; blockchain processing continues. A handler exception or a failed RPC
reply is logged and, when a reply can still be written, returned as JSON-RPC
`-32603`. That does not stop the daemon. Only context and socket failures
(poll, receive, or a dead context) are logged and request daemon shutdown.
Normal shutdown stops ZMQ before core deinitialization and discards pending
notifications without waiting for disconnected clients.

## Tests

```sh
cmake -S . -B build -DENABLE_ZMQ=ON -DBUILD_TESTS=ON
cmake --build build --target zmq_tests zmq_rpc_tests
cmake --build build --target wallet_refresh_tests zmq_wallet_tests
ctest --test-dir build -R '^(wallet_refresh|zmq|zmq_rpc|zmq_wallet)_tests$' --output-on-failure
```

`wallet_refresh_tests` checks the polling-only implementation even in a
ZMQ-enabled build; `zmq_wallet_tests` covers notifications, reconciliation,
refresh retries, disconnect fallback, reconnect catch-up, and idle shutdown.
`zmq_rpc_tests` also verifies binary wallet RPC, restricted-mode enforcement,
timeout/socket recovery, and a generated wallet's initial synchronization and
mempool scan with HTTP unavailable.
