#pragma once
#include "Common.h"

namespace vt
{
// Cambio de tono en el dominio del tiempo por PSOLA (Pitch-Synchronous Overlap-Add).
// Las granos duran ~2 periodos del tono de entrada y se recolocan con el nuevo periodo,
// asi se conserva el timbre (formantes) mejor que con un simple "resampling".
//
// Uso: process (muestra, periodoEnMuestras, ratio)
//   periodo = 0 -> sin tono detectado (pasa el audio sin cambiar tono)
//   ratio   = frecuencia_salida / frecuencia_entrada
// El efecto introduce una latencia fija: latency() muestras.
class PsolaShifter
{
public:
    // widthFactor = limite del cambio de tono: ratio entre 1/widthFactor y widthFactor (1.25 -> 0.8..1.25; 2.0 -> 0.5..2.0)
    void prepare (double sampleRate, float minHz, float widthFactor)
    {
        sr = sampleRate;
        Tmax = (int) std::ceil (sr / minHz);
        spanFactor = widthFactor;
        Wmax = Tmax;                 // el grano dura 2 periodos de la voz de entrada (+-Tin)
        dOut = Wmax + 2;
        aLag = Wmax + Wmax / 2;      // margen para que el grano siempre tenga muestras disponibles
        const int sz = nextPow2 (4 * Wmax + 16);
        in.assign ((size_t) sz, 0.0f);
        ola.assign ((size_t) sz, 0.0f);
        wsum.assign ((size_t) sz, 0.0f);
        mask = sz - 1;
        defaultT = (float) (sr * 0.008);
        reset();
    }

    void reset()
    {
        std::fill (in.begin(), in.end(), 0.0f);
        std::fill (ola.begin(), ola.end(), 0.0f);
        std::fill (wsum.begin(), wsum.end(), 0.0f);
        t = -1; nextSynth = 0.0; pa = 0.0; started = false;
    }

    int latency() const { return dOut + aLag; }

    inline float process (float x, float period, float ratio)
    {
        ++t;
        in[(size_t) (t & mask)] = x;

        while (nextSynth <= (double) t)
            makeGrain (period, ratio);

        const int64_t idx = t - dOut;
        const size_t k = (size_t) (idx & mask);
        const float w = wsum[k];
        const float y = w > 1.0e-3f ? ola[k] / std::max (w, 0.3f) : 0.0f;
        ola[k] = 0.0f;
        wsum[k] = 0.0f;
        return y;
    }

private:
    inline float readIn (double pos) const
    {
        const int64_t i0 = (int64_t) std::floor (pos);
        const float f = (float) (pos - (double) i0);
        const float a = in[(size_t) (i0 & mask)];
        const float b = in[(size_t) ((i0 + 1) & mask)];
        return a + f * (b - a);
    }

    void makeGrain (float period, float ratio)
    {
        float Tin = period > 0.0f ? period : defaultT;
        float r = period > 0.0f ? ratio : 1.0f;
        r = clampf (r, 1.0f / spanFactor, spanFactor);
        Tin = clampf (Tin, 16.0f, (float) Tmax);
        const float Tout = Tin / r;
        // Grano de +-1 periodo de entrada. Con ratio < 1 los granos quedan mas separados que su ancho:
        // asi el tono baja de verdad (con granos mas largos se seguiria oyendo el tono original).
        const int W = std::max (8, (int) std::min (std::ceil (Tin), (float) Wmax));

        const double ts = nextSynth;
        const double paIdeal = ts - (double) aLag;

        if (! started) { pa = paIdeal; started = true; }
        else
        {
            double k = std::floor ((paIdeal - pa) / (double) Tin + 0.5);
            if (k < 0.0) k = 0.0;
            double cand = pa + k * (double) Tin;
            while (cand + W + 1 > (double) t && k > 0.0) { k -= 1.0; cand -= (double) Tin; }
            if (cand + W + 1 > (double) t) cand = (double) (t - W - 1);
            pa = cand;
        }

        const int64_t j0 = (int64_t) std::ceil (ts - W);
        const int64_t j1 = (int64_t) std::floor (ts + W);
        const float invW = kPi / (float) W;
        for (int64_t j = j0; j <= j1; ++j)
        {
            const float dd = (float) ((double) j - ts);
            const float win = 0.5f * (1.0f + std::cos (dd * invW));
            const float xs = readIn (pa + (double) dd);
            const size_t k = (size_t) (j & mask);
            ola[k] += win * xs;
            wsum[k] += win;
        }
        nextSynth += (double) Tout;
    }

    double sr = 48000.0;
    int Tmax = 600, Wmax = 750, dOut = 752, aLag = 750, mask = 0;
    float spanFactor = 1.25f, defaultT = 384.0f;
    std::vector<float> in, ola, wsum;
    int64_t t = -1;
    double nextSynth = 0.0, pa = 0.0;
    bool started = false;
};

} // namespace vt
