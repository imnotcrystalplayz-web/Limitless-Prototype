#pragma once

#include <array>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace lpenc {

inline constexpr std::uint16_t format_version = 1;
using Key = std::array<std::uint8_t, 32>;
using Bytes = std::vector<std::uint8_t>;

struct Metadata {
    std::uint16_t version;
    std::string dp_identifier;
    std::string key_id;
};

struct DecryptedDp {
    std::string dp_identifier;
    std::string key_id;
    Bytes raw_dp_code;
};

class Error : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// The key must be obtained from LP's key-management service.
// Each call creates a fresh cryptographically secure nonce.
Bytes encrypt(const std::string& dp_identifier,
              const std::string& key_id,
              const Bytes& raw_dp_code,
              const Key& key);

// Reads public metadata. This does not authenticate the file or decrypt data.
Metadata inspect(const Bytes& file);

// Authenticates the complete header and ciphertext before returning plaintext.
DecryptedDp decrypt(const Bytes& file, const Key& key);

} // namespace lpenc
