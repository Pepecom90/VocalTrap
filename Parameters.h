#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP/Scales.h"

// ---------------------------------------------------------------------------------------------
//  Identificadores de parametros
// ---------------------------------------------------------------------------------------------
namespace pid
{
#define VT_ID(name) inline constexpr const char* name = #name;
VT_ID (inGain) VT_ID (outGain)
// Auto-Tune
VT_ID (tuneOn) VT_ID (key) VT_ID (scale) VT_ID (speed) VT_ID (amount) VT_ID (humanize)
// Armonias
VT_ID (harmOn) VT_ID (hHuman)
VT_ID (h1On) VT_ID (h1Int) VT_ID (h1Lvl) VT_ID (h1Pan)
VT_ID (h2On) VT_ID (h2Int) VT_ID (h2Lvl) VT_ID (h2Pan)
VT_ID (h3On) VT_ID (h3Int) VT_ID (h3Lvl) VT_ID (h3Pan)
// EQ
VT_ID (eqOn) VT_ID (hpf) VT_ID (lowGain) VT_ID (mudFreq) VT_ID (mudGain) VT_ID (presFreq) VT_ID (presGain) VT_ID (airGain)
// Compresor + de-esser
VT_ID (compOn) VT_ID (thresh) VT_ID (ratio) VT_ID (attack) VT_ID (release) VT_ID (makeup) VT_ID (compMix)
VT_ID (deess) VT_ID (deessFreq)
// Delay
VT_ID (delayOn) VT_ID (dSync) VT_ID (dTime) VT_ID (dDiv) VT_ID (dFb) VT_ID (dTone) VT_ID (dPing) VT_ID (dDuck) VT_ID (dMix)
// Reverb
VT_ID (revOn) VT_ID (rSize) VT_ID (rDecay) VT_ID (rPre) VT_ID (rDamp) VT_ID (rLow) VT_ID (rMix)
#undef VT_ID
}

namespace vtparams
{
inline juce::String U (const char* s) { return juce::String::fromUTF8 (s); }

// Divisiones del delay sincronizado: nombre y duracion en negras.
inline const char* const kDivNames[] = { "1/2", "1/4", "1/4.", "1/4T", "1/8", "1/8.", "1/8T", "1/16", "1/16." };
inline constexpr float kDivBeats[]   = { 2.0f, 1.0f, 1.5f, 2.0f / 3.0f, 0.5f, 0.75f, 1.0f / 3.0f, 0.25f, 0.375f };
inline constexpr int kNumDivs = 9;

inline std::unique_ptr<juce::AudioParameterFloat> mkFloat (const char* id, const char* name, float lo, float hi,
                                                           float def, float skew, const char* unit, int decimals)
{
    const juce::String u = U (unit);
    juce::NormalisableRange<float> range (lo, hi, 0.0f, skew);
    auto attrs = juce::AudioParameterFloatAttributes().withStringFromValueFunction (
        [u, decimals] (float v, int) { return juce::String (v, decimals) + u; });
    return std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, U (name), range, def, attrs);
}

inline std::unique_ptr<juce::AudioParameterInt> mkInt (const char* id, const char* name, int lo, int hi, int def)
{
    auto attrs = juce::AudioParameterIntAttributes().withStringFromValueFunction (
        [] (int v, int) { return (v > 0 ? juce::String ("+") : juce::String()) + juce::String (v) + " st"; });
    return std::make_unique<juce::AudioParameterInt> (juce::ParameterID { id, 1 }, U (name), lo, hi, def, attrs);
}

inline std::unique_ptr<juce::AudioParameterBool> mkBool (const char* id, const char* name, bool def)
{
    return std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, U (name), def);
}

inline std::unique_ptr<juce::AudioParameterChoice> mkChoice (const char* id, const char* name, const juce::StringArray& items, int def)
{
    return std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, U (name), items, def);
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout L;

    L.add (mkFloat (pid::inGain,  "Entrada", -24.0f, 24.0f, 0.0f, 1.0f, " dB", 1));
    L.add (mkFloat (pid::outGain, "Salida",  -24.0f, 12.0f, 0.0f, 1.0f, " dB", 1));

    // --- Auto-Tune ---
    juce::StringArray keys, scales, divs;
    for (auto* k : vt::kNoteNames) keys.add (k);
    for (int i = 0; i < vt::kNumScales; ++i) scales.add (U (vt::kScales[i].name));
    for (auto* d : kDivNames) divs.add (d);

    L.add (mkBool   (pid::tuneOn, "Autotune", true));
    L.add (mkChoice (pid::key, "Tono", keys, 9));
    L.add (mkChoice (pid::scale, "Escala", scales, 2));
    L.add (mkFloat  (pid::speed, "Velocidad de afinacion", 0.0f, 400.0f, 12.0f, 0.4f, " ms", 0));
    L.add (mkFloat  (pid::amount, "Cantidad de afinacion", 0.0f, 100.0f, 100.0f, 1.0f, " %", 0));
    L.add (mkFloat  (pid::humanize, "Humanizar afinacion", 0.0f, 100.0f, 20.0f, 1.0f, " %", 0));

    // --- Armonias ---
    L.add (mkBool  (pid::harmOn, "Armonias", false));
    L.add (mkFloat (pid::hHuman, "Armonias humanizar", 0.0f, 100.0f, 35.0f, 1.0f, " %", 0));
    L.add (mkBool  (pid::h1On, "Voz 1 activa", true));
    L.add (mkInt   (pid::h1Int, "Voz 1 intervalo", -12, 12, 4));
    L.add (mkFloat (pid::h1Lvl, "Voz 1 nivel", -24.0f, 6.0f, -8.0f, 1.0f, " dB", 1));
    L.add (mkFloat (pid::h1Pan, "Voz 1 pan", -1.0f, 1.0f, -0.5f, 1.0f, "", 2));
    L.add (mkBool  (pid::h2On, "Voz 2 activa", true));
    L.add (mkInt   (pid::h2Int, "Voz 2 intervalo", -12, 12, 7));
    L.add (mkFloat (pid::h2Lvl, "Voz 2 nivel", -24.0f, 6.0f, -9.0f, 1.0f, " dB", 1));
    L.add (mkFloat (pid::h2Pan, "Voz 2 pan", -1.0f, 1.0f, 0.5f, 1.0f, "", 2));
    L.add (mkBool  (pid::h3On, "Voz 3 activa", false));
    L.add (mkInt   (pid::h3Int, "Voz 3 intervalo", -12, 12, -12));
    L.add (mkFloat (pid::h3Lvl, "Voz 3 nivel", -24.0f, 6.0f, -10.0f, 1.0f, " dB", 1));
    L.add (mkFloat (pid::h3Pan, "Voz 3 pan", -1.0f, 1.0f, 0.0f, 1.0f, "", 2));

    // --- EQ ---
    L.add (mkBool  (pid::eqOn, "EQ", true));
    L.add (mkFloat (pid::hpf, "EQ Corte graves", 20.0f, 500.0f, 80.0f, 0.4f, " Hz", 0));
    L.add (mkFloat (pid::lowGain, "EQ Graves", -12.0f, 12.0f, 0.0f, 1.0f, " dB", 1));
    L.add (mkFloat (pid::mudFreq, "EQ Lodo frecuencia", 150.0f, 900.0f, 300.0f, 0.5f, " Hz", 0));
    L.add (mkFloat (pid::mudGain, "EQ Lodo ganancia", -12.0f, 12.0f, 0.0f, 1.0f, " dB", 1));
    L.add (mkFloat (pid::presFreq, "EQ Presencia frecuencia", 1500.0f, 8000.0f, 3500.0f, 0.5f, " Hz", 0));
    L.add (mkFloat (pid::presGain, "EQ Presencia ganancia", -12.0f, 12.0f, 0.0f, 1.0f, " dB", 1));
    L.add (mkFloat (pid::airGain, "EQ Aire", -12.0f, 12.0f, 0.0f, 1.0f, " dB", 1));

    // --- Compresor / De-esser ---
    L.add (mkBool  (pid::compOn, "Compresor", true));
    L.add (mkFloat (pid::thresh, "Comp Umbral", -60.0f, 0.0f, -18.0f, 1.0f, " dB", 1));
    L.add (mkFloat (pid::ratio, "Comp Ratio", 1.0f, 20.0f, 3.5f, 0.5f, ":1", 1));
    L.add (mkFloat (pid::attack, "Comp Ataque", 0.1f, 100.0f, 6.0f, 0.4f, " ms", 1));
    L.add (mkFloat (pid::release, "Comp Liberacion", 10.0f, 1000.0f, 90.0f, 0.4f, " ms", 0));
    L.add (mkFloat (pid::makeup, "Comp Ganancia", 0.0f, 24.0f, 3.0f, 1.0f, " dB", 1));
    L.add (mkFloat (pid::compMix, "Comp Mezcla", 0.0f, 100.0f, 100.0f, 1.0f, " %", 0));
    L.add (mkFloat (pid::deess, "De-esser", 0.0f, 100.0f, 30.0f, 1.0f, " %", 0));
    L.add (mkFloat (pid::deessFreq, "De-esser frecuencia", 4000.0f, 10000.0f, 6500.0f, 1.0f, " Hz", 0));

    // --- Delay ---
    L.add (mkBool   (pid::delayOn, "Delay", true));
    L.add (mkBool   (pid::dSync, "Delay sync", true));
    L.add (mkFloat  (pid::dTime, "Delay tiempo", 20.0f, 1500.0f, 300.0f, 0.5f, " ms", 0));
    L.add (mkChoice (pid::dDiv, "Delay division", divs, 5));
    L.add (mkFloat  (pid::dFb, "Delay feedback", 0.0f, 90.0f, 30.0f, 1.0f, " %", 0));
    L.add (mkFloat  (pid::dTone, "Delay tono", 800.0f, 16000.0f, 5500.0f, 0.4f, " Hz", 0));
    L.add (mkBool   (pid::dPing, "Delay ping-pong", true));
    L.add (mkFloat  (pid::dDuck, "Delay ducking", 0.0f, 100.0f, 50.0f, 1.0f, " %", 0));
    L.add (mkFloat  (pid::dMix, "Delay mezcla", 0.0f, 100.0f, 18.0f, 1.0f, " %", 0));

    // --- Reverb ---
    L.add (mkBool  (pid::revOn, "Reverb", true));
    L.add (mkFloat (pid::rSize, "Reverb tamano", 0.0f, 100.0f, 50.0f, 1.0f, " %", 0));
    L.add (mkFloat (pid::rDecay, "Reverb decaimiento", 0.2f, 8.0f, 1.8f, 0.5f, " s", 1));
    L.add (mkFloat (pid::rPre, "Reverb pre-delay", 0.0f, 250.0f, 20.0f, 0.6f, " ms", 0));
    L.add (mkFloat (pid::rDamp, "Reverb amortiguacion", 0.0f, 100.0f, 50.0f, 1.0f, " %", 0));
    L.add (mkFloat (pid::rLow, "Reverb corte graves", 20.0f, 800.0f, 200.0f, 0.4f, " Hz", 0));
    L.add (mkFloat (pid::rMix, "Reverb mezcla", 0.0f, 100.0f, 14.0f, 1.0f, " %", 0));

    return L;
}

} // namespace vtparams
