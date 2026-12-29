// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
// Saturn 16 firmware - VCO autotune.
//
// Each of the card's 4 oscillators is tuned at 11 reference notes (C0 .. C10). For each note
// the oscillator is set to the code the current table predicts, measured, and the code is
// corrected (Newton step on the table's slope) until it is within 0.1 cent, at most 8 times.
// The 4 oscillators have their own timer inputs and are tuned at the same time; all 8 cards
// tune in parallel, so a full tune takes about as long as one oscillator: 2-3 seconds,
// mostly spent on the low notes (a few periods of 16 Hz).
#pragma once

#include "CvMap.h"
#include "Hal.h"
#include "../../Source/protocol/VoiceBus.h"

namespace saturn::fw
{

class Autotune
{
public:
    static constexpr int kOscs = 4;
    static constexpr float kToleranceCents = 0.1f;
    static constexpr int kMaxIterations = 8;
    static constexpr float kSettleSeconds = 0.003f;   // after a code change, before measuring

    struct Result
    {
        bus::TuneStatus status = bus::TuneStatus::Ok;
        float worstCents = 0.0f;    // largest remaining error over the reference notes
    };

    // Starts tuning all oscillators, beginning from the given tables (the current calibration).
    void begin (const PitchTable* current);

    // Advances the tuning by dt seconds. Returns true while it is still running.
    bool step (CardHal& hal, float dt);

    bool running() const { return active; }

    // DAC code each oscillator must be set to right now.
    uint16_t code (int osc) const { return (uint16_t) std::lround (std::clamp (state[osc].code, 0.0f, 65535.0f)); }

    const PitchTable& table (int osc) const { return tables[osc]; }
    const Result& result (int osc) const   { return results[osc]; }

private:
    enum class Phase { Settle, Measuring, Done };

    struct OscState
    {
        Phase phase = Phase::Done;
        int point = 0;
        int iteration = 0;
        float code = 0.0f;
        float timer = 0.0f;
        float prevCode = 0.0f, prevError = 0.0f;   // last measurement, for the secant step
    };

    void startPoint (int osc);
    void finishPoint (int osc, float errorCents);
    void fail (int osc, bus::TuneStatus status);

    bool active = false;
    PitchTable tables[kOscs] {};
    OscState state[kOscs] {};
    Result results[kOscs] {};
};

} // namespace saturn::fw
