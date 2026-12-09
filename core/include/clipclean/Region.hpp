#pragma once

#include <cstdint>

namespace clipclean {

// Sample frames, [start, end).
struct Region {
    std::int64_t start = 0;
    std::int64_t end = 0;

    std::int64_t length() const noexcept { return end > start ? end - start : 0; }

    friend bool operator==(const Region&, const Region&) = default;
};

} // namespace clipclean
