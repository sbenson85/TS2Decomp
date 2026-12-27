// Differential test for cTSMainToolbar::OpenPieMenu, 0x621f50 (src/ui/cTSMainToolbarPieMenu.size.cpp): a click on an object
// opens the menu of what the selected Sim can do with it.
//
// Every object is a fake (ui_main_toolbar_fixture.h). Stood in for on both sides: the getters 0x9c5bd6 (the window manager,
// which may be missing) and 0x1ae18d (the class objects), 0x743aef (JoinFullName).
//
// Not compared: the call of an interaction's slot 21 (0x6221dc), whose answer the original drops.
#include "ui_main_toolbar_fixture.h"

#include "misc/UtilitiesC.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "ui/UINameText.h"

namespace toolbar_pie_menu_test {

using namespace toolbar_fx;
using Layout = cTSMainToolbarLayout;

enum : unsigned {
    kFace, kGlobals, kObjects, kObject, kOther, kPerson, kSim, kSimInfo, kBridge, kWindows, kInteractions, kCom, kMenu, kWindow,
    kInteraction, kLastInteraction = kInteraction + 2, kFakeCount,
};
Wide gFakes[kFakeCount];
Wide &W(unsigned i) { return gFakes[i]; }
Block gToolbar;
cRZString gLabels[3];

constexpr uint32_t kWindowsCell = 0x10f51ac;
void *__cdecl StandCom() { return &W(kCom); }
const cRZString *__cdecl StandFullName(const cRZString *first, const cRZString *last)
{
    static const cRZString name("Full Name");
    Ev(0x743aef);
    LogText(first->ToChar());
    LogText(last->ToChar());
    return &name;
}

void Build(std::mt19937 &rng, bool &hasGlobals)
{
    const auto draw = [&](uint32_t n) { return static_cast<uint32_t>(rng() % n); };
    const auto maybe = [&](unsigned fake, uint32_t oneIn) { return draw(oneIn) ? &W(fake) : nullptr; };
    svcfx::ResetAll();
    for (unsigned i = 0; i < kFakeCount; ++i) {
        W(i).Reset(i);
        svcfx::AddRange(&W(i), sizeof(Wide), 0x70000000u | i << 16);
    }
    gToolbar.Reset(W(kFace));
    svcfx::AddRange(&gToolbar, sizeof(gToolbar), 0x6d000000);
    W(kFace).On<87>("", 0x100u | draw(2));
    W(kGlobals).Returns<26>(maybe(kObjects, 16));
    W(kGlobals).Returns<15>(maybe(kBridge, 16));
    // The object may be gone the second time it is asked for, or no longer be available.
    const uint32_t gone = draw(10), unavailable = draw(10);
    static uint32_t asked;
    asked = 0;
    W(kObjects).On<29>("d", [=](uint32_t *) { return ++asked == gone ? 0u : P(&W(kObject)); });
    W(kObject).On<188>("", [=](uint32_t *) { return 0x100u | (asked != unavailable); });
    W(kObjects).On<30>("d", P(maybe(kOther, 4)));
    W(kObjects).Returns<39>(maybe(kPerson, 16));
    W(kPerson).On<56>("", 0x100u | (draw(6) == 0));
    W(kPerson).On<55>("", 0x100u | (draw(6) == 0));
    W(kPerson).On<46>("", 0x100u | (draw(6) == 0));
    W(kPerson).Returns<8>(&W(kSim));
    W(kSim).Returns<61>(&W(kSimInfo));
    const uint32_t named = draw(4);
    W(kSimInfo).On<49>("x", [named](uint32_t *a) {
        if (named & 1) At<cIGZString>(a[0])->FromChar("First");
        return named & 1;
    });
    W(kSimInfo).On<51>("x", [named](uint32_t *a) {
        if (named & 2) At<cIGZString>(a[0])->FromChar("Last");
        return named >> 1;
    });
    const uint32_t x = draw(2000), y = draw(2000);
    W(kWindows).On<34>("xx", [=](uint32_t *a) { return *At<uint32_t>(a[0]) = x, *At<uint32_t>(a[1]) = y, 1u; });
    Wide *const made = maybe(kInteractions, 16);
    W(kBridge).On<16>("ppdx", [made](uint32_t *a) { return Wide::Hand(made, a[3]); });
    W(kBridge).On<17>("ppp");
    W(kBridge).On<6>("p");
    const uint32_t count = draw(5) ? 1 + draw(3) : 0, missing = draw(12);
    W(kInteractions).On<5>("", count);
    W(kInteractions).On<6>("d");
    W(kInteractions).On<4>("d", [=](uint32_t *a) { return a[0] < count && a[0] != missing ? P(&W(kInteraction + a[0])) : 0u; });
    for (unsigned i = 0; i < 3; ++i) {
        gLabels[i].FromChar(i == 0 ? "Sit" : i == 1 ? "Play.../With" : "");
        W(kInteraction + i).On<21>("");
        W(kInteraction + i).Quiet(21);
        W(kInteraction + i).On<25>("", P(static_cast<cIGZString *>(&gLabels[i])));
    }
    W(kCom).On<3>("ddx", [](uint32_t *a) { return Wide::Hand(&W(kMenu), a[2]); });
    W(kMenu).Queries(0x22ba0121, &W(kWindow));
    W(kMenu).On<5>("dSdp");
    W(kMenu).On<6>("p");
    W(kWindow).On<90>("S");
    const uint32_t picked = 999 + draw(5), answer = draw(5) ? 0x16cce0e6 : draw(3);
    W(kMenu).On<3>("dddx", [=](uint32_t *a) { return *At<uint32_t>(a[3]) = picked, answer; });

    hasGlobals = draw(24) != 0;
    *GameAddress<void *>(svcfx::kAppCell) = &W(kGlobals);
    *GameAddress<void *>(kWindowsCell) = maybe(kWindows, 8);
}

} // namespace toolbar_pie_menu_test

using namespace toolbar_pie_menu_test;

DIFF_TEST(MainToolbar_OpenPieMenu, 0x621f50)
{
    char flag[4];
    svcfx::gTrace = GetEnvironmentVariableA("TS2_TEST_TRACE", flag, sizeof(flag)) != 0;
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    globals.SetWord(svcfx::kAppCell, 0);
    globals.SetWord(kWindowsCell, 0);
    static bool hasGlobals;
    static void *(__cdecl *const app)() = [] { return hasGlobals ? *GameAddress<void *>(svcfx::kAppCell) : nullptr; };
    shape::StandIn appGetter{0x20ddfb, &TSGlobals, app};
    shape::StandIn windows{0x9c5bd6, &GetCachedServiceObjectD, &CellGetter<kWindowsCell>};
    shape::StandIn com{0x1ae18d, &GZCOM, &StandCom};
    shape::StandIn fullName{0x743aef, &ui_text::JoinFullName, &StandFullName};
    for (uint32_t seed = 1; seed <= 6000; ++seed) {
        Blob results[2];
        for (int side = 0; side < 2; ++side) {
            if (svcfx::gTrace) std::fprintf(stderr, "seed %u side %d\n", seed, side);
            std::mt19937 rng(seed * 2654435761u + 5);
            Build(rng, hasGlobals);
            const uint32_t object = rng() % 5000, other = rng() % 2 ? rng() % 5000 : 0;
            if (side == 1)
                Layout::OpenPieMenu(gToolbar.Ours(), object, other);
            else
                ctx.Original<void(__thiscall *)(void *, uint32_t, uint32_t)>(0x621f50)(gToolbar.bytes, object, other);
            Blob &b = results[side];
            gToolbar.Log(b);
            for (const Wide &fake : gFakes) b.push_back(static_cast<uint32_t>(fake.refs));
            Finish(b);
        }
        if (!svcfx::Same(ctx, results[0], results[1], "OpenPieMenu", seed)) break;
    }
}
