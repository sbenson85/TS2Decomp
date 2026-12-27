// The speed-profile member of src/audio/MmxResampleTables.h (lane HQ).
#include "audio/MmxResampleTables.h"

#include <cstring>

void __cdecl MmxResampleTables::BuildTables()
{
    uint8_t *out = ts2_rva_11033b8;
    const struct {
        const uint8_t *source;
        uint32_t rows;
    } tables[] = {{ts2_rva_eb33f0, 15}, {ts2_rva_eb37f0, 17}};
    for (const auto &t : tables) {
        for (uint32_t shift = 0; shift < 16; ++shift) {
            const uint8_t *row = t.source - 2 * shift;
            for (uint32_t r = 0; r < t.rows; ++r, row += 0x40, out += 0x20) std::memcpy(out, row, 0x20);
        }
    }
}
