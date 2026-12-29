// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "ui/RackPanel.h"

// Hosts the rack panel and scales it to the window, keeping its proportions.
class Saturn16Editor : public juce::AudioProcessorEditor
{
public:
    explicit Saturn16Editor (Saturn16Processor&);
    void resized() override;

private:
    saturn::ui::RackPanel panel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Saturn16Editor)
};
