#pragma once

#include <string_view>

namespace limitless {

inline constexpr std::string_view version = "0.1.0";

struct PrototypeGuarantees {
    bool lossless;
    bool arbitrary_bytes;
};

} // namespace limitless
