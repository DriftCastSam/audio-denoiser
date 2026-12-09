#include "clipclean/Analysis.hpp"

#include "Util.hpp"
#include "clipclean/dsp/Loudness.hpp"

namespace clipclean {

double samplePeakDbfs(const AudioBuffer& buffer)
{
    float peak = 0.0f;
    for (std::size_t ch = 0; ch < buffer.numChannels(); ++ch)
        for (std::size_t i = 0; i < buffer.numFrames(); ++i)
            peak = std::max(peak, std::abs(buffer.channel(ch)[i]));
    return detail::gainToDb(peak);
}

double rmsDbfs(const AudioBuffer& buffer)
{
    if (buffer.empty())
        return -std::numeric_limits<double>::infinity();
    double sum = 0.0;
    for (std::size_t ch = 0; ch < buffer.numChannels(); ++ch)
        for (std::size_t i = 0; i < buffer.numFrames(); ++i)
            sum += static_cast<double>(buffer.channel(ch)[i]) * buffer.channel(ch)[i];
    const double count = static_cast<double>(buffer.numFrames() * buffer.numChannels());
    return detail::gainToDb(std::sqrt(sum / count));
}

Analysis analyze(const AudioBuffer& buffer)
{
    Analysis a;
    a.sampleRate = buffer.sampleRate();
    a.numChannels = buffer.numChannels();
    a.numFrames = buffer.numFrames();
    a.durationSeconds = buffer.sampleRate() > 0.0
                            ? static_cast<double>(buffer.numFrames()) / buffer.sampleRate()
                            : 0.0;
    a.rmsDbfs = rmsDbfs(buffer);

    for (std::size_t ch = 0; ch < buffer.numChannels(); ++ch) {
        const float* x = buffer.channel(ch);
        float peak = 0.0f;
        double sum = 0.0;
        for (std::size_t i = 0; i < buffer.numFrames(); ++i) {
            const float v = std::abs(x[i]);
            peak = std::max(peak, v);
            sum += x[i];
            if (v >= 1.0f)
                ++a.clippedSamples;
        }
        a.samplePeakDbfs.push_back(detail::gainToDb(peak));
        a.dcOffset.push_back(buffer.numFrames() > 0 ? sum / static_cast<double>(buffer.numFrames())
                                                    : 0.0);
    }

    const auto loudness = dsp::measureLoudness(buffer);
    a.truePeakDbtp = loudness.truePeakDbtp;
    a.integratedLufs = loudness.integratedLufs;
    return a;
}

} // namespace clipclean
