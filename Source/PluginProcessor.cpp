#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    using Pair = std::pair<const char*, float>;
    struct Preset { const char* name; std::vector<Pair> values; };

    // Values are plain (un-normalised) parameter values; anything not listed uses the default.
    const std::vector<Preset>& presets()
    {
        static const std::vector<Preset> p = {
            { "Init", {} },
            { "Sub Thump",   { {"mix",.75f},{"subMix",.8f},{"cutoff",.30f},{"resonance",.15f},{"envAmt",.5f},{"shape",1},{"drive",.1f},{"attack",3},{"release",250} } },
            { "Saw Pluck",   { {"mix",.8f},{"subMix",.25f},{"cutoff",.25f},{"resonance",.45f},{"envAmt",.9f},{"shape",0},{"attack",2},{"release",120},{"glide",0} } },
            { "Wobble",      { {"mix",.85f},{"subMix",.5f},{"cutoff",.40f},{"resonance",.5f},{"envAmt",.2f},{"mod",.8f},{"lfoRate",3.5f},{"lfoShape",1},{"lfoTarget",0},{"shape",0},{"release",400} } },
            { "Gated Fuzz",  { {"mix",.85f},{"subMix",.3f},{"cutoff",.55f},{"resonance",.2f},{"envAmt",.3f},{"shape",1},{"distType",3},{"drive",.6f},{"release",150} } },
            { "Fold Lead",   { {"mix",.9f},{"subMix",.1f},{"cutoff",.70f},{"resonance",.25f},{"envAmt",.2f},{"shape",2},{"octave",2},{"voice",1},{"distType",2},{"drive",.5f},{"glide",.35f} } },
            { "Squelch",     { {"mix",.85f},{"subMix",.3f},{"cutoff",.30f},{"resonance",.75f},{"envAmt",.8f},{"filterType",1},{"shape",0},{"release",180} } },
            { "Pad Drone",   { {"mix",.9f},{"subMix",.4f},{"cutoff",.5f},{"resonance",.2f},{"envAmt",.1f},{"voice",1},{"shape",0},{"attack",120},{"release",900},{"glide",.5f},{"mod",.3f},{"lfoRate",.4f},{"lfoTarget",3} } },
        };
        return p;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout TrackSynthProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto f = [&] (const char* id, const char* name, float lo, float hi, float def, float centre = -1.0f)
    {
        NormalisableRange<float> r (lo, hi);
        if (centre > 0.0f) r.setSkewForCentre (centre);
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def));
    };
    auto c = [&] (const char* id, const char* name, StringArray items, int def)
    {
        p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def));
    };

    f ("mix", "Mix", 0.f, 1.f, 0.6f);
    f ("subMix", "Sub Mix", 0.f, 1.f, 0.3f);
    f ("cutoff", "Cutoff", 0.f, 1.f, 0.45f);
    f ("resonance", "Resonance", 0.f, 1.f, 0.3f);
    f ("envAmt", "Envelope", -1.f, 1.f, 0.4f);
    f ("mod", "Mod", 0.f, 1.f, 0.f);
    f ("sens", "Sensitivity", 0.f, 1.f, 0.5f);
    f ("glide", "Glide", 0.f, 1.f, 0.1f);
    f ("pulseWidth", "Pulse Width", 0.05f, 0.95f, 0.5f);
    f ("drive", "Drive", 0.f, 1.f, 0.2f);
    f ("lfoRate", "LFO Rate", 0.05f, 20.f, 2.f, 2.0f);
    f ("attack", "Attack", 1.f, 500.f, 5.f, 30.0f);
    f ("release", "Release", 10.f, 2000.f, 200.f, 250.0f);
    f ("level", "Level", -24.f, 12.f, 0.f);

    c ("shape", "Shape", { "Saw", "Square", "Triangle" }, 0);
    c ("octave", "Octave", { "-1 Oct", "0", "+1 Oct" }, 1);
    c ("filterType", "Filter", { "Lowpass", "Bandpass", "Highpass", "Notch" }, 0);
    c ("distType", "Distortion", { "Off", "Soft Clip", "Foldback", "Gated Fuzz" }, 0);
    c ("lfoShape", "LFO Shape", { "Sine", "Triangle", "Sample&Hold" }, 0);
    c ("lfoTarget", "LFO Target", { "Cutoff", "Pitch", "Amp", "PWM" }, 0);
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "voice", 1 }, "Voice", false));

    return { p.begin(), p.end() };
}

TrackSynthProcessor::TrackSynthProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
}

void TrackSynthProcessor::prepareToPlay (double sampleRate, int)
{
    engine.setParams (readParams());
    engine.prepare (sampleRate);
}

bool TrackSynthProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo())
           && out == l.getMainInputChannelSet();
}

SynthParams TrackSynthProcessor::readParams() const
{
    auto v = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    SynthParams s;
    s.mix = v ("mix"); s.subMix = v ("subMix"); s.cutoff = v ("cutoff"); s.resonance = v ("resonance");
    s.envAmt = v ("envAmt"); s.mod = v ("mod"); s.sens = v ("sens"); s.glide = v ("glide");
    s.pulseWidth = v ("pulseWidth"); s.drive = v ("drive"); s.lfoRate = v ("lfoRate");
    s.attackMs = v ("attack"); s.releaseMs = v ("release"); s.levelDb = v ("level");
    s.shape = (int) v ("shape"); s.octave = (int) v ("octave") - 1; s.filterType = (int) v ("filterType");
    s.distType = (int) v ("distType"); s.lfoShape = (int) v ("lfoShape"); s.lfoTarget = (int) v ("lfoTarget");
    s.voice = v ("voice") > 0.5f;
    return s;
}

void TrackSynthProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numCh = buffer.getNumChannels();
    if (numCh < 1) return;

    engine.setParams (readParams());

    float* l = buffer.getWritePointer (0);
    float* r = numCh > 1 ? buffer.getWritePointer (1) : nullptr;

    for (int i = 0; i < n; ++i)
    {
        const float inL = l[i];
        const float inR = r != nullptr ? r[i] : inL;
        float dryGain = 1.0f;
        const float wet = engine.process (0.5f * (inL + inR), dryGain);
        l[i] = inL * dryGain + wet;
        if (r != nullptr) r[i] = inR * dryGain + wet;
    }
}

juce::AudioProcessorEditor* TrackSynthProcessor::createEditor() { return new TrackSynthEditor (*this); }

int TrackSynthProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String TrackSynthProcessor::getProgramName (int i)
{
    return juce::isPositiveAndBelow (i, getNumPrograms()) ? presets()[(size_t) i].name : "";
}

void TrackSynthProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPrograms())) return;
    currentProgram = index;

    // reset everything to defaults, then apply the preset's values
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
            rp->setValueNotifyingHost (rp->getDefaultValue());

    for (auto& pr : presets()[(size_t) index].values)
        if (auto* rp = apvts.getParameter (pr.first))
            rp->setValueNotifyingHost (rp->convertTo0to1 (pr.second));
}

void TrackSynthProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void TrackSynthProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TrackSynthProcessor(); }
