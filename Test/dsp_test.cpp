// Pruebas offline del nucleo DSP con senales sinteticas (sin JUCE).
#include "../Source/DSP/AutoTune.h"
#include "../Source/DSP/Assist.h"
#include "../Source/DSP/Dynamics.h"
#include "../Source/DSP/Effects.h"
#include "../Source/DSP/PsolaShifter.h"
#include <chrono>
#include <cstdio>
#include <functional>
#include <numeric>

using namespace vt;
static const double SR = 48000.0;
static int failures = 0;

#define CHECK(cond, ...) do { if (cond) std::printf ("  [ OK ] "); else { std::printf ("  [FAIL] "); ++failures; } std::printf (__VA_ARGS__); std::printf ("\n"); } while (0)

// Voz sintetica: serie armonica con dos formantes y vibrato opcional.
static std::vector<float> makeVoice (double seconds, std::function<double (double)> f0t, float amp = 0.4f)
{
    const size_t n = (size_t) (seconds * SR);
    std::vector<float> x (n);
    double ph = 0;
    for (size_t i = 0; i < n; ++i)
    {
        const double t = (double) i / SR;
        const double f0 = f0t (t);
        ph += 2.0 * kPiD * f0 / SR;
        double s = 0;
        for (int k = 1; k <= 40 && k * f0 < SR * 0.45; ++k)
        {
            const double fk = k * f0;
            const double a = (1.0 / k) * (1.0 + 3.0 * std::exp (-std::pow ((fk - 700) / 250, 2)) + 2.0 * std::exp (-std::pow ((fk - 1800) / 350, 2)));
            s += a * std::sin (k * ph);
        }
        x[i] = (float) s;
    }
    float pk = 0; for (float v : x) pk = std::max (pk, std::fabs (v));
    for (auto& v : x) v *= amp / pk;
    return x;
}

static float centsBetween (float f, float ref) { return 1200.0f * std::log2 (f / ref); }

// Mide el tono medio de una senal con un tracker independiente (entre t0 y t1 segundos).
static float measurePitch (const std::vector<float>& x, double t0, double t1, float* spreadCents = nullptr)
{
    PitchTracker tr; tr.prepare (SR);
    std::vector<float> f;
    for (size_t i = 0; i < x.size(); ++i)
    {
        tr.push (x[i]);
        if (tr.consumeUpdate() && (double) i / SR >= t0 && (double) i / SR <= t1 && tr.frequency() > 0) f.push_back (tr.frequency());
    }
    if (f.empty()) return 0.0f;
    std::sort (f.begin(), f.end());
    const float med = f[f.size() / 2];
    if (spreadCents)
    {
        double acc = 0; for (float v : f) acc += std::pow (centsBetween (v, med), 2);
        *spreadCents = (float) std::sqrt (acc / (double) f.size());
    }
    return med;
}

int main()
{
    std::printf ("== 1. Detector de tono (YIN) ==\n");
    {
        for (float f0 : { 98.0f, 130.0f, 215.0f, 330.0f, 520.0f })
        {
            auto x = makeVoice (1.5, [f0] (double) { return (double) f0; });
            const float m = measurePitch (x, 0.4, 1.5);
            CHECK (std::fabs (centsBetween (m, f0)) < 8.0f, "f0=%.0f Hz -> detectado %.2f Hz (%.1f cents)", f0, m, centsBetween (m, f0));
        }
        auto xv = makeVoice (2.0, [] (double t) { return 215.0 * std::pow (2.0, 0.3 / 12.0 * std::sin (2 * kPiD * 5.5 * t)); });
        const float m = measurePitch (xv, 0.4, 2.0);
        CHECK (std::fabs (centsBetween (m, 215.0f)) < 15.0f, "con vibrato +-30c: mediana %.2f Hz", m);
    }

    std::printf ("== 2. PSOLA: ratio 1 = identidad con latencia fija ==\n");
    {
        PsolaShifter s; s.prepare (SR, 80.0f, 1.25f);
        auto x = makeVoice (1.0, [] (double) { return 215.0; });
        const int lat = s.latency();
        double err = 0, sig = 0;
        const float period = (float) (SR / 215.0);
        for (size_t i = 0; i < x.size(); ++i)
        {
            const float y = s.process (x[i], period, 1.0f);
            if ((int) i > lat + 4000) { const double d = y - x[i - (size_t) lat]; err += d * d; sig += (double) x[i - (size_t) lat] * x[i - (size_t) lat]; }
        }
        const double snr = 10 * std::log10 (sig / std::max (err, 1e-20));
        CHECK (snr > 25.0, "SNR frente a la entrada retrasada %d muestras (%.1f ms): %.1f dB", lat, 1000.0 * lat / SR, snr);
    }

    std::printf ("== 3. PSOLA: cambios de tono exactos ==\n");
    {
        struct Case { float f0; float semis; float span; };
        for (Case c : { Case { 215, 4, 2.0f }, Case { 215, 7, 2.0f }, Case { 215, -12, 2.0f }, Case { 215, 12, 2.0f }, Case { 130, 3, 2.0f }, Case { 215, -1.5f, 1.25f }, Case { 215, 1.5f, 1.25f } })
        {
            PsolaShifter s; s.prepare (SR, 80.0f, c.span);
            auto x = makeVoice (1.5, [&] (double) { return (double) c.f0; });
            const float period = (float) (SR / c.f0), ratio = std::pow (2.0f, c.semis / 12.0f);
            std::vector<float> y (x.size());
            for (size_t i = 0; i < x.size(); ++i) y[i] = s.process (x[i], period, ratio);
            const float m = measurePitch (y, 0.6, 1.5);
            const float expect = c.f0 * ratio;
            CHECK (std::fabs (centsBetween (m, expect)) < 6.0f, "%.0f Hz %+.1f st -> %.2f Hz (esperado %.2f, %.1f cents)", c.f0, c.semis, m, expect, centsBetween (m, expect));
        }
    }

    std::printf ("== 4. Auto-Tune completo (nota objetivo A3 = 220 Hz, escala A menor) ==\n");
    {
        for (int pass = 0; pass < 3; ++pass)
        {
            const float speedMs = pass == 0 ? 0.0f : (pass == 1 ? 30.0f : 150.0f);
            AutoTuneEngine eng; eng.prepare (SR); eng.setParams (9, 2, speedMs, 1.0f, 0.0f);
            PsolaShifter sh; sh.prepare (SR, 80.0f, 1.25f);
            // voz desafinada ~ +/-30c de vibrato alrededor de 213 Hz (45 cents bajo A3)
            auto x = makeVoice (3.0, [] (double t) { return 213.0 * std::pow (2.0, 0.3 / 12.0 * std::sin (2 * kPiD * 5.5 * t)); });
            std::vector<float> y (x.size());
            for (size_t i = 0; i < x.size(); ++i)
            {
                eng.process (x[i]);
                y[i] = sh.process (x[i], eng.periodSamples(), std::pow (2.0f, eng.correctionSemis() / 12.0f));
            }
            float spread = 0, spreadIn = 0;
            const float m = measurePitch (y, 1.0, 3.0, &spread);
            measurePitch (x, 1.0, 3.0, &spreadIn);
            std::printf ("     retune %.0f ms: mediana %.2f Hz (%.1f cents de 220), desviacion %.1f cents (entrada: %.1f)\n", speedMs, m, centsBetween (m, 220.0f), spread, spreadIn);
            if (pass == 0) CHECK (std::fabs (centsBetween (m, 220.0f)) < 12.0f && spread < 14.0f, "retune instantaneo: bloquea la nota y aplana el vibrato");
            if (pass == 1) CHECK (std::fabs (centsBetween (m, 220.0f)) < 14.0f, "retune 30 ms: afinado");
            if (pass == 2) CHECK (std::fabs (centsBetween (m, 220.0f)) < 25.0f && spread > 8.0f, "retune 150 ms: afina pero conserva parte del vibrato");
        }
    }

    std::printf ("== 5. Armonias (tercera menor y quinta sobre la nota afinada) ==\n");
    {
        AutoTuneEngine eng; eng.prepare (SR); eng.setParams (9, 2, 0.0f, 1.0f, 0.0f);
        PsolaShifter hv[2]; hv[0].prepare (SR, 80.0f, 2.0f); hv[1].prepare (SR, 80.0f, 2.0f);
        const int intervals[2] = { 3, 7 };
        int tgt[2] = { 3, 7 };
        auto x = makeVoice (2.5, [] (double) { return 213.0; });
        std::vector<float> y0 (x.size()), y1 (x.size());
        for (size_t i = 0; i < x.size(); ++i)
        {
            eng.process (x[i]);
            const int t = eng.targetNote();
            for (int v = 0; v < 2; ++v)
            {
                float semi = 0;
                if (t >= 0) { const int vn = snapToScale ((float) (t + intervals[v]), 9, 2); tgt[v] = vn - t; semi = eng.correctionSemis() + (float) tgt[v]; }
                const float y = hv[v].process (x[i], eng.periodSamples(), std::pow (2.0f, semi / 12.0f));
                (v ? y1 : y0)[i] = y;
            }
        }
        const float a = measurePitch (y0, 1.0, 2.5), b = measurePitch (y1, 1.0, 2.5);
        std::printf ("     intervalos reales tras ajustar a la escala: %+d y %+d semitonos\n", tgt[0], tgt[1]);
        CHECK (std::fabs (centsBetween (a, 220.0f * std::pow (2.0f, tgt[0] / 12.0f))) < 15.0f, "voz 1: %.2f Hz", a);
        CHECK (std::fabs (centsBetween (b, 220.0f * std::pow (2.0f, tgt[1] / 12.0f))) < 15.0f, "voz 2: %.2f Hz", b);
    }

    std::printf ("== 6. Compresor ==\n");
    {
        Compressor c; c.prepare (SR); c.setParams (-20.0f, 4.0f, 2.0f, 80.0f, 0.0f, 1.0f);
        double acc = 0; int n = 0; float pk = 0;
        for (int i = 0; i < (int) SR; ++i)
        {
            float l = 0.3162f * std::sin (2 * kPi * 440.0f * (float) i / (float) SR), r = l;  // -10 dBFS
            c.process (l, r);
            if (i > (int) (SR * 0.5)) { pk = std::max (pk, std::fabs (l)); ++n; }
        }
        (void) acc;
        CHECK (std::fabs (gainToDb (pk) - (-17.5f)) < 1.0f, "seno -10 dBFS, umbral -20, 4:1 -> salida %.2f dBFS (esperado ~-17.5)", gainToDb (pk));
    }

    std::printf ("== 7. Delay ==\n");
    {
        StereoDelay d; d.prepare (SR); d.setParams (250.0f, 0.5f, 16000.0f, false, 0.0f);
        std::vector<float> out ((size_t) (SR * 1.2));
        for (size_t i = 0; i < out.size(); ++i) { float wl, wr; d.process (i == 0 ? 1.0f : 0.0f, 0.0f, wl, wr); out[i] = wl; }
        size_t p1 = 0; float m1 = 0; for (size_t i = 100; i < out.size(); ++i) if (std::fabs (out[i]) > m1) { m1 = std::fabs (out[i]); p1 = i; }
        CHECK (std::fabs ((double) p1 / SR - 0.25) < 0.003, "primer eco en %.1f ms (esperado 250)", 1000.0 * (double) p1 / SR);
        size_t p2 = 0; float m2 = 0; for (size_t i = p1 + 2000; i < out.size(); ++i) if (std::fabs (out[i]) > m2) { m2 = std::fabs (out[i]); p2 = i; }
        CHECK (m2 < m1 && m2 > 0.1f * m1, "segundo eco en %.1f ms con menos nivel", 1000.0 * (double) p2 / SR);
    }

    std::printf ("== 8. Reverb ==\n");
    {
        FdnReverb rv; rv.prepare (SR); rv.setParams (0.5f, 1.8f, 0.0f, 0.3f, 100.0f);
        std::vector<float> out ((size_t) (SR * 4));
        unsigned seed = 1;
        bool finite = true;
        for (size_t i = 0; i < out.size(); ++i)
        {
            seed = seed * 1664525u + 1013904223u;
            const float in = (i < 2400) ? ((float) (seed >> 8) / 8388608.0f - 1.0f) * 0.5f : 0.0f;
            float wl, wr; rv.process (in, in, wl, wr);
            out[i] = wl; if (! std::isfinite (wl)) finite = false;
        }
        auto rmsDb = [&] (double t0, double t1) { double a = 0; size_t n = 0; for (size_t i = (size_t) (t0 * SR); i < (size_t) (t1 * SR); ++i) { a += out[i] * out[i]; ++n; } return 10 * std::log10 (a / (double) n + 1e-20); };
        const double e0 = rmsDb (0.1, 0.3), e1 = rmsDb (1.0, 1.2), e2 = rmsDb (2.0, 2.2);
        std::printf ("     nivel: 0.1-0.3s %.1f dB, 1.0s %.1f dB, 2.0s %.1f dB  -> pendiente %.1f dB/s\n", e0, e1, e2, (e2 - e1));
        CHECK (finite, "sin NaN/Inf");
        const double slope = (e2 - e1) / 1.0;
        CHECK (slope < -20.0 && slope > -50.0, "decaimiento ~ -33 dB/s para 1.8 s (RT60), medido %.1f dB/s", slope);
    }

    std::printf ("== 9. De-esser ==\n");
    {
        DeEsser de; de.prepare (SR); de.setParams (6500.0f, 1.0f);
        unsigned seed = 7; auto noise = [&] { seed = seed * 1664525u + 1013904223u; return (float) (seed >> 8) / 8388608.0f - 1.0f; };
        Biquad hpn; hpn.set (BiquadCoeffs::make (FilterType::HighPass, SR, 5500.0, 0.707));
        double eIn = 0, eOut = 0, vIn = 0, vOut = 0;
        for (int i = 0; i < (int) SR; ++i)
        {
            const bool sib = i > (int) (SR * 0.5);
            float l = sib ? hpn.process (noise()) * 0.3f : 0.3f * std::sin (2 * kPi * 220.0f * (float) i / (float) SR) + 0.1f * std::sin (2 * kPi * 7000.0f * (float) i / (float) SR);
            float r = l; const float l0 = l;
            de.process (l, r);
            if (i > (int) (SR * 0.7)) { eIn += l0 * l0; eOut += l * l; }
            if (i > (int) (SR * 0.2) && i < (int) (SR * 0.45)) { vIn += l0 * l0; vOut += l * l; }
        }
        CHECK (10 * std::log10 (eOut / eIn) < -4.0, "sibilante: %.1f dB de reduccion", 10 * std::log10 (eOut / eIn));
        CHECK (10 * std::log10 (vOut / vIn) > -2.0, "voz normal casi intacta (%.1f dB)", 10 * std::log10 (vOut / vIn));
    }

    std::printf ("== 10. Asistente (tonalidad A menor, dinamica) ==\n");
    {
        VoiceAnalyzer an; an.prepare (SR);
        AutoTuneEngine eng; eng.prepare (SR); eng.setParams (0, 0, 0, 0, 0);
        an.start();
        const int notes[] = { 57, 60, 64, 62, 60, 57, 59, 60, 62, 64, 67, 64, 62, 60, 57, 57, 64, 60, 62, 57 };
        std::vector<float> sig;
        for (int n : notes)
        {
            const float f = midiToHz ((float) n);
            auto seg = makeVoice (0.45, [f] (double) { return (double) f; }, 0.1f + 0.3f * (float) ((n * 7) % 10) / 10.0f);
            sig.insert (sig.end(), seg.begin(), seg.end());
        }
        for (float v : sig) { eng.process (v); an.processSample (v, eng.frequency()); }
        an.stop();
        const auto r = an.compute();
        CHECK (r.valid, "analisis valido (%.1f s con voz)", r.voicedSeconds);
        const bool ok = (r.key == 9 && r.minor) || (r.key == 0 && ! r.minor);
        CHECK (ok, "tonalidad detectada: %s %s (confianza %.2f) [A menor o su relativa C mayor]", kNoteNames[r.key], r.minor ? "menor" : "mayor", r.keyConfidence);
        std::printf ("     umbral %.1f dB, ratio %.1f:1, makeup %.1f dB, HPF %.0f Hz, lodo %.1f dB, presencia %.1f dB, aire %.1f dB, de-ess %.2f\n",
                     r.thresholdDb, r.ratio, r.makeupDb, r.hpfHz, r.mudGainDb, r.presGainDb, r.airGainDb, r.deEss);
        std::printf ("     rango de voz: %.0f - %.0f Hz (mediana %.0f)\n", r.f0Low, r.f0High, r.f0Median);
    }

    std::printf ("== 11. Rendimiento ==\n");
    {
        AutoTuneEngine eng; eng.prepare (SR); eng.setParams (9, 4, 5.0f, 1.0f, 0.2f);
        PsolaShifter sh[5]; sh[0].prepare (SR, 80.0f, 1.25f); sh[1].prepare (SR, 80.0f, 1.25f);
        for (int i = 2; i < 5; ++i) sh[i].prepare (SR, 80.0f, 2.0f);
        FdnReverb rv; rv.prepare (SR); StereoDelay dl; dl.prepare (SR); Compressor cp; cp.prepare (SR); cp.setParams (-20, 4, 5, 80, 0, 1);
        auto x = makeVoice (10.0, [] (double t) { return 200.0 * std::pow (2.0, 0.3 / 12.0 * std::sin (2 * kPiD * 5.5 * t)); });
        float sink = 0;
        const auto t0 = std::chrono::steady_clock::now();
        for (float v : x)
        {
            eng.process (v);
            const float p = eng.periodSamples(), c = eng.correctionSemis();
            float a = sh[0].process (v, p, std::pow (2.0f, c / 12.0f)), b = sh[1].process (v, p, std::pow (2.0f, c / 12.0f));
            for (int k = 2; k < 5; ++k) { a += 0.3f * sh[k].process (v, p, std::pow (2.0f, (c + (float) k) / 12.0f)); }
            cp.process (a, b);
            float wl, wr, rl, rr; dl.process (a, b, wl, wr); rv.process (a, b, rl, rr);
            sink += a + b + wl + wr + rl + rr;
        }
        const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("     10 s de audio (2 autotune + 3 armonias + comp + delay + reverb) en %.0f ms -> %.1f%% de un nucleo (sink %.1f)\n", ms, ms / 100.0, sink);
        CHECK (ms < 4000.0, "tiempo real con margen");
    }

    std::printf ("\n%s (%d fallos)\n", failures == 0 ? "TODAS LAS PRUEBAS PASARON" : "HAY FALLOS", failures);
    return failures == 0 ? 0 : 1;
}
