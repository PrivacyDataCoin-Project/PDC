# RFC: HF9 hybrid PQ spend lane + PoW final-hash hardening (testnet)

**Status:** Implemented on branch `pqc`  
**Network:** Testnet activation only. Mainnet height is disabled until a separate approval.  
**Depends on:** OpenSSL 3.5+ SLH-DSA-SHAKE-128s ([src/crypto/pq.h](../../src/crypto/pq.h))  
**Follow-on:** [rfc-full-pq-path.md](rfc-full-pq-path.md) (HF10 tripwire, HF11–12 hard sunset, Phase-2 research)

## 1. Intent

Provide a consensus-visible, opt-in migration path that addresses the same class of risk Bitcoin discusses for ECDSA (Shor on spend authorization) and strengthens the RandomARQ **final** PoW predicate against generic Grover search—without claiming that Zarcanum/CLSAG/stealth privacy is post-quantum.

## 2. Non-goals

- No PQ replacement for CLSAG, key images, stealth DH, Bulletproofs+, or Zarcanum PoS.
- No mainnet activation in this RFC.
- Forced legacy sunset is **not** part of HF9; it is HF11–HF12 in the full-path RFC (hard sunset).
- No change to RandomARQ blob layout or XMRig mining wire format.

## 3. Peer designs (summary)

| Project | Approach | Relevance to PDC |
|---|---|---|
| Bitcoin BIP-360 / BIP-361 | Hide key-path; later PQ script + staged legacy sunset | Hybrid lock + HF10 tripwire + HF11–12 sunset |
| Bitcoin SHRINCS hybrids | Hash-based PQ + classical backup | HF9 uses classical AND SLH |
| Monero MRL #151/#167 | Jamtis PQ addressing then full PQ + turnstile | Privacy path stays classical; turnstile to PQ outs |
| Algorand Falcon rekey | Opt-in PQ auth, same address | Wallet derives SLH from seed |
| Zcash Bonsai (draft) | Transparent PQ outs beside legacy | Clear-amount `tx_out_pq` |
| Zano `pq_exp` | Experimental SLH-DSA wrapper | Direct crypto primitive source |

## 4. Consensus rules (HF9)

### 4.1 Activation

- Hardfork id: `ZANO_HARDFORK_09` (value 9).
- Testnet: active after a low configured height (see `currency_config.h`).
- Mainnet: `CURRENCY_MAX_BLOCK_NUMBER` sentinel (inactive).
- Min build: same family as other recent forks (`PROJECT_VERSION_BUILD_NO` gate).

### 4.2 Transaction version

- `TRANSACTION_VERSION_POST_HF9 = 3`.
- After HF9, transactions that contain `txin_pq` / `tx_out_pq` MUST use version >= 3.
- Pre-HF9: any PQ in/out type is rejected.

### 4.3 Output: `tx_out_pq`

- Clear `amount` (transparent lane, Zcash-Bonsai style).
- `classical_pk` (32 B CryptoNote spend public key).
- `slh_pk` (32 B SLH-DSA-SHAKE-128s public key).
- `script_root = cn_fast_hash("PDC_PQ_OUT\0" || classical_pk || slh_pk)` stored for binding.
- Not stakeable under HF9.

### 4.4 Input: `txin_pq`

- References a prior `tx_out_pq` by `tx_id` + output index (`ref_by_id`).
- Carries classical signature over the PQ TX digest and full `slh_dsa_signature` (7856 B).
- **Hybrid AND (HF9 only):** both signatures MUST verify. Classical-only or SLH-only spends are invalid under HF9.
- **HF10 tripwire:** verification becomes SLH-only (see full-path RFC).

### 4.5 TX digest

Domain-separated message for both signatures:

```
msg = cn_fast_hash(
  "PDC_HDS_PQ_TX_V3_\0" ||
  network_id_tag ||
  tx_prefix_hash_without_signatures
)
```

SLH signing uses context string `PDC_HDS_PQ_TX_V3_` (including trailing NUL in length, matching [pq.h](../../src/crypto/pq.h) convention).

### 4.6 Turnstile

After HF9, a legacy spend (existing CLSAG/Zarcanum or bare rules as applicable) MAY create `tx_out_pq` outputs. That is the **voluntary** migration turnstile. Under HF11 it becomes **mandatory** for any legacy spend; under HF12 legacy inputs are rejected entirely ([rfc-full-pq-path.md](rfc-full-pq-path.md)).

### 4.7 Size / fees

- `txin_pq` expected blob contribution includes ~7856 B SLH signature.
- Fee policy: at least `TX_MINIMUM_FEE` plus a PQ surcharge proportional to SLH signature count (see `CURRENCY_PQ_SLH_FEE_PER_INPUT`).

## 5. PoW hardening (Grover)

Mining blob and RandomARQ computation unchanged (XMRig-compatible layout).

After RandomARQ produces hash `H`, consensus (HF9+) uses:

```
check_pow_hash_hf9(H, header_hash, height, difficulty)
```

which computes `D = blake2b_512(H || header_hash || height_le64 || "PDC_POW_HF9\0")` and requires the most-significant 64 bits of `D` (bytes 56..63) `< difficulty_to_boundary(difficulty)`.

This **replaces** the raw `check_hash_64(H, difficulty)` predicate for block acceptance after HF9 (expected work remains calibrated to `difficulty`). It does **not** claim asymptotic PQ PoW security.

## 6. Wallet

- Derive `slh_dsa_seed` from spend seed via HKDF-SHA256, info `PDC_PQ_SLH_SEED_v1`.
- Store SLH key material in wallet file format v4 authenticated records.
- Auto-upgrade legacy wallet files to v4 on unlock+save.
- Commands: address display for PQ receives; `migrate_to_pq` constructs and broadcasts a zarcanum→`tx_out_pq` turnstile TX (HF9+; change also PQ).
- Wallet RPC remains loopback-only; unlock required for migrate/spend.

## 7. Residual risks

- Zarcanum/CLSAG/stealth and confidential amounts remain Shor-vulnerable.
- Historical chain data remains harvestable for future quantum analysis of the privacy path.
- Hybrid AND (HF9) still fails open if both schemes are broken; HF10 disables the classical leaf for PQ spends.
- Large SLH signatures increase bandwidth and fee pressure.

## 8. Test plan

- Unit: script_root, TX digest, HKDF SLH derivation, PoW HF9 vectors, HF10–12 rule checks.
- Core/functional: pre-HF9 reject; hybrid verify success/fail; turnstile create; fee bounds.
- Isolated OpenSSL ACVP tests in `tests/pqc/` remain non-consensus.

## 9. Approval for mainnet

Out of scope. Requires soak on testnet, independent review, and a separate governance decision. See full-path RFC checklist.
