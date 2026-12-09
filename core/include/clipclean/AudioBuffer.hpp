#pragma once

#include <cstddef>
#include <vector>

namespace clipclean {

inline constexpr std::size_t maxChannels = 8;

// Planar float audio. Every channel holds numFrames() samples.
class AudioBuffer {
public:
    AudioBuffer() = default;
    AudioBuffer(std::size_t numChannels, std::size_t numFrames, double sampleRate);

    std::size_t numChannels() const noexcept { return channels_.size(); }
    std::size_t numFrames() const noexcept { return numFrames_; }
    double sampleRate() const noexcept { return sampleRate_; }
    bool empty() const noexcept { return channels_.empty() || numFrames_ == 0; }

    float* channel(std::size_t ch) noexcept { return channels_[ch].data(); }
    const float* channel(std::size_t ch) const noexcept { return channels_[ch].data(); }

    // Frames [start, end) of every channel. Both bounds are clamped to the buffer.
    AudioBuffer sliced(std::size_t start, std::size_t end) const;

    friend bool operator==(const AudioBuffer&, const AudioBuffer&) = default;

private:
    std::vector<std::vector<float>> channels_;
    std::size_t numFrames_ = 0;
    double sampleRate_ = 0.0;
};

} // namespace clipclean
