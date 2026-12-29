// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "RackPanel.h"
#include "PatchBrowser.h"

namespace saturn::ui
{

//==============================================================================
void LedButton::paintButton (juce::Graphics& g, bool highlighted, bool)
{
    auto r = getLocalBounds().toFloat();
    const float ledSize = 7.0f;
    const juce::Point<float> led (r.getX() + 6.0f, r.getCentreY());

    if (lit)
    {
        juce::ColourGradient glow (Colours::amber.withAlpha (0.55f), led.x, led.y,
                                   Colours::amber.withAlpha (0.0f), led.x + 9.0f, led.y, true);
        g.setGradientFill (glow);
        g.fillEllipse (led.x - 9.0f, led.y - 9.0f, 18.0f, 18.0f);
        g.setColour (Colours::amber.brighter (0.3f));
    }
    else
    {
        g.setColour (Colours::ledOff);
    }
    g.fillEllipse (led.x - ledSize * 0.5f, led.y - ledSize * 0.5f, ledSize, ledSize);

    g.setColour (lit || highlighted ? Colours::legend : Colours::legendDim);
    g.setFont (legendFont (10.5f));
    g.drawText (getButtonText(), r.withTrimmedLeft (15.0f), juce::Justification::centredLeft, false);
}

//==============================================================================
void PanelButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (r.translated (0.0f, 1.5f), 2.5f);
    g.setGradientFill (juce::ColourGradient (down ? juce::Colour (0xff2a2a2d) : juce::Colour (0xff47474c), r.getX(), r.getY(),
                                             juce::Colour (0xff2a2a2d), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, 2.5f);
    if (lit)
    {
        g.setColour (Colours::amber);
        g.drawRoundedRectangle (r.reduced (0.5f), 2.5f, 1.5f);
    }
    g.setColour (highlighted || lit ? Colours::amber : Colours::legend);
    g.setFont (legendFont (9.5f));
    g.drawText (getButtonText(), r, juce::Justification::centred, false);
}

//==============================================================================
ChoiceGroup::ChoiceGroup (const juce::StringArray& labels, bool isHorizontal) : horizontal (isHorizontal)
{
    for (const auto& l : labels)
        addAndMakeVisible (buttons.add (new LedButton (l)));
}

void ChoiceGroup::attach (juce::RangedAudioParameter* param, std::function<void (const juce::String&)> onUserChange)
{
    attachment.reset();
    if (param == nullptr) return;

    attachment = std::make_unique<juce::ParameterAttachment> (*param, [this] (float v)
    {
        const int index = juce::roundToInt (v);
        for (int i = 0; i < buttons.size(); ++i)
            buttons[i]->lit = (i == index);
        repaint();
    });

    for (int i = 0; i < buttons.size(); ++i)
    {
        buttons[i]->onClick = [this, i, param, onUserChange]
        {
            attachment->setValueAsCompleteGesture ((float) i);
            if (onUserChange) onUserChange (param->getCurrentValueAsText());
        };
    }
    attachment->sendInitialUpdate();
}

void ChoiceGroup::resized()
{
    auto r = getLocalBounds();
    if (horizontal)
    {
        const int w = r.getWidth() / juce::jmax (1, buttons.size());
        for (auto* b : buttons) b->setBounds (r.removeFromLeft (w));
    }
    else
    {
        for (auto* b : buttons) b->setBounds (r.removeFromTop (17));
    }
}

void ToggleSwitch::attach (juce::RangedAudioParameter* param, std::function<void (const juce::String&)> onUserChange)
{
    attachment.reset();
    if (param == nullptr) return;

    attachment = std::make_unique<juce::ParameterAttachment> (*param, [this] (float v)
    {
        lit = v > 0.5f;
        repaint();
    });
    onClick = [this, param, onUserChange]
    {
        attachment->setValueAsCompleteGesture (lit ? 0.0f : 1.0f);
        if (onUserChange) onUserChange (param->getCurrentValueAsText());
    };
    attachment->sendInitialUpdate();
}

//==============================================================================
namespace
{
    constexpr int kFaderW = 44;
    constexpr int kEar = 44;

    std::vector<SectionSpec> panelLayout()
    {
        using C = ColumnSpec;
        return {
            { "LFO", Colours::ochre, {
                C { false, "", "", { { "lfoWave", { "TRI", "SAW", "SQR", "RAND" }, "WAVE" } }, 70 },
                C { true, "RATE", "lfoRate", {}, kFaderW },
                C { true, "DELAY", "lfoDelay", {}, kFaderW } } },
            { "VCO MODULATOR", Colours::amber, {
                C { true, "LFO", "vcoLfoMod", {}, kFaderW },
                C { true, "ENV-1", "vcoEnvMod", {}, kFaderW },
                C { false, "", "", { { "modTarget", { "VCO-1", "BOTH", "VCO-2" }, "TO" } }, 68 },
                C { true, "PW", "pwmAmount", {}, kFaderW },
                C { false, "", "", { { "pwmSource", { "LFO", "MAN", "ENV-1" }, "PWM" } }, 68 } } },
            { "VCO-1", Colours::orange, {
                C { false, "", "", { { "vco1Range", { "16'", "8'", "4'", "2'" }, "RANGE" } }, 54 },
                C { false, "", "", { { "vco1Wave", { "TRI", "SAW", "PULSE", "SQR" }, "WAVE" } }, 68 },
                C { true, "X-MOD", "crossMod", {}, kFaderW } } },
            { "VCO-2", Colours::orange, {
                C { false, "", "", { { "vco2Range", { "16'", "8'", "4'", "2'" }, "RANGE" } }, 54 },
                C { false, "", "", { { "vco2Wave", { "SINE", "SAW", "PULSE", "NOISE" }, "WAVE" } }, 68 },
                C { true, "FINE", "vco2Fine", {}, kFaderW },
                C { false, "", "", { { "vco2LowFreq", { "LOW FREQ" }, "" }, { "sync", { "SYNC" }, "" } }, 78 } } },
            { "MIXER", Colours::amber, {
                C { true, "1 - 2", "mix", {}, kFaderW } } },
            { "HPF", Colours::brick, {
                C { true, "CUTOFF", "hpfCutoff", {}, kFaderW } } },
            { "VCF", Colours::brick, {
                C { true, "CUTOFF", "vcfCutoff", {}, kFaderW },
                C { true, "RES", "resonance", {}, kFaderW },
                C { true, "ENV", "vcfEnvMod", {}, kFaderW },
                C { true, "LFO", "vcfLfoMod", {}, kFaderW },
                C { true, "KEY", "keyFollow", {}, kFaderW },
                C { false, "", "", { { "vcfEnv", { "ENV-1", "ENV-2" }, "ENV" }, { "slope24", { "24 dB" }, "" } }, 70 } } },
            { "VCA", Colours::amber, {
                C { true, "LEVEL", "vcaLevel", {}, kFaderW },
                C { false, "", "", { { "vcaLfoMod", { "0", "1", "2", "3" }, "LFO" } }, 46 } } },
            { "ENV-1", Colours::ochre, {
                C { true, "A", "env1Attack", {}, kFaderW },
                C { true, "D", "env1Decay", {}, kFaderW },
                C { true, "S", "env1Sustain", {}, kFaderW },
                C { true, "R", "env1Release", {}, kFaderW },
                C { false, "", "", { { "env1KeyFol", { "KEY FOL" }, "" }, { "env1Invert", { "INVERT" }, "" } }, 72 } } },
            { "ENV-2", Colours::ochre, {
                C { true, "A", "env2Attack", {}, kFaderW },
                C { true, "D", "env2Decay", {}, kFaderW },
                C { true, "S", "env2Sustain", {}, kFaderW },
                C { true, "R", "env2Release", {}, kFaderW },
                C { false, "", "", { { "env2KeyFol", { "KEY FOL" }, "" } }, 72 } } },

            // Performance row (global parameters, shared by both parts)
            { "ARPEGGIO", Colours::ochre, {
                C { false, "", "", { { "arpOn", { "ON" }, "" }, { "arpHold", { "HOLD" }, "" } }, 56 },
                C { false, "", "", { { "arpMode", { "UP", "DOWN", "UP/DN", "RAND" }, "MODE" } }, 64 },
                C { false, "", "", { { "arpRange", { "1", "2", "3", "4" }, "RANGE" } }, 50 },
                C { true, "RATE", "arpRate", {}, kFaderW },
                C { false, "", "", { { "arpClock", { "INT", "HOST", "MIDI" }, "CLOCK" } }, 56 },
                C { false, "", "", { { "arpDivision", { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" }, "SYNC" } }, 58 } } },
            { "VOICE ASSIGN", Colours::amber, {
                C { true, "VOICES", "unisonVoices", {}, kFaderW },
                C { true, "DETUNE", "unisonDetune", {}, kFaderW },
                C { true, "GLIDE", "glide", {}, kFaderW },
                C { false, "", "", { { "hq", { "HQ 2X" }, "" } }, 62 } } },
            { "EXPRESSION", Colours::brick, {
                C { true, "VEL VCF", "velToVcf", {}, kFaderW + 6 },
                C { true, "VEL VCA", "velToVca", {}, kFaderW + 6 },
                C { true, "AT VCF", "atToVcf", {}, kFaderW + 6 },
                C { true, "AT VCA", "atToVca", {}, kFaderW + 6 },
                C { true, "AT VIB", "atToVibrato", {}, kFaderW + 6 } } },
        };
    }

    void setupKnob (juce::Slider& s)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setColour (juce::Slider::thumbColourId, Colours::amber);
    }
}

//==============================================================================
RackPanel::RackPanel (juce::AudioProcessorValueTreeState& s, juce::MidiKeyboardState& keyboardState,
                      PresetManager& presetManager, MidiLearn& learn)
    : state (s), presets (presetManager), midiLearn (learn),
      keyboard (keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&panelLookAndFeel);
    buildSections();

    for (auto* b : { &upperButton, &lowerButton })
        addAndMakeVisible (b);
    upperButton.onClick = [this] { attachPart (0); };
    lowerButton.onClick = [this] { attachPart (1); };

    for (auto* b : { &prevButton, &nextButton, &browseButton, &saveButton, &initButton, &perfLoadButton, &perfSaveButton })
        addAndMakeVisible (b);
    browseButton.onClick = [this] { toggleBrowser(); };

    browser = std::make_unique<PatchBrowser> (presets);
    browser->onLoad = [this] (int index) { presets.loadPatch (currentPart, index); showPatch(); };
    browser->onClose = [this] { browser->setVisible (false); keyboard.grabKeyboardFocus(); };
    browser->onLibraryChanged = [this] { showPatch(); };
    addChildComponent (*browser);
    prevButton.onClick = [this] { presets.stepPatch (currentPart, -1); showPatch(); };
    nextButton.onClick = [this] { presets.stepPatch (currentPart, +1); showPatch(); };
    initButton.onClick = [this] { presets.initPatch (currentPart); showPatch(); };
    saveButton.onClick = [this] { savePatchDialog(); };
    perfLoadButton.onClick = [this] { performanceDialog (false); };
    perfSaveButton.onClick = [this] { performanceDialog (true); };

    addAndMakeVisible (keyMode);
    keyMode.attach (state.getParameter ("keyMode"), [this] (const juce::String& v) { showValue ("KEY MODE", v); });

    for (auto* k : { &splitKnob, &driftKnob, &volumeKnob })
    {
        setupKnob (*k);
        addAndMakeVisible (k);
    }
    splitAttachment  = std::make_unique<juce::SliderParameterAttachment> (*state.getParameter ("splitPoint"), splitKnob);
    driftAttachment  = std::make_unique<juce::SliderParameterAttachment> (*state.getParameter ("drift"), driftKnob);
    volumeAttachment = std::make_unique<juce::SliderParameterAttachment> (*state.getParameter ("volume"), volumeKnob);
    splitKnob.onValueChange  = [this] { if (splitKnob.isMouseButtonDown())
        showValue ("SPLIT POINT", juce::MidiMessage::getMidiNoteName ((int) splitKnob.getValue(), true, true, 4)); };
    driftKnob.onValueChange  = [this] { if (driftKnob.isMouseButtonDown())
        showValue ("ANALOG DRIFT", juce::String (driftKnob.getValue(), 1) + " CENT"); };
    volumeKnob.onValueChange = [this] { if (volumeKnob.isMouseButtonDown())
        showValue ("VOLUME", juce::String (volumeKnob.getValue(), 1) + " dB"); };

    keyboard.setAvailableRange (36, 96);   // five octaves, C2 to C7
    keyboard.setKeyPressBaseOctave (5);    // computer key A = middle C
    keyboard.setOctaveForMiddleC (4);
    addAndMakeVisible (keyboard);

    // MIDI learn
    buildLearnTargets();
    addChildComponent (learnOverlay);
    addAndMakeVisible (learnButton);
    addChildComponent (clearMapButton);
    learnButton.onClick = [this] { setLearnMode (! learnMode); };
    clearMapButton.onClick = [this]
    {
        midiLearn.clearAll();
        showValue ("MIDI LEARN", "ALL MAPPINGS CLEARED");
    };
    seenMapChanges = midiLearn.getChangeCount();
    startTimerHz (15);

    attachPart (0);
    setSize (kWidth, kHeight);
}

RackPanel::~RackPanel()
{
    setLookAndFeel (nullptr);
}

void RackPanel::buildSections()
{
    int sectionIndex = 0;
    for (auto& spec : panelLayout())
    {
        Section section;
        section.spec = spec;
        for (auto& c : spec.columns) section.units += c.width;
        sections.push_back (section);

        for (int col = 0; col < (int) spec.columns.size(); ++col)
        {
            const auto& c = spec.columns[(size_t) col];
            if (c.fader)
            {
                Fader f;
                f.slider = std::make_unique<juce::Slider> (juce::Slider::LinearVertical, juce::Slider::NoTextBox);
                f.slider->setColour (juce::Slider::thumbColourId, spec.accent);
                f.suffix = c.param;
                f.label = c.label;
                auto* slider = f.slider.get();
                const juce::String name = juce::String (spec.title) + " " + c.label;
                slider->onValueChange = [this, slider, name]
                {
                    if (slider->isMouseButtonDown())
                        showValue (name, slider->getTextFromValue (slider->getValue()));
                };
                addAndMakeVisible (*slider);
                faders.push_back (std::move (f));
                faderSection.push_back (sectionIndex);
                faderColumn.push_back (col);
            }
            else
            {
                int slot = 0;
                for (const auto& item : c.items)
                {
                    if (item.labels.size() == 1)
                    {
                        Toggle t;
                        t.button = std::make_unique<ToggleSwitch> (item.labels[0]);
                        t.suffix = item.param;
                        addAndMakeVisible (*t.button);
                        toggles.push_back (std::move (t));
                        toggleSection.push_back (sectionIndex);
                        toggleColumn.push_back (col);
                        toggleSlot.push_back (slot);
                        slot += 1;
                    }
                    else
                    {
                        juce::StringArray labels;
                        for (auto* l : item.labels) labels.add (l);
                        Choice ch;
                        ch.group = std::make_unique<ChoiceGroup> (labels);
                        ch.suffix = item.param;
                        ch.title = item.title;
                        addAndMakeVisible (*ch.group);
                        choices.push_back (std::move (ch));
                        choiceSection.push_back (sectionIndex);
                        choiceColumn.push_back (col);
                        choiceSlot.push_back (slot);
                        slot += (int) item.labels.size() + 1; // +1 for the title row
                    }
                }
            }
        }

        if (sectionIndex < 5)       rowA.push_back (sectionIndex);
        else if (sectionIndex < 10) rowB.push_back (sectionIndex);
        else                        rowC.push_back (sectionIndex);
        ++sectionIndex;
    }
}

juce::RangedAudioParameter* RackPanel::paramFor (const juce::String& suffix) const
{
    if (auto* global = state.getParameter (suffix))
        return global; // performance-level parameter, shared by both parts
    return state.getParameter ((currentPart == 0 ? "u_" : "l_") + suffix);
}

void RackPanel::attachPart (int part)
{
    currentPart = part;
    midiLearn.setEditPart (part);
    upperButton.lit = (part == 0);
    lowerButton.lit = (part == 1);
    upperButton.repaint();
    lowerButton.repaint();

    const juce::String partName = part == 0 ? "UPPER" : "LOWER";

    for (auto& f : faders)
    {
        f.attachment.reset();
        if (auto* p = paramFor (f.suffix))
        {
            f.attachment = std::make_unique<juce::SliderParameterAttachment> (*p, *f.slider);
            f.slider->setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
        }
    }
    for (auto& c : choices)
        c.group->attach (paramFor (c.suffix), [this, name = c.suffix] (const juce::String& v) { showValue (name.toUpperCase(), v); });
    for (auto& t : toggles)
        t.button->attach (paramFor (t.suffix), [this, name = t.button->getButtonText()] (const juce::String& v) { showValue (name, v); });

    showPatch();
    if (browser != nullptr && browser->isVisible())
        browser->open (part);
}

void RackPanel::toggleBrowser()
{
    if (browser->isVisible())
    {
        browser->setVisible (false);
        keyboard.grabKeyboardFocus();
        return;
    }
    browser->setVisible (true);
    browser->toFront (true);
    browser->open (currentPart);
}

void RackPanel::showPatch()
{
    const int index = presets.getCurrentIndex (currentPart);
    juce::String number = index < 0 ? juce::String ("--")
                        : (presets.isFactory (index) ? "P" + juce::String (index + 1).paddedLeft ('0', 2) : juce::String ("USER"));
    displayLine1 = (currentPart == 0 ? "UPPER  " : "LOWER  ") + number;
    displayLine2 = presets.getCurrentPatchName (currentPart).toUpperCase();
    repaint (displayArea);
}

void RackPanel::savePatchDialog()
{
    auto* window = new juce::AlertWindow ("Save Patch", "Name for the " + juce::String (currentPart == 0 ? "Upper" : "Lower")
                                          + " patch:", juce::MessageBoxIconType::NoIcon, this);
    window->addTextEditor ("name", presets.getCurrentPatchName (currentPart));
    window->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    window->enterModalState (true, juce::ModalCallbackFunction::create ([this, window] (int result)
    {
        if (result == 1)
        {
            const auto name = window->getTextEditorContents ("name");
            if (presets.saveUserPatch (currentPart, name)) showPatch();
            else showValue ("SAVE FAILED", name);
        }
    }), true);
}

void RackPanel::performanceDialog (bool save)
{
    const auto folder = presets.getPerformanceFolder();
    folder.createDirectory();
    const auto pattern = juce::String ("*") + PresetManager::kPerformanceExtension;
    fileChooser = std::make_unique<juce::FileChooser> (save ? "Save Performance" : "Load Performance", folder, pattern);
    const int chooserFlags = save ? (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting)
                           : juce::FileBrowserComponent::openMode;
    fileChooser->launchAsync (chooserFlags | juce::FileBrowserComponent::canSelectFiles, [this, save] (const juce::FileChooser& fc)
    {
        auto file = fc.getResult();
        if (file == juce::File()) return;
        if (save)
        {
            file = file.withFileExtension (PresetManager::kPerformanceExtension);
            showValue ("PERFORMANCE", presets.savePerformance (file) ? "SAVED " + file.getFileNameWithoutExtension() : "SAVE FAILED");
        }
        else
        {
            const bool ok = presets.loadPerformance (file);
            attachPart (currentPart);
            showValue ("PERFORMANCE", ok ? "LOADED " + file.getFileNameWithoutExtension() : "LOAD FAILED");
        }
    });
}

void RackPanel::showValue (const juce::String& name, const juce::String& value)
{
    displayLine1 = (currentPart == 0 ? "UPPER  " : "LOWER  ") + name.toUpperCase();
    displayLine2 = value.toUpperCase();
    repaint (displayArea);
}

//==============================================================================
void RackPanel::resized()
{
    auto r = getLocalBounds();
    drawerArea = r.removeFromBottom (128);
    faceArea = r.reduced (kEar, 0);

    auto inner = faceArea.reduced (14, 10);
    topStrip = inner.removeFromTop (78);
    inner.removeFromTop (8);
    const int rowSpace = inner.getHeight() - 16;
    rowAArea = inner.removeFromTop (rowSpace * 35 / 100);
    inner.removeFromTop (8);
    rowBArea = inner.removeFromTop (rowSpace * 35 / 100);
    inner.removeFromTop (8);
    rowCArea = inner;

    layoutRow (rowA, rowAArea);
    layoutRow (rowB, rowBArea);
    layoutRow (rowC, rowCArea);
    browser->setBounds (rowAArea.getUnion (rowCArea).reduced (60, 10));

    // Top strip: brand | display | part select | key mode | knobs
    auto strip = topStrip;
    strip.removeFromLeft (290);                         // brand lettering (painted)
    auto displayColumn = strip.removeFromLeft (330);
    displayArea = displayColumn.removeFromTop (50).reduced (6, 6);
    auto memoryRow = displayColumn.reduced (4, 4);
    prevButton.setBounds (memoryRow.removeFromLeft (26).reduced (2, 0));
    nextButton.setBounds (memoryRow.removeFromLeft (26).reduced (2, 0));
    browseButton.setBounds (memoryRow.removeFromLeft (58).reduced (2, 0));
    saveButton.setBounds (memoryRow.removeFromLeft (44).reduced (2, 0));
    initButton.setBounds (memoryRow.removeFromLeft (40).reduced (2, 0));
    memoryRow.removeFromLeft (4);
    perfLoadButton.setBounds (memoryRow.removeFromLeft (memoryRow.getWidth() / 2).reduced (2, 0));
    perfSaveButton.setBounds (memoryRow.reduced (2, 0));
    strip.removeFromLeft (16);

    auto partArea = strip.removeFromLeft (86);
    partArea.removeFromTop (22);
    upperButton.setBounds (partArea.removeFromTop (20));
    lowerButton.setBounds (partArea.removeFromTop (20));
    strip.removeFromLeft (10);

    auto modeArea = strip.removeFromLeft (300);
    modeArea.removeFromTop (22);
    keyMode.setBounds (modeArea.removeFromTop (22));

    auto knobArea = strip.removeFromRight (240);
    const int kw = knobArea.getWidth() / 3;
    for (auto* k : { &splitKnob, &driftKnob, &volumeKnob })
        k->setBounds (knobArea.removeFromLeft (kw).withTrimmedTop (4).withTrimmedBottom (18).reduced (14, 0));

    // MIDI learn buttons under the key mode switch
    auto learnRow = juce::Rectangle<int> (keyMode.getX(), keyMode.getBottom() + 8, 300, 20);
    learnButton.setBounds (learnRow.removeFromLeft (100));
    learnRow.removeFromLeft (8);
    clearMapButton.setBounds (learnRow.removeFromLeft (84));
    learnOverlay.setBounds (getLocalBounds().withTrimmedBottom (drawerArea.getHeight()));

    // Keyboard drawer
    auto keys = drawerArea.reduced (kEar + 14, 14).withTrimmedTop (4);
    keyboard.setBounds (keys);
    keyboard.setKeyWidth ((float) keys.getWidth() / 36.0f); // 36 white keys in five octaves
}

void RackPanel::layoutRow (std::vector<int>& indices, juce::Rectangle<int> area)
{
    int totalUnits = 0;
    for (int i : indices) totalUnits += sections[(size_t) i].units + 28;
    const int gap = 8;
    const float scale = (float) (area.getWidth() - gap * ((int) indices.size() - 1)) / (float) totalUnits;

    int x = area.getX();
    for (size_t n = 0; n < indices.size(); ++n)
    {
        auto& s = sections[(size_t) indices[n]];
        int w = juce::roundToInt ((float) (s.units + 28) * scale);
        if (n == indices.size() - 1) w = area.getRight() - x;
        s.bounds = { x, area.getY(), w, area.getHeight() };
        x += w + gap;
        layoutSection (s);
    }
}

void RackPanel::layoutSection (Section& s)
{
    const int sectionIndex = (int) (&s - sections.data());
    auto body = s.bounds.reduced (10, 0);
    body.removeFromTop (30);                 // header
    auto labels = body.removeFromBottom (24);
    juce::ignoreUnused (labels);

    // Column x positions, scaled to the section width.
    const float scale = (float) body.getWidth() / (float) s.units;
    std::vector<juce::Rectangle<int>> cols;
    float x = (float) body.getX();
    for (auto& c : s.spec.columns)
    {
        const float w = (float) c.width * scale;
        cols.push_back ({ juce::roundToInt (x), body.getY(), juce::roundToInt (w), body.getHeight() });
        x += w;
    }

    for (size_t i = 0; i < faders.size(); ++i)
    {
        if (faderSection[i] != sectionIndex) continue;
        auto col = cols[(size_t) faderColumn[i]];
        faders[i].slider->setBounds (col.reduced (4, 0));
        faders[i].labelArea = { col.getX() - 4, col.getBottom() + 2, col.getWidth() + 8, 18 };
    }
    for (size_t i = 0; i < choices.size(); ++i)
    {
        if (choiceSection[i] != sectionIndex) continue;
        auto col = cols[(size_t) choiceColumn[i]];
        const int top = col.getY() + choiceSlot[i] * 17;
        choices[i].titleArea = { col.getX() + 2, top, col.getWidth(), 17 };
        const int n = choices[i].group->getNumChildComponents();
        choices[i].group->setBounds (col.getX() + 2, top + 17, col.getWidth() - 2, n * 17);
    }
    for (size_t i = 0; i < toggles.size(); ++i)
    {
        if (toggleSection[i] != sectionIndex) continue;
        auto col = cols[(size_t) toggleColumn[i]];
        // Toggles sit at the bottom of their column, stacked upwards.
        int below = 0;
        for (size_t j = 0; j < toggles.size(); ++j)
            if (toggleSection[j] == sectionIndex && toggleColumn[j] == toggleColumn[i] && toggleSlot[j] > toggleSlot[i])
                ++below;
        toggles[i].button->setBounds (col.getX() + 2, col.getBottom() - 20 - below * 22, col.getWidth() - 2, 20);
    }
}

//==============================================================================
void RackPanel::paint (juce::Graphics& g)
{
    const auto full = getLocalBounds().toFloat();
    const auto rackArea = full.withTrimmedBottom ((float) drawerArea.getHeight());

    // Rack ears
    g.setColour (Colours::ear);
    g.fillRect (rackArea);
    for (float earX : { 0.0f, rackArea.getRight() - (float) kEar })
    {
        auto ear = juce::Rectangle<float> (earX, 0.0f, (float) kEar, rackArea.getHeight());
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff222225), ear.getX(), 0.0f,
                                                 juce::Colour (0xff151517), ear.getRight(), 0.0f, false));
        g.fillRect (ear);
        for (float holeY : { 0.12f, 0.5f, 0.88f })
        {
            auto hole = juce::Rectangle<float> (0.0f, 0.0f, 22.0f, 10.0f).withCentre ({ ear.getCentreX(), rackArea.getHeight() * holeY });
            g.setColour (juce::Colours::black);
            g.fillRoundedRectangle (hole, 5.0f);
            g.setColour (juce::Colour (0xff3a3a3d));
            g.drawRoundedRectangle (hole, 5.0f, 1.0f);
        }
    }

    // Faceplate
    auto face = faceArea.toFloat();
    g.setGradientFill (juce::ColourGradient (Colours::faceTop, 0.0f, face.getY(), Colours::faceBottom, 0.0f, face.getBottom(), false));
    g.fillRect (face);
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.drawLine (face.getX(), face.getY() + 0.5f, face.getRight(), face.getY() + 0.5f, 1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawLine (face.getX(), face.getY(), face.getX(), face.getBottom(), 2.0f);
    g.drawLine (face.getRight(), face.getY(), face.getRight(), face.getBottom(), 2.0f);

    // Brand
    auto brand = topStrip.withWidth (290).toFloat();
    g.setColour (Colours::legend);
    g.setFont (legendFont (34.0f).withExtraKerningFactor (0.22f));
    g.drawText ("SATURN", brand.withHeight (50.0f).withTrimmedLeft (2.0f), juce::Justification::centredLeft);
    g.setColour (Colours::amber);
    g.setFont (legendFont (34.0f));
    g.drawText ("16", brand.withHeight (50.0f).withTrimmedLeft (196.0f), juce::Justification::centredLeft);
    // Warm stripes under the brand
    const juce::Colour stripe[] = { Colours::ochre, Colours::amber, Colours::orange, Colours::brick };
    for (int i = 0; i < 4; ++i)
    {
        g.setColour (stripe[i]);
        g.fillRect (brand.getX() + 2.0f + (float) i * 58.0f, brand.getY() + 50.0f, 54.0f, 3.0f);
    }
    g.setColour (Colours::legendDim);
    g.setFont (legendFont (9.5f));
    g.drawText ("SIXTEEN VOICE POLYPHONIC SYNTHESIZER", brand.withTrimmedTop (58.0f).withTrimmedLeft (2.0f),
                juce::Justification::topLeft);

    // Display
    auto d = displayArea.toFloat();
    g.setColour (juce::Colours::black);
    g.fillRoundedRectangle (d.expanded (3.0f), 4.0f);
    g.setColour (Colours::display);
    g.fillRoundedRectangle (d, 3.0f);
    g.setColour (Colours::amber.withAlpha (0.08f));
    for (float yy = d.getY() + 2.0f; yy < d.getBottom(); yy += 3.0f)
        g.drawHorizontalLine ((int) yy, d.getX() + 2.0f, d.getRight() - 2.0f);
    g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 13.0f, juce::Font::bold)));
    g.setColour (Colours::amber);
    g.drawText (displayLine1, d.reduced (10.0f, 3.0f).removeFromTop (d.getHeight() * 0.5f - 3.0f),
                juce::Justification::centredLeft, true);
    g.setColour (Colours::amber.withAlpha (0.8f));
    g.drawText (displayLine2, d.reduced (10.0f, 3.0f).removeFromBottom (d.getHeight() * 0.5f - 3.0f),
                juce::Justification::centredLeft, true);

    // Top-strip legends
    auto legend = [&g] (const juce::String& text, juce::Rectangle<int> area, juce::Justification j = juce::Justification::centredLeft)
    {
        g.setColour (Colours::legendDim);
        g.setFont (legendFont (10.0f));
        g.drawText (text, area, j);
    };
    legend ("PANEL", { upperButton.getX(), topStrip.getY() + 2, 86, 18 });
    legend ("KEY MODE", { keyMode.getX(), topStrip.getY() + 2, 200, 18 });
    for (auto [knob, text] : { std::pair<juce::Slider*, const char*> { &splitKnob, "SPLIT" },
                               { &driftKnob, "DRIFT" }, { &volumeKnob, "VOLUME" } })
        legend (text, { knob->getX() - 20, knob->getBottom() + 2, knob->getWidth() + 40, 14 }, juce::Justification::centred);

    // Sections
    for (auto& s : sections)
    {
        auto b = s.bounds.toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.18f));
        g.fillRoundedRectangle (b, 4.0f);
        g.setColour (Colours::rule.withAlpha (0.7f));
        g.drawRoundedRectangle (b.reduced (0.5f), 4.0f, 1.0f);

        g.setColour (s.spec.accent);
        g.fillRect (b.getX() + 8.0f, b.getY() + 24.0f, b.getWidth() - 16.0f, 2.0f);
        g.setColour (Colours::legend);
        g.setFont (legendFont (12.0f));
        g.drawText (s.spec.title, b.reduced (10.0f, 0.0f).withHeight (24.0f), juce::Justification::centredLeft);
    }

    // Fader labels and choice titles
    g.setFont (legendFont (10.5f));
    g.setColour (Colours::legend);
    for (auto& f : faders)
        g.drawText (f.label, f.labelArea, juce::Justification::centred);
    g.setColour (Colours::legendDim);
    g.setFont (legendFont (9.5f));
    for (auto& c : choices)
        g.drawText (c.title, c.titleArea, juce::Justification::centredLeft);

    // Keyboard drawer
    auto drawer = drawerArea.toFloat();
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff141416), 0.0f, drawer.getY(),
                                             juce::Colour (0xff0b0b0c), 0.0f, drawer.getBottom(), false));
    g.fillRect (drawer);
    g.setColour (Colours::amber.withAlpha (0.5f));
    g.fillRect (drawer.getX(), drawer.getY(), drawer.getWidth(), 2.0f);
    g.setColour (Colours::legendDim);
    g.setFont (legendFont (9.5f));
    g.drawText ("PLAY WITH THE MOUSE, OR CLICK THE KEYS AND USE A W S E D F T G Y H U J K",
                drawerArea.withTrimmedLeft (kEar + 14).withHeight (18).translated (0, 2), juce::Justification::centredLeft);

    // Licence notice (AGPLv3, section 5(d): interactive programs show the legal notices)
   #ifdef JucePlugin_VersionString
    const juce::String version = " " JucePlugin_VersionString;
   #else
    const juce::String version;
   #endif
    g.drawText ("SATURN 16" + version + "  |  (C) 2026 FREETHINKER AG  |  GNU AGPLv3, NO WARRANTY  |  "
                "GITHUB.COM/PETERGREIS/SATURN16",
                drawerArea.withTrimmedRight (kEar + 14).withHeight (18).translated (0, 2), juce::Justification::centredRight);
}

//==============================================================================
// MIDI learn

void RackPanel::buildLearnTargets()
{
    learnTargets.clear();
    for (size_t i = 0; i < faders.size(); ++i)
        learnTargets.push_back ({ faders[i].slider.get(), faders[i].suffix,
                                  juce::String (sections[(size_t) faderSection[i]].spec.title) + " " + faders[i].label });
    for (size_t i = 0; i < choices.size(); ++i)
        learnTargets.push_back ({ choices[i].group.get(), choices[i].suffix,
                                  juce::String (sections[(size_t) choiceSection[i]].spec.title) + " "
                                  + (choices[i].title.isNotEmpty() ? choices[i].title : choices[i].suffix.toUpperCase()) });
    for (size_t i = 0; i < toggles.size(); ++i)
        learnTargets.push_back ({ toggles[i].button.get(), toggles[i].suffix,
                                  juce::String (sections[(size_t) toggleSection[i]].spec.title) + " " + toggles[i].button->getButtonText() });
    learnTargets.push_back ({ &keyMode, "keyMode", "KEY MODE" });
    learnTargets.push_back ({ &splitKnob, "splitPoint", "SPLIT POINT" });
    learnTargets.push_back ({ &driftKnob, "drift", "ANALOG DRIFT" });
    learnTargets.push_back ({ &volumeKnob, "volume", "VOLUME" });
}

void RackPanel::setLearnMode (bool on)
{
    learnMode = on;
    learnButton.lit = on;
    learnButton.repaint();
    clearMapButton.setVisible (on);
    midiLearn.disarm();
    if (on)
    {
        if (browser->isVisible()) browser->setVisible (false);
        learnOverlay.setVisible (true);
        learnOverlay.toFront (false);
        learnButton.toFront (false);
        clearMapButton.toFront (false);
        showValue ("MIDI LEARN", "CLICK A CONTROL, THEN MOVE A KNOB");
    }
    else
    {
        learnOverlay.setVisible (false);
        showPatch();
    }
}

bool RackPanel::overlayTakesClick (int x, int y) const
{
    const juce::Point<int> p (x, y);
    return ! learnButton.getBounds().contains (p) && ! clearMapButton.getBounds().contains (p);
}

const RackPanel::LearnTarget* RackPanel::targetAt (juce::Point<int> p) const
{
    for (const auto& t : learnTargets)
        if (t.component->getBounds().expanded (3).contains (p))
            return &t;
    return nullptr;
}

void RackPanel::learnClick (const juce::MouseEvent& e)
{
    const auto* t = targetAt (e.getEventRelativeTo (this).getPosition());
    if (t == nullptr) return;
    const int slot = midiLearn.slotForKey (t->key);
    if (slot < 0) return;

    if (e.mods.isPopupMenu())
    {
        midiLearn.clearSlot (slot);
        showValue ("MIDI LEARN", "CLEARED " + t->label);
    }
    else if (midiLearn.getArmedSlot() == slot)
    {
        midiLearn.disarm();
        showValue ("MIDI LEARN", "CLICK A CONTROL, THEN MOVE A KNOB");
    }
    else
    {
        midiLearn.arm (slot);
        showValue ("LEARN " + t->label, "MOVE A CONTROLLER NOW");
    }
    learnOverlay.repaint();
}

void RackPanel::timerCallback()
{
    const auto changes = midiLearn.getChangeCount();
    if (changes != seenMapChanges)
    {
        seenMapChanges = changes;
        if (learnMode && midiLearn.getArmedSlot() < 0 && midiLearn.getLastLearnedCC() >= 0)
        {
            const int cc = midiLearn.getLastLearnedCC();
            for (const auto& t : learnTargets)
                if (midiLearn.ccForSlot (midiLearn.slotForKey (t.key)) == cc)
                    showValue ("MIDI LEARN", "CC " + juce::String (cc) + " -> " + t.label);
        }
        if (onMidiMapChanged) onMidiMapChanged();
        learnOverlay.repaint();
    }
    if (learnMode && midiLearn.getArmedSlot() >= 0)
    {
        blink = (blink + 1) % 10;
        learnOverlay.repaint();
    }
}

void RackPanel::paintLearnOverlay (juce::Graphics& g)
{
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRect (faceArea);

    const int armed = midiLearn.getArmedSlot();
    for (const auto& t : learnTargets)
    {
        const int slot = midiLearn.slotForKey (t.key);
        const int cc = midiLearn.ccForSlot (slot);
        auto r = t.component->getBounds().toFloat().expanded (3.0f);

        if (slot == armed)
        {
            const float a = blink < 5 ? 1.0f : 0.45f;
            g.setColour (Colours::amber.withAlpha (0.18f * a));
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (Colours::amber.withAlpha (a));
            g.drawRoundedRectangle (r, 4.0f, 2.5f);
        }
        else if (cc >= 0)
        {
            g.setColour (Colours::amber.withAlpha (0.8f));
            g.drawRoundedRectangle (r, 4.0f, 1.5f);
        }
        else
        {
            g.setColour (Colours::legend.withAlpha (0.25f));
            g.drawRoundedRectangle (r, 4.0f, 1.0f);
        }

        if (cc >= 0)
        {
            const juce::String text = "CC" + juce::String (cc);
            auto badge = juce::Rectangle<float> (0.0f, 0.0f, 34.0f, 14.0f)
                             .withCentre ({ r.getCentreX(), r.getY() + 1.0f });
            g.setColour (Colours::amber);
            g.fillRoundedRectangle (badge, 3.0f);
            g.setColour (juce::Colours::black);
            g.setFont (legendFont (9.0f));
            g.drawText (text, badge, juce::Justification::centred, false);
        }
    }

    g.setColour (Colours::amber);
    g.setFont (legendFont (11.0f));
    g.drawText ("MIDI LEARN: CLICK A CONTROL AND MOVE A KNOB  |  RIGHT-CLICK CLEARS  |  "
                "CONTROLS FOLLOW THE PANEL UPPER / LOWER SWITCH",
                faceArea.withTrimmedTop (faceArea.getHeight() - 14).translated (0, -2), juce::Justification::centred);
}

} // namespace saturn::ui
