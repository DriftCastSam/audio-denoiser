#pragma once

#include "clipclean/AudioBuffer.hpp"
#include "clipclean/Region.hpp"

#include <nlohmann/json.hpp>

#include <atomic>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace clipclean {

struct OpContext {
    // May be null.
    const std::atomic<bool>* cancel = nullptr;
    // False once an earlier op in the chain has changed the clip's length or timing. Op regions
    // are in original-clip frames, so they no longer line up with this op's input.
    bool timingMatchesOriginal = true;

    bool cancelled() const noexcept
    {
        return cancel != nullptr && cancel->load(std::memory_order_relaxed);
    }
};

struct OpResult {
    OpResult() = default;
    OpResult(AudioBuffer b, std::vector<std::string> w = {}, bool c = false)
        : buffer(std::move(b)), warnings(std::move(w)), cancelled(c)
    {
    }

    AudioBuffer buffer;
    std::vector<std::string> warnings;
    bool cancelled = false;
    // What the op did, for the UI and --json. Null when there's nothing to say.
    nlohmann::json report;
};

class Op {
public:
    virtual ~Op() = default;

    virtual std::string typeId() const = 0;

    bool enabled() const noexcept { return enabled_; }
    void setEnabled(bool e) noexcept { enabled_ = e; }

    virtual bool changesTiming() const { return false; }

    virtual OpResult process(const AudioBuffer& in, const OpContext& ctx) const = 0;

    // Parameters are clamped to their valid ranges on load. Missing fields keep their defaults.
    // Throws nlohmann::json exceptions on fields of the wrong type.
    virtual nlohmann::json toJson() const = 0;
    virtual void fromJson(const nlohmann::json& j) = 0;

    virtual std::unique_ptr<Op> clone() const = 0;

protected:
    Op() = default;
    Op(const Op&) = default;
    Op& operator=(const Op&) = default;

    nlohmann::json baseJson() const;
    void baseFromJson(const nlohmann::json& j);

private:
    bool enabled_ = true;
};

// Null for an unknown type id.
std::unique_ptr<Op> createOp(std::string_view typeId);

std::vector<std::string> registeredOpTypes();

} // namespace clipclean
