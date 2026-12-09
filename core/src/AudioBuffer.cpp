#include "clipclean/AudioBuffer.hpp"

#include <algorithm>

namespace clipclean {

AudioBuffer::AudioBuffer(std::size_t numChannels, std::size_t numFrames, double sampleRate)
    : channels_(numChannels, std::vector<float>(numFrames, 0.0f)), numFrames_(numFrames),
      sampleRate_(sampleRate)
{
}

AudioBuffer AudioBuffer::sliced(std::size_t start, std::size_t end) const
{
    end = std::min(end, numFrames_);
    start = std::min(start, end);
    AudioBuffer out(numChannels(), end - start, sampleRate_);
    for (std::size_t ch = 0; ch < numChannels(); ++ch)
        std::copy(channels_[ch].begin() + static_cast<std::ptrdiff_t>(start),
                  channels_[ch].begin() + static_cast<std::ptrdiff_t>(end), out.channel(ch));
    return out;
}

} // namespace clipclean
