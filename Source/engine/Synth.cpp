// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
// Saturn 16 - voice engine implementation
#include "Synth.h"
#include "VoiceMath.h"

namespace saturn
{

namespace
{
    constexpr int kControlBlock = 64; // internal samples per control-rate update

}

//==============================================================================
void Voice::init (int voiceIndex, float sr)
{
    index = voiceIndex;
    sampleRate = sr;
    rng = Rng (0xA5A5A5A5u ^ (uint32_t) (voiceIndex * 7919 + 1));
    driftStatic1 = rng.bipolar();
    driftStatic2 = rng.bipolar();

    // Spread the 8 voices of each part across the stereo field.
    const float spread = 0.6f;
    const float pan = spread * ((float) (voiceIndex % 8) / 7.0f * 2.0f - 1.0f); // -1..1
    const float angle = (pan + 1.0f) * 0.25f * kPi;
    panLeft  = std::cos (angle);
    panRight = std::sin (angle);
    kill();
}

void Voice::start (int newNote, float vel, int newPart, uint32_t newAge, float fromNote, float detuneSemitones)
{
    note = newNote;
    velocity = vel;
    part = newPart;
    age = newAge;
    gate = true;
    lfoFade = 0.0f;
    detune = detuneSemitones;
    polyPressure = 0.0f;
    pitchNote = fromNote >= 0.0f ? fromNote : (float) newNote;

    if (! env2.active())
    {
        // Free-running analog oscillators: random start phase.
        osc1.reset (0.5f + 0.5f * rng.bipolar());
        osc2.reset (0.5f + 0.5f * rng.bipolar());
    }
    env1.gateOn();
    env2.gateOn();
}

void Voice::release()
{
    gate = false;
    env1.gateOff();
    env2.gateOff();
}

void Voice::advanceControl (int numSamples, const Patch& p)
{
    if (! env2.active())
        return;
    // One envelope step standing in for numSamples: only used to know when voices go idle.
    const float rate = sampleRate / (float) std::max (1, numSamples);
    env2.process (envTime (p.env2.attack, p.env2.keyFollow, note), envTime (p.env2.decay, p.env2.keyFollow, note),
                  p.env2.sustain, envTime (p.env2.release, p.env2.keyFollow, note), rate);
}

void Voice::kill()
{
    gate = false;
    env1.reset();
    env2.reset();
    vcf.reset();
    hpf.reset();
}

void Voice::render (float* left, float* right, int numSamples,
                    const Patch& p, const PartControl& pc, const GlobalControl& gc)
{
    if (! env2.active())
        return;

    const float fs = sampleRate;
    const float nyquistLimit = 0.45f * fs;
    const auto& ex = gc.expression;
    const float pressure = std::max (gc.pressure, polyPressure);

    // --- control-rate values (once per block) -------------------------------
    // Portamento
    if (gc.glideSeconds > 0.001f)
        pitchNote += ((float) note - pitchNote) * (1.0f - std::exp (-(float) numSamples / (gc.glideSeconds * fs * 0.3f)));
    else
        pitchNote = (float) note;

    driftWalk1 = 0.999f * driftWalk1 + 0.02f * rng.bipolar();
    driftWalk2 = 0.999f * driftWalk2 + 0.02f * rng.bipolar();
    const float drift1 = gc.driftCents / 100.0f * (driftStatic1 + 0.3f * driftWalk1); // semitones
    const float drift2 = gc.driftCents / 100.0f * (driftStatic2 + 0.3f * driftWalk2);

    if (p.lfoDelay > 0.001f)
        lfoFade = std::min (1.0f, lfoFade + (float) numSamples / (p.lfoDelay * fs));
    else
        lfoFade = 1.0f;
    const float lfo = pc.lfo * lfoFade;

    const float vibrato = (gc.modWheel + ex.atToVibrato * pressure) * 0.5f * pc.lfo; // semitones
    const float lfoPitch = p.vcoLfoMod * 12.0f * lfo;                                // up to +-1 octave
    const bool mod1 = p.modTarget != ModTarget::Vco2;
    const bool mod2 = p.modTarget != ModTarget::Vco1;

    const float baseNote = pitchNote + detune + gc.bendSemitones + vibrato;
    const float note1 = baseNote + 12.0f * rangeOctaves (p.vco1Range) + drift1 + (mod1 ? lfoPitch : 0.0f);
    const float note2 = baseNote + 12.0f * rangeOctaves (p.vco2Range) + p.vco2Fine / 100.0f + drift2 + (mod2 ? lfoPitch : 0.0f);
    const float xmodOct = crossModOctaves (p.crossMod);

    const int keyNote = note;
    const float a1 = envTime (p.env1.attack,  p.env1.keyFollow, keyNote);
    const float d1 = envTime (p.env1.decay,   p.env1.keyFollow, keyNote);
    const float r1 = envTime (p.env1.release, p.env1.keyFollow, keyNote);
    const float a2 = envTime (p.env2.attack,  p.env2.keyFollow, keyNote);
    const float d2 = envTime (p.env2.decay,   p.env2.keyFollow, keyNote);
    const float r2 = envTime (p.env2.release, p.env2.keyFollow, keyNote);

    const float hpfHz = 20.0f * std::exp2 (p.hpfCutoff * 8.0f); // 20 Hz .. 5 kHz
    const float hpfG = std::tan (kPi * std::min (hpfHz, nyquistLimit) / fs);
    const bool hpfOn = p.hpfCutoff > 0.001f;

    const float vcaLfoDepth = (float) p.vcaLfoMod / 3.0f * 0.5f;
    const float velGain = 1.0f - ex.velToVca * (1.0f - velocity);
    const float pressureGain = 1.0f + 0.6f * ex.atToVca * pressure;

    // Filter cutoff offset that is fixed for the block (in octaves)
    const float cutoffBase = Ir3109Filter::knobOctaves (p.vcfCutoff)
                           + p.keyFollow * (pitchNote - 60.0f) / 12.0f
                           + ex.velToVcf * velocity * 3.0f
                           + ex.atToVcf * pressure * 3.0f
                           + p.vcfLfoMod * 2.0f * lfo;

    for (int i = 0; i < numSamples; ++i)
    {
        // Envelopes
        float e1 = env1.process (a1, d1, p.env1.sustain, r1, fs);
        const float e2 = env2.process (a2, d2, p.env2.sustain, r2, fs);
        if (p.env1Invert) e1 = -e1;

        // Pitch envelope (ENV-1), up to 4 octaves
        const float envPitch = p.vcoEnvMod * 48.0f * e1;

        // VCO-2 first, because it frequency-modulates VCO-1
        // LOW FREQ: VCO-2 leaves the keyboard and runs as a sub-audio source, 7.7 Hz at 8'
        // (Jup-8 V measurement); range, fine tune and modulation still apply.
        float hz2 = noteToHz (p.vco2LowFreq ? note2 - baseNote + 60.0f + kLowFreqOffsetSemitones + (mod2 ? envPitch : 0.0f)
                                            : note2 + (mod2 ? envPitch : 0.0f));
        const float dt2 = std::min (hz2, nyquistLimit) / fs;

        float hz1 = noteToHz (note1 + (mod1 ? envPitch : 0.0f));
        hz1 *= std::exp2 (xmodOct * osc2Last); // Cross Mod: exponential FM from VCO-2
        const float dt1 = std::min (hz1, nyquistLimit) / fs;

        // Pulse width
        float pwmDepth = 0.0f;
        switch (p.pwmSource)
        {
            case PwmSource::Manual: pwmDepth = p.pwmAmount; break;
            case PwmSource::Lfo:    pwmDepth = p.pwmAmount * (0.5f + 0.5f * lfo); break;
            case PwmSource::Env1:   pwmDepth = p.pwmAmount * std::fabs (e1); break;
        }
        const float width = 0.505f - 0.45f * pwmDepth;

        // VCO-1
        const bool wrapped = osc1.advance (dt1);
        float o1 = 0.0f;
        switch (p.vco1Wave)
        {
            case Vco1Wave::Triangle: o1 = osc1.triangle(); break;
            case Vco1Wave::Saw:      o1 = osc1.saw (dt1); break;
            case Vco1Wave::Pulse:    o1 = osc1.pulse (dt1, width); break;
            case Vco1Wave::Square:   o1 = osc1.pulse (dt1, 0.505f); break; // slight analog asymmetry
        }

        // VCO-2, hard-synced to VCO-1
        osc2.advance (dt2);
        if (p.sync && wrapped)
            osc2.reset (dt1 > 0.0f ? osc1.phase * dt2 / dt1 : 0.0f);

        float o2 = 0.0f;
        switch (p.vco2Wave)
        {
            case Vco2Wave::Sine:  o2 = osc2.sine(); break;
            case Vco2Wave::Saw:   o2 = osc2.saw (dt2); break;
            case Vco2Wave::Pulse: o2 = osc2.pulse (dt2, width); break;
            case Vco2Wave::Noise: o2 = rng.bipolar(); break;
        }
        osc2Last = (p.vco2Wave == Vco2Wave::Noise) ? 0.0f : o2;

        // Mixer
        float x = (1.0f - p.mix) * o1 + p.mix * o2;

        // Non-resonant high-pass filter
        if (hpfOn)
            x = x - hpf.process (x, hpfG);

        // Resonant low-pass (IR3109 style)
        const float fEnv = (p.vcfEnv == EnvSelect::Env1) ? e1 : e2;
        const float cutoffOct = cutoffBase + p.vcfEnvMod * 8.0f * fEnv;
        const float fc = std::min (20.0f * std::exp2 (cutoffOct), nyquistLimit);
        const float g = std::tan (kPi * fc / fs);
        float y = vcf.process (x * 0.7f, g, p.resonance, p.slope24);

        // VCA (ENV-2), with LFO tremolo
        const float amp = e2 * p.vcaLevel * velGain * pressureGain * (1.0f - vcaLfoDepth * (0.5f - 0.5f * lfo));
        y *= amp * 0.4f;

        left[i]  += y * panLeft;
        right[i] += y * panRight;
    }
}

//==============================================================================
void Synth::prepare (float sr)
{
    sampleRate = sr;
    for (int i = 0; i < kNumVoices; ++i)
        voices[(size_t) i].init (i, sr * (float) oversample);
    arp.prepare (sr);
    reset();
}

void Synth::reset()
{
    for (auto& v : voices) v.kill();
    lfoPhase.fill (0.0f);
    lfoRandom.fill (0.0f);
    heldBySustain.fill (false);
    heldCount = 0;
    lastNote = { -1, -1 };
    arp.reset();
    decimLeft.reset();
    decimRight.reset();
}

void Synth::setKeyMode (KeyMode m)
{
    if (m == keyMode) return;
    keyMode = m;
    for (int i = 0; i < kNumVoices; ++i)
        if (voices[(size_t) i].isGateOn()) releaseVoice (i);
}

void Synth::setArpeggiatorEnabled (bool on)
{
    if (on == arp.isEnabled()) return;
    arp.releaseAll();
    arp.setEnabled (on);
    for (int i = 0; i < kNumVoices; ++i)
        if (voices[(size_t) i].isGateOn()) releaseVoice (i);
    unisonNote = -1;
}

void Synth::setSustain (bool on)
{
    sustain = on;
    if (! on)
    {
        for (int n = 0; n < 128; ++n)
            if (heldBySustain[(size_t) n]) { heldBySustain[(size_t) n] = false; noteOff (n); }
    }
}

void Synth::setPolyPressure (int note, float v)
{
    for (auto& voice : voices)
        if (voice.isGateOn() && voice.getNote() == note)
            voice.setPolyPressure (v);
}

void Synth::releaseVoice (int i)
{
    voices[(size_t) i].release();
    if (sink != nullptr) sink->voiceReleased (i);
}

void Synth::startVoice (int first, int last, int note, float velocity, int part, float detune)
{
    int chosen = -1;

    // 1. Re-use a voice already playing this note in this pool.
    if (std::fabs (detune) < 1.0e-6f)
        for (int i = first; i <= last && chosen < 0; ++i)
            if (voices[(size_t) i].isActive() && voices[(size_t) i].getNote() == note && voices[(size_t) i].getPart() == part)
                chosen = i;

    // 2. Oldest idle voice (rotating assignment, like the Jupiter-8).
    if (chosen < 0)
    {
        uint32_t oldest = UINT32_MAX;
        for (int i = first; i <= last; ++i)
            if (! voices[(size_t) i].isActive() && voices[(size_t) i].getAge() < oldest)
                { oldest = voices[(size_t) i].getAge(); chosen = i; }
    }

    // 3. Oldest released voice, then 4. oldest held voice.
    for (int pass = 0; pass < 2 && chosen < 0; ++pass)
    {
        uint32_t oldest = UINT32_MAX;
        for (int i = first; i <= last; ++i)
        {
            const auto& v = voices[(size_t) i];
            if ((pass == 0 ? ! v.isGateOn() : true) && v.getAge() < oldest)
                { oldest = v.getAge(); chosen = i; }
        }
    }

    if (chosen < 0) return;

    const float from = (global.glideSeconds > 0.001f && lastNote[(size_t) part] >= 0) ? (float) lastNote[(size_t) part] : -1.0f;
    voices[(size_t) chosen].start (note, velocity, part, ++ageCounter, from, detune);
    if (sink != nullptr) sink->voiceStarted (chosen, note, velocity, part, detune, from);
}

void Synth::startUnison (int note, float velocity)
{
    const int n = unisonVoices;
    // Re-trigger the same voices (legato-style) so glide works from the previous note.
    for (int i = 0; i < n; ++i)
    {
        const float spread = n > 1 ? ((float) i / (float) (n - 1) * 2.0f - 1.0f) : 0.0f;
        const float detune = spread * unisonDetune / 100.0f;
        const float from = (global.glideSeconds > 0.001f && lastNote[0] >= 0) ? (float) lastNote[0] : -1.0f;
        voices[(size_t) i].start (note, velocity, 0, ++ageCounter, from, detune);
        if (sink != nullptr) sink->voiceStarted (i, note, velocity, 0, detune, from);
    }
    lastNote[0] = note;
    unisonNote = note;
}

void Synth::playNote (int note, float velocity)
{
    switch (keyMode)
    {
        case KeyMode::Whole:
            startVoice (0, kNumVoices - 1, note, velocity, 0);
            lastNote[0] = note;
            break;
        case KeyMode::Dual:
            startVoice (0, 7, note, velocity, 0);
            startVoice (8, 15, note, velocity, 1);
            lastNote[0] = lastNote[1] = note;
            break;
        case KeyMode::Split:
            if (note >= splitPoint) { startVoice (0, 7, note, velocity, 0);  lastNote[0] = note; }
            else                    { startVoice (8, 15, note, velocity, 1); lastNote[1] = note; }
            break;
        case KeyMode::Unison:
            startUnison (note, velocity);
            break;
    }
}

void Synth::stopNote (int note)
{
    if (keyMode == KeyMode::Unison)
    {
        if (note != unisonNote)
            return; // an older note was released; the sounding one stays

        // Last-note priority: fall back to the most recent other note still held.
        int fallback = -1; float fallbackVel = 1.0f;
        if (! arp.isEnabled())
            for (int i = heldCount - 1; i >= 0 && fallback < 0; --i)
                if (heldStack[(size_t) i] != note)
                    { fallback = heldStack[(size_t) i]; fallbackVel = heldVelocity[(size_t) i]; }

        if (fallback >= 0)
            startUnison (fallback, fallbackVel);
        else
            for (int i = 0; i < kNumVoices; ++i)
                if (voices[(size_t) i].isGateOn()) releaseVoice (i);
        return;
    }

    for (int i = 0; i < kNumVoices; ++i)
        if (voices[(size_t) i].isGateOn() && voices[(size_t) i].getNote() == note)
            releaseVoice (i);
}

bool Synth::arpTakes (int note) const
{
    if (! arp.isEnabled()) return false;
    // In Split mode the arpeggiator plays the Lower part, as on the Jupiter-8.
    return keyMode != KeyMode::Split || note < splitPoint;
}

void Synth::noteOn (int note, float velocity)
{
    note &= 127;
    heldBySustain[(size_t) note] = false;

    // Track held notes (most recent last)
    for (int i = 0; i < heldCount; ++i)
        if (heldStack[(size_t) i] == note)
        {
            for (int j = i; j < heldCount - 1; ++j) { heldStack[(size_t) j] = heldStack[(size_t) j + 1]; heldVelocity[(size_t) j] = heldVelocity[(size_t) j + 1]; }
            --heldCount;
            break;
        }
    if (heldCount < (int) heldStack.size())
    {
        heldStack[(size_t) heldCount] = note;
        heldVelocity[(size_t) heldCount] = velocity;
        ++heldCount;
    }

    if (arpTakes (note)) arp.noteOn (note, velocity);
    else                 playNote (note, velocity);
}

void Synth::noteOff (int note)
{
    note &= 127;
    if (sustain) { heldBySustain[(size_t) note] = true; return; }

    if (arpTakes (note)) arp.noteOff (note);
    else                 stopNote (note);

    for (int i = 0; i < heldCount; ++i)
        if (heldStack[(size_t) i] == note)
        {
            for (int j = i; j < heldCount - 1; ++j) { heldStack[(size_t) j] = heldStack[(size_t) j + 1]; heldVelocity[(size_t) j] = heldVelocity[(size_t) j + 1]; }
            --heldCount;
            break;
        }
}

void Synth::allNotesOff()
{
    heldBySustain.fill (false);
    heldCount = 0;
    arp.releaseAll();
    for (int i = 0; i < kNumVoices; ++i)
        if (voices[(size_t) i].isGateOn()) releaseVoice (i);
}

int Synth::activeVoiceCount() const
{
    int n = 0;
    for (const auto& v : voices) n += v.isActive() ? 1 : 0;
    return n;
}

void Synth::updateLfo (int part, int numSamples)
{
    const Patch& p = patches[(size_t) part];
    float& ph = lfoPhase[(size_t) part];
    ph += p.lfoRate * (float) numSamples / (sampleRate * (float) oversample);
    if (ph >= 1.0f)
    {
        ph -= std::floor (ph);
        lfoRandom[(size_t) part] = lfoRng.bipolar(); // sample & hold step
    }

    float v = 0.0f;
    switch (p.lfoWave)
    {
        case LfoWave::Triangle: v = 1.0f - 4.0f * std::fabs (ph - 0.5f); break;
        case LfoWave::Saw:      v = 2.0f * ph - 1.0f; break;
        case LfoWave::Square:   v = ph < 0.5f ? 1.0f : -1.0f; break;
        case LfoWave::Random:   v = lfoRandom[(size_t) part]; break;
    }
    partControl[(size_t) part].lfo = v;
}

void Synth::renderVoices (float* left, float* right, int numSamples)
{
    for (int start = 0; start < numSamples; start += kControlBlock)
    {
        const int n = std::min (kControlBlock, numSamples - start);
        updateLfo (0, n);
        updateLfo (1, n);

        for (auto& v : voices)
        {
            const int part = v.getPart();
            v.render (left + start, right + start, n, patches[(size_t) part], partControl[(size_t) part], global);
        }
    }
}

void Synth::renderOversampled (float* left, float* right, int numSamples)
{
    if (oversample == 1)
    {
        std::fill (left,  left  + numSamples, 0.0f);
        std::fill (right, right + numSamples, 0.0f);
        renderVoices (left, right, numSamples);
        return;
    }

    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int n = std::min (kChunk, numSamples - start);
        const int m = n * 2;
        std::fill (osLeft.begin(),  osLeft.begin()  + m, 0.0f);
        std::fill (osRight.begin(), osRight.begin() + m, 0.0f);
        renderVoices (osLeft.data(), osRight.data(), m);

        for (int i = 0; i < n; ++i)
        {
            left[start + i]  = decimLeft.process  (osLeft[(size_t) (2 * i)],  osLeft[(size_t) (2 * i + 1)]);
            right[start + i] = decimRight.process (osRight[(size_t) (2 * i)], osRight[(size_t) (2 * i + 1)]);
        }
    }
}

template <typename Process>
void Synth::runClocked (int numSamples, Process&& process)
{
    int pos = 0;
    while (pos < numSamples)
    {
        int n = numSamples - pos;
        if (arp.isEnabled())
            n = std::min (n, arp.samplesUntilNextEvent());

        if (n > 0)
        {
            process (pos, n);
            arp.advance (n);
            pos += n;
        }

        if (arp.isEnabled() && arp.samplesUntilNextEvent() == 0)
        {
            Arpeggiator::Event events[2];
            const int count = arp.popEvents (events);
            for (int e = 0; e < count; ++e)
            {
                if (events[e].on) playNote (events[e].note, events[e].velocity);
                else              stopNote (events[e].note);
            }
            if (count == 0 && n == 0)
            {
                // Nothing fired although an event was due: advance one sample to make progress.
                process (pos, 1);
                arp.advance (1);
                ++pos;
            }
        }
    }
}

void Synth::render (float* left, float* right, int numSamples)
{
    runClocked (numSamples, [this, left, right] (int pos, int n) { renderOversampled (left + pos, right + pos, n); });
}

void Synth::runControl (int numSamples)
{
    runClocked (numSamples, [this] (int, int n)
    {
        for (int start = 0; start < n; start += kControlBlock)
        {
            const int m = std::min (kControlBlock, n - start);
            updateLfo (0, m * oversample);
            updateLfo (1, m * oversample);
            for (auto& v : voices)
                v.advanceControl (m * oversample, patches[(size_t) v.getPart()]);
        }
    });
}

} // namespace saturn
