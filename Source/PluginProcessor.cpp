// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    const char* kPartPrefix[saturn::kNumParts] = { "u_", "l_" };
    const char* kPartName[saturn::kNumParts]   = { "Upper ", "Lower " };

    std::unique_ptr<juce::RangedAudioParameter> makeParameter (const saturn::ParamDesc& d,
                                                                const juce::String& id, const juce::String& name)
    {
        const juce::ParameterID pid { id, 1 };
        switch (d.kind)
        {
            case saturn::Kind::Float:
            {
                juce::NormalisableRange<float> range (d.min, d.max);
                if (d.skewCentre > 0.0f)
                    range.setSkewForCentre (d.skewCentre);
                return std::make_unique<juce::AudioParameterFloat> (pid, name, range, d.def);
            }
            case saturn::Kind::Int:
                return std::make_unique<juce::AudioParameterInt> (pid, name, (int) d.min, (int) d.max, (int) d.def);
            case saturn::Kind::Choice:
                return std::make_unique<juce::AudioParameterChoice> (
                    pid, name, juce::StringArray::fromTokens (d.choices, "|", ""), (int) d.def);
            case saturn::Kind::Bool:
                return std::make_unique<juce::AudioParameterBool> (pid, name, d.def > 0.5f);
        }
        return {};
    }
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout Saturn16Processor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto global = std::make_unique<juce::AudioProcessorParameterGroup> ("global", "Global", " | ");
    for (const auto& d : saturn::kGlobalParams)
        global->addChild (makeParameter (d, d.id, d.name));
    layout.add (std::move (global));

    for (int part = 0; part < saturn::kNumParts; ++part)
    {
        auto group = std::make_unique<juce::AudioProcessorParameterGroup> (
            part == 0 ? "upper" : "lower", part == 0 ? "Upper" : "Lower", " | ");
        for (const auto& d : saturn::kPartParams)
            group->addChild (makeParameter (d, juce::String (kPartPrefix[part]) + d.id,
                                            juce::String (kPartName[part]) + d.name));
        layout.add (std::move (group));
    }
    return layout;
}

//==============================================================================
Saturn16Processor::Saturn16Processor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Saturn16", createLayout())
{
    for (int part = 0; part < saturn::kNumParts; ++part)
        for (int p = 0; p < saturn::P::count; ++p)
            partParams[(size_t) part][(size_t) p] =
                apvts.getRawParameterValue (juce::String (kPartPrefix[part]) + saturn::kPartParams[p].id);

    for (int g = 0; g < saturn::G::count; ++g)
        globalParams[(size_t) g] = apvts.getRawParameterValue (saturn::kGlobalParams[g].id);

    // MIDI learn: start from the user's default map; a saved project overrides it.
    midiLearn.init (apvts);
    midiLearn.loadDefault (getMidiMapFile());
}

bool Saturn16Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void Saturn16Processor::prepareToPlay (double sampleRate, int)
{
    hqActive = globalParams[saturn::G::hq]->load() > 0.5f;
    synth.setOversampling (hqActive);
    synth.prepare ((float) sampleRate);
    outputGain.reset (sampleRate, 0.05);
    outputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (globalParams[saturn::G::volume]->load()));
}

void Saturn16Processor::updateEngineFromParameters()
{
    using namespace saturn;
    for (int part = 0; part < kNumParts; ++part)
    {
        float values[P::count];
        for (int p = 0; p < P::count; ++p)
            values[p] = partParams[(size_t) part][(size_t) p]->load();
        synth.setPatch (part, patchFromValues (values));
    }

    auto g = [this] (int index) { return globalParams[(size_t) index]->load(); };
    auto gi = [&g] (int index) { return juce::roundToInt (g (index)); };

    synth.setKeyMode ((KeyMode) gi (G::keyMode));
    synth.setSplitPoint (gi (G::splitPoint));
    synth.setDrift (g (G::drift));
    synth.setUnison (gi (G::unisonVoices), g (G::unisonDetune));
    synth.setGlide (g (G::glide));
    synth.setExpression ({ g (G::velToVcf), g (G::velToVca), g (G::atToVcf), g (G::atToVca), g (G::atToVibrato) });

    // Oversampling can only change between blocks with a re-prepare.
    const bool hq = g (G::hq) > 0.5f;
    if (hq != hqActive)
    {
        hqActive = hq;
        synth.setOversampling (hq);
        synth.prepare ((float) getSampleRate());
    }

    auto& arp = synth.getArpeggiator();
    arp.setMode ((Arpeggiator::Mode) gi (G::arpMode));
    arp.setRange (gi (G::arpRange) + 1);
    arp.setRateHz (g (G::arpRate));
    arp.setClock ((Arpeggiator::Clock) gi (G::arpClock));
    arp.setBeatsPerStep (kArpDivisionBeats[juce::jlimit (0, 5, gi (G::arpDivision))]);
    arp.setHold (g (G::arpHold) > 0.5f);
    synth.setArpeggiatorEnabled (g (G::arpOn) > 0.5f);

    outputGain.setTargetValue (juce::Decibels::decibelsToGain (g (G::volume)));
}

void Saturn16Processor::handleMidi (const juce::MidiMessage& m)
{
    // Learned controllers take priority over the built-in CC handling below.
    if (m.isController() && midiLearn.handleController (m.getControllerNumber(), m.getControllerValue()))
        return;

    if (m.isNoteOn())
        synth.noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())
        synth.noteOff (m.getNoteNumber());
    else if (m.isPitchWheel())
        synth.setPitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f * 2.0f);
    else if (m.isControllerOfType (1))
        synth.setModWheel ((float) m.getControllerValue() / 127.0f);
    else if (m.isSustainPedalOn())
        synth.setSustain (true);
    else if (m.isSustainPedalOff())
        synth.setSustain (false);
    else if (m.isChannelPressure())
        synth.setChannelPressure ((float) m.getChannelPressureValue() / 127.0f);
    else if (m.isAftertouch())
        synth.setPolyPressure (m.getNoteNumber(), (float) m.getAfterTouchValue() / 127.0f);
    else if (m.isMidiClock())
        synth.midiClockTick();
    else if (m.isMidiStart())
        synth.midiStart();
    else if (m.isAllNotesOff() || m.isAllSoundOff())
        synth.allNotesOff();
}

void Saturn16Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    updateEngineFromParameters();

    // Host transport for the tempo-synced arpeggiator
    if (auto* head = getPlayHead())
    {
        if (auto pos = head->getPosition())
        {
            const double bpm = pos->getBpm().orFallback (120.0);
            const double ppq = pos->getPpqPosition().orFallback (0.0);
            synth.setHostPosition (bpm, ppq, pos->getIsPlaying());
        }
    }

    // Merge notes played on the on-screen keyboard into the incoming MIDI.
    keyboardState.processNextMidiBuffer (midi, 0, buffer.getNumSamples(), true);

    auto* left  = buffer.getWritePointer (0);
    auto* right = buffer.getWritePointer (1);
    const int numSamples = buffer.getNumSamples();

    // Render in slices between MIDI events so timing is sample-accurate.
    int position = 0;
    for (const auto metadata : midi)
    {
        const int eventPos = juce::jlimit (0, numSamples, metadata.samplePosition);
        if (eventPos > position)
        {
            synth.render (left + position, right + position, eventPos - position);
            position = eventPos;
        }
        handleMidi (metadata.getMessage());
    }
    if (position < numSamples)
        synth.render (left + position, right + position, numSamples - position);

    for (int i = 0; i < numSamples; ++i)
    {
        const float gain = outputGain.getNextValue();
        left[i]  *= gain;
        right[i] *= gain;
    }

    activeVoices.store (synth.activeVoiceCount());
}

//==============================================================================
int Saturn16Processor::getNumPrograms()                    { return juce::jmax (1, presets.getNumPatches()); }
int Saturn16Processor::getCurrentProgram()                 { return juce::jmax (0, presets.getCurrentIndex (0)); }
void Saturn16Processor::setCurrentProgram (int index)      { presets.loadPatch (0, index); }
const juce::String Saturn16Processor::getProgramName (int index) { return presets.getPatchName (index); }

//==============================================================================
juce::AudioProcessorEditor* Saturn16Processor::createEditor()
{
    return new Saturn16Editor (*this);
}

void Saturn16Processor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.removeChild (state.getChildWithName (saturn::MidiLearn::kTreeType), nullptr);
    state.appendChild (midiLearn.toValueTree(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void Saturn16Processor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            const auto map = apvts.state.getChildWithName (saturn::MidiLearn::kTreeType);
            if (map.isValid())
                midiLearn.fromValueTree (map);
        }
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new Saturn16Processor();
}
