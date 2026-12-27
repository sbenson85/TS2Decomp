// The COM factories of the window classes the menu makes (src/rz/MenuFactorySweep.cpp) and their face thunks.
// tests/factory_fixture.h says what a factory's run compares; the windows' own members have their own tests.
#include "factory_fixture.h"
#include "fx_slots.h"
#include "gz/cIGZWinScrollbar2.h"
#include "gz/cIGZWinText.h"
#include "rz/MenuFactorySweep.h"
#include "rz/cRZString.h"
#include "ui/cGZWinBtn.h"
#include "ui/cGZWinGen.h"
#include "ui/cGZWinScrollbar2.h"
#include "ui/cGZWinText.h"
#include "ui/cTSWinGenTransp.h"

#include <cstring>
#include <new>

namespace {

using drawfx::Fake;
using factoryfx::Factory;

constexpr vtpair::Entry kPairs[] = {
    {"cTSWinGenTransp", cTSWinGenTransp::kVTable, &cTSWinGenTransp::OwnVTable},
    {"cTSWinGenTransp (cIGZWinGen)", cTSWinGenTransp::kGenVTable, &cTSWinGenTransp::OwnGenVTable},
};
REGISTER_VT_PAIRS(kPairs);

constexpr uint32_t kUnknown = 1;
constexpr uint32_t kWindowId = 0x22ba0121;
constexpr uint32_t kFrameworkCell = 0x10c9378;
constexpr uint32_t kWinMgrCell = 0x10f51ac;

Fake gWinMgr, gKeyboard;

// The window manager a window finds when it is made: absent, or one that registers it and has a keyboard.
struct Services {
    Services() { cells.Set(kFrameworkCell, 0u); }
    void operator()(uint32_t seed)
    {
        gWinMgr.Reset<fx_slots::cIGZWinMgr>(14);
        gKeyboard.Reset<fx_slots::cIGZWin>(15); // only its address is kept
        gWinMgr.Returns(3, &gKeyboard);
        for (unsigned slot : {29u, 30u, 31u}) gWinMgr.Returns(slot, 0u);
        for (unsigned slot = 4; slot < fx_slots::cIGZWinMgr.count; ++slot)
            if (slot < 29 || slot > 31) gWinMgr.AllowDefault(slot, "the manager knows no window and holds nothing");
        cells.Set(kWinMgrCell, seed % 2 ? drawfx::P(&gWinMgr) : 0u);
    }
    drawfx::Cells cells;
};

// A window's pointer words: the manager, the keyboard, the child list and the heads of its map and two lists, for the
// window base at `base`; `more` are the class's own.
std::vector<uint32_t> WindowPointers(uint32_t base, std::vector<uint32_t> more = {})
{
    for (uint32_t at : {0x04u, 0x08u, 0x54u, 0x98u, 0xa0u, 0xa8u}) more.push_back(base + at);
    return more;
}

const Factory &Gen()
{
    static const Factory factory{.label = "cGZWinGen",
                                 .rva = 0x937f90,
                                 .ours = []() -> void * { return CreateWinGen(); },
                                 .size = cGZWinGen::kSize,
                                 .face = 0xf8,
                                 .tables = {{0, cGZWinGen::kVTable}, {0xf8, cGZWinGen::kGenVTable}},
                                 .pointers = WindowPointers(0, {0x13c}),
                                 .ids = {cIGZWinGen::kIID, kWindowId, kUnknown}};
    return factory;
}
const Factory &Transp()
{
    static const Factory factory{.label = "cTSWinGenTransp",
                                 .rva = 0x62a36b,
                                 .ours = []() -> void * { return cTSWinGenTransp::Create(); },
                                 .size = sizeof(cTSWinGenTransp),
                                 .face = 0xf8,
                                 .tables = {{0, cTSWinGenTransp::kVTable}, {0xf8, cTSWinGenTransp::kGenVTable}},
                                 .pointers = WindowPointers(0, {0x13c}),
                                 .ids = {cIGZWinGen::kIID, kWindowId, kUnknown}};
    return factory;
}
const Factory &Text()
{
    static const Factory factory{.label = "cGZWinText",
                                 .rva = 0x92f81e,
                                 .ours = []() -> void * { return CreateWinText(); },
                                 .size = cGZWinText::kSize,
                                 .face = 0,
                                 .tables = {{0, cGZWinText::kVTable}, {0xf8, cGZWinText::kTextVTable}},
                                 .pointers = WindowPointers(0),
                                 .ids = {cIGZWinText::kIID, kWindowId, kUnknown}};
    return factory;
}
const Factory &Button()
{
    static const Factory factory{.label = "cGZWinBtn",
                                 .rva = 0x935599,
                                 .ours = []() -> void * { return CreateWinBtn(); },
                                 .size = cGZWinBtn::kSize,
                                 .face = 4,
                                 .tables = {{0, cGZWinBtn::kVTable}, {4, cGZWinBtn::kWinVTable}},
                                 .pointers = WindowPointers(4),
                                 .ids = {cIGZWinBtn::kIID, kWindowId, kUnknown}};
    return factory;
}
const Factory &Scrollbar()
{
    static const Factory factory{.label = "cGZWinScrollbar2",
                                 .rva = 0x959b50,
                                 .ours = []() -> void * { return CreateWinScrollbar2(); },
                                 .size = cGZWinScrollbar2::kSize,
                                 .face = 0,
                                 .tables = {{0, cGZWinScrollbar2::kVTable}, {0xf8, cGZWinScrollbar2::kBarVTable}},
                                 .pointers = WindowPointers(0),
                                 .ids = {cIGZWinScrollbar2::kIID, kWindowId, kUnknown}};
    return factory;
}

using QueryFn = bool(__thiscall *)(void *, uint32_t, void **);
using CaptionFn = bool(__thiscall *)(void *, const cIGZString *);

// QueryInterface through a face, for the class's own interface, the window's and one it does not know.
void QueryThunk(difftest::Context &ctx, const Factory &factory, const char *what, uint32_t rva, uint32_t face)
{
    factoryfx::RunThunk<QueryFn>(ctx, factory, what, rva, face, 0, 8, false, [&](QueryFn query, void *at, uint32_t seed) {
        const uint32_t iids[] = {factory.ids[0], factory.ids[1], factory.ids[2], 0x7badbeef};
        void *out = nullptr;
        const bool found = query(at, iids[seed % 4], &out);
        drawfx::Note("answer", {found, drawfx::Ptr(out)});
    });
}

constexpr const char *kCaptions[] = {"", "Main menu", "Neighborhoods, story", "x"};

void CaptionThunk(difftest::Context &ctx, const Factory &factory, const char *what, uint32_t rva, uint32_t face, unsigned slot,
                  bool compareReturn)
{
    factoryfx::RunThunk<CaptionFn>(ctx, factory, what, rva, face, slot, 8, false, [&](CaptionFn set, void *at, uint32_t seed) {
        // Under 16 characters: the text is in the window's own words, which are compared.
        const cRZString caption(kCaptions[seed % 4 == 2 ? 3 : seed % 4]);
        const bool ok = set(at, &caption);
        if (compareReturn) drawfx::Note("ok", ok);
    });
}

} // namespace

DIFF_TEST(cGZWinGen_Create, 0x937f90)
{
    Services services;
    factoryfx::Run(ctx, Gen(), 8, services);
}

DIFF_TEST(cTSWinGenTransp_Create, 0x62a36b)
{
    Services services;
    factoryfx::Run(ctx, Transp(), 8, services);
}

DIFF_TEST(cGZWinText_Create, 0x92f81e)
{
    Services services;
    factoryfx::Run(ctx, Text(), 8, services);
}

DIFF_TEST(cGZWinBtn_Create, 0x935599)
{
    Services services;
    factoryfx::Run(ctx, Button(), 8, services);
}

DIFF_TEST(cGZWinScrollbar2_Create, 0x959b50)
{
    Services services;
    factoryfx::Run(ctx, Scrollbar(), 8, services);
}

// The label's cIGZWinText face: slots 0 (0x94a3b0) and 4 (0x94a4c1).
// Narrowed (docs/verification.md): SetCaption's answer is not compared. 0x94a4a0 ends on a tail call of Invalidate (0x93186a),
// which returns nothing, so eax is what that left; ours answers true. Its calls and the object's bytes are compared.
DIFF_TEST(cGZWinText_FaceThunks, 0x94a3b0)
{
    Services services;
    services(0);
    QueryThunk(ctx, Text(), "cGZWinText QueryInterface at +0xf8", 0x94a3b0, 0xf8);
    CaptionThunk(ctx, Text(), "cGZWinText SetCaption at +0xf8", 0x94a4c1, 0xf8, 4, false);
}

DIFF_TEST(cGZWinScrollbar2_FaceThunks, 0x95ae82)
{
    Services services;
    services(0);
    QueryThunk(ctx, Scrollbar(), "cGZWinScrollbar2 QueryInterface at +0xf8", 0x95ae82, 0xf8);
}

// The button's cGZWin face at +4: slots 0 (0x62a725), 79 (0x628f4b), 89 (0x628eb4), 90 (0x628f0e) and 170 (0x62a65f).
DIFF_TEST(cGZWinBtn_FaceThunks, 0x62a725)
{
    Services services;
    services(0);
    QueryThunk(ctx, Button(), "cGZWinBtn QueryInterface at +4", 0x62a725, 4);
    CaptionThunk(ctx, Button(), "cGZWinBtn SetCaption at +4", 0x628f0e, 4, 90, true);

    using SetIdFn = uint32_t(__thiscall *)(void *, uint32_t);
    factoryfx::RunThunk<SetIdFn>(ctx, Button(), "cGZWinBtn SetID at +4", 0x628f4b, 4, 79, 4, false,
                                 [](SetIdFn set, void *face, uint32_t seed) {
                                     drawfx::Note("set", set(face, seed * 0x01010101u + 1) & 0xffu);
                                 });
    using GetCaptionFn = void *(__thiscall *)(void *);
    factoryfx::RunThunk<GetCaptionFn>(ctx, Button(), "cGZWinBtn GetCaption at +4", 0x628eb4, 4, 89, 1, false,
                                      [](GetCaptionFn get, void *face, uint32_t) {
                                          const uint32_t caption = drawfx::Ptr(get(face));
                                          drawfx::Note("caption", caption);
                                      });
    using DeleteFn = void *(__thiscall *)(void *, uint32_t);
    factoryfx::RunThunk<DeleteFn>(ctx, Button(), "cGZWinBtn deleting destructor at +4", 0x62a65f, 4, 170, 2, true,
                                  [](DeleteFn destroy, void *face, uint32_t) {
                                      void *const object = static_cast<uint8_t *>(face) - 4;
                                      drawfx::Note("returned the object", destroy(face, 1) == object);
                                  });
}

// The constructor (0x62a298), the destructor (0x62a2cf) and the deleting destructor (0x62a306, flag 0 keeps the block)
// over a block filled with a pattern.
DIFF_TEST(cTSWinGenTransp_Lifetime, 0x62a298)
{
    using ConstructFn = void *(__thiscall *)(void *);
    using DestroyFn = void(__thiscall *)(void *);
    using DeleteFn = void *(__thiscall *)(void *, uint32_t);
    factoryfx::StandIns standIns;
    Services services;
    // Warm one-time window/service allocations on both sides before counting heap blocks (same as factoryfx::Run).
    for (int side = 0; side < 2; ++side) {
        drawfx::Side([&] { services(0); }, [&] {
            void *const face = side == 0 ? ctx.Original<void *(__cdecl *)()>(Transp().rva)() : Transp().ours();
            factoryfx::Slot<uint32_t>(face, 2);
        });
    }
    uint32_t kept = 0, freed = 0;
    for (uint32_t seed : fuzz::Seeds(24)) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side([&] { services(seed); }, [&] {
                difftest::AllocationCounter heap;
                void *const block = ::operator new(sizeof(cTSWinGenTransp));
                const uint8_t pattern = uint8_t(seed * 37 + 1);
                std::memset(block, pattern, sizeof(cTSWinGenTransp));
                void *const object =
                    side == 0 ? ctx.Original<ConstructFn>(0x62a298)(block) : static_cast<void *>(new (block) cTSWinGenTransp);
                drawfx::Note("object", drawfx::Ptr(object));
                factoryfx::NoteObject(block, sizeof(cTSWinGenTransp), Transp().pointers, pattern);
                auto *const window = static_cast<cTSWinGenTransp *>(object);
                const uint32_t flags = seed % 3;
                if (seed % 4 == 3) {
                    if (side == 0) ctx.Original<DestroyFn>(0x62a2cf)(object);
                    else window->cTSWinGenTransp::~cTSWinGenTransp();
                    ::operator delete(block);
                } else {
                    void *const result = side == 0 ? ctx.Original<DeleteFn>(0x62a306)(object, flags)
                                                   : factoryfx::Slot<void *>(object, 170, flags);
                    drawfx::Note("returned", result == block);
                    drawfx::Note("blocks left", uint32_t(heap.Blocks()));
                    if (flags & 1) ++freed;
                    else ++kept, ::operator delete(block);
                }
                heap.Stop();
                drawfx::Note("heap left", {uint32_t(heap.Blocks()), uint32_t(heap.Bytes())});
            });
            logs[side] = std::move(out.first);
            errors.insert(errors.end(), out.second.begin(), out.second.end());
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "cTSWinGenTransp lifetime", seed, errors)) return;
    }
    fuzz::RequireOccurred(ctx, "the block was kept", kept);
    fuzz::RequireOccurred(ctx, "the block was freed", freed);
}
