# Implementation report

## Outcome

The branch includes:

- A loopback-only wallet RPC bind guard. This closes the unauthenticated remote-access path and prevents plaintext wallet RPC from listening on non-loopback interfaces. Remote use requires a local TLS-protected proxy.
- An isolated, opt-in ML-DSA-65 unit-test prototype under `tests/pqc/`. It delegates all cryptographic operations to the OpenSSL 3.5 provider implementing FIPS 204; it does not add custom PQ math or enter production targets.
- An isolated wallet encryption experiment under `tests/pqc-wallet/`. It uses OpenSSL scrypt (N=32768, r=8, p=1) and AES-256-GCM, with an authenticated version marker, random 16-byte salt and 12-byte nonce. It is not connected to wallet load/store, seed handling or migration.
- A focused wallet RPC address-validation unit test.

The branch does not modify production keys, wallet-file or seed formats, transaction encoding, consensus activation, or mainnet rules.

## Rationale

The audited security-critical privacy mechanisms are coupled: spend authorization, stealth derivation, ring membership, key images, confidential commitments, range proofs and Zarcanum staking all depend on the existing curve system. Adding a standard PQ signature in isolation would create a misleading “PQC” feature while leaving the privacy and consensus assumptions unchanged. No independently specified, reviewed PQ replacement for those constructions was available to implement safely.

The architecture is therefore documented as a proposal, not as an API or a migration commitment. No testnet transaction type or experimental wallet key format was introduced. The ML-DSA experiment covers ordinary signatures only. It is not a PDC transaction signature, and does not replace ring anonymity, key images, stealth derivation, commitments, range proofs or Zarcanum.

## Change boundary

- No production cryptographic source changes.
- The optional experiment requires OpenSSL 3.5 or later; the repository's system OpenSSL 3.0 cannot run it.
- No mainnet activation or consensus changes.
- No claims that PDC or any PDC transaction is post-quantum secure.

The wallet-file/seed password-KDF and integrity finding remains open. Correctly addressing it requires a versioned authenticated wallet and seed-export format, legacy read compatibility, recovery tests and explicit format migration handling. No such format change has been made.

The existing RandomARQ PoW and PoS consensus paths are unchanged. `src/currency_core/basic_pow_helpers.cpp:180-186,223-235` specifies the existing XMRig-compatible 43-byte PoW blob. No mining algorithm change is proposed by this experiment.

## Separate local ecosystem remediations

After the source audit, conditional RPC transport/authentication findings and
the bridge payout retry path were addressed in sibling worktrees under
`pqc-fix-work/`. Those repositories each have local, uncommitted `pqc`
branches; no change was committed, pushed, merged or deployed. The changes
enforce HTTPS except on loopback for wallet-RPC clients, require TSS sidecar
operator authentication and a loopback listener, secure the funding session
cookie default, and quarantine ambiguous payouts for manual reconciliation.
They do not add PQ cryptography and do not close the core PQ privacy,
consensus, wallet-encryption or migration gaps. Focused test details and
unavailable full suites are recorded in [test-report.md](test-report.md);
conditional findings and local status are recorded in
[ecosystem-audit.md](ecosystem-audit.md) and
[risk-register.md](risk-register.md).
