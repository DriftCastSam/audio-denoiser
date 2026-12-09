#include "clipclean/ops/Fade.hpp"

#include "../Util.hpp"

#include <numbers>

namespace clipclean {

namespace {

const std::vector<std::pair<const char*, FadeCurve>> curveNames{
    {"equal_power", FadeCurve::equalPower},
    {"linear", FadeCurve::linear},
    {"exponential", FadeCurve::exponential},
};

} // namespace

double fadeGain(FadeCurve curve, double t)
{
    t = std::clamp(t, 0.0, 1.0);
    switch (curve) {
    case FadeCurve::linear:
        return t;
    case FadeCurve::equalPower:
        return std::sin(t * std::numbers::pi / 2.0);
    case FadeCurve::exponential:
        return (std::pow(10.0, 3.0 * t) - 1.0) / 999.0;
    }
    return t;
}

OpResult FadeOp::process(const AudioBuffer& in, const OpContext& ctx) const
{
    OpResult result{in, {}, false};
    const std::size_t n = in.numFrames();
    std::size_t fadeIn = detail::msToFrames(std::clamp(params.inMs, 0.0, 5000.0), in.sampleRate());
    std::size_t fadeOut =
        detail::msToFrames(std::clamp(params.outMs, 0.0, 5000.0), in.sampleRate());

    if (fadeIn + fadeOut > n) {
        const double scale = static_cast<double>(n) / static_cast<double>(fadeIn + fadeOut);
        fadeIn = static_cast<std::size_t>(std::floor(static_cast<double>(fadeIn) * scale));
        fadeOut = n - fadeIn;
    }

    for (std::size_t ch = 0; ch < in.numChannels(); ++ch) {
        if (ctx.cancelled())
            return {{}, {}, true};
        float* x = result.buffer.channel(ch);
        for (std::size_t i = 0; i < fadeIn; ++i) {
            const double t = static_cast<double>(i) / static_cast<double>(fadeIn);
            x[i] = static_cast<float>(x[i] * fadeGain(params.curve, t));
        }
        for (std::size_t i = 0; i < fadeOut; ++i) {
            const double t = static_cast<double>(fadeOut - 1 - i) / static_cast<double>(fadeOut);
            const std::size_t idx = n - fadeOut + i;
            x[idx] = static_cast<float>(x[idx] * fadeGain(params.curve, t));
        }
    }
    return result;
}

nlohmann::json FadeOp::toJson() const
{
    auto j = baseJson();
    j["in_ms"] = params.inMs;
    j["out_ms"] = params.outMs;
    j["curve"] = detail::enumName(params.curve, curveNames);
    return j;
}

void FadeOp::fromJson(const nlohmann::json& j)
{
    baseFromJson(j);
    params.inMs = detail::readClamped(j, "in_ms", params.inMs, 0.0, 5000.0);
    params.outMs = detail::readClamped(j, "out_ms", params.outMs, 0.0, 5000.0);
    params.curve = detail::readEnum(j, "curve", params.curve, curveNames);
}

} // namespace clipclean
