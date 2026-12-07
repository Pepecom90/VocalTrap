#pragma once
#include "Biquad.h"

namespace vt
{
// Modelo del ecualizador de voz: HPF + shelf grave + corte/realce de "lodo" + presencia + aire.
struct EqSettings
{
    float hpf = 80.0f, lowGain = 0.0f, mudFreq = 300.0f, mudGain = 0.0f,
          presFreq = 3500.0f, presGain = 0.0f, airGain = 0.0f;

    bool operator== (const EqSettings& o) const
    {
        return hpf == o.hpf && lowGain == o.lowGain && mudFreq == o.mudFreq && mudGain == o.mudGain
            && presFreq == o.presFreq && presGain == o.presGain && airGain == o.airGain;
    }
    bool operator!= (const EqSettings& o) const { return ! (*this == o); }
};

constexpr int kEqBands = 5;

inline void makeEqCoeffs (const EqSettings& s, double sr, BiquadCoeffs (&out)[kEqBands])
{
    out[0] = BiquadCoeffs::make (FilterType::HighPass,  sr, s.hpf, 0.707);
    out[1] = BiquadCoeffs::make (FilterType::LowShelf,  sr, 120.0, 0.707, s.lowGain);
    out[2] = BiquadCoeffs::make (FilterType::Peak,      sr, s.mudFreq, 1.1, s.mudGain);
    out[3] = BiquadCoeffs::make (FilterType::Peak,      sr, s.presFreq, 0.9, s.presGain);
    out[4] = BiquadCoeffs::make (FilterType::HighShelf, sr, 10000.0, 0.707, s.airGain);
}

// Respuesta total en dB a una frecuencia (para dibujar la curva en la interfaz).
inline double eqResponseDb (const EqSettings& s, double freq, double sr)
{
    BiquadCoeffs c[kEqBands];
    makeEqCoeffs (s, sr, c);
    double m = 1.0;
    for (const auto& b : c) m *= b.magnitude (freq, sr);
    return 20.0 * std::log10 (std::max (m, 1.0e-6));
}

} // namespace vt
