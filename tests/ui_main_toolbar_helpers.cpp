// Differential tests for the small functions the main toolbar calls: 0x742c1c (ElidePath), 0x74360a (GetWindowFlagProperty),
// 0x54aaf0 (FindGlobalSimulationObject), 0x741eff (cTSUIKeyboardAndMouseRouter::Attach, with its visitor 0x741f3e), 0x690e7a and 0x691825 (the paint tools' statics); and the pairs of the compiler
// vtables of the toolbar and of what it makes (cTSUserToolHandler with its +0xc Release thunk 0x76c8f6, cTSMainToolbarEventSink, cTSWinProcPIP).
//
// Narrowings: ElidePath gets a path with two separators at least when it has to be cut: with fewer, 0x742e93 reads two widths
// that nothing has written. 0x742c37 needs the control manager, so there always is one.
#include "ui_main_toolbar_fixture.h"

#include "game/vtable.h"
#include "rz/MiscHelpersB.h"
#include "rz/cGZAllocatorService.h"
#include "rz/cRZString.h"
#include "ui/ElidePath.h"
#include "ui/PaintToolStatics.h"
#include "ui/UIQueries.h"
#include "ui/cTSMainToolbarEventSink.h"
#include "ui/cTSUIKeyboardAndMouseRouter.h"
#include "ui/cTSUserToolHandler.h"
#include "ui/cTSWinProcPIP.h"

// The compiler's tables by names a pair can take the address of.
#define OWN_VTABLE(Name, Decorated)                                                                                     \
    extern "C" const OwnedVTable ts2test_##Name##_vftable;                                                             \
    __pragma(comment(linker, "/alternatename:_ts2test_" #Name "_vftable=" Decorated))
OWN_VTABLE(Toolbar_service, "??_7cTSMainToolbar@@6BcIGZSystemService@@@")
OWN_VTABLE(Toolbar_unknown, "??_7cTSMainToolbar@@6BcRZUnknownMT@@@")
OWN_VTABLE(Toolbar_toolbar, "??_7cTSMainToolbar@@6BcITSMainToolbar@@@")
OWN_VTABLE(Toolbar_target, "??_7cTSMainToolbar@@6BcIGZMessageTarget@@@")
OWN_VTABLE(Toolbar_target2, "??_7cTSMainToolbar@@6BcIGZMessageTarget2@@@")
OWN_VTABLE(Toolbar_serializable, "??_7cTSMainToolbar@@6BcIGZSerializable@@@")
OWN_VTABLE(Handler_count, "??_7cTSUserToolHandler@@6BcRZRefCount@@@")
OWN_VTABLE(Handler_handler, "??_7cTSUserToolHandler@@6BcITSUserToolHandler@@@")
OWN_VTABLE(Handler_target2, "??_7cTSUserToolHandler@@6BcIGZMessageTarget2@@@")
OWN_VTABLE(EventSink, "??_7cTSMainToolbarEventSink@@6B@")
OWN_VTABLE(Pip_procedure, "??_7cTSWinProcPIP@@6BcRZWinProc4@@@")
OWN_VTABLE(Pip_pip, "??_7cTSWinProcPIP@@6BcITSWinProcPIP@@@")

namespace toolbar_helpers_test {

using namespace toolbar_fx;

#define VTABLE_ENTRY(Name, Rva) {"cTSMainToolbar: " #Name, Rva, []() -> const void * { return &ts2test_##Name##_vftable; }}
const vtpair::Entry kPairs[] = {
    VTABLE_ENTRY(Toolbar_service, 0xde1cd4),
    VTABLE_ENTRY(Toolbar_unknown, 0xde1d0c),
    VTABLE_ENTRY(Toolbar_toolbar, 0xde1d28),
    VTABLE_ENTRY(Toolbar_target, 0xde1ea4),
    VTABLE_ENTRY(Toolbar_target2, 0xde1eb8),
    VTABLE_ENTRY(Toolbar_serializable, 0xde1ecc),
    VTABLE_ENTRY(Handler_count, cTSUserToolHandler::kOriginalVTable),
    VTABLE_ENTRY(Handler_handler, cTSUserToolHandler::kOriginalHandlerVTable),
    VTABLE_ENTRY(Handler_target2, cTSUserToolHandler::kOriginalTargetVTable),
    VTABLE_ENTRY(EventSink, cTSMainToolbarEventSink::kOriginalVTable),
    VTABLE_ENTRY(Pip_procedure, cTSWinProcPIP::kOriginalVTable),
    VTABLE_ENTRY(Pip_pip, cTSWinProcPIP::kOriginalFaceVTable),
};
REGISTER_VT_PAIRS(kPairs);

enum : unsigned { kFirst, kSecond, kThird, kFakeCount = 12 };
Wide gFakes[kFakeCount];
Wide &W(unsigned i) { return gFakes[i]; }

struct Draws {
    std::mt19937 rng;
    explicit Draws(uint32_t seed) : rng(seed * 2654435761u + 17) {}
    uint32_t operator()(uint32_t n) { return static_cast<uint32_t>(rng() % n); }
};
void Reset()
{
    svcfx::ResetAll();
    for (unsigned i = 0; i < kFakeCount; ++i) {
        W(i).Reset(i);
        svcfx::AddRange(&W(i), sizeof(Wide), 0x70000000u | i << 16);
    }
}
void LogCounts(Blob &b)
{
    for (const Wide &fake : gFakes) b.push_back(static_cast<uint32_t>(fake.refs));
    Finish(b);
}

constexpr uint32_t kControlsCell = 0x10f51b0;

} // namespace toolbar_helpers_test

using namespace toolbar_helpers_test;

DIFF_TEST(ToolbarVTables, 0xde1cd4)
{
    // The tables the constructors store: each face's pair, at the offsets the originals store theirs.
    static constexpr uint32_t kFaces[] = {0, 4, 0x1c, 0x20, 0x24, 0x28};
    svcfx::AllocatorScope allocator;
    const auto &tables = shape::Ours<Sys>(kFaces);
    static constexpr uint32_t kGame[] = {0xde1cd4, 0xde1d0c, 0xde1d28, 0xde1ea4, 0xde1eb8, 0xde1ecc};
    for (unsigned i = 0; i < 6; ++i) {
        ctx.cases++;
        if (!vtpair::Same(GameAddress<void>(kGame[i]), tables.face[i])) ctx.Fail("face %u is not the pair of %08x", i, kGame[i]);
    }
}

DIFF_TEST(ElidePath_Run, 0x742c1c)
{
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    globals.SetWord(kControlsCell, P(&W(kFirst)));
    static const char *const kParts[] = {"C:", "Users", "a", "My Documents", "EA Games", "The Sims 2 Legacy", "Movies", "x_1", "movie_0001.avi", ""};
    for (uint32_t seed = 1; seed <= 6000; ++seed) {
        Blob results[2];
        for (int side = 0; side < 2; ++side) {
            Draws draw(seed);
            Reset();
            static cRZString ellipsis;
            ellipsis.FromChar(draw(4) ? "..." : "");
            W(kFirst).On<5>("d", P(draw(12) ? &W(kSecond) : nullptr));
            W(kFirst).On<35>("d", P(static_cast<cIGZString *>(&ellipsis)));
            const uint32_t wide = 1 + draw(9);
            W(kSecond).On<49>("xd", [wide](uint32_t *a) { // each letter has a width of its own
                uint32_t width = 0;
                for (uint32_t i = 0; i < a[1]; ++i) width += 2 + At<const uint8_t>(a[0])[i] % wide;
                return width;
            });
            std::string text = kParts[draw(10)];
            const uint32_t separators = 2 + draw(draw(2) ? 3 : 8);
            for (uint32_t i = 0; i < separators; ++i) text += (draw(3) ? '\\' : '/') + std::string(kParts[draw(10)]);
            cRZString path(text.c_str());
            const auto width = static_cast<int32_t>(draw(10) ? draw(static_cast<uint32_t>(text.size()) * 7 + 1) : draw(3) - 1);
            const uint32_t font = draw.rng();
            if (side == 1)
                ui_text::ElidePath(&path, font, width);
            else
                ctx.Original<void(__cdecl *)(void *, uint32_t, int32_t)>(0x742c1c)(&path, font, width);
            LogText(path.ToChar());
            Ev(static_cast<uint32_t>(path.mRefCount));
            LogCounts(results[side]);
        }
        if (!svcfx::Same(ctx, results[0], results[1], "ElidePath", seed)) break;
    }
}

DIFF_TEST(GetWindowFlagProperty_Run, 0x74360a)
{
    for (uint32_t seed = 1; seed <= 400; ++seed) {
        Blob results[2];
        for (int side = 0; side < 2; ++side) {
            Draws draw(seed);
            Reset();
            const bool has = draw(4) != 0;
            const uint32_t flag = draw(2), readable = draw(4) != 0;
            W(kFirst).On<126>("dx", [has](uint32_t *a) { return Wide::Hand(has ? &W(kSecond) : nullptr, a[1]); });
            W(kSecond).On<11>("x", [=](uint32_t *a) {
                if (readable) *At<uint8_t>(a[0]) = static_cast<uint8_t>(flag);
                return 0x5500u | readable;
            });
            auto *const window = draw(8) ? As<ifaces::cIGZWin>(&W(kFirst)) : nullptr;
            const uint32_t id = draw.rng();
            uint8_t value = static_cast<uint8_t>(draw(2));
            uint32_t found;
            if (side == 1) {
                bool flagValue = value != 0;
                found = GetWindowFlagProperty(window, id, &flagValue);
                value = flagValue;
            } else {
                found = ctx.Original<uint32_t(__cdecl *)(void *, uint32_t, void *)>(0x74360a)(window, id, &value) & 0xff;
            }
            Ev(found);
            Ev(value);
            LogCounts(results[side]);
        }
        if (!svcfx::Same(ctx, results[0], results[1], "flag property", seed)) break;
    }
}

DIFF_TEST(MessageRouter_Attach, 0x741eff)
{
    // Three windows in a tree; one of them, or none, is the router's target.
    static constexpr unsigned kTree[] = {kFirst, kSecond, kThird};
    using Visitor = uint32_t(__cdecl *)(void *, uint32_t, void *, void *);
    cTSUIKeyboardAndMouseRouter router;
    svcfx::AddRange(&router, sizeof(router), 0x6c000000);
    for (uint32_t seed = 1; seed <= 200; ++seed) {
        Blob results[2];
        for (int side = 0; side < 2; ++side) {
            Draws draw(seed);
            Reset();
            const uint32_t tree = draw(4);
            for (unsigned i = 0; i < 3; ++i) {
                W(kTree[i]).On<129>("p", draw.rng());
                W(kTree[i]).On<37>("dxp", [=](uint32_t *a) {
                    const auto visit = reinterpret_cast<Visitor>(static_cast<uintptr_t>(a[1]));
                    const auto child = [&](unsigned at) { Ev(visit(&W(kTree[i]), a[0], &W(kTree[at]), At(a[2])) & 0xff); };
                    if (i == 0 && tree > 0) child(1);
                    if (tree == 2 ? i == 0 : tree == 3 && i == 1) child(2);
                    return 1u;
                });
            }
            const uint32_t target = draw(4);
            router.mTarget = As<cIGZMessageTarget>(&W(target < 3 ? kTree[target] : kFakeCount - 1));
            auto *const window = As<ifaces::cIGZWin>(&W(kFirst));
            if (side == 1)
                router.Attach(window);
            else
                ctx.Original<void(__thiscall *)(void *, void *)>(0x741eff)(&router, window);
            LogCounts(results[side]);
        }
        if (!svcfx::Same(ctx, results[0], results[1], "attach", seed)) break;
    }
}

DIFF_TEST(FindGlobalSimulationObject_Run, 0x54aaf0)
{
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    globals.SetWord(svcfx::kAppCell, P(&W(kFirst)));
    for (uint32_t seed = 1; seed <= 1000; ++seed) {
        Blob results[2];
        for (int side = 0; side < 2; ++side) {
            Draws draw(seed);
            Reset();
            struct { Wide **first, **last, **capacity; } objects;
            Wide *list[4];
            const uint32_t count = draw(5);
            for (uint32_t i = 0; i < count; ++i) {
                Wide &object = W(3 + i), &attributes = W(7 + i);
                list[i] = draw(5) ? &object : nullptr;
                object.On<64>("", P(draw(5) ? &attributes : nullptr));
                attributes.On<3>("d", draw(3) ? draw(3) : 0x10001);
            }
            objects = {list, list + count, list + 4};
            W(kFirst).Returns<26>(&W(kSecond));
            W(kSecond).On<33>("", P(&objects));
            void *const found = side == 1 ? FindGlobalSimulationObject() : ctx.Original<void *(__cdecl *)()>(0x54aaf0)();
            Ev(Norm(P(found)));
            LogCounts(results[side]);
        }
        if (!svcfx::Same(ctx, results[0], results[1], "global object", seed)) break;
    }
}

DIFF_TEST(PaintToolStatics_Release, 0x690e7a)
{
    // 0x690e7a and 0x691825 are one body over two pairs of cells: {loaded, object}.
    struct { uint32_t rva, loaded, object; bool(__cdecl *ours)(); } const kKinds[] = {
        {0x690e7a, 0x10dce78, 0x10dce84, &ReleaseTerrainPaintStatics}, {0x691825, 0x10dceb0, 0x10dcebc, &ReleaseWaterStatics}};
    svcfx::Globals globals;
    for (const auto &kind : kKinds) globals.SetWord(kind.loaded, 0), globals.SetWord(kind.object, 0);
    for (uint32_t seed = 0; seed < 8; ++seed) {
        const auto &kind = kKinds[seed & 1];
        Blob results[2];
        for (int side = 0; side < 2; ++side) {
            Reset();
            for (const auto &each : kKinds) { // the other kind's stay as they are
                *GameAddress<uint8_t>(each.loaded) = seed >> 1 & 1;
                *GameAddress<void *>(each.object) = seed >> 2 & 1 ? &W(each.rva == 0x690e7a ? kFirst : kSecond) : nullptr;
            }
            Ev(side == 1 ? kind.ours() : ctx.Original<uint32_t(__cdecl *)()>(kind.rva)() & 0xff);
            for (const auto &each : kKinds) Ev(*GameAddress<uint8_t>(each.loaded)), Ev(Norm(*GameAddress<uint32_t>(each.object)));
            LogCounts(results[side]);
        }
        if (!svcfx::Same(ctx, results[0], results[1], "paint statics", seed)) break;
    }
}
