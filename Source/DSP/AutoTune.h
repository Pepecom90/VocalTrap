#pragma once
#include "Biquad.h"
#include "PitchTracker.h"
#include "Scales.h"

namespace vt
{
// Motor de afinacion: detecta el tono, elige la nota objetivo de la escala y calcula
// (con la velocidad de "retune" elegida) cuantos semitonos hay que corregir en cada momento.
// No modifica audio: entrega la correccion para los PsolaShifter.
class AutoTuneEngine
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        tracker.prepare (sr, 80.0f, 900.0f);
        hp.set (BiquadCoeffs::make (FilterType::HighPass, sr, 70.0, 0.707));
        reset();
        setParams (0, 2, 10.0f, 1.0f, 0.2f);
    }

    void reset()
    {
        tracker.reset(); hp.reset();
        corr = 0.0f; errTarget = 0.0f; alpha = 1.0f; target = -1000; midi = 0.0f;
        noteAge = 0.0f; unvoicedTime = 0.0f; voiced = false;
    }

    void setParams (int keyIn, int scaleIn, float speedMs, float amountIn, float humanizeIn)
    {
        key = keyIn; scale = std::min (std::max (scaleIn, 0), kNumScales - 1);
        speedSec = std::max (0.0f, speedMs) * 0.001f;
        amount = clampf (amountIn, 0.0f, 1.0f);
        humanize = clampf (humanizeIn, 0.0f, 1.0f);
    }

    // Una muestra mono por llamada.
    inline void process (float mono)
    {
        tracker.push (hp.process (mono));
        if (tracker.consumeUpdate()) onHop();
        noteAge += (float) (1.0 / sr);
        corr += alpha * (errTarget - corr);
    }

    float frequency()        const { return tracker.frequency(); }
    float periodSamples()    const { const float f = tracker.frequency(); return f > 0.0f ? (float) (sr / f) : 0.0f; }
    float correctionSemis()  const { return corr; }
    int   targetNote()       const { return voiced ? target : -1; }
    float detectedMidi()     const { return voiced ? midi : 0.0f; }
    bool  isVoiced()         const { return voiced; }
    float inputLevelDb()     const { return tracker.rmsDb(); }

private:
    void onHop()
    {
        const float f = tracker.frequency();
        if (f > 0.0f)
        {
            voiced = true; unvoicedTime = 0.0f;
            midi = hzToMidi (f);
            const int nt = snapToScale (midi, key, scale, target);
            if (nt != target) { target = nt; noteAge = 0.0f; }
            errTarget = ((float) target - midi) * amount;
            // "Humanize": las notas sostenidas se corrigen mas despacio que los cambios de nota
            const float tau = speedSec + humanize * clampf (noteAge / 0.15f, 0.0f, 1.0f) * 0.08f;
            alpha = coefForTime (tau, sr);
        }
        else
        {
            unvoicedTime += 0.004f;
            if (unvoicedTime > 0.12f)
            {
                voiced = false;
                errTarget = 0.0f;
                alpha = coefForTime (0.15f, sr);
            }
        }
    }

    double sr = 48000.0;
    PitchTracker tracker;
    Biquad hp;
    int key = 0, scale = 2, target = -1000;
    float speedSec = 0.01f, amount = 1.0f, humanize = 0.2f;
    float corr = 0.0f, errTarget = 0.0f, alpha = 1.0f, midi = 0.0f, noteAge = 0.0f, unvoicedTime = 0.0f;
    bool voiced = false;
};

} // namespace vt
