#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Presets.h"

namespace ids
{
    // OCTAVE
    inline constexpr const char* octOn = "oct_on";
    inline constexpr const char* octMode = "oct_mode";
    inline constexpr const char* octSub1 = "oct_sub1";
    inline constexpr const char* octSub2 = "oct_sub2";
    inline constexpr const char* octSec = "oct_sec";
    inline constexpr const char* octGrave = "oct_grave";
    // FUZZ
    inline constexpr const char* fzOn = "fz_on";
    inline constexpr const char* fzMode = "fz_mode";
    inline constexpr const char* fzGain = "fz_gain";
    inline constexpr const char* fzCrachat = "fz_crachat";
    inline constexpr const char* fzTimbre = "fz_timbre";
    inline constexpr const char* fzVolume = "fz_volume";
    // SHIMMER
    inline constexpr const char* shOn = "sh_on";
    inline constexpr const char* shMode = "sh_mode";
    inline constexpr const char* shDose = "sh_dose";
    inline constexpr const char* shDeclin = "sh_declin";
    inline constexpr const char* shNappe = "sh_nappe";
    inline constexpr const char* shTimbre = "sh_timbre";
}

class LaBagarreProcessor : public juce::AudioProcessor
{
public:
    LaBagarreProcessor();
    ~LaBagarreProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "La Bagarre"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 15.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    lb::EngineParams readParams() const;
    void applyPreset (const lb::EngineParams& p);

    lb::Engine engine;
    juce::AudioBuffer<float> monoIn, outL, outR;
    int maxBlock = 512;
    int currentProgram = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LaBagarreProcessor)
};
