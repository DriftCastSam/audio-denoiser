#include "clipclean/ops/Denoise.hpp"

#include "../Util.hpp"
#include "clipclean/dsp/NoiseProfile.hpp"
#include "clipclean/dsp/Smoothing.hpp"
#include "clipclean/dsp/Stft.hpp"

#include <complex>
#include <cstdio>
#include <numbers>

namespace clipclean {

namespace {

constexpr std::size_t cancelCheckFrames = 16;
constexpr float magnitudeEpsilon = 1e-9f;
// Standard deviation of 20*log10 of a Rayleigh-distributed magnitude, which is what the STFT
// of Gaussian noise gives: (pi / sqrt(6)) * (10 / ln 10).
constexpr float randomNoiseStdDb = 5.57f;

std::size_t nearestFftSize(double size)
{
    if (size < 1536.0)
        return 1024;
    if (size < 3072.0)
        return 2048;
    return 4096;
}

double noiseSeconds(const std::vector<Region>& regions, const AudioBuffer& in)
{
    const auto total = static_cast<std::int64_t>(in.numFrames());
    std::int64_t frames = 0;
    for (const auto& r : regions)
        frames += Region{std::clamp<std::int64_t>(r.start, 0, total),
                         std::clamp<std::int64_t>(r.end, 0, total)}
                      .length();
    return static_cast<double>(frames) / in.sampleRate();
}

constexpr double octaveCentres[] = {31.5, 63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000};

// Collected while gating, for the report.
struct GateStats {
    std::size_t gatedBins = 0;
    std::vector<int> bandOfBin; // index into octaveCentres, -1 outside every band
    std::vector<double> bandIn = std::vector<double>(std::size(octaveCentres), 0.0);
    std::vector<double> bandOut = std::vector<double>(std::size(octaveCentres), 0.0);

    GateStats(std::size_t bins, double binHz) : bandOfBin(bins, -1)
    {
        for (std::size_t k = 0; k < bins; ++k)
            for (std::size_t b = 0; b < std::size(octaveCentres); ++b) {
                const double f = static_cast<double>(k) * binHz;
                if (f >= octaveCentres[b] / std::numbers::sqrt2 &&
                    f < octaveCentres[b] * std::numbers::sqrt2)
                    bandOfBin[k] = static_cast<int>(b);
            }
    }
};

struct GateSettings {
    float floor;
    float sensitivity;
    float kneeDb; // 0 is a hard gate
    std::size_t freqRadius;
    std::size_t timeRadius;
};

// Gates one channel. Frames are produced and consumed through a ring that holds just enough
// of them for the time smoothing, so memory stays proportional to the kernel, not the clip.
bool gateChannel(const float* x, float* out, std::size_t n, const std::vector<float>& meanDb,
                 const std::vector<float>& stdDb, const GateSettings& s, dsp::Stft& stft,
                 const OpContext& ctx, GateStats& stats)
{
    const std::size_t bins = stft.numBins();
    const std::size_t frames = stft.numFrames(n);
    const std::size_t ringSize = 2 * s.timeRadius + 1;

    std::vector<std::vector<std::complex<float>>> spectra(ringSize,
                                                          std::vector<std::complex<float>>(bins));
    std::vector<std::vector<float>> masks(ringSize, std::vector<float>(bins));
    std::vector<float> threshold(bins);
    std::vector<float> rawMask(bins);
    std::vector<float> gain(bins);
    std::vector<double> acc(n, 0.0);

    // A steady tone or hum has almost no spread, which would put the threshold right on top of
    // it and leave the gate half open. The spread is floored at what random noise always has.
    for (std::size_t k = 0; k < bins; ++k)
        threshold[k] = meanDb[k] + s.sensitivity * std::max(stdDb[k], randomNoiseStdDb);

    for (std::size_t m = 0; m < frames + s.timeRadius; ++m) {
        if (m % cancelCheckFrames == 0 && ctx.cancelled())
            return false;

        if (m < frames) {
            auto& spectrum = spectra[m % ringSize];
            stft.analyze(x, n, m, spectrum.data());
            for (std::size_t k = 0; k < bins; ++k) {
                const float db = 20.0f * std::log10(std::abs(spectrum[k]) + magnitudeEpsilon);
                const float over = db - threshold[k];
                rawMask[k] = s.kneeDb > 0.0f ? 1.0f / (1.0f + std::exp(-over / s.kneeDb))
                                             : (over > 0.0f ? 1.0f : 0.0f);
            }
            dsp::boxSmooth(rawMask.data(), masks[m % ringSize].data(), bins, s.freqRadius);
        }

        if (m < s.timeRadius)
            continue;
        const std::size_t frame = m - s.timeRadius;
        const std::size_t lo = frame > s.timeRadius ? frame - s.timeRadius : 0;
        const std::size_t hi = std::min(frames - 1, frame + s.timeRadius);
        const auto count = static_cast<float>(hi - lo + 1);

        std::fill(gain.begin(), gain.end(), 0.0f);
        for (std::size_t j = lo; j <= hi; ++j) {
            const auto& mask = masks[j % ringSize];
            for (std::size_t k = 0; k < bins; ++k)
                gain[k] += mask[k];
        }
        auto& spectrum = spectra[frame % ringSize];
        for (std::size_t k = 0; k < bins; ++k) {
            const float mask = gain[k] / count;
            if (mask < 0.5f)
                ++stats.gatedBins;
            const float g = s.floor + (1.0f - s.floor) * mask;
            if (const int band = stats.bandOfBin[k]; band >= 0) {
                const double power = std::norm(spectrum[k]);
                stats.bandIn[static_cast<std::size_t>(band)] += power;
                stats.bandOut[static_cast<std::size_t>(band)] += power * g * g;
            }
            spectrum[k] *= g;
        }
        stft.synthesizeAdd(spectrum.data(), frame, acc.data(), n);
    }

    stft.finish(acc.data(), n, out);
    return true;
}

constexpr double keepRampMs = 5.0;

// Inside keep regions the output is replaced by the input, with raised-cosine ramps just
// outside each edge.
void blendKeepRegions(const AudioBuffer& in, AudioBuffer& out, const std::vector<Region>& keep)
{
    const std::size_t n = in.numFrames();
    const auto regions = detail::normalizedRegions(keep, n);
    if (regions.empty())
        return;
    const std::size_t ramp =
        std::max<std::size_t>(1, detail::msToFrames(keepRampMs, in.sampleRate()));
    std::vector<float> weight(n, 0.0f);
    for (const auto& r : regions) {
        const auto start = static_cast<std::size_t>(r.start);
        const auto end = static_cast<std::size_t>(r.end);
        std::fill(weight.begin() + static_cast<std::ptrdiff_t>(start),
                  weight.begin() + static_cast<std::ptrdiff_t>(end), 1.0f);
        for (std::size_t j = 1; j < ramp; ++j) {
            const auto w =
                static_cast<float>(0.5 * (1.0 + std::cos(std::numbers::pi * static_cast<double>(j) /
                                                         static_cast<double>(ramp))));
            if (start >= j)
                weight[start - j] = std::max(weight[start - j], w);
            if (end - 1 + j < n)
                weight[end - 1 + j] = std::max(weight[end - 1 + j], w);
        }
    }
    for (std::size_t ch = 0; ch < in.numChannels(); ++ch)
        for (std::size_t i = 0; i < n; ++i)
            if (weight[i] > 0.0f)
                out.channel(ch)[i] =
                    out.channel(ch)[i] * (1.0f - weight[i]) + in.channel(ch)[i] * weight[i];
}

nlohmann::json dbOrNull(double ratio)
{
    return ratio > 0.0 && std::isfinite(ratio) ? nlohmann::json(10.0 * std::log10(ratio))
                                               : nlohmann::json(nullptr);
}

double totalEnergy(const AudioBuffer& b)
{
    double sum = 0.0;
    for (std::size_t ch = 0; ch < b.numChannels(); ++ch)
        for (std::size_t i = 0; i < b.numFrames(); ++i)
            sum += static_cast<double>(b.channel(ch)[i]) * b.channel(ch)[i];
    return sum;
}

// 10th percentile of 50 ms RMS over all channels, in dBFS.
nlohmann::json floorDbfs(const AudioBuffer& b)
{
    const std::size_t block = std::max<std::size_t>(1, detail::msToFrames(50.0, b.sampleRate()));
    std::vector<double> levels;
    for (std::size_t start = 0; start + block <= b.numFrames(); start += block) {
        double sum = 0.0;
        for (std::size_t ch = 0; ch < b.numChannels(); ++ch)
            for (std::size_t i = start; i < start + block; ++i)
                sum += static_cast<double>(b.channel(ch)[i]) * b.channel(ch)[i];
        levels.push_back(sum / static_cast<double>(block * b.numChannels()));
    }
    if (levels.empty())
        return nullptr;
    std::sort(levels.begin(), levels.end());
    return dbOrNull(levels[levels.size() / 10]);
}

// What the gate did per octave band, before keep regions put audio back.
nlohmann::json octaveBands(const GateStats& stats, double sampleRate)
{
    auto bands = nlohmann::json::array();
    for (std::size_t b = 0; b < std::size(octaveCentres); ++b)
        if (octaveCentres[b] / std::numbers::sqrt2 < sampleRate / 2.0)
            bands.push_back(
                {{"centre_hz", octaveCentres[b]},
                 {"change_db", stats.bandIn[b] > 0.0 ? dbOrNull(stats.bandOut[b] / stats.bandIn[b])
                                                     : nlohmann::json(nullptr)}});
    return bands;
}

} // namespace

OpResult DenoiseOp::process(const AudioBuffer& in, const OpContext& ctx) const
{
    if (params.noiseRegions.empty())
        return {in, {"Mark at least one noise region"}, false};
    if (!ctx.timingMatchesOriginal)
        return {in, {"Move Denoise before Trim, noise regions no longer line up"}, false};
    if (in.empty())
        return {in, {}, false};

    OpResult result{in, {}, false};

    const double seconds = noiseSeconds(params.noiseRegions, in);
    if (seconds < minReliableNoiseSeconds) {
        char message[160];
        std::snprintf(message, sizeof message,
                      "Only %.2f s of noise marked, the profile may be unreliable. For a one-off "
                      "sound, use Spot fix instead",
                      seconds);
        result.warnings.emplace_back(message);
    }

    const std::size_t fftSize = nearestFftSize(static_cast<double>(params.fftSize));
    auto profileResult = dsp::computeNoiseProfile(in, params.noiseRegions, fftSize);
    result.warnings.insert(result.warnings.end(), profileResult.warnings.begin(),
                           profileResult.warnings.end());
    if (!profileResult.profile)
        return result;
    auto& profile = *profileResult.profile;
    if (params.linkChannels)
        profile.link();

    dsp::Stft stft(fftSize);
    const double binHz = in.sampleRate() / static_cast<double>(fftSize);
    const double frameMs = 1000.0 * static_cast<double>(stft.hop()) / in.sampleRate();
    const GateSettings settings{
        static_cast<float>(detail::dbToGain(-std::clamp(params.reductionDb, 0.0, 48.0))),
        static_cast<float>(std::clamp(params.sensitivity, 0.0, 4.0)),
        static_cast<float>(std::clamp(params.kneeDb, 0.0, 6.0)),
        static_cast<std::size_t>(
            std::lround(std::clamp(params.freqSmoothingHz, 0.0, 1000.0) / binHz / 2.0)),
        static_cast<std::size_t>(
            std::lround(std::clamp(params.timeSmoothingMs, 0.0, 300.0) / frameMs / 2.0)),
    };

    GateStats stats(stft.numBins(), binHz);
    for (std::size_t ch = 0; ch < in.numChannels(); ++ch) {
        if (!gateChannel(in.channel(ch), result.buffer.channel(ch), in.numFrames(),
                         profile.meanDb[ch], profile.stdDb[ch], settings, stft, ctx, stats))
            return {{}, {}, true};
    }
    blendKeepRegions(in, result.buffer, params.keepRegions);

    std::vector<double> profileMean(stft.numBins(), 0.0);
    for (const auto& channel : profile.meanDb)
        for (std::size_t k = 0; k < channel.size(); ++k)
            profileMean[k] += channel[k] / static_cast<double>(profile.meanDb.size());
    for (auto& v : profileMean)
        v = std::round(v * 10.0) / 10.0;

    const auto totalBins = stft.numFrames(in.numFrames()) * stft.numBins() * in.numChannels();
    result.report = {
        {"noise_seconds", seconds},
        {"frames_used", profile.framesUsed},
        {"fft_size", fftSize},
        {"removed_db", dbOrNull(totalEnergy(result.buffer) / totalEnergy(in))},
        {"floor_before_dbfs", floorDbfs(in)},
        {"floor_after_dbfs", floorDbfs(result.buffer)},
        {"bands", octaveBands(stats, in.sampleRate())},
        {"gated_fraction", static_cast<double>(stats.gatedBins) / static_cast<double>(totalBins)},
        {"profile_mean_db", profileMean},
    };
    return result;
}

nlohmann::json DenoiseOp::toJson() const
{
    auto j = baseJson();
    j["reduction_db"] = params.reductionDb;
    j["sensitivity"] = params.sensitivity;
    j["knee_db"] = params.kneeDb;
    j["freq_smoothing_hz"] = params.freqSmoothingHz;
    j["time_smoothing_ms"] = params.timeSmoothingMs;
    j["fft_size"] = params.fftSize;
    j["link_channels"] = params.linkChannels;
    j["noise_regions"] = detail::regionsToJson(params.noiseRegions);
    j["keep_regions"] = detail::regionsToJson(params.keepRegions);
    return j;
}

void DenoiseOp::fromJson(const nlohmann::json& j)
{
    baseFromJson(j);
    params.reductionDb = detail::readClamped(j, "reduction_db", params.reductionDb, 0.0, 48.0);
    params.sensitivity = detail::readClamped(j, "sensitivity", params.sensitivity, 0.0, 4.0);
    params.kneeDb = detail::readClamped(j, "knee_db", params.kneeDb, 0.0, 6.0);
    params.freqSmoothingHz =
        detail::readClamped(j, "freq_smoothing_hz", params.freqSmoothingHz, 0.0, 1000.0);
    params.timeSmoothingMs =
        detail::readClamped(j, "time_smoothing_ms", params.timeSmoothingMs, 0.0, 300.0);
    if (j.contains("fft_size"))
        params.fftSize = nearestFftSize(j.at("fft_size").get<double>());
    params.linkChannels = detail::readBool(j, "link_channels", params.linkChannels);
    params.noiseRegions = detail::readRegions(j, "noise_regions", params.noiseRegions);
    params.keepRegions = detail::readRegions(j, "keep_regions", params.keepRegions);
}

} // namespace clipclean
