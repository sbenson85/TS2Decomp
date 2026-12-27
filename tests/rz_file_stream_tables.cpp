// Differential tests for the input and output file streams' tables (cRZIFStream 0xda2c78, cRZOFStream 0xda2c14,
// cDebugStream 0xdcf704). All three are real classes (the output streams since lane 261202b, cRZIFStream since 261202d):
// their tables are our compiler's, paired with the image's in tests/vt_pairs.cpp. Checked here: each image table is as
// long as we take it, the owned static aliases the image's table in the hooked game, and the dispatch: random objects,
// once with the image's table stored, once with ours, through the same slot; the same result and the same words
// afterwards. The slots taking part are those with no argument and no calls out (Release only with a count of 2 or more,
// so it deletes nothing) and the byte-order setter. The constructors' stored words are compared in
// tests/rz_file_streams.cpp and tests/rz_debug_stream.cpp.
#include "difftest.h"

#include "game/game.h"
#include "rz/RZFileStreams.h"
#include "rz/cDebugStream.h"

#include <windows.h>

#include <cstdint>
#include <cstring>
#include <random>
#include <vector>

namespace {

uint32_t P(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }

bool IsCode(uint32_t rva)
{
    const auto *dos = GameAddress<IMAGE_DOS_HEADER>(0);
    const auto *nt = reinterpret_cast<const IMAGE_NT_HEADERS32 *>(reinterpret_cast<const char *>(dos) + dos->e_lfanew);
    const IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nt);
    for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++s)
        if (rva >= s->VirtualAddress && rva < s->VirtualAddress + s->Misc.VirtualSize)
            return (s->Characteristics & IMAGE_SCN_MEM_EXECUTE) != 0;
    return false;
}

enum Kind { kSkip, kWord, kByte, kRelease, kByteOrder };

struct Table {
    const char *name;
    uint32_t rva;
    const void *const *ours;
    uint32_t count;
    std::vector<Kind> kinds;
    const OwnedVTable *owned;
};

const void *const *Slots(const void *table) { return static_cast<const void *const *>(table); }

std::vector<Table> Tables()
{
    std::vector<Kind> kinds(24, kSkip);
    kinds[1] = kWord;
    kinds[2] = kRelease;
    kinds[23] = kByte;
    kinds[20] = kWord;
    kinds[22] = kByteOrder;
    return {
        {"cRZIFStream", 0xda2c78, Slots(cRZIFStream::OwnVTable()), 24, kinds, &ts2_rva_da2c78},
        {"cRZOFStream", 0xda2c14, Slots(cRZOFStream::OwnVTable()), 24, kinds, &ts2_rva_da2c14},
        {"cDebugStream", 0xdcf704, Slots(cDebugStream::OwnVTable()), 24, kinds, &ts2_rva_dcf704},
    };
}

using Ret0Fn = uint32_t(__thiscall *)(void *);
using Ret4Fn = uint32_t(__thiscall *)(void *, uint32_t);

} // namespace

DIFF_TEST(RZFileStreamTables_OwnTables, 0xda2c78)
{
    const uint32_t base = P(GameAddress<void>(0));
    for (const Table &table : Tables()) {
        const uint32_t *image = GameAddress<uint32_t>(table.rva);
        for (uint32_t i = 0; i < table.count; ++i) {
            ++ctx.cases;
            if (!IsCode(image[i] - base)) ctx.Fail("%s slot %u: the image's entry %x is no code (table too long)", table.name, i, image[i] - base);
        }
        ++ctx.cases;
        if (IsCode(image[table.count] - base)) ctx.Fail("%s: the image's table has more than %u slots", table.name, table.count);
        ++ctx.cases;
        if (P(table.owned) != P(image)) ctx.Fail("%s: the owned static is %p, the image's table %p", table.name, table.owned, image);
    }
}

DIFF_TEST(RZFileStreamTables_OwnTablesDispatch, 0xda2c78)
{
    std::mt19937 gen(0xda2c78);
    for (const Table &table : Tables()) {
        const uint32_t *image = GameAddress<uint32_t>(table.rva);
        for (uint32_t i = 0; i < table.count; ++i) {
            const Kind kind = table.kinds[i];
            if (kind == kSkip) continue;
            for (int c = 0; c < 200; ++c) {
                uint32_t words[12];
                for (auto &w : words) w = gen();
                const uint32_t counts[] = {0, 1, 2, 0x80000000u, 0xffffffffu, words[1]};
                words[1] = counts[gen() % 6];
                if (kind == kRelease && words[1] < 2) words[1] += 2;
                const uint32_t arg = gen() % 3 == 0 ? gen() % 2 : gen();
                uint32_t saved[12];
                std::memcpy(saved, words, sizeof(words));
                auto run = [&](const void *const *slots) -> uint32_t {
                    if (kind == kByteOrder) return reinterpret_cast<Ret4Fn>(slots[i])(words, arg);
                    return reinterpret_cast<Ret0Fn>(slots[i])(words);
                };
                words[0] = P(image);
                const uint32_t ra = run(reinterpret_cast<const void *const *>(image));
                uint32_t after[12];
                std::memcpy(after, words, sizeof(words));
                std::memcpy(words, saved, sizeof(words));
                words[0] = P(table.ours);
                const uint32_t rb = run(table.ours);
                if (words[0] == P(table.ours)) words[0] = P(image);
                ++ctx.cases;
                const bool byteResult = kind == kByte || kind == kByteOrder;
                if (byteResult ? (ra & 0xff) != (rb & 0xff) : ra != rb)
                    ctx.Fail("%s slot %u case %d: returned %x, the image's table %x", table.name, i, c, rb, ra);
                if (std::memcmp(after, words, sizeof(words)) != 0)
                    ctx.Fail("%s slot %u case %d: the object differs from the image's table's run", table.name, i, c);
            }
        }
    }
}
