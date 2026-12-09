#include "clipclean/ops/Eq.hpp"

#include "../Util.hpp"
#include "clipclean/dsp/Biquad.hpp"

namespace clipclean {

namespace {

const std::vector<std::pair<const char*, EqBandKind>> kindNames{
    {"peak", EqBandKind::peak},
    {"low_cut", EqBandKind::lowCut},
    {"high_cut", EqBandKind::highCut},
    {"low_shelf", EqBandKind::lowShelf},
    {"high_shelf", EqBandKind::highShelf},
    {"notch", EqBandKind::notch},
};

int nearestSlope(double slope)
{
    const double clamped = std::clamp(slope, 12.0, 48.0);
    return static_cast<int>(std::lround(clamped / 12.0)) * 12;
}

std::vector<dsp::BiquadCoeffs> designSections(const std::vector<EqBand>& bands, double fs)
{
    std::vector<dsp::BiquadCoeffs> sections;
    const double maxFreq = std::min(20000.0, 0.45 * fs);
    for (const auto& band : bands) {
        const double f = std::clamp(band.freq, 20.0, maxFreq);
        const double q = std::clamp(band.q, 0.1, 18.0);
        const double g = std::clamp(band.gainDb, -24.0, 24.0);
        switch (band.kind) {
        case EqBandKind::lowCut:
        case EqBandKind::highCut:
            for (double sectionQ : dsp::butterworthQs(nearestSlope(band.slopeDbOct) / 6))
                sections.push_back(band.kind == EqBandKind::lowCut ? dsp::highPass(fs, f, sectionQ)
                                                                   : dsp::lowPass(fs, f, sectionQ));
            break;
        case EqBandKind::lowShelf:
            sections.push_back(dsp::lowShelf(fs, f, q, g));
            break;
        case EqBandKind::highShelf:
            sections.push_back(dsp::highShelf(fs, f, q, g));
            break;
        case EqBandKind::peak:
            sections.push_back(dsp::peaking(fs, f, q, g));
            break;
        case EqBandKind::notch:
            sections.push_back(dsp::notch(fs, f, q));
            break;
        }
    }
    return sections;
}

std::vector<EqBand> activeBands(const std::vector<EqBand>& bands)
{
    const std::size_t count = std::min(bands.size(), EqOp::maxBands);
    return {bands.begin(), bands.begin() + static_cast<std::ptrdiff_t>(count)};
}

} // namespace

std::vector<double> EqOp::magnitudeResponseDb(const std::vector<double>& freqs, double fs) const
{
    const auto sections = designSections(activeBands(params.bands), fs);
    std::vector<double> response(freqs.size(), 0.0);
    for (std::size_t i = 0; i < freqs.size(); ++i)
        for (const auto& s : sections)
            response[i] += dsp::magnitudeDb(s, freqs[i], fs);
    return response;
}

OpResult EqOp::process(const AudioBuffer& in, const OpContext& ctx) const
{
    OpResult result{in, {}, false};
    const auto sections = designSections(activeBands(params.bands), in.sampleRate());
    if (sections.empty() || in.empty())
        return result;

    for (std::size_t ch = 0; ch < in.numChannels(); ++ch) {
        float* x = result.buffer.channel(ch);
        for (const auto& coeffs : sections) {
            dsp::Biquad filter(coeffs);
            for (std::size_t i = 0; i < in.numFrames(); ++i) {
                if (i % detail::cancelCheckInterval == 0 && ctx.cancelled())
                    return {{}, {}, true};
                x[i] = filter.process(x[i]);
            }
        }
    }
    return result;
}

nlohmann::json EqOp::toJson() const
{
    auto j = baseJson();
    auto bands = nlohmann::json::array();
    for (const auto& b : params.bands) {
        nlohmann::json jb{{"kind", detail::enumName(b.kind, kindNames)}, {"freq", b.freq}};
        if (b.kind == EqBandKind::lowCut || b.kind == EqBandKind::highCut) {
            jb["slope_db_oct"] = b.slopeDbOct;
        } else {
            if (b.kind != EqBandKind::notch)
                jb["gain_db"] = b.gainDb;
            jb["q"] = b.q;
        }
        bands.push_back(jb);
    }
    j["bands"] = bands;
    return j;
}

void EqOp::fromJson(const nlohmann::json& j)
{
    baseFromJson(j);
    params.bands.clear();
    if (!j.contains("bands"))
        return;
    for (const auto& jb : j.at("bands")) {
        if (params.bands.size() == maxBands)
            break;
        EqBand b;
        b.kind = detail::readEnum(jb, "kind", b.kind, kindNames);
        b.freq = detail::readClamped(jb, "freq", b.freq, 20.0, 20000.0);
        b.gainDb = detail::readClamped(jb, "gain_db", b.gainDb, -24.0, 24.0);
        b.q = detail::readClamped(jb, "q", b.q, 0.1, 18.0);
        if (jb.contains("slope_db_oct"))
            b.slopeDbOct = nearestSlope(jb.at("slope_db_oct").get<double>());
        params.bands.push_back(b);
    }
}

} // namespace clipclean
