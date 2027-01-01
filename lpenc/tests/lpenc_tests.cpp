#include "lpenc/lpenc.hpp"

#include <cstdlib>
#include <iostream>
#include <string>

namespace {

void require(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(1);
    }
}

template <typename Function>
void require_error(Function&& function, const char* message) {
    try {
        function();
    } catch (const lpenc::Error&) {
        return;
    }
    require(false, message);
}

} // namespace

int main() {
    lpenc::Key key{};
    key.fill(0x37);

    const std::string raw_text = std::string("cdp:user.seed.final\0\xffraw-data", 30);
    const lpenc::Bytes raw(raw_text.begin(), raw_text.end());

    const auto file = lpenc::encrypt("cdp:user.seed.final", "lp-key-test-01", raw, key);
    const auto metadata = lpenc::inspect(file);
    require(metadata.version == lpenc::format_version, "version is preserved");
    require(metadata.dp_identifier == "cdp:user.seed.final", "DP identifier is preserved");
    require(metadata.key_id == "lp-key-test-01", "key identifier is preserved");

    const auto restored = lpenc::decrypt(file, key);
    require(restored.raw_dp_code == raw, "raw DP bytes round-trip exactly");

    auto changed_payload = file;
    changed_payload.back() ^= 0x01;
    require_error([&] { (void)lpenc::decrypt(changed_payload, key); },
                  "tampered payload is rejected");

    lpenc::Key wrong_key{};
    wrong_key.fill(0x38);
    require_error([&] { (void)lpenc::decrypt(file, wrong_key); },
                  "wrong key is rejected");

    auto trailing_byte = file;
    trailing_byte.push_back(0);
    require_error([&] { (void)lpenc::decrypt(trailing_byte, key); },
                  "trailing bytes are rejected");

    const lpenc::Bytes empty;
    const auto empty_file = lpenc::encrypt("cdp:empty", "key-1", empty, key);
    require(lpenc::decrypt(empty_file, key).raw_dp_code.empty(),
            "empty raw DP payload round-trips");

    std::cout << "All LPENC tests passed.\n";
    return 0;
}
