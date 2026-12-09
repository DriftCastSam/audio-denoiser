#pragma once

#include <complex>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace clipclean::dsp {

// Periodic Hann window, hop = fftSize / 4. The signal is treated as zero-padded by fftSize on
// both sides, so every input sample is covered by four full frames and reconstructs exactly.
// Frame m starts at input sample frameStart(m), which is negative for the first frames.
class Stft {
public:
    explicit Stft(std::size_t fftSize);
    ~Stft();
    Stft(const Stft&) = delete;
    Stft& operator=(const Stft&) = delete;

    std::size_t fftSize() const noexcept { return n_; }
    std::size_t hop() const noexcept { return n_ / 4; }
    std::size_t numBins() const noexcept { return n_ / 2 + 1; }

    std::size_t numFrames(std::size_t numSamples) const noexcept;
    std::int64_t frameStart(std::size_t frame) const noexcept;

    // Windowed spectrum of one frame of x (length numSamples) into out (numBins values).
    void analyze(const float* x, std::size_t numSamples, std::size_t frame,
                 std::complex<float>* out);

    // Inverse transform of spectrum, windowed again and added into acc (length numSamples).
    void synthesizeAdd(const std::complex<float>* spectrum, std::size_t frame, double* acc,
                       std::size_t numSamples);

    // Divides the overlap-added accumulator by the summed squared window.
    void finish(const double* acc, std::size_t numSamples, float* out) const;

private:
    struct Plan;

    std::size_t n_;
    std::vector<float> window_;
    std::vector<double> windowSquareSum_; // indexed by sample position modulo hop
    std::vector<float> scratch_;
    std::unique_ptr<Plan> plan_;
};

} // namespace clipclean::dsp
