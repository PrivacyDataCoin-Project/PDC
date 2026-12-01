# Wallet, seed and recovery assessment

## Current PDC CLI/core wallet

- **Seed generation:** the default brainwallet seed size is 32 bytes
  (`src/currency_core/account.h:13-16`). The account creates random seed data,
  derives the spend secret with `keys_from_default`, then derives the view
  secret (`src/currency_core/account.cpp:44-55`;
  `src/crypto/crypto.cpp:89-115`).
- **Mnemonic recovery:** the code supports 25-word v1 and 26-word v2
  representations; v2 includes additional metadata/checksum semantics
  (`src/currency_core/account.cpp:69-111,141-167`). A future KDF/key version
  must not silently reinterpret these phrases or change existing deterministic
  recovery.
- **Seed password:** the optional seed-password path encrypts seed phrase
  bytes, but does not make the legacy wallet file format stronger. It uses
  the legacy password transform and stream cipher
  (`src/currency_core/account.cpp:63-91`).
- **Wallet-file encryption:** legacy versions use ChaCha8 with a random IV
  and a single unsalted `cn_fast_hash`, without authentication
  (`src/crypto/chacha8.h:49-62`). This branch now writes file version 1003:
  separate scrypt-derived keys, AES-256-GCM account-key data, and
  authenticated 64-KiB AES-GCM body records. Legacy files remain readable and
  are not rewritten merely by loading. An independent read-only source review
  found no concrete vulnerability, but this was not a formal cryptographic
  audit and supported-platform validation remains outstanding.
- **Seed password:** remains on the legacy password transform and
  unauthenticated encryption; the wallet-file change does not migrate seeds.
- **Wallet state and backups:** the keys file is not the whole wallet state.
  The wallet also maintains serialized state and a separate `.outkey2ki` file
  for pending key-image data (`src/wallet/wallet2.cpp:3288-3339`;
  `src/wallet/wallet2.h:152,220`). Migration/recovery tests must restore
  required auxiliary files, not only keys.
- **Watch-only and tracking recovery:** tracking seeds include the public
  address and view secret, with optional creation-time data
  (`src/currency_core/account.cpp:113-118`;
  `src/wallet/wallet2.cpp:3404-3429`). Treat these as privacy-sensitive
  secrets even when they do not carry spend authority.
- **Address and signing path:** output keys are derived using curve shared
  derivation and transaction secrets
  (`src/currency_core/currency_format_utils.cpp:1105-1132`;
  `src/crypto/crypto.cpp:176-238`). Spend authorization, ring/key-image
  processing, watch-only handling and multisig state use separate paths
  (`src/wallet/wallet2.cpp:1223-1272,4371-4446`;
  `src/wallet/wallet2.h:152,341,989`). No hardware-wallet integration or
  third-party signing assurance was established in this source review.

## Other wallet repositories

Authenticated source access was confirmed for `pdcwallet_ios`, `pdc_native_lib`
and `FFI`. A bounded review found that `pdc_native_lib/src/core/plain_wallet_api.cpp`
describes a skeleton with wallet core not yet connected and guarded chain
operations failing when `wallet2_ptr` is null (lines 1-14, 78-106, 129-180).
The mobile app manifest declares Flutter secure-storage and biometric
dependencies, but dependency declarations do not establish safe secret
storage. Full inspection of mobile storage call sites, native FFI secret
lifetime/validation, and platform-specific backup behavior remains incomplete;
see [repository inventory](repository-inventory.md).

## Safe migration properties

The wallet-file v4 format is wired into save/load, but there are no end-to-end
store/load fixtures, crash-interruption tests, legacy restore drills, automatic
conversion or independent cryptographic review. It is not a PQ key/address
migration and does not change seed recovery.

Any future local migration should:

1. Use a new explicit format/version with authenticated metadata, a reviewed
   AEAD, and a memory-hard password KDF with bounded parameters.
2. Keep legacy readers and seed/mnemonic compatibility until backups have
   been restored and independently verified.
3. Use crash-safe/atomic replacement, preserve a recoverable original backup,
   and make retries idempotent.
4. Test wrong passwords, corrupted/truncated files, interruption at each
   write step, watch-only/tracking wallets, multisig, auxiliary key-image
   state, and restore on supported platforms.
5. Never move on-chain funds automatically. A PQ output migration is a
   separate transaction that the wallet owner reviews and signs.

Focused encryption/stream tests and the remaining wallet-format validation
gaps are recorded in [test-report.md](test-report.md).
