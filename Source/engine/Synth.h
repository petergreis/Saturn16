// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
// Saturn 16 - 16-voice engine: key modes, unison, portamento, expression,
// arpeggiator and 2x oversampling.
// No JUCE dependency: the same code is meant to run in the plugin and, later,
// as the voice-assignment logic on the hardware's master board.
#pragma once

#include "Patch.h"
#include "Dsp.h"
#include "Arpeggiator.h"
#include <array>

namespace saturn
{

enum class KeyMode { Whole = 0, Dual, Split, Unison };

constexpr int kNumVoices = 16;
constexpr int kNumParts  = 2;   // 0 = Upper, 1 = Lower

// How velocity and aftertouch are routed (all 0..1).
struct Expression
{
    float velToVcf = 0.0f;
    float velToVca = 0.4f;
    float atToVcf  = 0.0f;
    float atToVca  = 0.0f;
    float atToVibrato = 0.0f;
};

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
    float pressure      = 0.0f; // channel aftertouch 0..1
    float glideSeconds  = 0.0f; // portamento time
    Expression expression;
};

// Receives voice-level events; used by the hardware bus encoder and for testing.
struct VoiceEventSink
{
    virtual ~VoiceEventSink() = default;
    // fromNote: note to glide from (portamento), or -1 for none
    virtual void voiceStarted (int voice, int note, float velocity, int part, float detuneSemitones, float fromNote) = 0;
    virtual void voiceReleased (int voice) = 0;
};

class Voice
{
public:
    void init (int index, float sampleRate);
    void start (int note, float velocity, int part, uint32_t age, float fromNote, float detuneSemitones);
    void release();
    void kill();
    // Control-only mode (hardware master): advances ENV-2 so voice allocation knows when the
    // voice has gone idle, without rendering audio.
    void advanceControl (int numSamples, const Patch& p);

    bool isActive() const  { return env2.active(); }
    bool isGateOn() const  { return gate; }
    int  getNote() const   { return note; }
    int  getPart() const   { return part; }
    uint32_t getAge() const { return age; }
    void setPolyPressure (float p) { polyPressure = p; }

    // Adds this voice's output into left/right.
    void render (float* left, float* right, int numSamples,
                 const Patch& p, const PartControl& pc, const GlobalControl& gc);

private:
    float sampleRate = 96000.0f;
    int index = 0, note = 60, part = 0;
    float velocity = 1.0f;
    bool gate = false;
    uint32_t age = 0;

    float pitchNote = 60.0f;    // current (gliding) pitch
    float detune = 0.0f;        // unison detune, semitones
    float polyPressure = 0.0f;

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

    void setKeyMode (KeyMode m);
    void setSplitPoint (int note)  { splitPoint = note; }
    void setPitchBend (float semitones) { global.bendSemitones = semitones; }
    void setModWheel (float v)     { global.modWheel = v; }
    void setDrift (float cents)    { global.driftCents = cents; }
    void setGlide (float seconds)  { global.glideSeconds = seconds; }
    void setExpression (const Expression& e) { global.expression = e; }
    void setChannelPressure (float v) { global.pressure = v; }
    void setPolyPressure (int note, float v);
    void setUnison (int numVoices, float detuneCents) { unisonVoices = std::clamp (numVoices, 1, kNumVoices); unisonDetune = detuneCents; }
    void setSustain (bool on);
    void setOversampling (bool on) { oversample = on ? 2 : 1; }

    Arpeggiator& getArpeggiator()  { return arp; }
    void setArpeggiatorEnabled (bool on);
    void setHostPosition (double bpm, double ppq, bool playing) { arp.setHostPosition (bpm, ppq, playing); }
    void midiClockTick()  { arp.midiClockTick(); }
    void midiStart()      { arp.midiStart(); }

    void setEventSink (VoiceEventSink* s) { sink = s; }

    // Keyboard input (goes through the arpeggiator when it is on).
    void noteOn (int note, float velocity);
    void noteOff (int note);
    void allNotesOff();

    // Renders (replaces) numSamples into left/right.
    void render (float* left, float* right, int numSamples);

    // Control-only mode for the hardware master: runs the arpeggiator, LFOs, voice assignment
    // and envelope timing for numSamples (at the prepared sample rate) without making audio.
    // Voice events go to the event sink.
    void runControl (int numSamples);

    // Current LFO value of a part, -1..1 (broadcast to the voice cards by the master).
    float getLfo (int part) const { return partControl[(size_t) part].lfo; }

    int activeVoiceCount() const;

private:
    void playNote (int note, float velocity);
    void stopNote (int note);
    void startVoice (int first, int last, int note, float velocity, int part, float detune = 0.0f);
    void releaseVoice (int index);
    void startUnison (int note, float velocity);
    bool arpTakes (int note) const;
    void renderOversampled (float* left, float* right, int numSamples);
    void renderVoices (float* left, float* right, int numSamples);
    template <typename Process> void runClocked (int numSamples, Process&& process);
    void updateLfo (int part, int numSamples);

    float sampleRate = 48000.0f;
    int oversample = 2;
    std::array<Voice, kNumVoices> voices;
    std::array<Patch, kNumParts> patches;
    std::array<PartControl, kNumParts> partControl;
    GlobalControl global;
    Arpeggiator arp;
    VoiceEventSink* sink = nullptr;

    KeyMode keyMode = KeyMode::Whole;
    int splitPoint = 60;
    int unisonVoices = 8;
    float unisonDetune = 12.0f;
    uint32_t ageCounter = 0;
    std::array<int, kNumParts> lastNote { -1, -1 };
    int unisonNote = -1;

    // Notes currently held (for unison last-note priority), most recent last.
    std::array<int, 32> heldStack {};
    std::array<float, 32> heldVelocity {};
    int heldCount = 0;

    // LFO state per part
    std::array<float, kNumParts> lfoPhase {};
    std::array<float, kNumParts> lfoRandom {};
    Rng lfoRng { 0x9e3779b9u };

    bool sustain = false;
    std::array<bool, 128> heldBySustain {};

    // Oversampling buffers and decimators
    static constexpr int kChunk = 128;
    std::array<float, kChunk * 2> osLeft {}, osRight {};
    HalfbandDecimator decimLeft, decimRight;
};

} // namespace saturn
