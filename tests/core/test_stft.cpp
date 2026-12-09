#include "TestSignals.hpp"
#include "clipclean/Chain.hpp"
#include "clipclean/dsp/Stft.hpp"
#include "clipclean/ops/Denoise.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <vector>

using namespace clipclean;

namespace {

float maxAbsDiff(const float* a, const float* b, std::size_t n)
{
    float d = 0.0f;
    for (std::size_t i = 0; i < n; ++i)
        d = std::max(d, std::abs(a[i] - b[i]));
    return d;
}

} // namespace

TEST_CASE("STFT analysis then synthesis reconstructs the input")
{
    const std::size_t fft = GENERATE(1024u, 2048u, 4096u);
    const std::size_t length = GENERATE_COPY(std::size_t{1}, fft / 2, fft, 3 * fft + 7);
    CAPTURE(fft, length);

    AudioBuffer in(1, length, 48000.0);
    testsig::addWhiteNoise(in, -6.0, 7);

    dsp::Stft stft(fft);
    std::vector<std::complex<float>> spectrum(stft.numBins());
    std::vector<double> acc(length, 0.0);
    for (std::size_t m = 0; m < stft.numFrames(length); ++m) {
        stft.analyze(in.channel(0), length, m, spectrum.data());
        stft.synthesizeAdd(spectrum.data(), m, acc.data(), length);
    }
    std::vector<float> out(length);
    stft.finish(acc.data(), length, out.data());

    REQUIRE(maxAbsDiff(in.channel(0), out.data(), length) < 1e-5f);
}

TEST_CASE("STFT puts a bin-centred sine in its bin")
{
    const std::size_t fft = 2048;
    const double fs = 48000.0;
    const std::size_t bin = 100;
    AudioBuffer in(1, 4 * fft, fs);
    testsig::addSine(in, static_cast<double>(bin) * fs / static_cast<double>(fft), 0.0, 0,
                     in.numFrames());

    dsp::Stft stft(fft);
    std::vector<std::complex<float>> spectrum(stft.numBins());
    stft.analyze(in.channel(0), in.numFrames(), 6, spectrum.data());

    const auto loudest = std::max_element(spectrum.begin(), spectrum.end(),
                                          [](auto a, auto b) { return std::abs(a) < std::abs(b); });
    REQUIRE(static_cast<std::size_t>(loudest - spectrum.begin()) == bin);
}

TEST_CASE("Denoise with zero reduction is the identity")
{
    const std::size_t fft = GENERATE(1024u, 2048u, 4096u);
    const std::size_t length = GENERATE_COPY(std::size_t{1}, fft / 2, fft, 3 * fft + 7);
    CAPTURE(fft, length);

    AudioBuffer in(2, length, 48000.0);
    testsig::addWhiteNoise(in, -6.0, 11);

    DenoiseOp op;
    op.params.reductionDb = 0.0;
    op.params.fftSize = fft;
    op.params.noiseRegions = {{0, static_cast<std::int64_t>(length)}};
    const auto result = op.process(in, {});

    REQUIRE(result.buffer.numFrames() == length);
    for (std::size_t ch = 0; ch < 2; ++ch)
        REQUIRE(maxAbsDiff(in.channel(ch), result.buffer.channel(ch), length) < 1e-5f);
}
