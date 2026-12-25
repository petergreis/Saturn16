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
