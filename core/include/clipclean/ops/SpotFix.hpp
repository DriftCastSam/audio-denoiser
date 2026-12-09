#pragma once

#include "clipclean/Op.hpp"

#include <vector>

namespace clipclean {

enum class SpotFixMode { matchSurroundings, gain };

// Turns down hand-marked regions, for one-off sounds that no pattern-based tool should touch.
class SpotFixOp final : public Op {
public:
    static constexpr const char* type = "spot_fix";
    static constexpr double surroundingsMs = 50.0;

    struct Params {
        std::vector<Region> regions; // original-clip frames
        SpotFixMode mode = SpotFixMode::matchSurroundings;
        double gainDb = -20.0; // gain mode: -60 .. 0
        double fadeMs = 5.0;   // 0.5 .. 50
    };
    Params params;

    std::string typeId() const override { return type; }
    OpResult process(const AudioBuffer& in, const OpContext& ctx) const override;
    nlohmann::json toJson() const override;
    void fromJson(const nlohmann::json& j) override;
    std::unique_ptr<Op> clone() const override { return std::make_unique<SpotFixOp>(*this); }
};

} // namespace clipclean
