#pragma once

#include <cstddef>

namespace clipclean::dsp {

// Moving average of width 2 * radius + 1. Near the edges the average covers only the samples
// that exist, so a constant input stays constant.
void boxSmooth(const float* in, float* out, std::size_t n, std::size_t radius);

} // namespace clipclean::dsp
