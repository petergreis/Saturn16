// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "VoiceCard.h"
#include "../../Source/engine/VoiceMath.h"

namespace saturn::fw
{

void VoiceCard::begin()
{
    cardId = hal.cardId() & 7;

    if (! hal.loadCalibration (&cal, sizeof (cal)) || ! cal.valid())
        cal.setNominal();

    for (int part = 0; part < 2; ++part)
    {
        for (int i = 0; i < P::count; ++i)
            norm[(size_t) part][(size_t) i] = normalise (kPartParams[i], kPartParams[i].def);
        float values[P::count];
        for (int i = 0; i < P::count; ++i) values[i] = kPartParams[i].def;
        patches[(size_t) part] = patchFromValues (values);
    }

    // Same stereo spread as the plugin: the 8 voices of a part fan out across the field.
    for (int v = 0; v < 2; ++v)
    {
        const int voiceIndex = cardId * 2 + v;
        const float pan = 0.6f * ((float) (voiceIndex % 8) / 7.0f * 2.0f - 1.0f);
        const float angle = (pan + 1.0f) * 0.25f * kPi;
        voices[(size_t) v].panL = std::cos (angle);
        voices[(size_t) v].panR = std::sin (angle);
    }
}

void VoiceCard::applyParam (int part, int index, uint16_t value)
{
    if (part < 0 || part > 1 || index < 0 || index >= P::count) return;
    norm[(size_t) part][(size_t) index] = (float) value / 65535.0f;
    float values[P::count];
    for (int i = 0; i < P::count; ++i)
        values[i] = denormalise (kPartParams[i], norm[(size_t) part][(size_t) i]);
    patches[(size_t) part] = patchFromValues (values);
}

void VoiceCard::handle (const bus::Message& m)
{
    using bus::Type;
    switch (m.type)
    {
        case Type::NoteOn:
        {
            if (m.length < 6 || m.payload[0] > 1) break;
            auto& v = voices[m.payload[0]];
            v.note = m.payload[1];
            v.velocity = (float) m.payload[2] / 127.0f;
            v.part = m.payload[3] & 1;
            v.detune = (float) m.i16 (4) / 100.0f;
            const bool glide = glideSeconds > 0.001f;
            if (m.length >= 7 && m.payload[6] != 0xFF && glide) v.pitchNote = (float) m.payload[6];
            else if (! glide || ! v.env2.active())               v.pitchNote = (float) v.note;
            v.gate = true;
            v.lfoFade = 0.0f;
            v.env1.gateOn();
            v.env2.gateOn();
            break;
        }
        case Type::NoteOff:
            if (m.length >= 1 && m.payload[0] <= 1)
            {
                auto& v = voices[m.payload[0]];
                v.gate = false;
                v.env1.gateOff();
                v.env2.gateOff();
            }
            break;

        case Type::Param:
            if (m.length >= 4) applyParam (m.payload[0], m.payload[1], m.u16 (2));
            break;

        case Type::Global:
        {
            if (m.length < 3) break;
            const float v = (float) m.i16 (1);
            switch ((bus::Global) m.payload[0])
            {
                case bus::Global::PitchBend:    bendSemitones = v / 100.0f; break;
                case bus::Global::ModWheel:     modWheel = v / 32767.0f; break;
                case bus::Global::Pressure:     pressure = v / 32767.0f; break;
                case bus::Global::GlideMs:      glideSeconds = v / 1000.0f; break;
                case bus::Global::VelToVcf:     expression.velToVcf = v / 32767.0f; break;
                case bus::Global::VelToVca:     expression.velToVca = v / 32767.0f; break;
                case bus::Global::AtToVcf:      expression.atToVcf = v / 32767.0f; break;
                case bus::Global::AtToVca:      expression.atToVca = v / 32767.0f; break;
                case bus::Global::AtToVibrato:  expression.atToVibrato = v / 32767.0f; break;
                case bus::Global::MasterTune:   masterTune = v / 100.0f; break;
                case bus::Global::Volume:       volumeGain = std::min (1.0f, std::pow (10.0f, (v / 100.0f - 6.0f) / 20.0f)); break;
                case bus::Global::AllVoicesOff:
                    for (auto& voice : voices) { voice.gate = false; voice.env1.reset(); voice.env2.reset(); }
                    break;
            }
            break;
        }

        case Type::Lfo:
            if (m.length >= 3 && m.payload[0] <= 1) lfo[m.payload[0]] = (float) m.i16 (1) / 32767.0f;
            break;

        case Type::TuneStart:
            if (! tune.running())
            {
                for (auto& voice : voices) { voice.gate = false; voice.env1.reset(); voice.env2.reset(); }
                tune.begin (cal.pitch);
            }
            break;

        case Type::Ping:
        {
            const uint8_t seq = m.length >= 1 ? m.payload[0] : 0;
            uint8_t status = 0;
            if (cal.valid()) status |= bus::kStatusTuned;
            if (tune.running()) status |= bus::kStatusTuning;
            if (decoder.crcErrors != reportedCrcErrors) { status |= bus::kStatusCrcErrors; reportedCrcErrors = decoder.crcErrors; }

            if (resultsPending && ! tune.running())
            {
                for (int o = 0; o < Autotune::kOscs; ++o)
                    replies.tuneResult ((uint8_t) cardId, o / 2, o % 2, tune.result (o).status, tune.result (o).worstCents);
                resultsPending = false;
            }
            replies.pong ((uint8_t) cardId, seq, kFirmwareVersion, status);
            break;
        }

        case Type::TuneResult:
        case Type::Pong:
            break;   // card -> master only
    }
}

void VoiceCard::computeVoice (int vi, float dt)
{
    auto& v = voices[(size_t) vi];
    auto& out = cvs[(size_t) vi];
    const Patch& p = patches[(size_t) v.part];
    const auto& ex = expression;

    // Envelopes (always run, so release tails finish)
    const float a1 = envTime (p.env1.attack,  p.env1.keyFollow, v.note);
    const float d1 = envTime (p.env1.decay,   p.env1.keyFollow, v.note);
    const float r1 = envTime (p.env1.release, p.env1.keyFollow, v.note);
    const float a2 = envTime (p.env2.attack,  p.env2.keyFollow, v.note);
    const float d2 = envTime (p.env2.decay,   p.env2.keyFollow, v.note);
    const float r2 = envTime (p.env2.release, p.env2.keyFollow, v.note);
    const float rate = 1.0f / dt;
    float e1 = v.env1.process (a1, d1, p.env1.sustain, r1, rate);
    const float e2 = v.env2.process (a2, d2, p.env2.sustain, r2, rate);
    if (p.env1Invert) e1 = -e1;

    // Portamento and LFO delay
    if (glideSeconds > 0.001f)
        v.pitchNote += ((float) v.note - v.pitchNote) * (1.0f - std::exp (-dt / (glideSeconds * 0.3f)));
    else
        v.pitchNote = (float) v.note;
    v.lfoFade = p.lfoDelay > 0.001f ? std::min (1.0f, v.lfoFade + dt / p.lfoDelay) : 1.0f;

    const float partLfo = lfo[(size_t) v.part];
    const float lfoNow = partLfo * v.lfoFade;

    // Pitch
    const float vibrato = (modWheel + ex.atToVibrato * pressure) * 0.5f * partLfo;
    const float lfoPitch = p.vcoLfoMod * 12.0f * lfoNow;
    const float envPitch = p.vcoEnvMod * 48.0f * e1;
    const bool mod1 = p.modTarget != ModTarget::Vco2;
    const bool mod2 = p.modTarget != ModTarget::Vco1;
    const float baseNote = v.pitchNote + v.detune + bendSemitones + vibrato + masterTune;
    out.pitch[0] = baseNote + 12.0f * rangeOctaves (p.vco1Range) + (mod1 ? lfoPitch + envPitch : 0.0f);
    const float note2 = baseNote + 12.0f * rangeOctaves (p.vco2Range) + p.vco2Fine / 100.0f + (mod2 ? lfoPitch + envPitch : 0.0f);
    out.pitch[1] = p.vco2LowFreq ? note2 - baseNote + 60.0f + kLowFreqOffsetSemitones : note2;

    // Pulse width (both VCOs share the PWM section, as on the Jupiter-8)
    float pwmDepth = 0.0f;
    switch (p.pwmSource)
    {
        case PwmSource::Manual: pwmDepth = p.pwmAmount; break;
        case PwmSource::Lfo:    pwmDepth = p.pwmAmount * (0.5f + 0.5f * lfoNow); break;
        case PwmSource::Env1:   pwmDepth = p.pwmAmount * std::fabs (e1); break;
    }
    const float width = 0.505f - 0.45f * pwmDepth;
    out.duty[0] = p.vco1Wave == Vco1Wave::Square ? 0.505f : width;
    out.duty[1] = width;

    // Mixer, cross mod
    out.level[0] = 1.0f - p.mix;
    out.level[1] = p.mix;
    out.xmod = crossModOctaves (p.crossMod) / kXmodOctavesAtUnity;

    // Filters
    out.hpfOct = p.hpfCutoff > 0.001f ? p.hpfCutoff * 8.0f : -1.0f;
    const float fEnv = (p.vcfEnv == EnvSelect::Env1) ? e1 : e2;
    out.vcfOct = Ir3109Filter::knobOctaves (p.vcfCutoff)
               + p.keyFollow * (v.pitchNote - 60.0f) / 12.0f
               + ex.velToVcf * v.velocity * 3.0f
               + ex.atToVcf * pressure * 3.0f
               + p.vcfLfoMod * 2.0f * lfoNow
               + p.vcfEnvMod * 8.0f * fEnv;
    out.res = Ir3109Filter::feedbackGain (p.resonance) / Ir3109Filter::kScale;

    // VCA (ENV-2), LFO tremolo, velocity and pressure
    const float vcaLfoDepth = (float) p.vcaLfoMod / 3.0f * 0.5f;
    const float velGain = 1.0f - ex.velToVca * (1.0f - v.velocity);
    const float pressureGain = 1.0f + 0.6f * ex.atToVca * pressure;
    const float amp = std::clamp (e2 * p.vcaLevel * velGain * pressureGain * (1.0f - vcaLfoDepth * (0.5f - 0.5f * lfoNow)), 0.0f, 1.0f);
    out.vcaL = amp * v.panL * volumeGain;
    out.vcaR = amp * v.panR * volumeGain;

    out.switches = (uint8_t) (((int) p.vco1Wave & 3) | (((int) p.vco2Wave & 3) << 2)
                              | (p.sync ? 0x10 : 0) | (p.slope24 ? 0x20 : 0) | (v.part == 1 ? 0x40 : 0));
}

void VoiceCard::writeVoice (int v)
{
    const auto& c = cvs[(size_t) v];
    const int chip = v;                  // chip 0 = voice 0, chip 1 = voice 1
    const int shared = 4 * v;            // chip 2: channels 0-3 voice 0, 4-7 voice 1

    for (int o = 0; o < 2; ++o)
    {
        const int osc = v * 2 + o;
        const uint16_t code = tune.running() ? tune.code (osc) : cal.pitch[osc].codeFor (c.pitch[o]);
        hal.writeDac (chip, Pitch1 + o, code);
    }
    // While tuning, both pulse outputs run at 50 % so the period counters see clean edges.
    hal.writeDac (chip, Pw1,    dutyCode (tune.running() ? 0.5f : c.duty[0]));
    hal.writeDac (chip, Pw2,    dutyCode (tune.running() ? 0.5f : c.duty[1]));
    hal.writeDac (chip, Level1, vcaCode (c.level[0]));
    hal.writeDac (chip, Level2, vcaCode (c.level[1]));
    hal.writeDac (chip, XMod,   vcaCode (tune.running() ? 0.0f : c.xmod));
    hal.writeDac (chip, Hpf,    filterCode (c.hpfOct));
    hal.writeDac (2, shared + 0, filterCode (c.vcfOct));
    hal.writeDac (2, shared + 1, vcaCode (c.res));
    hal.writeDac (2, shared + 2, vcaCode (tune.running() ? 0.0f : c.vcaL));   // silent while tuning
    hal.writeDac (2, shared + 3, vcaCode (tune.running() ? 0.0f : c.vcaR));
    hal.setSwitches (v, tune.running() ? (uint8_t) (c.switches & ~0x10) : c.switches); // no sync while tuning
}

void VoiceCard::finishTune()
{
    for (int o = 0; o < Autotune::kOscs; ++o)
        if (tune.result (o).status == bus::TuneStatus::Ok)
            cal.pitch[o] = tune.table (o);
    cal.magic = Calibration::kMagic;
    cal.version = Calibration::kVersion;
    cal.checksum = cal.computeChecksum();
    hal.saveCalibration (&cal, sizeof (cal));
    resultsPending = true;
}

void VoiceCard::tick (float dt)
{
    if (tune.running() && ! tune.step (hal, dt))
        finishTune();

    for (int v = 0; v < 2; ++v)
    {
        computeVoice (v, dt);
        writeVoice (v);
    }
    hal.updateDacs();
}

} // namespace saturn::fw
