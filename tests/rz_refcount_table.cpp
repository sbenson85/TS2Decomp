// Differential test for the reference-counting bases' own tables (src/rz/cRZRefCount.h): what our objects store in
// place of the image's 0xda2fd0, 0xda2fa8, 0xda2fec and 0xda2fc0 (tests/vt_pairs.cpp pairs them).
//
// Dispatch on random objects, slot by slot: the same words, once with the image's table stored, once with ours, the
// same results and the same words afterwards. Only the slots taking no argument and deleting nothing are run here
// (Release only with a count of 2 or more); the deleting destructors and the deleting Releases are tested through
// their adapters in rz_refcount.cpp. QueryInterface (slot 0 of the cRZUnknown and cRZUnknownMT tables) is dispatched
// below on its own: the id, the out word and the count it adds through slot 1. The tables are compared for length too.
#include "difftest.h"

#include "game/game.h"
#include "rz/cRZRefCount.h"
#include "vt_pairs.h"

#include <windows.h>

#include <cstdint>
#include <cstring>
#include <random>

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

using Ret0Fn = uint32_t(__thiscall *)(void *);

struct Table {
    const char *name;
    uint32_t rva;
    const void *(*ours)();
    uint32_t slots;
    uint32_t release;   // the Release slot (run with a count of 2 or more)
    uint32_t run[4];    // the no-argument slots run here
    uint32_t runCount;
};

const Table kTables[] = {
    {"cRZUnknown", cRZUnknown::kVTable, &cRZUnknown::OwnVTable, 6, 2, {1, 2, 4, 5}, 4},
    {"cRZRefCount", cRZRefCount::kVTable, &cRZRefCount::OwnVTable, 5, 1, {1, 2, 3, 4}, 4},
    {"cRZUnknownMT", cRZUnknownMT::kVTable, &cRZUnknownMT::OwnVTable, 6, 2, {1, 2, 4, 5}, 4},
    {"cRZRefCountMT", cRZRefCountMT::kVTable, &cRZRefCountMT::OwnVTable, 3, 2, {1, 2}, 2},
};

} // namespace

DIFF_TEST(RZRefCount_OwnTables, 0xda2fa8)
{
    const uint32_t base = P(GameAddress<void>(0));
    for (const Table &t : kTables) {
        const uint32_t *image = GameAddress<uint32_t>(t.rva);
        ++ctx.cases;
        for (uint32_t i = 0; i < t.slots; ++i)
            if (!IsCode(image[i] - base)) ctx.Fail("%s slot %u: the image's entry is no code", t.name, i);
        if (IsCode(image[t.slots] - base)) ctx.Fail("%s: the image's table has more than %u slots", t.name, t.slots);
        ++ctx.cases;
        if (vtpair::OurTable(t.rva) != t.ours()) ctx.Fail("%s: the pair's table is not OwnVTable()", t.name);
    }
}

DIFF_TEST(RZRefCount_OwnTableDispatch, 0x1b9538)
{
    std::mt19937 gen(0xda2fa8);
    for (const Table &t : kTables) {
        const uint32_t *image = GameAddress<uint32_t>(t.rva);
        const void *const *ours = static_cast<const void *const *>(t.ours());
        for (uint32_t k = 0; k < t.runCount; ++k) {
            const uint32_t i = t.run[k];
            for (int c = 0; c < 200; ++c) {
                uint32_t words[8];
                for (auto &w : words) w = gen();
                // Counts around the edges: 0, 1, 2, the top, random.
                const uint32_t kinds[] = {0, 1, 2, 0xffffffffu, 0x80000000u, words[1]};
                words[1] = kinds[gen() % 6];
                if (i == t.release && (words[1] < 2 || words[1] >= 0x80000000u)) words[1] = 2 + (words[1] & 0xffff);
                uint32_t saved[8];
                std::memcpy(saved, words, sizeof(words));
                words[0] = P(image);
                const uint32_t ra = reinterpret_cast<Ret0Fn>(image[i])(words);
                uint32_t after[8];
                std::memcpy(after, words, sizeof(words));
                std::memcpy(words, saved, sizeof(words));
                words[0] = P(ours);
                const uint32_t rb = reinterpret_cast<Ret0Fn>(ours[i])(words);
                ++ctx.cases;
                if (ra != rb) ctx.Fail("%s slot %u case %d (count %x): returned %x, the image's table %x", t.name, i, c, saved[1], rb, ra);
                if (!vtpair::Same(after[0], words[0]) || std::memcmp(after + 1, words + 1, sizeof(words) - 4) != 0)
                    ctx.Fail("%s slot %u case %d (count %x): count %x, the image's table's %x", t.name, i, c, saved[1], words[1], after[1]);
            }
        }
    }
}

namespace {

using QueryFn = bool(__thiscall *)(void *, uint32_t, void **);

} // namespace

DIFF_TEST(RZRefCount_OwnTableQueryInterface, 0x1b945c)
{
    std::mt19937 gen(0x1b945c);
    for (const Table &t : kTables) {
        if (t.slots != 6) continue; // only cRZUnknown and cRZUnknownMT have QueryInterface (slot 0)
        const uint32_t *image = GameAddress<uint32_t>(t.rva);
        const void *const *ours = static_cast<const void *const *>(t.ours());
        for (int c = 0; c < 400; ++c) {
            uint32_t words[8];
            for (auto &w : words) w = gen();
            words[1] &= 0xffff; // a count AddRef can add to
            const uint32_t ids[] = {0, 1, 2, 0xffffffffu, gen()};
            const uint32_t riid = ids[gen() % 5];
            uint32_t saved[8];
            std::memcpy(saved, words, sizeof(words));
            void *outA = reinterpret_cast<void *>(uintptr_t(0xdead0000u));
            words[0] = P(image);
            const bool ra = reinterpret_cast<QueryFn>(image[0])(words, riid, &outA);
            const bool foundA = outA == words; // the out word is the object itself
            const bool keptA = outA == reinterpret_cast<void *>(uintptr_t(0xdead0000u));
            uint32_t after[8];
            std::memcpy(after, words, sizeof(words));
            std::memcpy(words, saved, sizeof(words));
            void *outB = reinterpret_cast<void *>(uintptr_t(0xdead0000u));
            words[0] = P(ours);
            const bool rb = reinterpret_cast<QueryFn>(ours[0])(words, riid, &outB);
            const bool foundB = outB == words;
            const bool keptB = outB == reinterpret_cast<void *>(uintptr_t(0xdead0000u));
            ++ctx.cases;
            if (ra != rb || foundA != foundB || keptA != keptB)
                ctx.Fail("%s riid %x case %d: returned %d (out %s), the image's table %d (out %s)", t.name, riid, c, rb,
                         foundB ? "this" : keptB ? "untouched" : "other", ra, foundA ? "this" : keptA ? "untouched" : "other");
            if (!vtpair::Same(after[0], words[0]) || std::memcmp(after + 1, words + 1, sizeof(words) - 4) != 0)
                ctx.Fail("%s riid %x case %d: count %x, the image's table's %x", t.name, riid, c, words[1], after[1]);
        }
    }
}
