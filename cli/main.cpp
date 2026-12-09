#include "AudioIO.hpp"
#include "clipclean/Analysis.hpp"
#include "clipclean/Chain.hpp"
#include "clipclean/Serialization.hpp"
#include "clipclean/Version.hpp"
#include "clipclean/dsp/NoiseProfile.hpp"
#include "clipclean/ops/Denoise.hpp"
#include "clipclean/ops/Normalize.hpp"
#include "clipclean/ops/SpotFix.hpp"

#include <juce_core/juce_core.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <atomic>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <shellapi.h>
#include <windows.h>
#endif

using namespace clipclean;
using nlohmann::json;

namespace {

enum Exit : int { exitOk = 0, exitUsage = 1, exitIo = 2, exitProcessing = 3 };

constexpr const char* usageText = R"(usage:
  clipclean-cli analyze <in> [--json]
  clipclean-cli render <in> -o <out> --chain <chain.json> [--noise [N:]0.0-0.8,3.2-3.6]
                       [--keep [N:]ranges] [--spot [N:]ranges]
                       [--removed <file.wav> [--removed-layer N]]
                       [--format wav24|wav16|wavf32] [--json]
  clipclean-cli batch --chain <preset.json> --in <dir> --out <dir> [--recursive]
                      [--suffix _clean] [--overwrite] [--jobs N] [--format ...] [--json]
  clipclean-cli noise-profile <in> --noise <ranges> [--fft 2048] --dump <profile.csv>
  clipclean-cli bench [--seconds 60] [--json]
  clipclean-cli --version

Ranges are in seconds. N picks the Denoise layer (--noise, --keep) or the Spot fix op (--spot),
counting from 1 in chain order, and defaults to 1. These flags can repeat. --removed writes
what Denoise layer N (--removed-layer, default 1) removed.
Exit codes: 0 ok, 1 usage error, 2 I/O error, 3 processing error.
)";

struct UsageError {
    std::string message;
};

struct Args {
    std::vector<std::string> positional;
    // Options may repeat; get() and require() return the last value.
    std::map<std::string, std::vector<std::string>> options;
    std::set<std::string> flags;

    bool has(const std::string& name) const { return options.count(name) || flags.count(name); }

    std::string get(const std::string& name, const std::string& fallback = {}) const
    {
        const auto it = options.find(name);
        return it == options.end() ? fallback : it->second.back();
    }

    std::vector<std::string> all(const std::string& name) const
    {
        const auto it = options.find(name);
        return it == options.end() ? std::vector<std::string>{} : it->second;
    }

    std::string require(const std::string& name) const
    {
        const auto it = options.find(name);
        if (it == options.end())
            throw UsageError{"missing " + name};
        return it->second.back();
    }
};

Args parseArgs(const std::vector<std::string>& argv, const std::set<std::string>& valueOptions,
               const std::set<std::string>& flagOptions)
{
    Args args;
    for (std::size_t i = 0; i < argv.size(); ++i) {
        const auto& a = argv[i];
        if (valueOptions.count(a)) {
            if (i + 1 >= argv.size())
                throw UsageError{a + " needs a value"};
            args.options[a].push_back(argv[++i]);
        } else if (flagOptions.count(a)) {
            args.flags.insert(a);
        } else if (a.size() > 1 && a[0] == '-') {
            throw UsageError{"unknown option " + a};
        } else {
            args.positional.push_back(a);
        }
    }
    return args;
}

double parseNumber(const std::string& text, const std::string& what)
{
    double value = 0.0;
    const auto* end = text.data() + text.size();
    const auto [ptr, ec] = std::from_chars(text.data(), end, value);
    if (ec != std::errc{} || ptr != end || !std::isfinite(value))
        throw UsageError{"invalid " + what + ": " + text};
    return value;
}

std::vector<Region> parseRanges(const std::string& text, double sampleRate)
{
    std::vector<Region> regions;
    std::stringstream ranges(text);
    std::string range;
    while (std::getline(ranges, range, ',')) {
        const auto dash = range.find('-', 1);
        if (dash == std::string::npos)
            throw UsageError{"range must look like start-end: " + range};
        const double start = parseNumber(range.substr(0, dash), "range");
        const double end = parseNumber(range.substr(dash + 1), "range");
        if (start < 0.0 || end <= start)
            throw UsageError{"range must satisfy 0 <= start < end: " + range};
        regions.push_back({static_cast<std::int64_t>(std::llround(start * sampleRate)),
                           static_cast<std::int64_t>(std::llround(end * sampleRate))});
    }
    if (regions.empty())
        throw UsageError{"empty range list"};
    return regions;
}

// Index in the chain of the nth (from 1) op of the given type.
std::size_t nthOp(const Chain& chain, const std::string& type, std::size_t n, const char* what)
{
    std::size_t seen = 0;
    for (std::size_t i = 0; i < chain.ops.size(); ++i)
        if (chain.ops[i]->typeId() == type && ++seen == n)
            return i;
    throw UsageError{std::string("the chain has no ") + what + " " + std::to_string(n)};
}

// "[N:]ranges". N picks the layer or op, from 1.
std::pair<std::size_t, std::string> splitLayer(const std::string& value)
{
    const auto colon = value.find(':');
    if (colon == std::string::npos)
        return {1, value};
    const double n = parseNumber(value.substr(0, colon), "layer number");
    if (n < 1.0 || n != std::floor(n))
        throw UsageError{"layer numbers start at 1: " + value};
    return {static_cast<std::size_t>(n), value.substr(colon + 1)};
}

template <typename OpType> OpType& nthOpAs(Chain& chain, std::size_t n, const char* what)
{
    return dynamic_cast<OpType&>(*chain.ops[nthOp(chain, OpType::type, n, what)]);
}

void appendRegions(std::vector<Region>& to, const std::string& ranges, double sampleRate)
{
    const auto regions = parseRanges(ranges, sampleRate);
    to.insert(to.end(), regions.begin(), regions.end());
}

// Adds --noise, --keep and --spot ranges to the ops they name.
void applyRegionFlags(Chain& chain, const Args& args, double sampleRate)
{
    for (const auto& value : args.all("--noise")) {
        const auto [layer, ranges] = splitLayer(value);
        appendRegions(nthOpAs<DenoiseOp>(chain, layer, "Denoise layer").params.noiseRegions, ranges,
                      sampleRate);
    }
    for (const auto& value : args.all("--keep")) {
        const auto [layer, ranges] = splitLayer(value);
        appendRegions(nthOpAs<DenoiseOp>(chain, layer, "Denoise layer").params.keepRegions, ranges,
                      sampleRate);
    }
    for (const auto& value : args.all("--spot")) {
        const auto [index, ranges] = splitLayer(value);
        appendRegions(nthOpAs<SpotFixOp>(chain, index, "Spot fix op").params.regions, ranges,
                      sampleRate);
    }
}

json reportsJson(const RenderResult& r)
{
    json reports = json::array();
    for (const auto& rep : r.reports)
        reports.push_back(
            {{"op_index", rep.opIndex}, {"type", rep.opType}, {"report", rep.report}});
    return reports;
}

std::string fmtDb(const json& v)
{
    if (!v.is_number())
        return "n/a";
    char text[32];
    std::snprintf(text, sizeof text, "%.1f", v.get<double>());
    return text;
}

void printReports(const RenderResult& r)
{
    std::size_t layer = 0;
    for (const auto& rep : r.reports) {
        const auto& j = rep.report;
        if (rep.opType == DenoiseOp::type) {
            std::printf(
                "denoise layer %zu: floor %s -> %s dBFS, overall %s dB, %.0f%% of bins gated\n",
                ++layer, fmtDb(j["floor_before_dbfs"]).c_str(),
                fmtDb(j["floor_after_dbfs"]).c_str(), fmtDb(j["removed_db"]).c_str(),
                100.0 * j["gated_fraction"].get<double>());
            std::printf("  per octave (Hz:dB):");
            for (const auto& b : j["bands"])
                std::printf(" %g:%s", b["centre_hz"].get<double>(), fmtDb(b["change_db"]).c_str());
            std::printf("\n");
        } else if (rep.opType == SpotFixOp::type) {
            for (const auto& region : j["regions"]) {
                std::printf("spot fix %.3f-%.3f s:", region["start_s"].get<double>(),
                            region["end_s"].get<double>());
                for (const auto& g : region["gain_db"])
                    std::printf(" %s dB", fmtDb(g).c_str());
                std::printf("\n");
            }
        }
    }
}

json dbOrNull(double db)
{
    return std::isfinite(db) ? json(db) : json(nullptr);
}

json analysisJson(const Analysis& a)
{
    json peaks = json::array();
    for (double p : a.samplePeakDbfs)
        peaks.push_back(dbOrNull(p));
    return {{"duration_s", a.durationSeconds},
            {"sample_rate", a.sampleRate},
            {"channels", a.numChannels},
            {"frames", a.numFrames},
            {"sample_peak_dbfs", peaks},
            {"true_peak_dbtp", dbOrNull(a.truePeakDbtp)},
            {"rms_dbfs", dbOrNull(a.rmsDbfs)},
            {"integrated_lufs", a.integratedLufs ? json(*a.integratedLufs) : json(nullptr)},
            {"clipped_samples", a.clippedSamples},
            {"dc_offset", a.dcOffset}};
}

std::string formatDb(double db)
{
    if (!std::isfinite(db))
        return "-inf";
    char text[32];
    std::snprintf(text, sizeof text, "%.2f", db);
    return text;
}

void printAnalysis(const Analysis& a)
{
    std::printf("duration       %.3f s\n", a.durationSeconds);
    std::printf("sample rate    %.0f Hz\n", a.sampleRate);
    std::printf("channels       %zu\n", a.numChannels);
    for (std::size_t ch = 0; ch < a.numChannels; ++ch)
        std::printf("peak ch%zu       %s dBFS (DC %+.5f)\n", ch,
                    formatDb(a.samplePeakDbfs[ch]).c_str(), a.dcOffset[ch]);
    std::printf("true peak      %s dBTP\n", formatDb(a.truePeakDbtp).c_str());
    std::printf("RMS            %s dBFS\n", formatDb(a.rmsDbfs).c_str());
    std::printf("integrated     %s LUFS\n", a.integratedLufs ? formatDb(*a.integratedLufs).c_str()
                                                             : "n/a (shorter than 400 ms)");
    std::printf("clipped        %zu samples\n", a.clippedSamples);
}

struct IoError {
    std::string message;
};

AudioBuffer readOrThrow(const std::string& path)
{
    auto read = cli::readAudioFile(path);
    if (!read.buffer)
        throw IoError{read.error};
    return std::move(*read.buffer);
}

Chain loadChain(const std::string& path)
{
    const auto text = cli::readTextFile(path);
    if (!text)
        throw IoError{"Cannot read chain file: " + path};
    auto parsed = parseChain(*text);
    if (!parsed.chain)
        throw UsageError{path + ": " + parsed.error};
    for (const auto& w : parsed.warnings)
        std::fprintf(stderr, "warning: %s: %s\n", path.c_str(), w.c_str());
    return std::move(*parsed.chain);
}

cli::OutputFormat formatOption(const Args& args)
{
    const auto name = args.get("--format", "wav24");
    const auto format = cli::parseOutputFormat(name);
    if (!format)
        throw UsageError{"unknown format " + name};
    return *format;
}

std::vector<std::string> warningMessages(const RenderResult& r)
{
    std::vector<std::string> messages;
    for (const auto& w : r.warnings)
        messages.push_back(w.opType + ": " + w.message);
    return messages;
}

int cmdAnalyze(const std::vector<std::string>& argv)
{
    const auto args = parseArgs(argv, {}, {"--json"});
    if (args.positional.size() != 1)
        throw UsageError{"analyze takes one input file"};
    const auto a = analyze(readOrThrow(args.positional[0]));
    if (args.has("--json")) {
        auto j = analysisJson(a);
        j["file"] = args.positional[0];
        std::cout << j.dump(2) << '\n';
    } else {
        printAnalysis(a);
    }
    return exitOk;
}

int cmdRender(const std::vector<std::string>& argv)
{
    const auto args = parseArgs(argv,
                                {"-o", "--chain", "--noise", "--keep", "--spot", "--removed",
                                 "--removed-layer", "--format"},
                                {"--json"});
    if (args.positional.size() != 1)
        throw UsageError{"render takes one input file"};
    const auto& inPath = args.positional[0];
    const auto outPath = args.require("-o");
    auto chain = loadChain(args.require("--chain"));
    const auto format = formatOption(args);
    const auto removedPath = args.get("--removed");
    for (const auto& path : {outPath, removedPath})
        if (!path.empty() && cli::sameFile(inPath, path))
            throw UsageError{"output would overwrite the input file"};

    const auto input = readOrThrow(inPath);
    applyRegionFlags(chain, args, input.sampleRate());

    RenderOptions options;
    if (!removedPath.empty()) {
        const double layer = parseNumber(args.get("--removed-layer", "1"), "--removed-layer");
        if (layer < 1.0 || layer != std::floor(layer))
            throw UsageError{"--removed-layer starts at 1"};
        options.removedOf =
            nthOp(chain, DenoiseOp::type, static_cast<std::size_t>(layer), "Denoise layer");
    }

    const auto result = chain.render(input, options);
    const auto warnings = warningMessages(result);
    if (result.buffer.empty()) {
        std::fprintf(stderr, "error: the chain produced no audio\n");
        return exitProcessing;
    }
    if (const auto error = cli::writeWav(result.buffer, outPath, format); !error.empty())
        throw IoError{error};
    if (result.removed) {
        if (const auto error = cli::writeWav(*result.removed, removedPath, format); !error.empty())
            throw IoError{error};
    }

    if (args.has("--json")) {
        json j{{"input", inPath},
               {"output", outPath},
               {"removed", result.removed ? json(removedPath) : json(nullptr)},
               {"warnings", warnings},
               {"reports", reportsJson(result)},
               {"analysis", analysisJson(analyze(result.buffer))}};
        std::cout << j.dump(2) << '\n';
    } else {
        printReports(result);
        for (const auto& w : warnings)
            std::fprintf(stderr, "warning: %s\n", w.c_str());
    }
    return exitOk;
}

struct BatchItem {
    std::string input;
    std::string output;
    std::string status; // ok, warning, error
    std::vector<std::string> messages;
};

std::string batchOutputPath(const std::string& input, const std::string& inDir,
                            const std::string& outDir, const std::string& suffix)
{
    const auto inFile = juce::File(juce::String::fromUTF8(input.c_str()));
    const auto inRoot = juce::File::getCurrentWorkingDirectory().getChildFile(
        juce::String::fromUTF8(inDir.c_str()));
    const auto outRoot = juce::File::getCurrentWorkingDirectory().getChildFile(
        juce::String::fromUTF8(outDir.c_str()));
    const auto relativeDir = inFile.getParentDirectory().getRelativePathFrom(inRoot);
    const auto dir = relativeDir == "." ? outRoot : outRoot.getChildFile(relativeDir);
    const auto name =
        inFile.getFileNameWithoutExtension() + juce::String::fromUTF8(suffix.c_str()) + ".wav";
    return dir.getChildFile(name).getFullPathName().toStdString();
}

BatchItem processBatchFile(const std::string& input, const std::string& output,
                           const std::vector<std::string>& allInputs, const Chain& chain,
                           cli::OutputFormat format, bool overwrite)
{
    BatchItem item{input, output, "ok", {}};
    const auto fail = [&item](std::string message) {
        item.status = "error";
        item.messages.push_back(std::move(message));
        return item;
    };

    for (const auto& other : allInputs)
        if (cli::sameFile(other, output))
            return fail("output would overwrite an input file");
    if (!overwrite && juce::File(juce::String::fromUTF8(output.c_str())).exists())
        return fail("output exists (use --overwrite)");

    auto read = cli::readAudioFile(input);
    if (!read.buffer)
        return fail(read.error);

    // Noise regions come from per-clip sidecars, which the app writes. Without one, Denoise
    // passes through and says so in the report.
    const auto result = chain.render(*read.buffer);
    item.messages = warningMessages(result);
    if (!item.messages.empty())
        item.status = "warning";
    if (result.buffer.empty())
        return fail("the chain produced no audio");
    if (const auto error = cli::writeWav(result.buffer, output, format); !error.empty())
        return fail(error);
    return item;
}

int cmdBatch(const std::vector<std::string>& argv)
{
    const auto args =
        parseArgs(argv, {"--chain", "--in", "--out", "--suffix", "--jobs", "--format"},
                  {"--recursive", "--overwrite", "--json"});
    if (!args.positional.empty())
        throw UsageError{"batch takes no positional arguments"};
    const auto chain = loadChain(args.require("--chain"));
    const auto inDir = args.require("--in");
    const auto outDir = args.require("--out");
    const auto suffix = args.get("--suffix", "_clean");
    const auto format = formatOption(args);
    const bool overwrite = args.has("--overwrite");

    const unsigned hardware = std::max(1u, std::thread::hardware_concurrency());
    const auto jobs = args.has("--jobs")
                          ? static_cast<unsigned>(parseNumber(args.get("--jobs"), "--jobs"))
                          : std::max(1u, hardware - 1);
    if (jobs < 1)
        throw UsageError{"--jobs must be at least 1"};

    if (!juce::File::getCurrentWorkingDirectory()
             .getChildFile(juce::String::fromUTF8(inDir.c_str()))
             .isDirectory())
        throw IoError{"Input folder not found: " + inDir};

    const auto inputs = cli::findAudioFiles(inDir, args.has("--recursive"));
    std::vector<BatchItem> items(inputs.size());
    std::atomic<std::size_t> next{0};

    const auto worker = [&] {
        for (std::size_t i = next++; i < inputs.size(); i = next++) {
            const auto output = batchOutputPath(inputs[i], inDir, outDir, suffix);
            items[i] = processBatchFile(inputs[i], output, inputs, chain, format, overwrite);
        }
    };
    std::vector<std::thread> threads;
    for (unsigned t = 0; t < std::min<std::size_t>(jobs, std::max<std::size_t>(inputs.size(), 1));
         ++t)
        threads.emplace_back(worker);
    for (auto& t : threads)
        t.join();

    bool anyError = false;
    json report = json::array();
    for (const auto& item : items) {
        anyError = anyError || item.status == "error";
        report.push_back({{"input", item.input},
                          {"output", item.output},
                          {"status", item.status},
                          {"messages", item.messages}});
    }

    if (args.has("--json")) {
        std::cout << json{{"files", report}}.dump(2) << '\n';
    } else {
        for (const auto& item : items) {
            std::printf("%-7s %s\n", item.status.c_str(), item.input.c_str());
            for (const auto& m : item.messages)
                std::printf("        %s\n", m.c_str());
        }
        std::printf("%zu files\n", items.size());
    }
    return anyError ? exitProcessing : exitOk;
}

int cmdNoiseProfile(const std::vector<std::string>& argv)
{
    const auto args = parseArgs(argv, {"--noise", "--fft", "--dump"}, {});
    if (args.positional.size() != 1)
        throw UsageError{"noise-profile takes one input file"};
    const auto fft = static_cast<std::size_t>(parseNumber(args.get("--fft", "2048"), "--fft"));
    if (fft != 1024 && fft != 2048 && fft != 4096)
        throw UsageError{"--fft must be 1024, 2048 or 4096"};
    const auto dumpPath = args.require("--dump");
    const auto noise = args.require("--noise");

    const auto input = readOrThrow(args.positional[0]);
    const auto result =
        dsp::computeNoiseProfile(input, parseRanges(noise, input.sampleRate()), fft);
    for (const auto& w : result.warnings)
        std::fprintf(stderr, "warning: %s\n", w.c_str());
    if (!result.profile)
        return exitProcessing;

    const auto& p = *result.profile;
    std::ostringstream out;
    out << "bin,freq_hz";
    for (std::size_t ch = 0; ch < p.meanDb.size(); ++ch)
        out << ",ch" << ch << "_mean_db,ch" << ch << "_std_db";
    out << '\n';
    for (std::size_t k = 0; k < p.meanDb.front().size(); ++k) {
        out << k << ',' << static_cast<double>(k) * p.sampleRate / static_cast<double>(p.fftSize);
        for (std::size_t ch = 0; ch < p.meanDb.size(); ++ch)
            out << ',' << p.meanDb[ch][k] << ',' << p.stdDb[ch][k];
        out << '\n';
    }
    if (!cli::writeTextFile(dumpPath, out.str()))
        throw IoError{"Cannot write: " + dumpPath};
    std::fprintf(stderr, "%zu frames used\n", p.framesUsed);
    return exitOk;
}

int cmdBench(const std::vector<std::string>& argv)
{
    const auto args = parseArgs(argv, {"--seconds"}, {"--json"});
    const double seconds = parseNumber(args.get("--seconds", "60"), "--seconds");
    if (seconds <= 1.0)
        throw UsageError{"--seconds must be more than 1"};
    const double fs = 48000.0;

    // Noise at -40 dBFS with a 1 kHz tone after the first second, which is marked as noise.
    AudioBuffer input(2, static_cast<std::size_t>(seconds * fs), fs);
    juce::Random random(1);
    for (std::size_t ch = 0; ch < 2; ++ch)
        for (std::size_t i = 0; i < input.numFrames(); ++i) {
            const double tone = i > static_cast<std::size_t>(fs)
                                    ? 0.25 * std::sin(2.0 * juce::MathConstants<double>::pi *
                                                      1000.0 * static_cast<double>(i) / fs)
                                    : 0.0;
            input.channel(ch)[i] =
                static_cast<float>(tone + 0.0173 * (random.nextDouble() * 2.0 - 1.0));
        }
    Chain chain = defaultChain();
    for (auto& op : chain.ops)
        if (op->typeId() == DenoiseOp::type || op->typeId() == NormalizeOp::type)
            op->setEnabled(true);
    nthOpAs<DenoiseOp>(chain, 1, "Denoise layer").params.noiseRegions = {
        {0, static_cast<std::int64_t>(fs)}};

    std::vector<double> times;
    for (int run = 0; run < 3; ++run) {
        const auto start = std::chrono::steady_clock::now();
        const auto result = chain.render(input);
        const auto end = std::chrono::steady_clock::now();
        times.push_back(std::chrono::duration<double, std::milli>(end - start).count());
        if (result.buffer.empty())
            return exitProcessing;
    }
    const double best = *std::min_element(times.begin(), times.end());

    if (args.has("--json")) {
        std::cout << json{{"seconds", seconds},
                          {"channels", 2},
                          {"sample_rate", fs},
                          {"best_ms", best},
                          {"runs_ms", times}}
                         .dump(2)
                  << '\n';
    } else {
        std::printf(
            "default chain with denoise and normalize, %.0f s stereo 48 kHz: best of 3 %.1f ms\n",
            seconds, best);
    }
    return exitOk;
}

std::vector<std::string> utf8Arguments(int argc, char** argv)
{
#ifdef _WIN32
    // argv on Windows is in the active code page, which can't represent every file name.
    juce::ignoreUnused(argc, argv);
    int count = 0;
    wchar_t** wide = CommandLineToArgvW(GetCommandLineW(), &count);
    std::vector<std::string> args;
    for (int i = 1; i < count; ++i)
        args.push_back(juce::String(wide[i]).toStdString());
    LocalFree(wide);
    return args;
#else
    return {argv + 1, argv + argc};
#endif
}

} // namespace

int main(int argc, char** argv)
{
    const auto args = utf8Arguments(argc, argv);
    if (args.empty()) {
        std::fputs(usageText, stderr);
        return exitUsage;
    }

    const auto& command = args[0];
    const std::vector<std::string> rest(args.begin() + 1, args.end());
    try {
        if (command == "--version") {
            std::printf("clipclean-cli %.*s (%s)\n", static_cast<int>(clipclean::version().size()),
                        clipclean::version().data(),
                        juce::SystemStats::getJUCEVersion().toRawUTF8());
            return exitOk;
        }
        if (command == "--help" || command == "-h") {
            std::fputs(usageText, stdout);
            return exitOk;
        }
        if (command == "analyze")
            return cmdAnalyze(rest);
        if (command == "render")
            return cmdRender(rest);
        if (command == "batch")
            return cmdBatch(rest);
        if (command == "noise-profile")
            return cmdNoiseProfile(rest);
        if (command == "bench")
            return cmdBench(rest);
        throw UsageError{"unknown command " + command};
    } catch (const UsageError& e) {
        std::fprintf(stderr, "error: %s\n\n%s", e.message.c_str(), usageText);
        return exitUsage;
    } catch (const IoError& e) {
        std::fprintf(stderr, "error: %s\n", e.message.c_str());
        return exitIo;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return exitProcessing;
    }
}
