#pragma once

#include "clipclean/AudioBuffer.hpp"
#include "clipclean/Region.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace clipclean::dsp {

struct NoiseProfile {
    std::size_t fftSize = 0;
    double sampleRate = 0.0;
    std::size_t framesUsed = 0;
    // [channel][bin], statistics of 20*log10(|X| + eps).
    std::vector<std::vector<float>> meanDb;
    std::vector<std::vector<float>> stdDb;

    // Every channel replaced by the average over channels.
    void link();
};

struct NoiseProfileResult {
    std::optional<NoiseProfile> profile;
    std::vector<std::string> warnings;
};

// Uses the STFT frames that lie entirely inside a region. If there are fewer than 8 of those,
// frames whose centre lies inside a region are used as well.
NoiseProfileResult computeNoiseProfile(const AudioBuffer& buffer,
                                       const std::vector<Region>& regions, std::size_t fftSize);

} // namespace clipclean::dsp
