// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
// Renders the Saturn 16 editor to a PNG, for checking the panel layout without a DAW.
// Usage: ui_snapshot out.png [width]
#include "../Source/PluginProcessor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::String outPath = argc > 1 ? argv[1] : "saturn16_panel.png";
    const int width = argc > 2 ? juce::String (argv[2]).getIntValue() : 1400;

    std::unique_ptr<juce::AudioProcessor> processor (createPluginFilter());
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor->createEditorAndMakeActive());
    editor->setSize (width, juce::roundToInt (width * 830.0 / 1400.0));

    // Show a few notes held on the on-screen keyboard.
    auto& p = dynamic_cast<Saturn16Processor&> (*processor);
    for (int n : { 60, 64, 67 }) p.keyboardState.noteOn (1, n, 1.0f);

    // Optional third argument "learn": MIDI learn mode with a few mappings.
    if (argc > 3 && juce::String (argv[3]) == "learn")
    {
        auto& learn = dynamic_cast<Saturn16Processor&> (*processor).midiLearn;
        for (auto [key, cc] : { std::pair<const char*, int> { "vcfCutoff", 74 }, { "resonance", 71 },
                                { "env2Attack", 73 }, { "arpOn", 20 } })
        {
            learn.arm (learn.slotForKey (key));
            learn.handleController (cc, 0);
        }
        learn.arm (learn.slotForKey ("lfoRate"));
        std::function<void (juce::Component&)> click = [&] (juce::Component& c)
        {
            if (auto* b = dynamic_cast<juce::Button*> (&c); b != nullptr && b->getButtonText() == "MIDI LEARN" && b->onClick)
                b->onClick();
            for (auto* child : c.getChildren()) click (*child);
        };
        click (*editor);
        learn.arm (learn.slotForKey ("lfoRate")); // setLearnMode disarms; arm again for the picture
    }

    // Optional third argument "browser": open the patch browser before the snapshot.
    if (argc > 3 && juce::String (argv[3]) == "browser")
    {
        std::function<void (juce::Component&)> clickBrowse = [&] (juce::Component& c)
        {
            if (auto* b = dynamic_cast<juce::Button*> (&c); b != nullptr && b->getButtonText() == "BROWSE" && b->onClick)
                b->onClick();
            for (auto* child : c.getChildren()) clickBrowse (*child);
        };
        clickBrowse (*editor);
    }

    auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
    juce::File file = juce::File::getCurrentWorkingDirectory().getChildFile (outPath);
    file.deleteFile();
    juce::FileOutputStream out (file);
    juce::PNGImageFormat().writeImageToStream (image, out);
    std::printf ("wrote %s (%dx%d)\n", file.getFullPathName().toRawUTF8(), image.getWidth(), image.getHeight());
    processor->editorBeingDeleted (editor.get());
    editor.reset();
    return 0;
}
