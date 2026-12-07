#pragma once
#include "Common.h"
#include <complex>

namespace vt
{
enum class FilterType { LowPass, HighPass, BandPass, Peak, LowShelf, HighShelf };

// Coeficientes de biquad (RBJ Audio EQ Cookbook).
struct BiquadCoeffs
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;

    static BiquadCoeffs make (FilterType type, double sr, double freq, double q, double gainDb = 0.0)
    {
        freq = std::min (std::max (freq, 10.0), sr * 0.49);
        q = std::max (q, 0.1);
        const double w0 = 2.0 * kPiD * freq / sr;
        const double cw = std::cos (w0), sw = std::sin (w0);
        const double alpha = sw / (2.0 * q);
        const double A = std::pow (10.0, gainDb / 40.0);
        double b0 = 1, b1 = 0, b2 = 0, a0 = 1, a1 = 0, a2 = 0;

        switch (type)
        {
            case FilterType::LowPass:
                b0 = (1 - cw) / 2; b1 = 1 - cw; b2 = (1 - cw) / 2;
                a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha; break;
            case FilterType::HighPass:
                b0 = (1 + cw) / 2; b1 = -(1 + cw); b2 = (1 + cw) / 2;
                a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha; break;
            case FilterType::BandPass: // ganancia pico = 0 dB
                b0 = alpha; b1 = 0; b2 = -alpha;
                a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha; break;
            case FilterType::Peak:
                b0 = 1 + alpha * A; b1 = -2 * cw; b2 = 1 - alpha * A;
                a0 = 1 + alpha / A; a1 = -2 * cw; a2 = 1 - alpha / A; break;
            case FilterType::LowShelf:
            {
                const double beta = 2.0 * std::sqrt (A) * alpha;
                b0 = A * ((A + 1) - (A - 1) * cw + beta);
                b1 = 2 * A * ((A - 1) - (A + 1) * cw);
                b2 = A * ((A + 1) - (A - 1) * cw - beta);
                a0 = (A + 1) + (A - 1) * cw + beta;
                a1 = -2 * ((A - 1) + (A + 1) * cw);
                a2 = (A + 1) + (A - 1) * cw - beta; break;
            }
            case FilterType::HighShelf:
            {
                const double beta = 2.0 * std::sqrt (A) * alpha;
                b0 = A * ((A + 1) + (A - 1) * cw + beta);
                b1 = -2 * A * ((A - 1) + (A + 1) * cw);
                b2 = A * ((A + 1) + (A - 1) * cw - beta);
                a0 = (A + 1) - (A - 1) * cw + beta;
                a1 = 2 * ((A - 1) - (A + 1) * cw);
                a2 = (A + 1) - (A - 1) * cw - beta; break;
            }
        }

        BiquadCoeffs c;
        c.b0 = b0 / a0; c.b1 = b1 / a0; c.b2 = b2 / a0;
        c.a1 = a1 / a0; c.a2 = a2 / a0;
        return c;
    }

    // Respuesta en magnitud (lineal) a una frecuencia -> para dibujar la curva del EQ.
    double magnitude (double freq, double sr) const
    {
        const double w = 2.0 * kPiD * freq / sr;
        const std::complex<double> z1 = std::polar (1.0, -w), z2 = std::polar (1.0, -2.0 * w);
        const std::complex<double> num = b0 + b1 * z1 + b2 * z2;
        const std::complex<double> den = 1.0 + a1 * z1 + a2 * z2;
        return std::abs (num / den);
    }
};

// Biquad en forma transpuesta directa II (estado en double).
struct Biquad
{
    BiquadCoeffs c;
    double z1 = 0, z2 = 0;

    void set (const BiquadCoeffs& n) { c = n; }
    void reset() { z1 = z2 = 0; }

    inline float process (float x)
    {
        const double xd = x;
        const double y = c.b0 * xd + z1;
        z1 = c.b1 * xd - c.a1 * y + z2;
        z2 = c.b2 * xd - c.a2 * y;
        return (float) y;
    }
};

} // namespace vt
