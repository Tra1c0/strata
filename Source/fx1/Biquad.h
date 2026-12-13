#pragma once

#include <cmath>
#include <complex>

namespace strata::fx1
{
inline constexpr double pi = 3.14159265358979323846;

// Biquad with explicit coefficients (a0 normalised to 1), transposed direct form II.
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double z1 = 0, z2 = 0;

    void identity() { b0 = 1; b1 = b2 = a1 = a2 = 0; }
    bool isIdentity() const { return b0 == 1 && b1 == 0 && b2 == 0 && a1 == 0 && a2 == 0; }
    void reset() { z1 = z2 = 0; }

    float tick (float in)
    {
        const double x = in;
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return (float) y;
    }

    // Complex response at frequency hz for sample rate sr.
    std::complex<double> response (double hz, double sr) const
    {
        const auto z = std::polar (1.0, -2 * pi * hz / sr); // z^-1
        return (b0 + b1 * z + b2 * z * z) / (1.0 + a1 * z + a2 * z * z);
    }

    double magnitudeDb (double hz, double sr) const { return 20 * std::log10 (std::abs (response (hz, sr)) + 1e-30); }

    bool stable() const { return std::abs (a2) < 1 && std::abs (a1) < 1 + a2; }

    // Digital biquad from an analog one: (n2 s^2 + n1 s + n0) / (d2 s^2 + d1 s + d0), bilinear with K = 2 sr.
    void fromAnalog (double n2, double n1, double n0, double d2, double d1, double d0, double sr)
    {
        const double K = 2 * sr, K2 = K * K;
        const double D0 = d2 * K2 + d1 * K + d0;
        b0 = (n2 * K2 + n1 * K + n0) / D0;
        b1 = (2 * n0 - 2 * n2 * K2) / D0;
        b2 = (n2 * K2 - n1 * K + n0) / D0;
        a1 = (2 * d0 - 2 * d2 * K2) / D0;
        a2 = (d2 * K2 - d1 * K + d0) / D0;
    }

    // RBJ cookbook designs (gain in dB).
    void peak (double hz, double q, double db, double sr)
    {
        const double A = std::pow (10.0, db / 40), w = 2 * pi * hz / sr, alpha = std::sin (w) / (2 * q), c = std::cos (w);
        const double a0 = 1 + alpha / A;
        b0 = (1 + alpha * A) / a0; b1 = -2 * c / a0; b2 = (1 - alpha * A) / a0;
        a1 = -2 * c / a0; a2 = (1 - alpha / A) / a0;
    }
    void lowShelf (double hz, double q, double db, double sr)
    {
        const double A = std::pow (10.0, db / 40), w = 2 * pi * hz / sr, c = std::cos (w), alpha = std::sin (w) / (2 * q);
        const double sa = 2 * std::sqrt (A) * alpha;
        const double a0 = (A + 1) + (A - 1) * c + sa;
        b0 = A * ((A + 1) - (A - 1) * c + sa) / a0;
        b1 = 2 * A * ((A - 1) - (A + 1) * c) / a0;
        b2 = A * ((A + 1) - (A - 1) * c - sa) / a0;
        a1 = -2 * ((A - 1) + (A + 1) * c) / a0;
        a2 = ((A + 1) + (A - 1) * c - sa) / a0;
    }
    void highShelf (double hz, double q, double db, double sr)
    {
        const double A = std::pow (10.0, db / 40), w = 2 * pi * hz / sr, c = std::cos (w), alpha = std::sin (w) / (2 * q);
        const double sa = 2 * std::sqrt (A) * alpha;
        const double a0 = (A + 1) - (A - 1) * c + sa;
        b0 = A * ((A + 1) + (A - 1) * c + sa) / a0;
        b1 = -2 * A * ((A - 1) + (A + 1) * c) / a0;
        b2 = A * ((A + 1) + (A - 1) * c - sa) / a0;
        a1 = 2 * ((A - 1) - (A + 1) * c) / a0;
        a2 = ((A + 1) - (A - 1) * c - sa) / a0;
    }
    void highPass (double hz, double q, double sr)
    {
        const double w = 2 * pi * hz / sr, c = std::cos (w), alpha = std::sin (w) / (2 * q), a0 = 1 + alpha;
        b0 = (1 + c) / 2 / a0; b1 = -(1 + c) / a0; b2 = (1 + c) / 2 / a0;
        a1 = -2 * c / a0; a2 = (1 - alpha) / a0;
    }
    void bandPass (double hz, double q, double sr)
    {
        const double w = 2 * pi * hz / sr, c = std::cos (w), alpha = std::sin (w) / (2 * q), a0 = 1 + alpha;
        b0 = alpha / a0; b1 = 0; b2 = -alpha / a0;
        a1 = -2 * c / a0; a2 = (1 - alpha) / a0;
    }
};
} // namespace strata::fx1
