#include "TestSignals.hpp"
#include "clipclean/Chain.hpp"
#include "clipclean/ops/Denoise.hpp"
#include "clipclean/ops/Gain.hpp"
#include "clipclean/ops/Trim.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>

using namespace clipclean;
using testsig::seconds;

namespace {

constexpr double fs = 48000.0;

// 4 s: noise only for 0.5 s, then 440 Hz + 1 kHz at -12 dBFS each gated on for 1 s, off for
// 1 s, on for 1 s, off for 0.5 s. White noise at -40 dBFS throughout.
AudioBuffer tonesOverNoise(std::size_t channels)
{
    AudioBuffer b(channels, seconds(4.0, fs), fs);
    testsig::addWhiteNoise(b, -40.0, 1234);
    for (double on : {0.5, 2.5}) {
        testsig::addSine(b, 440.0, -12.0, seconds(on, fs), seconds(on + 1.0, fs));
        testsig::addSine(b, 1000.0, -12.0, seconds(on, fs), seconds(on + 1.0, fs));
    }
    return b;
}

std::int64_t frame(double s)
{
    return static_cast<std::int64_t>(seconds(s, fs));
}

DenoiseOp learningFirstHalfSecond()
{
    DenoiseOp op;
    op.params.noiseRegions = {{0, frame(0.5)}};
    return op;
}

double noiseReductionDb(const AudioBuffer& before, const AudioBuffer& after, std::size_t ch)
{
    // Noise-only stretches, away from tone edges where time smoothing legitimately lets noise
    // through.
    const double inA = testsig::energyDb(before, ch, seconds(0.05, fs), seconds(0.45, fs));
    const double outA = testsig::energyDb(after, ch, seconds(0.05, fs), seconds(0.45, fs));
    const double inB = testsig::energyDb(before, ch, seconds(1.6, fs), seconds(2.4, fs));
    const double outB = testsig::energyDb(after, ch, seconds(1.6, fs), seconds(2.4, fs));
    return std::min(inA - outA, inB - outB);
}

double toneChangeDb(const AudioBuffer& before, const AudioBuffer& after, double freq, double on)
{
    return testsig::toneDb(after, 0, freq, seconds(on + 0.2, fs), seconds(on + 0.8, fs)) -
           testsig::toneDb(before, 0, freq, seconds(on + 0.2, fs), seconds(on + 0.8, fs));
}

} // namespace

TEST_CASE("Denoise removes stationary noise and keeps tones")
{
    const auto in = tonesOverNoise(1);
    const auto op = learningFirstHalfSecond();
    const auto out = op.process(in, {}).buffer;

    const double reduction = noiseReductionDb(in, out, 0);
    CAPTURE(reduction);
    REQUIRE(reduction >= op.params.reductionDb - 2.0);

    for (double freq : {440.0, 1000.0})
        for (double on : {0.5, 2.5}) {
            const double change = toneChangeDb(in, out, freq, on);
            CAPTURE(freq, on, change);
            REQUIRE(std::abs(change) < 0.5);
        }
}

TEST_CASE("A narrower knee removes more noise, and a zero knee is a hard gate")
{
    const auto in = tonesOverNoise(1);
    double previous = 0.0;
    for (double knee : {6.0, 3.0, 1.0, 0.0}) {
        auto op = learningFirstHalfSecond();
        op.params.kneeDb = knee;
        const auto out = op.process(in, {}).buffer;
        const double reduction = noiseReductionDb(in, out, 0);
        CAPTURE(knee, reduction);
        REQUIRE(std::isfinite(reduction));
        REQUIRE(reduction > previous);
        previous = reduction;
    }
}

TEST_CASE("Denoise without noise regions passes through with a warning")
{
    const auto in = tonesOverNoise(1);
    const auto result = DenoiseOp{}.process(in, {});
    REQUIRE(result.buffer == in);
    REQUIRE(result.warnings.size() == 1);
    REQUIRE(result.warnings[0].find("noise region") != std::string::npos);
}

TEST_CASE("Denoise warns when little noise is marked and points to Spot fix")
{
    const auto in = tonesOverNoise(1);
    DenoiseOp op;
    op.params.noiseRegions = {{0, frame(0.1)}};
    const auto result = op.process(in, {});
    REQUIRE_FALSE(result.warnings.empty());
    REQUIRE(result.warnings[0].find("unreliable") != std::string::npos);
    REQUIRE(result.warnings[0].find("Spot fix") != std::string::npos);
}

TEST_CASE("Denoise after gain still removes the noise")
{
    const auto in = tonesOverNoise(1);
    Chain chain;
    auto gain = std::make_unique<GainOp>();
    gain->params.gainDb = 6.0;
    chain.ops.push_back(std::move(gain));
    chain.ops.push_back(std::make_unique<DenoiseOp>(learningFirstHalfSecond()));

    const auto result = chain.render(in);
    REQUIRE(result.warnings.empty());

    Chain gainOnly;
    gainOnly.ops.push_back(chain.ops[0]->clone());
    const auto louder = gainOnly.render(in).buffer;

    const double reduction = noiseReductionDb(louder, result.buffer, 0);
    CAPTURE(reduction);
    REQUIRE(reduction >= DenoiseOp{}.params.reductionDb - 2.0);
}

TEST_CASE("Denoise after trim passes through with a warning")
{
    const auto in = tonesOverNoise(1);
    Chain chain;
    auto trim = std::make_unique<TrimOp>();
    trim->params.mode = TrimMode::manual;
    trim->params.startMs = 100.0;
    trim->params.endMs = 3000.0;
    chain.ops.push_back(std::move(trim));
    chain.ops.push_back(std::make_unique<DenoiseOp>(learningFirstHalfSecond()));

    const auto result = chain.render(in);
    REQUIRE(result.warnings.size() == 1);
    REQUIRE(result.warnings[0].opType == "denoise");
    REQUIRE(result.buffer == in.sliced(seconds(0.1, fs), seconds(3.0, fs)));
}

TEST_CASE("Denoise processes stereo channels independently or linked")
{
    auto in = tonesOverNoise(2);
    auto op = learningFirstHalfSecond();
    for (bool linked : {false, true}) {
        op.params.linkChannels = linked;
        const auto out = op.process(in, {}).buffer;
        for (std::size_t ch = 0; ch < 2; ++ch)
            REQUIRE(noiseReductionDb(in, out, ch) >= op.params.reductionDb - 2.0);
    }
}

TEST_CASE("Denoise stops when cancelled")
{
    const auto in = tonesOverNoise(1);
    const std::atomic<bool> cancel{true};
    const auto result = learningFirstHalfSecond().process(in, {&cancel});
    REQUIRE(result.cancelled);
}

TEST_CASE("A second layer learns from what the first left behind")
{
    // A 3 kHz whine starts at 0.5 s, after the stretch layer 1 learns from, so layer 1 treats it
    // as wanted sound. Layer 2 learns from a stretch where only the whine is left.
    auto in = tonesOverNoise(1);
    testsig::addSine(in, 3000.0, -30.0, seconds(0.5, fs), in.numFrames());

    Chain chain;
    chain.ops.push_back(std::make_unique<DenoiseOp>(learningFirstHalfSecond()));
    auto layer2 = std::make_unique<DenoiseOp>();
    layer2->params.noiseRegions = {{frame(1.6), frame(2.4)}};
    chain.ops.push_back(std::move(layer2));

    Chain firstOnly;
    firstOnly.ops.push_back(chain.ops[0]->clone());
    const auto afterLayer1 = firstOnly.render(in).buffer;
    const auto afterLayer2 = chain.render(in).buffer;

    const double whineLayer1 =
        testsig::toneDb(afterLayer1, 0, 3000.0, seconds(1.6, fs), seconds(2.4, fs));
    const double whineLayer2 =
        testsig::toneDb(afterLayer2, 0, 3000.0, seconds(1.6, fs), seconds(2.4, fs));
    CAPTURE(whineLayer1, whineLayer2);
    REQUIRE(whineLayer1 - whineLayer2 >= DenoiseOp{}.params.reductionDb - 2.0);

    for (double freq : {440.0, 1000.0})
        REQUIRE(std::abs(toneChangeDb(afterLayer1, afterLayer2, freq, 0.5)) < 0.5);
}

TEST_CASE("Keep regions pass the input through")
{
    const auto in = tonesOverNoise(1);
    auto op = learningFirstHalfSecond();
    const auto plain = op.process(in, {}).buffer;

    op.params.keepRegions = {{frame(1.7), frame(2.2)}};
    const auto kept = op.process(in, {}).buffer;
    const auto ramp = static_cast<std::int64_t>(seconds(0.005, fs));

    for (std::size_t i = 0; i < in.numFrames(); ++i) {
        const auto pos = static_cast<std::int64_t>(i);
        if (pos >= frame(1.7) && pos < frame(2.2))
            REQUIRE(kept.channel(0)[i] == in.channel(0)[i]);
        else if (pos < frame(1.7) - ramp || pos >= frame(2.2) + ramp)
            REQUIRE(kept.channel(0)[i] == plain.channel(0)[i]);
    }
}

TEST_CASE("Removed audio is the op's input minus its output")
{
    const auto in = tonesOverNoise(1);
    Chain chain = defaultChain();
    chain.ops[1]->setEnabled(true);
    dynamic_cast<DenoiseOp&>(*chain.ops[1]).params.noiseRegions = {{0, frame(0.5)}};

    RenderOptions options;
    options.removedOf = 1;
    const auto result = chain.render(in, options);
    REQUIRE(result.removed.has_value());

    Chain upToDenoise;
    upToDenoise.ops.push_back(chain.ops[0]->clone());
    const auto denoiseInput = upToDenoise.render(in).buffer;
    upToDenoise.ops.push_back(chain.ops[1]->clone());
    const auto denoiseOutput = upToDenoise.render(in).buffer;

    for (std::size_t i = 0; i < in.numFrames(); ++i)
        REQUIRE(std::abs(denoiseOutput.channel(0)[i] + result.removed->channel(0)[i] -
                         denoiseInput.channel(0)[i]) < 1e-6f);

    // What was removed is mostly noise: plenty of it in the noise-only stretch, next to nothing
    // of the tones.
    const double removedNoise = testsig::energyDb(*result.removed, 0, 0, seconds(0.5, fs));
    const double removedTone =
        testsig::toneDb(*result.removed, 0, 1000.0, seconds(0.7, fs), seconds(1.3, fs));
    CAPTURE(removedNoise, removedTone);
    REQUIRE(removedNoise > -45.0);
    REQUIRE(removedTone < -40.0);
}

TEST_CASE("Removed audio for a disabled op warns")
{
    const auto in = tonesOverNoise(1);
    RenderOptions options;
    options.removedOf = 1;
    const auto result = defaultChain().render(in, options);
    REQUIRE_FALSE(result.removed.has_value());
    REQUIRE(result.warnings.back().message.find("disabled") != std::string::npos);
}

TEST_CASE("Denoise report matches the audio")
{
    const auto in = tonesOverNoise(1);
    const auto result = learningFirstHalfSecond().process(in, {});
    const auto& r = result.report;
    REQUIRE(r.is_object());

    const double energyIn = testsig::energyDb(in, 0, 0, in.numFrames());
    const double energyOut = testsig::energyDb(result.buffer, 0, 0, in.numFrames());
    REQUIRE(std::abs(r["removed_db"].get<double>() - (energyOut - energyIn)) < 0.1);
    REQUIRE(r["noise_seconds"].get<double>() == 0.5);
    REQUIRE(r["profile_mean_db"].size() == 1025);
    REQUIRE(r["floor_after_dbfs"].get<double>() < r["floor_before_dbfs"].get<double>() - 8.0);

    // Octave bands holding only noise lose about the reduction; the 1 kHz band holds a tone.
    for (const auto& band : r["bands"]) {
        const double centre = band["centre_hz"].get<double>();
        const double change = band["change_db"].get<double>();
        CAPTURE(centre, change);
        if (centre >= 4000.0)
            REQUIRE(change < -8.0);
        if (centre == 1000.0)
            REQUIRE(change > -0.5);
    }
    const double gated = r["gated_fraction"].get<double>();
    REQUIRE(gated > 0.5);
    REQUIRE(gated < 1.0);
}

TEST_CASE("Denoise with reduction 0 reports no change")
{
    const auto in = tonesOverNoise(1);
    auto op = learningFirstHalfSecond();
    op.params.reductionDb = 0.0;
    const auto r = op.process(in, {}).report;
    REQUIRE(std::abs(r["removed_db"].get<double>()) < 0.01);
    for (const auto& band : r["bands"])
        REQUIRE(std::abs(band["change_db"].get<double>()) < 0.01);
}
