# Cryptographic agility architecture proposal

## Status

Proposal only. No abstraction or protocol code is implemented. An interface without at least two justified implementations would add indirection without improving security; a protocol-specific versioned format is the prerequisite.

## Design principles

1. Keep consensus verification deterministic: algorithms are selected by an explicit serialized version/tag and fixed parameter set, never by local preference, network negotiation or fallback.
2. Treat each algorithm and purpose as a distinct type. A KEM key must not satisfy a signature interface; a signature must not be mistaken for a ring proof or commitment.
3. Preserve legacy parsing and verification for historical data. New formats are opt-in only after a separately approved upgrade.
4. Domain-separate signed bytes and transcripts; bind network, purpose, transaction version, signer/key ID and replay context where applicable.
5. Bound public-key, signature, proof, CPU, memory and nesting sizes before expensive verification.
6. Keep secret handling and randomness inside reviewed implementations. No algorithm fallback on parse/verification failure.

## Minimal proposed components

- **Typed algorithm identifiers:** stable, non-reused IDs for signature, KEM, hash, commitment/proof and address/key families. Include parameter set and encoding version.
- **Narrow provider interfaces:** only add `SignatureProvider` for ordinary sign/verify and `KemProvider` for encapsulate/decapsulate where code actually needs those functions. Do not force ring signatures, proof systems, hashes and encryption into one generic provider.
- **Versioned key container:** key algorithm ID, parameters, public/private encoding version and key purpose. Secret export/import format must preserve seed/recovery metadata and authenticate all container fields.
- **Versioned protocol objects:** explicit transaction variant, address prefix/version, output key type, proof type, and network-bound signing domain. Parsers reject unknown versions clearly.
- **Wallet compatibility layer:** read legacy key/address/wallet formats unchanged; create new PQ keys only behind a future testnet/feature gate. Recovery must recognize the derivation version and refuse silent reinterpretation.
- **Upgrade policy:** consensus activation is height/chain-state deterministic after formal approval. A node must never locally negotiate consensus cryptography.

## Why not add a generic crypto framework now?

PDC's hard problem is a complete PQ privacy proof construction, not dispatching standard single-signer signatures. No second production implementation exists, and no safe PQ ring/commitment/staking construction has been selected. The useful near-term work is recording all crypto use and protocol dependencies. Once a testnet design is specified, add only abstractions exercised by that design, with cross-implementation test vectors and negative tests.

## Migration safety properties

New signatures must bind the full canonical transaction and network ID to prevent replay. Legacy signatures must remain distinguishable and must not authorize new transaction forms accidentally. Fallback to legacy on malformed PQ data is prohibited. Historical block interpretation remains stable. Changes to block/transaction limits and fee rules require consensus-specific design and testnet measurement.
