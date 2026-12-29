// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "MidiLearn.h"
#include "Parameters.h"

namespace saturn
{

void MidiLearn::init (juce::AudioProcessorValueTreeState& state)
{
    slots.clear();
    for (const auto& d : kPartParams)
        slots.push_back ({ d.id, state.getParameter (juce::String ("u_") + d.id), state.getParameter (juce::String ("l_") + d.id) });
    for (const auto& d : kGlobalParams)
    {
        auto* p = state.getParameter (d.id);
        slots.push_back ({ d.id, p, p });
    }
    for (auto& c : ccToSlot) c.store (-1);
}

int MidiLearn::slotForKey (const juce::String& key) const
{
    for (size_t i = 0; i < slots.size(); ++i)
        if (slots[i].key == key) return (int) i;
    return -1;
}

int MidiLearn::ccForSlot (int slot) const
{
    for (int cc = 0; cc < kNumCCs; ++cc)
        if (ccToSlot[(size_t) cc].load() == slot) return cc;
    return -1;
}

void MidiLearn::clearSlot (int slot)
{
    for (auto& c : ccToSlot)
        if (c.load() == slot) c.store (-1);
    changes.fetch_add (1);
}

void MidiLearn::clearAll()
{
    for (auto& c : ccToSlot) c.store (-1);
    changes.fetch_add (1);
}

bool MidiLearn::handleController (int cc, int value)
{
    if (cc < 0 || cc >= 120) return false; // 120-127 are channel mode messages (all notes off...)

    const int toLearn = armed.load();
    if (toLearn >= 0 && toLearn < (int) slots.size())
    {
        // One CC per slot and one slot per CC.
        for (auto& c : ccToSlot)
            if (c.load() == toLearn) c.store (-1);
        ccToSlot[(size_t) cc].store (toLearn);
        armed.store (-1);
        lastCC.store (cc);
        changes.fetch_add (1);
        return true;
    }

    const int slot = ccToSlot[(size_t) cc].load();
    if (slot < 0 || slot >= (int) slots.size()) return false;

    const auto& s = slots[(size_t) slot];
    auto* p = editPart.load() == 1 ? s.lower : s.upper;
    if (p != nullptr)
        p->setValueNotifyingHost ((float) value / 127.0f);
    return true;
}

juce::ValueTree MidiLearn::toValueTree() const
{
    juce::ValueTree tree (kTreeType);
    for (int cc = 0; cc < kNumCCs; ++cc)
    {
        const int slot = ccToSlot[(size_t) cc].load();
        if (slot >= 0 && slot < (int) slots.size())
        {
            juce::ValueTree m ("Map");
            m.setProperty ("cc", cc, nullptr);
            m.setProperty ("target", slots[(size_t) slot].key, nullptr);
            tree.appendChild (m, nullptr);
        }
    }
    return tree;
}

void MidiLearn::fromValueTree (const juce::ValueTree& tree)
{
    if (! tree.hasType (kTreeType)) return;
    for (auto& c : ccToSlot) c.store (-1);
    for (const auto& m : tree)
    {
        const int cc = m.getProperty ("cc", -1);
        const int slot = slotForKey (m.getProperty ("target").toString());
        if (cc >= 0 && cc < kNumCCs && slot >= 0)
            ccToSlot[(size_t) cc].store (slot);
    }
    changes.fetch_add (1);
}

bool MidiLearn::saveDefault (const juce::File& file) const
{
    if (auto xml = toValueTree().createXml())
    {
        file.getParentDirectory().createDirectory();
        return xml->writeTo (file);
    }
    return false;
}

bool MidiLearn::loadDefault (const juce::File& file)
{
    if (! file.existsAsFile()) return false;
    if (auto xml = juce::parseXML (file))
    {
        fromValueTree (juce::ValueTree::fromXml (*xml));
        return true;
    }
    return false;
}

} // namespace saturn
