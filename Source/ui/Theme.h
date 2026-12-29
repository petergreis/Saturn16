// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
// Saturn 16 - panel theme: dark charcoal faceplate with warm accents.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace saturn::ui
{

namespace Colours
{
    inline const juce::Colour faceTop    { 0xff2e2e31 };
    inline const juce::Colour faceBottom { 0xff1f1f22 };
    inline const juce::Colour ear        { 0xff19191b };
    inline const juce::Colour rule       { 0xff434347 };
    inline const juce::Colour slot       { 0xff0e0e0f };
    inline const juce::Colour legend     { 0xffe9dcc3 }; // cream panel lettering
    inline const juce::Colour legendDim  { 0xff9c9384 };
    inline const juce::Colour amber      { 0xfff0a035 };
    inline const juce::Colour orange     { 0xffe06a2c };
    inline const juce::Colour brick      { 0xffc4452f };
    inline const juce::Colour ochre      { 0xffd8b13c };
    inline const juce::Colour ledOff     { 0xff3c2418 };
    inline const juce::Colour display    { 0xff120b06 };
}

inline juce::Font legendFont (float height, bool bold = true)
{
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain))
               .withExtraKerningFactor (0.08f);
}

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel()
    {
        setColour (juce::ResizableWindow::backgroundColourId, Colours::faceBottom);
        setColour (juce::Label::textColourId, Colours::legend);
        setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, Colours::amber.withAlpha (0.75f));
        setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, Colours::amber.withAlpha (0.25f));
        setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xffece6da));
        setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff1a1a1c));
        setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colour (0xff6b665e));
        setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::black.withAlpha (0.4f));
        setColour (juce::MidiKeyboardComponent::upDownButtonBackgroundColourId, Colours::faceTop);
        setColour (juce::MidiKeyboardComponent::upDownButtonArrowColourId, Colours::legend);
    }

    // Vertical fader: dark slot, tick marks, square cap with a cream index line.
    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float, float, juce::Slider::SliderStyle,
                           juce::Slider& slider) override
    {
        const auto accent = slider.findColour (juce::Slider::thumbColourId);
        const float cx = (float) x + (float) width * 0.5f;
        const float capH = 16.0f, capW = juce::jmin (22.0f, (float) width - 4.0f);

        // Ticks
        g.setColour (Colours::legendDim.withAlpha (0.6f));
        for (int i = 0; i <= 10; ++i)
        {
            const float ty = (float) y + capH * 0.5f + ((float) height - capH) * (float) i / 10.0f;
            const float len = (i % 5 == 0) ? 6.0f : 3.5f;
            g.drawLine (cx - capW * 0.5f - 2.0f - len, ty, cx - capW * 0.5f - 2.0f, ty, 1.0f);
        }

        // Slot
        g.setColour (Colours::slot);
        g.fillRoundedRectangle (cx - 2.5f, (float) y + 4.0f, 5.0f, (float) height - 8.0f, 2.0f);

        // Cap
        juce::Rectangle<float> cap (cx - capW * 0.5f, sliderPos - capH * 0.5f, capW, capH);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (cap.translated (0.0f, 2.0f), 2.5f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3a3e), cap.getX(), cap.getY(),
                                                 juce::Colour (0xff242427), cap.getX(), cap.getBottom(), false));
        g.fillRoundedRectangle (cap, 2.5f);
        g.setColour (accent);
        g.fillRect (cap.getX() + 2.0f, cap.getCentreY() - 1.5f, cap.getWidth() - 4.0f, 3.0f);
    }

    // Small knob for the global controls.
    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float pos,
                           float startAngle, float endAngle, juce::Slider& slider) override
    {
        const auto accent = slider.findColour (juce::Slider::thumbColourId);
        auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (4.0f);
        const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto centre = bounds.getCentre();

        juce::Path arc;
        arc.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, endAngle, true);
        g.setColour (Colours::slot);
        g.strokePath (arc, juce::PathStrokeType (2.5f));

        juce::Path value;
        value.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle,
                             startAngle + pos * (endAngle - startAngle), true);
        g.setColour (accent);
        g.strokePath (value, juce::PathStrokeType (2.5f));

        const float knobR = radius * 0.72f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff404044), centre.x, centre.y - knobR,
                                                 juce::Colour (0xff1c1c1e), centre.x, centre.y + knobR, false));
        g.fillEllipse (centre.x - knobR, centre.y - knobR, knobR * 2.0f, knobR * 2.0f);

        const float angle = startAngle + pos * (endAngle - startAngle);
        juce::Point<float> tip (centre.x + std::sin (angle) * knobR * 0.85f, centre.y - std::cos (angle) * knobR * 0.85f);
        g.setColour (Colours::legend);
        g.drawLine ({ centre, tip }, 2.0f);
    }
};

} // namespace saturn::ui
