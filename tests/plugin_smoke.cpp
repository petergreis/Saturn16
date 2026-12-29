// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
// Plugin-level smoke test: parameters, factory patches, user patch and performance
// round trips, and audio from the full processor (with the arpeggiator on).
#include "../Source/PluginProcessor.h"
#include <cstdio>

static int failures = 0;
#define CHECK(cond) do { if (! (cond)) { std::printf ("FAIL line %d: %s\n", __LINE__, #cond); ++failures; } } while (0)

static float paramValue (Saturn16Processor& p, const juce::String& id)
{
    auto* param = p.apvts.getParameter (id);
    return param->convertFrom0to1 (param->getValue());
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    Saturn16Processor proc;
    auto& presets = proc.presets;

    // The firmware's normalise/denormalise (Parameters.h) must match the plugin's JUCE ranges,
    // because the hardware bus carries normalised values.
    {
        int bad = 0;
        for (int i = 0; i < saturn::P::count; ++i)
        {
            auto* param = proc.apvts.getParameter (juce::String ("u_") + saturn::kPartParams[i].id);
            for (float x : { 0.0f, 0.1f, 0.25f, 0.5f, 0.77f, 1.0f })
            {
                const float juceValue = param->convertFrom0to1 (x);
                const float ours = saturn::denormalise (saturn::kPartParams[i], x);
                if (std::abs (juceValue - ours) > 1.0e-4f * std::max (1.0f, std::abs (juceValue)))
                    { ++bad; std::printf ("  %s at %.2f: JUCE %g, firmware %g\n", saturn::kPartParams[i].id, x, juceValue, ours); }
                if (std::abs (param->convertTo0to1 (juceValue) - saturn::normalise (saturn::kPartParams[i], juceValue)) > 1.0e-4f) ++bad;
            }
        }
        CHECK (bad == 0);
    }

    // Factory patch loads into the chosen part only
    CHECK (presets.getNumPatches() >= 12);
    presets.loadPatch (1, 5); // "Deep Bass" into Lower
    CHECK (presets.getCurrentPatchName (1) == "Deep Bass");
    CHECK (juce::roundToInt (paramValue (proc, "l_vco1Range")) == 0);
    CHECK (juce::roundToInt (paramValue (proc, "u_vco1Range")) == 1);

    // User patch round trip (written to a temporary user folder name)
    proc.apvts.getParameter ("u_resonance")->setValueNotifyingHost (0.77f);
    CHECK (presets.saveUserPatch (0, "Smoke Test Patch"));
    proc.apvts.getParameter ("u_resonance")->setValueNotifyingHost (0.1f);
    presets.loadPatch (0, presets.getCurrentIndex (0));
    CHECK (std::abs (paramValue (proc, "u_resonance") - 0.77f) < 0.001f);

    // Rename: the file moves, the part follows the new name
    {
        const int index = presets.getCurrentIndex (0);
        CHECK (! presets.isFactory (index));
        CHECK (presets.renameUserPatch (index, "Smoke Renamed") == saturn::PresetManager::Result::ok);
        CHECK (presets.getCurrentPatchName (0) == "Smoke Renamed");
        CHECK (presets.getPatchName (presets.getCurrentIndex (0)) == "Smoke Renamed");
        CHECK (! presets.getPatchFolder().getChildFile ("Smoke Test Patch.s16patch").existsAsFile());
        CHECK (presets.getPatchFolder().getChildFile ("Smoke Renamed.s16patch").existsAsFile());

        // Case-only rename keeps the file
        CHECK (presets.renameUserPatch (presets.getCurrentIndex (0), "SMOKE renamed") == saturn::PresetManager::Result::ok);
        CHECK (presets.getUserPatchFile (presets.getCurrentIndex (0)).existsAsFile());

        // Name clash and factory protection
        CHECK (presets.saveUserPatch (1, "Smoke Other"));
        CHECK (presets.renameUserPatch (presets.getCurrentIndex (1), "SMOKE renamed") == saturn::PresetManager::Result::nameTaken);
        CHECK (presets.renameUserPatch (1, "Nope") == saturn::PresetManager::Result::notUserPatch);
        CHECK (presets.deleteUserPatch (1) == saturn::PresetManager::Result::notUserPatch);

        // Delete: the part keeps its sound but leaves the library
        const int before = presets.getNumPatches();
        CHECK (presets.deleteUserPatch (presets.getCurrentIndex (0)) == saturn::PresetManager::Result::ok);
        CHECK (presets.getNumPatches() == before - 1);
        CHECK (presets.getCurrentIndex (0) == -1);
        CHECK (presets.getCurrentPatchName (0) == "SMOKE renamed");
        // The other part's index was re-found after the list changed
        CHECK (presets.getPatchName (presets.getCurrentIndex (1)) == "Smoke Other");
        CHECK (presets.deleteUserPatch (presets.getCurrentIndex (1)) == saturn::PresetManager::Result::ok);
    }

    // Performance round trip
    auto perf = juce::File::createTempFile (".s16perf");
    proc.apvts.getParameter ("keyMode")->setValueNotifyingHost (proc.apvts.getParameter ("keyMode")->convertTo0to1 (2.0f));
    CHECK (presets.savePerformance (perf));
    proc.apvts.getParameter ("keyMode")->setValueNotifyingHost (0.0f);
    CHECK (presets.loadPerformance (perf));
    CHECK (juce::roundToInt (paramValue (proc, "keyMode")) == 2);
    perf.deleteFile();

    // MIDI learn: arm a slot, the next CC is learned, later CCs move the parameter of the
    // part selected on the panel; the map survives a state save/restore.
    {
        proc.setRateAndBufferSizeDetails (48000.0, 256);
        proc.prepareToPlay (48000.0, 256);
        juce::AudioBuffer<float> buf (2, 256);
        auto sendCC = [&] (int cc, int value)
        {
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::controllerEvent (1, cc, value), 0);
            buf.clear();
            proc.processBlock (buf, midi);
        };
        auto& learn = proc.midiLearn;
        learn.clearAll();
        const int slot = learn.slotForKey ("vcfCutoff");
        CHECK (slot >= 0);
        learn.arm (slot);
        sendCC (74, 10);                       // learned, not applied
        CHECK (learn.ccForSlot (slot) == 74);
        CHECK (learn.getArmedSlot() == -1);
        learn.setEditPart (0);
        sendCC (74, 127);
        CHECK (std::abs (proc.apvts.getParameter ("u_vcfCutoff")->getValue() - 1.0f) < 0.001f);
        learn.setEditPart (1);
        sendCC (74, 0);
        CHECK (std::abs (proc.apvts.getParameter ("l_vcfCutoff")->getValue()) < 0.001f);
        CHECK (std::abs (proc.apvts.getParameter ("u_vcfCutoff")->getValue() - 1.0f) < 0.001f);

        // Relearning the same slot moves it to the new CC
        learn.arm (slot);
        sendCC (71, 64);
        CHECK (learn.ccForSlot (slot) == 71);

        // A global (performance) parameter
        const int arpSlot = learn.slotForKey ("arpOn");
        learn.arm (arpSlot);
        sendCC (20, 0);
        sendCC (20, 127);
        CHECK (proc.apvts.getParameter ("arpOn")->getValue() > 0.5f);
        sendCC (20, 0);

        // Channel-mode messages (all notes off) cannot be learned
        learn.arm (slot);
        sendCC (123, 0);
        CHECK (learn.ccForSlot (slot) == 71);
        learn.disarm();

        // Save and restore
        juce::MemoryBlock blob;
        proc.getStateInformation (blob);
        learn.clearAll();
        CHECK (learn.ccForSlot (slot) == -1);
        proc.setStateInformation (blob.getData(), (int) blob.getSize());
        CHECK (learn.ccForSlot (slot) == 71);
        CHECK (learn.ccForSlot (arpSlot) == 20);
        learn.clearAll();
        learn.setEditPart (0);
    }

    // Encore JP8MK .syx import: a 128-patch Jupiter-8 bank becomes 128 user patches
    {
        const juce::File syx (juce::String (SATURN16_TEST_DATA) + "/Jup-8 Bank Encore.syx");
        CHECK (syx.existsAsFile());
        CHECK (presets.importEncoreSysex (syx) == 128);
        int found = -1, count = 0;
        for (int i = 0; i < presets.getNumPatches(); ++i)
            if (presets.getPatchName (i).startsWith ("Jup-8 Bank Encore "))
            {
                ++count;
                if (presets.getPatchName (i) == "Jup-8 Bank Encore 001") found = i;
            }
        CHECK (count == 128);
        CHECK (found >= 0);
        presets.loadPatch (0, found);
        // Patch 1: cutoff 0x5A, VCO-1 pulse, VCO-2 saw, both VCOs at 16'/8'
        CHECK (std::abs (paramValue (proc, "u_vcfCutoff") - 90.0f / 255.0f) < 0.002f);
        CHECK (juce::roundToInt (paramValue (proc, "u_vco1Wave")) == 2);
        CHECK (juce::roundToInt (paramValue (proc, "u_vco2Wave")) == 1);
        CHECK (juce::roundToInt (paramValue (proc, "u_vco2Range")) == 1);
        // Re-importing replaces rather than duplicates
        CHECK (presets.importEncoreSysex (syx) == 128);
        count = 0;
        for (int i = 0; i < presets.getNumPatches(); ++i)
            if (presets.getPatchName (i).startsWith ("Jup-8 Bank Encore ")) ++count;
        CHECK (count == 128);
        // Not an Encore dump
        const auto junk = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("junk.syx");
        junk.replaceWithData ("\xF0\x41\x10\xF7", 4);
        CHECK (presets.importEncoreSysex (junk) == 0);
        junk.deleteFile();
        // Clean up
        for (int i = presets.getNumPatches(); --i >= 0;)
            if (presets.getPatchName (i).startsWith ("Jup-8 Bank Encore "))
                presets.deleteUserPatch (i);
        presets.loadPatch (0, 0);
    }

    // Audio: arpeggiator on, hold a chord for one second
    proc.apvts.getParameter ("keyMode")->setValueNotifyingHost (0.0f);
    proc.apvts.getParameter ("arpOn")->setValueNotifyingHost (1.0f);
    proc.setRateAndBufferSizeDetails (48000.0, 512);
    proc.prepareToPlay (48000.0, 512);
    juce::AudioBuffer<float> buffer (2, 512);
    float peak = 0.0f;
    bool finite = true;
    for (int block = 0; block < 94; ++block)
    {
        juce::MidiBuffer midi;
        if (block == 0)
            for (int n : { 60, 64, 67 }) midi.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 100), 0);
        buffer.clear();
        proc.processBlock (buffer, midi);
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < 512; ++i)
            {
                const float s = buffer.getSample (ch, i);
                finite = finite && std::isfinite (s);
                peak = std::max (peak, std::abs (s));
            }
    }
    CHECK (finite);
    CHECK (peak > 0.01f && peak < 1.5f);
    std::printf ("peak %.3f, voices %d\n", peak, proc.getActiveVoiceCount());

    std::printf (failures == 0 ? "plugin_smoke: all checks passed\n" : "plugin_smoke: %d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
