# RFC: Full PQ path (HF9–HF12 + Phase-2 research)

**Status:** Implementation track on branch `pqc` (testnet consensus for HF10–12; Phase-2 privacy remains research)  
**Depends on:** [rfc-hf9-hybrid-pq-spend.md](rfc-hf9-hybrid-pq-spend.md), OpenSSL 3.5+ SLH-DSA-SHAKE-128s  
**Legacy policy:** **Hard sunset** (BIP-361-style), not soft forever-spendable.

## 1. Intent

Close the spend-authorization and migration gaps left after HF9, then document the remaining path to true post-quantum **privacy** and **PoS**—without claiming that Zarcanum/CLSAG is PQ today.

| Stage | What it delivers | What it does not |
|---|---|---|
| HF9 | Hybrid AND spend lane, turnstile *may*, PoW final blake2b | No sunset, classical leaf still required |
| HF10 | Classical **tripwire**: PQ spends are SLH-only | No privacy PQ |
| HF11 | Hard sunset start: non-coinbase outs PQ-only; legacy in only as turnstile | Miner/PoS coinbase may still be Zarcanum |
| HF12 | Legacy inputs forbidden on non-coinbase | Frozen unmigrated UTXOs |
| Phase-2 | Research: PQ privacy + PQ stake | Not consensus code in this RFC |

## 2. Threat model (short)

- **Long-exposure:** on-chain public keys and ciphertexts harvested for later Shor/Grover. Historical Zarcanum graph remains vulnerable forever.
- **Short-exposure:** spend authorization of migrated `tx_out_pq` after HF10 is SLH-bound (hash-based).
- **Hybrid window (HF9 only):** classical AND SLH; after HF10 classical leaf is disabled for PQ spends.

## 3. Consensus schedule (testnet heights)

Configured in `currency_config.h`. Mainnet heights = `CURRENCY_MAX_BLOCK_NUMBER` until separate approval.

| Fork | Id | Testnet (illustrative) | Rule summary |
|---|---|---|---|
| HF9 | 9 | 16000 | Hybrid PQ lane + PoW `check_pow_hash_hf9` |
| HF10 | 10 | 17000 | `txin_pq`: SLH-only verify |
| HF11 | 11 | 18000 | Non-coinbase outs must be `tx_out_pq`; legacy inputs only if all outs PQ |
| HF12 | 12 | 20000 | Non-coinbase: reject non-PQ inputs |

### 3.1 Coinbase / PoS exemption

Until a PQ-stake RFC ships, **miner and PoS coinbase transactions may still create Zarcanum outs**. User (non-coinbase) transactions follow HF11/HF12 strictly. This residual risk is explicit.

### 3.2 Hard-sunset economics

- Between HF9 and HF11: voluntary turnstile.
- HF11–HF12: forced turnstile for any legacy spend.
- After HF12: unmigrated legacy UTXOs are **unspendable** (funds frozen until a future recovery governance RFC, if any).

## 4. Peer alignment

| Project | Parallel |
|---|---|
| Bitcoin BIP-361 | Staged legacy sunset |
| Bitcoin hybrid / tripwire | HF9 AND → HF10 classical off |
| Monero MRL #167 | Phase-2 privacy research track |
| Zcash transparent PQ | Clear-amount `tx_out_pq` lane |

## 5. Phase-2 research gates (before any privacy-PQ consensus code)

Exit criteria (all required):

1. Written construction for authorization, receiver addressing, linkability/double-spend, commitments, range proofs, and staking under PQ assumptions.
2. Independent cryptographic review of the construction (not only the implementation).
3. Testnet-only prototype with size/fee/resource bounds and vectors.
4. Separate mainnet governance approval.

Until then: **no** CLSAG/stealth/BP+/Zarcanum replacement in consensus.

## 6. Mainnet approval checklist

- [ ] Soak HF9–HF12 on public testnet
- [ ] Wallet migrate drills and inactive-fund policy published
- [ ] Independent implementation review of HF10–12 rules
- [ ] Explicit acceptance of PoS residual (or PQ-stake RFC ready)
- [ ] Separate height proposal (not this document)

## 7. Residual risks

- Privacy path and historical chain: Shor-vulnerable.
- PoS coinbase remains classical until Phase-2 stake.
- Hard sunset freezes unmigrated funds after HF12.
- SLH signature size (~8 KiB) pressures fees and bandwidth.
- Phase-2 privacy is research; schedule is not a promise.
