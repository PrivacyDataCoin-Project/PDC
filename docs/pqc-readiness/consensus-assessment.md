# Consensus and upgrade-safety assessment

## Scope

Source review of the PDC checkout at `02d81c42949906b26f408544e65d9f4a1efba299`.
No consensus code was changed by this PQ research work. This is not a
consensus sign-off: tests, historical fixtures, binary/network configuration,
and database-engine behavior were not exhaustively verified.

## Existing upgrade and validation rules

- Hard-fork activation for height `h` is `h > configured_height`, not
  `h >= configured_height` (`src/currency_core/core_runtime_config.h:42-47`).
  Mainnet HF1-HF4 constants are 20/40/60/100; testnet HF1-HF3 are 0 and HF4
  is 100; HF5-HF7 are 1199 and HF8 is 50000 on mainnet / 15000 on testnet
  (`src/currency_core/currency_config.h:284-313`).
- Block major version selection changes at fork boundaries
  (`src/currency_core/core_runtime_config.h:74-84`). Validation rejects
  unsupported major/minor versions and has fork-specific paths
  (`src/currency_core/blockchain_storage.cpp:7650-7692`).
- Transaction version 1 is pre-HF4 and version 2 post-HF4
  (`src/currency_core/currency_config.h:34-37`). Post-HF4 PoS uses
  Zarcanum transaction inputs; older PoS uses the legacy input form
  (`src/currency_core/blockchain_storage.cpp:6574-6594,6727-6790`).
- DB compatibility is separately versioned and supports only specific
  migrations; other major-version mismatches can reinitialize the DB.
  Examples include mainnet 93/94-to-95 and testnet 95-to-96, plus a
  per-block global-index migration
  (`src/currency_core/blockchain_storage.cpp:305-454`).

## PoW, PoS and quantum relevance

- PDC's local PoW path creates a 43-byte RandomARQ blob with a 32-bit nonce at
  offset 39 and an epoch seed derived for RandomARQ
  (`src/currency_core/currency_config.h:77-80`;
  `src/currency_core/basic_pow_helpers.cpp:170-187`). The target predicate
  checks the high 64 bits and source comments identify it as XMRig-compatible
  (`src/currency_core/difficulty.cpp:115-127`). This is source evidence of
  intended `rx/arq` compatibility, not an external XMRig integration test.
- Main-chain non-genesis PoW rejects nonce values above `UINT32_MAX` and
  verifies the 64-bit target; the source notes that chains using only the
  legacy predicate require a wipe/resync
  (`src/currency_core/blockchain_storage.cpp:7113-7137`). That is an existing
  compatibility constraint, not a PQ change made on this branch.
- The PoS path selects pre-/post-HF4 validation from block height and verifies
  Zarcanum on the main-chain path
  (`src/currency_core/blockchain_storage.cpp:6727-6790`). RandomARQ PoW does
  not protect Zarcanum from a future Shor-capable adversary.
- Generic quantum search may affect hash-based PoW economics, but does not
  break deterministic verification in the way Shor threatens curve-based
  stake proofs and authorizations. No mining algorithm change is recommended
  as a substitute for redesigning curve-based PoS.

## Migration and testnet gates

1. Keep all chain database work on disposable copies. Test every supported
   network/database version for upgrade, interruption/restart, fallback to
   reindex/resync, and preservation of canonical block history. Do not promise
   an in-place automatic database migration without such tests.
2. Test exact hard-fork boundary heights (`configured_height` and
   `configured_height + 1`), old and new block/transaction versions, and
   mixed-version nodes before any testnet proposal.
3. Exercise old-chain resync requirements, legacy and Zarcanum PoS, alternate
   chain/reorg validation, duplicate stake/key-image rejection, and block
   verification determinism.
4. Add XMRig blob/nonce/target test vectors and compare against a pinned XMRig
   release. The source layout alone does not establish miner compatibility.
5. Apply strict bounds to new transaction, proof, CPU and memory work before
   expensive verification; benchmark worst-case valid and malformed inputs.

The source contains a TODO concerning alternate-chain PoS miner-transaction
validation (`src/currency_core/blockchain_storage.cpp:6760-6764`). Treat
alt-chain/reorg validation as an explicit test requirement; this review did
not demonstrate a consensus exploit.

## Test evidence and limits

The targeted crypto/hash/unit suites passed as recorded in
[test-report.md](test-report.md), but `coretests` did not complete. Therefore
the behavior described above is source-inspected, not demonstrated by a full
consensus regression suite. No consensus activation, transaction format, PoW
rule, PoS rule, or chain database migration was introduced on branch `pqc`.
