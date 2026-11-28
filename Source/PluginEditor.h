#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

// Dessine seulement l'indicateur rose : le potard lui-même est dans l'image de fond.
class KnobLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    juce::Font getSliderPopupFont (juce::Slider&) override;
    void drawBubble (juce::Graphics&, juce::BubbleComponent&, const juce::Point<float>& tip,
                     const juce::Rectangle<float>& body) override;
    juce::Typeface::Ptr anton;
};

// Paire de boutons de mode (MONO/POLY, ARC/CRADE, +12/+24).
class ModeSwitch : public juce::Component
{
public:
    ModeSwitch (juce::RangedAudioParameter& param, juce::String left, juce::String right,
                juce::Rectangle<float> leftBox, juce::Rectangle<float> rightBox, juce::Typeface::Ptr font);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    juce::ParameterAttachment attachment;
    juce::String labels[2];
    juce::Rectangle<float> boxes[2];
    juce::Typeface::Ptr anton;
    int index = 0;
};

// Footswitch : zone cliquable qui allume / éteint un bloc.
class Footswitch : public juce::Component
{
public:
    Footswitch (juce::RangedAudioParameter& param);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool isOn() const { return on; }
    std::function<void()> onChange;

private:
    juce::ParameterAttachment attachment;
    bool on = true, pressed = false;
};

class LaBagarreEditor : public juce::AudioProcessorEditor
{
public:
    explicit LaBagarreEditor (LaBagarreProcessor&);
    ~LaBagarreEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int baseW = 1088, baseH = 664;

private:
    LaBagarreProcessor& proc;
    KnobLookAndFeel knobLnf;
    juce::Image background, ledOn, ledOff;
    juce::Typeface::Ptr anton;

    juce::Component content; // tout est placé dans ce repère 1088 x 664, puis mis à l'échelle
    juce::OwnedArray<juce::Slider> knobs;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> knobAttachments;
    juce::OwnedArray<ModeSwitch> modes;
    juce::OwnedArray<Footswitch> foots;

    struct Backdrop : juce::Component
    {
        LaBagarreEditor& owner;
        explicit Backdrop (LaBagarreEditor& o) : owner (o) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override;
    } backdrop { *this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LaBagarreEditor)
};
