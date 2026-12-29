// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
// Saturn 16 - patch and performance memories.
//  * A patch is one part's sound (all per-part parameters).
//  * A performance is everything: both patches plus the global settings.
// Factory patches are built in; user patches and performances are XML files in
//   macOS:   ~/Library/Application Support/Saturn 16/
//   Windows: %APPDATA%/Saturn 16
//   Linux:   ~/.config/Saturn 16/
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <map>

namespace saturn
{

class PresetManager
{
public:
    explicit PresetManager (juce::AudioProcessorValueTreeState& state);

    // Patch library: factory patches first, then user patches (sorted by name).
    int getNumPatches() const { return factoryCount + userPatches.size(); }
    juce::String getPatchName (int index) const;
    bool isFactory (int index) const { return index < factoryCount; }

    void loadPatch (int part, int index);
    void stepPatch (int part, int delta);
    void initPatch (int part);
    bool saveUserPatch (int part, const juce::String& name);

    // User patch management. Index = library index (factory patches cannot be changed).
    // Rename fails if the name is empty or already taken; delete moves the file to the Trash.
    enum class Result { ok, invalidName, nameTaken, notUserPatch, fileError };
    Result renameUserPatch (int index, const juce::String& newName);
    Result deleteUserPatch (int index);
    juce::File getUserPatchFile (int index) const;

    // Imports every patch of an Encore JP8MK (Jupiter-8 MIDI retrofit) .syx dump as user
    // patches named "<file name> 001" ... Re-importing the same file replaces those patches.
    // Returns the number of patches imported (0 if the file is not an Encore JP-8 dump).
    int importEncoreSysex (const juce::File& file);

    int getCurrentIndex (int part) const;
    juce::String getCurrentPatchName (int part) const;

    // Performances (whole-instrument snapshots)
    bool savePerformance (const juce::File& file);
    bool loadPerformance (const juce::File& file);

    juce::File getUserFolder() const;
    juce::File getPatchFolder() const       { return getUserFolder().getChildFile ("Patches"); }
    juce::File getPerformanceFolder() const { return getUserFolder().getChildFile ("Performances"); }
    void refreshUserPatches();

    static constexpr const char* kPatchExtension = ".s16patch";
    static constexpr const char* kPerformanceExtension = ".s16perf";

private:
    void applyValues (int part, const std::map<juce::String, float>& values);
    void setCurrent (int part, int index, const juce::String& name);
    bool writePatchFile (const juce::String& name, const std::map<juce::String, float>& values);
    static juce::String prefix (int part) { return part == 0 ? "u_" : "l_"; }

    juce::AudioProcessorValueTreeState& state;
    int factoryCount = 0;
    juce::Array<juce::File> userPatches;
};

} // namespace saturn
