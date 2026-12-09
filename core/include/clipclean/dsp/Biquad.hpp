#pragma once

#include <vector>

namespace clipclean::dsp {

// Normalized so that a0 == 1.
struct BiquadCoeffs {
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
};

// RBJ Audio EQ Cookbook designs. f in Hz, fs in Hz.
BiquadCoeffs lowPass(double fs, double f, double q);
BiquadCoeffs highPass(double fs, double f, double q);
BiquadCoeffs peaking(double fs, double f, double q, double gainDb);
BiquadCoeffs lowShelf(double fs, double f, double q, double gainDb);
BiquadCoeffs highShelf(double fs, double f, double q, double gainDb);
BiquadCoeffs notch(double fs, double f, double q);

// Per-section Q values of an even-order Butterworth filter split into 2nd-order sections.
std::vector<double> butterworthQs(int order);

double magnitudeDb(const BiquadCoeffs& c, double freq, double fs);

// Transposed Direct Form II with double state.
class Biquad {
public:
    explicit Biquad(const BiquadCoeffs& c) : c_(c) {}

    float process(float x) noexcept
    {
        const double in = x;
        const double out = c_.b0 * in + s1_;
        s1_ = c_.b1 * in - c_.a1 * out + s2_;
        s2_ = c_.b2 * in - c_.a2 * out;
        return static_cast<float>(out);
    }

    void reset() noexcept { s1_ = s2_ = 0.0; }

private:
    BiquadCoeffs c_;
    double s1_ = 0.0;
    double s2_ = 0.0;
};

} // namespace clipclean::dsp
