#include "TestSignals.hpp"
#include "clipclean/Analysis.hpp"
#include "clipclean/dsp/Loudness.hpp"
#include "clipclean/ops/Normalize.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace clipclean;
using testsig::seconds;

namespace {
constexpr double fs = 48000.0;

AudioBuffer pink(double durationSeconds)
{
    AudioBuffer b(2, seconds(durationSeconds, fs), fs);
    testsig::addPinkNoise(b, 0.05, 99);
    return b;
}
} // namespace

TEST_CASE("Normalize LUFS hits the target")
{
    const auto in = pink(10.0);
    NormalizeOp op;
    op.params = {NormalizeMode::lufs, -18.0, 0.0};
    const auto result = op.process(in, {});
    const auto loudness = dsp::measureLoudness(result.buffer);
    REQUIRE(loudness.integratedLufs.has_value());
    REQUIRE(std::abs(*loudness.integratedLufs - -18.0) <= 0.1);
    REQUIRE(result.warnings.empty());
}

TEST_CASE("Normalize LUFS respects the true peak ceiling")
{
    const auto in = pink(10.0);
    NormalizeOp op;
    op.params = {NormalizeMode::lufs, -6.0, -1.0};
    const auto result = op.process(in, {});
    const auto loudness = dsp::measureLoudness(result.buffer);
    REQUIRE(loudness.truePeakDbtp <= -1.0 + 0.01);
    REQUIRE(*loudness.integratedLufs < -6.0);
    REQUIRE(result.warnings.size() == 1);
    REQUIRE(result.warnings[0].find("ceiling") != std::string::npos);
}

TEST_CASE("Normalize peak is exact")
{
    const auto in = pink(1.0);
    NormalizeOp op;
    op.params = {NormalizeMode::peak, -3.0, -1.0};
    const auto out = op.process(in, {}).buffer;
    REQUIRE(std::abs(samplePeakDbfs(out) - -3.0) <= 0.01);
}

TEST_CASE("Normalize RMS hits the target")
{
    const auto in = pink(1.0);
    NormalizeOp op;
    op.params = {NormalizeMode::rms, -30.0, 0.0};
    const auto out = op.process(in, {}).buffer;
    REQUIRE(std::abs(rmsDbfs(out) - -30.0) <= 0.01);
}

TEST_CASE("Normalize LUFS on a clip shorter than 400 ms measures without gating")
{
    const auto in = pink(0.2);
    NormalizeOp op;
    op.params = {NormalizeMode::lufs, -18.0, 0.0};
    const auto result = op.process(in, {});
    REQUIRE(result.warnings.size() == 1);
    REQUIRE(result.warnings[0].find("400 ms") != std::string::npos);
    const auto loudness = dsp::measureLoudness(result.buffer);
    REQUIRE(std::abs(*loudness.ungatedLufs - -18.0) <= 0.1);
}

TEST_CASE("Normalize of silence does nothing and warns")
{
    AudioBuffer in(1, 1000, fs);
    const auto result = NormalizeOp{}.process(in, {});
    REQUIRE(result.buffer == in);
    REQUIRE(result.warnings.size() == 1);
}
