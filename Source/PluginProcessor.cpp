#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    const char* kPartPrefix[saturn::kNumParts] = { "u_", "l_" };
    const char* kPartName[saturn::kNumParts]   = { "Upper ", "Lower " };
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout Saturn16Processor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const int version = 1;

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "keyMode", version }, "Key Mode",
        juce::StringArray { "Whole", "Dual", "Split" }, 0));
    layout.add (std::make_unique<juce::AudioParameterInt> (
        juce::ParameterID { "splitPoint", version }, "Split Point", 24, 96, 60));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "drift", version }, "Analog Drift",
        juce::NormalisableRange<float> (0.0f, 20.0f), 3.0f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "volume", version }, "Master Volume",
        juce::NormalisableRange<float> (-60.0f, 6.0f), -6.0f));

    for (int part = 0; part < saturn::kNumParts; ++part)
    {
        auto group = std::make_unique<juce::AudioProcessorParameterGroup> (
            part == 0 ? "upper" : "lower", part == 0 ? "Upper" : "Lower", " | ");

        for (const auto& d : saturn::kPartParams)
        {
            const juce::ParameterID id { juce::String (kPartPrefix[part]) + d.id, version };
            const juce::String name = juce::String (kPartName[part]) + d.name;

            switch (d.kind)
            {
                case saturn::Kind::Float:
                {
                    juce::NormalisableRange<float> range (d.min, d.max);
                    if (d.skewCentre > 0.0f)
                        range.setSkewForCentre (d.skewCentre);
                    group->addChild (std::make_unique<juce::AudioParameterFloat> (id, name, range, d.def));
                    break;
                }
                case saturn::Kind::Choice:
                    group->addChild (std::make_unique<juce::AudioParameterChoice> (
                        id, name, juce::StringArray::fromTokens (d.choices, "|", ""), (int) d.def));
                    break;
                case saturn::Kind::Bool:
                    group->addChild (std::make_unique<juce::AudioParameterBool> (id, name, d.def > 0.5f));
                    break;
            }
        }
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

    keyModeParam = apvts.getRawParameterValue ("keyMode");
    splitParam   = apvts.getRawParameterValue ("splitPoint");
    driftParam   = apvts.getRawParameterValue ("drift");
    volumeParam  = apvts.getRawParameterValue ("volume");
}

bool Saturn16Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void Saturn16Processor::prepareToPlay (double sampleRate, int)
{
    synth.prepare ((float) sampleRate);
    outputGain.reset (sampleRate, 0.05);
    outputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (volumeParam->load()));
}

void Saturn16Processor::updateEngineFromParameters()
{
    for (int part = 0; part < saturn::kNumParts; ++part)
    {
        float values[saturn::P::count];
        for (int p = 0; p < saturn::P::count; ++p)
            values[p] = partParams[(size_t) part][(size_t) p]->load();
        synth.setPatch (part, saturn::patchFromValues (values));
    }

    synth.setKeyMode ((saturn::KeyMode) (int) keyModeParam->load());
    synth.setSplitPoint ((int) splitParam->load());
    synth.setDrift (driftParam->load());
    outputGain.setTargetValue (juce::Decibels::decibelsToGain (volumeParam->load()));
}

void Saturn16Processor::handleMidi (const juce::MidiMessage& m)
{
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
    else if (m.isAllNotesOff() || m.isAllSoundOff())
        synth.allNotesOff();
}

void Saturn16Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    updateEngineFromParameters();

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
        const float g = outputGain.getNextValue();
        left[i]  *= g;
        right[i] *= g;
    }
}

//==============================================================================
juce::AudioProcessorEditor* Saturn16Processor::createEditor()
{
    // Functional editor with an on-screen keyboard; the full Saturn 16 panel comes later.
    return new Saturn16Editor (*this);
}

void Saturn16Processor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void Saturn16Processor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new Saturn16Processor();
}
