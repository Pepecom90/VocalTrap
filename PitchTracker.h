#pragma once
#include "Common.h"

namespace vt
{
// Detector de tono monofonico basado en YIN (de Cheveigne & Kawahara, 2002),
// trabajando a la mitad de la frecuencia de muestreo para ahorrar CPU.
// Se alimenta muestra a muestra; cada ~4 ms produce una nueva estimacion.
class PitchTracker
{
public:
    void prepare (double sampleRate, float minHz = 80.0f, float maxHz = 900.0f)
    {
        sr = sampleRate;
        decRate = sr * 0.5;
        tauMin = std::max (2, (int) std::floor (decRate / maxHz));
        tauMax = (int) std::ceil (decRate / minHz) + 2;
        W = std::max (256, tauMax);
        L = W + tauMax;
        ring.assign ((size_t) nextPow2 (L + 8), 0.0f);
        mask = (uint32_t) ring.size() - 1u;
        scratch.assign ((size_t) L, 0.0f);
        diff.assign ((size_t) tauMax + 2, 0.0f);
        cmnd.assign ((size_t) tauMax + 2, 1.0f);
        hopDec = std::max (32, (int) std::round (sr * 0.004 * 0.5));
        gateLin = dbToGain (-52.0f);
        reset();
    }

    void reset()
    {
        std::fill (ring.begin(), ring.end(), 0.0f);
        wr = 0; sinceHop = 0; filled = 0; phase = 0;
        x1 = x2 = 0.0f;
        freq = 0.0f; conf = 0.0f; pending = 0; unvoicedHops = 0; updated = false;
        rmsDbVal = -120.0f;
    }

    void setGateDb (float db) { gateLin = dbToGain (db); }

    inline void push (float x)
    {
        const float y = 0.25f * x + 0.5f * x1 + 0.25f * x2; // paso bajo de 3 taps
        x2 = x1; x1 = x;
        phase ^= 1;
        if (phase) return; // decimacion por 2

        ring[wr & mask] = y; ++wr;
        if (++sinceHop >= hopDec)
        {
            sinceHop = 0;
            analyse();
        }
    }

    float frequency()  const { return freq; }       // Hz, 0 = sin tono
    float confidence() const { return conf; }
    float rmsDb()      const { return rmsDbVal; }
    bool  consumeUpdate() { const bool u = updated; updated = false; return u; }

private:
    void analyse()
    {
        if (filled < L) { filled += hopDec; if (filled < L) return; }

        for (int i = 0; i < L; ++i)
            scratch[(size_t) i] = ring[(wr - (uint32_t) L + (uint32_t) i) & mask];

        const float* a = scratch.data() + tauMax;
        float sumSq = 0.0f;
        for (int j = 0; j < W; ++j) sumSq += a[j] * a[j];
        const float rms = std::sqrt (sumSq / (float) W);
        rmsDbVal = gainToDb (rms);

        bool voiced = false;
        float candidate = 0.0f, cand_conf = 0.0f;

        if (rms > gateLin)
        {
            // Funcion de diferencia
            for (int tau = 1; tau < tauMax; ++tau)
            {
                const float* b = scratch.data() + tauMax - tau;
                float acc = 0.0f;
                for (int j = 0; j < W; ++j) { const float d = a[j] - b[j]; acc += d * d; }
                diff[(size_t) tau] = acc;
            }
            // Diferencia normalizada por media acumulada
            cmnd[0] = 1.0f;
            float run = 0.0f;
            for (int tau = 1; tau < tauMax; ++tau)
            {
                run += diff[(size_t) tau];
                cmnd[(size_t) tau] = run > 1.0e-12f ? diff[(size_t) tau] * (float) tau / run : 1.0f;
            }

            int best = -1;
            for (int tau = tauMin; tau < tauMax - 1; ++tau)
            {
                if (cmnd[(size_t) tau] < threshold)
                {
                    while (tau + 1 < tauMax - 1 && cmnd[(size_t) tau + 1] < cmnd[(size_t) tau]) ++tau;
                    best = tau;
                    break;
                }
            }
            if (best < 0)
            {
                float m = 1.0e9f; int mi = -1;
                for (int tau = tauMin; tau < tauMax - 1; ++tau)
                    if (cmnd[(size_t) tau] < m) { m = cmnd[(size_t) tau]; mi = tau; }
                if (mi > 0 && m < 0.30f) best = mi;
            }

            if (best > 1 && best < tauMax - 1)
            {
                const float x0 = cmnd[(size_t) best - 1], x1v = cmnd[(size_t) best], x2v = cmnd[(size_t) best + 1];
                const float denom = x0 - 2.0f * x1v + x2v;
                float shift = std::fabs (denom) > 1.0e-9f ? 0.5f * (x0 - x2v) / denom : 0.0f;
                shift = clampf (shift, -1.0f, 1.0f);
                candidate = (float) decRate / ((float) best + shift);
                cand_conf = 1.0f - x1v;
                voiced = candidate > 0.0f;
            }
        }

        if (voiced)
        {
            unvoicedHops = 0;
            if (freq > 0.0f)
            {
                const float jump = std::fabs (12.0f * std::log2 (candidate / freq));
                if (jump > 3.5f && pending < 3) { ++pending; updated = true; return; } // rechaza saltos de octava aislados
            }
            pending = 0;
            freq = candidate;
            conf = cand_conf;
        }
        else
        {
            pending = 0;
            if (++unvoicedHops >= 3) { freq = 0.0f; conf = 0.0f; }
        }
        updated = true;
    }

    double sr = 48000.0, decRate = 24000.0;
    int tauMin = 10, tauMax = 300, W = 300, L = 600, hopDec = 48, filled = 0, sinceHop = 0, phase = 0;
    uint32_t wr = 0, mask = 0;
    float x1 = 0.0f, x2 = 0.0f;
    std::vector<float> ring, scratch, diff, cmnd;
    float freq = 0.0f, conf = 0.0f, rmsDbVal = -120.0f, gateLin = 0.0025f;
    float threshold = 0.18f;
    int pending = 0, unvoicedHops = 0;
    bool updated = false;
};

} // namespace vt
