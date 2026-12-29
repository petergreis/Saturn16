// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
// Saturn 16 - the rack-mount front panel.
// The panel is drawn at a fixed logical size (kWidth x kHeight) and scaled by the editor.
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "Theme.h"
#include "../PresetManager.h"
#include "../MidiLearn.h"

namespace saturn::ui
{

class PatchBrowser;

//==============================================================================
// A clickable legend with an LED, used for selector positions and on/off switches.
class LedButton : public juce::Button
{
public:
    explicit LedButton (const juce::String& buttonText) : juce::Button (buttonText) {}
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
    bool lit = false;
};

// A vertical (or horizontal) group of LED positions bound to a choice parameter.
class ChoiceGroup : public juce::Component
{
public:
    ChoiceGroup (const juce::StringArray& labels, bool horizontal = false);
    void attach (juce::RangedAudioParameter* param, std::function<void (const juce::String&)> onUserChange);
    void resized() override;

private:
    juce::OwnedArray<LedButton> buttons;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    bool horizontal;
};

// A single on/off LED switch bound to a bool parameter.
class ToggleSwitch : public LedButton
{
public:
    explicit ToggleSwitch (const juce::String& buttonText) : LedButton (buttonText) {}
    void attach (juce::RangedAudioParameter* param, std::function<void (const juce::String&)> onUserChange);

private:
    std::unique_ptr<juce::ParameterAttachment> attachment;
};

// A small rectangular panel key with a cream legend (memory buttons).
class PanelButton : public juce::Button
{
public:
    explicit PanelButton (const juce::String& buttonText) : juce::Button (buttonText) {}
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
    bool lit = false; // latched state, e.g. MIDI learn active
};

//==============================================================================
// Declarative layout of one panel section.
struct ItemSpec
{
    const char* param;                 // parameter id suffix (or full id when global)
    std::vector<const char*> labels;   // choice labels; one label = toggle
    const char* title = "";            // small title above a choice group
};

struct ColumnSpec
{
    bool fader;
    const char* label;                 // fader label
    const char* param;                 // fader parameter id suffix
    std::vector<ItemSpec> items;       // for list columns
    int width;
};

struct SectionSpec
{
    const char* title;
    juce::Colour accent;
    std::vector<ColumnSpec> columns;
};

//==============================================================================
class RackPanel : public juce::Component,
                  private juce::Timer
{
public:
    static constexpr int kWidth  = 1400;
    static constexpr int kHeight = 830;

    RackPanel (juce::AudioProcessorValueTreeState& state, juce::MidiKeyboardState& keyboardState,
               PresetManager& presets, MidiLearn& midiLearn);

    // Called on the message thread after a MIDI mapping is learned or cleared.
    std::function<void()> onMidiMapChanged;
    ~RackPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    juce::MidiKeyboardComponent& getKeyboard() { return keyboard; }

private:
    struct Fader
    {
        std::unique_ptr<juce::Slider> slider;
        juce::String suffix, label;
        std::unique_ptr<juce::SliderParameterAttachment> attachment;
        juce::Rectangle<int> labelArea;
    };
    struct Choice  { std::unique_ptr<ChoiceGroup> group; juce::String suffix, title; juce::Rectangle<int> titleArea; };
    struct Toggle  { std::unique_ptr<ToggleSwitch> button; juce::String suffix; };
    struct Section { SectionSpec spec; juce::Rectangle<int> bounds; int units = 0; };

    void buildSections();
    void layoutRow (std::vector<int>& sectionIndices, juce::Rectangle<int> area);
    void layoutSection (Section& s);
    void attachPart (int part);
    void showValue (const juce::String& name, const juce::String& value);
    void showPatch();
    void savePatchDialog();
    void performanceDialog (bool save);
    juce::RangedAudioParameter* paramFor (const juce::String& suffix) const;

    juce::AudioProcessorValueTreeState& state;
    LookAndFeel panelLookAndFeel;

    std::vector<Section> sections;
    std::vector<int> rowA, rowB, rowC;
    std::vector<Fader> faders;
    std::vector<Choice> choices;
    std::vector<Toggle> toggles;
    // Which section each control belongs to, for layout.
    std::vector<int> faderSection, choiceSection, toggleSection;
    std::vector<int> faderColumn, choiceColumn, toggleColumn;
    std::vector<int> choiceSlot, toggleSlot;

    int currentPart = 0;
    LedButton upperButton { "UPPER" }, lowerButton { "LOWER" };
    ChoiceGroup keyMode { { "WHOLE", "DUAL", "SPLIT", "UNISON" }, true };
    PresetManager& presets;
    PanelButton prevButton { "<" }, nextButton { ">" }, browseButton { "BROWSE" }, saveButton { "SAVE" }, initButton { "INIT" },
                perfLoadButton { "LOAD PERF" }, perfSaveButton { "SAVE PERF" };
    std::unique_ptr<juce::FileChooser> fileChooser;
    std::unique_ptr<PatchBrowser> browser;
    void toggleBrowser();

    // MIDI learn
    struct LearnTarget { juce::Component* component; juce::String key; juce::String label; };
    struct LearnOverlay : public juce::Component
    {
        explicit LearnOverlay (RackPanel& p) : owner (p) {}
        void paint (juce::Graphics& g) override { owner.paintLearnOverlay (g); }
        void mouseDown (const juce::MouseEvent& e) override { owner.learnClick (e); }
        bool hitTest (int x, int y) override { return owner.overlayTakesClick (x, y); }
        RackPanel& owner;
    };
    void buildLearnTargets();
    void setLearnMode (bool on);
    void paintLearnOverlay (juce::Graphics&);
    void learnClick (const juce::MouseEvent&);
    bool overlayTakesClick (int x, int y) const;
    const LearnTarget* targetAt (juce::Point<int>) const;
    void timerCallback() override;

    MidiLearn& midiLearn;
    std::vector<LearnTarget> learnTargets;
    LearnOverlay learnOverlay { *this };
    PanelButton learnButton { "MIDI LEARN" }, clearMapButton { "CLEAR ALL" };
    bool learnMode = false;
    uint32_t seenMapChanges = 0;
    int blink = 0;
    juce::Slider splitKnob, driftKnob, volumeKnob;
    std::unique_ptr<juce::SliderParameterAttachment> splitAttachment, driftAttachment, volumeAttachment;

    juce::String displayLine1 { "SATURN 16" }, displayLine2 { "READY" };
    juce::Rectangle<int> displayArea, topStrip, rowAArea, rowBArea, rowCArea, drawerArea, faceArea;

    juce::MidiKeyboardComponent keyboard;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RackPanel)
};

} // namespace saturn::ui
