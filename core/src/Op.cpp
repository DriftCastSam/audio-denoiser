#include "clipclean/Op.hpp"

#include "Util.hpp"
#include "clipclean/ops/DcRemove.hpp"
#include "clipclean/ops/Denoise.hpp"
#include "clipclean/ops/Eq.hpp"
#include "clipclean/ops/Fade.hpp"
#include "clipclean/ops/Gain.hpp"
#include "clipclean/ops/Normalize.hpp"
#include "clipclean/ops/SpotFix.hpp"
#include "clipclean/ops/Trim.hpp"

namespace clipclean {

nlohmann::json Op::baseJson() const
{
    return {{"type", typeId()}, {"enabled", enabled_}};
}

void Op::baseFromJson(const nlohmann::json& j)
{
    enabled_ = detail::readBool(j, "enabled", true);
}

std::unique_ptr<Op> createOp(std::string_view typeId)
{
    if (typeId == GainOp::type)
        return std::make_unique<GainOp>();
    if (typeId == DcRemoveOp::type)
        return std::make_unique<DcRemoveOp>();
    if (typeId == EqOp::type)
        return std::make_unique<EqOp>();
    if (typeId == DenoiseOp::type)
        return std::make_unique<DenoiseOp>();
    if (typeId == NormalizeOp::type)
        return std::make_unique<NormalizeOp>();
    if (typeId == TrimOp::type)
        return std::make_unique<TrimOp>();
    if (typeId == FadeOp::type)
        return std::make_unique<FadeOp>();
    if (typeId == SpotFixOp::type)
        return std::make_unique<SpotFixOp>();
    return nullptr;
}

std::vector<std::string> registeredOpTypes()
{
    return {DcRemoveOp::type, DenoiseOp::type,   EqOp::type,   GainOp::type,
            TrimOp::type,     NormalizeOp::type, FadeOp::type, SpotFixOp::type};
}

} // namespace clipclean
