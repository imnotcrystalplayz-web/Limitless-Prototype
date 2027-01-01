# LPENC v0.1

**Extension:** .lpenc  
**Purpose:** encrypted recovery storage for the complete raw code of one DP.

LPENC stores the raw DP code as bytes. It does not translate, decode, normalize,
or reorder the DP contents.

## Security model

- Payload encryption and authentication use AES-256-GCM.
- Each encryption creates a fresh 96-bit nonce using the operating system's
  cryptographically secure random source.
- The complete header, DP identifier, and key identifier are authenticated as
  associated data.
- A modified header or payload fails authenticated decryption.
- The caller must obtain a 32-byte key from LP's key-management service.
- The key identifier selects the appropriate LP-managed key during recovery;
  the key itself is never stored in the file.

The prototype does not implement LP's key-management service, access control,
immutable storage, replication, or key rotation. Those are separate system
components. A .lpenc file alone cannot guarantee availability if its key is
lost, nor can a file format prevent an external storage operator from deleting
the file.

## Binary layout

All integer fields are unsigned little-endian.

| Field | Size | Description |
|---|---:|---|
| Magic | 8 bytes | LPENC signature |
| Version | 2 bytes | 1 for v0.1 |
| DP identifier length | 2 bytes | UTF-8 byte length |
| Key identifier length | 2 bytes | UTF-8 byte length |
| Nonce | 12 bytes | Fresh AES-GCM nonce |
| Ciphertext length | 8 bytes | Encrypted payload length including 16-byte tag |
| DP identifier | Variable | UTF-8 DP path |
| Key identifier | Variable | UTF-8 LP key reference |
| Ciphertext + tag | Variable | AES-256-GCM output containing the exact raw DP bytes |

The bytes from the start of the file through the key identifier form the
AES-GCM associated data. The ciphertext length must exactly match the remaining
file length; trailing bytes are rejected.

## Rust API

The limitless_core::lpenc module provides:

- encrypt(dp_identifier, key_id, raw_dp_code, key) — creates an LPENC byte
  sequence.
- inspect(file) — reads public metadata without decrypting.
- decrypt(file, key) — authenticates and decrypts, returning the exact raw DP
  bytes only after verification succeeds.

The key is passed in by the LP integration layer. Do not hard-code keys, commit
keys to source control, log them, or store them alongside .lpenc files.

## Current scope

This is a format and cryptographic-library prototype. It does not yet connect
to a live LP key manager or agent scheduler, and it does not itself make saved
files immutable. Production deployment needs key lifecycle controls, access
authorization, secure key backup/recovery, and write-once/versioned storage.
