#include "clipclean/dsp/Biquad.hpp"

#include <cmath>
#include <complex>
#include <numbers>

namespace clipclean::dsp {

namespace {

struct Raw {
    double b0, b1, b2, a0, a1, a2;
};

BiquadCoeffs normalize(const Raw& r)
{
    return {r.b0 / r.a0, r.b1 / r.a0, r.b2 / r.a0, r.a1 / r.a0, r.a2 / r.a0};
}

struct Angles {
    double cosW0;
    double alpha;
};

Angles angles(double fs, double f, double q)
{
    const double w0 = 2.0 * std::numbers::pi * f / fs;
    return {std::cos(w0), std::sin(w0) / (2.0 * q)};
}

} // namespace

BiquadCoeffs lowPass(double fs, double f, double q)
{
    const auto [c, alpha] = angles(fs, f, q);
    return normalize({(1 - c) / 2, 1 - c, (1 - c) / 2, 1 + alpha, -2 * c, 1 - alpha});
}

BiquadCoeffs highPass(double fs, double f, double q)
{
    const auto [c, alpha] = angles(fs, f, q);
    return normalize({(1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + alpha, -2 * c, 1 - alpha});
}

BiquadCoeffs peaking(double fs, double f, double q, double gainDb)
{
    const auto [c, alpha] = angles(fs, f, q);
    const double a = std::pow(10.0, gainDb / 40.0);
    return normalize({1 + alpha * a, -2 * c, 1 - alpha * a, 1 + alpha / a, -2 * c, 1 - alpha / a});
}

BiquadCoeffs lowShelf(double fs, double f, double q, double gainDb)
{
    const auto [c, alpha] = angles(fs, f, q);
    const double a = std::pow(10.0, gainDb / 40.0);
    const double k = 2 * std::sqrt(a) * alpha;
    return normalize({a * ((a + 1) - (a - 1) * c + k), 2 * a * ((a - 1) - (a + 1) * c),
                      a * ((a + 1) - (a - 1) * c - k), (a + 1) + (a - 1) * c + k,
                      -2 * ((a - 1) + (a + 1) * c), (a + 1) + (a - 1) * c - k});
}

BiquadCoeffs highShelf(double fs, double f, double q, double gainDb)
{
    const auto [c, alpha] = angles(fs, f, q);
    const double a = std::pow(10.0, gainDb / 40.0);
    const double k = 2 * std::sqrt(a) * alpha;
    return normalize({a * ((a + 1) + (a - 1) * c + k), -2 * a * ((a - 1) + (a + 1) * c),
                      a * ((a + 1) + (a - 1) * c - k), (a + 1) - (a - 1) * c + k,
                      2 * ((a - 1) - (a + 1) * c), (a + 1) - (a - 1) * c - k});
}

BiquadCoeffs notch(double fs, double f, double q)
{
    const auto [c, alpha] = angles(fs, f, q);
    return normalize({1, -2 * c, 1, 1 + alpha, -2 * c, 1 - alpha});
}

std::vector<double> butterworthQs(int order)
{
    std::vector<double> qs;
    for (int k = 0; k < order / 2; ++k) {
        const double theta = std::numbers::pi * (2.0 * k + 1.0) / (2.0 * order);
        qs.push_back(1.0 / (2.0 * std::cos(theta)));
    }
    return qs;
}

double magnitudeDb(const BiquadCoeffs& c, double freq, double fs)
{
    const double w = 2.0 * std::numbers::pi * freq / fs;
    const std::complex<double> z1 = std::polar(1.0, -w);
    const std::complex<double> z2 = z1 * z1;
    const auto num = c.b0 + c.b1 * z1 + c.b2 * z2;
    const auto den = 1.0 + c.a1 * z1 + c.a2 * z2;
    return 20.0 * std::log10(std::abs(num) / std::abs(den));
}

} // namespace clipclean::dsp
