// Prueba del procesador completo (sin interfaz grafica): corre todos los presets con una
// voz sintetica y comprueba que no hay NaN, que el nivel es razonable y que el estado se guarda/recupera.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Source/PluginProcessor.h"
#include "../Source/Presets.h"
#include <cstdio>

static int failures = 0;
#define CHECK(cond, ...) do { if (cond) std::printf ("  [ OK ] "); else { std::printf ("  [FAIL] "); ++failures; } std::printf (__VA_ARGS__); std::printf ("\n"); } while (0)

static void fillVoice (juce::AudioBuffer<float>& b, double& phase, double f0, double sr)
{
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        phase += 2.0 * juce::MathConstants<double>::pi * f0 / sr;
        double s = 0;
        for (int k = 1; k <= 25; ++k) s += std::sin (k * phase) / k * (1.0 + 3.0 * std::exp (-std::pow ((k * f0 - 700) / 250, 2)));
        for (int c = 0; c < b.getNumChannels(); ++c) b.setSample (c, i, (float) (0.25 * s));
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc > 2 && juce::String (argv[1]) == "--screenshot")
    {
        VozTrapAudioProcessor sp;
        sp.setPlayConfigDetails (2, 2, 48000.0, 256);
        sp.prepareToPlay (48000.0, 256);
        sp.setCurrentProgram (4);
        std::unique_ptr<juce::AudioProcessorEditor> ed (sp.createEditor());
        ed->setBounds (0, 0, 1180, 760);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::File f (argv[2]);
        f.deleteFile();
        juce::FileOutputStream out (f);
        juce::PNGImageFormat().writeImageToStream (img, out);
        std::printf ("screenshot %dx%d\n", img.getWidth(), img.getHeight());
        ed = nullptr;
        return 0;
    }
    const double sr = 48000.0;
    const int block = 256;

    VozTrapAudioProcessor p;
    std::printf ("Parametros: %d, presets: %d\n", (int) p.getParameters().size(), p.getNumPrograms());
    p.setPlayConfigDetails (2, 2, sr, block);
    p.prepareToPlay (sr, block);
    std::printf ("Latencia: %d muestras (%.1f ms)\n", p.getLatencySamples(), 1000.0 * p.getLatencySamples() / sr);

    for (int preset = 0; preset < p.getNumPrograms(); ++preset)
    {
        p.setCurrentProgram (preset);
        p.reset();
        juce::AudioBuffer<float> buf (2, block);
        juce::MidiBuffer midi;
        double phase = 0; bool finite = true; float peak = 0; double rms = 0; long cnt = 0;
        for (int blk = 0; blk < (int) (sr * 3 / block); ++blk)
        {
            const double f0 = 200.0 * std::pow (2.0, 0.4 / 12.0 * std::sin (2 * 3.14159 * 5.5 * blk * block / sr));
            fillVoice (buf, phase, f0, sr);
            p.processBlock (buf, midi);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < block; ++i)
                {
                    const float v = buf.getSample (c, i);
                    if (! std::isfinite (v)) finite = false;
                    peak = std::max (peak, std::fabs (v));
                    if (blk > 100) { rms += (double) v * v; ++cnt; }
                }
        }
        CHECK (finite && peak < 1.0f && peak > 0.01f, "preset %-38s pico %.2f, rms %.1f dBFS", p.getProgramName (preset).toRawUTF8(), peak, 10 * std::log10 (rms / (double) cnt + 1e-12));
    }

    // Mono -> mono y mono -> estereo
    {
        juce::AudioProcessor::BusesLayout l;
        l.inputBuses.add (juce::AudioChannelSet::mono());
        l.outputBuses.add (juce::AudioChannelSet::mono());
        VozTrapAudioProcessor pm;
        CHECK (pm.setBusesLayout (l), "layout mono/mono aceptado");
        pm.prepareToPlay (sr, block);
        juce::AudioBuffer<float> buf (1, block); juce::MidiBuffer midi; double ph = 0; bool finite = true;
        for (int blk = 0; blk < 200; ++blk) { fillVoice (buf, ph, 180.0, sr); pm.processBlock (buf, midi); for (int i = 0; i < block; ++i) if (! std::isfinite (buf.getSample (0, i))) finite = false; }
        CHECK (finite, "proceso mono estable");
    }

    // Estado: guardar y restaurar
    {
        p.setCurrentProgram (1);
        p.apvts.getParameter (pid::key)->setValueNotifyingHost (p.apvts.getParameter (pid::key)->convertTo0to1 (5.0f));
        juce::MemoryBlock mb; p.getStateInformation (mb);
        VozTrapAudioProcessor q; q.setStateInformation (mb.getData(), (int) mb.getSize());
        CHECK ((int) q.apvts.getRawParameterValue (pid::key)->load() == 5 && q.getCurrentProgram() == 1, "estado guardado/restaurado (tono=%d, preset=%d)", (int) q.apvts.getRawParameterValue (pid::key)->load(), q.getCurrentProgram());
    }

    // Asistente
    {
        p.setCurrentProgram (0);
        p.reset(); p.prepareToPlay (sr, block);
        p.assistStart();
        juce::AudioBuffer<float> buf (2, block); juce::MidiBuffer midi; double ph = 0;
        const double notes[] = { 220.0, 261.63, 329.63, 293.66, 261.63, 220.0, 246.94, 261.63, 293.66, 329.63, 392.0, 329.63 };
        for (double f : notes)
            for (int blk = 0; blk < (int) (sr * 0.6 / block); ++blk) { fillVoice (buf, ph, f, sr); p.processBlock (buf, midi); }
        p.assistStop();
        const auto r = p.assistResult();
        CHECK (r.valid && ((r.key == 9 && r.minor) || (r.key == 0 && ! r.minor)), "asistente: %s %s", vt::kNoteNames[r.key], r.minor ? "menor" : "mayor");
        p.assistApply (r);
        CHECK (std::fabs (p.apvts.getRawParameterValue (pid::thresh)->load() - r.thresholdDb) < 0.2f, "asistente aplicado al plugin (umbral %.1f dB)", p.apvts.getRawParameterValue (pid::thresh)->load());
    }

    std::printf ("\n%s (%d fallos)\n", failures == 0 ? "TODAS LAS PRUEBAS PASARON" : "HAY FALLOS", failures);
    return failures == 0 ? 0 : 1;
}
