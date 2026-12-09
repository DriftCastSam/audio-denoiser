#include "clipclean/ops/SpotFix.hpp"

#include "../Util.hpp"

#include <numbers>

namespace clipclean {

namespace {

const std::vector<std::pair<const char*, SpotFixMode>> modeNames{
    {"match_surroundings", SpotFixMode::matchSurroundings},
    {"gain", SpotFixMode::gain},
};

double rms(const float* x, std::size_t start, std::size_t end)
{
    if (end <= start)
        return 0.0;
    double sum = 0.0;
    for (std::size_t i = start; i < end; ++i)
        sum += static_cast<double>(x[i]) * x[i];
    return std::sqrt(sum / static_cast<double>(end - start));
}

// Level of the audio just before and just after the region, averaged over the sides that exist.
double surroundingRms(const float* x, std::size_t n, std::size_t start, std::size_t end,
                      std::size_t span)
{
    double sum = 0.0;
    int sides = 0;
    if (start > 0) {
        sum += rms(x, start > span ? start - span : 0, start);
        ++sides;
    }
    if (end < n) {
        sum += rms(x, end, std::min(n, end + span));
        ++sides;
    }
    return sides > 0 ? sum / sides : 0.0;
}

} // namespace

OpResult SpotFixOp::process(const AudioBuffer& in, const OpContext& ctx) const
{
    if (params.regions.empty())
        return {in, {"Mark at least one region to fix"}};
    if (!ctx.timingMatchesOriginal)
        return {in, {"Move Spot fix before Trim, its regions no longer line up"}};

    const std::size_t n = in.numFrames();
    const auto regions = detail::normalizedRegions(params.regions, n);
    const std::size_t span =
        std::max<std::size_t>(1, detail::msToFrames(surroundingsMs, in.sampleRate()));
    const std::size_t fade = std::max<std::size_t>(
        1, detail::msToFrames(std::clamp(params.fadeMs, 0.5, 50.0), in.sampleRate()));
    const double fixedGain = detail::dbToGain(std::clamp(params.gainDb, -60.0, 0.0));

    OpResult result{in};
    auto report = nlohmann::json::array();
    for (const auto& r : regions) {
        if (ctx.cancelled())
            return {{}, {}, true};
        const auto start = static_cast<std::size_t>(r.start);
        const auto end = static_cast<std::size_t>(r.end);
        const std::size_t len = end - start;
        const std::size_t ramp = std::max<std::size_t>(1, std::min(fade, len / 2));

        auto gains = nlohmann::json::array();
        for (std::size_t ch = 0; ch < in.numChannels(); ++ch) {
            const float* x = in.channel(ch);
            double g = fixedGain;
            if (params.mode == SpotFixMode::matchSurroundings) {
                const double inside = rms(x, start, end);
                const double around = surroundingRms(x, n, start, end, span);
                g = inside > 0.0 ? std::min(1.0, around / inside) : 1.0;
            }
            gains.push_back(detail::gainToDb(g));

            // No ramp on an edge that is the edge of the clip: there is nothing to fade from.
            const bool rampIn = start > 0;
            const bool rampOut = end < n;
            const auto curve = [ramp](std::size_t fromEdge) {
                return 0.5 * (1.0 - std::cos(std::numbers::pi * static_cast<double>(fromEdge) /
                                             static_cast<double>(ramp)));
            };
            float* y = result.buffer.channel(ch);
            for (std::size_t i = 0; i < len; ++i) {
                double amount = 1.0;
                if (rampIn && i < ramp)
                    amount = curve(i);
                if (rampOut && len - 1 - i < ramp)
                    amount = std::min(amount, curve(len - 1 - i));
                y[start + i] = static_cast<float>(x[start + i] * (1.0 + (g - 1.0) * amount));
            }
        }
        report.push_back({{"start_s", static_cast<double>(start) / in.sampleRate()},
                          {"end_s", static_cast<double>(end) / in.sampleRate()},
                          {"gain_db", gains}});
    }
    result.report = {{"regions", report}};
    return result;
}

nlohmann::json SpotFixOp::toJson() const
{
    auto j = baseJson();
    j["mode"] = detail::enumName(params.mode, modeNames);
    j["gain_db"] = params.gainDb;
    j["fade_ms"] = params.fadeMs;
    j["regions"] = detail::regionsToJson(params.regions);
    return j;
}

void SpotFixOp::fromJson(const nlohmann::json& j)
{
    baseFromJson(j);
    params.mode = detail::readEnum(j, "mode", params.mode, modeNames);
    params.gainDb = detail::readClamped(j, "gain_db", params.gainDb, -60.0, 0.0);
    params.fadeMs = detail::readClamped(j, "fade_ms", params.fadeMs, 0.5, 50.0);
    params.regions = detail::readRegions(j, "regions", params.regions);
}

} // namespace clipclean
