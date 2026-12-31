# Test data and validation

Use small synthetic fixtures checked into the repository. Keep large datasets out of Git.

Required validation includes:

- Empty input
- Single-byte input
- Repeated patterns
- Random-looking bytes
- Large inputs
- Corrupted or truncated data
- Encode/decode round-trip equality

A successful round trip must compare reconstructed bytes with the original bytes.
