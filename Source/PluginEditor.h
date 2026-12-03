#pragma once
#include "PluginProcessor.h"

class TrackSynthEditor : public juce::AudioProcessorEditor
{
public:
    explicit TrackSynthEditor (TrackSynthProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Knob { juce::Slider s; juce::Label l; std::unique_ptr<SA> a; };
    struct Combo { juce::ComboBox c; juce::Label l; std::unique_ptr<CA> a; };

    void addKnob (const char* id, const char* text);
    void addCombo (const char* id, const char* text);

    TrackSynthProcessor& proc;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<Combo>> combos;
    juce::ToggleButton voiceButton { "Voice" };
    std::unique_ptr<BA> voiceAttach;
    juce::ComboBox presetBox;
    juce::Label presetLabel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TrackSynthEditor)
};
