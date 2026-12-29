// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "PatchStore.h"
#include "../../Source/EncoreJP8.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

namespace saturn::fw
{

PatchStore::PatchStore()
{
    // Every slot starts as the default (Init) patch.
    for (auto& s : slots)
    {
        std::strncpy (s.name, "Init", sizeof (s.name) - 1);
        for (int i = 0; i < P::count; ++i)
            s.values[i] = (uint16_t) std::lround (normalise (kPartParams[i], kPartParams[i].def) * 65535.0f);
    }
}

uint32_t PatchStore::checksum() const
{
    const auto* b = reinterpret_cast<const uint8_t*> (slots);
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < sizeof (slots); ++i) h = (h ^ b[i]) * 16777619u;
    return h;
}

bool PatchStore::load (MasterHal& hal)
{
    std::vector<uint8_t> buffer (sizeof (Header) + sizeof (slots));
    size_t read = 0;
    if (! hal.readFile (kFileName, buffer.data(), buffer.size(), read) || read != buffer.size())
        return false;

    Header h;
    std::memcpy (&h, buffer.data(), sizeof (h));
    if (h.magic != kMagic || h.version != 1 || h.count != (uint32_t) kSlots)
        return false;

    StoredPatch incoming[kSlots];
    std::memcpy (incoming, buffer.data() + sizeof (h), sizeof (incoming));
    std::swap (incoming, slots);
    if (checksum() != h.checksum) { std::swap (incoming, slots); return false; }
    return true;
}

bool PatchStore::save (MasterHal& hal)
{
    std::vector<uint8_t> buffer (sizeof (Header) + sizeof (slots));
    const Header h { kMagic, 1, (uint32_t) kSlots, checksum() };
    std::memcpy (buffer.data(), &h, sizeof (h));
    std::memcpy (buffer.data() + sizeof (h), slots, sizeof (slots));
    return hal.writeFile (kFileName, buffer.data(), buffer.size());
}

void PatchStore::store (int i, const char* name, const float* normalised)
{
    auto& s = slots[(size_t) (i & (kSlots - 1))];
    std::memset (s.name, 0, sizeof (s.name));
    std::strncpy (s.name, name, sizeof (s.name) - 1);
    for (int p = 0; p < P::count; ++p)
        s.values[p] = (uint16_t) std::lround (std::clamp (normalised[p], 0.0f, 1.0f) * 65535.0f);
    s.used = 1;
}

int PatchStore::importEncore (const uint8_t* data, size_t size, int firstSlot)
{
    const auto patches = encore::parseSysex (data, size);
    int count = 0;
    for (const auto& p : patches)
    {
        float values[P::count];
        for (int i = 0; i < P::count; ++i)
            values[i] = normalise (kPartParams[i], kPartParams[i].def);
        for (const auto& [id, value] : p.values)
            for (int i = 0; i < P::count; ++i)
                if (id == kPartParams[i].id)
                    values[i] = normalise (kPartParams[i], value);

        char name[24];
        // Jupiter-8 numbering: bank 1-8, patch 1-8; the Encore kit adds a second group of 64
        std::snprintf (name, sizeof (name), "JP-8 %c%d%d", p.number < 64 ? 'A' : 'B', p.number / 8 % 8 + 1, p.number % 8 + 1);
        store (firstSlot + p.number, name, values);
        ++count;
    }
    return count;
}

} // namespace saturn::fw
