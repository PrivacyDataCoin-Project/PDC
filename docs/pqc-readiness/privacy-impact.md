# Privacy mechanism impact

## Key conclusion

PDC's privacy is a composition of stealth outputs, ring authorization, key images, confidential commitments, range proofs and Zarcanum. These mechanisms are not made post-quantum by replacing one ordinary digital signature with ML-DSA. A sufficiently capable Shor attacker threatens the discrete-log assumptions shared by multiple parts of the privacy construction.

## Mechanism-by-mechanism analysis

| Mechanism | Source evidence | Classical role / quantum consequence |
|---|---|---|
| Stealth address and view derivation | `src/currency_core/currency_format_utils.cpp:1126-1132`; `src/crypto/crypto.cpp:176-226`. | Uses shared curve derivation and indexed output-key construction. Shor threatens the DH/discrete-log secrecy; archived keys and outputs make retrospective exposure a concern. |
| Key image | `src/crypto/crypto.cpp:287-303`. | Provides linkability for duplicate-spend rejection. A quantum-recovered one-time secret can enable key-image calculation and compromise authorization semantics. |
| Legacy ring signature / CLSAG | `src/crypto/crypto.h:105-111`; `src/crypto/clsag.cpp:28-54,115-138`; verifier at `src/currency_core/blockchain_storage.cpp:8395`. | Hides which ring member authorized a spend while exposing a linkability tag. Its curve assumptions are quantum-vulnerable; decoy selection quality remains a separate statistical privacy property. |
| Confidential commitment | `src/currency_core/currency_format_utils_transactions.cpp:425-438`; data fields in `src/currency_core/currency_basic.h:354-364,408-438`. | Hides values while enabling balance relations. Discrete-log-dependent computational binding may fail under Shor, potentially endangering supply integrity. This is a theoretical consequence, not a constructed exploit. |
| Bulletproofs+ / BPPE | `src/crypto/range_proof_bppe.h:9-10`; generation/verification locations in `src/currency_core/currency_format_utils.cpp:200-243` and `src/currency_core/blockchain_storage.cpp:7338-7339`. | Proves range constraints using group-based proof machinery; soundness assumptions are not PQ. Proof replacement affects transaction serialization, validation and resource usage. |
| Zarcanum and private staking | `src/crypto/zarcanum.cpp:66-80,141-184,200-270`; staking path in `src/currency_core/pos_mining.cpp:59-72`. | Composes staking, ring, commitment and range-proof relations. It inherits the underlying curve exposure; an ordinary PQ signature is insufficient. |
| Decoy selection / transaction linking | `src/wallet/decoy_selection.cpp:25-44,59-85,146-213`. | Decoys are sampled according to wallet-side distribution; they are not a cryptographic guarantee of indistinguishability. Key images intentionally link repeated spends. Quantum recovery adds a new attribution/spend threat but does not erase existing statistical leakage. |

## Research directions and constraints

Relevant research includes **MatRiCT** (ACM CCS 2019, DOI [10.1145/3319535.3354200](https://doi.org/10.1145/3319535.3354200)), which proposes lattice-based confidential transactions using a linkable ring signature, balance proof and extractable commitment, and **MatRiCT+** (IEEE S&P 2022, [publication record](https://ieeexplore.ieee.org/document/9833655)), which reports proof-size and runtime improvements over MatRiCT in its own evaluation. These are credible research candidates, not NIST standards or drop-in PDC replacements. Their published evaluation numbers are not PDC benchmarks.

Further work must verify exact security reductions, parameters, message/key sizes, reference implementation provenance and license, side-channel properties, and compatibility with PDC's output derivation, staking, consensus and recovery model. Each candidate needs a formal statement, proof review, concrete sizes/performance, implementation review and composition analysis before even a testnet consensus experiment.

For private staking the design must additionally preserve eligibility, reward accounting, non-reuse and deterministic verification. A KEM does not provide key-homomorphic stealth derivation. A PQ signature does not provide a key image. Hashing an ECC secret or wrapping a legacy proof in a PQ signature does not make the legacy proof PQ-safe.

## Non-negotiable privacy gate

No claim of “post-quantum private transaction” is acceptable until the authorization, receiver derivation, linkability/double-spend defense, commitment, range proof, staking relation and their composition have independent cryptographic evidence. Mainnet activation is out of scope for this research branch.
