#include "TestSignals.hpp"
#include "clipclean/Analysis.hpp"
#include "clipclean/ops/DcRemove.hpp"
#include "clipclean/ops/Fade.hpp"
#include "clipclean/ops/Gain.hpp"
#include "clipclean/ops/Trim.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cmath>

using namespace clipclean;
using testsig::seconds;

namespace {
}

TEST_CASE("Gain is exact")
{
    AudioBuffer in(2, 1000, 48000.0);
    testsig::addWhiteNoise(in, -10.0, 3);
    GainOp op;
    op.params.gainDb = GENERATE(-60.0, -6.0, 0.0, 3.5, 24.0);
    const auto out = op.process(in, {}).buffer;

    const auto factor = static_cast<float>(std::pow(10.0, op.params.gainDb / 20.0));
    for (std::size_t ch = 0; ch < 2; ++ch)
        for (std::size_t i = 0; i < in.numFrames(); ++i)
            REQUIRE(out.channel(ch)[i] == in.channel(ch)[i] * factor);
}

TEST_CASE("DC remove takes out an offset without touching the signal")
{
    const double fs = 48000.0;
    AudioBuffer in(1, seconds(2.0, fs), fs);
    testsig::addSine(in, 1000.0, -6.0, 0, in.numFrames());
    for (std::size_t i = 0; i < in.numFrames(); ++i)
        in.channel(0)[i] += 0.1f;

    const auto out = DcRemoveOp{}.process(in, {}).buffer;
    const auto a = analyze(out.sliced(seconds(0.5, fs), seconds(1.5, fs)));
    REQUIRE(std::abs(a.dcOffset[0]) < 1e-4);
    const double before = testsig::toneDb(in, 0, 1000.0, seconds(0.5, fs), seconds(1.5, fs));
    const double after = testsig::toneDb(out, 0, 1000.0, seconds(0.5, fs), seconds(1.5, fs));
    REQUIRE(std::abs(after - before) < 0.01);
}

TEST_CASE("Fade curves")
{
    const double fs = 48000.0;
    const auto curve = GENERATE(FadeCurve::linear, FadeCurve::equalPower, FadeCurve::exponential);
    CAPTURE(static_cast<int>(curve));

    AudioBuffer in(1, 48000, fs);
    for (std::size_t i = 0; i < in.numFrames(); ++i)
        in.channel(0)[i] = 1.0f;

    FadeOp op;
    op.params = {100.0, 200.0, curve};
    const auto out = op.process(in, {}).buffer;
    const float* y = out.channel(0);
    const std::size_t fadeIn = 4800;
    const std::size_t fadeOut = 9600;
    const std::size_t n = in.numFrames();

    REQUIRE(y[0] == 0.0f);
    REQUIRE(y[n - 1] == 0.0f);
    REQUIRE(y[fadeIn] == 1.0f);
    REQUIRE(y[n - fadeOut - 1] == 1.0f);
    REQUIRE(std::abs(y[fadeIn / 2] - fadeGain(curve, 0.5)) < 1e-6);
    REQUIRE(std::abs(y[n - fadeOut + fadeOut / 2] - fadeGain(curve, (fadeOut / 2 - 1) / 9600.0)) <
            1e-6);
}

TEST_CASE("Fade formulas")
{
    REQUIRE(fadeGain(FadeCurve::linear, 0.25) == 0.25);
    REQUIRE(std::abs(fadeGain(FadeCurve::equalPower, 0.5) - std::sqrt(0.5)) < 1e-12);
    REQUIRE(fadeGain(FadeCurve::exponential, 0.0) == 0.0);
    REQUIRE(std::abs(fadeGain(FadeCurve::exponential, 1.0) - 1.0) < 1e-12);
}

TEST_CASE("Fades longer than the clip are scaled down proportionally")
{
    AudioBuffer in(1, 300, 48000.0);
    for (std::size_t i = 0; i < in.numFrames(); ++i)
        in.channel(0)[i] = 1.0f;
    FadeOp op;
    op.params = {10.0, 20.0, FadeCurve::linear}; // 480 + 960 frames
    const auto out = op.process(in, {}).buffer;
    // Scaled to 100 + 200 frames.
    REQUIRE(std::abs(out.channel(0)[50] - 0.5f) < 1e-6);
    REQUIRE(out.channel(0)[0] == 0.0f);
    REQUIRE(out.channel(0)[299] == 0.0f);
}

TEST_CASE("Trim silence")
{
    const double fs = 48000.0;
    AudioBuffer in(2, seconds(1.2, fs), fs);
    testsig::addSine(in, 500.0, -20.0, seconds(0.3, fs), seconds(0.8, fs));

    TrimOp op;
    op.params.padMs = 10.0;
    const auto out = op.process(in, {}).buffer;

    const double tolerance = static_cast<double>(seconds(0.005, fs));
    const double expected = static_cast<double>(seconds(0.5 + 2 * 0.010, fs));
    CAPTURE(out.numFrames(), expected);
    REQUIRE(std::abs(static_cast<double>(out.numFrames()) - expected) <= 2 * tolerance);

    // The tone starts within the window after the 10 ms pad.
    std::size_t firstLoud = 0;
    while (std::abs(out.channel(0)[firstLoud]) < 1e-4f)
        ++firstLoud;
    REQUIRE(std::abs(static_cast<double>(firstLoud) - static_cast<double>(seconds(0.010, fs))) <=
            tolerance);
}

TEST_CASE("Trim of a silent clip does nothing and warns")
{
    AudioBuffer in(1, 1000, 48000.0);
    const auto result = TrimOp{}.process(in, {});
    REQUIRE(result.buffer == in);
    REQUIRE(result.warnings.size() == 1);
}

TEST_CASE("Trim selection and manual")
{
    AudioBuffer in(1, 48000, 48000.0);
    testsig::addWhiteNoise(in, -20.0, 5);

    TrimOp sel;
    sel.params.mode = TrimMode::selection;
    sel.params.startFrame = 100;
    sel.params.endFrame = 2100;
    REQUIRE(sel.process(in, {}).buffer == in.sliced(100, 2100));

    TrimOp manual;
    manual.params.mode = TrimMode::manual;
    manual.params.startMs = 250.0;
    manual.params.endMs = 500.0;
    REQUIRE(manual.process(in, {}).buffer == in.sliced(12000, 24000));
}
