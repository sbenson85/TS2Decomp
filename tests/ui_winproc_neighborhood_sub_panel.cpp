// Differential tests for cTSWinProcNeighborhoodSubPanel (lane 261225zl; src/ui/cTSWinProcNeighborhoodSubPanel.h). The game
// has no object of this class alone (its pages have the constructor inlined), so both sides enter the same page of ours:
// the original by its RVA, ours through our hooks' adapters and through the compiler's table.
//
// Narrowings:
//   - 0x74b5d7: the window's flag gets the caller's whole word (0x74b5e1); only its low byte is the bool, so only that is
//     compared.

#include "ui_nhood_dialogs_fx.h"

#include "ui/cTSWinProcNeighborhoodSubPanel.h"

namespace nhood_sub_panel_test {

using namespace nhoodfx;
using Panel = cTSWinProcNeighborhoodSubPanel;
using Face = cITSWinProcNeighborhoodSubPanel;
using A = cTSWinProcNeighborhoodSubPanelAdapters;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcNeighborhoodSubPanel+8", Panel::kOriginalFaceVTable, &Panel::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

struct Page : Panel {
    void Refresh() override { Log("Refresh, flags " + N(mWindow ? mWindow->SetFlag(0, 0) : 0)); }
};

enum Route { kOriginal, kAdapter, kTable, kRoutes };

struct PanelScene {
    Thing unknown{"unknown"};
    WindowThing window{"window", 1};
    WindowState state;
    bool isVisible = false;
    Page page;

    PanelScene()
    {
        AddWindowSlots(window, state);
        window.Answer(86, [this] { return Al(isVisible); });
    }
};

// Runs `body(scene, route)` on every route and compares the logs.
template <class Body> void EveryRoute(difftest::Context &ctx, const std::string &what, Body body)
{
    std::vector<std::string> logs[kRoutes];
    for (int route = 0; route < kRoutes; ++route) {
        gLog.clear();
        PanelScene scene;
        body(scene, static_cast<Route>(route));
        scene.page.mWindow = nullptr;
        Log("window refs " + N(scene.window.net));
        logs[route] = gLog;
    }
    gLog.clear();
    for (int route = 1; route < kRoutes; ++route) SameLogs(ctx, what + ", route " + N(route), logs[0], logs[route]);
}

DIFF_TEST(NeighborhoodSubPanel_QueryInterface, 0x74b235)
{
    using Fn = bool(__thiscall *)(Panel *, uint32_t, void **);
    const Fn fns[] = {ctx.Original<Fn>(0x74b235), reinterpret_cast<Fn>(&A::QueryInterface)};
    for (const uint32_t iid : {1u, cIGZWinProc::kIid, Face::kIid, Face::kIid + 1, 0u}) {
        EveryRoute(ctx, "iid " + Hex(iid), [&](PanelScene &s, Route route) {
            const auto ask = [&](void **out) {
                return route == kTable ? cc_test::CallSlot<bool>(&s.page, 0, iid, out) : fns[route](&s.page, iid, out);
            };
            void *out = &s;
            const bool found = ask(&out);
            const std::string at = out == &s ? "untouched" : N(int32_t(static_cast<uint8_t *>(out) - reinterpret_cast<uint8_t *>(&s.page)));
            Log("found " + N(found) + " " + at + " refs " + N(int32_t(vtpair::WordAt(&s.page, 4))));
            Log("no out " + N(ask(nullptr)));
        });
    }
}

DIFF_TEST(NeighborhoodSubPanel_SetShown, 0x74b5d7)
{
    using Fn = void(__thiscall *)(Face *, uint32_t);
    const Fn fns[] = {ctx.Original<Fn>(0x74b5d7), reinterpret_cast<Fn>(&A::SetShown)};
    for (const bool hasWindow : {false, true}) {
        for (const uint32_t shown : {0u, 1u, Al(false), Al(true)}) {
            for (const uint32_t flags : {0u, ~0u}) {
                EveryRoute(ctx, "window " + N(hasWindow) + " shown " + Hex(shown), [&](PanelScene &s, Route route) {
                    s.state.flags = flags;
                    if (hasWindow) s.page.SetWindow(s.window.As<ifaces::cIGZWin>());
                    Face *const face = &s.page;
                    if (route == kTable) cc_test::CallSlot<void>(face, 6, shown);
                    else fns[route](face, shown);
                    Log("flags " + Hex(s.state.flags));
                });
            }
        }
    }
}

DIFF_TEST(NeighborhoodSubPanel_IsShown, 0x74a71f)
{
    using Fn = bool(__thiscall *)(Face *);
    const Fn fns[] = {ctx.Original<Fn>(0x74a71f), reinterpret_cast<Fn>(&A::IsShown)};
    for (const bool hasWindow : {false, true}) {
        for (const bool visible : {false, true}) {
            EveryRoute(ctx, "window " + N(hasWindow) + " visible " + N(visible), [&](PanelScene &s, Route route) {
                s.isVisible = visible;
                if (hasWindow) s.page.SetWindow(s.window.As<ifaces::cIGZWin>());
                Face *const face = &s.page;
                Log("shown " + N(route == kTable ? cc_test::CallSlot<bool>(face, 7) : fns[route](face)));
                Log("window " + N(cc_test::CallSlot<void *>(face, 5) == (hasWindow ? s.window.get() : nullptr)));
            });
        }
    }
}

// The face's folded slots, which only our table leads to: against the bodies the game's table names.
DIFF_TEST(NeighborhoodSubPanel_Slots, 0x1aa15e)
{
    void **const game = ctx.image.At<void *>(Panel::kOriginalFaceVTable);
    for (const bool ours : {false, true}) {
        PanelScene s;
        Panel panel;
        Face *const face = &panel;
        void **const table = ours ? static_cast<void **>(*static_cast<void **>(static_cast<void *>(face))) : game;
        for (int turn = 0; turn < 2; ++turn) {
            void *const window = turn == 0 ? s.window.get() : nullptr;
            reinterpret_cast<void(__thiscall *)(Face *, void *)>(table[4])(face, window);
            void *const got = reinterpret_cast<void *(__thiscall *)(Face *)>(table[5])(face);
            reinterpret_cast<void(__thiscall *)(Face *)>(table[3])(face);
            ++ctx.cases;
            if (got != window || s.window.net != (turn == 0 ? 1 : 0))
                ctx.Fail("%s: turn %d: refs %d", ours ? "ours" : "original", turn, s.window.net);
        }
        const uint32_t refs = reinterpret_cast<uint32_t(__thiscall *)(Face *)>(table[1])(face);
        reinterpret_cast<uint32_t(__thiscall *)(Face *)>(table[1])(face);
        const uint32_t left = reinterpret_cast<uint32_t(__thiscall *)(Face *)>(table[2])(face);
        ++ctx.cases;
        if (refs != 1 || left != 1) ctx.Fail("%s: counts %u, %u", ours ? "ours" : "original", refs, left);
    }
}

} // namespace nhood_sub_panel_test
