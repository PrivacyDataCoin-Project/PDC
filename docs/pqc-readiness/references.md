# References

These references support standards and research context; they do not establish
that a construction is a drop-in replacement for PDC or that any prototype is
production-ready. Standards status and cited implementation behavior should be
rechecked during a future protocol RFC.

## Standards and transition guidance

- NIST, [FIPS 203: Module-Lattice-Based Key-Encapsulation Mechanism
  Standard](https://doi.org/10.6028/NIST.FIPS.203), 2024. Defines ML-KEM; it
  is a KEM, not a signature.
- NIST, [FIPS 204: Module-Lattice-Based Digital Signature
  Standard](https://doi.org/10.6028/NIST.FIPS.204), 2024. Defines ML-DSA-44,
  ML-DSA-65 and ML-DSA-87.
- NIST, [FIPS 205: Stateless Hash-Based Digital Signature
  Standard](https://doi.org/10.6028/NIST.FIPS.205), 2024. Defines SLH-DSA.
- NIST, [IR 8547: Transition to Post-Quantum Cryptography
  Standards](https://csrc.nist.gov/pubs/ir/8547/final), final version dated
  2026-10-27. This is transition guidance for affected standards and products;
  it does not set PDC's governance or migration schedule.
- NIST, [SP 800-208: Recommendation for Stateful Hash-Based Signature
  Schemes](https://csrc.nist.gov/pubs/sp/800/208/final), 2020. Stateful
  signatures require durable state management; backup/restore semantics are
  particularly important for wallet use.
- NIST, [SP 800-227: Recommendations for Key-Encapsulation
  Mechanisms](https://csrc.nist.gov/pubs/sp/800/227/final), 2025.

## Quantum algorithm foundations

- P. W. Shor, “Algorithms for quantum computation: discrete logarithms and
  factoring,” *FOCS*, 1994,
  [DOI 10.1109/SFCS.1994.365700](https://doi.org/10.1109/SFCS.1994.365700).
- L. K. Grover, “A fast quantum mechanical algorithm for database search,”
  *STOC*, 1996,
  [DOI 10.1145/237814.237866](https://doi.org/10.1145/237814.237866).
- M. Roetteler et al., “Quantum resource estimates for computing elliptic
  curve discrete logarithms,” *ASIACRYPT*, 2017,
  [DOI 10.1007/978-3-319-70697-9_9](https://doi.org/10.1007/978-3-319-70697-9_9).
- C. Gidney and M. Ekerå, “How to factor 2048 bit RSA integers in 8 hours
  using 20 million noisy qubits,” *Quantum*, 2021,
  [DOI 10.22331/q-2021-04-15-433](https://doi.org/10.22331/q-2021-04-15-433).
  Resource estimates are model-dependent and are not a forecast of when such
  hardware will exist.

## Post-quantum privacy research

- S. Esgin et al., “MatRiCT: Efficient, Scalable and Post-Quantum
  Blockchain Confidential Transactions,” *ACM CCS*, 2019,
  [DOI 10.1145/3319535.3354200](https://doi.org/10.1145/3319535.3354200).
- S. Esgin et al., “MatRiCT+: More Efficient Post-Quantum Private Blockchain
  Payments,” *IACR Cryptology ePrint Archive*, 2021/545,
  [paper](https://eprint.iacr.org/2021/545). This is research evidence for a
  distinct construction, not an audited implementation for PDC.
- C. Bünz et al., “Bulletproofs: Short Proofs for Confidential
  Transactions and More,” *IEEE S&P*, 2018,
  [IACR ePrint 2017/1066](https://eprint.iacr.org/2017/1066). This is a
  classical discrete-log-based construction and is not post-quantum by virtue
  of being a zero-knowledge proof.

## Source evidence and reproducibility

PDC-specific evidence is linked to repository paths in
[cryptographic-inventory.md](cryptographic-inventory.md),
[privacy-impact.md](privacy-impact.md), and
[repository-inventory.md](repository-inventory.md). The ML-DSA test's
deterministic key-generation digest is tied to the NIST ACVP vector distributed
with [OpenSSL 3.5.8](https://github.com/openssl/openssl/blob/openssl-3.5.8/test/recipes/30-test_evp_data/evppkey_ml_dsa_keygen.txt).
This vector test checks one provider output; it is not a formal proof,
comprehensive validation suite, or independent implementation review.
