#pragma once

#include "clipclean/Op.hpp"

#include <vector>

namespace clipclean {

enum class EqBandKind { lowCut, highCut, lowShelf, highShelf, peak, notch };

struct EqBand {
    EqBandKind kind = EqBandKind::peak;
    double freq = 1000.0; // 20 .. min(20000, 0.45 fs)
    double gainDb = 0.0;  // -24 .. +24, shelf and peak only
    double q = 0.707;     // 0.1 .. 18, not used by cuts
    int slopeDbOct = 12;  // 12, 24, 36 or 48, cuts only
};

class EqOp final : public Op {
public:
    static constexpr const char* type = "eq";
    static constexpr std::size_t maxBands = 8;

    struct Params {
        std::vector<EqBand> bands;
    };
    Params params;

    // Combined magnitude of all bands at each frequency, in dB, as process() would apply it at
    // sample rate fs.
    std::vector<double> magnitudeResponseDb(const std::vector<double>& freqs, double fs) const;

    std::string typeId() const override { return type; }
    OpResult process(const AudioBuffer& in, const OpContext& ctx) const override;
    nlohmann::json toJson() const override;
    void fromJson(const nlohmann::json& j) override;
    std::unique_ptr<Op> clone() const override { return std::make_unique<EqOp>(*this); }
};

} // namespace clipclean
