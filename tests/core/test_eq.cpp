#include "clipclean/ops/Eq.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <pocketfft_hdronly.h>

#include <cmath>
#include <complex>
#include <vector>

using namespace clipclean;

namespace {

constexpr std::size_t impulseLength = 1 << 16;

EqOp single(const EqBand& band)
{
    EqOp op;
    op.params.bands = {band};
    return op;
}

// Magnitude response measured from the impulse response, at the FFT bin frequencies.
std::vector<double> measuredDb(const EqOp& op, double fs, std::vector<double>& freqs)
{
    AudioBuffer impulse(1, impulseLength, fs);
    impulse.channel(0)[0] = 1.0f;
    const auto ir = op.process(impulse, {}).buffer;

    std::vector<double> data(ir.channel(0), ir.channel(0) + impulseLength);
    std::vector<std::complex<double>> spectrum(impulseLength / 2 + 1);
    pocketfft::r2c({impulseLength}, {sizeof(double)}, {sizeof(std::complex<double>)}, 0, true,
                   data.data(), spectrum.data(), 1.0);

    freqs.clear();
    std::vector<double> db;
    for (std::size_t k = 0; k < spectrum.size(); ++k) {
        freqs.push_back(static_cast<double>(k) * fs / static_cast<double>(impulseLength));
        db.push_back(20.0 * std::log10(std::abs(spectrum[k])));
    }
    return db;
}

} // namespace

TEST_CASE("EQ bands match their analytic response within 0.1 dB")
{
    const double fs = GENERATE(44100.0, 48000.0, 96000.0);
    const auto band = GENERATE(EqBand{EqBandKind::lowCut, 100.0, 0.0, 0.707, 24},
                               EqBand{EqBandKind::highCut, 5000.0, 0.0, 0.707, 48},
                               EqBand{EqBandKind::lowShelf, 200.0, 6.0, 0.707, 12},
                               EqBand{EqBandKind::highShelf, 6000.0, -6.0, 0.707, 12},
                               EqBand{EqBandKind::peak, 1000.0, 9.0, 2.0, 12},
                               EqBand{EqBandKind::notch, 3000.0, 0.0, 4.0, 12});
    CAPTURE(fs, static_cast<int>(band.kind));

    const auto op = single(band);
    std::vector<double> freqs;
    const auto measured = measuredDb(op, fs, freqs);
    const auto analytic = op.magnitudeResponseDb(freqs, fs);

    for (std::size_t k = 0; k < freqs.size(); ++k) {
        // Deep in a cut or a notch the level is below anything audible and float rounding
        // dominates.
        if (freqs[k] < 20.0 || freqs[k] > 0.45 * fs || analytic[k] < -60.0)
            continue;
        CAPTURE(freqs[k], analytic[k], measured[k]);
        REQUIRE(std::abs(measured[k] - analytic[k]) < 0.1);
    }
}

TEST_CASE("Low cut slopes")
{
    const int slope = GENERATE(12, 24, 36, 48);
    CAPTURE(slope);
    const double fs = 48000.0;
    const auto op = single({EqBandKind::lowCut, 1000.0, 0.0, 0.707, slope});
    const auto db = op.magnitudeResponseDb({1000.0, 500.0, 250.0}, fs);

    REQUIRE(std::abs(db[0] - -3.01) < 0.1);
    REQUIRE(std::abs(-db[1] - slope) < 1.5);
    REQUIRE(std::abs((db[1] - db[2]) - slope) < 1.5);
}

TEST_CASE("Butterworth sections use distinct Q values")
{
    const auto op = single({EqBandKind::lowCut, 1000.0, 0.0, 0.707, 48});
    const auto db = op.magnitudeResponseDb({1000.0, 2000.0, 4000.0}, 48000.0);
    // A true 8th-order Butterworth is maximally flat: -3 dB at cutoff, flat above.
    REQUIRE(std::abs(db[0] - -3.01) < 0.05);
    REQUIRE(std::abs(db[1]) < 0.05);
    REQUIRE(std::abs(db[2]) < 0.01);
}

TEST_CASE("Empty EQ is the identity")
{
    AudioBuffer in(1, 100, 48000.0);
    in.channel(0)[10] = 0.5f;
    REQUIRE(EqOp{}.process(in, {}).buffer == in);
}
