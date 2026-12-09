#include "clipclean/ops/Trim.hpp"

#include "../Util.hpp"

#include <optional>

namespace clipclean {

namespace {

const std::vector<std::pair<const char*, TrimMode>> modeNames{
    {"silence", TrimMode::silence},
    {"selection", TrimMode::selection},
    {"manual", TrimMode::manual},
};

constexpr double maxFrame = 1e15;

struct Bounds {
    std::size_t start = 0;
    std::size_t end = 0;
};

// Window positions whose RMS (loudest channel) reaches the threshold. The RMS window starts at
// the returned positions.
std::optional<Bounds> findAudibleWindows(const AudioBuffer& in, std::size_t window,
                                         double thresholdDb)
{
    const std::size_t n = in.numFrames();
    const double thresholdMeanSquare =
        detail::dbToGain(thresholdDb) * detail::dbToGain(thresholdDb) * static_cast<double>(window);

    std::vector<double> sums(in.numChannels(), 0.0);
    for (std::size_t ch = 0; ch < in.numChannels(); ++ch)
        for (std::size_t i = 0; i < window; ++i)
            sums[ch] += static_cast<double>(in.channel(ch)[i]) * in.channel(ch)[i];

    std::optional<std::size_t> first;
    std::size_t last = 0;
    for (std::size_t p = 0;; ++p) {
        bool loud = false;
        for (double s : sums)
            loud = loud || s >= thresholdMeanSquare;
        if (loud) {
            if (!first)
                first = p;
            last = p;
        }
        if (p + window >= n)
            break;
        for (std::size_t ch = 0; ch < in.numChannels(); ++ch) {
            const double leaving = in.channel(ch)[p];
            const double entering = in.channel(ch)[p + window];
            sums[ch] += entering * entering - leaving * leaving;
        }
    }

    if (!first)
        return std::nullopt;
    return Bounds{*first, last};
}

} // namespace

OpResult TrimOp::process(const AudioBuffer& in, const OpContext& ctx) const
{
    const std::size_t n = in.numFrames();
    if (n == 0)
        return {in, {}, false};

    std::size_t start = 0;
    std::size_t end = n;

    switch (params.mode) {
    case TrimMode::silence: {
        const std::size_t window =
            std::clamp<std::size_t>(detail::msToFrames(rmsWindowMs, in.sampleRate()), 1, n);
        const std::size_t pad =
            detail::msToFrames(std::clamp(params.padMs, 0.0, 500.0), in.sampleRate());
        const auto audible =
            findAudibleWindows(in, window, std::clamp(params.thresholdDb, -90.0, -20.0));
        if (!audible)
            return {in, {"Whole clip is below the trim threshold, nothing trimmed"}, false};
        start = audible->start > pad ? audible->start - pad : 0;
        end = std::min(n, audible->end + window + pad);
        break;
    }
    case TrimMode::selection:
        start = static_cast<std::size_t>(std::max<std::int64_t>(params.startFrame, 0));
        end = static_cast<std::size_t>(std::max<std::int64_t>(params.endFrame, 0));
        break;
    case TrimMode::manual:
        start = detail::msToFrames(params.startMs, in.sampleRate());
        end = detail::msToFrames(params.endMs, in.sampleRate());
        break;
    }

    end = std::min(end, n);
    if (start >= end)
        return {in, {"Trim range is empty, nothing trimmed"}, false};
    if (ctx.cancelled())
        return {{}, {}, true};
    return {in.sliced(start, end), {}, false};
}

nlohmann::json TrimOp::toJson() const
{
    auto j = baseJson();
    j["mode"] = detail::enumName(params.mode, modeNames);
    j["threshold_db"] = params.thresholdDb;
    j["pad_ms"] = params.padMs;
    j["start_frame"] = params.startFrame;
    j["end_frame"] = params.endFrame;
    j["start_ms"] = params.startMs;
    j["end_ms"] = params.endMs;
    return j;
}

void TrimOp::fromJson(const nlohmann::json& j)
{
    baseFromJson(j);
    params.mode = detail::readEnum(j, "mode", params.mode, modeNames);
    params.thresholdDb = detail::readClamped(j, "threshold_db", params.thresholdDb, -90.0, -20.0);
    params.padMs = detail::readClamped(j, "pad_ms", params.padMs, 0.0, 500.0);
    params.startFrame = static_cast<std::int64_t>(detail::readClamped(
        j, "start_frame", static_cast<double>(params.startFrame), 0.0, maxFrame));
    params.endFrame = static_cast<std::int64_t>(
        detail::readClamped(j, "end_frame", static_cast<double>(params.endFrame), 0.0, maxFrame));
    params.startMs = detail::readClamped(j, "start_ms", params.startMs, 0.0, maxFrame);
    params.endMs = detail::readClamped(j, "end_ms", params.endMs, 0.0, maxFrame);
}

} // namespace clipclean
