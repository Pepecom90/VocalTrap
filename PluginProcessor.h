#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include "Parameters.h"
#include "DSP/Assist.h"
#include "DSP/AutoTune.h"
#include "DSP/Dynamics.h"
#include "DSP/Effects.h"
#include "DSP/EqModel.h"
#include "DSP/PsolaShifter.h"

class VozTrapAudioProcessor : public juce::AudioProcessor
{
public:
    VozTrapAudioProcessor();
    ~VozTrapAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "VozTrap"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // --- Asistente ---
    void assistStart()  { analyzer.start(); }
    void assistStop()   { analyzer.stop(); }
    bool assistRunning() const { return analyzer.isRunning(); }
    vt::AssistResult assistResult() const { return analyzer.compute(); }
    void assistApply (const vt::AssistResult& r);
    float assistSeconds() const { return analyzer.secondsListened(); }
    float assistVoicedSeconds() const { return analyzer.voicedSecondsListened(); }

    double currentSampleRate() const { return sampleRateHz; }
    int latencyInSamples() const { return latency; }

    juce::AudioProcessorValueTreeState apvts;

    // Medidores para la interfaz (escritos desde el hilo de audio)
    std::atomic<float> meterDetectedMidi { 0.0f }, meterTargetMidi { 0.0f }, meterCorrection { 0.0f };
    std::atomic<float> meterGainReduction { 0.0f }, meterDeEss { 0.0f }, meterIn { -100.0f }, meterOut { -100.0f };

private:
    void applyPreset (int index);
    void updateEq (const vt::EqSettings& s);

    struct Smooth
    {
        float cur = 0.0f, tgt = 0.0f, a = 0.002f;
        inline float next() { cur += a * (tgt - cur); return cur; }
    };

    static constexpr int kVoices = 3;

    double sampleRateHz = 48000.0;
    int latency = 0, currentProgram = 0;

    vt::AutoTuneEngine engine;
    vt::PsolaShifter tuneShift[2], harmShift[kVoices];
    vt::FracDelay humanDelay[kVoices];
    float vDetune[kVoices] {}, vDetuneTarget[kVoices] {}, vDelaySmooth[kVoices] {};
    uint32_t rng = 12345u;
    int detuneCounter = 0;

    vt::EqSettings eqSettings, eqApplied;
    vt::Biquad eqL[vt::kEqBands], eqR[vt::kEqBands];

    vt::DeEsser deesser;
    vt::Compressor compressor;
    vt::StereoDelay delay;
    vt::FdnReverb reverb;
    vt::VoiceAnalyzer analyzer;

    Smooth inS, outS, tuneS, eqS, compS, dMixS, rMixS, vGainS[kVoices];

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VozTrapAudioProcessor)
};
