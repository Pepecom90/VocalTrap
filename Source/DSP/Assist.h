#pragma once
#include "Biquad.h"
#include "Scales.h"
#include <atomic>

namespace vt
{
// Resultado del analisis: valores sugeridos para los parametros del plugin.
struct AssistResult
{
    bool  valid = false;
    float seconds = 0.0f;       // duracion total escuchada
    float voicedSeconds = 0.0f; // duracion con voz/tono

    int   key = 0;
    bool  minor = true;
    float keyConfidence = 0.0f; // 0..1 (margen entre la mejor tonalidad y la segunda)

    float f0Low = 0, f0Median = 0, f0High = 0;
    float peakP10Db = -40.0f, peakP90Db = -12.0f;

    float thresholdDb = -20.0f, ratio = 3.5f, makeupDb = 3.0f;
    float hpfHz = 80.0f, lowGainDb = 0.0f, mudFreq = 300.0f, mudGainDb = 0.0f;
    float presFreq = 3500.0f, presGainDb = 0.0f, airGainDb = 0.0f, deEss = 0.3f;
};

// Escucha la voz unos segundos y propone: tonalidad (perfiles Krumhansl-Schmuckler),
// ajuste del compresor (segun la dinamica real) y correcciones de EQ (segun el balance
// espectral por octavas frente a una curva tipica de voz). Es un asistente basado en
// analisis + reglas: no usa redes neuronales.
class VoiceAnalyzer
{
public:
    static constexpr int kBands = 7;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        frameLen = std::max (1, (int) std::round (sr * 0.01));
        static const double cf[kBands] = { 125, 250, 500, 1000, 2000, 4000, 8000 };
        for (int b = 0; b < kBands; ++b)
            bp[b].set (BiquadCoeffs::make (FilterType::BandPass, sr, cf[b], 1.414));
        running.store (false);
        reset();
    }

    void start() { running.store (false); reset(); running.store (true); }
    void stop()  { running.store (false); }
    bool isRunning() const { return running.load(); }
    float secondsListened() const { return (float) totalFrames.load() * 0.01f; }
    float voicedSecondsListened() const { return (float) voicedFrames.load() * 0.01f; }

    // Llamar por muestra desde el hilo de audio.
    inline void processSample (float x, float f0)
    {
        if (! running.load (std::memory_order_relaxed)) return;
        framePeak = std::max (framePeak, std::fabs (x));
        frameSq += (double) x * x;
        for (int b = 0; b < kBands; ++b) { const float y = bp[b].process (x); frameBand[b] += (double) y * y; }
        if (++frameCount >= frameLen) endFrame (f0);
    }

    AssistResult compute() const
    {
        AssistResult r;
        const int vf = voicedFrames.load();
        r.seconds = (float) totalFrames.load() * 0.01f;
        r.voicedSeconds = (float) vf * 0.01f;
        if (vf < 150) return r; // se necesitan >= 1.5 s con voz
        r.valid = true;

        // --- Tonalidad ---
        static const double major[12] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
        static const double minorP[12] = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };
        double h[12]; double hm = 0;
        for (int i = 0; i < 12; ++i) { h[i] = pcHist[i].load(); hm += h[i]; }
        hm /= 12.0;
        double best = -2.0, second = -2.0; int bk = 0; bool bm = false;
        for (int k = 0; k < 12; ++k)
            for (int m = 0; m < 2; ++m)
            {
                const double* p = m ? minorP : major;
                double pm = 0; for (int i = 0; i < 12; ++i) pm += p[i]; pm /= 12.0;
                double num = 0, dh = 0, dp = 0;
                for (int i = 0; i < 12; ++i)
                {
                    const double a = h[(k + i) % 12] - hm, b = p[i] - pm;
                    num += a * b; dh += a * a; dp += b * b;
                }
                const double corr = (dh > 0 && dp > 0) ? num / std::sqrt (dh * dp) : -1.0;
                if (corr > best) { second = best; best = corr; bk = k; bm = (m == 1); }
                else if (corr > second) second = corr;
            }
        r.key = bk; r.minor = bm;
        r.keyConfidence = (float) clampf ((float) ((best - second) * 6.0), 0.0f, 1.0f);

        // --- Rango de tono ---
        auto midiPercentile = [&] (double pct)
        {
            double total = 0; for (int i = 0; i < 128; ++i) total += midiHist[i].load();
            if (total <= 0) return 0.0f;
            double acc = 0;
            for (int i = 0; i < 128; ++i) { acc += midiHist[i].load(); if (acc >= total * pct) return midiToHz ((float) i); }
            return 0.0f;
        };
        r.f0Low = midiPercentile (0.05); r.f0Median = midiPercentile (0.5); r.f0High = midiPercentile (0.95);

        // --- Dinamica ---
        auto peakPercentile = [&] (double pct)
        {
            double total = 0; for (int i = 0; i < 100; ++i) total += peakHist[i].load();
            if (total <= 0) return -20.0f;
            double acc = 0;
            for (int i = 0; i < 100; ++i) { acc += peakHist[i].load(); if (acc >= total * pct) return (float) (i - 100); }
            return -20.0f;
        };
        r.peakP10Db = peakPercentile (0.10);
        const float p50 = peakPercentile (0.50);
        r.peakP90Db = peakPercentile (0.90);
        const float range = r.peakP90Db - r.peakP10Db;
        r.ratio = range > 20.0f ? 4.0f : (range > 12.0f ? 3.5f : 2.5f);
        r.thresholdDb = clampf (r.peakP90Db - 8.0f, -42.0f, -8.0f);
        const float avgGr = std::max (0.0f, p50 + 4.0f - r.thresholdDb) * (1.0f - 1.0f / r.ratio);
        r.makeupDb = clampf (0.7f * avgGr + 1.0f, 0.0f, 10.0f);

        // --- Espectro por octavas (referencia tipica de voz cantada/rapeada, dB re 500 Hz) ---
        static const float ref[kBands] = { -6.0f, -1.0f, 0.0f, -5.0f, -11.0f, -16.0f, -22.0f };
        float e[kBands];
        for (int b = 0; b < kBands; ++b)
            e[b] = 10.0f * std::log10 ((float) (bandE[b].load() / std::max (1, vf)) + 1.0e-12f);
        const float offset = 0.5f * ((e[2] - ref[2]) + (e[3] - ref[3]));
        float dev[kBands];
        for (int b = 0; b < kBands; ++b) dev[b] = (e[b] - ref[b]) - offset;

        r.hpfHz = dev[0] > 5.0f ? 120.0f : (dev[0] > 2.0f ? 95.0f : 80.0f);
        r.lowGainDb = dev[0] < -7.0f ? 1.5f : 0.0f;
        r.mudFreq = 300.0f;
        r.mudGainDb = dev[1] > 1.5f ? -clampf ((dev[1] - 1.0f) * 0.8f, 0.0f, 5.0f) : 0.0f;
        const float pres = 0.5f * (dev[4] + dev[5]);
        r.presFreq = 3500.0f;
        if (pres < -2.0f)      r.presGainDb = clampf (-pres * 0.7f, 0.0f, 5.0f);
        else if (pres > 4.0f)  r.presGainDb = -clampf ((pres - 3.0f) * 0.5f, 0.0f, 3.0f);
        r.airGainDb = dev[6] < -3.0f ? clampf (-dev[6] * 0.6f, 0.0f, 6.0f) : 0.0f;
        r.deEss = dev[6] > 4.0f ? 0.6f : (dev[6] > 1.0f ? 0.4f : 0.25f);
        return r;
    }

private:
    void reset()
    {
        for (auto& a : pcHist) a.store (0.0);
        for (auto& a : midiHist) a.store (0);
        for (auto& a : peakHist) a.store (0);
        for (auto& a : bandE) a.store (0.0);
        totalFrames.store (0); voicedFrames.store (0);
        framePeak = 0; frameSq = 0; frameCount = 0;
        for (auto& f : frameBand) f = 0.0;
        for (auto& b : bp) b.reset();
    }

    void endFrame (float f0)
    {
        const float rms = (float) std::sqrt (frameSq / (double) frameLen);
        const float rmsDb = gainToDb (rms);
        const bool voiced = f0 > 0.0f && rmsDb > -50.0f;
        totalFrames.store (totalFrames.load() + 1);
        if (voiced)
        {
            voicedFrames.store (voicedFrames.load() + 1);
            const int bin = (int) clampf (std::floor (gainToDb (framePeak) + 100.0f), 0.0f, 99.0f);
            peakHist[bin].store (peakHist[bin].load() + 1);
            for (int b = 0; b < kBands; ++b) bandE[b].store (bandE[b].load() + frameBand[b] / (double) frameLen);
            const float midi = hzToMidi (f0);
            const int n = (int) std::lround (midi);
            const double wgt = 1.0 - std::fabs ((double) midi - n) ;
            const int pc = ((n % 12) + 12) % 12;
            pcHist[pc].store (pcHist[pc].load() + wgt);
            const int mb = std::min (127, std::max (0, n));
            midiHist[mb].store (midiHist[mb].load() + 1);
        }
        framePeak = 0; frameSq = 0; frameCount = 0;
        for (auto& f : frameBand) f = 0.0;
    }

    double sr = 48000.0;
    int frameLen = 480, frameCount = 0;
    float framePeak = 0.0f; double frameSq = 0.0; double frameBand[kBands] {};
    Biquad bp[kBands];
    std::atomic<bool> running { false };
    std::atomic<int> totalFrames { 0 }, voicedFrames { 0 };
    std::atomic<double> pcHist[12], bandE[kBands];
    std::atomic<int> midiHist[128], peakHist[100];
};

} // namespace vt
