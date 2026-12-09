#pragma once

#include "clipclean/AudioBuffer.hpp"
#include "clipclean/Op.hpp"
#include "clipclean/Region.hpp"

#include <atomic>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace clipclean {

struct OpWarning {
    std::size_t opIndex = 0;
    std::string opType;
    std::string message;
};

struct OpReport {
    std::size_t opIndex = 0;
    std::string opType;
    nlohmann::json report;
};

struct RenderOptions {
    // Also return what this op removed: its input minus its output.
    std::optional<std::size_t> removedOf;
};

struct RenderResult {
    AudioBuffer buffer;
    std::vector<OpWarning> warnings;
    std::vector<OpReport> reports;
    std::optional<AudioBuffer> removed;
    bool cancelled = false;
};

struct Chain {
    std::vector<std::unique_ptr<Op>> ops;

    Chain() = default;
    Chain(const Chain& other);
    Chain& operator=(const Chain& other);
    Chain(Chain&&) noexcept = default;
    Chain& operator=(Chain&&) noexcept = default;
    ~Chain() = default;

    // Applies the enabled ops in order. Output depends only on the arguments.
    RenderResult render(const AudioBuffer& original, const RenderOptions& options = {},
                        const std::atomic<bool>* cancel = nullptr) const;
};

// dc_remove, denoise (disabled), eq (empty), trim (silence, disabled), normalize (peak,
// disabled), fade (5/10 ms).
Chain defaultChain();

} // namespace clipclean
