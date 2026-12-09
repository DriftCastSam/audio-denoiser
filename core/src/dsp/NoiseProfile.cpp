#include "clipclean/dsp/NoiseProfile.hpp"

#include "clipclean/dsp/Stft.hpp"

#include <algorithm>
#include <cmath>
#include <complex>

namespace clipclean::dsp {

namespace {

constexpr std::size_t minFullyInsideFrames = 8;
constexpr float magnitudeEpsilon = 1e-9f;

std::vector<std::size_t> selectFrames(const Stft& stft, std::size_t numSamples,
                                      const std::vector<Region>& regions)
{
    const auto n = static_cast<std::int64_t>(stft.fftSize());
    const auto total = static_cast<std::int64_t>(numSamples);
    const std::size_t frameCount = stft.numFrames(numSamples);

    std::vector<Region> clipped;
    for (const auto& r : regions) {
        const Region c{std::clamp<std::int64_t>(r.start, 0, total),
                       std::clamp<std::int64_t>(r.end, 0, total)};
        if (c.length() > 0)
            clipped.push_back(c);
    }

    std::vector<std::size_t> inside;
    for (std::size_t m = 0; m < frameCount; ++m) {
        const std::int64_t s = stft.frameStart(m);
        for (const auto& r : clipped)
            if (r.start <= s && s + n <= r.end) {
                inside.push_back(m);
                break;
            }
    }
    if (inside.size() >= minFullyInsideFrames)
        return inside;

    std::vector<std::size_t> centred;
    for (std::size_t m = 0; m < frameCount; ++m) {
        const std::int64_t centre = stft.frameStart(m) + n / 2;
        for (const auto& r : clipped)
            if (r.start <= centre && centre < r.end) {
                centred.push_back(m);
                break;
            }
    }
    return centred;
}

} // namespace

void NoiseProfile::link()
{
    if (meanDb.size() < 2)
        return;
    const std::size_t bins = meanDb.front().size();
    const auto channels = static_cast<float>(meanDb.size());
    std::vector<float> mean(bins, 0.0f);
    std::vector<float> stdev(bins, 0.0f);
    for (std::size_t ch = 0; ch < meanDb.size(); ++ch)
        for (std::size_t k = 0; k < bins; ++k) {
            mean[k] += meanDb[ch][k] / channels;
            stdev[k] += stdDb[ch][k] / channels;
        }
    std::fill(meanDb.begin(), meanDb.end(), mean);
    std::fill(stdDb.begin(), stdDb.end(), stdev);
}

NoiseProfileResult computeNoiseProfile(const AudioBuffer& buffer,
                                       const std::vector<Region>& regions, std::size_t fftSize)
{
    NoiseProfileResult result;
    Stft stft(fftSize);
    const auto frames = selectFrames(stft, buffer.numFrames(), regions);
    if (frames.empty()) {
        result.warnings.emplace_back("Noise regions are too short for the FFT size");
        return result;
    }

    NoiseProfile profile;
    profile.fftSize = fftSize;
    profile.sampleRate = buffer.sampleRate();
    profile.framesUsed = frames.size();

    const std::size_t bins = stft.numBins();
    std::vector<std::complex<float>> spectrum(bins);
    std::vector<double> sum(bins);
    std::vector<double> sumSquares(bins);

    for (std::size_t ch = 0; ch < buffer.numChannels(); ++ch) {
        std::fill(sum.begin(), sum.end(), 0.0);
        std::fill(sumSquares.begin(), sumSquares.end(), 0.0);
        for (std::size_t m : frames) {
            stft.analyze(buffer.channel(ch), buffer.numFrames(), m, spectrum.data());
            for (std::size_t k = 0; k < bins; ++k) {
                const double db = 20.0 * std::log10(std::abs(spectrum[k]) + magnitudeEpsilon);
                sum[k] += db;
                sumSquares[k] += db * db;
            }
        }
        const auto count = static_cast<double>(frames.size());
        std::vector<float> mean(bins);
        std::vector<float> stdev(bins);
        for (std::size_t k = 0; k < bins; ++k) {
            const double mu = sum[k] / count;
            mean[k] = static_cast<float>(mu);
            stdev[k] =
                static_cast<float>(std::sqrt(std::max(0.0, sumSquares[k] / count - mu * mu)));
        }
        profile.meanDb.push_back(std::move(mean));
        profile.stdDb.push_back(std::move(stdev));
    }

    result.profile = std::move(profile);
    return result;
}

} // namespace clipclean::dsp
