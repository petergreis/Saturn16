// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
// Saturn 16 firmware - patch bank on the master's SD card.
//
// One file, PATCHES.S16, holds 128 patches. Each patch stores the 38 part parameters as
// normalised 16-bit values (the same values the bus carries), so a patch moves between the
// plugin, the master and the voice cards without conversion. Jupiter-8 banks dumped by an
// Encore JP8MK kit (.syx) can be imported into it.
#pragma once

#include <cstdint>
#include <cstddef>
#include "Hal.h"
#include "../../Source/Parameters.h"

namespace saturn::fw
{

struct StoredPatch
{
    char name[24] {};
    uint16_t values[P::count] {};
    uint16_t used = 0;
};

class PatchStore
{
public:
    static constexpr int kSlots = 128;
    static constexpr const char* kFileName = "PATCHES.S16";

    PatchStore();

    bool load (MasterHal& hal);   // false (and an empty bank) if missing or damaged
    bool save (MasterHal& hal);

    const StoredPatch& slot (int i) const { return slots[(size_t) (i & (kSlots - 1))]; }
    void store (int i, const char* name, const float* normalised);

    // Imports Encore JP8MK single-patch messages from a .syx file's bytes into consecutive
    // slots starting at firstSlot (patch numbers are kept relative to the first one).
    // Returns the number of patches imported.
    int importEncore (const uint8_t* data, size_t size, int firstSlot);

private:
    struct Header { uint32_t magic; uint32_t version; uint32_t count; uint32_t checksum; };
    static constexpr uint32_t kMagic = 0x53313650; // "S16P"

    uint32_t checksum() const;

    StoredPatch slots[kSlots];
};

} // namespace saturn::fw
