#include "TestSignals.hpp"
#include "clipclean/Chain.hpp"
#include "clipclean/ops/SpotFix.hpp"
#include "clipclean/ops/Trim.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cmath>

using namespace clipclean;
using testsig::seconds;

namespace {

constexpr double fs = 48000.0;

// 1 s of noise at -60 dBFS RMS with a 20 ms burst 10 dB louder at 0.5 s.
AudioBuffer bumpInNoise()
{
    AudioBuffer b(1, seconds(1.0, fs), fs);
    testsig::addWhiteNoise(b, -60.0, 21);
    const auto start = seconds(0.5, fs);
    const auto end = seconds(0.52, fs);
    for (std::size_t i = start; i < end; ++i)
        b.channel(0)[i] *= std::pow(10.0f, 10.0f / 20.0f);
    return b;
}

std::int64_t frame(double s)
{
    return static_cast<std::int64_t>(seconds(s, fs));
}

} // namespace

TEST_CASE("Spot fix brings a bump down to the level around it")
{
    const auto in = bumpInNoise();
    SpotFixOp op;
    op.params.regions = {{frame(0.5), frame(0.52)}};
    const auto result = op.process(in, {});

    const double around = testsig::energyDb(in, 0, seconds(0.45, fs), seconds(0.5, fs));
    // Away from the fades, which ramp from full level.
    const double fixed =
        testsig::energyDb(result.buffer, 0, seconds(0.505, fs), seconds(0.515, fs));
    CAPTURE(around, fixed);
    REQUIRE(std::abs(fixed - around) < 1.0);

    for (std::size_t i = 0; i < in.numFrames(); ++i)
        if (i < seconds(0.5, fs) || i >= seconds(0.52, fs))
            REQUIRE(result.buffer.channel(0)[i] == in.channel(0)[i]);

    const auto& region = result.report["regions"][0];
    REQUIRE(std::abs(region["gain_db"][0].get<double>() - -10.0) < 1.0);
}

TEST_CASE("Spot fix never boosts")
{
    AudioBuffer in(1, seconds(1.0, fs), fs);
    testsig::addWhiteNoise(in, -40.0, 4);
    for (auto i = seconds(0.5, fs); i < seconds(0.52, fs); ++i)
        in.channel(0)[i] *= 0.1f;
    SpotFixOp op;
    op.params.regions = {{frame(0.5), frame(0.52)}};
    REQUIRE(op.process(in, {}).buffer == in);
}

TEST_CASE("Spot fix gain mode applies exactly the gain between the fades")
{
    const auto in = bumpInNoise();
    SpotFixOp op;
    op.params.mode = SpotFixMode::gain;
    op.params.gainDb = -20.0;
    op.params.regions = {{frame(0.5), frame(0.52)}};
    const auto out = op.process(in, {}).buffer;
    const auto g = std::pow(10.0, -20.0 / 20.0);
    for (auto i = seconds(0.506, fs); i < seconds(0.514, fs); ++i)
        REQUIRE(std::abs(out.channel(0)[i] - in.channel(0)[i] * g) < 1e-7);
}

TEST_CASE("Spot fix merges overlapping regions and shortens fades on short regions")
{
    const auto in = bumpInNoise();
    SpotFixOp op;
    op.params.regions = {{frame(0.51), frame(0.52)}, {frame(0.5), frame(0.515)}};
    const auto result = op.process(in, {});
    REQUIRE(result.report["regions"].size() == 1);

    SpotFixOp tiny;
    tiny.params.regions = {{frame(0.5), frame(0.5) + 10}};
    REQUIRE(tiny.process(in, {}).buffer.numFrames() == in.numFrames());
}

TEST_CASE("Spot fix doesn't fade in from the edge of the clip")
{
    const auto in = bumpInNoise();
    SpotFixOp op;
    op.params.mode = SpotFixMode::gain;
    op.params.gainDb = -20.0;
    op.params.regions = {{0, frame(0.05)}, {frame(0.95), frame(1.0)}};
    const auto out = op.process(in, {}).buffer;
    const auto g = std::pow(10.0, -20.0 / 20.0);
    const auto last = in.numFrames() - 1;
    REQUIRE(std::abs(out.channel(0)[0] - in.channel(0)[0] * g) < 1e-7);
    REQUIRE(std::abs(out.channel(0)[last] - in.channel(0)[last] * g) < 1e-7);
}

TEST_CASE("Spot fix without regions passes through with a warning")
{
    const auto in = bumpInNoise();
    const auto result = SpotFixOp{}.process(in, {});
    REQUIRE(result.buffer == in);
    REQUIRE(result.warnings.size() == 1);
}

TEST_CASE("Spot fix after trim passes through with a warning")
{
    const auto in = bumpInNoise();
    Chain chain;
    auto trim = std::make_unique<TrimOp>();
    trim->params.mode = TrimMode::manual;
    trim->params.startMs = 100.0;
    trim->params.endMs = 900.0;
    chain.ops.push_back(std::move(trim));
    auto spot = std::make_unique<SpotFixOp>();
    spot->params.regions = {{frame(0.5), frame(0.52)}};
    chain.ops.push_back(std::move(spot));
    const auto result = chain.render(in);
    REQUIRE(result.warnings.size() == 1);
    REQUIRE(result.warnings[0].opType == "spot_fix");
}
