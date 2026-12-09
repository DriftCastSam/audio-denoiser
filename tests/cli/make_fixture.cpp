#include "AudioIO.hpp"

#include <cmath>
#include <cstdio>
#include <numbers>
#include <random>
#include <string_view>

using clipclean::AudioBuffer;

namespace {

void addSine(AudioBuffer& b, double freq, double peakDb, std::size_t start)
{
    const double amp = std::pow(10.0, peakDb / 20.0);
    for (std::size_t ch = 0; ch < b.numChannels(); ++ch)
        for (std::size_t i = start; i < b.numFrames(); ++i)
            b.channel(ch)[i] +=
                static_cast<float>(amp * std::sin(2.0 * std::numbers::pi * freq *
                                                  static_cast<double>(i) / b.sampleRate()));
}

void addNoise(AudioBuffer& b, double rmsDb, std::uint32_t seed)
{
    std::mt19937 rng(seed);
    const double amp = std::pow(10.0, rmsDb / 20.0) * std::sqrt(3.0);
    for (std::size_t ch = 0; ch < b.numChannels(); ++ch)
        for (std::size_t i = 0; i < b.numFrames(); ++i)
            b.channel(ch)[i] +=
                static_cast<float>(amp * (static_cast<double>(rng()) / 4294967296.0 * 2.0 - 1.0));
}

} // namespace

// make_fixture tone|noisy <out.wav>
//   tone:  1 s stereo, 1 kHz at -6 dBFS peak
//   noisy: 3 s mono, white noise at -40 dBFS RMS, 1 kHz at -12 dBFS from 1 s on
int main(int argc, char** argv)
{
    if (argc != 3) {
        std::fputs("usage: make_fixture tone|noisy <out.wav>\n", stderr);
        return 1;
    }
    const std::string_view kind = argv[1];
    const double fs = 48000.0;

    AudioBuffer b;
    if (kind == "tone") {
        b = AudioBuffer(2, 48000, fs);
        addSine(b, 1000.0, -6.0, 0);
    } else if (kind == "noisy") {
        b = AudioBuffer(1, 3 * 48000, fs);
        addNoise(b, -40.0, 3);
        addSine(b, 1000.0, -12.0, 48000);
    } else {
        std::fputs("unknown fixture kind\n", stderr);
        return 1;
    }

    const auto error = clipclean::cli::writeWav(b, argv[2], clipclean::cli::OutputFormat::wavf32);
    if (!error.empty()) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return 2;
    }
    return 0;
}
