# PDC organization repository inventory

## Scope and method

Snapshot taken 2026-12-01 from the authenticated GitHub API endpoint
`orgs/PrivacyDataCoin-Project/repos` using `--paginate`. It returned **23
repositories**: 13 with `private=false` and 10 with `private=true`. The table
records repository metadata and last push time; `archived=false` is GitHub
metadata, not evidence that a project is maintained or safe. A private
repository's visible metadata alone does not prove source access; authenticated
content access was separately confirmed for the ten private repositories.
No production service was contacted.

The local core checkout is `PrivacyDataCoin-Project/PDC`, branch `pqc`, based
on `02d81c42949906b26f408544e65d9f4a1efba299`; that commit matched upstream
`master` when checked. Test commands and results for that checkout are in
[test-report.md](test-report.md).

## Organization snapshot

| Repository | Description (GitHub) | Visibility | Archived | Default branch | Language | Last push (UTC) | Last metadata update (UTC) | Criticality / PQC relevance | Code audit / tests |
|---|---|---|---|---|---|---|---|---|---|
| [PDC](https://github.com/PrivacyDataCoin-Project/PDC) | Secure. Scalable. Easy to Use | Public | No | `master` | C++ | 2026-11-30 | 2026-11-11 | Critical: ledger, wallet, cryptography, consensus | Core source and release workflows reviewed; targeted tests passed, `coretests` incomplete; platform signing differs by workflow. |
| [pdc_ui](https://github.com/PrivacyDataCoin-Project/pdc_ui) | UI development from Zano project | Public | No | `master` | JavaScript | 2026-11-30 | 2026-11-07 | High: desktop wallet UI and RPC client | UI audit document inspected; current source/bundle parity and tests not verified. |
| [pdcwallet_ios](https://github.com/PrivacyDataCoin-Project/pdcwallet_ios) | PDC iOS/Android Flutter wallet + native plain_wallet FFI | Private | No | `main` | Dart | 2026-11-28 | 2026-11-09 | High: mobile wallet and native FFI/key custody | RPC transport, PBKDF2 caller, and biometric password storage inspected; seed/private-key secure storage not found in inspected calls. HTTPS/loopback transport mitigation pushed to `pqc`; focused tests added, Flutter unavailable; not merged/deployed. |
| [pdc-tipbot](https://github.com/PrivacyDataCoin-Project/pdc-tipbot) | Custodial PDC TipBot (Telegram + Matrix) | Public | No | `master` | Python | 2026-11-26 | 2026-10-29 | High: custodial hot-wallet and wallet-RPC integration | Wallet RPC client and custody model inspected. HTTPS-except-loopback and redirect protections pushed to `pqc`; tests added, pytest unavailable; not merged/deployed. |
| [pdc-explorer](https://github.com/PrivacyDataCoin-Project/pdc-explorer) | Block explorer for Privacy Data Coin (PDC) | Public | No | `master` | TypeScript | 2026-11-22 | 2026-10-29 | Medium: transaction/chain data and price integrations | README/manifests and limited tests reviewed; application security source audit incomplete. |
| [PrivacyDataCoin-Project.github.io](https://github.com/PrivacyDataCoin-Project/PrivacyDataCoin-Project.github.io) | privacydatacoin.com | Public | No | `main` | HTML | 2026-11-19 | 2026-11-11 | Low: public website and release links | Metadata/README-level review only. |
| [.github](https://github.com/PrivacyDataCoin-Project/.github) | Organization profile for Privacy Data Coin | Public | No | `main` | — | 2026-11-18 | 2026-09-30 | Medium: organization-wide templates/workflows | Source/build/test review pending. |
| [pdcdocs](https://github.com/PrivacyDataCoin-Project/pdcdocs) | English documentation for Privacy Data Coin. | Public | No | `main` | HTML | 2026-11-18 | 2026-11-11 | Medium: user/developer documentation | Metadata/README-level review only. |
| [pdc-funding](https://github.com/PrivacyDataCoin-Project/pdc-funding) | PDC community funding (FFS-style). Live: https://funding.privacydatacoin.com | Public | No | `main` | Python | 2026-11-18 | 2026-10-30 | High: funding workflow and wallet integration | Secure-cookie defaults and insecure non-loopback bind rejection pushed to `pqc`; four dependency-free config checks passed, pytest unavailable. Not merged/deployed; deployment validation remains open. |
| [pdc_trade_backend](https://github.com/PrivacyDataCoin-Project/pdc_trade_backend) | PDC Trade backend (model: hyle-team/zano_trade_backend) | Private | No | `dev` | TypeScript | 2026-11-04 | 2026-10-26 | High: trade and transaction coordination | Auth/TSS and withdrawal worker reviewed; secure RPC transport, mandatory sidecar token/loopback, and ambiguous payout quarantine pushed to `pqc`. Focused Go listener test and SQL smoke check passed; Vitest/full Go tests unavailable; not merged/deployed. |
| [pdc-messenger](https://github.com/PrivacyDataCoin-Project/pdc-messenger) | PDC Messenger (Matrix client + claim) | Private | No | `main` | JavaScript | 2026-10-30 | 2026-10-30 | Medium: messaging and wallet claims | One-use challenge and RPC signature trust reviewed. HTTPS-except-loopback and redirect protections pushed to `pqc`; tests added, Vitest unavailable; not merged/deployed. |
| [pdc_trade_frontend](https://github.com/PrivacyDataCoin-Project/pdc_trade_frontend) | PDC Trade frontend (model: hyle-team/zano_trade_frontend) | Private | No | `dev` | TypeScript | 2026-10-30 | 2026-10-30 | High: user transaction/trade flow | Legacy JWT uses localStorage; API defaults HTTPS and wallet-RPC proxy is production-disabled/method-allowlisted; no tests run. |
| [pdc_web3](https://github.com/PrivacyDataCoin-Project/pdc_web3) | PDC TypeScript SDK for Wallet RPC, Daemon RPC and Browser Extension bridge | Public | No | `dev` | TypeScript | 2026-10-29 | 2026-10-29 | High: Wallet/Daemon RPC and extension bridge SDK | HTTPS-except-loopback and Node redirect protections pushed to `pqc`; tests added, Vitest unavailable. Browser-managed redirects remain a limitation; not merged/deployed. |
| [oracle](https://github.com/PrivacyDataCoin-Project/oracle) | PDC off-chain price oracle (signed USD feed) + L1 oracle integration docs | Private | No | `main` | TypeScript | 2026-10-29 | 2026-10-29 | High: signed price feed and L1 oracle integration | Ed25519 feed signing/freshness/sequence inspected; downstream consumers and deployment key custody unverified; no tests run. |
| [pdc-networkbot](https://github.com/PrivacyDataCoin-Project/pdc-networkbot) | PDC Telegram network bot | Private | No | `master` | Python | 2026-10-27 | 2026-10-27 | Low: network monitoring bot | Environment endpoints/token config partly reviewed; source response truncated; no tests run. |
| [pdc_utils_js](https://github.com/PrivacyDataCoin-Project/pdc_utils_js) | JS helpers for PDC developers (model: hyle-team/zano-utils-js) | Private | No | `dev` | TypeScript | 2026-10-23 | 2026-10-23 | Medium: shared developer and wallet utilities | Address shape validation inspected; checksum not verified by helper; no tests run. |
| [pdc_native_lib](https://github.com/PrivacyDataCoin-Project/pdc_native_lib) | PDC Multi-platform Plain Wallet API (C++ core + bindings) | Private | No | `dev` | C++ | 2026-10-13 | 2026-10-13 | High: native wallet API and key handling | Source identifies current implementation as a skeleton without wallet core; no tests run. |
| [pdc_atomic_swap_example](https://github.com/PrivacyDataCoin-Project/pdc_atomic_swap_example) | Example of atomic swap process on nodejs | Private | No | `dev` | JavaScript | 2026-10-13 | 2026-10-13 | High: cross-chain swap integration example | Demo calls wallet RPC; no standalone replay/timeout/refund validation; no tests run. |
| [RandomARQ](https://github.com/PrivacyDataCoin-Project/RandomARQ) | Proof of work algorithm based on random code execution | Public | No | `master` | C++ | 2026-10-09 | 2026-10-09 | High: PoW implementation and miner compatibility | README/CMake inventory; core integration source reviewed separately; no separate RandomARQ tests run. |
| [miniupnp](https://github.com/PrivacyDataCoin-Project/miniupnp) | UPnP IGD implementation | Public | No | `pdc` | — | 2026-10-09 | 2026-10-09 | Low: network discovery dependency | README-level purpose review; implementation/build/tests not reviewed. |
| [tor-connect](https://github.com/PrivacyDataCoin-Project/tor-connect) | Thin tor client library | Public | No | `pdc` | — | 2026-10-09 | 2026-10-09 | Medium: Tor connectivity dependency | `tor-connect.cpp` main loop inspected; PDC CMake compiles file into library, final object linkage not established; no tests run. |
| [FFI](https://github.com/PrivacyDataCoin-Project/FFI) | PDC 2.4.2 iOS wallet FFI | Private | No | `main` | C++ | 2026-10-11 | 2026-10-11 | High: legacy iOS wallet FFI | Secret values cross JSON C ABI; explicit wipe not found in inspected file; broader validation/lifetime and tests unknown. |
| [media](https://github.com/PrivacyDataCoin-Project/media) | Privacy Data Coin graphics. | Public | No | `main` | — | 2026-10-11 | 2026-10-11 | Low: graphics/assets | Metadata-only; no PQC-relevant code expected. |

## Architecture and dependency map

- `PDC` contains the consensus node, CLI wallet, core cryptography and desktop
  GUI integration. Its `.gitmodules` declares RandomARQ, secp256k1, JWT-C++,
  miniupnp and Tor dependencies.
- `pdc_ui` is the separately maintained desktop UI. `pdcwallet_ios`,
  `pdc_native_lib` and `FFI` represent mobile/native wallet paths and must
  preserve seed/key recovery and RPC compatibility during any migration.
- `pdc_web3` supplies Wallet RPC, Daemon RPC and browser-extension bridge
  clients; `pdc_trade_backend` and `pdc_trade_frontend` are separate trade
  components. `oracle` provides signed price-feed and L1-oracle integration.
- `pdc_atomic_swap_example` is a cross-chain integration example. `pdc-tipbot`
  is explicitly custodial and uses wallet RPC; `pdc-funding` and
  `pdc-networkbot` also integrate with PDC services.
- `pdc-explorer`, `pdcdocs` and the public website consume protocol data and
  describe user-facing compatibility. The explorer documents daemon RPC and
  price-feed integrations.
- `RandomARQ`, `miniupnp` and `tor-connect` are protocol/network dependencies.
  Their presence in the organization inventory does not by itself establish
  the exact code revision used by a given PDC build; submodule pinning governs
  that relationship.

## Coverage limits and priorities

Authenticated source content was accessible for all ten private repositories.
The bounded code paths reviewed are described in the table and
[ecosystem audit](ecosystem-audit.md); this is not a full audit. Mobile seed storage, native FFI behavior beyond the inspected file,
trade chain-identity enforcement, complete dependencies and several
repository build/test setups remain unknown. Production configurations and external exchange,
hardware-wallet or deployed bridge integrations were not established.

## Build and test tooling observed

These are manifest/workflow observations, not test results, except where
`test-report.md` records an executed core test:

- **PDC:** CMake/CTest; `BUILD_TESTS` defaults off. The inspected Linux and
  Windows release workflows configure tests off. Targeted core CTest suites
  are recorded in [test-report.md](test-report.md); `coretests` did not
  complete.
- **RandomARQ:** CMake library plus test/benchmark targets; not run separately.
- **Flutter/native wallets:** `pdcwallet_ios` uses Flutter test tooling and
  `flutter_secure_storage`; no tests run. `pdc_native_lib` uses CMake and
  optional GTest (`BUILD_TESTING`); no tests run. `FFI` build/test manifests
  were not verified.
- **TypeScript/Node:** manifests expose Vitest and build/typecheck scripts in
  `pdc_web3`, `pdc_trade_backend`, `pdc_trade_frontend`, `oracle`,
  `pdc_utils_js`, and `pdc-messenger`; none were run. The atomic-swap example
  documents `node --test tests/`; not run. `pdc-explorer` has a limited
  `npm test` command covering two test files; not run.
- **Python:** `pdc-tipbot` documents pytest and `pdc-networkbot` documents
  `smoke_test.py`; neither was run. No funding test command was verified.
- **Other repositories:** the website/docs are static-content repositories;
  no build/test workflow was verified. `miniupnp` implementation build/tests
  were not reviewed. Tor connector linkage findings and limits are in
  [ecosystem audit](ecosystem-audit.md).

Prioritize complete source review of the private mobile/native wallets, trade,
oracle and atomic-swap repositories; custodial tipbot operations; RPC
authentication and transport; and release signing. A post-quantum migration
must coordinate algorithm/key/address/transaction versioning across each
client without silently reinterpreting seeds or permitting unilateral fund
moves.
