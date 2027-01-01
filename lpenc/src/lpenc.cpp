#include "lpenc/lpenc.hpp"

#include <algorithm>
#include <climits>
#include <cstring>
#include <limits>
#include <memory>
#include <utility>
#include <openssl/evp.h>
#include <openssl/rand.h>

namespace lpenc {
namespace {

constexpr std::array<std::uint8_t, 8> magic{
    'L', 'P', 'E', 'N', 'C', 0, '\r', '\n'
};
constexpr std::size_t nonce_size = 12;
constexpr std::size_t tag_size = 16;
constexpr std::size_t fixed_header_size = 8 + 2 + 2 + 2 + nonce_size + 8;
constexpr std::size_t max_update_size = static_cast<std::size_t>(INT_MAX);

using CipherContext = std::unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)>;

void append_u16(Bytes& out, std::uint16_t value) {
    out.push_back(static_cast<std::uint8_t>(value));
    out.push_back(static_cast<std::uint8_t>(value >> 8));
}

void append_u64(Bytes& out, std::uint64_t value) {
    for (unsigned int i = 0; i < 8; ++i) {
        out.push_back(static_cast<std::uint8_t>(value >> (i * 8)));
    }
}

std::uint16_t read_u16(const Bytes& data, std::size_t offset) {
    return static_cast<std::uint16_t>(data[offset]) |
           static_cast<std::uint16_t>(static_cast<std::uint16_t>(data[offset + 1]) << 8);
}

std::uint64_t read_u64(const Bytes& data, std::size_t offset) {
    std::uint64_t value = 0;
    for (unsigned int i = 0; i < 8; ++i) {
        value |= static_cast<std::uint64_t>(data[offset + i]) << (i * 8);
    }
    return value;
}

void append_string(Bytes& out, const std::string& value) {
    out.insert(out.end(), value.begin(), value.end());
}

struct Parsed {
    Metadata metadata;
    std::array<std::uint8_t, nonce_size> nonce{};
    std::size_t payload_offset = 0;
};

Parsed parse(const Bytes& file) {
    if (file.size() < fixed_header_size) {
        throw Error("Invalid LPENC header");
    }
    if (!std::equal(magic.begin(), magic.end(), file.begin())) {
        throw Error("Invalid LPENC signature");
    }

    const auto version = read_u16(file, 8);
    if (version != format_version) {
        throw Error("Unsupported LPENC version");
    }

    const std::size_t dp_length = read_u16(file, 10);
    const std::size_t key_length = read_u16(file, 12);
    const std::uint64_t cipher_length_u64 = read_u64(file, 26);
    if (cipher_length_u64 > std::numeric_limits<std::size_t>::max()) {
        throw Error("LPENC payload length is too large");
    }
    const std::size_t cipher_length = static_cast<std::size_t>(cipher_length_u64);

    if (dp_length == 0 || key_length == 0) {
        throw Error("Missing LPENC identifier");
    }
    if (dp_length > file.size() - fixed_header_size ||
        key_length > file.size() - fixed_header_size - dp_length) {
        throw Error("Invalid LPENC identifier lengths");
    }

    const std::size_t payload_offset = fixed_header_size + dp_length + key_length;
    if (cipher_length < tag_size || payload_offset > file.size() ||
        cipher_length != file.size() - payload_offset) {
        throw Error("Invalid LPENC payload length");
    }

    Parsed parsed;
    parsed.metadata.version = version;
    parsed.metadata.dp_identifier.assign(
        file.begin() + static_cast<std::ptrdiff_t>(fixed_header_size),
        file.begin() + static_cast<std::ptrdiff_t>(fixed_header_size + dp_length));
    parsed.metadata.key_id.assign(
        file.begin() + static_cast<std::ptrdiff_t>(fixed_header_size + dp_length),
        file.begin() + static_cast<std::ptrdiff_t>(payload_offset));
    std::copy_n(file.begin() + 14, nonce_size, parsed.nonce.begin());
    parsed.payload_offset = payload_offset;
    return parsed;
}

void check_openssl(int result, const char* message) {
    if (result != 1) {
        throw Error(message);
    }
}

} // namespace

Bytes encrypt(const std::string& dp_identifier,
              const std::string& key_id,
              const Bytes& raw_dp_code,
              const Key& key) {
    if (dp_identifier.empty() || dp_identifier.size() > UINT16_MAX) {
        throw Error("Invalid DP identifier length");
    }
    if (key_id.empty() || key_id.size() > UINT16_MAX) {
        throw Error("Invalid LP key identifier length");
    }
    if (raw_dp_code.size() > std::numeric_limits<std::uint64_t>::max() - tag_size) {
        throw Error("Raw DP code is too large");
    }

    std::array<std::uint8_t, nonce_size> nonce{};
    check_openssl(RAND_bytes(nonce.data(), static_cast<int>(nonce.size())),
                  "Secure nonce generation failed");

    const std::uint64_t cipher_length =
        static_cast<std::uint64_t>(raw_dp_code.size()) + tag_size;

    Bytes header;
    header.reserve(fixed_header_size + dp_identifier.size() + key_id.size());
    header.insert(header.end(), magic.begin(), magic.end());
    append_u16(header, format_version);
    append_u16(header, static_cast<std::uint16_t>(dp_identifier.size()));
    append_u16(header, static_cast<std::uint16_t>(key_id.size()));
    header.insert(header.end(), nonce.begin(), nonce.end());
    append_u64(header, cipher_length);
    append_string(header, dp_identifier);
    append_string(header, key_id);

    CipherContext context(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);
    if (!context) {
        throw Error("Could not allocate encryption context");
    }
    check_openssl(EVP_EncryptInit_ex(context.get(), EVP_aes_256_gcm(), nullptr, nullptr, nullptr),
                  "AES-256-GCM initialization failed");
    check_openssl(EVP_CIPHER_CTX_ctrl(context.get(), EVP_CTRL_GCM_SET_IVLEN,
                                      static_cast<int>(nonce.size()), nullptr),
                  "Could not set AES-GCM nonce length");
    check_openssl(EVP_EncryptInit_ex(context.get(), nullptr, nullptr, key.data(), nonce.data()),
                  "AES-256-GCM key setup failed");

    int written = 0;
    check_openssl(EVP_EncryptUpdate(context.get(), nullptr, &written,
                                    header.data(), static_cast<int>(header.size())),
                  "LPENC header authentication failed");

    Bytes ciphertext(raw_dp_code.size() + tag_size);
    std::size_t input_offset = 0;
    std::size_t output_offset = 0;
    while (input_offset < raw_dp_code.size()) {
        const auto chunk = std::min(max_update_size, raw_dp_code.size() - input_offset);
        int chunk_written = 0;
        check_openssl(EVP_EncryptUpdate(
                          context.get(), ciphertext.data() + output_offset, &chunk_written,
                          raw_dp_code.data() + input_offset, static_cast<int>(chunk)),
                      "LPENC encryption failed");
        input_offset += chunk;
        output_offset += static_cast<std::size_t>(chunk_written);
    }

    int final_written = 0;
    check_openssl(EVP_EncryptFinal_ex(context.get(), ciphertext.data() + output_offset,
                                      &final_written),
                  "LPENC encryption finalization failed");
    output_offset += static_cast<std::size_t>(final_written);
    ciphertext.resize(output_offset + tag_size);
    check_openssl(EVP_CIPHER_CTX_ctrl(context.get(), EVP_CTRL_GCM_GET_TAG,
                                      static_cast<int>(tag_size),
                                      ciphertext.data() + output_offset),
                  "Could not create LPENC authentication tag");

    header.insert(header.end(), ciphertext.begin(), ciphertext.end());
    return header;
}

Metadata inspect(const Bytes& file) {
    return parse(file).metadata;
}

DecryptedDp decrypt(const Bytes& file, const Key& key) {
    const Parsed parsed = parse(file);
    const std::size_t cipher_length = file.size() - parsed.payload_offset;
    const std::size_t encrypted_length = cipher_length - tag_size;
    const auto* tag = file.data() + file.size() - tag_size;

    CipherContext context(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);
    if (!context) {
        throw Error("Could not allocate decryption context");
    }
    check_openssl(EVP_DecryptInit_ex(context.get(), EVP_aes_256_gcm(), nullptr, nullptr, nullptr),
                  "AES-256-GCM initialization failed");
    check_openssl(EVP_CIPHER_CTX_ctrl(context.get(), EVP_CTRL_GCM_SET_IVLEN,
                                      static_cast<int>(nonce_size), nullptr),
                  "Could not set AES-GCM nonce length");
    check_openssl(EVP_DecryptInit_ex(context.get(), nullptr, nullptr, key.data(),
                                     parsed.nonce.data()),
                  "AES-256-GCM key setup failed");

    int written = 0;
    check_openssl(EVP_DecryptUpdate(context.get(), nullptr, &written, file.data(),
                                    static_cast<int>(parsed.payload_offset)),
                  "LPENC header authentication setup failed");

    Bytes plaintext(encrypted_length + 16);
    std::size_t input_offset = 0;
    std::size_t output_offset = 0;
    while (input_offset < encrypted_length) {
        const auto chunk = std::min(max_update_size, encrypted_length - input_offset);
        int chunk_written = 0;
        check_openssl(EVP_DecryptUpdate(
                          context.get(), plaintext.data() + output_offset, &chunk_written,
                          file.data() + parsed.payload_offset + input_offset,
                          static_cast<int>(chunk)),
                      "LPENC decryption failed");
        input_offset += chunk;
        output_offset += static_cast<std::size_t>(chunk_written);
    }

    check_openssl(EVP_CIPHER_CTX_ctrl(context.get(), EVP_CTRL_GCM_SET_TAG,
                                      static_cast<int>(tag_size), const_cast<std::uint8_t*>(tag)),
                  "Could not set LPENC authentication tag");
    int final_written = 0;
    if (EVP_DecryptFinal_ex(context.get(), plaintext.data() + output_offset,
                            &final_written) != 1) {
        throw Error("LPENC authentication failed: file is corrupted or key is incorrect");
    }
    output_offset += static_cast<std::size_t>(final_written);
    plaintext.resize(output_offset);

    return DecryptedDp{
        parsed.metadata.dp_identifier,
        parsed.metadata.key_id,
        std::move(plaintext)
    };
}

} // namespace lpenc
