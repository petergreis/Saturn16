#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

// A page of labelled controls (sliders, combo boxes, toggles) bound to parameters.
class ParameterPage : public juce::Component
{
public:
    ParameterPage (juce::AudioProcessorValueTreeState& state, const juce::StringArray& parameterIds);
    void resized() override;
    int getIdealHeight (int width) const;

private:
    struct Row
    {
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<juce::Component> control;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> buttonAttachment;
    };
    std::vector<std::unique_ptr<Row>> rows;

    static constexpr int kCellWidth = 230;
    static constexpr int kRowHeight = 28;
};

class Saturn16Editor : public juce::AudioProcessorEditor
{
public:
    explicit Saturn16Editor (Saturn16Processor&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    Saturn16Processor& processor;

    juce::TabbedComponent tabs { juce::TabbedButtonBar::TabsAtTop };
    std::array<std::unique_ptr<juce::Viewport>, 3> viewports;
    std::array<std::unique_ptr<ParameterPage>, 3> pages;

    juce::MidiKeyboardComponent keyboard;
    juce::Label hint;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Saturn16Editor)
};
