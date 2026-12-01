# Performance and scalability report

## Measurements

An isolated ML-DSA test prototype exists, but no PQ transaction implementation or PDC benchmark has been run. There are no measured signing, verification, transaction, block, RAM, disk, synchronization or bandwidth deltas. See the [test report](test-report.md) for build and test status. Any numerical PQ impact would currently be speculative.

## Reproducible comparison plan

1. Record baseline and experimental commit IDs, host CPU/RAM, OS, compiler and flags, dependencies, build mode, and cryptographic parameter sets.
2. Use identical deterministic test vectors and repeated, fixed workload sizes. Separate key generation, signing, verification and proof generation/verification.
3. Measure median and spread for latency/throughput, CPU time, peak RSS, key/signature/proof sizes and serialized transaction sizes.
4. Construct and validate representative transactions at the same ring/input/output counts. Measure full validation, relay bytes, mempool/block bytes, storage growth and sync time.
5. Benchmark cold and warm caches, single-thread and configured parallel validation, and worst-case permitted inputs. Include malformed inputs to test early rejection and DoS behavior.
6. Use offline harnesses. Do not depend on remote daemon, wallet files, network endpoints or operator keys. Keep benchmark code outside consensus production targets.
7. Run on each supported release platform before any compatibility claim; report that release CI coverage is not equivalent to benchmark coverage.

The existing performance executable was not run and no benchmark figures are claimed. `tests/performance_tests/main.cpp:36-92,127` calls `test_plain_wallet()` unconditionally; that function opens a wallet file (`test_restored_2.zan`, password string `111`), sets a hard-coded remote RPC endpoint (`195.201.107.230:33336`), polls wallet status, and attempts to load a Windows-local asset request. This is unsafe to execute during an audit because it may interact with an external service and local wallet material. Most crypto/transaction benchmark calls are commented out (`main.cpp:145-198`), and the executable was not present in the configured build output. It is not a reliable safe headless baseline harness. Any future benchmark should be self-contained, offline, auditable and reproducible.
