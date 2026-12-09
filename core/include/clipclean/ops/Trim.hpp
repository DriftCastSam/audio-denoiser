#pragma once

#include "clipclean/Op.hpp"

#include <cstdint>

namespace clipclean {

enum class TrimMode { silence, selection, manual };

class TrimOp final : public Op {
public:
    static constexpr const char* type = "trim";
    static constexpr double rmsWindowMs = 5.0;

    struct Params {
        TrimMode mode = TrimMode::silence;
        double thresholdDb = -60.0;  // silence: -90 .. -20 dBFS
        double padMs = 10.0;         // silence: 0 .. 500
        std::int64_t startFrame = 0; // selection
        std::int64_t endFrame = 0;   // selection
        double startMs = 0.0;        // manual
        double endMs = 0.0;          // manual
    };
    Params params;

    std::string typeId() const override { return type; }
    bool changesTiming() const override { return true; }
    OpResult process(const AudioBuffer& in, const OpContext& ctx) const override;
    nlohmann::json toJson() const override;
    void fromJson(const nlohmann::json& j) override;
    std::unique_ptr<Op> clone() const override { return std::make_unique<TrimOp>(*this); }
};

} // namespace clipclean
