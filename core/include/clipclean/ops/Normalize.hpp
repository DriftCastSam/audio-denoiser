#pragma once

#include "clipclean/Op.hpp"

namespace clipclean {

enum class NormalizeMode { peak, rms, lufs };

class NormalizeOp final : public Op {
public:
    static constexpr const char* type = "normalize";

    struct Params {
        NormalizeMode mode = NormalizeMode::peak;
        double target = -1.0;          // peak: -24 .. 0 dBFS, rms: -40 .. -6 dBFS, lufs: -36 .. -6
        double peakCeilingDbfs = -1.0; // true peak, rms and lufs modes: -12 .. 0
    };
    Params params;

    static double defaultTarget(NormalizeMode mode);

    std::string typeId() const override { return type; }
    OpResult process(const AudioBuffer& in, const OpContext& ctx) const override;
    nlohmann::json toJson() const override;
    void fromJson(const nlohmann::json& j) override;
    std::unique_ptr<Op> clone() const override { return std::make_unique<NormalizeOp>(*this); }
};

} // namespace clipclean
