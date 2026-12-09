#pragma once

#include "clipclean/Region.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace clipclean::detail {

inline constexpr std::size_t cancelCheckInterval = 65536;

inline double dbToGain(double db)
{
    return std::pow(10.0, db / 20.0);
}

inline double gainToDb(double gain)
{
    return gain > 0.0 ? 20.0 * std::log10(gain) : -std::numeric_limits<double>::infinity();
}

inline double readClamped(const nlohmann::json& j, const char* key, double current, double lo,
                          double hi)
{
    if (!j.contains(key))
        return current;
    return std::clamp(j.at(key).get<double>(), lo, hi);
}

inline bool readBool(const nlohmann::json& j, const char* key, bool current)
{
    return j.contains(key) ? j.at(key).get<bool>() : current;
}

// Maps a string field to an enum through a table of (name, value) pairs. Unknown or missing
// names keep the current value.
template <typename E>
E readEnum(const nlohmann::json& j, const char* key, E current,
           const std::vector<std::pair<const char*, E>>& names)
{
    if (!j.contains(key))
        return current;
    const auto s = j.at(key).get<std::string>();
    for (const auto& [name, value] : names)
        if (s == name)
            return value;
    return current;
}

template <typename E>
const char* enumName(E value, const std::vector<std::pair<const char*, E>>& names)
{
    for (const auto& [name, v] : names)
        if (v == value)
            return name;
    return names.front().first;
}

inline nlohmann::json regionsToJson(const std::vector<Region>& regions)
{
    auto j = nlohmann::json::array();
    for (const auto& r : regions)
        j.push_back({r.start, r.end});
    return j;
}

// [[start, end], ...] in frames. Pairs that aren't a valid non-empty range are dropped.
inline std::vector<Region> readRegions(const nlohmann::json& j, const char* key,
                                       std::vector<Region> current)
{
    if (!j.contains(key))
        return current;
    std::vector<Region> regions;
    for (const auto& pair : j.at(key)) {
        const auto start = pair.at(0).get<std::int64_t>();
        const auto end = pair.at(1).get<std::int64_t>();
        if (start >= 0 && end > start)
            regions.push_back({start, end});
    }
    return regions;
}

// Sorted, clamped to [0, numFrames) and with overlapping or touching regions merged.
inline std::vector<Region> normalizedRegions(std::vector<Region> regions, std::size_t numFrames)
{
    const auto total = static_cast<std::int64_t>(numFrames);
    for (auto& r : regions)
        r = {std::clamp<std::int64_t>(r.start, 0, total),
             std::clamp<std::int64_t>(r.end, 0, total)};
    std::sort(regions.begin(), regions.end(),
              [](const Region& a, const Region& b) { return a.start < b.start; });
    std::vector<Region> merged;
    for (const auto& r : regions) {
        if (r.length() == 0)
            continue;
        if (!merged.empty() && r.start <= merged.back().end)
            merged.back().end = std::max(merged.back().end, r.end);
        else
            merged.push_back(r);
    }
    return merged;
}

inline std::size_t msToFrames(double ms, double sampleRate)
{
    const double frames = std::round(ms * 0.001 * sampleRate);
    return frames > 0.0 ? static_cast<std::size_t>(frames) : 0;
}

} // namespace clipclean::detail
