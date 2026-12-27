#pragma once
// What the tests of the live mode's simology, petology and pet career panels and of their pages share
// (tests/ui_winproc_live_panels_b*.cpp): on the world of the live mode panels (tests/ui_winproc_panel_fx.h) windows that keep
// their visibility and take a procedure, and the calls every page's test makes. How a scenario runs:
// tests/ui_winproc_live_panels_finish_fx.h.
#include "ui_winproc_live_panels_finish_fx.h"
#include "ui_winproc_panel_fx.h"
#include "ui_winproc_panel_job_parts_fx.h" // Canvas

#include <cstdint>
#include <initializer_list>
#include <string>

namespace livepb {

using namespace livefx;
using jobfx::Canvas;
using livefin::B;
using livefin::Calls;

constexpr uint32_t kClicked = 0x287259f6, kTextGroup = 0x7f96c284;
constexpr bool kBools[] = {true, false};

// The slots the panels use that World's windows lack.
inline void Dress(Win &w)
{
    KeepsVisibility(w);
    w.On<85, 0>([&w](const uint32_t *) { return w.flags &= ~1u, Log(w.name + ".Hide"), 0u; });
    w.On<3, 1>([&w](const uint32_t *a) {
        const auto *const message = reinterpret_cast<const WindowMessage *>(a[0]);
        return Log(w.name + ".DoMessage(" + X(message->id) + "," + X(message->param1) + "," + X(message->param2) + "," +
                   X(message->param3) + ")"),
               true;
    });
    w.On<6, 0>([](const uint32_t *) { return U(gWorld->winMgrService); });
    // Its children, as windows.
    w.On<37, 3>([&w](const uint32_t *a) {
        if (a[0] != kIidWin) std::abort();
        const auto visit = reinterpret_cast<bool(__cdecl *)(void *, uint32_t, void *, void *)>(a[1]);
        for (Obj *child : w.children) visit(&w, a[0], child->win, reinterpret_cast<void *>(a[2]));
        return true;
    });
    w.On<104, 0>([&w](const uint32_t *) { return Log(w.name + ".SetNeedsRedraw"), 0u; });
    // The filter is asked for a reference, as a window does, which goes at once.
    w.On<129, 1>([&w](const uint32_t *a) {
        auto *const filter = reinterpret_cast<uint32_t *>(a[0]);
        const uint32_t refs = CallSlot<uint32_t>(filter, 1);
        Log(w.name + ".AddMessageHook(for " + NameOf(filter[1]) + ", " + N(static_cast<int32_t>(refs)) + ")");
        CallSlot<uint32_t>(filter, 2);
        return true;
    });
    w.gen.On<3, 0>([&w](const uint32_t *) { return U(&w); });
}

struct LivePanelWorld : panelfx::PanelWorld {
    explicit LivePanelWorld(difftest::Context &ctx) : PanelWorld(ctx)
    {
        for (Win *w : {&window, &outer}) Dress(*w);
        winMgr.On<13, 2>([](const uint32_t *a) {
            const auto *const m = reinterpret_cast<const uint32_t *>(a[1]);
            return Log("post to " + NameOf(a[0]) + " " + X(m[0]) + "," + X(m[1]) + "," + X(m[2]) + "," + X(m[3])), true;
        });
    }
    Win &AddWin(Win &parent, const std::string &label, uint32_t id)
    {
        Win &child = PanelWorld::AddWin(parent, label, id);
        Dress(child);
        child.parent = &parent;
        return child;
    }
    template <class T> T &AddControl(Win &parent, const std::string &label, uint32_t id)
    {
        T &child = PanelWorld::AddControl<T>(parent, label, id);
        Dress(child.window);
        child.window.parent = &parent;
        return child;
    }
    // The four windows whose looks a sub-panel's slot 10 changes.
    void AddLooks(Win &parent)
    {
        for (const uint32_t id : {0xa1u, 0xa2u, 0xb1u, 0xb2u}) AddWin(parent, "look" + X(id), id);
    }
};

// ---- the callouts ----------------------------------------------------------------------------------------------------

inline void __fastcall StandRequestShow(cITSWinProcPopup *face, void *, void *window, uint32_t delay)
{
    Log("popup.RequestShow(" + NameOf(U(window)) + "," + N(static_cast<int32_t>(delay)) + ") in " +
        NameOf(U(static_cast<cTSWinProcPopup *>(face)->mParentWindow.mObject)));
}
// What every callout is made from, which has tests of its own.
struct CalloutStands {
    panelfx::PopupStands popup;
    panelfx::BaseStand<decltype(StandRequestShow)> request{0x74965d, cTSWinProcPopup::OwnFaceVTable(), 16, StandRequestShow};
};

// ---- scenarios -------------------------------------------------------------------------------------------------------

// livefin::Run, under a name that panelfx has no other function of.
template <class T, class Place, class Scenario>
void Play(difftest::Context &ctx, const std::string &what, const std::string &expected,
          const std::function<void(Place &)> &tweak, Scenario scenario)
{
    livefin::Run<T, Place>(ctx, what, expected, tweak, scenario);
}

// Every slot of cITSWinProcUCPSubPanel at +`face`. The panel shows and hides itself, tells whether it is shown and changes its
// looks; what `log` says is logged after each.
template <class T, class Place, class LogState>
void CallSubPanel(Calls<T, Place> &call, uint32_t face, LogState log)
{
    Log("window " + NameOf(call.template Face<uint32_t>(face, 15)));
    for (const uint32_t shown : {0u, 1u, 0x100u, 1u}) {
        call.template Face<void>(face, 7, shown);
        Log("shown " + B(call.template Face<uint32_t>(face, 8)));
        log();
    }
    for (const uint32_t look : {1u, 0u}) call.template Face<void>(face, 10, look);
    for (const uint32_t slot : {3u, 4u, 5u}) {
        Log("slot " + X(slot));
        call.template Face<void>(face, slot);
        log();
    }
    for (const uint32_t slot : {9u, 11u, 12u, 13u}) call.template Face<void>(face, slot, 1u);
}

} // namespace livepb
