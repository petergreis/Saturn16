// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
// Saturn 16 - arpeggiator (no JUCE dependency).
// Modes and range follow the Jupiter-8 (Up, Down, Up/Down, Random; 1-4 octaves).
// Clock sources: internal rate, host tempo (beat-aligned) or incoming MIDI clock.
#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <algorithm>
#include "Dsp.h"

namespace saturn
{

class Arpeggiator
{
public:
    enum class Mode  { Up = 0, Down, UpDown, Random };
    enum class Clock { Internal = 0, Host, Midi };

    struct Event { bool on; int note; float velocity; };

    void prepare (double newSampleRate) { sampleRate = newSampleRate; reset(); }

    void reset()
    {
        heldCount = 0; physicallyHeld = 0; patternLength = 0; index = -1;
        samplesToStep = 0.0; samplesToGateOff = -1.0; sounding = -1;
        midiTicks = 0; samplesSinceTick = 0.0; tickInterval = 0.0;
    }

    void setEnabled (bool e)        { enabled = e; }
    bool isEnabled() const          { return enabled; }
    void setMode (Mode m)           { if (m != mode) { mode = m; rebuild(); } }
    void setRange (int octaves)     { octaves = std::clamp (octaves, 1, 4); if (octaves != range) { range = octaves; rebuild(); } }
    void setRateHz (double hz)      { rateHz = std::max (0.1, hz); }
    void setBeatsPerStep (double b) { beatsPerStep = std::max (1.0 / 64.0, b); }
    void setClock (Clock c)         { clock = c; }
    void setHold (bool h)           { hold = h; }
    void setGate (double g)         { gate = std::clamp (g, 0.05, 0.95); }

    // Host transport, called at the start of each processing block.
    void setHostPosition (double bpm, double ppq, bool playing)
    {
        hostBpm = bpm > 1.0 ? bpm : 120.0;
        hostPlaying = playing;
        if (clock != Clock::Host || ! playing || patternLength == 0)
            return;

        const double samplesPerBeat = sampleRate * 60.0 / hostBpm;
        double boundary = std::ceil (ppq / beatsPerStep - 1.0e-6) * beatsPerStep;
        if (std::fabs (boundary - lastFiredPpq) < 1.0e-6) boundary += beatsPerStep;
        samplesToStep = std::max (0.0, (boundary - ppq) * samplesPerBeat);
        nextBoundaryPpq = boundary;
    }

    void midiStart() { midiTicks = 0; }
    void midiClockTick()
    {
        if (samplesSinceTick > 0.0) tickInterval = samplesSinceTick;
        samplesSinceTick = 0.0;
        if (clock != Clock::Midi || patternLength == 0) return;
        const int ticksPerStep = std::max (1, (int) std::lround (24.0 * beatsPerStep));
        if (midiTicks++ % ticksPerStep == 0)
            samplesToStep = 0.0;
    }

    void noteOn (int note, float velocity)
    {
        if (hold && physicallyHeld == 0)
            heldCount = 0; // a new chord replaces the latched one
        ++physicallyHeld;
        const bool wasEmpty = (heldCount == 0);
        if (heldCount < (int) held.size())
        {
            for (int i = 0; i < heldCount; ++i)
                if (held[(size_t) i].note == note) { held[(size_t) i].velocity = velocity; return; }
            held[(size_t) heldCount++] = { note, velocity };
        }
        rebuild();
        if (wasEmpty && clock == Clock::Internal)
        {
            samplesToStep = 0.0; // start immediately
            index = -1;
        }
        if (wasEmpty && clock == Clock::Host && ! hostPlaying)
        {
            samplesToStep = 0.0;
            index = -1;
        }
    }

    void noteOff (int note)
    {
        physicallyHeld = std::max (0, physicallyHeld - 1);
        if (hold) return;
        for (int i = 0; i < heldCount; ++i)
        {
            if (held[(size_t) i].note == note)
            {
                for (int j = i; j < heldCount - 1; ++j) held[(size_t) j] = held[(size_t) j + 1];
                --heldCount;
                break;
            }
        }
        rebuild();
    }

    void releaseAll() { heldCount = 0; physicallyHeld = 0; rebuild(); }

    // Samples until the next event is due (0 = now). Large when nothing is scheduled.
    int samplesUntilNextEvent() const
    {
        double next = 1.0e9;
        if (patternLength > 0 && clock != Clock::Midi) next = std::min (next, samplesToStep);
        if (patternLength > 0 && clock == Clock::Midi && samplesToStep <= 0.0) next = 0.0;
        if (samplesToGateOff >= 0.0) next = std::min (next, samplesToGateOff);
        if (patternLength == 0 && sounding >= 0) next = 0.0; // stop the last note
        return (int) std::ceil (std::max (0.0, next));
    }

    void advance (int samples)
    {
        const double s = (double) samples;
        if (clock != Clock::Midi) samplesToStep -= s;
        if (samplesToGateOff >= 0.0) samplesToGateOff = std::max (0.0, samplesToGateOff - s);
        samplesSinceTick += s;
    }

    // Writes the events due now into out (at most 2) and schedules the next ones.
    int popEvents (Event* out)
    {
        int n = 0;
        if (sounding >= 0 && (gateDue() || patternLength == 0
                              || (samplesToStep <= 0.0 && patternLength > 0)))
        {
            out[n++] = { false, sounding, 0.0f };
            sounding = -1;
            samplesToGateOff = -1.0;
        }
        else if (gateDue())
        {
            samplesToGateOff = -1.0;
        }

        if (patternLength > 0 && samplesToStep <= 0.0)
        {
            const Step s = nextStep();
            out[n++] = { true, s.note, s.velocity };
            sounding = s.note;

            const double stepSamples = currentStepSamples();
            samplesToGateOff = stepSamples * gate;
            if (clock == Clock::Midi)
                samplesToStep = 1.0e9; // wait for the next clock ticks
            else
                samplesToStep += stepSamples;
            if (clock == Clock::Host) lastFiredPpq = nextBoundaryPpq, nextBoundaryPpq += beatsPerStep;
        }
        return n;
    }

private:
    struct Step { int note; float velocity; };

    bool gateDue() const { return samplesToGateOff >= 0.0 && samplesToGateOff < 0.5; }

    double currentStepSamples() const
    {
        switch (clock)
        {
            case Clock::Internal: return sampleRate / rateHz;
            case Clock::Host:     return sampleRate * 60.0 / hostBpm * beatsPerStep;
            case Clock::Midi:     return tickInterval > 0.0 ? tickInterval * 24.0 * beatsPerStep
                                                            : sampleRate * 0.125;
        }
        return sampleRate / rateHz;
    }

    void rebuild()
    {
        std::array<Step, 16> sorted {};
        const int count = std::min (heldCount, (int) sorted.size());
        for (int i = 0; i < count; ++i) sorted[(size_t) i] = { held[(size_t) i].note, held[(size_t) i].velocity };
        std::sort (sorted.begin(), sorted.begin() + count, [] (const Step& a, const Step& b) { return a.note < b.note; });

        patternLength = 0;
        for (int oct = 0; oct < range; ++oct)
            for (int i = 0; i < count; ++i)
                if (sorted[(size_t) i].note + 12 * oct <= 127 && patternLength < (int) pattern.size())
                    pattern[(size_t) patternLength++] = { sorted[(size_t) i].note + 12 * oct, sorted[(size_t) i].velocity };

        if (patternLength > 0 && index >= patternLength * 2) index = index % patternLength;
    }

    Step nextStep()
    {
        const int len = patternLength;
        switch (mode)
        {
            case Mode::Up:
                index = (index + 1) % len;
                return pattern[(size_t) index];
            case Mode::Down:
                index = (index + 1) % len;
                return pattern[(size_t) (len - 1 - index)];
            case Mode::UpDown:
            {
                const int cycle = len > 1 ? 2 * len - 2 : 1;
                index = (index + 1) % cycle;
                const int i = index < len ? index : cycle - index;
                return pattern[(size_t) i];
            }
            case Mode::Random:
                index = (int) (rng.next() % (uint32_t) len);
                return pattern[(size_t) index];
        }
        return pattern[0];
    }

    double sampleRate = 48000.0;
    bool enabled = false, hold = false;
    Mode mode = Mode::Up;
    Clock clock = Clock::Internal;
    int range = 1;
    double rateHz = 8.0, beatsPerStep = 0.25, gate = 0.5;

    std::array<Step, 16> held {};
    int heldCount = 0, physicallyHeld = 0;
    std::array<Step, 64> pattern {};
    int patternLength = 0, index = -1;

    double samplesToStep = 0.0, samplesToGateOff = -1.0;
    int sounding = -1;

    double hostBpm = 120.0, lastFiredPpq = -1.0, nextBoundaryPpq = 0.0;
    bool hostPlaying = false;
    int midiTicks = 0;
    double samplesSinceTick = 0.0, tickInterval = 0.0;

    Rng rng { 0x5eed1234u };
};

} // namespace saturn
