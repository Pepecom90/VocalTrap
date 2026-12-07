#pragma once
#include "Gui.h"

class VozTrapAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VozTrapAudioProcessorEditor (VozTrapAudioProcessor&);
    ~VozTrapAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class TunePanel; class HarmonyPanel; class EqPanel; class CompPanel; class DelayPanel; class ReverbPanel; class AssistPanel;

    void timerCallback() override;

    VozTrapAudioProcessor& proc;
    gui::VozLookAndFeel laf;

    juce::ComboBox presetBox;
    juce::Slider inSlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight },
                 outSlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    juce::Label inLabel, outLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> inAtt, outAtt;
    std::unique_ptr<gui::LevelMeter> inMeter, outMeter;
    juce::Label latencyLabel;

    std::unique_ptr<TunePanel> tune;
    std::unique_ptr<HarmonyPanel> harmony;
    std::unique_ptr<AssistPanel> assist;
    std::unique_ptr<EqPanel> eq;
    std::unique_ptr<CompPanel> comp;
    std::unique_ptr<DelayPanel> delay;
    std::unique_ptr<ReverbPanel> reverb;

    int lastProgram = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VozTrapAudioProcessorEditor)
};
