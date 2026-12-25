// Saturn 16 - 16-voice engine with Whole / Dual / Split key modes.
// No JUCE dependency: the same code is meant to run in the plugin and, later,
// as the voice-assignment logic on the hardware's master board.
#pragma once

#include "Patch.h"
#include "Dsp.h"
#include <array>

namespace saturn
{

enum class KeyMode { Whole = 0, Dual, Split };

constexpr int kNumVoices = 16;
constexpr int kNumParts  = 2;   // 0 = Upper, 1 = Lower

// Per-part values computed once per control block and shared by that part's voices.
struct PartControl
{
    float lfo = 0.0f;           // -1..1
};

struct GlobalControl
{
    float bendSemitones = 0.0f;
    float modWheel      = 0.0f; // 0..1, adds vibrato
    float driftCents    = 3.0f; // analog-style detune spread
};

class Voice
{
public:
    void init (int index, float sampleRate);
    void start (int note, float velocity, int part, uint32_t age);
    void release();
    void kill();

    bool isActive() const  { return env2.active(); }
    bool isGateOn() const  { return gate; }
    int  getNote() const   { return note; }
    int  getPart() const   { return part; }
    uint32_t getAge() const { return age; }

    // Adds this voice's output into left/right.
    void render (float* left, float* right, int numSamples,
                 const Patch& p, const PartControl& pc, const GlobalControl& gc);

private:
    float sampleRate = 48000.0f;
    int index = 0, note = 60, part = 0;
    float velocity = 1.0f;
    bool gate = false;
    uint32_t age = 0;

    OscCore osc1, osc2;
    float osc2Last = 0.0f;
    OnePole hpf;
    Ir3109Filter vcf;
    Envelope env1, env2;
    Rng rng;

    float lfoFade = 1.0f;      // LFO delay ramp, 0..1
    float driftStatic1 = 0.0f, driftStatic2 = 0.0f; // -1..1, fixed per voice
    float driftWalk1 = 0.0f,   driftWalk2 = 0.0f;   // slow random walk
    float panLeft = 0.707f, panRight = 0.707f;
};

class Synth
{
public:
    void prepare (float sampleRate);
    void reset();

    void setPatch (int part, const Patch& p) { patches[(size_t) part] = p; }
    const Patch& getPatch (int part) const   { return patches[(size_t) part]; }

    void setKeyMode (KeyMode m)    { keyMode = m; }
    void setSplitPoint (int note)  { splitPoint = note; }
    void setPitchBend (float semitones) { global.bendSemitones = semitones; }
    void setModWheel (float v)     { global.modWheel = v; }
    void setDrift (float cents)    { global.driftCents = cents; }
    void setSustain (bool on);

    void noteOn (int note, float velocity);
    void noteOff (int note);
    void allNotesOff();

    // Renders (replaces) numSamples into left/right.
    void render (float* left, float* right, int numSamples);

    int activeVoiceCount() const;

private:
    void startVoice (int first, int last, int note, float velocity, int part);
    void updateLfo (int part, int numSamples);

    float sampleRate = 48000.0f;
    std::array<Voice, kNumVoices> voices;
    std::array<Patch, kNumParts> patches;
    std::array<PartControl, kNumParts> partControl;
    GlobalControl global;

    KeyMode keyMode = KeyMode::Whole;
    int splitPoint = 60;
    uint32_t ageCounter = 0;

    // LFO state per part
    std::array<float, kNumParts> lfoPhase {};
    std::array<float, kNumParts> lfoRandom {};
    Rng lfoRng { 0x9e3779b9u };

    bool sustain = false;
    std::array<bool, 128> heldBySustain {};
};

} // namespace saturn
