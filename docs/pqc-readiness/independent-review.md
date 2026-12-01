# Independent security review

## Scope and method

The independent reviewer inspected source evidence for the specialist synthesis, focusing on curve-based spend/privacy mechanisms, commitments, proof systems, consensus, wallet RPC, wallet encryption, P2P and external components. This is a source review, not a formal cryptographic audit or proof. Findings below distinguish verified code behavior from conditional quantum consequences.

## Findings

| ID | Severity | Finding | Source evidence | Status |
|---|---|---|---|---|
| IR-01 | Medium | Wallet RPC accepts unauthenticated requests when no JWT secret is configured; a non-loopback bind can expose transfer methods. | `src/wallet/wallet_rpc_server.cpp:204-217,308-333`; bind IP is configurable. | Addressed in this branch by rejecting non-loopback bind addresses; focused address test and repository unit-test suite passed. |
| IR-02 | Medium | Wallet RPC uses plain HTTP, so remote exposure can disclose requests/responses and bearer tokens. JWT is not transport encryption. | `src/wallet/wallet_rpc_server.cpp:217`; `contrib/epee/include/net/http_server_impl_base.h:55-65`. | Addressed by the same loopback-only bind restriction. Remote access needs a local TLS-protected proxy. |
| IR-03 | Medium | Legacy wallet-file and optional seed-password protection use a single unsalted fast hash to derive the ChaCha8 key; the stream layer is unauthenticated. This allows inexpensive offline guesses against stolen encrypted data. | `src/crypto/chacha8.h:49-55`; legacy path in `src/wallet/wallet2.cpp`; `src/currency_core/account.cpp:63-71,86-91`. | Partially addressed after the original review by uncommitted wallet-file v4 save/load work; seed format remains legacy. A later source review found no concrete v4 vulnerability, but recovery testing and formal cryptographic audit remain outstanding. |

## Conclusions retained and refined

- **Quantum conclusions:** the curve-based key derivation/signature paths (`src/crypto/crypto.cpp:176-188,242-284`), stealth derivation (`:191-234`), key images (`:287-303`) and CLSAG (`src/crypto/clsag.cpp:36-40`) are conditionally vulnerable to Shor if an adequately capable fault-tolerant quantum computer exists. No current practical ECC break is evidenced.
- **Commitment impact:** range proofs construct curve-point commitments (`src/crypto/range_proofs.h:67-76`); BP+ and Zarcanum call sites are in `src/crypto/range_proof_bpp.h:9-10` and `src/crypto/zarcanum.cpp:141-187`. Shor would undermine discrete-log assumptions supporting binding/soundness. This does **not** imply automatic amount disclosure: loss of binding differs from loss of hiding, and an exploit needs protocol-specific construction.
- **Signature/PQ fit:** it is accurate that ML-DSA is not a drop-in replacement for PDC's linkable ring spending construction. Avoid the absolute claim that no protocol built around ML-DSA could ever supply additional properties; the requirement is a complete reviewed protocol, not a signature-only substitution.
- **Consensus:** RandomARQ is the PoW path (`src/currency_core/currency_config.h:77-85`, `src/currency_core/basic_pow_helpers.cpp:171-219`); PoS uses Zarcanum in the active branch and retains an older PoS path (`src/currency_core/pos_mining.cpp:59-91`). Shor does not directly break RandomARQ.
- **RPC/P2P:** do not generalize the finding to all RPC or P2P. Core RPC defaults to loopback (`src/rpc/core_rpc_server.cpp:27-37,58-64`). Wallet RPC defaults to loopback and optionally verifies JWT; its normal network handler uses a plain HTTP server. The internal UI bypass is based on an in-process connection context, not a request-controlled field. Normal permissionless P2P handshakes are not evidence of an access-control flaw; signed proof-of-trust checking is gated to debug commands (`src/p2p/net_node.inl:1138-1169,1414-1468`).
- **JWT expiry:** the inspected application checks body hash and one-use salt, while other token semantics are delegated to jwt-cpp (`src/wallet/wallet_rpc_server.cpp:236-271`). The dependency and token issuer are not available in this checkout; do not claim a confirmed expiry/replay defect.
- **External coverage:** RandomARQ/JWT submodule contents were unavailable during the earlier independent review; they were initialized later. Authenticated access to private source repositories has since been confirmed and bounded ecosystem review was performed. The independent reviewer separately checked selected mobile RPC, trade login/TSS, messenger claim, funding session, FFI secret-lifetime, and bridge payout findings; this is not an independent audit of every ecosystem repository. External Companion/token issuer and production deployment behavior remain unverified. These are coverage limitations, not evidence of a supply-chain vulnerability.

## Review of proposed experiment

The ML-DSA-65 experiment is a test-only wrapper around OpenSSL 3.5's FIPS 204 provider API. It does not implement lattice arithmetic itself. Tests check sign/verify and tampering behavior and a digest of a NIST ACVP key-generation vector; they are not an independent proof of correctness. The tests passed with a separately built OpenSSL 3.5.8. The earlier independent reviewer did not review this later prototype and does not approve any production transaction, wallet, address or consensus use.

An independent review of `tests/pqc-wallet/` identified that a decryption exception could leave unauthenticated candidate plaintext in freed memory. A scope-bound cleanup now wipes the candidate on authentication failure and exceptions; the wallet envelope tests were rerun successfully. The reviewer also emphasized that this isolated byte-envelope prototype has no wallet migration, crash-safe persistence, rollback, or legacy recovery and must not be used as a production migration solution.

## Review status

The documentation appropriately treats privacy-preserving PQ migration as unresolved research, not a signature replacement. IR-01 and IR-02 are code-addressed by limiting the wallet RPC listener to loopback; the address-policy unit test and repository unit-test suite passed. The wallet-file part of IR-03 is addressed in uncommitted v4 code; a later read-only source review is recorded below. Seed-password storage remains legacy. No finding constitutes approval for mainnet activation.

## Follow-on independent review of branch changes

A second, independent source review checked the staged wallet-RPC change, the
untracked experiments, selected test/build claims, and the performance-test
entry point. It did not review private-repository findings or perform a formal
cryptographic proof/audit.

| ID | Severity | Finding | Source evidence | Confidence / disposition |
|---|---|---|---|---|
| IR-04 | Medium | Legacy wallet files and optional seed-password files allow inexpensive offline password guessing and lack authenticated encryption. | `src/crypto/chacha8.h:49-61`; legacy reader in `src/wallet/wallet2.cpp`; `src/currency_core/account.cpp:63-71`. | 9/10 for legacy paths. The later v4 change is wired into save/load; see the subsequent source review below. Seed storage remains legacy. |
| IR-05 | Medium | Wallet RPC accepts unauthenticated requests if JWT is unset; a configured non-loopback plain-HTTP listener can expose wallet methods. | `src/wallet/wallet_rpc_server.cpp:213-223,314-328`. | 10/10. The staged loopback-only bind guard addresses direct non-loopback exposure; a helper-level test passed. Local processes remain able to reach unauthenticated loopback RPC. |
| IR-06 | Critical, conditional future risk | A sufficiently capable fault-tolerant quantum computer running Shor would threaten current curve-based key derivation, spend authorization, key images, CLSAG, stealth outputs and Zarcanum. | `src/crypto/crypto.cpp:176-188,242-303`; `src/crypto/clsag.cpp:28-54`; `src/crypto/zarcanum.cpp`. | 9/10 for the conditional cryptographic consequence; no present-day practical break is evidenced. Commitment-binding failure does not itself prove amount disclosure. |
| IR-07 | Medium, test-only | The default performance-test entry point unconditionally runs a wallet workflow, opens `test_restored_2.zan`, selects an external RPC address and attempts to load an asset request. | `tests/performance_tests/main.cpp:36-94,127`. | 10/10 that the code path is active; impact is conditional on running the test executable and local files. It was not run. |

The reviewer confirmed the ML-DSA and original wallet-envelope test projects
are isolated from production transaction code. The initial review predated
the wallet-file v4 implementation; see the later review addendum below. Its
focused tests do not constitute a cryptographic audit or production migration
approval.

## Independent review of ecosystem findings

A separate reviewer independently examined the high-impact ecosystem
authentication and transport findings. This was source review only; the
reviewer did not verify live deployments or run ecosystem tests.

| ID | Severity | Independent finding | Evidence | Confidence / disposition |
|---|---|---|---|---|
| IR-08 | High | Optional mobile wallet-RPC mode sends Basic Authorization over HTTP, including transfer calls. | `pdcwallet_ios`: `wallet_json_rpc.dart:122-130`; `arqma_wallet_rpc_session.dart:256-278`; `pdc_zano_wallet_rpc.dart:49-51,113-158`. | 9/10. Confirmed source weakness; only exploitable if configured across an untrusted network. |
| IR-09 | High | Trade login can issue a JWT based on a Wallet RPC `good === true` response; an on-path attacker on configured HTTP can forge that response and bypass signature validation. | `pdc_trade_backend/src/auth.ts:104-139,158,191-209`. | 9/10. Confirmed conditional bypass; default RPC is loopback, deployment unknown. |
| IR-10 | High | Messenger claim signature validity depends on a configurable HTTP RPC status; an on-path attacker can falsify acceptance before account creation/password reset. | `pdc-messenger/services/claim-service/src/config.ts:9,63`; `pdcRpc.ts:16-50`; `claim.ts:132-143,167-184`. | 9/10. Confirmed conditional bypass; default RPC is loopback, deployment unknown. |
| IR-11 | High | TSS sidecar permits payout signing when its optional operator token is empty; it has a configurable bind address and no TLS. | `pdc_trade_backend/tss-sidecar/internal/server/server.go:71-83,255-262,316-345`; `cmd/tss-sidecar/main.go:17,23,51`. | 9/10. Confirmed source behavior; default bind is loopback, deployed bind/token unknown. |
| IR-12 | Medium | Funding session cookies default to not Secure; placeholder signing/TOTP secrets are separately rejected for non-loopback binds by the standard entrypoint. | `pdc-funding/funding/config.py:133-136`; `app.py:67-71`; `__main__.py:35-50`. | 8/10. Secure-cookie issue is conditional on public HTTP use; earlier implication that default placeholder secrets could be used by a public bind is not supported. |

The reviewer also verified the oracle's Ed25519 signature path uses pinned-key,
freshness, and sequence checks when a previous sequence is supplied. This is
future PQ migration exposure, not a present practical quantum exploit. UI
audit residuals were not independently substantiated as exploitable. The
independent review did not examine the release-signing workflow claim or the
SDK/tipbot transport findings; those remain source-reviewed findings, not
independently corroborated findings.

## Post-audit remediation review boundary

The local changes described in [ecosystem-audit.md](ecosystem-audit.md) and
[test-report.md](test-report.md) were made after the independent source review.
The reviewer did not inspect or approve those modified branches. A direct
follow-up inspection found and corrected a payout-state ordering regression
before the payout claim; regression cases were added for TSS/federation queue
transitions and concurrent payout claims. The Vitest suite was unavailable,
so those cases remain unexecuted. The local mitigations must not be described
as independently audited or production-deployed.

## Independent review of FFI and bridge follow-up

| ID | Severity | Independent finding | Evidence | Confidence / disposition |
|---|---|---|---|---|
| IR-13 | Low | FFI accepts secrets through JSON/`std::string`, returns keys to the explicit in-process caller, then frees the output without explicit wipe. | `pdc_wallet_ffi.cpp:22-29,453,455-461,476-520,611-635,801-802`. | 9/10 for behavior. No unintended remote leak or standalone exploit established; defense-in-depth memory-remanence concern only. |
| IR-14 | High, conditional | Standard bridge payout can be sent successfully while response/txid persistence fails; `paying` remains eligible and a later tick may issue a second payment. | `worker.ts:610-616,748-761,875-879,890-893`; `bitcoin-rpc.ts:56-66`; `bridge-security.ts:590-594`; `bridge.ts:245-255`. | 9/10. Confirmed conditional duplicate-payment path for standard RPC; TSS broadcast-error branch differs; no incident demonstrated. |

## Independent review of current wallet-file v4 worktree changes

A read-only review of the uncommitted wallet-file v4 key encryption, chunked
AES-GCM body filter, wallet load/save integration, serialization/version
checks, CMake linkage and focused tests found no concrete security
vulnerability. The reviewer noted outstanding end-to-end wallet store/load
and legacy recovery tests, cross-platform build/link validation, and no
direct test for filter-copy reuse. That test was added and passed after the
review; the reviewer did not rerun the updated suite. This was source review,
not a formal cryptographic audit or approval for release.
