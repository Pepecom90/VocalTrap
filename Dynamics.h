#pragma once
#include "Biquad.h"

namespace vt
{
// Compresor feed-forward, estereo enlazado, rodilla suave de 6 dB, con mezcla paralela.
class Compressor
{
public:
    void prepare (double sampleRate) { sr = sampleRate; reset(); }
    void reset() { gDb = 0.0f; grMeter = 0.0f; }

    void setParams (float thresholdDb, float ratioIn, float attackMs, float releaseMs, float makeupDb, float mixIn)
    {
        thr = thresholdDb;
        ratio = std::max (1.0f, ratioIn);
        aCoef = coefForTime (attackMs * 0.001f, sr);
        rCoef = coefForTime (releaseMs * 0.001f, sr);
        makeup = makeupDb;
        mix = clampf (mixIn, 0.0f, 1.0f);
    }

    inline void process (float& l, float& r)
    {
        const float lvl = std::max (std::fabs (l), std::fabs (r));
        const float lvlDb = 20.0f * std::log10 (lvl + 1.0e-9f);
        const float over = lvlDb - thr;
        constexpr float knee = 6.0f;
        float target = 0.0f;
        if (2.0f * over < -knee)              target = 0.0f;
        else if (2.0f * std::fabs (over) <= knee)
        {
            const float x = over + knee * 0.5f;
            target = (1.0f / ratio - 1.0f) * x * x / (2.0f * knee);
        }
        else                                   target = (1.0f / ratio - 1.0f) * over;

        gDb += (target < gDb ? aCoef : rCoef) * (target - gDb);
        grMeter = gDb;

        const float g = dbToGain (gDb + makeup);
        l = l * (1.0f - mix) + l * g * mix;
        r = r * (1.0f - mix) + r * g * mix;
    }

    float grMeter = 0.0f; // reduccion de ganancia actual en dB (<= 0)

private:
    double sr = 48000.0;
    float thr = -20.0f, ratio = 3.0f, aCoef = 0.01f, rCoef = 0.001f, makeup = 0.0f, mix = 1.0f, gDb = 0.0f;
};

// De-esser sencillo: compara la energia por encima de "freq" con la energia total
// (independiente del nivel de entrada) y atenua solo esa banda cuando domina.
class DeEsser
{
public:
    void prepare (double sampleRate) { sr = sampleRate; setParams (6500.0f, 0.0f); reset(); }
    void reset() { hpL.reset(); hpR.reset(); envHf = envFull = 0.0f; reduction = 0.0f; }

    void setParams (float freq, float amountIn)
    {
        const auto c = BiquadCoeffs::make (FilterType::HighPass, sr, freq * 0.75, 0.707); // la banda sibilante empieza algo antes de 'freq'
        hpL.set (c); hpR.set (c);
        amount = clampf (amountIn, 0.0f, 1.0f);
        aC = coefForTime (0.0004f, sr);
        rC = coefForTime (0.040f, sr);
    }

    inline void process (float& l, float& r)
    {
        if (amount <= 0.001f) { reduction = 0.0f; return; }
        const float hl = hpL.process (l), hr = hpR.process (r);
        const float hf = std::max (std::fabs (hl), std::fabs (hr));
        const float full = std::max (std::fabs (l), std::fabs (r));
        envHf   += (hf   > envHf   ? aC : rC) * (hf   - envHf);
        envFull += (full > envFull ? aC : rC) * (full - envFull);

        float gdb = 0.0f;
        const float ratio = envHf / (envFull + 1.0e-6f);
        if (envFull > 0.002f && ratio > thrRatio)
            gdb = -std::min (12.0f, 20.0f * std::log10 (ratio / thrRatio) * (0.4f + 1.6f * amount));
        reduction = gdb;
        const float g = dbToGain (gdb);
        l = l - hl * (1.0f - g);
        r = r - hr * (1.0f - g);
    }

    float reduction = 0.0f;

private:
    double sr = 48000.0;
    Biquad hpL, hpR;
    float amount = 0.0f, aC = 0.1f, rC = 0.001f, envHf = 0.0f, envFull = 0.0f;
    const float thrRatio = 0.38f;
};

} // namespace vt
