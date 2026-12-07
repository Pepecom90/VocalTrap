#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

using namespace vt;

namespace
{
inline float softLimit (float x)
{
    // Limitador suave de seguridad: transparente por debajo de 0.9, redondea los picos por encima.
    const float a = std::fabs (x);
    if (a <= 0.9f) return x;
    const float y = 0.9f + 0.1f * std::tanh ((a - 0.9f) * 10.0f);
    return x < 0.0f ? -y : y;
}

inline float randomBipolar (uint32_t& s)
{
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    return (float) (s & 0xffffff) / 8388608.0f - 1.0f;
}
} // namespace

VozTrapAudioProcessor::VozTrapAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "VOZTRAP", vtparams::createLayout())
{
}

bool VozTrapAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();
    const bool outOk = out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
    const bool inOk  = in  == juce::AudioChannelSet::mono() || in  == juce::AudioChannelSet::stereo();
    return outOk && inOk;
}

void VozTrapAudioProcessor::prepareToPlay (double sr, int)
{
    sampleRateHz = sr;
    engine.prepare (sr);
    for (auto& s : tuneShift) s.prepare (sr, 80.0f, 1.25f);
    for (auto& s : harmShift) s.prepare (sr, 80.0f, 2.0f);
    for (auto& d : humanDelay) d.prepare ((int) (sr * 0.06));
    deesser.prepare (sr);
    compressor.prepare (sr);
    delay.prepare (sr);
    reverb.prepare (sr);
    analyzer.prepare (sr);

    for (auto& b : eqL) b.reset();
    for (auto& b : eqR) b.reset();
    eqApplied.hpf = -1.0f; // fuerza el recalculo de coeficientes

    const float a = coefForTime (0.02f, sr);
    for (Smooth* s : { &inS, &outS, &tuneS, &eqS, &compS, &dMixS, &rMixS }) s->a = a;
    for (auto& s : vGainS) s.a = a;
    for (auto& s : vDetune) s = 0.0f;
    for (auto& s : vDetuneTarget) s = 0.0f;
    for (auto& s : vDelaySmooth) s = 0.0f;

    latency = tuneShift[0].latency();
    setLatencySamples (latency);
}

void VozTrapAudioProcessor::updateEq (const EqSettings& s)
{
    if (s == eqApplied) return;
    eqApplied = s;
    BiquadCoeffs c[kEqBands];
    makeEqCoeffs (s, sampleRateHz, c);
    for (int b = 0; b < kEqBands; ++b) { eqL[b].set (c[b]); eqR[b].set (c[b]); }
}

void VozTrapAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numCh = buffer.getNumChannels();
    if (n == 0 || numCh == 0) return;

    const int numIn = getTotalNumInputChannels(), numOut = getTotalNumOutputChannels();
    float* L = buffer.getWritePointer (0);
    float* R = numCh > 1 ? buffer.getWritePointer (1) : nullptr;
    if (R != nullptr && numIn == 1) juce::FloatVectorOperations::copy (R, L, n);

    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    auto on  = [&] (const char* id) { return get (id) > 0.5f; };
    const float sr = (float) sampleRateHz;

    // ---------------- Parametros ----------------
    const bool tuneOn = on (pid::tuneOn), harmOn = on (pid::harmOn), eqOn = on (pid::eqOn),
               compOn = on (pid::compOn), delayOn = on (pid::delayOn), revOn = on (pid::revOn);
    const int key = (int) get (pid::key), scale = (int) get (pid::scale);

    engine.setParams (key, scale, get (pid::speed), get (pid::amount) * 0.01f, get (pid::humanize) * 0.01f);

    inS.tgt = dbToGain (get (pid::inGain));
    outS.tgt = dbToGain (get (pid::outGain));
    tuneS.tgt = tuneOn ? 1.0f : 0.0f;
    eqS.tgt = eqOn ? 1.0f : 0.0f;
    compS.tgt = compOn ? 1.0f : 0.0f;
    dMixS.tgt = delayOn ? get (pid::dMix) * 0.01f : 0.0f;
    rMixS.tgt = revOn ? get (pid::rMix) * 0.01f : 0.0f;

    // Armonias
    static const char* const hOnIds[kVoices]  = { pid::h1On, pid::h2On, pid::h3On };
    static const char* const hIntIds[kVoices] = { pid::h1Int, pid::h2Int, pid::h3Int };
    static const char* const hLvlIds[kVoices] = { pid::h1Lvl, pid::h2Lvl, pid::h3Lvl };
    static const char* const hPanIds[kVoices] = { pid::h1Pan, pid::h2Pan, pid::h3Pan };
    int hInt[kVoices]; float panL[kVoices], panR[kVoices];
    const float human = get (pid::hHuman) * 0.01f;
    float delayTarget[kVoices];
    static const float kHumanDelayMs[kVoices] = { 14.0f, 22.0f, 30.0f };
    for (int v = 0; v < kVoices; ++v)
    {
        hInt[v] = (int) get (hIntIds[v]);
        vGainS[v].tgt = (harmOn && on (hOnIds[v])) ? dbToGain (get (hLvlIds[v])) : 0.0f;
        const float p = (get (hPanIds[v]) + 1.0f) * 0.25f * kPi;
        panL[v] = std::cos (p); panR[v] = std::sin (p);
        delayTarget[v] = human * kHumanDelayMs[v] * 0.001f * sr;
    }

    // EQ
    EqSettings eq;
    eq.hpf = get (pid::hpf); eq.lowGain = get (pid::lowGain); eq.mudFreq = get (pid::mudFreq);
    eq.mudGain = get (pid::mudGain); eq.presFreq = get (pid::presFreq); eq.presGain = get (pid::presGain);
    eq.airGain = get (pid::airGain);
    updateEq (eq);

    // Dinamica
    compressor.setParams (get (pid::thresh), get (pid::ratio), get (pid::attack), get (pid::release),
                          get (pid::makeup), get (pid::compMix) * 0.01f);
    deesser.setParams (get (pid::deessFreq), get (pid::deess) * 0.01f);

    // Delay (con sincronizacion al tempo del host)
    double bpm = 120.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm())
                if (*b > 20.0 && *b < 400.0) bpm = *b;
    float delayMs = get (pid::dTime);
    if (on (pid::dSync))
    {
        const int div = std::min (std::max ((int) get (pid::dDiv), 0), vtparams::kNumDivs - 1);
        delayMs = (float) (60000.0 / bpm) * vtparams::kDivBeats[div];
    }
    delay.setParams (delayMs, get (pid::dFb) * 0.01f, get (pid::dTone), on (pid::dPing), get (pid::dDuck) * 0.01f);

    // Reverb
    const float rDecay = get (pid::rDecay);
    reverb.setParams (get (pid::rSize) * 0.01f, rDecay, get (pid::rPre), get (pid::rDamp) * 0.01f, get (pid::rLow));

    float peakIn = 0.0f, peakOut = 0.0f, minGr = 0.0f, minDs = 0.0f;
    const int detuneEvery = (int) (sr * 0.12f);

    // ---------------- Audio ----------------
    for (int i = 0; i < n; ++i)
    {
        const float gi = inS.next();
        const float xl = L[i] * gi;
        const float xr = R != nullptr ? R[i] * gi : xl;
        const float mono = 0.5f * (xl + xr);
        peakIn = std::max (peakIn, std::max (std::fabs (xl), std::fabs (xr)));

        // Deteccion de tono + objetivo de afinacion
        engine.process (mono);
        analyzer.processSample (mono, engine.frequency());
        const float period = engine.periodSamples();
        const float corr = engine.correctionSemis() * tuneS.next();
        const float tuneRatio = std::exp2 (corr * (1.0f / 12.0f));

        // Voz principal afinada (si Autotune esta apagado el ratio es 1 y solo hay latencia)
        const float vl = tuneShift[0].process (xl, period, tuneRatio);
        const float vr = tuneShift[1].process (xr, period, tuneRatio);

        // Armonias: intervalos ajustados a la escala sobre la nota afinada
        if (++detuneCounter >= detuneEvery)
        {
            detuneCounter = 0;
            for (int v = 0; v < kVoices; ++v) vDetuneTarget[v] = randomBipolar (rng) * human * 0.15f; // +-15 cents
        }
        const int tn = engine.targetNote();
        float hl = 0.0f, hr = 0.0f;
        for (int v = 0; v < kVoices; ++v)
        {
            float semis = (float) hInt[v];
            if (tn >= 0) semis = (float) (snapToScale ((float) (tn + hInt[v]), key, scale) - tn);
            vDetune[v] += 0.0003f * (vDetuneTarget[v] - vDetune[v]);
            const float ratio = std::exp2 ((corr + semis + vDetune[v]) * (1.0f / 12.0f));
            float h = harmShift[v].process (mono, period, ratio);
            vDelaySmooth[v] += 0.0005f * (delayTarget[v] - vDelaySmooth[v]);
            h = humanDelay[v].process (h, vDelaySmooth[v]);
            h *= vGainS[v].next();
            hl += h * panL[v];
            hr += h * panR[v];
        }

        float sl = vl + hl, sr2 = vr + hr;

        // EQ
        float el = sl, er = sr2;
        for (int b = 0; b < kEqBands; ++b) { el = eqL[b].process (el); er = eqR[b].process (er); }
        const float eg = eqS.next();
        float yl = sl + (el - sl) * eg, yr = sr2 + (er - sr2) * eg;

        // De-esser y compresor
        deesser.process (yl, yr);
        float cl = yl, cr = yr;
        compressor.process (cl, cr);
        const float cg = compS.next();
        cl = yl + (cl - yl) * cg;
        cr = yr + (cr - yr) * cg;
        minGr = std::min (minGr, compressor.grMeter * cg);
        minDs = std::min (minDs, deesser.reduction);

        // Efectos en "send": la voz seca se mantiene y se suma el eco/reverb
        float dwl, dwr, rwl, rwr;
        delay.process (cl, cr, dwl, dwr);
        const float dm = dMixS.next(), rm = rMixS.next();
        reverb.process (cl + 0.5f * dwl * dm, cr + 0.5f * dwr * dm, rwl, rwr);

        const float go = outS.next();
        const float ol = softLimit ((cl + dwl * dm + rwl * rm) * go);
        const float orr = softLimit ((cr + dwr * dm + rwr * rm) * go);
        peakOut = std::max (peakOut, std::max (std::fabs (ol), std::fabs (orr)));

        if (numOut == 1) L[i] = 0.5f * (ol + orr);
        else { L[i] = ol; if (R != nullptr) R[i] = orr; }
    }

    // ---------------- Medidores ----------------
    meterIn.store (gainToDb (peakIn));
    meterOut.store (gainToDb (peakOut));
    meterGainReduction.store (minGr);
    meterDeEss.store (minDs);
    meterDetectedMidi.store (engine.detectedMidi());
    meterTargetMidi.store ((float) std::max (0, engine.targetNote()));
    meterCorrection.store (engine.correctionSemis());
}

// ---------------------------------------------------------------------------------------------
//  Presets / Asistente / Estado
// ---------------------------------------------------------------------------------------------
int VozTrapAudioProcessor::getNumPrograms() { return (int) vtpresets::all().size(); }

const juce::String VozTrapAudioProcessor::getProgramName (int index)
{
    const auto& p = vtpresets::all();
    if (index < 0 || index >= (int) p.size()) return {};
    return juce::String::fromUTF8 (p[(size_t) index].name);
}

void VozTrapAudioProcessor::setCurrentProgram (int index)
{
    if (index < 0 || index >= getNumPrograms()) return;
    currentProgram = index;
    applyPreset (index);
}

void VozTrapAudioProcessor::applyPreset (int index)
{
    // 1) Todo a valores por defecto (excepto tono y ganancias), 2) aplicar lo que define el preset
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            const juce::String id = rp->getParameterID();
            if (id == pid::key || id == pid::inGain || id == pid::outGain) continue;
            rp->setValueNotifyingHost (rp->getDefaultValue());
        }

    for (const auto& v : vtpresets::all()[(size_t) index].values)
        if (auto* rp = apvts.getParameter (v.id))
            rp->setValueNotifyingHost (rp->convertTo0to1 (v.value));
}

void VozTrapAudioProcessor::assistApply (const AssistResult& r)
{
    if (! r.valid) return;
    auto set = [this] (const char* id, float value)
    {
        if (auto* rp = apvts.getParameter (id)) rp->setValueNotifyingHost (rp->convertTo0to1 (value));
    };
    set (pid::key, (float) r.key);
    set (pid::scale, r.minor ? 2.0f : 1.0f);
    set (pid::compOn, 1.0f); set (pid::eqOn, 1.0f);
    set (pid::thresh, r.thresholdDb); set (pid::ratio, r.ratio); set (pid::makeup, r.makeupDb);
    set (pid::hpf, r.hpfHz); set (pid::lowGain, r.lowGainDb);
    set (pid::mudFreq, r.mudFreq); set (pid::mudGain, r.mudGainDb);
    set (pid::presFreq, r.presFreq); set (pid::presGain, r.presGainDb);
    set (pid::airGain, r.airGainDb); set (pid::deess, r.deEss * 100.0f);
}

void VozTrapAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void VozTrapAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            currentProgram = (int) tree.getProperty ("program", 0);
            apvts.replaceState (tree);
        }
}

juce::AudioProcessorEditor* VozTrapAudioProcessor::createEditor() { return new VozTrapAudioProcessorEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VozTrapAudioProcessor(); }
