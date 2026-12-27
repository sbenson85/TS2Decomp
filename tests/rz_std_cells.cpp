// cRZStd's cells and table (lane FA; src/rz/cRZStd.h). In a hooked build every owned cell must be the image's own, so the
// slots read the image's debug level, lock, log group and import slots. The constructor (0x1bf920) stores the image's
// table on the original side and our compiler's on ours (a vtable pair, tests/vt_pairs.cpp, since lane 261204w); our
// table holds our three slots in the image's order.
#include "difftest.h"
#include "game/import_slots.h"
#include "rz/RZFileStreams.h"
#include "rz/cRZStd.h"
#include "vt_pairs.h"

#include <cstring>
#include <new>
#include <random>

namespace {

using CtorCRZStd = void *(__thiscall *)(void *, uint32_t, uint32_t, uint32_t);

} // namespace

// The three slots under their C names (src/rz/cRZStd.cpp).
extern "C" const uint8_t AN_cRZStd_Printf, AN_cRZStd_Assert, AN_cRZStd_Report;

DIFF_TEST(cRZStd_OwnedTable, 0x1bf920)
{
    struct Cell {
        const void *ours;
        uint32_t rva;
        const char *what;
    };
    const Cell cells[] = {
        {&ts2_rva_10cb5d4, 0x10cb5d4, "debug level"},
        {&ts2_rva_10cb5cc, 0x10cb5cc, "message-box lock"},
        {ts2_rva_da3f88, 0xda3f88, "log group"},
        {&ts2_rva_d9a110, 0xd9a110, "OutputDebugStringA slot"},
        {&ts2_rva_d9a164, 0xd9a164, "GetEnvironmentVariableA slot"},
        {&ts2_rva_d9a16c, 0xd9a16c, "GetModuleFileNameA slot"},
        {&ts2_rva_d9a1bc, 0xd9a1bc, "GetCurrentProcessId slot"},
        {&ts2_rva_d9a1ec, 0xd9a1ec, "GetFullPathNameA slot"},
        {&ts2_rva_d9a568, 0xd9a568, "MessageBoxA slot"},
        {&ts2_rva_d9a5c0, 0xd9a5c0, "GetWindowThreadProcessId slot"},
        {&ts2_rva_d9a5c4, 0xd9a5c4, "IsWindow slot"},
    };
    for (const Cell &c : cells) {
        ++ctx.cases;
        if (c.ours != ctx.image.At(c.rva)) ctx.Fail("%s: ours at %p, the image's 0x%x at %p", c.what, c.ours, c.rva, ctx.image.At(c.rva));
    }
    ++ctx.cases;
    if (std::strcmp(ts2_rva_da3f88, "ASSERT") != 0) ctx.Fail("log group \"%s\"", ts2_rva_da3f88);

    // The word each side's constructor stores: the image's table on the original side, ours on ours.
    auto orig = ctx.Original<CtorCRZStd>(0x1bf920);
    std::mt19937 gen(0x3e6c);
    for (int i = 0; i < 64; ++i) {
        uint32_t mode = gen(), first = gen(), second = gen();
        alignas(cRZStd) unsigned char a[sizeof(cRZStd)], b[sizeof(cRZStd)];
        const uint32_t junk = gen();
        std::memcpy(a, &junk, 4);
        std::memcpy(b, &junk, 4);
        orig(a, mode, first, second);
        new (b) cRZStd(mode, reinterpret_cast<const char *>(static_cast<uintptr_t>(first)), second);
        const uint32_t wordA = vtpair::WordAt(a), wordB = vtpair::WordAt(b);
        ++ctx.cases;
        if (wordA != uint32_t(reinterpret_cast<uintptr_t>(ctx.image.At(cRZStd::kVTable))) || !vtpair::Same(wordA, wordB) ||
            wordB != uint32_t(reinterpret_cast<uintptr_t>(cRZStd::OwnVTable())))
            ctx.Fail("mode 0x%x: original stores 0x%x, ours 0x%x (image table %p, ours %p)", mode, wordA, wordB,
                     ctx.image.At(cRZStd::kVTable), cRZStd::OwnVTable());
    }

    // Our table: the image's slot order, each slot our member.
    const void *const *ours = static_cast<const void *const *>(cRZStd::OwnVTable());
    const void *expected[] = {&AN_cRZStd_Printf, &AN_cRZStd_Assert, &AN_cRZStd_Report};
    for (int i = 0; i < 3; ++i) {
        ++ctx.cases;
        if (ours[i] != expected[i]) ctx.Fail("our table slot %d: %p, expected %p", i, ours[i], expected[i]);
    }
}
