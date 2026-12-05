#pragma once
#include "PluginProcessor.h"
#include <memory>
#include <vector>

namespace spui
{
const juce::Colour kBg (0xff17191c), kPanel (0xff23262b), kEdge (0xff3a3e45), kText (0xffd9d3c7), kDim (0xff8d8a82), kAccent (0xffff8a1f), kLcd (0xff9cff6a), kLcdBg (0xff0b1a0a);

inline juce::Font F (float h, bool bold = false) { return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain)); }

struct Look : juce::LookAndFeel_V4
{
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override
    {
        const auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.f);
        const float d = juce::jmin (b.getWidth(), b.getHeight()), r = d * 0.5f, cx = b.getCentreX(), cy = b.getCentreY();
        const int steps = juce::jmax (2, (int) std::lround (s.getMaximum() - s.getMinimum()) + 1);
        const int cur = (int) std::lround (s.getValue() - s.getMinimum()), def = (int) std::lround (s.getDoubleClickReturnValue() - s.getMinimum());
        // notches: one tick per position, the current one lit, the default one marked with a dot
        for (int i = 0; i < steps; ++i)
        {
            const float a = a0 + (a1 - a0) * (float) i / (float) (steps - 1), ca = std::cos (a - juce::MathConstants<float>::halfPi), sa = std::sin (a - juce::MathConstants<float>::halfPi);
            const bool on = i == cur, isDef = i == def;
            const float r0 = r * 0.80f, r1 = r * (on ? 1.02f : 0.92f);
            g.setColour (on ? kAccent : (i < cur ? kText.withAlpha (0.55f) : kDim.withAlpha (0.45f)));
            g.drawLine (cx + ca * r0, cy + sa * r0, cx + ca * r1, cy + sa * r1, on ? 3.0f : (isDef ? 2.2f : 1.4f));
            if (isDef) { g.setColour (kAccent.withAlpha (0.9f)); g.fillEllipse (cx + ca * r * 1.12f - 2.2f, cy + sa * r * 1.12f - 2.2f, 4.4f, 4.4f); }
        }
        const float kr = r * 0.66f;
        g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillEllipse (cx - kr + 1.5f, cy - kr + 3.f, kr * 2.f, kr * 2.f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5b5f66), cx - kr * 0.5f, cy - kr * 0.7f, juce::Colour (0xff2a2d32), cx + kr * 0.6f, cy + kr, false));
        g.fillEllipse (cx - kr, cy - kr, kr * 2.f, kr * 2.f);
        g.setColour (juce::Colours::black.withAlpha (0.6f)); g.drawEllipse (cx - kr, cy - kr, kr * 2.f, kr * 2.f, 1.2f);
        const float a = a0 + pos * (a1 - a0) - juce::MathConstants<float>::halfPi;
        g.setColour (kAccent); g.drawLine (cx + std::cos (a) * kr * 0.25f, cy + std::sin (a) * kr * 0.25f, cx + std::cos (a) * kr * 0.9f, cy + std::sin (a) * kr * 0.9f, 3.2f);
    }
    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (1.f); const bool on = b.getToggleState();
        g.setColour (on ? kAccent.withAlpha (b.getRadioGroupId() ? 0.95f : 0.18f) : kPanel.brighter (over ? 0.12f : 0.f)); g.fillRoundedRectangle (r, 5.f);
        g.setColour (on ? kAccent : kEdge); g.drawRoundedRectangle (r, 5.f, 1.2f);
        if (down) { g.setColour (juce::Colours::white.withAlpha (0.08f)); g.fillRoundedRectangle (r, 5.f); }
    }
    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        auto r = b.getLocalBounds().toFloat(); const bool on = b.getToggleState(), radio = b.getRadioGroupId() != 0;
        g.setFont (F (juce::jmin (15.f, r.getHeight() * 0.46f), true));
        if (radio) { g.setColour (on ? juce::Colours::black : kText); g.drawText (b.getButtonText(), r.toNearestInt(), juce::Justification::centred); return; }
        const float d = r.getHeight() * 0.28f;
        g.setColour (on ? kAccent : juce::Colour (0xff4a3220)); g.fillEllipse (r.getX() + 10.f, r.getCentreY() - d * 0.5f, d, d);
        g.setColour (on ? kText : kDim); g.drawText (b.getButtonText(), r.withTrimmedLeft (10.f + d + 6.f).toNearestInt(), juce::Justification::centredLeft);
    }
};

class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& a, const juce::String& id, const juce::String& label) : apvts (a), name (label), param (a.getParameter (id))
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        s.setRotaryParameters (juce::degreesToRadians (225.f), juce::degreesToRadians (495.f), true);
        s.setMouseDragSensitivity (110);
        s.setScrollWheelEnabled (true);
        s.setPopupMenuEnabled (false);
        addAndMakeVisible (s);
        att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (a, id, s);
        s.onValueChange = [this] { repaint(); };
    }
    void resized() override { s.setBounds (getLocalBounds().withTrimmedTop ((int) (getHeight() * 0.17f)).withTrimmedBottom ((int) (getHeight() * 0.20f))); }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat(); const float u = r.getHeight() / 160.f;
        g.setColour (kText); g.setFont (F (14.f * u, true));
        g.drawText (name, getLocalBounds().removeFromTop ((int) (r.getHeight() * 0.16f)), juce::Justification::centred);
        auto lcd = getLocalBounds().removeFromBottom ((int) (r.getHeight() * 0.18f)).reduced ((int) (r.getWidth() * 0.12f), (int) (r.getHeight() * 0.02f)).toFloat();
        g.setColour (kLcdBg); g.fillRoundedRectangle (lcd, 3.f); g.setColour (kEdge); g.drawRoundedRectangle (lcd, 3.f, 1.f);
        g.setColour (kLcd); g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 13.f * u, juce::Font::bold)));
        g.drawText (param != nullptr ? param->getCurrentValueAsText() : juce::String(), lcd.toNearestInt(), juce::Justification::centred);
    }
private:
    juce::AudioProcessorValueTreeState& apvts; juce::String name; juce::RangedAudioParameter* param; juce::Slider s;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

class Meter : public juce::Component
{
public:
    Meter (std::atomic<float>& v, const juce::String& n) : val (v), name (n) {}
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat(); auto lab = r.removeFromBottom (r.getHeight() * 0.1f);
        g.setColour (kText); g.setFont (F (juce::jmax (9.f, lab.getHeight() * 0.9f), true)); g.drawText (name, lab.toNearestInt(), juce::Justification::centred);
        g.setColour (kLcdBg); g.fillRoundedRectangle (r, 3.f);
        const float db = juce::Decibels::gainToDecibels (val.load(), -60.f), f = juce::jlimit (0.f, 1.f, (db + 48.f) / 48.f);
        const auto bar = r.reduced (3.f); const float hh = bar.getHeight() * f;
        g.setColour (db > -1.f ? juce::Colours::red : db > -10.f ? kAccent : kLcd); g.fillRect (bar.getX(), bar.getBottom() - hh, bar.getWidth(), hh);
        g.setColour (kEdge); g.drawRoundedRectangle (r, 3.f, 1.f);
    }
private:
    std::atomic<float>& val; juce::String name;
};
}

class SPMasterEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SPMasterEditor (SPMasterProcessor&);
    ~SPMasterEditor() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    SPMasterProcessor& proc;
    spui::Look look;
    std::vector<std::unique_ptr<spui::Knob>> knobs;
    std::vector<std::unique_ptr<juce::TextButton>> machineBtns, toggles;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> toggleAtt;
    std::unique_ptr<spui::Meter> mIn, mOut;
    juce::ComponentBoundsConstrainer limits;
    int lastMachine = -1;
};
