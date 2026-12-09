# Staged migration roadmap

This roadmap is research guidance, not approval to activate **mainnet** consensus changes. Testnet HF9–HF12 rules are specified in [rfc-full-pq-path.md](rfc-full-pq-path.md) and [rfc-hf9-hybrid-pq-spend.md](rfc-hf9-hybrid-pq-spend.md).

## Consensus track already on `pqc` (testnet-only heights)

| Stage | Role |
|---|---|
| HF9 | Hybrid AND PQ spend + PoW final hash |
| HF10 | Classical tripwire (SLH-only PQ spend) |
| HF11 | Hard sunset start: PQ-only user outs; turnstile-only legacy spend |
| HF12 | Legacy inputs forbidden (unmigrated UTXOs frozen) |
| Phase-2 research | PQ privacy + PQ PoS (gates in full-path RFC; not consensus yet) |

**Locked legacy policy:** hard sunset (not soft forever-spendable).

## Phase 0 — Cryptographic inventory

Complete and maintain a call-site-level inventory for node, wallets, services and dependency/submodule versions. Obtain source and deployment details for private mobile/SDK/UI repositories, oracle/bridge, exchanges, hardware-wallet support and signing infrastructure. Record keys exposed on-chain, formats, protocol consumers and historical verification requirements.

**Exit:** owners confirm coverage; independent reviewer signs off that high-impact uses and unknowns are explicit.

## Phase 1 — Research and laboratory prototypes

Evaluate complete transaction-layer privacy candidates: authorization, receiver derivation, linkability/double-spend prevention, commitments, range proofs and staking. Compare standardized signatures/KEMs only for matching use cases. Prototype only off-consensus, with public vectors and explicit security assumptions.

**Exit:** reviewed specification, threat model, parameter rationale, proof references, serialization and resource bounds. No mainnet code.

## Phase 2 — Experimental testnet implementation

Only after Phase 1 approval, implement a distinct testnet-only format and wallet support. Use explicit version/type tags, replay domain separation, bounded verification and deterministic consensus. Keep mainnet parsing/activation unchanged. Test recovery from old/new wallet backups and key/address migration in disposable testnet wallets.

**Exit:** integration tests, cross-version nodes, wallet recovery drills, transaction/consensus validation, resource caps and reproducible performance results.

## Phase 3 — Independent audit

Commission cryptographic proof/construction review, implementation review, constant-time/side-channel review, fuzzing and consensus review independent of the implementers. Resolve all critical/high findings and publish the findings.

**Exit:** no unresolved critical issues; explicit residual risk approval. No self-certification.

## Phase 4 — Public testnet and migration simulations

Exercise mixed-version operation, partition/reorg behavior, replay attacks, expired/unknown algorithm IDs, large/malformed proofs, wallet restore, inactive funds and emergency rollback. Publish test vectors, benchmark data and failures.

**Exit:** stable public testnet and successful rehearsals across supported platforms and ecosystem clients.

## Phase 5 — RFC and community review

Publish a protocol RFC including exact consensus rules, activation and rollback procedure, old-fund policy, deadlines, wallet UX, exchanges, bridges, privacy impact, resource impacts and emergency response. Allow a documented review period and address objections.

**Exit:** formal approval by the project's established governance process; no approval is implied by this roadmap.

## Phase 6 — Mainnet migration proposal

Submit a separate mainnet proposal only after all previous gates. Specify deterministic activation, node upgrade compatibility, replay protection, transaction-size/fee/block policy, legacy fund handling, lost/inactive wallets, address conversion, key recovery and incident response. Do not enable by default or activate without formal approval and independent security review.

## Legacy-fund and emergency questions that must be resolved

The safe default is: the client may automatically perform an idempotent, crash-safe migration of local wallet-file and database schemas after a verified upgrade, retaining a recoverable backup and checking the result before replacing the old data. A chain database/index migration must preserve the canonical block history or rebuild it from that history; it must not rewrite transaction validity retroactively. Moving legacy on-chain outputs to a new PQ construction is a separate transaction and must be explicitly reviewed and signed by the wallet owner.

- Whether old outputs remain spendable indefinitely, become restricted after a grace period, or require another policy; each option has user-fund, privacy and governance risks.
- How a user proves ownership of a legacy output without letting a quantum attacker exploit a migration window.
- How seed/mnemonic recovery selects the old or new derivation and avoids silently deriving the wrong key.
- How replay across chains, networks and old/new transaction variants is prevented.
- How inactive funds, lost wallets, watch-only wallets, key images and multisig are handled.
- How to halt or roll back an unsafe activation while maintaining deterministic chain history.

These decisions cannot be safely inferred or chosen by the implementation team alone.
