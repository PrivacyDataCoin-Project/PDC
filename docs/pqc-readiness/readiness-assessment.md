# PQ readiness assessment

## Overall status

**Not post-quantum ready; no PQ migration currently evidenced in the inspected source.** The most important blockers are the custom privacy layer and its consensus integration, not the lack of a new ordinary signature algorithm.

| Area | Status | Reason |
|---|---|---|
| User spend authentication | Not PQ | Curve-based key types, signatures, ring signatures and CLSAG. |
| Stealth address and receiver privacy | Not PQ | Curve-based shared derivation and one-time output key generation. |
| Linkability / double-spend defense | Not PQ | Curve-based key images and ring proofs. |
| Confidential amounts / range proofs | Not PQ | Curve-based commitments, Bulletproofs+ and Zarcanum proof relations. |
| PoS | Not PQ | Zarcanum-based stake proof and authorization. |
| PoW | Different risk class | RandomARQ/RandomX-style hash-based work is exposed to generic quantum search, not Shor's curve break. |
| Wallet encryption | Partial conventional hardening | New wallet-file v4 saves use scrypt and AES-256-GCM for key data and chunked body; legacy files and seed-password encryption remain on weaker formats. Integration/recovery testing and independent review remain open. |
| RPC / services / signatures | Partial / under review | Wallet JWT-HS256 is in-tree; this branch restricts wallet RPC to loopback. Organization services are separate repositories; private source access was confirmed and their full audit is tracked in the repository inventory. |
| Crypto agility | Not evidenced | Existing transaction/address types and consensus verification are tightly coupled to current crypto encodings. |
| Tests / benchmarks for PQ | Experimental tests only | This branch has isolated ML-DSA-65 tests and focused wallet AEAD/stream tests; there are no PQ transaction tests or PDC transaction benchmarks. |

## Suitability by use

- **Wallet, transaction, trade, oracle and API authentication:** standardized PQ signatures may fit ordinary single-key authentication, if distinct protocol tags, key custody, replay protection, rotation and compatibility are designed. They do not imply transaction privacy.
- **Bridge authentication:** candidate signatures may protect a message from a signer, but bridge security also depends on threshold policy, consensus/finality, replay domain, operator controls and the external chain. The implementation is not present here.
- **Secure communication:** ML-KEM can establish shared secrets in a separately specified KEM+KDF+authenticated-encryption protocol; it is not a signature and is not a stand-alone secure channel.
- **Wallet encryption/key management:** PQ signatures are not file encryption. Use reviewed AEAD and a memory-hard KDF in a separately versioned wallet format; quantum search is not the primary identified weakness.
- **Private transactions and staking:** no standard candidate assessed here is a drop-in replacement for the complete construction. Research and independent proof review are prerequisites.

## Readiness gates

Do not claim readiness until (1) every deployed dependency and private integration has been inventoried, (2) a complete PQ privacy-and-authorization construction is specified, (3) security/performance/resource bounds are independently reviewed, (4) wallet recovery and legacy-fund migration are tested, and (5) activation receives formal community/governance approval.
