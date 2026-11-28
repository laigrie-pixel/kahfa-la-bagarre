#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

APVTS::ParameterLayout LaBagarreProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    auto knob = [&p] (const char* id, const char* name, float def)
    {
        p.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 1 }, name, juce::NormalisableRange<float> (0.0f, 1.0f), def,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                [] (float v, int) { return juce::String (v * 10.0f, 1); })));
    };
    auto onoff = [&p] (const char* id, const char* name, bool def)
    { p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def)); };
    auto choice = [&p] (const char* id, const char* name, juce::StringArray opts)
    { p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, opts, 0)); };

    const auto& d = lb::factoryPresets()[0].p;
    onoff (ids::octOn, "Octave ON", d.octOn);
    choice (ids::octMode, "Octave Mode", { "MONO", "POLY" });
    knob (ids::octSub1, "Octave -1 OCT", d.oct.sub1);
    knob (ids::octSub2, "Octave -2 OCT", d.oct.sub2);
    knob (ids::octSec, "Octave SEC", d.oct.sec);
    knob (ids::octGrave, "Octave GRAVE", d.oct.grave);

    onoff (ids::fzOn, "Fuzz ON", d.fuzzOn);
    choice (ids::fzMode, "Fuzz Mode", { "ARC", "CRADE" });
    knob (ids::fzGain, "Fuzz GAIN", d.fuzz.gain);
    knob (ids::fzCrachat, "Fuzz CRACHAT", d.fuzz.crachat);
    knob (ids::fzTimbre, "Fuzz TIMBRE", d.fuzz.timbre);
    knob (ids::fzVolume, "Fuzz VOLUME", d.fuzz.volume);

    onoff (ids::shOn, "Shimmer ON", d.shimOn);
    choice (ids::shMode, "Shimmer Mode", { "+12", "+24" });
    knob (ids::shDose, "Shimmer DOSE", d.shim.dose);
    knob (ids::shDeclin, "Shimmer DECLIN", d.shim.declin);
    knob (ids::shNappe, "Shimmer NAPPE", d.shim.nappe);
    knob (ids::shTimbre, "Shimmer TIMBRE", d.shim.timbre);
    return { p.begin(), p.end() };
}

LaBagarreProcessor::LaBagarreProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Entrée", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Sortie", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "LaBagarre", createLayout())
{
}

bool LaBagarreProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    const bool inOk = in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
    const bool outOk = out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
    return inOk && outOk;
}

void LaBagarreProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    maxBlock = juce::jmax (32, samplesPerBlock);
    monoIn.setSize (1, maxBlock);
    outL.setSize (1, maxBlock);
    outR.setSize (1, maxBlock);
    engine.prepare (sampleRate, maxBlock);
    engine.setParams (readParams());
    engine.reset();
    setLatencySamples (engine.getLatencySamples());
}

lb::EngineParams LaBagarreProcessor::readParams() const
{
    auto v = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    lb::EngineParams e;
    e.octOn = v (ids::octOn) > 0.5f;
    e.oct = { v (ids::octMode) > 0.5f, v (ids::octSub1), v (ids::octSub2), v (ids::octSec), v (ids::octGrave) };
    e.fuzzOn = v (ids::fzOn) > 0.5f;
    e.fuzz = { v (ids::fzMode) > 0.5f, v (ids::fzGain), v (ids::fzCrachat), v (ids::fzTimbre), v (ids::fzVolume) };
    e.shimOn = v (ids::shOn) > 0.5f;
    e.shim = { v (ids::shMode) > 0.5f, v (ids::shDose), v (ids::shDeclin), v (ids::shNappe), v (ids::shTimbre) };
    return e;
}

void LaBagarreProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    const int total = buffer.getNumSamples();

    engine.setParams (readParams());

    for (int start = 0; start < total; start += maxBlock)
    {
        const int n = juce::jmin (maxBlock, total - start);
        float* m = monoIn.getWritePointer (0);
        if (numIn >= 2)
        {
            const float* a = buffer.getReadPointer (0, start);
            const float* b = buffer.getReadPointer (1, start);
            for (int i = 0; i < n; ++i) m[i] = 0.5f * (a[i] + b[i]);
        }
        else if (numIn == 1)
        {
            juce::FloatVectorOperations::copy (m, buffer.getReadPointer (0, start), n);
        }
        else
        {
            juce::FloatVectorOperations::clear (m, n);
        }

        engine.process (m, outL.getWritePointer (0), outR.getWritePointer (0), n);

        if (numOut >= 2)
        {
            buffer.copyFrom (0, start, outL, 0, 0, n);
            buffer.copyFrom (1, start, outR, 0, 0, n);
        }
        else if (numOut == 1)
        {
            float* o = buffer.getWritePointer (0, start);
            const float* l = outL.getReadPointer (0);
            const float* r = outR.getReadPointer (0);
            for (int i = 0; i < n; ++i) o[i] = 0.5f * (l[i] + r[i]);
        }
    }
    for (int ch = 2; ch < numOut; ++ch) buffer.clear (ch, 0, total);
}

int LaBagarreProcessor::getNumPrograms() { return (int) lb::factoryPresets().size(); }

const juce::String LaBagarreProcessor::getProgramName (int index)
{
    if (juce::isPositiveAndBelow (index, getNumPrograms()))
        return lb::factoryPresets()[(size_t) index].name;
    return {};
}

void LaBagarreProcessor::applyPreset (const lb::EngineParams& e)
{
    auto set = [this] (const char* id, float value)
    {
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (value));
    };
    set (ids::octOn, e.octOn ? 1.0f : 0.0f);
    set (ids::octMode, e.oct.poly ? 1.0f : 0.0f);
    set (ids::octSub1, e.oct.sub1); set (ids::octSub2, e.oct.sub2);
    set (ids::octSec, e.oct.sec);   set (ids::octGrave, e.oct.grave);
    set (ids::fzOn, e.fuzzOn ? 1.0f : 0.0f);
    set (ids::fzMode, e.fuzz.crade ? 1.0f : 0.0f);
    set (ids::fzGain, e.fuzz.gain);  set (ids::fzCrachat, e.fuzz.crachat);
    set (ids::fzTimbre, e.fuzz.timbre); set (ids::fzVolume, e.fuzz.volume);
    set (ids::shOn, e.shimOn ? 1.0f : 0.0f);
    set (ids::shMode, e.shim.plus24 ? 1.0f : 0.0f);
    set (ids::shDose, e.shim.dose); set (ids::shDeclin, e.shim.declin);
    set (ids::shNappe, e.shim.nappe); set (ids::shTimbre, e.shim.timbre);
}

void LaBagarreProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPrograms())) return;
    currentProgram = index;
    applyPreset (lb::factoryPresets()[(size_t) index].p);
}

void LaBagarreProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void LaBagarreProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            currentProgram = (int) tree.getProperty ("program", 0);
            apvts.replaceState (tree);
        }
}

juce::AudioProcessorEditor* LaBagarreProcessor::createEditor() { return new LaBagarreEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new LaBagarreProcessor(); }
