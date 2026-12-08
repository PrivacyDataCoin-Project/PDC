# Implementation report

## Outcome

The branch includes:

- A loopback-only wallet RPC bind guard. This closes the unauthenticated remote-access path and prevents plaintext wallet RPC from listening on non-loopback interfaces. Remote use requires a local TLS-protected proxy.
- An isolated, opt-in ML-DSA-65 unit-test prototype under `tests/pqc/`. It delegates all cryptographic operations to the OpenSSL 3.5 provider implementing FIPS 204; it does not add custom PQ math or enter production targets.
- An experimental SLH-DSA-SHAKE-128s wrapper in `src/crypto/pq.{h,cpp}`, ported from Zano `pq_exp` and extended with a low-level Pure SLH-DSA API (`*_ex`) for arbitrary messages, context strings, deterministic signing and NIST ACVP `test-entropy`. High-level helpers sign a `crypto::hash` under a PDC domain string. Coverage includes functional `crypto.slh_dsa_basics` plus a standalone ACVP sigGen/sigVer fixture under `tests/pqc/`. This is not wired into wallets, transactions or consensus.
- A production wallet-file format v4 implementation on this research branch. It derives separate 256-bit keys from a random 16-byte salt using OpenSSL scrypt (N=32768, r=8, p=1), protects serialized account keys with AES-256-GCM, and encrypts the wallet body in authenticated 64-KiB AES-GCM records with sequence, length, previous-tag and end-of-file authentication. Existing legacy formats remain readable; a subsequent save writes v4. This is a conventional wallet-at-rest improvement, not a PQ migration.
- A focused wallet RPC address-validation unit test.

The branch does not modify on-chain keys, seed/mnemonic formats, transaction encoding, consensus activation, or mainnet rules. Loading a legacy file does not rewrite it automatically. Seed-password encryption remains on its legacy format.

## Rationale

The audited security-critical privacy mechanisms are coupled: spend authorization, stealth derivation, ring membership, key images, confidential commitments, range proofs and Zarcanum staking all depend on the existing curve system. Adding a standard PQ signature in isolation would create a misleading “PQC” feature while leaving the privacy and consensus assumptions unchanged. No independently specified, reviewed PQ replacement for those constructions was available to implement safely.

The architecture is therefore documented as a proposal, not as an API or a migration commitment. No testnet transaction type or PQ wallet key format was introduced. The ML-DSA experiment covers ordinary signatures only. It is not a PDC transaction signature, and does not replace ring anonymity, key images, stealth derivation, commitments, range proofs or Zarcanum.

## Change boundary

- No production on-chain cryptography, transaction-signature or consensus changes.
- The optional experiment requires OpenSSL 3.5 or later; the repository's system OpenSSL 3.0 cannot run it.
- No mainnet activation or consensus changes.
- No claims that PDC or any PDC transaction is post-quantum secure.

An independent read-only source review of the current wallet-file diff found no concrete vulnerability. This is not a formal cryptographic audit. The change has focused primitive/stream tests, but no end-to-end wallet store/load fixture, legacy wallet restore drill, supported-platform matrix, or crash-interruption test. Legacy files remain weaker until explicitly saved in v4, and seed-password files remain on the old fast-KDF/unauthenticated format. Automatic conversion, backup retention and recovery behavior must not be claimed as complete.

The existing RandomARQ PoW and PoS consensus paths are unchanged. `src/currency_core/basic_pow_helpers.cpp:180-186,223-235` specifies the existing XMRig-compatible 43-byte PoW blob. No mining algorithm change is proposed by this experiment.

## Separate local ecosystem remediations

After the source audit, conditional RPC transport/authentication findings and
the bridge payout retry path were addressed in sibling repositories on their
`pqc` branches and pushed without merge or deployment. The changes
enforce HTTPS except on loopback for wallet-RPC clients, require TSS sidecar
operator authentication and a loopback listener, secure the funding session
cookie default, and quarantine ambiguous payouts for manual reconciliation.
They do not add PQ cryptography and do not close the core PQ privacy,
consensus, wallet-encryption or migration gaps. Focused test details and
unavailable full suites are recorded in [test-report.md](test-report.md);
conditional findings and local status are recorded in
[ecosystem-audit.md](ecosystem-audit.md) and
[risk-register.md](risk-register.md).
