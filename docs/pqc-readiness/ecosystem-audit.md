# PDC ecosystem security and PQC audit

## Scope and evidence

This is a bounded source review of organization repositories beyond the core
PDC checkout. References below point to inspected branch revisions and exact
line anchors. Repository source was read through authenticated GitHub content
access; production deployments, secret values, and service behavior were not
accessed. Findings conditional on deployment configuration are not claims of a
confirmed live compromise. No full ecosystem repository suite was run;
focused local checks and test limitations are recorded below.

## Security findings

| ID | Severity | Repository / source | Evidence and impact | Confidence / status |
|---|---|---|---|---|
| ECO-01 | High, conditional | `pdcwallet_ios`: [`wallet_json_rpc.dart:122-130`](https://github.com/PrivacyDataCoin-Project/pdcwallet_ios/blob/main/flutter/arqma_wallet_gui/lib/core/desktop/wallet_json_rpc.dart#L122-L130), [`arqma_wallet_rpc_session.dart:256-278`](https://github.com/PrivacyDataCoin-Project/pdcwallet_ios/blob/main/flutter-mobile/arqma_wallet_mobile/lib/core/desktop/arqma_wallet_rpc_session.dart#L256-L278), [`pdc_zano_wallet_rpc.dart:49-51,113-158`](https://github.com/PrivacyDataCoin-Project/pdcwallet_ios/blob/main/flutter-mobile/arqma_wallet_mobile/lib/core/pdc/pdc_zano_wallet_rpc.dart#L49-L51) | Optional remote wallet-RPC mode accepts a configured host but sends Basic Authorization over HTTP, including mapped transfer calls. An on-path attacker can capture/replay credentials or tamper with RPC traffic. | 9/10 for source behavior; the optional mode and deployed host configuration are unknown. |
| ECO-02 | High, conditional | `pdc_trade_backend`: [`tss-sidecar.ts:13-15,51-69`](https://github.com/PrivacyDataCoin-Project/pdc_trade_backend/blob/dev/src/bridge-live/tss-sidecar.ts#L13-L69), [`server.go:71-83,255-262,316-345`](https://github.com/PrivacyDataCoin-Project/pdc_trade_backend/blob/dev/tss-sidecar/internal/server/server.go#L71-L83) | The TSS sidecar accepts an optional operator token; requests are permitted when it is empty. Its payout endpoint can sign payout data, and the HTTP listener has a configurable bind address. If reachable beyond trusted loopback without a token, unauthorized callers may request payout signing; a token over HTTP is also exposed to an on-path attacker. | 9/10 for source behavior; bind/token configuration unknown, documented default is loopback. |
| ECO-03 | High, conditional | `pdc_trade_backend`: [`auth.ts:104-139,158,191-209`](https://github.com/PrivacyDataCoin-Project/pdc_trade_backend/blob/dev/src/auth.ts#L104-L139) | The backend trusts `result.good === true` from a configurable Wallet RPC URL to validate a wallet signature, then issues a JWT. HTTPS is not enforced; an on-path attacker on a configured HTTP route can forge a successful response and bypass wallet-signature authentication. | 9/10 for source behavior; default URL is loopback, deployment unknown. |
| ECO-04 | Medium, conditional | `pdc-funding`: [`config.py:133-136`](https://github.com/PrivacyDataCoin-Project/pdc-funding/blob/main/funding/config.py#L133-L136), [`app.py:67-71`](https://github.com/PrivacyDataCoin-Project/pdc-funding/blob/main/funding/app.py#L67-L71), [`__main__.py:35-50`](https://github.com/PrivacyDataCoin-Project/pdc-funding/blob/main/funding/__main__.py#L35-L50) | `SESSION_HTTPS_ONLY` defaults false and the session middleware uses it directly, so a public service reached over HTTP can expose non-Secure session cookies. The standard entrypoint rejects placeholder signing/TOTP secrets for non-loopback binds; those fallbacks are not a confirmed public-deployment bypass. | 8/10; actual TLS/proxy and deployment configuration unknown. |
| ECO-05 | High, conditional | `pdc_web3`: [`rpc-client.ts:27-54`](https://github.com/PrivacyDataCoin-Project/pdc_web3/blob/dev/src/api/rpc-client.ts#L27-L54) | The SDK accepts the caller's RPC base URL and adds Basic auth when credentials exist; it does not enforce HTTPS. Using HTTP over an untrusted network exposes credentials and requests. | 9/10 for source behavior; caller configurations unknown. |
| ECO-06 | High, conditional | `pdc-tipbot`: [`wallet.py:42-63,126-140`](https://github.com/PrivacyDataCoin-Project/pdc-tipbot/blob/master/tipbot/wallet.py#L42-L63) | The custodial bot sends wallet RPC requests with optional Basic auth. A remote plaintext endpoint could expose credentials and commands; the service's custodial hot-wallet model increases impact of a compromised deployment. | 9/10 for source behavior; deployment unknown. |
| ECO-07 | High, conditional | `pdc-messenger`: [`config.ts:9,63`](https://github.com/PrivacyDataCoin-Project/pdc-messenger/blob/main/services/claim-service/src/config.ts#L9), [`pdcRpc.ts:16-26,30-50`](https://github.com/PrivacyDataCoin-Project/pdc-messenger/blob/main/services/claim-service/src/pdcRpc.ts#L16-L50), [`claim.ts:132-143,167-184`](https://github.com/PrivacyDataCoin-Project/pdc-messenger/blob/main/services/claim-service/src/claim.ts#L132-L143) | Claim code checks a signature via the configurable PDC RPC URL, which allows HTTP; RPC status alone determines signature validity before account mutation. An on-path attacker can alter the response to accept an invalid signature, enabling alias account creation/password reset. | 9/10 for source behavior; default URL is loopback, deployment unknown. |
| ECO-08 | Medium, future PQ migration | `oracle`: [`sign.ts:99-155`](https://github.com/PrivacyDataCoin-Project/oracle/blob/main/src/sign.ts#L99-L155) | The off-chain price feed uses Ed25519 signatures, with pinned-public-key verification plus freshness and monotonic sequence checks. Ed25519 is not post-quantum; a future capable Shor adversary could threaten feed authenticity. No current practical attack is implied. | 9/10 for algorithm and verification behavior; key custody and downstream acceptance unverified. |
| ECO-09 | Medium, conditional | `PDC` release workflows: [Linux signing status, `build-linux.yml:756`](https://github.com/PrivacyDataCoin-Project/PDC/blob/master/.github/workflows/build-linux.yml#L756); [Windows status, `build-windows.yml:785`](https://github.com/PrivacyDataCoin-Project/PDC/blob/master/.github/workflows/build-windows.yml#L785); macOS signing steps in `build-macos.yml:64-229,394-650` | Linux workflow reports platform signing as not configured; Windows has a signing status; macOS can produce Developer ID signed/notarized or unsigned/ad-hoc artifacts depending on secrets. Without verified signatures/provenance, users may be unable to distinguish an authentic release from a substituted artifact. | 9/10 for workflow configuration; release-by-release artifact signing was not checked. |
| ECO-10 | Informational / unconfirmed | `pdc_ui`: [audit notes, lines 148-153](https://github.com/PrivacyDataCoin-Project/pdc_ui/blob/master/docs/pdc-ui-audit.md#L148-L153) | Existing UI audit notes known-key-only log redaction as a residual risk. Whether sensitive values outside that list are emitted was not independently established. | 7/10 for documented residual concern; no exploitable leak confirmed. |
| ECO-11 | Low, defense-in-depth | `FFI`: [`pdc_wallet_ffi.cpp:394,396-402,417-466,523-547,718-719`](https://github.com/PrivacyDataCoin-Project/FFI/blob/main/pdc_wallet_ffi.cpp#L394-L402) | Seed/password/private-key values cross JSON and `std::string`; key queries intentionally return secrets to the in-process caller, and the output buffer is freed without explicit wiping. This creates memory-remanence risk under a separate process-memory compromise, but is not evidence of an unintended remote leak. | Independent review confirmed behavior and no standalone remote exploit; 9/10 for source behavior, low practical severity. |
| ECO-12 | High, conditional | `pdc_trade_backend`: [`worker.ts:610-616,748-761,875-879,890-893`](https://github.com/PrivacyDataCoin-Project/pdc_trade_backend/blob/dev/src/bridge-live/worker.ts#L610-L616), [`bitcoin-rpc.ts:56-66`](https://github.com/PrivacyDataCoin-Project/pdc_trade_backend/blob/dev/src/bridge-live/bitcoin-rpc.ts#L56-L66), [`bridge-security.ts:590-594`](https://github.com/PrivacyDataCoin-Project/pdc_trade_backend/blob/dev/src/bridge-security.ts#L590-L594), [`bridge.ts:245-255`](https://github.com/PrivacyDataCoin-Project/pdc_trade_backend/blob/dev/src/bridge.ts#L245-L255) | In the standard RPC path, `sendToAddress` can succeed while its response or subsequent txid persistence fails. The row can remain `paying` and a later tick may issue another payment; `sendtoaddress` has no withdrawal idempotency key and constraints are on recorded txids, not one payout per withdrawal. | Independent review confirmed a conditional duplicate-payout path on standard RPC; 9/10. TSS broadcast-error branch follows a different status path; no incident was demonstrated. |

These are source-identified risks, not evidence that an external service is
currently exploitable. Local, uncommitted fixes for ECO-01 through ECO-07 and
ECO-12 are described below. Until reviewed, committed and deployed in the
respective repositories, the reported conditional exposure remains relevant.
Mobile key-storage and seed-recovery call sites still require review.

## Local remediation status (uncommitted)

Remediations were made in sibling worktrees under
`pqc-fix-work/`; each worktree is on a local `pqc` branch based on the
repository revision inspected above. Nothing was committed, pushed, merged or
deployed. The original findings and evidence refer to the unmodified base
revisions. Local changes are not represented by the upstream links in this
report.

| Finding | Local change | Verification and residual limitation |
|---|---|---|
| ECO-01 | `pdcwallet_ios`: shared wallet-RPC URI policy permits loopback HTTP or remote HTTPS only; redirects are disabled in the Android, mobile and GUI RPC clients. The PDC/Zano adapter uses these guarded clients. | Focused Dart tests were added. Flutter/Dart test tools were unavailable; no suite ran. Deployment and other wallet integrations remain unverified. |
| ECO-02 | `pdc_trade_backend`: TSS operator token is mandatory and must be at least 32 bytes; the sidecar only binds to a literal loopback IP, and remote access requires a TLS proxy. The caller rejects remote HTTP and redirects. | Go listener/token-policy tests and an SQL migration smoke check passed. Full Go/Vitest tests could not run because dependencies/Vitest were unavailable. |
| ECO-03 | `pdc_trade_backend`: Wallet RPC URL must be HTTPS except literal loopback HTTP; URL credentials and redirects are rejected. | Focused auth tests were added; Vitest was unavailable. Signature verification still trusts the configured RPC, so transport security and endpoint trust remain prerequisites. |
| ECO-04 | `pdc-funding`: Secure session cookies default on; explicitly disabling them is rejected for non-loopback binds. | Four dependency-free configuration checks passed; pytest was unavailable. Reverse-proxy and deployed TLS configuration were not checked. |
| ECO-05 | `pdc_web3`: SDK rejects remote HTTP and URL credentials; Node Axios redirects are disabled. | Focused tests were added; Vitest was unavailable. Browser-managed redirects are outside Axios `maxRedirects` control. |
| ECO-06 | `pdc-tipbot`: Wallet RPC URL must be HTTPS except loopback; credentials in URLs and redirects are rejected. | Focused tests were added; pytest was unavailable. No deployment configuration was checked. |
| ECO-07 | `pdc-messenger`: PDC RPC URL must be HTTPS except loopback; URL credentials and redirects are rejected. | Focused tests were added; Vitest was unavailable. The service still relies on the RPC's signature result. |
| ECO-12 | `pdc_trade_backend`: ambiguous payouts stay in `paying` and are excluded from automatic retry; exact-prefix legacy TSS broadcast failures are quarantined for manual reconciliation. | Regression tests were added and migration SQL smoke-tested; Vitest was unavailable. This is a safety-over-liveness mitigation, not withdrawal-level idempotency; stuck payouts require operator reconciliation. |

These are uncommitted code changes, not completed production remediations.
The fixes need review, repository-native test suites and deployment-owner
validation before they can be considered closed.

## Authentication and protocol observations

- The trade backend creates per-address challenges and consumes them once, but
  still trusts the Wallet RPC `good` response to decide signature validity:
  [`auth.ts:61-86,104-139,158,165-209`](https://github.com/PrivacyDataCoin-Project/pdc_trade_backend/blob/dev/src/auth.ts#L61-L86).
  The local uncommitted change requires HTTPS except for loopback and rejects
  redirects, mitigating the on-path response-forgery condition when the
  configured endpoint and its TLS trust are sound. A non-production bypass is
  gated separately (`auth.ts:97-101,180-182`).
- Messenger claim code checks the challenge and consumes it before mutation,
  but relies on the RPC response for signature validity:
  [`claim.ts:120-144,161-185`](https://github.com/PrivacyDataCoin-Project/pdc-messenger/blob/main/services/claim-service/src/claim.ts#L120-L144).
  Challenges bind domain, alias, nonce and expiry
  ([`challenge.ts:198-249`](https://github.com/PrivacyDataCoin-Project/pdc-messenger/blob/main/services/claim-service/src/challenge.ts#L198-L249)).
  The default store is in-memory; file persistence is single-process
  ([`claim.ts:48-55`](https://github.com/PrivacyDataCoin-Project/pdc-messenger/blob/main/services/claim-service/src/claim.ts#L48-L55),
  [`challenge.ts:120-134`](https://github.com/PrivacyDataCoin-Project/pdc-messenger/blob/main/services/claim-service/src/challenge.ts#L120-L134)).
- Mobile wallet password derivation uses PBKDF2-HMAC-SHA512 with 1,000 rounds
  and 64-byte output ([`wallet_password_pbkdf2.dart:6-18`](https://github.com/PrivacyDataCoin-Project/pdcwallet_ios/blob/main/packages/pdc_core/lib/src/wallet_password_pbkdf2.dart#L6-L18)).
  Callers use the result as a session password digest
  ([`mobile_native_bridge.dart:4373-4403`](https://github.com/PrivacyDataCoin-Project/pdcwallet_ios/blob/main/flutter-mobile/arqma_wallet_mobile/lib/core/services/mobile_native_bridge.dart#L4373-L4403)).
- Mobile biometric unlock stores the wallet password in platform secure
  storage ([`wallet_biometric_unlock.dart:31-45,175-209,360-396`](https://github.com/PrivacyDataCoin-Project/pdcwallet_ios/blob/main/flutter-mobile/arqma_wallet_mobile/lib/core/mobile/wallet_biometric_unlock.dart#L31-L45));
  its stated threat model allows a person able to unlock the device to read
  it. Inspected calls did not show seed/private-key persistence through that
  storage; the bridge retrieves the mnemonic from wallet RPC and emits it to
  the UI ([`mobile_native_bridge.dart:4410-4435`](https://github.com/PrivacyDataCoin-Project/pdcwallet_ios/blob/main/flutter-mobile/arqma_wallet_mobile/lib/core/services/mobile_native_bridge.dart#L4410-L4435)).
- The FFI accepts secrets through JSON parameters and returns seed/private-key
  values in JSON
  ([`pdc_wallet_ffi.cpp:396-402,417-466,523-547`](https://github.com/PrivacyDataCoin-Project/FFI/blob/main/pdc_wallet_ffi.cpp#L396-L402)).
  The response buffer is released with `std::free` at `:718-719`; explicit
  wiping was not found in the inspected file. See ECO-11; downstream UI and
  caller cleanup remain unverified.
- The oracle loads Ed25519 and EVM private-key values from environment
  ([`config.ts:300-305`](https://github.com/PrivacyDataCoin-Project/oracle/blob/main/src/config.ts#L300-L305)).
  The review did not inspect deployment secret management or rotation.
- `pdc_utils_js` validates address shape but does not verify the checksum in
  the inspected helper. Treat it as UX validation only, not a security
  boundary. Exact behavior and call sites require follow-up.
- The atomic-swap example invokes wallet RPC, but replay, timeout and refund
  behavior were not fully traced. No exploit is asserted from this bounded
  inspection.
- The original bridge worker had a `paying` retry path around an external
  payout broadcast; an ambiguous success followed by a crash before txid
  persistence could result in a second payment on the standard RPC path. The
  local change excludes `paying` rows from automatic selection and quarantines
  known legacy ambiguous TSS rows. The independent reviewer confirmed the
  original conditional path; details and remaining manual-reconciliation
  requirement are recorded in ECO-12.
- Core release workflows have platform-dependent signing configuration. The
  reviewed workflow source does not establish whether a particular distributed
  artifact was signed and verified; check release provenance per artifact.

## Build, linkage and coverage limits

- PDC's `contrib/tor-connect/CMakeLists.txt:16-18` compiles
  `tor-connect.cpp` into a library; top-level `CMakeLists.txt:387` adds
  `contrib`, and `src/CMakeLists.txt:144-145` links the library unless Tor is
  disabled. The translation unit contains a `main()` with a loop and test
  payloads (`tor-connect.cpp:60-93`). The inspected target is a library, not
  a separate executable; whether the linker pulls that object into a given
  final binary was not established.
- `pdc_native_lib` source identifies the current implementation as a skeleton
  without the wallet core. Its existence is not evidence of a working or
  audited mobile key-management implementation.
- The legacy `FFI` repository file retrieval was truncated. Secret lifetime,
  JSON validation, and cleanup remain unknown.
- Full source/build/test audits remain incomplete for several listed
  repositories; exact statuses are recorded in
  [repository-inventory.md](repository-inventory.md). No full ecosystem suite,
  static analysis, or deployment assessment was run.

## PQC implications

The oracle's Ed25519 signing, mobile PDC authorization, and any PDC-signature
claim authentication remain classical and would need versioned replacement
only as part of a complete protocol design. ML-DSA can be evaluated for
ordinary service/feed authentication, but it does not replace PDC's
linkability, stealth derivation, commitments, range proofs, or staking proofs.
Only local ecosystem transport/authentication remediations were made; no PQ
mechanism was activated.
