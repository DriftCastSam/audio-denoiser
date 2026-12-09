#pragma once

#include "clipclean/AudioBuffer.hpp"

#include <cstddef>
#include <optional>
#include <vector>

namespace clipclean {

struct Analysis {
    double durationSeconds = 0.0;
    double sampleRate = 0.0;
    std::size_t numChannels = 0;
    std::size_t numFrames = 0;
    std::vector<double> samplePeakDbfs; // per channel, -inf for silence
    double truePeakDbtp = 0.0;
    double rmsDbfs = 0.0; // all channels together
    std::optional<double> integratedLufs;
    std::size_t clippedSamples = 0; // |x| >= 1
    std::vector<double> dcOffset;   // per channel, linear
};

Analysis analyze(const AudioBuffer& buffer);

double samplePeakDbfs(const AudioBuffer& buffer);
double rmsDbfs(const AudioBuffer& buffer);

} // namespace clipclean
