#pragma once

#include "clipclean/Op.hpp"

#include <cstddef>
#include <vector>

namespace clipclean {

// Spectral gate. The noise profile is learned from this op's own input inside its noise
// regions, so gain, EQ or an earlier Denoise layer are accounted for.
class DenoiseOp final : public Op {
public:
    static constexpr const char* type = "denoise";
    static constexpr double minReliableNoiseSeconds = 0.25;

    struct Params {
        double reductionDb = 12.0;      // 0 .. 48
        double sensitivity = 1.5;       // 0 .. 4
        double freqSmoothingHz = 120.0; // 0 .. 1000
        double timeSmoothingMs = 40.0;  // 0 .. 300
        std::size_t fftSize = 2048;     // 1024, 2048 or 4096
        bool linkChannels = false;
        // Width of the soft transition between cut and kept around the threshold. Narrower
        // removes more noise, wider is gentler on bins that hover near the threshold.
        double kneeDb = 1.0; // 0 .. 6, 0 is a hard gate
        // Original-clip frames. The profile is learned from noiseRegions; inside keepRegions the
        // output is the unprocessed input.
        std::vector<Region> noiseRegions;
        std::vector<Region> keepRegions;
    };
    Params params;

    std::string typeId() const override { return type; }
    OpResult process(const AudioBuffer& in, const OpContext& ctx) const override;
    nlohmann::json toJson() const override;
    void fromJson(const nlohmann::json& j) override;
    std::unique_ptr<Op> clone() const override { return std::make_unique<DenoiseOp>(*this); }
};

} // namespace clipclean
