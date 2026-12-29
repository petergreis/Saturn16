// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "engine/Synth.h"
#include "Parameters.h"
#include "PresetManager.h"
#include "MidiLearn.h"

class Saturn16Processor : public juce::AudioProcessor
{
public:
    Saturn16Processor();
    ~Saturn16Processor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    // DAW program list = the patch library, loaded into the Upper part.
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState; // on-screen keyboard in the editor
    saturn::PresetManager presets { apvts };
    saturn::MidiLearn midiLearn;
    juce::File getMidiMapFile() const { return presets.getUserFolder().getChildFile ("MIDI Map.xml"); }

    int getActiveVoiceCount() const { return activeVoices.load(); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void updateEngineFromParameters();
    void handleMidi (const juce::MidiMessage& m);

    saturn::Synth synth;

    // Cached raw parameter pointers
    std::array<std::array<std::atomic<float>*, saturn::P::count>, saturn::kNumParts> partParams {};
    std::array<std::atomic<float>*, saturn::G::count> globalParams {};

    juce::SmoothedValue<float> outputGain;
    std::atomic<int> activeVoices { 0 };
    bool hqActive = true;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Saturn16Processor)
};
