// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "Autotune.h"
#include "../../Source/engine/VoiceMath.h"

namespace saturn::fw
{

namespace
{
    float targetHz (int point) { return noteToHz (PitchTable::noteAt (point)); }

    // About 20 ms of signal, at least 2 periods (low notes) and at most 256 (high notes).
    int periodsFor (float hz) { return std::clamp ((int) (hz * 0.02f), 2, 256); }
}

void Autotune::begin (const PitchTable* current)
{
    for (int o = 0; o < kOscs; ++o)
    {
        tables[o] = current[o];
        results[o] = {};
        state[o] = {};
        state[o].point = 0;
        startPoint (o);
    }
    active = true;
}

void Autotune::startPoint (int o)
{
    auto& s = state[o];
    s.iteration = 0;
    s.code = tables[o].code[s.point];
    s.phase = Phase::Settle;
    s.timer = 0.0f;
}

void Autotune::fail (int o, bus::TuneStatus status)
{
    // Keep the table it started from for this oscillator: a partial result is worse.
    results[o].status = status;
    state[o].phase = Phase::Done;
}

void Autotune::finishPoint (int o, float errorCents)
{
    auto& s = state[o];
    tables[o].code[s.point] = s.code;
    results[o].worstCents = std::max (results[o].worstCents, std::fabs (errorCents));

    if (s.point + 1 < PitchTable::kPoints)
    {
        // Starting guess for the next point: one octave up from this tuned point, with the
        // slope of the last two tuned points (or the old table's slope after the first one).
        const int p = s.point;
        const float step = p >= 1 ? tables[o].code[p] - tables[o].code[p - 1]
                                  : tables[o].code[p + 1] - tables[o].code[p];
        tables[o].code[p + 1] = tables[o].code[p] + step;
        s.point = p + 1;
        startPoint (o);
    }
    else
    {
        s.phase = Phase::Done;
    }
}

bool Autotune::step (CardHal& hal, float dt)
{
    if (! active) return false;

    bool anyRunning = false;
    for (int o = 0; o < kOscs; ++o)
    {
        auto& s = state[o];
        if (s.phase == Phase::Done) continue;
        anyRunning = true;
        s.timer += dt;

        const float target = targetHz (s.point);

        if (s.phase == Phase::Settle)
        {
            if (s.timer >= kSettleSeconds)
            {
                hal.startMeasure (o, periodsFor (target));
                s.phase = Phase::Measuring;
                s.timer = 0.0f;
            }
            continue;
        }

        // Measuring
        float hz = 0.0f;
        if (hal.readMeasure (o, hz))
        {
            if (hz <= 0.0f) { fail (o, bus::TuneStatus::NoSignal); continue; }

            const float errorCents = 1200.0f * std::log2 (hz / target);
            ++s.iteration;
            if (std::fabs (errorCents) <= kToleranceCents || s.iteration >= kMaxIterations)
            {
                finishPoint (o, errorCents);
                continue;
            }

            // Secant step from the last two measurements; the table's slope for the first one
            float codesPerCent = std::max (1.0f, tables[o].slopeAt (PitchTable::noteAt (s.point))) / 100.0f;
            if (s.iteration >= 2 && std::fabs (errorCents - s.prevError) > 0.05f)
            {
                const float measured = (s.code - s.prevCode) / (errorCents - s.prevError);
                if (measured > 0.2f * codesPerCent && measured < 5.0f * codesPerCent) codesPerCent = measured;
            }
            s.prevCode = s.code;
            s.prevError = errorCents;
            s.code -= errorCents * codesPerCent;
            if (s.code < 0.0f || s.code > 65535.0f) { fail (o, bus::TuneStatus::OutOfRange); continue; }
            tables[o].code[s.point] = s.code;
            s.phase = Phase::Settle;
            s.timer = 0.0f;
        }
        else if (s.timer > std::max (0.25f, 8.0f / target))
        {
            fail (o, bus::TuneStatus::NoSignal);   // no edges on the timer input
        }
    }

    active = anyRunning;
    return active;
}

} // namespace saturn::fw
