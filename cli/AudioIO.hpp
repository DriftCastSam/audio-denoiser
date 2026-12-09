#pragma once

#include "clipclean/AudioBuffer.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace clipclean::cli {

enum class OutputFormat { wav16, wav24, wavf32 };

std::optional<OutputFormat> parseOutputFormat(std::string_view name);

struct ReadResult {
    std::optional<AudioBuffer> buffer;
    std::string error;
};

// Paths are UTF-8.
ReadResult readAudioFile(const std::string& path);

// Writes through a temporary file next to the target, so a failed write never leaves a
// truncated file behind. Returns an error message, or an empty string on success.
std::string writeWav(const AudioBuffer& buffer, const std::string& path, OutputFormat format);

// WAV, AIFF, FLAC, OGG and MP3 files under dir, sorted.
std::vector<std::string> findAudioFiles(const std::string& dir, bool recursive);

bool sameFile(const std::string& a, const std::string& b);

std::optional<std::string> readTextFile(const std::string& path);
bool writeTextFile(const std::string& path, const std::string& text);

} // namespace clipclean::cli
