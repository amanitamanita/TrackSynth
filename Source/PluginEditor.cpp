#include "PluginEditor.h"

namespace { const juce::Colour bg (0xff15171c), panel (0xff1f232b), accent (0xffff9f1c), text (0xffe8e8e8); }

TrackSynthEditor::TrackSynthEditor (TrackSynthProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    // Row 1 (bass-synth style): main controls
    addKnob ("mix", "Mix");       addKnob ("subMix", "Sub Mix"); addKnob ("cutoff", "Cutoff");
    addKnob ("resonance", "Reso"); addKnob ("envAmt", "Envelope"); addKnob ("mod", "Mod");
    addKnob ("level", "Level");
    // Row 2 (tracking / modular-style): voice + distortion + LFO + envelope
    addKnob ("sens", "Sensitivity"); addKnob ("glide", "Glide"); addKnob ("pulseWidth", "Pulse W");
    addKnob ("drive", "Drive");   addKnob ("lfoRate", "LFO Rate"); addKnob ("attack", "Attack");
    addKnob ("release", "Release");
    // Row 3: selectors
    addCombo ("shape", "Shape");  addCombo ("octave", "Octave"); addCombo ("filterType", "Filter");
    addCombo ("distType", "Distortion"); addCombo ("lfoShape", "LFO Shape"); addCombo ("lfoTarget", "LFO Target");

    addAndMakeVisible (voiceButton);
    voiceButton.setColour (juce::ToggleButton::textColourId, text);
    voiceButton.setColour (juce::ToggleButton::tickColourId, accent);
    voiceAttach = std::make_unique<BA> (proc.apvts, "voice", voiceButton);

    addAndMakeVisible (presetBox);
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.onChange = [this] { proc.setCurrentProgram (presetBox.getSelectedId() - 1); };
    addAndMakeVisible (presetLabel);
    presetLabel.setText ("Preset", juce::dontSendNotification);
    presetLabel.setColour (juce::Label::textColourId, text);

    setSize (760, 520);
}

void TrackSynthEditor::addKnob (const char* id, const char* name)
{
    auto k = std::make_unique<Knob>();
    k->s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k->s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
    k->s.setColour (juce::Slider::rotarySliderFillColourId, accent);
    k->s.setColour (juce::Slider::thumbColourId, accent);
    k->s.setColour (juce::Slider::textBoxTextColourId, text);
    k->s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k->l.setText (name, juce::dontSendNotification);
    k->l.setJustificationType (juce::Justification::centred);
    k->l.setColour (juce::Label::textColourId, text);
    addAndMakeVisible (k->s); addAndMakeVisible (k->l);
    k->a = std::make_unique<SA> (proc.apvts, id, k->s);
    knobs.push_back (std::move (k));
}

void TrackSynthEditor::addCombo (const char* id, const char* name)
{
    auto c = std::make_unique<Combo>();
    if (auto* cp = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
        c->c.addItemList (cp->choices, 1);
    c->l.setText (name, juce::dontSendNotification);
    c->l.setJustificationType (juce::Justification::centred);
    c->l.setColour (juce::Label::textColourId, text);
    addAndMakeVisible (c->c); addAndMakeVisible (c->l);
    c->a = std::make_unique<CA> (proc.apvts, id, c->c);
    combos.push_back (std::move (c));
}

void TrackSynthEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    g.setColour (panel);
    g.fillRoundedRectangle (10.0f, 50.0f, (float) getWidth() - 20.0f, 150.0f, 8.0f);
    g.fillRoundedRectangle (10.0f, 210.0f, (float) getWidth() - 20.0f, 150.0f, 8.0f);
    g.fillRoundedRectangle (10.0f, 370.0f, (float) getWidth() - 20.0f, 140.0f, 8.0f);
    g.setColour (accent);
    g.setFont (juce::Font (juce::FontOptions (26.0f, juce::Font::bold)));
    g.drawText ("TRACKSYNTH", 16, 8, 300, 34, juce::Justification::centredLeft);
    g.setColour (text.withAlpha (0.6f));
    g.setFont (juce::Font (juce::FontOptions (12.0f)));
    g.drawText ("monophonic bass / guitar tracking synth - play one note at a time", 220, 8, 520, 34, juce::Justification::centredRight);
}

void TrackSynthEditor::resized()
{
    presetBox.setBounds (getWidth() - 220, 14, 200, 26);
    presetLabel.setBounds (getWidth() - 280, 14, 56, 26);

    const int colW = (getWidth() - 20) / 7;
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        const int row = (int) i / 7, col = (int) i % 7;
        const int x = 10 + col * colW, y = 54 + row * 160;
        knobs[i]->l.setBounds (x, y, colW, 18);
        knobs[i]->s.setBounds (x + 6, y + 18, colW - 12, 128);
    }
    for (size_t i = 0; i < combos.size(); ++i)
    {
        const int col = (int) i % 6, row = (int) i / 6;
        const int cw = (getWidth() - 20) / 7;
        const int x = 10 + col * cw, y = 380 + row * 60;
        combos[i]->l.setBounds (x, y, cw, 18);
        combos[i]->c.setBounds (x + 8, y + 22, cw - 16, 26);
    }
    voiceButton.setBounds (10 + 6 * colW + 20, 410, colW - 20, 30);
}
