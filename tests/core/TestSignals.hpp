#pragma once

#include "clipclean/AudioBuffer.hpp"

#include <cmath>
#include <complex>
#include <cstdint>
#include <numbers>
#include <random>

namespace testsig {

using clipclean::AudioBuffer;

inline std::size_t seconds(double s, double fs)
{
    return static_cast<std::size_t>(std::llround(s * fs));
}

// Uniform white noise scaled to the given RMS level in dBFS. Uniform in [-a, a] has RMS a/sqrt(3).
inline void addWhiteNoise(AudioBuffer& b, double rmsDb, std::uint32_t seed)
{
    std::mt19937 rng(seed);
    const double amp = std::pow(10.0, rmsDb / 20.0) * std::sqrt(3.0);
    for (std::size_t ch = 0; ch < b.numChannels(); ++ch)
        for (std::size_t i = 0; i < b.numFrames(); ++i) {
            const double u = static_cast<double>(rng()) / 4294967296.0 * 2.0 - 1.0;
            b.channel(ch)[i] += static_cast<float>(amp * u);
        }
}

// Paul Kellet's economy pink filter on uniform white noise.
inline void addPinkNoise(AudioBuffer& b, double amplitude, std::uint32_t seed)
{
    std::mt19937 rng(seed);
    for (std::size_t ch = 0; ch < b.numChannels(); ++ch) {
        double b0 = 0, b1 = 0, b2 = 0;
        for (std::size_t i = 0; i < b.numFrames(); ++i) {
            const double w = static_cast<double>(rng()) / 4294967296.0 * 2.0 - 1.0;
            b0 = 0.99765 * b0 + w * 0.0990460;
            b1 = 0.96300 * b1 + w * 0.2965164;
            b2 = 0.57000 * b2 + w * 1.0526913;
            b.channel(ch)[i] += static_cast<float>(amplitude * (b0 + b1 + b2 + w * 0.1848));
        }
    }
}

inline void addSine(AudioBuffer& b, double freq, double peakDb, std::size_t start, std::size_t end)
{
    const double amp = std::pow(10.0, peakDb / 20.0);
    for (std::size_t ch = 0; ch < b.numChannels(); ++ch)
        for (std::size_t i = start; i < end && i < b.numFrames(); ++i)
            b.channel(ch)[i] +=
                static_cast<float>(amp * std::sin(2.0 * std::numbers::pi * freq *
                                                  static_cast<double>(i) / b.sampleRate()));
}

inline double energyDb(const AudioBuffer& b, std::size_t ch, std::size_t start, std::size_t end)
{
    double sum = 0.0;
    for (std::size_t i = start; i < end; ++i)
        sum += static_cast<double>(b.channel(ch)[i]) * b.channel(ch)[i];
    return 10.0 * std::log10(sum / static_cast<double>(end - start));
}

// Level of one frequency over [start, end) in dB, single DFT bin.
inline double toneDb(const AudioBuffer& b, std::size_t ch, double freq, std::size_t start,
                     std::size_t end)
{
    std::complex<double> acc = 0.0;
    const double w = 2.0 * std::numbers::pi * freq / b.sampleRate();
    for (std::size_t i = start; i < end; ++i)
        acc += static_cast<double>(b.channel(ch)[i]) * std::polar(1.0, -w * static_cast<double>(i));
    return 20.0 * std::log10(2.0 * std::abs(acc) / static_cast<double>(end - start));
}

} // namespace testsig
