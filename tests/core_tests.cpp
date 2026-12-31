#include "limitless/core.hpp"

#include <cassert>

int main() {
    assert(limitless::version == "0.1.0");

    const limitless::PrototypeGuarantees guarantees{
        .lossless = false,
        .arbitrary_bytes = false,
    };
    assert(!guarantees.lossless);
    assert(!guarantees.arbitrary_bytes);
    return 0;
}
