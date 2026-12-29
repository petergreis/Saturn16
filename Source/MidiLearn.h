// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
// Saturn 16 - MIDI learn: maps MIDI CC numbers to panel controls.
//
// A mapping targets a panel *slot* (for example "vcfCutoff"), not a fixed parameter: for
// sound parameters the CC edits the part the PANEL switch selects (Upper or Lower), like
// the Jupiter-8's panel. Performance parameters (key mode, arpeggiator...) have one target.
// CCs are omni (any MIDI channel). Learning and CC handling are lock-free: the editor arms
// a slot from the message thread, the audio thread assigns the next CC that arrives.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>

namespace saturn
{

class MidiLearn
{
public:
    static constexpr int kNumCCs = 128;

    struct Slot
    {
        juce::String key;                       // part-parameter suffix or global id
        juce::RangedAudioParameter* upper = nullptr;
        juce::RangedAudioParameter* lower = nullptr; // same as upper for global parameters
    };

    void init (juce::AudioProcessorValueTreeState& state);

    int getNumSlots() const { return (int) slots.size(); }
    int slotForKey (const juce::String& key) const;
    const Slot& getSlot (int index) const { return slots[(size_t) index]; }

    // Editor side (message thread)
    void arm (int slot)         { armed.store (slot); }
    void disarm()               { armed.store (-1); }
    int getArmedSlot() const    { return armed.load(); }
    int ccForSlot (int slot) const;
    void clearSlot (int slot);
    void clearAll();
    void setEditPart (int part) { editPart.store (part); }
    uint32_t getChangeCount() const { return changes.load(); }
    int getLastLearnedCC() const { return lastCC.load(); }

    // Audio thread: returns true if the CC was used for learning or a mapping.
    bool handleController (int cc, int value);

    // Persistence (by slot key, so it survives parameter list changes)
    juce::ValueTree toValueTree() const;
    void fromValueTree (const juce::ValueTree& tree);
    bool saveDefault (const juce::File& file) const;
    bool loadDefault (const juce::File& file);

    static constexpr const char* kTreeType = "MidiMap";

private:
    std::vector<Slot> slots;
    std::array<std::atomic<int>, kNumCCs> ccToSlot {};
    std::atomic<int> armed { -1 };
    std::atomic<int> editPart { 0 };
    std::atomic<int> lastCC { -1 };
    std::atomic<uint32_t> changes { 0 };
};

} // namespace saturn
