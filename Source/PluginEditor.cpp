// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "PluginEditor.h"

using saturn::ui::RackPanel;

Saturn16Editor::Saturn16Editor (Saturn16Processor& p)
    : AudioProcessorEditor (p),
      panel (p.apvts, p.keyboardState, p.presets, p.midiLearn)
{
    panel.onMidiMapChanged = [&p] { p.midiLearn.saveDefault (p.getMidiMapFile()); };
    addAndMakeVisible (panel);

    const double aspect = (double) RackPanel::kWidth / (double) RackPanel::kHeight;
    setResizable (true, true);
    setResizeLimits (RackPanel::kWidth / 2, RackPanel::kHeight / 2,
                     RackPanel::kWidth * 2, RackPanel::kHeight * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio (aspect);

    setSize (1200, juce::roundToInt (1200.0 / aspect));

    // Let the on-screen keyboard take computer-keyboard input straight away.
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<juce::Component> (&panel.getKeyboard())]
    {
        if (safe != nullptr && safe->isShowing())
            safe->grabKeyboardFocus();
    });
}

void Saturn16Editor::resized()
{
    const float scale = (float) getWidth() / (float) RackPanel::kWidth;
    panel.setTransform (juce::AffineTransform::scale (scale));
    panel.setBounds (0, 0, RackPanel::kWidth, RackPanel::kHeight);
}
