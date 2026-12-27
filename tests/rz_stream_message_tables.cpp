// Differential tests for the text streams' tables, cRZTextOStream (0xda2b4c) and cRZTextODSStream (0xda2bb0), lane RU;
// real classes since lane 261202b, so our objects store our compiler's tables (a vtable pair each, tests/vt_pairs.cpp;
// cRZMessage2Standard's likewise). The slots whose image bodies are hooked are the adapters' (tests/rz_file_streams.cpp
// runs each against the original); this file runs the rest, the folded bodies shared with other classes (never hooked),
// through our compiler's table against the image's: random objects, once with the image's table stored, once with ours,
// through the same slot; the same result and the same words afterwards. The slots taking part are those with no
// argument and no calls out (Release only with a count of 2 or more, so it deletes nothing) and the byte-order setter.
// In a hooked build the owned statics (standalone/owned_statics.cpp aliases them in an image-free program) are the
// image's tables.
#include "difftest.h"

#include "game/game.h"
#include "rz/RZFileStreams.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <vector>

namespace {

uint32_t P(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }

constexpr uint32_t kPurecall = 0x8261ba;

// Kinds of slot for the dispatch test.
enum Kind { kSkip, kWord, kByte, kVoid, kRelease, kByteOrder };

struct Table {
    const char *name;
    uint32_t rva;
    const void *const *ours;
    uint32_t count;
    std::vector<Kind> kinds; // one per slot
    const OwnedVTable *owned;
};

const void *const *Slots(const void *table) { return static_cast<const void *const *>(table); }

std::vector<Table> Tables()
{
    std::vector<Kind> stream(24, kSkip);
    stream[1] = kWord;
    stream[2] = kRelease;
    stream[3] = kVoid;
    stream[18] = stream[23] = kByte;
    stream[20] = kWord;
    stream[22] = kByteOrder;
    return {
        {"cRZTextOStream", 0xda2b4c, Slots(cRZTextOStream::OwnVTable()), 24, stream, &ts2_rva_da2b4c},
        {"cRZTextODSStream", 0xda2bb0, Slots(cRZTextODSStream::OwnVTable()), 24, stream, &ts2_rva_da2bb0},
    };
}

using Ret0Fn = uint32_t(__thiscall *)(void *);
using Ret4Fn = uint32_t(__thiscall *)(void *, uint32_t);

} // namespace

DIFF_TEST(RZStreamMessage_OwnTables, 0xda2bb0)
{
    for (const Table &table : Tables()) {
        ++ctx.cases;
        if (P(table.owned) != P(GameAddress<void>(table.rva)))
            ctx.Fail("%s: the owned static is %p, the image's table %p", table.name, table.owned, GameAddress<void>(table.rva));
    }
}

DIFF_TEST(RZStreamMessage_OwnTablesDispatch, 0xda4064)
{
    std::mt19937 gen(0xda4064);
    for (const Table &table : Tables()) {
        const uint32_t *image = GameAddress<uint32_t>(table.rva);
        for (uint32_t i = 0; i < table.count; ++i) {
            const Kind kind = table.kinds[i];
            // A pure slot (cRZTextOStream's 3, 14 and 21) aborts on both sides: not run.
            if (kind == kSkip || image[i] - P(GameAddress<void>(0)) == kPurecall) continue;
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
                if (kind != kVoid && (byteResult ? (ra & 0xff) != (rb & 0xff) : ra != rb))
                    ctx.Fail("%s slot %u case %d: returned %x, the image's table %x", table.name, i, c, rb, ra);
                if (std::memcmp(after, words, sizeof(words)) != 0)
                    ctx.Fail("%s slot %u case %d: the object differs from the image's table's run", table.name, i, c);
            }
        }
    }
}
