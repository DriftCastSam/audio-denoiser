#include "clipclean/dsp/Smoothing.hpp"

#include <algorithm>
#include <vector>

namespace clipclean::dsp {

void boxSmooth(const float* in, float* out, std::size_t n, std::size_t radius)
{
    if (radius == 0) {
        std::copy(in, in + n, out);
        return;
    }
    std::vector<double> prefix(n + 1, 0.0);
    for (std::size_t i = 0; i < n; ++i)
        prefix[i + 1] = prefix[i] + in[i];
    for (std::size_t i = 0; i < n; ++i) {
        const std::size_t lo = i > radius ? i - radius : 0;
        const std::size_t hi = std::min(n, i + radius + 1);
        out[i] = static_cast<float>((prefix[hi] - prefix[lo]) / static_cast<double>(hi - lo));
    }
}

} // namespace clipclean::dsp
