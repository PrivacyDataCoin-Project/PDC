# PDC 3.3.8 (build 23)

**Status:** version bump prepared on `dev`. Publish tag / GitHub Release only after soak and operator sign-off.

**Planned tag:** `v3.3.8`  
**Base:** `dev` → `master` (after soak)  
**Previous release:** `v3.3.7` / build 22

## Compatibility

- **Wire / P2P:** HF8 min build stays **15** on mainnet and **11** on testnet. Build **23** remains compatible with release **22** peers.
- **No new hard-fork height** in this release.
- **Wallet GUI:** current `pdc_ui` continues to send legacy plaintext `pass` / `seed_password` fields. Those requests remain valid.
- **RPC `get_assets_list`:** existing `offset` + `count` paging used by Explorer (`count=100`) is unchanged. Optional `after_asset_id` is additive.
- **RPC `find_outs_in_recent_blocks`:** confirmed recent-block search is unchanged. Mempool scanning is skipped when the pool holds more than 512 transactions.

## Highlights

### Wallet passwords

- Optional canonical Base64 fields: `pass_base64`, `seed_pass_base64`, `seed_password_base64`.
- Legacy plaintext fields stay in place and are used when the Base64 field is omitted.
- JSON `null` or `[]` for password fields is rejected instead of being treated as omission.
- GUI password request/response paths no longer write those payloads to the success log.

### Assets and RPC

- `get_assets_list` accepts `after_asset_id` for cursor paging (`offset` must be 0, `count` must be 1..1000).
- LMDB/MDBX enumeration can start at a key, which the asset cursor uses.
- `find_outs_in_recent_blocks` skips a mempool scan above 512 transactions to bound daemon work.

### Packaging / CI

- Windows Qt packaging installs `qtserialport`.
- Windows installer keeps native-x64 targeting via Inno `x64os` (the 6.3 name of the previous `x64` identifier).
- Pull requests targeting `dev` or `master` run the all-platform build.
- CMake policy CMP0167 is propagated so bundled projects keep the same Boost lookup as the top-level tree.

### Dependencies

- `utils/JS` axios 1.20.0 → 1.22.0.
- `contrib/jwt-cpp` pin updated to v0.7.3 (non-recursive Base64 padding count).
- PDC-owned submodules (`pdc_ui`, miniupnp, RandomARQ, tor-connect) stay at their current `pdc`/`master` heads.
- `contrib/bitcoin-secp256k1` and `contrib/zeromq` stay at the current pins; a secp256k1 major bump is out of scope for this release.

## Operator notes

- No database resync is required.
- Public `get_assets_list` callers that request `count=0` now receive `BAD_ARG`. Explorer already pages with `count=100`.
- Tag and GitHub Release only after `dev` soak and all-platform CI are green.
