#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "engine/Synth.h"
#include "Parameters.h"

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

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Init"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState; // on-screen keyboard in the editor

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void updateEngineFromParameters();
    void handleMidi (const juce::MidiMessage& m);

    saturn::Synth synth;

    // Cached raw parameter pointers: [part][param]
    std::array<std::array<std::atomic<float>*, saturn::P::count>, saturn::kNumParts> partParams {};
    std::atomic<float>* keyModeParam = nullptr;
    std::atomic<float>* splitParam   = nullptr;
    std::atomic<float>* driftParam   = nullptr;
    std::atomic<float>* volumeParam  = nullptr;

    juce::SmoothedValue<float> outputGain;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Saturn16Processor)
};
