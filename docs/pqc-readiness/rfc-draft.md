# Draft RFC: PDC post-quantum cryptographic agility

**Status:** Research draft; not an implementation specification or activation proposal.

## Abstract

This draft proposes a staged path to evaluate post-quantum cryptography in PDC without changing mainnet consensus. It recognizes that PDC's privacy layer includes curve-based stealth derivation, linkable ring authorization, key images, commitments, range proofs and Zarcanum staking. Standardized PQ signatures and KEMs do not replace these constructions.

## Problem statement

PDC's current cryptographic formats are coupled to curve-based keys and proofs. A future Shor-capable adversary could threaten ownership and privacy; Grover presents a different, quadratic search risk for hash-based uses. An isolated signature replacement would not preserve confidential transactions or privacy staking.

## Goals

- Inventory and version cryptographic uses and external dependencies.
- Permit future protocol formats to identify algorithms and parameters unambiguously.
- Preserve deterministic consensus, legacy history and tested wallet recovery.
- Prevent downgrade, replay, key-purpose confusion and unbounded verification work.
- Require independent review before any testnet implementation and formal approval before mainnet migration.

## Non-goals

- No immediate PQ algorithm selection.
- No claim that NIST ML-DSA, SLH-DSA or ML-KEM alone makes PDC private or quantum-safe.
- No speculative PQ ring signature, commitment, range proof or staking construction.
- No mainnet activation or current key-format change.

## Proposed protocol rules (design constraints)

1. Every future algorithm-bearing object has an explicit version and purpose-specific identifier.
2. Consensus decisions depend only on serialized data, chain state and fixed protocol rules; no runtime negotiation or local fallback.
3. Signatures bind canonical message bytes, network and purpose; transaction formats prevent cross-network and cross-version replay.
4. Unknown identifiers and malformed encodings fail closed before expensive processing.
5. Legacy formats remain unambiguous and verifiable for historical chain data.
6. Testnet-only deployment is gated on an independently reviewed full privacy construction and resource measurements.

## Open questions

- Which PQ constructions can jointly provide ownership, unlinkability, key-image-like one-time spend detection, confidential amounts and private staking?
- What evidence supports their composition and parameters?
- Which legacy outputs can be migrated safely, and what policy applies to inactive funds?
- What are the transaction, proof, verification, memory, bandwidth and synchronization costs?
- Which private/external ecosystem systems must migrate, and who owns those changes?
- What project governance process grants formal approval?

## Security review and status

This RFC is not approved. Do not implement consensus behavior based on it. The [migration roadmap](migration-roadmap.md) defines research and review gates.
