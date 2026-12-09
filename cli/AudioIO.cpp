#include "AudioIO.hpp"

#include "clipclean/dsp/Dither.hpp"

#include <juce_audio_formats/juce_audio_formats.h>

#include <algorithm>
#include <memory>

namespace clipclean::cli {

namespace {

constexpr int chunkFrames = 1 << 16;
constexpr const char* audioWildcard = "*.wav;*.wave;*.aif;*.aiff;*.flac;*.ogg;*.mp3";

juce::File toFile(const std::string& path)
{
    return juce::File::getCurrentWorkingDirectory().getChildFile(
        juce::String::fromUTF8(path.c_str()));
}

std::vector<const float*> channelPointers(const AudioBuffer& buffer, std::size_t offset)
{
    std::vector<const float*> ptrs;
    for (std::size_t ch = 0; ch < buffer.numChannels(); ++ch)
        ptrs.push_back(buffer.channel(ch) + offset);
    return ptrs;
}

bool writeFloat(juce::AudioFormatWriter& writer, const AudioBuffer& buffer)
{
    for (std::size_t pos = 0; pos < buffer.numFrames(); pos += chunkFrames) {
        const auto count =
            static_cast<int>(std::min<std::size_t>(chunkFrames, buffer.numFrames() - pos));
        const auto ptrs = channelPointers(buffer, pos);
        if (!writer.writeFromFloatArrays(ptrs.data(), static_cast<int>(ptrs.size()), count))
            return false;
    }
    return true;
}

// JUCE takes integer samples left-justified in 32 bits.
bool writeDithered16(juce::AudioFormatWriter& writer, const AudioBuffer& buffer)
{
    auto samples = dsp::quantizeTpdf(buffer, 16);
    for (auto& channel : samples)
        for (auto& v : channel)
            v *= 65536;
    for (std::size_t pos = 0; pos < buffer.numFrames(); pos += chunkFrames) {
        const auto count =
            static_cast<int>(std::min<std::size_t>(chunkFrames, buffer.numFrames() - pos));
        std::vector<const int*> ptrs;
        for (const auto& channel : samples)
            ptrs.push_back(channel.data() + pos);
        ptrs.push_back(nullptr);
        if (!writer.write(ptrs.data(), count))
            return false;
    }
    return true;
}

} // namespace

std::optional<OutputFormat> parseOutputFormat(std::string_view name)
{
    if (name == "wav16")
        return OutputFormat::wav16;
    if (name == "wav24")
        return OutputFormat::wav24;
    if (name == "wavf32")
        return OutputFormat::wavf32;
    return std::nullopt;
}

ReadResult readAudioFile(const std::string& path)
{
    const auto file = toFile(path);
    if (!file.existsAsFile())
        return {std::nullopt, "File not found: " + path};

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
    if (!reader)
        return {std::nullopt, "Unsupported or unreadable audio file: " + path};

    const auto channels = static_cast<std::size_t>(reader->numChannels);
    if (channels < 1 || channels > maxChannels)
        return {std::nullopt,
                "Unsupported channel count (" + std::to_string(channels) + "): " + path};
    if (reader->lengthInSamples <= 0)
        return {std::nullopt, "File contains no audio: " + path};

    AudioBuffer buffer(channels, static_cast<std::size_t>(reader->lengthInSamples),
                       reader->sampleRate);
    for (std::size_t pos = 0; pos < buffer.numFrames(); pos += chunkFrames) {
        const auto count =
            static_cast<int>(std::min<std::size_t>(chunkFrames, buffer.numFrames() - pos));
        std::vector<float*> ptrs;
        for (std::size_t ch = 0; ch < channels; ++ch)
            ptrs.push_back(buffer.channel(ch) + pos);
        if (!reader->read(ptrs.data(), static_cast<int>(channels), static_cast<juce::int64>(pos),
                          count))
            return {std::nullopt, "Error while decoding: " + path};
    }
    return {std::move(buffer), {}};
}

std::string writeWav(const AudioBuffer& buffer, const std::string& path, OutputFormat format)
{
    const auto target = toFile(path);
    if (!target.getParentDirectory().createDirectory())
        return "Cannot create folder for: " + path;

    const juce::TemporaryFile temp(target);
    {
        std::unique_ptr<juce::OutputStream> stream = temp.getFile().createOutputStream();
        if (!stream)
            return "Cannot write: " + path;

        auto options = juce::AudioFormatWriterOptions{}
                           .withSampleRate(buffer.sampleRate())
                           .withNumChannels(static_cast<int>(buffer.numChannels()));
        switch (format) {
        case OutputFormat::wav16:
            options = options.withBitsPerSample(16);
            break;
        case OutputFormat::wav24:
            options = options.withBitsPerSample(24);
            break;
        case OutputFormat::wavf32:
            options = options.withBitsPerSample(32).withSampleFormat(
                juce::AudioFormatWriterOptions::SampleFormat::floatingPoint);
            break;
        }

        juce::WavAudioFormat wav;
        auto writer = wav.createWriterFor(stream, options);
        if (!writer)
            return "Cannot create a WAV writer for: " + path;

        const bool ok = format == OutputFormat::wav16 ? writeDithered16(*writer, buffer)
                                                      : writeFloat(*writer, buffer);
        if (!ok)
            return "Error while writing: " + path;
    }
    if (!temp.overwriteTargetFileWithTemporary())
        return "Cannot replace: " + path;
    return {};
}

std::vector<std::string> findAudioFiles(const std::string& dir, bool recursive)
{
    std::vector<std::string> paths;
    const auto files = toFile(dir).findChildFiles(juce::File::findFiles, recursive, audioWildcard,
                                                  juce::File::FollowSymlinks::noCycles);
    for (const auto& f : files)
        paths.push_back(f.getFullPathName().toStdString());
    std::sort(paths.begin(), paths.end());
    return paths;
}

bool sameFile(const std::string& a, const std::string& b)
{
    return toFile(a) == toFile(b);
}

std::optional<std::string> readTextFile(const std::string& path)
{
    const auto file = toFile(path);
    if (!file.existsAsFile())
        return std::nullopt;
    return file.loadFileAsString().toStdString();
}

bool writeTextFile(const std::string& path, const std::string& text)
{
    const auto target = toFile(path);
    if (!target.getParentDirectory().createDirectory())
        return false;
    const juce::TemporaryFile temp(target);
    return temp.getFile().replaceWithText(juce::String::fromUTF8(text.c_str()), false, false,
                                          "\n") &&
           temp.overwriteTargetFileWithTemporary();
}

} // namespace clipclean::cli
