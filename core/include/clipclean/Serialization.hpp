#pragma once

#include "clipclean/Chain.hpp"

#include <nlohmann/json_fwd.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace clipclean {

inline constexpr const char* chainFormat = "clipclean-chain";
inline constexpr int chainFormatVersion = 1;

struct ChainParseResult {
    std::optional<Chain> chain; // empty on error
    std::string error;
    std::vector<std::string> warnings;
};

// Presets leave out regions (noise_regions, keep_regions, spot fix regions), which only make
// sense for one clip. Sidecars keep them.
enum class Regions { include, omit };

nlohmann::json chainToJson(const Chain& chain, Regions regions = Regions::include);
std::string serializeChain(const Chain& chain, Regions regions = Regions::include);

// Never throws. Unknown op types are kept and written back unchanged by chainToJson.
ChainParseResult chainFromJson(const nlohmann::json& j);
ChainParseResult parseChain(std::string_view text);

} // namespace clipclean
