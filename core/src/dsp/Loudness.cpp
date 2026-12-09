#include "clipclean/dsp/Loudness.hpp"

#include "../Util.hpp"

#include <ebur128.h>

#include <memory>

namespace clipclean::dsp {

namespace {

constexpr std::size_t chunkFrames = 4096;
constexpr double blockMs = 400.0;

struct StateDeleter {
    void operator()(ebur128_state* st) const { ebur128_destroy(&st); }
};

std::optional<double> finite(double v)
{
    return std::isfinite(v) ? std::optional<double>(v) : std::nullopt;
}

} // namespace

LoudnessMeasurement measureLoudness(const AudioBuffer& buffer)
{
    LoudnessMeasurement m;
    m.truePeakDbtp = -std::numeric_limits<double>::infinity();
    if (buffer.empty() || buffer.sampleRate() < 1.0)
        return m;

    const auto channels = static_cast<unsigned int>(buffer.numChannels());
    const auto rate = static_cast<unsigned long>(std::lround(buffer.sampleRate()));
    std::unique_ptr<ebur128_state, StateDeleter> st(
        ebur128_init(channels, rate, EBUR128_MODE_I | EBUR128_MODE_TRUE_PEAK));
    if (!st)
        return m;

    std::vector<float> interleaved(chunkFrames * buffer.numChannels());
    for (std::size_t start = 0; start < buffer.numFrames(); start += chunkFrames) {
        const std::size_t count = std::min(chunkFrames, buffer.numFrames() - start);
        for (std::size_t i = 0; i < count; ++i)
            for (std::size_t ch = 0; ch < buffer.numChannels(); ++ch)
                interleaved[i * buffer.numChannels() + ch] = buffer.channel(ch)[start + i];
        ebur128_add_frames_float(st.get(), interleaved.data(), count);
    }

    double value = 0.0;
    if (ebur128_loudness_global(st.get(), &value) == EBUR128_SUCCESS)
        m.integratedLufs = finite(value);

    // The default analysis window is one 400 ms block, so for shorter clips a window of the
    // clip's own length fits and covers all of it.
    const double durationMs =
        1000.0 * static_cast<double>(buffer.numFrames()) / buffer.sampleRate();
    const auto windowMs = static_cast<unsigned long>(std::floor(durationMs));
    if (durationMs < blockMs && windowMs > 0 &&
        ebur128_loudness_window(st.get(), windowMs, &value) == EBUR128_SUCCESS)
        m.ungatedLufs = finite(value);

    for (unsigned int ch = 0; ch < channels; ++ch) {
        double peak = 0.0;
        if (ebur128_true_peak(st.get(), ch, &peak) == EBUR128_SUCCESS)
            m.truePeakDbtp = std::max(m.truePeakDbtp, detail::gainToDb(peak));
    }
    return m;
}

} // namespace clipclean::dsp
