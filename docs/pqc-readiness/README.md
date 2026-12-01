# PDC post-quantum readiness

This work continues in the existing dedicated `docs/pqc-readiness/` directory
to avoid splitting the research across duplicate documentation trees.

## Executive summary

**Assessment:** PDC is not post-quantum secure. The most consequential exposure is not just transaction signing: the existing spend, stealth-address, linkable-ring, key-image, commitment, range-proof, and Zarcanum constructions use elliptic-curve discrete-log assumptions. A sufficiently capable fault-tolerant quantum computer running Shor's algorithm would threaten both ownership and privacy, and could defeat the binding assumptions that protect confidential amounts. No such machine is demonstrated at the required scale; the risk is long-term, but permanent public-chain data makes retrospective exposure relevant now.

ML-DSA or SLH-DSA could replace selected ordinary authentication signatures after a protocol migration. Neither provides linkable ring authorization, stealth-address derivation, key images, confidential commitments, range proofs, or private staking. ML-KEM is a key-encapsulation mechanism, not a signature, and does not directly preserve PDC's dual-key stealth-address construction. No NIST-standardized drop-in PQ replacement for PDC's privacy transaction layer was identified.

**Recommendation:** begin with protocol documentation, reproducible inventory, and research/testnet designs. Do not implement speculative privacy primitives or activate any PQ transaction on mainnet. Maintain legacy verification for historical chain data and develop a migration design only after a complete privacy-preserving transaction construction receives independent cryptographic review.

The PDC working tree on branch `pqc` contains the research documentation, a loopback-only wallet RPC bind guard, an isolated opt-in ML-DSA-65 signature test prototype using OpenSSL's FIPS 204 implementation, and an isolated authenticated-wallet-envelope experiment. Separate sibling worktrees under `pqc-fix-work/` contain uncommitted `pqc` branches for conditional ecosystem transport/authentication findings, funding session-cookie defaults, TSS sidecar access, and ambiguous bridge payout retries. All changes remain local; none are committed, pushed, merged, deployed, or activated on a network. There are no production cryptographic, key-format, transaction-format, or consensus changes. The signature prototype does not claim PQ transaction privacy, and the wallet experiment does not migrate wallets.

## Reports

- [Executive summary](executive-summary.md)
- [Cryptographic inventory](cryptographic-inventory.md)
- [Organization repository inventory](repository-inventory.md)
- [Ecosystem security and PQC audit](ecosystem-audit.md)
- [Threat model](threat-model.md)
- [Consensus assessment](consensus-assessment.md)
- [Wallet and recovery assessment](wallet-assessment.md)
- [Readiness assessment](readiness-assessment.md)
- [Algorithm comparison](algorithm-comparison.md)
- [Privacy impact](privacy-impact.md)
- [Architecture proposal](architecture-proposal.md)
- [Implementation report](implementation-report.md)
- [Test report](test-report.md)
- [Performance report](performance-report.md)
- [Risk register](risk-register.md)
- [Migration roadmap](migration-roadmap.md)
- [RFC draft](rfc-draft.md)
- [Independent review](independent-review.md)
- [References](references.md)

## Evidence and limits

The reports use repository source locations as evidence, not as proof that an implementation is cryptographically sound. Authenticated source access to all repositories visible in the organization inventory was confirmed. Ecosystem repositories received bounded, source-backed review, not a complete code audit; mobile seed storage, FFI behavior beyond the inspected file, trade chain-identity enforcement, deployments, and several build/test questions remain unresolved. External production deployments and a full formal analysis of custom proofs are outside this source review. See the [cryptographic inventory](cryptographic-inventory.md), [repository inventory](repository-inventory.md), [ecosystem audit](ecosystem-audit.md), and [references](references.md) for scope and evidence.
