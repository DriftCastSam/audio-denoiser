#include "clipclean/dsp/Stft.hpp"

#include <pocketfft_hdronly.h>

#include <cmath>
#include <numbers>

namespace clipclean::dsp {

struct Stft::Plan {
    explicit Plan(std::size_t n) : real(n) {}
    pocketfft::detail::pocketfft_r<float> real;
};

Stft::Stft(std::size_t fftSize)
    : n_(fftSize), window_(fftSize), windowSquareSum_(fftSize / 4, 0.0), scratch_(fftSize),
      plan_(std::make_unique<Plan>(fftSize))
{
    for (std::size_t i = 0; i < n_; ++i) {
        const double phase =
            2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(n_);
        window_[i] = static_cast<float>(0.5 * (1.0 - std::cos(phase)));
    }
    // Frames start on multiples of the hop, so the squared windows overlapping any sample sum
    // to a value that depends only on the sample's position modulo the hop.
    for (std::size_t k = 0; k < hop(); ++k)
        for (std::size_t j = k; j < n_; j += hop())
            windowSquareSum_[k] += static_cast<double>(window_[j]) * window_[j];
}

Stft::~Stft() = default;

std::size_t Stft::numFrames(std::size_t numSamples) const noexcept
{
    return numSamples == 0 ? 0 : (numSamples - 1 + n_) / hop();
}

std::int64_t Stft::frameStart(std::size_t frame) const noexcept
{
    return static_cast<std::int64_t>((frame + 1) * hop()) - static_cast<std::int64_t>(n_);
}

void Stft::analyze(const float* x, std::size_t numSamples, std::size_t frame,
                   std::complex<float>* out)
{
    const std::int64_t start = frameStart(frame);
    const auto total = static_cast<std::int64_t>(numSamples);
    for (std::size_t j = 0; j < n_; ++j) {
        const std::int64_t idx = start + static_cast<std::int64_t>(j);
        const float v = idx >= 0 && idx < total ? x[idx] : 0.0f;
        scratch_[j] = v * window_[j];
    }

    plan_->real.exec(scratch_.data(), 1.0f, true);

    // pocketfft's real format: r0, r1, i1, r2, i2, ..., r(n/2).
    out[0] = {scratch_[0], 0.0f};
    for (std::size_t k = 1; k < n_ / 2; ++k)
        out[k] = {scratch_[2 * k - 1], scratch_[2 * k]};
    out[n_ / 2] = {scratch_[n_ - 1], 0.0f};
}

void Stft::synthesizeAdd(const std::complex<float>* spectrum, std::size_t frame, double* acc,
                         std::size_t numSamples)
{
    scratch_[0] = spectrum[0].real();
    for (std::size_t k = 1; k < n_ / 2; ++k) {
        scratch_[2 * k - 1] = spectrum[k].real();
        scratch_[2 * k] = spectrum[k].imag();
    }
    scratch_[n_ - 1] = spectrum[n_ / 2].real();

    plan_->real.exec(scratch_.data(), 1.0f / static_cast<float>(n_), false);

    const std::int64_t start = frameStart(frame);
    const auto total = static_cast<std::int64_t>(numSamples);
    for (std::size_t j = 0; j < n_; ++j) {
        const std::int64_t idx = start + static_cast<std::int64_t>(j);
        if (idx >= 0 && idx < total)
            acc[idx] += static_cast<double>(scratch_[j]) * window_[j];
    }
}

void Stft::finish(const double* acc, std::size_t numSamples, float* out) const
{
    for (std::size_t i = 0; i < numSamples; ++i)
        out[i] = static_cast<float>(acc[i] / windowSquareSum_[i % hop()]);
}

} // namespace clipclean::dsp
