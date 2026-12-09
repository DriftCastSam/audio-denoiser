#pragma once

#include "clipclean/AudioBuffer.hpp"

#include <cstdint>
#include <vector>

namespace clipclean::dsp {

// Quantizes to signed integers of the given bit depth with TPDF dither (two uniform values of
// one LSB each). Full scale is 2^(bits-1) - 1, and results are clamped to the integer range.
// The same seed gives the same output.
std::vector<std::vector<std::int32_t>> quantizeTpdf(const AudioBuffer& buffer, int bits,
                                                    std::uint32_t seed = 1);

} // namespace clipclean::dsp
