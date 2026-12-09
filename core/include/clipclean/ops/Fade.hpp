#pragma once

#include "clipclean/Op.hpp"

namespace clipclean {

enum class FadeCurve { linear, equalPower, exponential };

// Gain at position t in [0, 1] along a fade-in. A fade-out uses the same curve mirrored.
// exponential is linear in dB over 60 dB, offset so that it starts at exactly zero.
double fadeGain(FadeCurve curve, double t);

class FadeOp final : public Op {
public:
    static constexpr const char* type = "fade";

    struct Params {
        double inMs = 5.0;   // 0 .. 5000
        double outMs = 10.0; // 0 .. 5000
        FadeCurve curve = FadeCurve::equalPower;
    };
    Params params;

    std::string typeId() const override { return type; }
    OpResult process(const AudioBuffer& in, const OpContext& ctx) const override;
    nlohmann::json toJson() const override;
    void fromJson(const nlohmann::json& j) override;
    std::unique_ptr<Op> clone() const override { return std::make_unique<FadeOp>(*this); }
};

} // namespace clipclean
