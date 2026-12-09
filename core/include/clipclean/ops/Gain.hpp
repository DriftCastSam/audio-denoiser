#pragma once

#include "clipclean/Op.hpp"

namespace clipclean {

class GainOp final : public Op {
public:
    static constexpr const char* type = "gain";

    struct Params {
        double gainDb = 0.0; // -60 .. +24
    };
    Params params;

    std::string typeId() const override { return type; }
    OpResult process(const AudioBuffer& in, const OpContext& ctx) const override;
    nlohmann::json toJson() const override;
    void fromJson(const nlohmann::json& j) override;
    std::unique_ptr<Op> clone() const override { return std::make_unique<GainOp>(*this); }
};

} // namespace clipclean
