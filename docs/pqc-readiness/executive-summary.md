# Executive summary

**Status: PDC is not post-quantum ready.** The current ledger's spend
authorization, stealth-output derivation, linkable ring signatures/key images,
confidential commitments/range proofs and Zarcanum staking rely on classical
elliptic-curve assumptions. A sufficiently capable fault-tolerant quantum
computer running Shor's algorithm would threaten these properties; no
present-day practical attack against PDC's curve parameters was demonstrated
in this audit. Hash-based RandomARQ PoW faces a different, generic quantum
search threat and is not directly broken by Shor.

The central engineering blocker is privacy-preserving transaction and staking
redesign, not adding an ordinary post-quantum signature. ML-DSA can be a
candidate for selected ordinary authentication, but it does not provide
linkable ring authorization, stealth addresses, key images, confidential
amount proofs or private staking. ML-KEM is a key-encapsulation mechanism,
not a signature. No reviewed drop-in replacement for PDC's complete privacy
protocol was identified.

## Confirmed engineering and test status

- The local branch is `pqc`, based on
  `02d81c42949906b26f408544e65d9f4a1efba299`, matching upstream `master`
  when checked.
- The working tree on `pqc` has a loopback-only wallet-RPC bind guard and its
  focused unit test. These changes remain local and uncommitted. The guard
  prevents plaintext wallet RPC from listening on
  non-loopback interfaces; remote access requires a local TLS-protected proxy.
- An isolated OpenSSL 3.5.8 ML-DSA-65 experiment uses the standardized
  provider, includes a NIST ACVP key-generation vector check, and is not
  connected to transaction consensus or wallet keys.
- An isolated scrypt/AES-256-GCM envelope experiment has unit and
  ASan/UBSan coverage, but is not connected to production wallet load/save,
  seed handling, or migration.
- The `crypto`, `unit_tests`, hash, ML-DSA and wallet-envelope tests passed in
  the recorded runs. The large `coretests` build did not complete under the
  available memory/time conditions. No complete all-platform test run,
  PQ-transaction benchmark, public testnet, or migration simulation exists.
- No production transaction/key/address format, PoW/PoS rule, or mainnet
  activation was changed. RandomARQ's existing XMRig-compatible blob is
  unchanged.

## Audit boundaries and risks

GitHub API metadata exposed 23 organization repositories at the inventory
snapshot: 13 public and 10 private. Authenticated source access was confirmed
for all 10 private repositories, but their bounded source review is not a full
audit. Mobile seed persistence, FFI behavior beyond the inspected file,
trade chain-identity enforcement, several build/test configurations, and
production deployments remain unknown. The ecosystem review found
source-level plaintext-HTTP risks
for configurable wallet/service RPC. The funding service defaults session
cookies to non-Secure, but its standard entrypoint separately rejects
placeholder secrets for non-loopback binds; actual deployment/TLS settings
were not verified. Core release
workflows also have platform-dependent signing configuration, so verify
signature/provenance for each artifact before distribution. External
exchange/hardware-wallet integrations and an exhaustive dependency-advisory/
CVE scan were not assessed.

The most immediate verified classical wallet risk is the legacy wallet
password transform: a single fast unsalted hash derives a ChaCha8 key, and
the inspected stream-encryption format does not authenticate ciphertext.
Stolen wallet files are therefore exposed to inexpensive offline password
guessing and undetected modification. The branch does not yet migrate real
wallets; the isolated envelope is not a production fix.

## Recommendation

Do not activate PQ transactions or alter mainnet consensus. Continue
source-level ecosystem review; specify a complete privacy-preserving
transaction and stake design; define versioned addresses, keys and wallet
recovery; measure resource limits; then build a separate, explicitly
testnet-only prototype only after independent cryptographic review. On-chain
legacy-fund movement must remain an owner-authorized transaction. Local
wallet/database migration must be crash-safe, backward recoverable and
independently tested.

See the [repository inventory](repository-inventory.md),
[ecosystem audit](ecosystem-audit.md),
[cryptographic inventory](cryptographic-inventory.md),
[test report](test-report.md), [risk register](risk-register.md), and
[migration roadmap](migration-roadmap.md) for evidence and limitations.
