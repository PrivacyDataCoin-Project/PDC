# Candidate algorithm comparison

NIST standards specify different primitives for different purposes. A KEM is not a digital signature. Candidate suitability below is a research assessment, not an algorithm selection or implementation approval.

| Standard / parameters | Function and indicative encoding size | PDC fit | Costs and caveats |
|---|---|---|---|
| **ML-DSA-44** (FIPS 204, Category 2) | Digital signature. Public key 1,312 B; private key 2,560 B; signature 2,420 B. | Small, infrequent ordinary authentication may be a candidate. At roughly 38x the current 64-byte signature size, per-input usage is costly. Not a ring signature. | Module-lattice assumptions; implementation must handle randomness, constant-time signing, fault/leakage and key custody. |
| **ML-DSA-65** (FIPS 204, Category 3) | Public key 1,952 B; private key 4,032 B; signature 3,309 B. | Candidate for higher-security ordinary signers only after protocol and resource review. | Larger transactions, key storage and verification load. No anonymity or key-image property. |
| **ML-DSA-87** (FIPS 204, Category 5) | Public key 2,592 B; private key 4,896 B; signature 4,627 B. | Candidate only where its security level is justified for non-ring authentication; poor per-input size fit. | Highest listed size among these ML-DSA sets; does not solve private transaction proofs. |
| **SLH-DSA** (FIPS 205, Categories 1/3/5) | Stateless hash-based signatures. Parameter sets: 128s/128f public keys 32 B and signatures 7,856/17,088 B; 192s/192f public keys 48 B and signatures 16,224/35,664 B; 256s/256f public keys 64 B and signatures 29,792/49,856 B. | Potential fit for rare, high-value offline or maintainer signatures where conservative hash assumptions outweigh signature size and signing latency. | Very large signatures; slow signing for `s` sets, faster/larger `f` sets. Must choose parameter set and implementation carefully. Not a ring or stealth scheme. |
| **ML-KEM-768** (FIPS 203, Category 3) | KEM. Encapsulation key 1,184 B; ciphertext 1,088 B; shared secret 32 B. | Candidate for a newly designed authenticated key-establishment protocol; not a signature. A redesign of view-key exchange would be required. | Does not directly replace dual-key stealth derivation or provide sender authorization; requires KDF and authenticated protocol composition. |
| **ML-KEM-1024** (FIPS 203, Category 5) | KEM. Encapsulation key 1,568 B; ciphertext 1,568 B; shared secret 32 B. | Same limited KEM role at a higher parameter set. | Larger address/message burden; no ring-signature, commitment, range-proof or privacy-staking functionality. |

Sizes above are the standardized encodings described in the cited FIPS documents; the SLH-DSA range spans parameter sets, so a concrete choice must cite its exact set. They are not PDC benchmark results. Ed25519-like 32-byte keys / 64-byte signatures are the current code's representation sizes, not a claim about all PDC messages.

## Use-case suitability

| Use case | Assessment |
|---|---|
| Wallet/service identity and one-signer authentication | ML-DSA is a plausible standardized candidate; SLH-DSA for rare signatures. Requires key IDs, algorithm version, canonical signed bytes, replay/domain separation, rotation and wallet/library support. |
| Transaction signing | May authenticate a signer in a new transaction variant, but does not replace ring anonymity, key images, commitments or amount proofs. Transaction size and block limits require measurement. |
| Trade / oracle / API / bridge | Candidate only after locating the actual service and defining trust, threshold, freshness and replay semantics. Several implementations are outside this checkout. |
| Software / update signing | ML-DSA is a candidate for routine artifact signing; SLH-DSA may suit rare root/offline signatures if larger signatures and signing latency are acceptable. Require reproducible artifacts, key rotation/revocation, client verification and platform-specific release evidence; algorithm choice alone does not authenticate a build pipeline. |
| Secure communication | ML-KEM is a KEM; combine with an authenticated key exchange, approved KDF and AEAD. Never treat its ciphertext as a signature. |
| Wallet encryption | None of these algorithms is a wallet-file cipher or password KDF. Use a reviewed AEAD and memory-hard KDF in a versioned design. |
| Ring signatures / confidential transaction / staking | No listed scheme supplies the construction PDC needs. Research-grade redesign and independent cryptographic analysis required. |

## References

- NIST [FIPS 203: Module-Lattice-Based Key-Encapsulation Mechanism Standard](https://csrc.nist.gov/pubs/fips/203/final)
- NIST [FIPS 204: Module-Lattice-Based Digital Signature Standard](https://csrc.nist.gov/pubs/fips/204/final)
- NIST [FIPS 205: Stateless Hash-Based Digital Signature Standard](https://csrc.nist.gov/pubs/fips/205/final)

These are final standards. Parameter choice must also consider current implementation maturity, constant-time behavior, side-channel history, memory footprint, interoperability, support in target platforms and the exact protocol threat model. This report does not select a parameter set.
