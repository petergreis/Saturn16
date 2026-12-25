// Saturn 16 - voice engine implementation
#include "Synth.h"

namespace saturn
{

namespace
{
    constexpr int kControlBlock = 32; // samples per control-rate update

    inline float noteToHz (float note) { return 440.0f * std::exp2 ((note - 69.0f) / 12.0f); }

    inline float rangeOctaves (int range) { return (float) (range - 1); } // 16'=-1, 8'=0, 4'=+1, 2'=+2

    inline float envTime (float seconds, bool keyFollow, int note)
    {
        return keyFollow ? seconds * std::exp2 (-(float) (note - 60) / 24.0f) : seconds;
    }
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

void Voice::start (int newNote, float vel, int newPart, uint32_t newAge)
{
    note = newNote;
    velocity = vel;
    part = newPart;
    age = newAge;
    gate = true;
    lfoFade = 0.0f;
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

    // --- control-rate values (once per block) -------------------------------
    driftWalk1 = 0.999f * driftWalk1 + 0.02f * rng.bipolar();
    driftWalk2 = 0.999f * driftWalk2 + 0.02f * rng.bipolar();
    const float drift1 = gc.driftCents / 100.0f * (driftStatic1 + 0.3f * driftWalk1); // semitones
    const float drift2 = gc.driftCents / 100.0f * (driftStatic2 + 0.3f * driftWalk2);

    if (p.lfoDelay > 0.001f)
        lfoFade = std::min (1.0f, lfoFade + (float) numSamples / (p.lfoDelay * fs));
    else
        lfoFade = 1.0f;
    const float lfo = pc.lfo * lfoFade;

    const float vibrato = gc.modWheel * 0.5f * pc.lfo;                 // semitones
    const float lfoPitch = p.vcoLfoMod * 12.0f * lfo;                  // up to +-1 octave
    const bool mod1 = p.modTarget != ModTarget::Vco2;
    const bool mod2 = p.modTarget != ModTarget::Vco1;

    const float baseNote = (float) note + gc.bendSemitones + vibrato;
    const float note1 = baseNote + 12.0f * rangeOctaves (p.vco1Range) + drift1 + (mod1 ? lfoPitch : 0.0f);
    float note2 = baseNote + 12.0f * rangeOctaves (p.vco2Range) + p.vco2Fine / 100.0f + drift2 + (mod2 ? lfoPitch : 0.0f);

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
    const float velGain = 0.6f + 0.4f * velocity;

    for (int i = 0; i < numSamples; ++i)
    {
        // Envelopes
        float e1 = env1.process (a1, d1, p.env1.sustain, r1, fs);
        const float e2 = env2.process (a2, d2, p.env2.sustain, r2, fs);
        if (p.env1Invert) e1 = -e1;

        // Pitch envelope (ENV-1), up to 4 octaves
        const float envPitch = p.vcoEnvMod * 48.0f * e1;

        // VCO-2 first, because it frequency-modulates VCO-1
        float hz2 = noteToHz (note2 + (mod2 ? envPitch : 0.0f));
        if (p.vco2LowFreq) hz2 *= 1.0f / 128.0f;
        const float dt2 = std::min (hz2, nyquistLimit) / fs;

        float hz1 = noteToHz (note1 + (mod1 ? envPitch : 0.0f));
        hz1 *= std::exp2 (p.crossMod * 3.0f * osc2Last); // Cross Mod: exponential FM from VCO-2
        const float dt1 = std::min (hz1, nyquistLimit) / fs;

        // Pulse width
        float pwmDepth = 0.0f;
        switch (p.pwmSource)
        {
            case PwmSource::Manual: pwmDepth = p.pwmAmount; break;
            case PwmSource::Lfo:    pwmDepth = p.pwmAmount * (0.5f + 0.5f * lfo); break;
            case PwmSource::Env1:   pwmDepth = p.pwmAmount * std::fabs (e1); break;
        }
        const float width = 0.5f - 0.45f * pwmDepth;

        // VCO-1
        const bool wrapped = osc1.advance (dt1);
        float o1 = 0.0f;
        switch (p.vco1Wave)
        {
            case Vco1Wave::Triangle: o1 = osc1.triangle(); break;
            case Vco1Wave::Saw:      o1 = osc1.saw (dt1); break;
            case Vco1Wave::Pulse:    o1 = osc1.pulse (dt1, width); break;
            case Vco1Wave::Square:   o1 = osc1.pulse (dt1, 0.5f); break;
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
        const float cutoffOct = p.vcfCutoff * 10.0f
                              + p.vcfEnvMod * 8.0f * fEnv
                              + p.vcfLfoMod * 2.0f * lfo
                              + p.keyFollow * (float) (note - 60) / 12.0f;
        const float fc = std::min (20.0f * std::exp2 (cutoffOct), nyquistLimit);
        const float g = std::tan (kPi * fc / fs);
        float y = vcf.process (x * 0.7f, g, p.resonance, p.slope24);

        // VCA (ENV-2), with LFO tremolo
        const float amp = e2 * p.vcaLevel * velGain * (1.0f - vcaLfoDepth * (0.5f - 0.5f * lfo));
        y *= amp * 0.25f;

        left[i]  += y * panLeft;
        right[i] += y * panRight;
    }
}

//==============================================================================
void Synth::prepare (float sr)
{
    sampleRate = sr;
    for (int i = 0; i < kNumVoices; ++i)
        voices[(size_t) i].init (i, sr);
    reset();
}

void Synth::reset()
{
    for (auto& v : voices) v.kill();
    lfoPhase.fill (0.0f);
    lfoRandom.fill (0.0f);
    heldBySustain.fill (false);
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

void Synth::startVoice (int first, int last, int note, float velocity, int part)
{
    int chosen = -1;

    // 1. Re-use a voice already playing this note in this pool.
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

    if (chosen >= 0)
        voices[(size_t) chosen].start (note, velocity, part, ++ageCounter);
}

void Synth::noteOn (int note, float velocity)
{
    heldBySustain[(size_t) (note & 127)] = false;

    switch (keyMode)
    {
        case KeyMode::Whole:
            startVoice (0, kNumVoices - 1, note, velocity, 0);
            break;
        case KeyMode::Dual:
            startVoice (0, 7, note, velocity, 0);
            startVoice (8, 15, note, velocity, 1);
            break;
        case KeyMode::Split:
            if (note >= splitPoint) startVoice (0, 7, note, velocity, 0);
            else                    startVoice (8, 15, note, velocity, 1);
            break;
    }
}

void Synth::noteOff (int note)
{
    if (sustain) { heldBySustain[(size_t) (note & 127)] = true; return; }

    for (auto& v : voices)
        if (v.isGateOn() && v.getNote() == note)
            v.release();
}

void Synth::allNotesOff()
{
    heldBySustain.fill (false);
    for (auto& v : voices) v.release();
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
    ph += p.lfoRate * (float) numSamples / sampleRate;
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

void Synth::render (float* left, float* right, int numSamples)
{
    std::fill (left,  left  + numSamples, 0.0f);
    std::fill (right, right + numSamples, 0.0f);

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

} // namespace saturn
