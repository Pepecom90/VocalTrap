#pragma once
// Utilidades DSP comunes (sin dependencia de JUCE para poder testearlas offline).
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace vt
{
constexpr float kPi = 3.14159265358979323846f;
constexpr double kPiD = 3.14159265358979323846;

inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g)  { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }
inline int   nextPow2 (int v)    { int p = 1; while (p < v) p <<= 1; return p; }
inline float midiToHz (float m)  { return 440.0f * std::pow (2.0f, (m - 69.0f) / 12.0f); }
inline float hzToMidi (float f)  { return 69.0f + 12.0f * std::log2 (f / 440.0f); }
inline float clampf (float v, float lo, float hi) { return std::min (std::max (v, lo), hi); }

// Coeficiente de un filtro de un polo para una constante de tiempo dada (instantaneo si ~0).
inline float coefForTime (float seconds, double sr)
{
    if (seconds <= 1.0e-5f) return 1.0f;
    return 1.0f - std::exp (-1.0f / (float) (seconds * sr));
}

// Linea de retardo con lectura fraccionaria (interpolacion lineal).
// Convencion: read() ANTES de push(). Retardo minimo 1 muestra.
class FracDelay
{
public:
    void prepare (int maxSamples)
    {
        size = nextPow2 (maxSamples + 8);
        buf.assign ((size_t) size, 0.0f);
        mask = size - 1;
        w = 0;
    }

    void reset() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }

    inline float read (float d) const
    {
        d = std::max (1.0f, std::min (d, (float) (size - 3)));
        const int di = (int) d;
        const float f = d - (float) di;
        const int i0 = (w - di) & mask;
        const int i1 = (i0 - 1) & mask;
        return buf[(size_t) i0] + f * (buf[(size_t) i1] - buf[(size_t) i0]);
    }

    inline void push (float x) { buf[(size_t) w] = x; w = (w + 1) & mask; }

    // Retardo fijo en muestras (>= 1). Para <1 devuelve la entrada sin retardo.
    inline float process (float x, float d)
    {
        if (d < 1.0f) { push (x); return x; }
        const float y = read (d);
        push (x);
        return y;
    }

private:
    std::vector<float> buf;
    int size = 0, mask = 0, w = 0;
};

} // namespace vt
