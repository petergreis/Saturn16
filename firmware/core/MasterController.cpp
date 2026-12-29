// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "MasterController.h"

namespace saturn::fw
{

void MasterController::begin()
{
    synth.prepare (kControlRate);
    synth.setOversampling (false);
    synth.setDrift (0.0f);               // the analog voices drift by themselves
    synth.setEventSink (&bridge);

    for (int i = 0; i < G::count; ++i)
        globals[(size_t) i] = kGlobalParams[i].def;

    store.load (hal);                    // keeps the default bank if there is none yet
    loadPatch (0, 0);
    loadPatch (1, 0);
    applyGlobals();
    sendFullState();
}

//==============================================================================
void MasterController::applyPatch (int part)
{
    float values[P::count];
    for (int i = 0; i < P::count; ++i)
        values[i] = denormalise (kPartParams[i], norm[(size_t) part][(size_t) i]);
    synth.setPatch (part, patchFromValues (values));
}

void MasterController::setParam (int part, int index, float normalised)
{
    if (part < 0 || part > 1 || index < 0 || index >= P::count) return;
    // Quantised to what the bus carries, so the master and the cards compute the same patch
    normalised = std::round (std::clamp (normalised, 0.0f, 1.0f) * 65535.0f) / 65535.0f;
    norm[(size_t) part][(size_t) index] = normalised;
    applyPatch (part);
    encoder.param (part, index, normalised);
}

void MasterController::setGlobal (int index, float value)
{
    if (index < 0 || index >= G::count) return;
    globals[(size_t) index] = std::clamp (value, kGlobalParams[index].min, kGlobalParams[index].max);
    applyGlobals();
    sendGlobalsToCards();
}

void MasterController::applyGlobals()
{
    auto g = [this] (int i) { return globals[(size_t) i]; };
    auto gi = [&g] (int i) { return (int) std::lround (g (i)); };

    synth.setKeyMode ((KeyMode) gi (G::keyMode));
    synth.setSplitPoint (gi (G::splitPoint));
    synth.setUnison (gi (G::unisonVoices), g (G::unisonDetune));
    synth.setGlide (g (G::glide));
    synth.setExpression ({ g (G::velToVcf), g (G::velToVca), g (G::atToVcf), g (G::atToVca), g (G::atToVibrato) });

    auto& arp = synth.getArpeggiator();
    arp.setMode ((Arpeggiator::Mode) gi (G::arpMode));
    arp.setRange (gi (G::arpRange) + 1);
    arp.setRateHz (g (G::arpRate));
    // No host on the hardware: "Host" follows incoming MIDI clock.
    const auto clock = (Arpeggiator::Clock) gi (G::arpClock);
    arp.setClock (clock == Arpeggiator::Clock::Internal ? clock : Arpeggiator::Clock::Midi);
    arp.setBeatsPerStep (kArpDivisionBeats[std::clamp (gi (G::arpDivision), 0, 5)]);
    arp.setHold (g (G::arpHold) > 0.5f);
    synth.setArpeggiatorEnabled (g (G::arpOn) > 0.5f);
}

void MasterController::sendGlobalsToCards()
{
    auto amount = [this] (int i) { return (int) std::lround (globals[(size_t) i] * 32767.0f); };
    encoder.global (bus::Global::GlideMs, (int) std::lround (globals[G::glide] * 1000.0f));
    encoder.global (bus::Global::VelToVcf, amount (G::velToVcf));
    encoder.global (bus::Global::VelToVca, amount (G::velToVca));
    encoder.global (bus::Global::AtToVcf, amount (G::atToVcf));
    encoder.global (bus::Global::AtToVca, amount (G::atToVca));
    encoder.global (bus::Global::AtToVibrato, amount (G::atToVibrato));
    encoder.global (bus::Global::Volume, (int) std::lround (globals[G::volume] * 100.0f));
}

void MasterController::sendFullState()
{
    for (int part = 0; part < 2; ++part)
        for (int i = 0; i < P::count; ++i)
            encoder.param (part, i, norm[(size_t) part][(size_t) i]);
    sendGlobalsToCards();
    encoder.global (bus::Global::PitchBend, 0);
    encoder.global (bus::Global::ModWheel, 0);
    encoder.global (bus::Global::Pressure, 0);
}

void MasterController::loadPatch (int part, int slot)
{
    if (part < 0 || part > 1) return;
    const auto& s = store.slot (slot);
    currentSlot[(size_t) part] = slot;
    for (int i = 0; i < P::count; ++i)
    {
        norm[(size_t) part][(size_t) i] = (float) s.values[i] / 65535.0f;
        encoder.param (part, i, norm[(size_t) part][(size_t) i]);
    }
    applyPatch (part);
}

bool MasterController::savePatch (int part, int slot, const char* name)
{
    store.store (slot, name, norm[(size_t) part].data());
    return store.save (hal);
}

int MasterController::importEncore (const uint8_t* data, size_t size, int firstSlot)
{
    const int n = store.importEncore (data, size, firstSlot);
    if (n > 0) store.save (hal);
    return n;
}

void MasterController::startTune()
{
    synth.allNotesOff();
    for (auto& c : cards) c.tuneReported = false;
    encoder.tuneStart();
}

//==============================================================================
void MasterController::midiMessage (uint8_t status, uint8_t d1, uint8_t d2)
{
    const int channel = status & 0x0F;
    switch (status & 0xF0)
    {
        case 0x90:
            if (d2 > 0) { synth.noteOn (d1, (float) d2 / 127.0f); break; }
            [[fallthrough]];
        case 0x80:
            synth.noteOff (d1);
            break;
        case 0xA0:
            synth.setPolyPressure (d1, (float) d2 / 127.0f);   // master-side only for now
            break;
        case 0xB0:
            if (d1 == 1)
            {
                synth.setModWheel ((float) d2 / 127.0f);
                encoder.global (bus::Global::ModWheel, d2 * 32767 / 127);
            }
            else if (d1 == 64)
            {
                sustain = d2 >= 64;
                synth.setSustain (sustain);
            }
            else if (d1 >= kFirstParamCc && d1 < kFirstParamCc + P::count && channel <= 1)
                setParam (channel, d1 - kFirstParamCc, (float) d2 / 127.0f);
            else if (d1 == 120 || d1 == 123)
            {
                synth.allNotesOff();
                if (d1 == 120) encoder.global (bus::Global::AllVoicesOff, 0);
            }
            break;
        case 0xC0:
            loadPatch (channel <= 1 ? channel : 0, d1);
            break;
        case 0xD0:
            synth.setChannelPressure ((float) d1 / 127.0f);
            encoder.global (bus::Global::Pressure, d1 * 32767 / 127);
            break;
        case 0xE0:
        {
            const int bend = (d1 | (d2 << 7)) - 8192;
            const float semis = (float) bend / 8192.0f * 2.0f;
            synth.setPitchBend (semis);
            encoder.global (bus::Global::PitchBend, (int) std::lround (semis * 100.0f));
            break;
        }
        default:
            break;
    }
}

void MasterController::midiRealtime (uint8_t b)
{
    if (b == 0xF8)      synth.midiClockTick();
    else if (b == 0xFA) synth.midiStart();
}

void MasterController::midiSysex (const uint8_t* data, size_t length)
{
    // Encore JP8MK patch dumps sent over MIDI go straight into the bank, at their own numbers.
    importEncore (data, length, 0);
}

//==============================================================================
void MasterController::handleReply (const bus::Message& m)
{
    if (m.card >= kCards) return;
    auto& c = cards[m.card];
    c.present = true;
    c.lastSeenMs = nowMs;

    if (m.type == bus::Type::Pong && m.length >= 3)
    {
        c.version = m.payload[1];
        c.status = m.payload[2];
    }
    else if (m.type == bus::Type::TuneResult && m.length >= 5)
    {
        const int osc = (m.payload[0] & 1) * 2 + (m.payload[1] & 1);
        c.tune[osc] = (bus::TuneStatus) m.payload[2];
        c.tuneErrorCents[osc] = (float) m.i16 (3) / 10.0f;
        c.tuneReported = true;
    }
}

void MasterController::tick()
{
    ++nowMs;
    synth.runControl (kSamplesPerTick);

    // LFO: only send when it moved (a square LFO costs nothing between edges)
    for (int part = 0; part < 2; ++part)
    {
        const auto v = (int16_t) std::lround (synth.getLfo (part) * 32767.0f);
        if (v != lastLfo[(size_t) part])
        {
            lastLfo[(size_t) part] = v;
            encoder.lfo (part, synth.getLfo (part));
        }
    }

    // Replies from the cards
    uint8_t buffer[64];
    for (int n; (n = hal.replyRead (buffer, (int) sizeof (buffer))) > 0;)
        replyDecoder.feed (buffer, n);

    // Ping one card every 10 ms: each card is seen every 80 ms
    if (nowMs % 10 == 0)
    {
        auto& c = cards[(size_t) pingCard];
        if (c.present && nowMs - c.lastSeenMs > 500) c.present = false;
        encoder.ping ((uint8_t) pingCard, pingSequence++);
        pingCard = (pingCard + 1) % kCards;
    }
}

} // namespace saturn::fw
