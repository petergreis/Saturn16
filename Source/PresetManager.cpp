// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "PresetManager.h"
#include "Parameters.h"
#include "EncoreJP8.h"

namespace saturn
{

namespace
{
    // Factory patches: only the values that differ from the defaults are listed.
    // Values are in parameter units (choices are indices, times in seconds).
    struct FactoryPatch
    {
        const char* name;
        std::vector<std::pair<const char*, float>> values;
    };

    const std::vector<FactoryPatch>& factoryPatches()
    {
        static const std::vector<FactoryPatch> patches =
        {
            { "Init", {} },
            { "Saturn Brass", {
                { "vco1Wave", 1 }, { "vco2Wave", 1 }, { "vco2Fine", 8 }, { "mix", 0.5f },
                { "vcfCutoff", 0.38f }, { "resonance", 0.15f }, { "vcfEnvMod", 0.45f },
                { "env1Attack", 0.12f }, { "env1Decay", 0.9f }, { "env1Sustain", 0.45f }, { "env1Release", 0.35f },
                { "env2Attack", 0.06f }, { "env2Decay", 1.0f }, { "env2Sustain", 0.85f }, { "env2Release", 0.4f },
                { "vcoLfoMod", 0.02f }, { "lfoRate", 5.5f }, { "lfoDelay", 0.6f } } },
            { "Silk Pad", {
                { "vco1Wave", 2 }, { "vco2Wave", 2 }, { "vco2Fine", -6 }, { "pwmSource", 0 }, { "pwmAmount", 0.6f },
                { "lfoRate", 0.7f }, { "vcfCutoff", 0.5f }, { "resonance", 0.2f }, { "vcfEnvMod", 0.15f },
                { "hpfCutoff", 0.15f },
                { "env1Attack", 1.6f }, { "env1Decay", 3.0f }, { "env1Sustain", 0.6f }, { "env1Release", 2.5f },
                { "env2Attack", 1.2f }, { "env2Decay", 2.0f }, { "env2Sustain", 0.9f }, { "env2Release", 3.0f } } },
            { "Sync Lead", {
                { "vco1Wave", 1 }, { "vco2Wave", 1 }, { "sync", 1 }, { "vco2Range", 2 }, { "mix", 0.85f },
                { "modTarget", 2 }, { "vcoEnvMod", 0.25f },
                { "vcfCutoff", 0.62f }, { "resonance", 0.25f }, { "vcfEnvMod", 0.2f },
                { "env1Attack", 0.003f }, { "env1Decay", 0.7f }, { "env1Sustain", 0.0f }, { "env1Release", 0.3f },
                { "env2Attack", 0.003f }, { "env2Decay", 0.5f }, { "env2Sustain", 0.9f }, { "env2Release", 0.25f },
                { "vcoLfoMod", 0.03f }, { "lfoDelay", 0.8f } } },
            { "Cross Mod Bell", {
                { "vco1Wave", 0 }, { "vco2Wave", 0 }, { "vco2Range", 3 }, { "crossMod", 0.55f }, { "mix", 0.0f },
                { "vcfCutoff", 0.78f }, { "resonance", 0.0f }, { "vcfEnvMod", 0.1f },
                { "env1Attack", 0.001f }, { "env1Decay", 1.5f }, { "env1Sustain", 0.0f }, { "env1Release", 1.5f },
                { "env2Attack", 0.001f }, { "env2Decay", 2.5f }, { "env2Sustain", 0.0f }, { "env2Release", 2.0f },
                { "env2KeyFol", 1 } } },
            { "Deep Bass", {
                { "vco1Wave", 1 }, { "vco1Range", 0 }, { "vco2Wave", 2 }, { "vco2Range", 0 }, { "vco2Fine", 4 },
                { "pwmAmount", 0.3f }, { "mix", 0.45f },
                { "vcfCutoff", 0.3f }, { "resonance", 0.3f }, { "vcfEnvMod", 0.35f }, { "keyFollow", 0.5f },
                { "env1Attack", 0.001f }, { "env1Decay", 0.35f }, { "env1Sustain", 0.1f }, { "env1Release", 0.15f },
                { "env2Attack", 0.001f }, { "env2Decay", 0.6f }, { "env2Sustain", 0.8f }, { "env2Release", 0.12f } } },
            { "String Ensemble", {
                { "vco1Wave", 1 }, { "vco2Wave", 1 }, { "vco2Fine", 12 }, { "mix", 0.5f },
                { "hpfCutoff", 0.3f }, { "vcfCutoff", 0.62f }, { "resonance", 0.05f }, { "vcfEnvMod", 0.05f },
                { "vcoLfoMod", 0.025f }, { "lfoRate", 5.0f }, { "lfoDelay", 1.0f },
                { "env2Attack", 0.6f }, { "env2Decay", 1.0f }, { "env2Sustain", 0.95f }, { "env2Release", 1.4f } } },
            { "Resonant Pluck", {
                { "vco1Wave", 1 }, { "vco2Wave", 2 }, { "vco2Range", 2 }, { "mix", 0.3f },
                { "vcfCutoff", 0.25f }, { "resonance", 0.6f }, { "vcfEnvMod", 0.55f },
                { "env1Attack", 0.001f }, { "env1Decay", 0.28f }, { "env1Sustain", 0.0f }, { "env1Release", 0.25f },
                { "env2Attack", 0.001f }, { "env2Decay", 0.9f }, { "env2Sustain", 0.0f }, { "env2Release", 0.4f },
                { "env1KeyFol", 1 } } },
            { "Hollow Square", {
                { "vco1Wave", 3 }, { "vco2Wave", 0 }, { "vco2Range", 2 }, { "mix", 0.3f }, { "slope24", 0 },
                { "vcfCutoff", 0.55f }, { "resonance", 0.25f }, { "vcfEnvMod", 0.1f } } },
            { "Noise Sweep", {
                { "vco2Wave", 3 }, { "mix", 1.0f }, { "vcfCutoff", 0.2f }, { "resonance", 0.8f },
                { "vcfEnvMod", 0.6f }, { "vcfLfoMod", 0.1f }, { "lfoRate", 0.3f },
                { "env1Attack", 3.5f }, { "env1Decay", 6.0f }, { "env1Sustain", 0.3f }, { "env1Release", 4.0f },
                { "env2Attack", 2.0f }, { "env2Decay", 4.0f }, { "env2Sustain", 0.8f }, { "env2Release", 4.0f } } },
            { "Arp Sequence", {
                { "vco1Wave", 2 }, { "vco2Wave", 1 }, { "vco2Fine", 5 }, { "pwmAmount", 0.4f },
                { "vcfCutoff", 0.35f }, { "resonance", 0.45f }, { "vcfEnvMod", 0.4f },
                { "env1Attack", 0.001f }, { "env1Decay", 0.18f }, { "env1Sustain", 0.0f }, { "env1Release", 0.12f },
                { "env2Attack", 0.001f }, { "env2Decay", 0.25f }, { "env2Sustain", 0.2f }, { "env2Release", 0.15f } } },
            { "Organ Drawbars", {
                { "vco1Wave", 3 }, { "vco2Wave", 0 }, { "vco2Range", 2 }, { "mix", 0.45f }, { "slope24", 0 },
                { "vcfCutoff", 0.7f }, { "resonance", 0.0f }, { "vcfEnvMod", 0.0f },
                { "env2Attack", 0.005f }, { "env2Decay", 0.1f }, { "env2Sustain", 1.0f }, { "env2Release", 0.05f } } },
            { "Inverse Sweep", {
                { "vco1Wave", 1 }, { "vco2Wave", 1 }, { "vco2Fine", -10 },
                { "vcfCutoff", 0.75f }, { "resonance", 0.5f }, { "vcfEnvMod", 0.35f }, { "env1Invert", 1 },
                { "env1Attack", 1.0f }, { "env1Decay", 2.0f }, { "env1Sustain", 0.5f }, { "env1Release", 1.0f },
                { "env2Attack", 0.3f }, { "env2Sustain", 0.9f }, { "env2Release", 1.0f } } },
        };
        return patches;
    }
}

//==============================================================================
PresetManager::PresetManager (juce::AudioProcessorValueTreeState& s) : state (s)
{
    factoryCount = (int) factoryPatches().size();
    refreshUserPatches();
}

juce::File PresetManager::getUserFolder() const
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Saturn 16");
}

void PresetManager::refreshUserPatches()
{
    userPatches = getPatchFolder().findChildFiles (juce::File::findFiles, false, juce::String ("*") + kPatchExtension);
    std::sort (userPatches.begin(), userPatches.end(),
               [] (const juce::File& a, const juce::File& b) { return a.getFileName().compareNatural (b.getFileName()) < 0; });

    // The list order changes when patches are added, renamed or deleted (also outside the
    // plugin), so re-find each part's user patch by name.
    for (int part = 0; part < 2; ++part)
    {
        const int index = getCurrentIndex (part);
        if (index < factoryCount) continue; // factory patch, or not in the library
        const auto name = getCurrentPatchName (part);
        const int u = userPatches.indexOf (getPatchFolder().getChildFile (name + kPatchExtension));
        setCurrent (part, u >= 0 ? factoryCount + u : -1, name);
    }
}

juce::String PresetManager::getPatchName (int index) const
{
    if (index < 0) return {};
    if (index < factoryCount) return factoryPatches()[(size_t) index].name;
    const int u = index - factoryCount;
    return u < userPatches.size() ? userPatches[u].getFileNameWithoutExtension() : juce::String();
}

void PresetManager::applyValues (int part, const std::map<juce::String, float>& values)
{
    for (const auto& d : kPartParams)
    {
        if (auto* p = state.getParameter (prefix (part) + d.id))
        {
            const auto it = values.find (d.id);
            const float normalised = it != values.end() ? p->convertTo0to1 (it->second) : p->getDefaultValue();
            p->beginChangeGesture();
            p->setValueNotifyingHost (normalised);
            p->endChangeGesture();
        }
    }
}

void PresetManager::setCurrent (int part, int index, const juce::String& name)
{
    state.state.setProperty ("patchIndex" + juce::String (part), index, nullptr);
    state.state.setProperty ("patchName" + juce::String (part), name, nullptr);
}

void PresetManager::loadPatch (int part, int index)
{
    if (index < 0 || index >= getNumPatches()) return;

    std::map<juce::String, float> values;
    if (index < factoryCount)
    {
        for (const auto& [id, v] : factoryPatches()[(size_t) index].values)
            values[id] = v;
    }
    else
    {
        if (auto xml = juce::parseXML (userPatches[index - factoryCount]))
            for (auto* e : xml->getChildWithTagNameIterator ("Param"))
                values[e->getStringAttribute ("id")] = (float) e->getDoubleAttribute ("value");
    }
    applyValues (part, values);
    setCurrent (part, index, getPatchName (index));
}

void PresetManager::stepPatch (int part, int delta)
{
    const int n = getNumPatches();
    if (n == 0) return;
    const int current = getCurrentIndex (part);
    loadPatch (part, ((current < 0 ? 0 : current) + delta + n) % n);
}

void PresetManager::initPatch (int part) { loadPatch (part, 0); }

bool PresetManager::saveUserPatch (int part, const juce::String& name)
{
    const auto safeName = juce::File::createLegalFileName (name.trim());
    if (safeName.isEmpty()) return false;

    juce::XmlElement xml ("SaturnPatch");
    xml.setAttribute ("name", safeName);
    xml.setAttribute ("version", 1);
    for (const auto& d : kPartParams)
    {
        if (auto* p = state.getParameter (prefix (part) + d.id))
        {
            auto* e = xml.createNewChildElement ("Param");
            e->setAttribute ("id", d.id);
            e->setAttribute ("value", (double) p->convertFrom0to1 (p->getValue()));
        }
    }

    getPatchFolder().createDirectory();
    const auto file = getPatchFolder().getChildFile (safeName + kPatchExtension);
    if (! xml.writeTo (file)) return false;

    setCurrent (part, factoryCount, safeName); // any user index: refresh finds the real one
    refreshUserPatches();
    return true;
}

juce::File PresetManager::getUserPatchFile (int index) const
{
    const int u = index - factoryCount;
    return (u >= 0 && u < userPatches.size()) ? userPatches[u] : juce::File();
}

PresetManager::Result PresetManager::renameUserPatch (int index, const juce::String& newName)
{
    const auto file = getUserPatchFile (index);
    if (file == juce::File()) return Result::notUserPatch;

    const auto safeName = juce::File::createLegalFileName (newName.trim());
    if (safeName.isEmpty()) return Result::invalidName;

    const auto oldName = file.getFileNameWithoutExtension();
    if (safeName == oldName) return Result::ok;

    const auto target = getPatchFolder().getChildFile (safeName + kPatchExtension);
    // A case-only rename is allowed (same file on case-insensitive disks).
    if (target.existsAsFile() && ! safeName.equalsIgnoreCase (oldName)) return Result::nameTaken;

    // Update the name stored inside the file, then rename the file itself.
    if (auto xml = juce::parseXML (file))
    {
        xml->setAttribute ("name", safeName);
        if (! xml->writeTo (file)) return Result::fileError;
    }
    if (safeName.equalsIgnoreCase (oldName))
    {
        // Case-only rename: go through a temporary name, because on case-insensitive disks
        // the "target" is the same file and moveFileTo would delete it first.
        const auto temp = file.getNonexistentSibling();
        if (! file.moveFileTo (temp) || ! temp.moveFileTo (target)) return Result::fileError;
    }
    else if (! file.moveFileTo (target))
    {
        return Result::fileError;
    }

    for (int part = 0; part < 2; ++part)   // parts using this patch follow the new name
        if (getCurrentIndex (part) >= factoryCount && getCurrentPatchName (part) == oldName)
            setCurrent (part, getCurrentIndex (part), safeName);
    refreshUserPatches();
    return Result::ok;
}

PresetManager::Result PresetManager::deleteUserPatch (int index)
{
    const auto file = getUserPatchFile (index);
    if (file == juce::File()) return Result::notUserPatch;

    const auto name = file.getFileNameWithoutExtension();
    if (! file.moveToTrash() && ! file.deleteFile()) return Result::fileError;

    for (int part = 0; part < 2; ++part)   // parts using it keep their sound but leave the library
        if (getCurrentIndex (part) >= factoryCount && getCurrentPatchName (part) == name)
            setCurrent (part, -1, name);
    refreshUserPatches();
    return Result::ok;
}

bool PresetManager::writePatchFile (const juce::String& name, const std::map<juce::String, float>& values)
{
    juce::XmlElement xml ("SaturnPatch");
    xml.setAttribute ("name", name);
    xml.setAttribute ("version", 1);
    for (const auto& d : kPartParams)
    {
        const auto it = values.find (d.id);
        auto* e = xml.createNewChildElement ("Param");
        e->setAttribute ("id", d.id);
        e->setAttribute ("value", (double) (it != values.end() ? it->second : d.def));
    }
    getPatchFolder().createDirectory();
    return xml.writeTo (getPatchFolder().getChildFile (name + kPatchExtension));
}

int PresetManager::importEncoreSysex (const juce::File& file)
{
    juce::MemoryBlock data;
    if (! file.loadFileAsData (data)) return 0;

    const auto patches = encore::parseSysex (static_cast<const uint8_t*> (data.getData()), data.getSize());
    const auto base = juce::File::createLegalFileName (file.getFileNameWithoutExtension()).trim();
    int count = 0;
    for (const auto& p : patches)
    {
        std::map<juce::String, float> values;
        for (const auto& [id, v] : p.values)
            values[juce::String (id)] = v;
        const auto name = base + " " + juce::String (p.number + 1).paddedLeft ('0', 3);
        if (writePatchFile (name, values)) ++count;
    }
    if (count > 0) refreshUserPatches();
    return count;
}

int PresetManager::getCurrentIndex (int part) const
{
    return (int) state.state.getProperty ("patchIndex" + juce::String (part), 0); // 0 = Init
}

juce::String PresetManager::getCurrentPatchName (int part) const
{
    return state.state.getProperty ("patchName" + juce::String (part), "Init").toString();
}

bool PresetManager::savePerformance (const juce::File& file)
{
    if (auto xml = state.copyState().createXml())
    {
        file.getParentDirectory().createDirectory();
        return xml->writeTo (file);
    }
    return false;
}

bool PresetManager::loadPerformance (const juce::File& file)
{
    if (auto xml = juce::parseXML (file))
    {
        if (xml->hasTagName (state.state.getType()))
        {
            state.replaceState (juce::ValueTree::fromXml (*xml));
            return true;
        }
    }
    return false;
}

} // namespace saturn
