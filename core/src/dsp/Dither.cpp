#include "clipclean/dsp/Dither.hpp"

#include <algorithm>
#include <cmath>
#include <random>

namespace clipclean::dsp {

std::vector<std::vector<std::int32_t>> quantizeTpdf(const AudioBuffer& buffer, int bits,
                                                    std::uint32_t seed)
{
    const double fullScale = std::ldexp(1.0, bits - 1) - 1.0;
    // std::uniform_real_distribution differs between standard libraries; scaling the raw
    // engine output keeps files identical on every platform.
    std::mt19937 rng(seed);
    const auto uniform = [&rng] { return static_cast<double>(rng()) / 4294967296.0; };

    std::vector<std::vector<std::int32_t>> out(buffer.numChannels(),
                                               std::vector<std::int32_t>(buffer.numFrames()));
    for (std::size_t i = 0; i < buffer.numFrames(); ++i)
        for (std::size_t ch = 0; ch < buffer.numChannels(); ++ch) {
            const double v = buffer.channel(ch)[i] * fullScale + uniform() - uniform();
            const double q = std::clamp(std::round(v), -fullScale - 1.0, fullScale);
            out[ch][i] = static_cast<std::int32_t>(q);
        }
    return out;
}

} // namespace clipclean::dsp
