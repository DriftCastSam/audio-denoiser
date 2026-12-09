#pragma once

#include "clipclean/Op.hpp"

namespace clipclean {

// One-pole 5 Hz high-pass run forward then backward, so the result has zero phase shift.
class DcRemoveOp final : public Op {
public:
    static constexpr const char* type = "dc_remove";
    static constexpr double cutoffHz = 5.0;

    std::string typeId() const override { return type; }
    OpResult process(const AudioBuffer& in, const OpContext& ctx) const override;
    nlohmann::json toJson() const override;
    void fromJson(const nlohmann::json& j) override;
    std::unique_ptr<Op> clone() const override { return std::make_unique<DcRemoveOp>(*this); }
};

} // namespace clipclean
