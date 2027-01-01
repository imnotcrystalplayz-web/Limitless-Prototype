# LPENC v0.1

**Extension:** .lpenc  
**Implementation language:** C++20  
**Purpose:** encrypted recovery storage for the complete raw code of one DP.

LPENC stores the raw DP code as bytes. It does not translate, decode, normalize,
or reorder DP contents.

## Security

- AES-256-GCM encrypts and authenticates the payload.
- Every encryption uses a fresh 96-bit nonce from OpenSSL's secure random
  generator.
- The complete header, DP identifier, and key identifier are authenticated as
  associated data.
- A modified header or payload fails authenticated decryption.
- The 256-bit key is supplied by the LP integration layer and must come from
  LP's key-management service. The key is never embedded in the file.
- The key identifier tells LP which managed key to request during recovery.

## Binary layout

All integer fields are unsigned little-endian.

| Field | Size | Description |
|---|---:|---|
| Magic | 8 bytes | LPENC signature: `LPENC\0\r\n` |
| Version | 2 bytes | 1 for v0.1 |
| DP identifier length | 2 bytes | UTF-8 byte length |
| Key identifier length | 2 bytes | UTF-8 byte length |
| Nonce | 12 bytes | Fresh AES-GCM nonce |
| Ciphertext length | 8 bytes | Ciphertext plus 16-byte authentication tag |
| DP identifier | Variable | DP path, e.g. `cdp:user.seed.final` |
| Key identifier | Variable | LP key reference |
| Ciphertext + tag | Variable | Encrypted exact raw DP bytes |

The fixed header and both identifiers are authenticated as AES-GCM associated
data. The payload length must exactly match the remaining file length. Extra
trailing bytes are rejected.

## C++ API

Header: `lpenc/include/lpenc/lpenc.hpp`

- `encrypt(...)` creates an LPENC byte sequence.
- `inspect(...)` reads public metadata without decrypting.
- `decrypt(...)` authenticates the file and returns the exact original raw DP
  bytes only after successful verification.

## Build and test

Requires CMake 3.20+, a C++20 compiler, and OpenSSL 3.0+.

```sh
cmake -S lpenc -B build/lpenc -DCMAKE_BUILD_TYPE=Release
cmake --build build/lpenc --config Release
ctest --test-dir build/lpenc --output-on-failure
```

## Current scope

This is a C++ format and cryptographic-library prototype. It does not yet
implement LP's live key-management service, Agent authorization, immutable
storage, key rotation, or redundant recovery storage. Those are separate LP
components. The file format cannot protect against deletion or guarantee
recovery if every copy or its key is lost.
