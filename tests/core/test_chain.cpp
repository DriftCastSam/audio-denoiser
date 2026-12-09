#include "TestSignals.hpp"
#include "clipclean/Analysis.hpp"
#include "clipclean/Chain.hpp"
#include "clipclean/Serialization.hpp"
#include "clipclean/dsp/Dither.hpp"
#include "clipclean/ops/Denoise.hpp"
#include "clipclean/ops/Eq.hpp"
#include "clipclean/ops/Fade.hpp"
#include "clipclean/ops/Gain.hpp"
#include "clipclean/ops/Normalize.hpp"
#include "clipclean/ops/SpotFix.hpp"
#include "clipclean/ops/Trim.hpp"

#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

using namespace clipclean;
using testsig::seconds;

namespace {

Chain everyOpChanged()
{
    Chain chain = defaultChain();
    for (auto& op : chain.ops)
        op->setEnabled(true);
    auto& denoise = dynamic_cast<DenoiseOp&>(*chain.ops[1]);
    denoise.params = {20.0,          2.0, 200.0, 60.0, 4096, true, 2.5, {{100, 2000}, {5000, 9000}},
                      {{3000, 3500}}};
    auto& eq = dynamic_cast<EqOp&>(*chain.ops[2]);
    eq.params.bands = {{EqBandKind::lowCut, 80.0, 0.0, 0.707, 36},
                       {EqBandKind::peak, 3000.0, -3.0, 1.2, 12},
                       {EqBandKind::notch, 60.0, 0.0, 10.0, 12},
                       {EqBandKind::highShelf, 8000.0, 2.0, 0.9, 12}};
    auto& trim = dynamic_cast<TrimOp&>(*chain.ops[3]);
    trim.params.mode = TrimMode::selection;
    trim.params.startFrame = 10;
    trim.params.endFrame = 5000;
    auto& normalize = dynamic_cast<NormalizeOp&>(*chain.ops[4]);
    normalize.params = {NormalizeMode::lufs, -20.0, -2.0};
    auto& fade = dynamic_cast<FadeOp&>(*chain.ops[5]);
    fade.params = {7.0, 30.0, FadeCurve::exponential};
    auto gain = std::make_unique<GainOp>();
    gain->params.gainDb = -4.5;
    gain->setEnabled(false);
    chain.ops.push_back(std::move(gain));
    auto spot = std::make_unique<SpotFixOp>();
    spot->params = {{{400, 900}}, SpotFixMode::gain, -15.0, 8.0};
    chain.ops.push_back(std::move(spot));
    return chain;
}

} // namespace

TEST_CASE("Every op round-trips through JSON")
{
    const auto chain = everyOpChanged();
    const auto j = chainToJson(chain);
    const auto parsed = chainFromJson(j);
    REQUIRE(parsed.error.empty());
    REQUIRE(parsed.chain.has_value());
    REQUIRE(chainToJson(*parsed.chain) == j);

    const auto text = parseChain(serializeChain(chain));
    REQUIRE(text.chain.has_value());
    REQUIRE(chainToJson(*text.chain) == j);
}

TEST_CASE("Presets leave regions out, sidecars keep them")
{
    const auto chain = everyOpChanged();
    const auto preset = chainToJson(chain, Regions::omit);
    const auto sidecar = chainToJson(chain);
    REQUIRE_FALSE(preset["ops"][1].contains("noise_regions"));
    REQUIRE_FALSE(preset["ops"][1].contains("keep_regions"));
    REQUIRE_FALSE(preset["ops"][7].contains("regions"));
    REQUIRE(sidecar["ops"][1]["noise_regions"] ==
            nlohmann::json::parse("[[100,2000],[5000,9000]]"));
    REQUIRE(sidecar["ops"][7]["regions"] == nlohmann::json::parse("[[400,900]]"));

    const auto parsed = chainFromJson(preset);
    REQUIRE(dynamic_cast<DenoiseOp&>(*parsed.chain->ops[1]).params.noiseRegions.empty());
}

TEST_CASE("Invalid regions are dropped on load")
{
    const auto parsed = parseChain(R"({
        "format": "clipclean-chain", "version": 1,
        "ops": [ { "type": "denoise", "noise_regions": [[100, 50], [-5, 10], [0, 480]] } ]
    })");
    REQUIRE(parsed.chain.has_value());
    const auto& regions = dynamic_cast<DenoiseOp&>(*parsed.chain->ops[0]).params.noiseRegions;
    REQUIRE(regions == std::vector<Region>{{0, 480}});
}

TEST_CASE("Unknown op types are preserved")
{
    const auto j = nlohmann::json::parse(R"({
        "format": "clipclean-chain", "version": 1,
        "ops": [ { "type": "gain", "enabled": true, "gain_db": 2.0 },
                 { "type": "reverb", "enabled": false, "size": 3, "extra": [1, 2] } ]
    })");
    const auto parsed = chainFromJson(j);
    REQUIRE(parsed.chain.has_value());
    REQUIRE(parsed.warnings.size() == 1);
    REQUIRE(chainToJson(*parsed.chain)["ops"][1] == j["ops"][1]);

    AudioBuffer in(1, 10, 48000.0);
    const auto result = parsed.chain->ops[1]->process(in, {});
    REQUIRE(result.buffer == in);
    REQUIRE(result.warnings.size() == 1);
}

TEST_CASE("Out-of-range values are clamped on load")
{
    const auto parsed = parseChain(R"({
        "format": "clipclean-chain", "version": 1,
        "ops": [ { "type": "gain", "gain_db": 100 },
                 { "type": "denoise", "fft_size": 3000, "reduction_db": -5, "sensitivity": 9,
                   "knee_db": 9 },
                 { "type": "eq", "bands": [ { "kind": "low_cut", "freq": 5, "slope_db_oct": 28 },
                                             { "kind": "peak", "q": 50, "gain_db": -99 } ] },
                 { "type": "normalize", "mode": "lufs", "target": 0 },
                 { "type": "fade", "in_ms": -1, "out_ms": 99999, "curve": "bogus" } ]
    })");
    REQUIRE(parsed.chain.has_value());
    const auto& ops = parsed.chain->ops;
    REQUIRE(dynamic_cast<GainOp&>(*ops[0]).params.gainDb == 24.0);
    const auto& dn = dynamic_cast<DenoiseOp&>(*ops[1]).params;
    REQUIRE(dn.fftSize == 2048);
    REQUIRE(dn.reductionDb == 0.0);
    REQUIRE(dn.sensitivity == 4.0);
    REQUIRE(dn.kneeDb == 6.0);
    const auto& bands = dynamic_cast<EqOp&>(*ops[2]).params.bands;
    REQUIRE(bands[0].freq == 20.0);
    REQUIRE(bands[0].slopeDbOct == 24);
    REQUIRE(bands[1].q == 18.0);
    REQUIRE(bands[1].gainDb == -24.0);
    REQUIRE(dynamic_cast<NormalizeOp&>(*ops[3]).params.target == -6.0);
    const auto& fade = dynamic_cast<FadeOp&>(*ops[4]).params;
    REQUIRE(fade.inMs == 0.0);
    REQUIRE(fade.outMs == 5000.0);
    REQUIRE(fade.curve == FadeCurve::equalPower);
}

TEST_CASE("Invalid chain files are rejected without throwing")
{
    REQUIRE_FALSE(parseChain("not json").chain.has_value());
    REQUIRE_FALSE(parseChain(R"({"format":"something-else","version":1})").chain.has_value());
    REQUIRE_FALSE(parseChain(R"({"format":"clipclean-chain","version":2})").chain.has_value());
    REQUIRE_FALSE(
        parseChain(
            R"({"format":"clipclean-chain","version":1,"ops":[{"type":"gain","gain_db":"loud"}]})")
            .chain.has_value());
}

TEST_CASE("Rendering is deterministic")
{
    const double fs = 48000.0;
    AudioBuffer in(2, seconds(3.0, fs), fs);
    testsig::addWhiteNoise(in, -40.0, 42);
    testsig::addSine(in, 700.0, -10.0, seconds(1.0, fs), seconds(2.0, fs));
    Chain chain = defaultChain();
    chain.ops[1]->setEnabled(true);
    chain.ops[4]->setEnabled(true);
    dynamic_cast<DenoiseOp&>(*chain.ops[1]).params.noiseRegions = {
        {0, static_cast<std::int64_t>(seconds(0.8, fs))}};
    const auto a = chain.render(in);
    const auto b = chain.render(in);
    REQUIRE(a.buffer == b.buffer);
    REQUIRE_FALSE(a.buffer == in);
}

TEST_CASE("Disabled ops are skipped and an empty chain copies the input")
{
    AudioBuffer in(1, 100, 48000.0);
    in.channel(0)[5] = 0.25f;
    Chain chain;
    REQUIRE(chain.render(in).buffer == in);

    auto gain = std::make_unique<GainOp>();
    gain->params.gainDb = 6.0;
    gain->setEnabled(false);
    chain.ops.push_back(std::move(gain));
    REQUIRE(chain.render(in).buffer == in);
}

TEST_CASE("A cancelled render reports cancellation")
{
    AudioBuffer in(1, 100, 48000.0);
    const std::atomic<bool> cancel{true};
    const auto result = defaultChain().render(in, {}, &cancel);
    REQUIRE(result.cancelled);
}

TEST_CASE("Analysis")
{
    const double fs = 48000.0;
    AudioBuffer in(2, seconds(1.0, fs), fs);
    testsig::addSine(in, 1000.0, -6.0, 0, in.numFrames());
    for (std::size_t i = 0; i < in.numFrames(); ++i)
        in.channel(1)[i] += 0.01f;
    in.channel(0)[100] = 1.0f;

    const auto a = analyze(in);
    REQUIRE(a.numChannels == 2);
    REQUIRE(a.durationSeconds == 1.0);
    REQUIRE(a.samplePeakDbfs[0] == 0.0);
    REQUIRE(std::abs(a.samplePeakDbfs[1] - 20.0 * std::log10(std::pow(10.0, -6.0 / 20.0) + 0.01)) <
            0.01);
    REQUIRE(a.clippedSamples == 1);
    REQUIRE(std::abs(a.dcOffset[1] - 0.01) < 1e-4);
    REQUIRE(a.integratedLufs.has_value());
    REQUIRE(a.truePeakDbtp >= a.samplePeakDbfs[0]);
}

TEST_CASE("TPDF dither is deterministic and stays within one LSB of rounding")
{
    AudioBuffer in(1, 10000, 48000.0);
    testsig::addWhiteNoise(in, -20.0, 8);
    const auto a = dsp::quantizeTpdf(in, 16, 5);
    const auto b = dsp::quantizeTpdf(in, 16, 5);
    REQUIRE(a == b);
    for (std::size_t i = 0; i < in.numFrames(); ++i) {
        const double exact = in.channel(0)[i] * 32767.0;
        REQUIRE(std::abs(a[0][i] - exact) <= 1.5);
    }

    AudioBuffer loud(1, 2, 48000.0);
    loud.channel(0)[0] = 2.0f;
    loud.channel(0)[1] = -2.0f;
    const auto clamped = dsp::quantizeTpdf(loud, 16);
    REQUIRE(clamped[0][0] == 32767);
    REQUIRE(clamped[0][1] == -32768);
}
