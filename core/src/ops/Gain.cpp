#include "clipclean/ops/Gain.hpp"

#include "../Util.hpp"

namespace clipclean {

OpResult GainOp::process(const AudioBuffer& in, const OpContext& ctx) const
{
    const auto factor =
        static_cast<float>(detail::dbToGain(std::clamp(params.gainDb, -60.0, 24.0)));
    OpResult result{in, {}, false};
    for (std::size_t ch = 0; ch < in.numChannels(); ++ch) {
        if (ctx.cancelled())
            return {{}, {}, true};
        float* x = result.buffer.channel(ch);
        for (std::size_t i = 0; i < in.numFrames(); ++i)
            x[i] *= factor;
    }
    return result;
}

nlohmann::json GainOp::toJson() const
{
    auto j = baseJson();
    j["gain_db"] = params.gainDb;
    return j;
}

void GainOp::fromJson(const nlohmann::json& j)
{
    baseFromJson(j);
    params.gainDb = detail::readClamped(j, "gain_db", params.gainDb, -60.0, 24.0);
}

} // namespace clipclean
