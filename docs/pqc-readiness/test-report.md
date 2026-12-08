# Test report

## Environment and audit revision

- Repository: `PrivacyDataCoin-Project/PDC`
- Branch: `pqc`
- Audit base: `02d81c42949906b26f408544e65d9f4a1efba299` (also upstream `master` when checked)
- Environment: Ubuntu 24.04.5 LTS, x86_64 Linux kernel `6.12.115-adc.6`
- CMake: 3.28.3; GCC: 13.3.0; Boost: 1.83.0
- System OpenSSL: 3.0.13; isolated ML-DSA tests used separately built OpenSSL 3.5.8
- These are audit-container versions, not a claim that they match the project's release-build matrix.

## Baseline before changes

The initial `make test` was attempted before any repository changes and failed because `cmake` was missing. CMake was installed, as was the system Boost development package. A subsequent build using the repository's `Makefile` still failed because CMake had cached the earlier missing-Boost result. A fresh configure with explicit Boost paths found Boost 1.83.0, but configuration then stopped because submodule working trees are empty/uninitialized:

- `contrib/randomx` has no `CMakeLists.txt`.
- `contrib/tor-connect` has no `CMakeLists.txt`.
- `contrib/miniupnp/miniupnpc` is absent.

At that point `git submodule status` showed uninitialized (`-`) entries and no baseline test binary was built or executed. This was an environment/setup block, not a passing or failing baseline test result; later build and execution results are recorded below.

## Experimental ML-DSA / SLH-DSA tests

The isolated test project is `tests/pqc/` and is deliberately not part of the production build. With OpenSSL 3.5 or newer, run:

```sh
cmake -S tests/pqc -B build/pqc-mldsa
cmake --build build/pqc-mldsa --parallel
ctest --test-dir build/pqc-mldsa --output-on-failure
```

The ML-DSA-65 tests exercise key generation, signing, public-key export/import, valid verification and rejection of modified messages, signatures and keys. A separate deterministic key-generation test checks the SHA-256 digest of the complete public key against NIST ACVP key-generation test case 26, as distributed in [OpenSSL 3.5.8 test vectors](https://github.com/openssl/openssl/blob/openssl-3.5.8/test/recipes/30-test_evp_data/evppkey_ml_dsa_keygen.txt). This does not independently prove the algorithm.

The SLH-DSA-SHAKE-128s standalone test checks NIST ACVP sigGen/sigVer fixture tgId 25 / tcId 214 (deterministic, external, pure). Production-tree coverage lives in `functional_tests` filter `crypto.slh_dsa_basics` (ACVP keyGen vectors plus the low-level `*_ex` API). Neither path is consensus-critical.

System OpenSSL 3.0.13 does not provide the ML-DSA APIs. OpenSSL 3.5.8 was therefore built separately from its release tag in the session workspace, and the project was configured with `OPENSSL_ROOT_DIR` pointing to that installation and `OPENSSL_USE_STATIC_LIBS=TRUE`. Both ML-DSA-65 test cases **passed** with OpenSSL 3.5.8.

The wallet RPC loopback address-policy test (`tests/unit_tests/wallet_rpc_security_tests.cpp`) was also run directly and passed (1 test). It tests the address helper, not a live server bind. The needed RandomARQ, miniupnpc, JWT and Tor submodules were later initialized; a subsequent configure with `DISABLE_TOR=ON` succeeded. The first build still failed on a missing Tor header before that submodule was initialized. The `unit_tests` and `crypto-tests` targets subsequently built successfully. The final targeted command `ctest --test-dir build/pqc-final --output-on-failure --parallel 1 -R '^(crypto|hash-fast|hash-tree|hash-target|unit_tests)$'` passed all five registered suites. The corresponding build command was `cmake --build build/pqc-final --parallel 1 --target crypto-tests hash-tests hash-target-tests unit_tests`.

Building `coretests` with two parallel jobs failed when the system killed `cc1plus`; a serial retry progressed further but was stopped before completion. No core test result is available. The separately built `hash-tests` and `hash-target-tests` targets passed `ctest --test-dir build/pqc-final --output-on-failure -R '^(hash-fast|hash-tree|hash-target)$'` (3/3).

## Experimental wallet envelope

The opt-in test project `tests/pqc-wallet/` is separate from the wallet implementation. It was configured and built using the system OpenSSL 3.0.13:

```sh
cmake -S tests/pqc-wallet -B build/pqc-wallet -DCMAKE_BUILD_TYPE=Release
cmake --build build/pqc-wallet --parallel 2
ctest --test-dir build/pqc-wallet --output-on-failure
```

Result: **3 unit cases passed**, covering round-trip, salt/nonce randomization, wrong password, modification of header/salt/nonce/ciphertext/tag, truncation, extension and empty plaintext. These are envelope tests, not wallet migration, legacy recovery, side-channel or PQ-security tests.

The same three cases passed a Debug build with AddressSanitizer and UndefinedBehaviorSanitizer enabled (`build/pqc-wallet-asan`).

## Production wallet-file format v4 worktree changes

The current uncommitted `pqc` worktree adds scrypt/AES-256-GCM account-key encryption and a chunked authenticated AES-GCM wallet-body filter. Body records are capped at 64 KiB and authenticate sequence, record length, cumulative length, preceding tag, salt and base nonce; a tagged terminal record detects truncation, and trailing data is rejected. Legacy wallet files continue through their existing readers. Loading does not auto-rewrite them; a subsequent save writes version 1003. Seed-password storage is unchanged.

Verification on this worktree:

```sh
cmake -S . -B build/pqc-final
cmake --build build/pqc-final --parallel 1 --target unit_tests simplewallet
build/pqc-final/tests/unit_tests --gtest_filter='wallet_file_crypto.*'
ctest --test-dir build/pqc-final --output-on-failure --parallel 1 -R '^unit_tests$'
```

Both `unit_tests` and `simplewallet` targets built successfully. The focused wallet crypto/stream tests passed 5/5, including wrong passwords, modified key metadata/ciphertext, multi-record round-trip, tampering, truncation, trailing bytes and filter-copy reuse rejection. The full registered `unit_tests` CTest entry passed (26.11 seconds). Existing compiler warnings in unrelated wallet/core and test files remain.

An independent read-only source review found no concrete vulnerability in this change, but this is not a formal cryptographic audit. A focused test now verifies that copying the filter into a second stream is rejected; it passed after the review. This is not yet a complete wallet migration validation: there is no end-to-end wallet store/load fixture, legacy file fixture restore, watch-only/multisig recovery drill, crash-interruption/backup-retention test, or cross-platform/OpenSSL matrix. The new production wallet-file implementation requires formal cryptographic review before release. It does not change transaction, seed, address, consensus, PoW or PoS cryptography and does not make PDC post-quantum secure.

## Other available suites

`tests/CMakeLists.txt` defines CTest entries for `crypto`, `hash-fast`, `hash-tree`, `hash-target`, `unit_tests` and `coretests`. It also builds `functional_tests`, `performance_tests`, DB and network-load targets, but they are not all registered with CTest. Daemon tests are commented out. Functional tests and the current performance executable have additional runtime assumptions; see `tests/functional_tests/main.cpp` and `tests/performance_tests/main.cpp`.

The pre-existing source tree has crypto/ring/CLSAG/range-proof functional coverage and core/unit tests for wallet, serialization, PoS, PoW and transaction validation; no pre-existing PQ-specific suite or fuzz target was identified. This branch adds isolated ML-DSA tests and wallet-envelope tests plus focused wallet-file v4 AEAD/stream tests, but no PQ transaction suite or fuzz target. A future PQ transaction change must add vectors, malformed encoding tests, replay/domain-separation tests, negative authorization tests, consensus/serialization tests and wallet recovery tests.

## Ecosystem remediations

The following changes were pushed to the respective repositories' `pqc`
branches. They are not merged or deployed. These results validate only the
noted focused checks, not a full repository build or release.

| Repository | Focused verification | Result and limitation |
|---|---|---|
| `pdc_trade_backend` | Standalone Go listener and 32-byte operator-token policy tests passed. The legacy TSS quarantine SQL was smoke-tested. Regression tests cover exact-prefix quarantine, preservation of ordinary `tss_attested` rows, and payout non-retry. | Vitest and full Go package tests could not run because project dependencies were unavailable. The new Vitest regression suite is therefore unexecuted. |
| `pdc-funding` | Four dependency-free configuration checks passed for secure defaults, explicit local HTTP, non-loopback rejection, and invalid values. | `pytest` is unavailable; the repository test suite was not run. |
| `pdcwallet_ios` | Shared URL-policy tests cover loopback HTTP, remote HTTPS and malformed/insecure hosts; transport policy checks were performed. | Flutter/Dart test tools are unavailable; no Flutter suite or build ran. |
| `pdc-messenger` | Tests cover URL policy and redirect rejection; a loopback redirect check was performed. | Vitest/dependencies are unavailable; the repository test suite was not run. |
| `pdc_web3` | Constructor tests cover remote HTTP rejection and Node redirect configuration. | Vitest/dependencies are unavailable; the repository test suite was not run. Browser-managed redirects were not tested. |
| `pdc-tipbot` | Focused URL and redirect tests were added. | `pytest` is unavailable; the repository test suite was not run. |

`git diff --check` passed on the local changes (the Flutter repository uses
CRLF in existing files, so its whitespace check used
`core.whitespace=cr-at-eol`). No production service was contacted. The changes
remain pending independent review, repository-native test execution, and
deployment validation.

## Required rerun

Run the incomplete `coretests` target and full CTest suite on a machine with sufficient memory, then execute supported functional and integration tests using their documented options. Run release CI/build matrices for supported operating systems and compilers. Keep the existing performance executable disabled until its hard-coded wallet/network behavior is removed or isolated. No PDC PQ transaction implementation exists to benchmark. Record command, commit, OS/compiler/dependency versions and exit status; do not infer test coverage from successful compilation alone.
