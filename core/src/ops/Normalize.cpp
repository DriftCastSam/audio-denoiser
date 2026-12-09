#include "clipclean/ops/Normalize.hpp"

#include "../Util.hpp"
#include "clipclean/Analysis.hpp"
#include "clipclean/dsp/Loudness.hpp"

#include <cstdio>

namespace clipclean {

namespace {

const std::vector<std::pair<const char*, NormalizeMode>> modeNames{
    {"peak", NormalizeMode::peak},
    {"rms", NormalizeMode::rms},
    {"lufs", NormalizeMode::lufs},
};

struct Range {
    double lo, hi;
};

Range targetRange(NormalizeMode mode)
{
    switch (mode) {
    case NormalizeMode::peak:
        return {-24.0, 0.0};
    case NormalizeMode::rms:
        return {-40.0, -6.0};
    case NormalizeMode::lufs:
        return {-36.0, -6.0};
    }
    return {-24.0, 0.0};
}

std::string format(const char* fmt, double value)
{
    char message[160];
    std::snprintf(message, sizeof message, fmt, value);
    return message;
}

} // namespace

double NormalizeOp::defaultTarget(NormalizeMode mode)
{
    switch (mode) {
    case NormalizeMode::peak:
        return -1.0;
    case NormalizeMode::rms:
        return -20.0;
    case NormalizeMode::lufs:
        return -18.0;
    }
    return -1.0;
}

OpResult NormalizeOp::process(const AudioBuffer& in, const OpContext& ctx) const
{
    const Range range = targetRange(params.mode);
    const double target = std::clamp(params.target, range.lo, range.hi);
    const double ceiling = std::clamp(params.peakCeilingDbfs, -12.0, 0.0);
    std::vector<std::string> warnings;

    double measured = 0.0;
    std::optional<double> truePeak;
    if (params.mode == NormalizeMode::peak) {
        measured = samplePeakDbfs(in);
    } else {
        const auto loudness = dsp::measureLoudness(in);
        truePeak = loudness.truePeakDbtp;
        if (params.mode == NormalizeMode::rms) {
            measured = rmsDbfs(in);
        } else if (loudness.integratedLufs) {
            measured = *loudness.integratedLufs;
        } else if (loudness.ungatedLufs) {
            measured = *loudness.ungatedLufs;
            warnings.emplace_back("Clip is shorter than 400 ms, loudness measured without gating");
        } else {
            measured = -std::numeric_limits<double>::infinity();
        }
    }

    if (!std::isfinite(measured))
        return {in, {"Clip is silent, nothing to normalize"}, false};

    double gainDb = target - measured;
    if (truePeak && std::isfinite(*truePeak) && *truePeak + gainDb > ceiling) {
        gainDb = ceiling - *truePeak;
        warnings.push_back(format(params.mode == NormalizeMode::lufs
                                      ? "Limited by the true peak ceiling, reached %.1f LUFS"
                                      : "Limited by the true peak ceiling, reached %.1f dBFS RMS",
                                  measured + gainDb));
    }

    if (ctx.cancelled())
        return {{}, {}, true};

    OpResult result{in, std::move(warnings), false};
    const auto factor = static_cast<float>(detail::dbToGain(gainDb));
    for (std::size_t ch = 0; ch < in.numChannels(); ++ch) {
        float* x = result.buffer.channel(ch);
        for (std::size_t i = 0; i < in.numFrames(); ++i)
            x[i] *= factor;
    }
    return result;
}

nlohmann::json NormalizeOp::toJson() const
{
    auto j = baseJson();
    j["mode"] = detail::enumName(params.mode, modeNames);
    j["target"] = params.target;
    j["peak_ceiling_dbfs"] = params.peakCeilingDbfs;
    return j;
}

void NormalizeOp::fromJson(const nlohmann::json& j)
{
    baseFromJson(j);
    params.mode = detail::readEnum(j, "mode", params.mode, modeNames);
    const Range range = targetRange(params.mode);
    params.target =
        detail::readClamped(j, "target", defaultTarget(params.mode), range.lo, range.hi);
    params.peakCeilingDbfs =
        detail::readClamped(j, "peak_ceiling_dbfs", params.peakCeilingDbfs, -12.0, 0.0);
}

} // namespace clipclean
