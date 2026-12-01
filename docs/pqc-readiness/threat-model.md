# Post-quantum threat model

## Assets and adversaries

Protected assets include spend authority, view/privacy secrets, amount confidentiality, transaction unlinkability, supply conservation, stake eligibility, wallet recoverability, peer/service authenticity, and deterministic chain validation. Adversaries include a future fault-tolerant quantum attacker with archived public-chain data; current conventional attackers; compromised endpoints or wallet files; malicious peers/services; and resource-exhaustion attackers exploiting larger or more expensive transactions.

## Quantum capabilities and confidence

| Capability | Assessment |
|---|---|
| Shor against ECC discrete logarithms | The algorithmic break is well established. A quantum computer capable of breaking PDC's curve sizes has not been demonstrated; timing estimates are uncertain. Treat the consequence as high impact, not as a presently available attack. |
| Grover against hashes / symmetric keys | Generic search obtains a quadratic query advantage under idealized conditions. This does not imply a practical attack against 256-bit Keccak preimages or 256-bit symmetric keys with present hardware. Collisions and preimages have distinct bounds. |
| Quantum attacks against KDFs | Grover can reduce brute-force work, but it does not repair PDC's observed fast, unsalted password transform. Classical GPU guessing is the immediate concern for stolen wallet files. Memory-hard KDFs make both classical and quantum parallel guessing more costly but are not a PQ signature scheme. |
| Harvest-now-decrypt-later | Public transaction data and public keys are already archived by observers. If a future attacker can recover view secrets from public keys, it may retrospectively derive information protected by curve-DH. Publicly visible one-time output keys also expose a direct key-recovery target under the ECC model. Exact historical leakage depends on per-transaction construction and must not be overstated. |
| Cryptographically relevant quantum computer | Not demonstrated at PDC-relevant ECC scale. No reliable date is asserted. The absence of a demonstrated machine is not evidence that long-lived public data is safe. |

## Scenarios and consequences

1. **Spend-key recovery / forged authorization:** derive a secret from a public curve key, then create unauthorized signatures. Public address keys and on-chain output keys mean exposure is not limited to a reveal-on-spend address scheme. Impact: potential theft of legacy funds and trust loss.
2. **Key-image and linkability compromise:** recover an output secret and calculate its key image, enabling forged spends and weakening the assumptions behind ring authorization. Impact: theft and loss of spend privacy.
3. **Stealth/view privacy retroactively weakened:** recover view-related secrets and recompute shared derivations from archived chain data. Impact: possible retrospective output attribution and amount disclosure where encrypted fields rely on that derivation. This is a credible consequence of the construction, not a claim that every historical transaction can necessarily be deanonymized.
4. **Commitment binding / range-proof failure:** a quantum attacker able to solve the relevant discrete-log problem can undermine computational binding and proof soundness. A malicious transaction might represent inconsistent values while passing checks based on those assumptions. Impact: potential undetected supply inflation, subject to the exact proof relation and exploit construction; this is a critical design risk, not a demonstrated exploit.
5. **PoS manipulation:** Zarcanum stake proofs use curve-based relations. A sufficiently capable attacker could threaten stake authorization and proof integrity. The separate RandomARQ PoW does not make these PoS relations PQ-safe.
6. **Consensus / network disruption:** forged authorizations, invalid proof acceptance, or transactions with substantially larger PQ signatures/proofs could increase reorg, resource exhaustion, propagation and storage pressure. No quantitative impact is claimed without benchmarking and protocol limits.
7. **Wallet recovery compromise:** replacing derivations or seed encoding without preserving legacy semantics can strand funds. A future PQ output type will not automatically migrate existing keys or historical outputs.
8. **Bridge, oracle, exchange and update compromise:** classic signatures in external services or asset authorities may be quantum-vulnerable. Organization-private source is accessible and undergoing separate review; deployed configurations, signing-key custody and external exchange/update integrations remain unverified.
9. **RPC / P2P abuse:** wallet RPC is now restricted to loopback in this branch, reducing remote exposure; remote deployments require a local TLS-protected proxy. Optional JWT-HS256 is shared-secret authentication, not transport encryption. Random peer IDs are not cryptographic peer authentication. These are conventional deployment risks as well as future key-agility considerations.
10. **Wallet-file attack:** legacy wallet files and seed-password exports allow inexpensive offline password guesses and have no authenticated-encryption tag. New wallet-file v4 saves on this branch use scrypt and authenticated AES-GCM for key data and body records, but remain unreviewed and lack end-to-end migration/recovery testing. Seed-password storage remains legacy. This is a conventional risk, separate from a quantum forecast.

## Claims intentionally not made

- No CRQC timeline, attack cost, or practical ECC break is claimed.
- Grover is not described as an immediate break of Keccak-256 or ChaCha with 256-bit keys.
- No assertion is made that every transaction is already deanonymizable, or that a commitment exploit has been constructed.
- No complete conclusion about deployed bridge/oracle configuration, TLS, or peer authentication is possible from source review alone.
