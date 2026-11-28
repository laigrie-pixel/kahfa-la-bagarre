#include "PluginEditor.h"
#include "BinaryData.h"

namespace
{
const juce::Colour rose (0xffee8e96);
const juce::Colour gris (0xffcececc);
const juce::Colour encre (0xff151515);

struct KnobDef { const char* id; float x, y; };
// positions relevées sur la maquette validée (coin haut-gauche du potard 54 x 54)
const KnobDef knobDefs[] = {
    { ids::octSub1, 110.6f, 372.9f }, { ids::octSub2, 179.7f, 372.9f }, { ids::octSec, 248.9f, 372.9f }, { ids::octGrave, 318.1f, 372.9f },
    { ids::fzGain, 413.2f, 372.9f }, { ids::fzCrachat, 482.4f, 372.9f }, { ids::fzTimbre, 551.6f, 372.9f }, { ids::fzVolume, 620.7f, 372.9f },
    { ids::shDose, 715.9f, 372.9f }, { ids::shDeclin, 785.1f, 372.9f }, { ids::shNappe, 854.2f, 372.9f }, { ids::shTimbre, 923.4f, 372.9f },
};

struct ModeDef { const char* id; const char* l; const char* r; juce::Rectangle<float> lb, rb; };
const ModeDef modeDefs[] = {
    { ids::octMode, "MONO", "POLY", { 296.0f, 331.9f, 42.6f, 28.0f }, { 336.7f, 331.9f, 40.0f, 28.0f } },
    { ids::fzMode, "ARC", "CRADE", { 597.2f, 331.9f, 40.0f, 28.0f }, { 635.2f, 331.9f, 44.1f, 28.0f } },
    { ids::shMode, "+12", "+24", { 904.0f, 331.9f, 40.0f, 28.0f }, { 942.0f, 331.9f, 40.0f, 28.0f } },
};

struct FootDef { const char* id; juce::Rectangle<float> led, foot; };
const FootDef footDefs[] = {
    { ids::octOn, { 222.3f, 486.0f, 38.0f, 38.0f }, { 210.3f, 522.0f, 62.0f, 62.0f } },
    { ids::fzOn,  { 525.0f, 486.0f, 38.0f, 38.0f }, { 513.0f, 522.0f, 62.0f, 62.0f } },
    { ids::shOn,  { 827.7f, 486.0f, 38.0f, 38.0f }, { 815.7f, 522.0f, 62.0f, 62.0f } },
};

constexpr float degToRad (float d) { return d * juce::MathConstants<float>::pi / 180.0f; }
} // namespace

// ───────────── Potards ─────────────
void KnobLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                        float startAngle, float endAngle, juce::Slider&)
{
    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const auto c = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    const float scale = (float) w / 54.0f;
    juce::Rectangle<float> needle (c.x - 1.5f * scale, bounds.getY() + 5.0f * scale, 3.0f * scale, 22.0f * scale);
    const auto t = juce::AffineTransform::rotation (angle, c.x, c.y);
    juce::Path p;
    p.addRoundedRectangle (needle, 1.5f * scale);
    p.applyTransform (t);
    g.setColour (rose.withAlpha (0.35f));
    g.strokePath (p, juce::PathStrokeType (3.0f * scale));
    g.setColour (rose);
    g.fillPath (p);
}

juce::Font KnobLookAndFeel::getSliderPopupFont (juce::Slider&)
{
    return anton != nullptr ? juce::Font (juce::FontOptions (anton).withHeight (14.0f)) : juce::Font (juce::FontOptions (14.0f));
}

void KnobLookAndFeel::drawBubble (juce::Graphics& g, juce::BubbleComponent&, const juce::Point<float>&,
                                  const juce::Rectangle<float>& body)
{
    g.setColour (encre.withAlpha (0.92f));
    g.fillRoundedRectangle (body, 3.0f);
    g.setColour (gris);
    g.drawRoundedRectangle (body.reduced (0.5f), 3.0f, 1.0f);
}

// ───────────── Boutons de mode ─────────────
ModeSwitch::ModeSwitch (juce::RangedAudioParameter& param, juce::String left, juce::String right,
                        juce::Rectangle<float> leftBox, juce::Rectangle<float> rightBox, juce::Typeface::Ptr font)
    : attachment (param, [this] (float v) { index = v > 0.5f ? 1 : 0; repaint(); }),
      anton (font)
{
    labels[0] = left; labels[1] = right;
    const auto all = leftBox.getUnion (rightBox);
    boxes[0] = leftBox - all.getPosition();
    boxes[1] = rightBox - all.getPosition();
    setBounds (all.getSmallestIntegerContainer());
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    attachment.sendInitialUpdate();
}

void ModeSwitch::paint (juce::Graphics& g)
{
    const auto font = anton != nullptr ? juce::Font (juce::FontOptions (anton).withHeight (16.0f)) : juce::Font (juce::FontOptions (16.0f));
    g.setFont (font);
    for (int i = 0; i < 2; ++i)
    {
        const auto b = boxes[i];
        if (i == index)
        {
            g.setColour (gris);
            g.fillRect (b);
            g.setColour (encre);
        }
        else
        {
            g.setColour (gris);
            g.drawRect (b, 2.0f);
        }
        g.setColour (i == index ? encre : gris);
        g.drawText (labels[i], b, juce::Justification::centred, false);
    }
    g.setColour (gris);
    for (auto& b : boxes) g.drawRect (b, 2.0f);
}

void ModeSwitch::mouseDown (const juce::MouseEvent& e)
{
    const int clicked = boxes[1].contains (e.position) ? 1 : 0;
    attachment.setValueAsCompleteGesture ((float) clicked);
}

// ───────────── Footswitchs ─────────────
Footswitch::Footswitch (juce::RangedAudioParameter& param)
    : attachment (param, [this] (float v) { on = v > 0.5f; repaint(); if (onChange) onChange(); })
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    attachment.sendInitialUpdate();
}

void Footswitch::paint (juce::Graphics& g)
{
    if (pressed) // petit enfoncement visuel
    {
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.fillEllipse (getLocalBounds().toFloat().reduced (4.0f));
    }
}

void Footswitch::mouseDown (const juce::MouseEvent&) { pressed = true; repaint(); }

void Footswitch::mouseUp (const juce::MouseEvent& e)
{
    pressed = false;
    repaint();
    if (getLocalBounds().contains (e.getPosition()))
        attachment.setValueAsCompleteGesture (on ? 0.0f : 1.0f);
}

// ───────────── Éditeur ─────────────
LaBagarreEditor::LaBagarreEditor (LaBagarreProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    background = juce::ImageCache::getFromMemory (BinaryData::background_jpg, BinaryData::background_jpgSize);
    ledOn = juce::ImageCache::getFromMemory (BinaryData::led_on_png, BinaryData::led_on_pngSize);
    ledOff = juce::ImageCache::getFromMemory (BinaryData::led_off_png, BinaryData::led_off_pngSize);
    anton = juce::Typeface::createSystemTypefaceFor (BinaryData::AntonRegular_ttf, BinaryData::AntonRegular_ttfSize);
    knobLnf.anton = anton;
    knobLnf.setColour (juce::TooltipWindow::textColourId, gris);

    content.setBounds (0, 0, baseW, baseH);
    addAndMakeVisible (content);
    content.addAndMakeVisible (backdrop);
    backdrop.setBounds (0, 0, baseW, baseH);

    for (auto& k : knobDefs)
    {
        auto* s = knobs.add (new juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox));
        s->setLookAndFeel (&knobLnf);
        s->setRotaryParameters (juce::MathConstants<float>::twoPi - degToRad (140.0f),
                                juce::MathConstants<float>::twoPi + degToRad (140.0f), true);
        s->setPopupDisplayEnabled (true, true, &content, 600);
        s->setMouseDragSensitivity (220);
        s->setVelocityBasedMode (false);
        s->setBounds (juce::roundToInt (k.x), juce::roundToInt (k.y), 54, 54);
        s->setMouseCursor (juce::MouseCursor::PointingHandCursor);
        content.addAndMakeVisible (s);
        knobAttachments.add (new juce::AudioProcessorValueTreeState::SliderAttachment (proc.apvts, k.id, *s));
        s->setDoubleClickReturnValue (true, (double) proc.apvts.getParameter (k.id)->getDefaultValue());
        s->textFromValueFunction = [] (double v) { return juce::String (v * 10.0, 1); };
    }

    for (auto& m : modeDefs)
        content.addAndMakeVisible (modes.add (new ModeSwitch (*proc.apvts.getParameter (m.id), m.l, m.r, m.lb, m.rb, anton)));

    for (auto& f : footDefs)
    {
        auto* fs = foots.add (new Footswitch (*proc.apvts.getParameter (f.id)));
        fs->setBounds (f.foot.getSmallestIntegerContainer());
        fs->onChange = [this] { backdrop.repaint(); };
        content.addAndMakeVisible (fs);
    }

    setResizable (true, true);
    setResizeLimits (baseW / 2, baseH / 2, baseW * 2, baseH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) baseW / (double) baseH);
    setSize (baseW, baseH);
}

LaBagarreEditor::~LaBagarreEditor()
{
    for (auto* k : knobs) k->setLookAndFeel (nullptr);
}

void LaBagarreEditor::paint (juce::Graphics& g) { g.fillAll (juce::Colours::black); }

void LaBagarreEditor::resized()
{
    const float s = (float) getWidth() / (float) baseW;
    content.setTransform (juce::AffineTransform::scale (s));
}

void LaBagarreEditor::Backdrop::paint (juce::Graphics& g)
{
    g.drawImage (owner.background, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    for (int i = 0; i < 3; ++i)
    {
        const auto& img = owner.foots[i]->isOn() ? owner.ledOn : owner.ledOff;
        auto r = footDefs[i].led;
        // l'image a des bords estompés : on reproduit la même marge que sur la maquette
        g.drawImage (img, r, juce::RectanglePlacement::stretchToFit);
    }
}
