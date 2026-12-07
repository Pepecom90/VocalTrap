#pragma once
#include "Biquad.h"

namespace vt
{
// Delay estereo con ping-pong, filtros en la realimentacion y "ducking"
// (el eco baja cuando la voz canta y sube en los huecos). Devuelve solo la senal humeda.
class StereoDelay
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        dl.prepare ((int) (sr * 3.0));
        dr.prepare ((int) (sr * 3.0));
        reset();
        setParams (300.0f, 0.3f, 5000.0f, true, 0.5f);
    }

    void reset()
    {
        dl.reset(); dr.reset();
        lpL.reset(); lpR.reset(); hpL.reset(); hpR.reset();
        env = 0.0f; cur = target;
    }

    void setParams (float timeMs, float feedbackIn, float toneHz, bool pingPongIn, float duckIn)
    {
        target = clampf (timeMs * 0.001f * (float) sr, 16.0f, (float) (sr * 2.5));
        fb = clampf (feedbackIn, 0.0f, 0.92f);
        ping = pingPongIn;
        duck = clampf (duckIn, 0.0f, 1.0f);
        const auto lp = BiquadCoeffs::make (FilterType::LowPass, sr, toneHz, 0.707);
        const auto hp = BiquadCoeffs::make (FilterType::HighPass, sr, 220.0, 0.707);
        lpL.set (lp); lpR.set (lp); hpL.set (hp); hpR.set (hp);
        envA = coefForTime (0.005f, sr);
        envR = coefForTime (0.180f, sr);
    }

    inline void process (float inL, float inR, float& wetL, float& wetR)
    {
        cur += (target - cur) * 0.0012f;
        const float mono = 0.5f * (inL + inR);
        const float yl = dl.read (cur), yr = dr.read (cur);
        const float fl = hpL.process (lpL.process (yl));
        const float fr = hpR.process (lpR.process (yr));

        if (ping) { dl.push (mono + fb * fr); dr.push (fb * fl); }
        else      { dl.push (inL + fb * fl);  dr.push (inR + fb * fr); }

        const float a = std::fabs (mono);
        env += (a > env ? envA : envR) * (a - env);
        const float g = 1.0f - duck * clampf (env * 4.0f, 0.0f, 1.0f);
        wetL = yl * g;
        wetR = yr * g;
    }

private:
    double sr = 48000.0;
    FracDelay dl, dr;
    Biquad lpL, lpR, hpL, hpR;
    float cur = 14400.0f, target = 14400.0f, fb = 0.3f, duck = 0.5f, env = 0.0f, envA = 0.1f, envR = 0.001f;
    bool ping = true;
};

// Reverb FDN (Feedback Delay Network) de 8 lineas con matriz de Hadamard,
// difusores de entrada, pre-delay, amortiguacion de agudos y modulacion suave.
class FdnReverb
{
public:
    static constexpr int N = 8;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const float scale = (float) (sr / 48000.0);
        static const float kBase[N] = { 1129, 1327, 1523, 1747, 1933, 2143, 2371, 2579 };
        static const int   kAp[4]   = { 142, 107, 379, 277 };
        for (int i = 0; i < N; ++i)
        {
            baseLen[i] = kBase[i] * scale;
            lines[i].prepare ((int) (baseLen[i] * 1.7f) + 128);
            lfoPhase[i] = 0.9f * (float) i;
            lfoInc[i] = 2.0f * kPi * (0.11f + 0.037f * (float) i) / (float) sr;
        }
        for (int k = 0; k < 4; ++k) { ap[k].len = (float) kAp[k] * scale; ap[k].d.prepare ((int) ap[k].len + 8); }
        pre.prepare ((int) (sr * 0.4));
        reset();
        setParams (0.5f, 1.8f, 20.0f, 0.5f, 200.0f);
        curScale = targetScale; curPre = targetPre;
        updateGains();
    }

    void reset()
    {
        for (auto& l : lines) l.reset();
        for (auto& a : ap) a.d.reset();
        pre.reset(); hp.reset();
        for (int i = 0; i < N; ++i) damp[i] = 0.0f;
    }

    void setParams (float size01, float decaySec, float preMs, float damp01, float lowCutHz)
    {
        targetScale = 0.6f + 1.0f * clampf (size01, 0.0f, 1.0f);
        rt60 = std::max (0.1f, decaySec);
        targetPre = clampf (preMs * 0.001f * (float) sr, 1.0f, (float) (sr * 0.38));
        dampC = 1.0f - 0.88f * clampf (damp01, 0.0f, 1.0f);
        hp.set (BiquadCoeffs::make (FilterType::HighPass, sr, lowCutHz, 0.707));
    }

    inline void process (float inL, float inR, float& wl, float& wr)
    {
        curScale += (targetScale - curScale) * 0.0004f;
        curPre   += (targetPre   - curPre)   * 0.0008f;
        if (++gCount >= 32) { gCount = 0; updateGains(); }

        float x = 0.5f * (inL + inR);
        const float pd = pre.read (std::max (1.0f, curPre));
        pre.push (x);
        x = hp.process (pd);
        for (auto& a : ap) x = a.process (x);

        const float depth = 5.0f * (float) (sr / 48000.0);
        float v[N];
        for (int i = 0; i < N; ++i)
        {
            const float mod = depth * std::sin (lfoPhase[i]);
            lfoPhase[i] += lfoInc[i];
            if (lfoPhase[i] > 2.0f * kPi) lfoPhase[i] -= 2.0f * kPi;
            const float d = lines[i].read (baseLen[i] * curScale + mod);
            damp[i] += dampC * (d - damp[i]);
            v[i] = damp[i] * gains[i];
        }

        wl = outScale * (damp[0] - damp[2] + damp[4] - damp[6]);
        wr = outScale * (damp[1] - damp[3] + damp[5] - damp[7]);

        // Matriz de Hadamard 8x8 (ortogonal -> conserva energia)
        for (int len = 1; len < N; len <<= 1)
            for (int i = 0; i < N; i += 2 * len)
                for (int j = i; j < i + len; ++j)
                {
                    const float a = v[j], b = v[j + len];
                    v[j] = a + b; v[j + len] = a - b;
                }
        constexpr float h = 0.35355339f;
        for (int i = 0; i < N; ++i)
            lines[i].push (x * injGain * ((i & 1) ? -1.0f : 1.0f) + v[i] * h);
    }

private:
    struct Allpass
    {
        FracDelay d; float len = 100.0f, g = 0.6f;
        inline float process (float x)
        {
            const float z = d.read (len);
            const float v = x - g * z;
            d.push (v);
            return g * v + z;
        }
    };

    void updateGains()
    {
        for (int i = 0; i < N; ++i)
            gains[i] = std::pow (10.0f, -3.0f * baseLen[i] * curScale / ((float) sr * rt60));
    }

    double sr = 48000.0;
    FracDelay lines[N], pre;
    Allpass ap[4];
    Biquad hp;
    float baseLen[N] {}, lfoPhase[N] {}, lfoInc[N] {}, damp[N] {}, gains[N] {};
    float curScale = 1.1f, targetScale = 1.1f, curPre = 960.0f, targetPre = 960.0f;
    float rt60 = 1.8f, dampC = 0.5f;
    float injGain = 0.5f, outScale = 0.35f;
    int gCount = 0;
};

} // namespace vt
