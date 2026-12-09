#pragma once

#include "clipclean/AudioBuffer.hpp"

#include <optional>

namespace clipclean::dsp {

struct LoudnessMeasurement {
    // BS.1770 gated integrated loudness. Empty when the clip is shorter than one 400 ms block
    // or entirely below the absolute gate.
    std::optional<double> integratedLufs;
    // K-weighted loudness of the whole clip without gating. Only measured for clips shorter
    // than one 400 ms block, and empty for digital silence.
    std::optional<double> ungatedLufs;
    // Maximum over channels, 4x oversampled. -inf for silence.
    double truePeakDbtp = 0.0;
};

LoudnessMeasurement measureLoudness(const AudioBuffer& buffer);

} // namespace clipclean::dsp
