// Differential tests for the hobbies page of the simology panel (docs/subsystems/ui-game/live-mode-panels.md):
//   - cTSWinProcPanelHobbyEnthusiasm  (0x18c bytes, vtables 0xdfd8b4, +8 0xdfd970, +0xc 0xdfd984, +0x160 0xdfd998, +0x164
//                                      0xdfd9dc)
//   - cTSWinProcEnthusiasmThumbnail   (0x2c bytes, vtables 0xdfdb10, +8 0xdfdb78)
//
// How a scenario runs: tests/ui_winproc_live_panels_finish_fx.h. The grid, the panel's base class, and the callout's base are
// stood in on both sides (tests/ui_winproc_panel_fx.h); they have tests of their own. The panel makes real thumbnails, and
// these real fill bars, callouts and routers. The Sim has a real inventory. Only calls with an effect are logged.
//
// Slots of the panel: 3 0x78a470, 5 0x78a340, 6 0x78bab2, 7 0x78bc1b, 28 0x78a362. Folded bodies, reached through the
// vtables: 0 0x661fd3, 25 0x661eff, 27 0x66235f, 35 0x661f12, 41 0x6627f0; at +0x160 4 and 5 0x660a04, 7 0x662417, 8 0x661f79,
// 10 0x662264. Members that are no slots: 0x78b277 ListHobbies, 0x78b19e RefreshCells. Slots of the thumbnail: 0 0x661f8e
// (folded), 5 0x78a321, 6 0x78b7ff, 7 0x78bbd8, 13 0x78bb30; at +8 3 0x78b356, 4 0x78b3d5, 5 0x78b03f. No slots: 0x78b465
// ShowPopup, 0x78a4b7 HidePopup.
//
// Narrowings:
//   - 0x78a0b7: what the grid's constructor leaves unset (called at 0x78a0cb) is zero in ours. The head of the set of message
//     ids (+0x17c) is a node of its own on each side, and of +0x188 only the byte is set (0x78a157).
//   - 0x78b7ff: the globals are there when the window has a bar: 0x78b948 uses them unchecked, as ours.
//   - 0x78b356 and 0x78b19e: a thumbnail with a window has a bridge: 0x78b387 and 0x78b1da use it unchecked, as ours.
//   - 0x78b465: the window's parent is there: 0x78b51d uses it unchecked, as ours.
//   - 0x662264: asked with 0 or 1 in its low byte only; the original flips bit 0 alone (0x66228a).
#include "ui_winproc_live_panels_b_fx.h"

#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ui/cTSWinProcEnthusiasmPopup.h"
#include "ui/cTSWinProcEnthusiasmThumbnail.h"
#include "ui/cTSWinProcPanelHobbyEnthusiasm.h"

#include <cstdint>
#include <initializer_list>
#include <string>
#include <utility>

using namespace livepb;
using Panel = cTSWinProcPanelHobbyEnthusiasm;
using Thumbnail = cTSWinProcEnthusiasmThumbnail;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcPanelHobbyEnthusiasm+0", Panel::kOriginalVTable, &Panel::OwnVTable},
    {"cTSWinProcPanelHobbyEnthusiasm+8", Panel::kOriginalGridVTable, &Panel::OwnGridVTable},
    {"cTSWinProcPanelHobbyEnthusiasm+12", Panel::kOriginalMsgTargetVTable, &Panel::OwnMsgTargetVTable},
    {"cTSWinProcPanelHobbyEnthusiasm+352", Panel::kOriginalFaceVTable, &Panel::OwnFaceVTable},
    {"cTSWinProcPanelHobbyEnthusiasm+356", Panel::kOriginalPanelVTable, &Panel::OwnPanelVTable},
    {"cTSWinProcEnthusiasmThumbnail+0", Thumbnail::kOriginalVTable, &Thumbnail::OwnVTable},
    {"cTSWinProcEnthusiasmThumbnail+8", Thumbnail::kOriginalFaceVTable, &Thumbnail::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const ClassFacts kPanelFacts{Panel::kSize,
                             0x78a0b7,
                             0x78a263,
                             {{0, Panel::kOriginalVTable, 46},
                              {8, Panel::kOriginalGridVTable, 4},
                              {0xc, Panel::kOriginalMsgTargetVTable, 4},
                              {0x160, Panel::kOriginalFaceVTable, 16},
                              {0x164, Panel::kOriginalPanelVTable, 3}}};
const ClassFacts kThumbnailFacts{
    Thumbnail::kSize, 0x78a064, 0x78a1a0, {{0, Thumbnail::kOriginalVTable, 25}, {8, Thumbnail::kOriginalFaceVTable, 7}}};

} // namespace

namespace vacdlg {
template <> const ClassFacts &FactsOf<Panel>() { return kPanelFacts; }
template <> const ClassFacts &FactsOf<Thumbnail>() { return kThumbnailFacts; }

// The panel's constructor takes an argument.
template <> class Subject<Panel> {
public:
    Subject(difftest::Context &ctx, Route itsRoute) : route(itsRoute), mCtx(ctx)
    {
        std::memset(mMemory, 0, sizeof mMemory);
        livefin::ConstructAt<Panel>(ctx, route, mMemory, true);
    }
    Subject(const Subject &) = delete;
    Subject &operator=(const Subject &) = delete;
    ~Subject() { livefin::DestructAt<Panel>(mCtx, route, mMemory); }
    Panel *get() { return reinterpret_cast<Panel *>(mMemory); }
    template <class R, class... A> R Call(unsigned slot, A... a) { return CallSlot<R>(mMemory, slot, a...); }
    template <class R, class... A> R CallFace(uint32_t offset, unsigned slot, A... a)
    {
        return CallSlot<R>(mMemory + offset, slot, a...);
    }

    const Route route;

private:
    difftest::Context &mCtx;
    alignas(8) uint8_t mMemory[sizeof(Panel)];
};
} // namespace vacdlg

namespace {

constexpr uint32_t kThumbnailIid = 0x0caa12a8, kEnthusiasmChanged = 0x33de9a8d, kDragged = 0x2c43a897;
constexpr uint32_t kFirstHobby = 0xcc, kTrueHobby = 0xd7, kHobbyToken = 0x53f9df4e;
constexpr uint32_t kMouseEntered = 0x1000, kMouseLeft = 0x2000;

struct HobbiesWorld : LivePanelWorld {
    Win listener{"listener", 0x700};
    cTSInventory items; // the Sim's
    std::set<uint32_t> missing; // parts the cells do not have
    bool takesBar = true, hasAnchor = true;
    int cellsMade = 0;

    explicit HobbiesWorld(difftest::Context &ctx) : LivePanelWorld(ctx)
    {
        Dress(listener);
        Watch(listener);
        AddLooks(window);
        for (uint16_t hobby = 1; hobby <= 11; ++hobby) {
            Text_(kTextGroup, 0xf2, hobby, "name " + N(hobby));
            Text_(kTextGroup, 0xf3, hobby, "description " + N(hobby));
        }
        for (uint32_t i = 0; i < 10; ++i) sim.data[kFirstHobby + i] = static_cast<uint16_t>(100 * i + 5);
        sim.data[kTrueHobby] = kFirstHobby + 1;
        for (panelfx::Sim *person : {&sim, &otherSim})
            person->On<146, 0>([this](const uint32_t *) { return U(static_cast<cITSInventory *>(&items)); });
        makePanel = [this] { return &MakeCell("cell" + N(cellsMade++) + "."); };
    }
    void AddAnchor()
    {
        difftest::NotCounted quiet;
        if (!hasAnchor) return;
        Win &anchor = AddWin(AddWin(window, "header", 0x77), "anchor", Thumbnail::kPopupAnchor);
        anchor.width = 321;
        for (int i = 0; i < 4; ++i) anchor.screen[i] = 400 + i;
    }
    // The hobbies whose meeting place the Sim knows.
    void AddToken(std::initializer_list<int16_t> hobbies)
    {
        difftest::NotCounted quiet;
        cITSInventoryToken *const token = cTSInventoryToken::Create();
        token->SetGuid(kHobbyToken);
        for (const int16_t hobby : hobbies) token->AddProperty(hobby);
        items.AddToken(token);
    }
    bool Has(uint32_t part) const { return missing.count(part) == 0; }
    Win &MakeCell(const std::string &label)
    {
        difftest::NotCounted quiet;
        Win &cell = Make<Win>(label + "window", 0x4906500e);
        Watch(cell);
        Dress(cell);
        cell.flags = 1;
        cell.parent = &window;
        if (Has(Thumbnail::kButton)) {
            Button &button = AddControl<Button>(cell, label + "button", Thumbnail::kButton);
            button.On<49, 1>([&button](const uint32_t *a) {
                return Log(button.name + ".SetCaption(" + Text(a[0]) + ")"), true;
            });
        }
        Win &inner = AddWin(cell, label + "inner", 0x70);
        if (Has(Thumbnail::kTrueHobbyMark)) AddControl<Bitmap>(inner, label + "trueHobby", Thumbnail::kTrueHobbyMark);
        if (Has(Thumbnail::kPlaceMark)) AddControl<Button>(cell, label + "place", Thumbnail::kPlaceMark);
        if (!Has(Thumbnail::kBar)) return cell;
        Win &bar = AddWin(cell, label + "bar", Thumbnail::kBar);
        bar.gen.On<7, 1>([this, &bar](const uint32_t *a) {
            Log(bar.name + ".SetWinProc");
            return takesBar && CallSlot<bool>(reinterpret_cast<void *>(a[0]), 6, static_cast<void *>(&bar),
                                              static_cast<void *>(nullptr));
        });
        return cell;
    }
};

struct HobbiesStands {
    panelfx::PanelStands panel;
    panelfx::GridStands grid;
    CalloutStands callout;
    shape::StandIn tokenCOM{0x1ae18d, &GZCOM, &vacdlg::StandTokenCOM}; // the classes themselves make nothing
};

using ThumbnailCalls = Calls<Thumbnail, HobbiesWorld>;
using PanelCalls = Calls<Panel, HobbiesWorld>;
using Tweak = std::function<void(HobbiesWorld &)>;
const Tweak kAsItIs = [](HobbiesWorld &) {};

// ---- the thumbnail ---------------------------------------------------------------------------------------------------

void LogThumbnail(ThumbnailCalls &call)
{
    Log("window " + NameOf(U(call->mWindow.Get())) + " " + NameOf(call.Face<uint32_t>(8, 6)) + (call->mBar ? ", bar" : "") +
        ", button " + NameOf(U(call->mButton.Get())) + ", true hobby " + NameOf(U(call->mTrueHobbyMark.Get())) + ", place " +
        NameOf(U(call->mPlaceMark.Get())) + ", bridge " + NameOf(U(call->mBridge.Get())) + ", hobby " + X(call->mHobby) +
        (call->mPopup ? ", callout about " + X(static_cast<cTSWinProcEnthusiasmPopup *>(call->mPopup.Get())->mEnthusiasm) : ""));
}
void LogBar(ThumbnailCalls &call, const std::string &when)
{
    if (!call->mBar) return Log(when);
    Log(when + ": value " + N(call->mBar->GetValue()) + ", changed " + N(call->mBar->IsChanged()));
}
void SetHobby(ThumbnailCalls &call, uint32_t personData) { call.Face<void>(8, 3, personData); }
Win &Attach(ThumbnailCalls &call)
{
    Win &cell = call.world.MakeCell("");
    Log("attached " + B(call.Attach(&cell)));
    return cell;
}

const std::pair<const char *, Tweak> kPartVariants[] = {
    {"as it is", kAsItIs},
    {"with testing cheats", [](HobbiesWorld &w) { w.cheats = true; }},
    {"no button", [](HobbiesWorld &w) { w.missing = {Thumbnail::kButton}; }},
    {"no bar", [](HobbiesWorld &w) { w.missing = {Thumbnail::kBar}; }},
    {"no marks", [](HobbiesWorld &w) { w.missing = {Thumbnail::kTrueHobbyMark, Thumbnail::kPlaceMark}; }},
    {"the bar is refused", [](HobbiesWorld &w) { w.takesBar = false; }},
};

} // namespace

DIFF_TEST(TSEnthusiasmThumbnail_Lifetime, 0x78a064) // and 0x78a1a0, 0x78a321, 0x661f8e
{
    HobbiesStands stands;
    livefin::CheckConstructed<Thumbnail>(ctx, {});
    livefin::CheckDeleted<Thumbnail>(ctx, 5, nullptr);
    livefin::CheckInterfaces<Thumbnail, HobbiesWorld>(ctx, {kThumbnailIid, 1u, livefin::kWinProcIid, 0u, 0x6ba17dc8u});
    Play<Thumbnail, HobbiesWorld>(ctx, "the destructor lets go", "trueHobby released", kAsItIs, [](ThumbnailCalls &call) {
        Attach(call);
        call.Do<void>(0x78b465, &Thumbnail::ShowPopup);
        gLogReleases = true;
    });
}

DIFF_TEST(TSEnthusiasmThumbnail_Attach, 0x78b7ff) // and 0x78bbd8
{
    HobbiesStands stands;
    const auto scenario = [](ThumbnailCalls &call) {
        Log("attached " + B(call.Attach(nullptr)));
        LogThumbnail(call);
        Win &cell = Attach(call);
        LogThumbnail(call);
        if (call->mBar) {
            cITSWinProcStepFillBar *const bar = call->mBar.Get();
            Log("bar of " + NameOf(U(bar->GetWindow())));
            for (const int32_t value : {2000, 7, -5}) { // between its ends
                bar->SetValue(value, false, false);
                LogBar(call, "set");
            }
        }
        gLogReleases = true;
        Log("detached " + B(call.Detach(&cell)));
        gLogReleases = false;
        LogThumbnail(call);
    };
    for (const auto &[what, tweak] : kPartVariants)
        Play<Thumbnail, HobbiesWorld>(ctx, what, "attached true", tweak, scenario);
    Play<Thumbnail, HobbiesWorld>(ctx, "no bridge", "attached true", [](HobbiesWorld &w) { w.RemoveBridge(); }, scenario);
    Play<Thumbnail, HobbiesWorld>(ctx, "no globals", "attached true",
                                  [](HobbiesWorld &w) { w.RemoveGlobals(), w.missing = {Thumbnail::kBar}; }, scenario);
}

DIFF_TEST(TSEnthusiasmThumbnail_Hobby, 0x78b03f) // and 0x78b356, 0x78bb30
{
    HobbiesStands stands;
    std::vector<std::pair<const char *, Tweak>> variants(std::begin(kPartVariants), std::end(kPartVariants));
    variants.push_back({"places known", [](HobbiesWorld &w) { w.AddToken({kFirstHobby, kFirstHobby + 3}); }});
    variants.push_back({"another place known", [](HobbiesWorld &w) { w.AddToken({kFirstHobby + 2}); }});
    variants.push_back({"a negative enthusiasm", [](HobbiesWorld &w) { w.sim.data[kFirstHobby + 1] = 0xfff0; }});
    variants.push_back({"no enthusiasm", [](HobbiesWorld &w) { w.sim.data[kFirstHobby + 1] = 0; }});
    variants.push_back({"a little enthusiasm", [](HobbiesWorld &w) { w.sim.data[kFirstHobby + 1] = 1; }});
    variants.push_back({"nobody", [](HobbiesWorld &w) { w.selected = nullptr; }});
    for (const auto &[what, tweak] : variants) {
        Play<Thumbnail, HobbiesWorld>(ctx, what, "SetFlag(0x1,1)", tweak, [](ThumbnailCalls &call) {
            Win &cell = Attach(call);
            for (const uint32_t hobby : {kFirstHobby + 1, kFirstHobby, 0u, kFirstHobby + 3}) {
                SetHobby(call, hobby);
                LogBar(call, "hobby " + X(hobby));
            }
            // Dragged by the player.
            for (const uint32_t slot : {13u, 3u}) {
                for (const uint32_t command : {kDragged, kDragged + 1}) {
                    if (call->mBar) call->mBar->SetValue(600 + static_cast<int32_t>(slot), false, false);
                    if (call->mBar) call->mBar->SetChanged(true);
                    Log("answer " + B(call.Send(slot, &cell, WindowMessage::kCommand, command, Thumbnail::kBar)));
                    LogBar(call, "dragged");
                }
            }
            for (const uint32_t token : {0u, 1u}) { // the panel gives it the token
                cITSInventoryToken *own = nullptr;
                if (token) own = FindHobbyToken(call.world.sim.As<cITSPerson>());
                Log("given");
                call.Face<void>(8, 5, own);
            }
            cell.flags = 0;
            if (call->mBar) call->mBar->SetChanged(true);
            call.Face<void>(8, 5, static_cast<void *>(nullptr));
            LogBar(call, "hidden");
        });
    }
    Play<Thumbnail, HobbiesWorld>(ctx, "without a window", "hobby 0xce", kAsItIs, [](ThumbnailCalls &call) {
        SetHobby(call, kFirstHobby + 2);
        call.Face<void>(8, 5, static_cast<void *>(nullptr));
        LogThumbnail(call);
    });
    Play<Thumbnail, HobbiesWorld>(ctx, "without a bridge", "hobby 0xce", [](HobbiesWorld &w) { w.RemoveBridge(); },
                                  [](ThumbnailCalls &call) {
        SetHobby(call, kFirstHobby + 2);
        Attach(call);
        call.Face<void>(8, 5, static_cast<void *>(nullptr));
        LogThumbnail(call);
    });
}

DIFF_TEST(TSEnthusiasmThumbnail_Texts, 0x78b3d5)
{
    HobbiesStands stands;
    for (const auto &[what, tweak] : kPartVariants) {
        Play<Thumbnail, HobbiesWorld>(ctx, what, "Set", tweak, [](ThumbnailCalls &call) {
            const cRZString name("cooking"), description("about food");
            const auto set = [&] {
                call.Face<void>(8, 4, static_cast<const cIGZString *>(&name), static_cast<const cIGZString *>(&description));
            };
            set();
            Attach(call);
            Log("Set");
            set();
        });
    }
}

DIFF_TEST(TSEnthusiasmThumbnail_Callout, 0x78b465) // and 0x78a4b7, 0x78bb30
{
    HobbiesStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"no anchor", [](HobbiesWorld &w) { w.hasAnchor = false; }},
        {"the callout does not load", [](HobbiesWorld &w) { w.popupLoads = false; }},
    };
    for (const auto &[what, tweak] : variants) {
        Play<Thumbnail, HobbiesWorld>(ctx, what, "popup.LoadWindow", tweak, [](ThumbnailCalls &call) {
            call.world.AddAnchor();
            call.Do<void>(0x78a4b7, &Thumbnail::HidePopup);
            call.Do<void>(0x78b465, &Thumbnail::ShowPopup); // without a window
            Win &cell = Attach(call);
            SetHobby(call, kFirstHobby + 4);
            for (const uint32_t over : {1u, 2u, 3u, 5u, 7u}) {
                for (const uint32_t what : {kMouseEntered, kMouseLeft, kMouseEntered | kMouseLeft}) {
                    Log("over " + X(over) + " " + X(what));
                    Log("answer " + B(call.Send(13, &cell, WindowMessage::kCommand, what, over)));
                }
                LogThumbnail(call);
                SetHobby(call, kFirstHobby + 4 + over);
            }
            call.Do<void>(0x78a4b7, &Thumbnail::HidePopup);
        });
    }
}

// ---- the panel -------------------------------------------------------------------------------------------------------

namespace {

void LogPanel(PanelCalls &call)
{
    Log("window " + NameOf(U(call->mWindow.Get())) + ", listener " + NameOf(U(call->mSizeListener.Get())) + ", bridge " +
        NameOf(U(call->mBridge.Get())) + ", " + N(call.Slot<int32_t>(25)) + " hobbies");
    for (const Panel::Hobby &hobby : call->mHobbies)
        Log(X(hobby.mPersonData) + " '" + hobby.mName.ToChar() + "' '" + hobby.mDescription.ToChar() + "'");
}
// Attached, with `count` cells in its window.
void Open(PanelCalls &call, uint32_t count)
{
    call.Attach(&call.world.window);
    call->mCells.reserve(8);
    for (uint32_t i = 0; i < count; ++i) {
        call->mCells.emplace_back();
        Log("made " + B(call.Slot<uint32_t>(28, static_cast<void *>(&call.world.window), &call->mCells.back())));
    }
    call->mVisibleCellCount = count;
}
// What the bars of the panel's thumbnails show.
void LogValues(PanelCalls &call)
{
    std::string values = "values";
    for (const Panel::GridCell &cell : call->mCells) {
        cRZAutoRefCount<cITSWinProcEnthusiasmThumbnail> thumbnail;
        if (cell.mWinProc) cell.mWinProc->QueryInterface(kThumbnailIid, thumbnail.AsPPVoid());
        values += !thumbnail ? " none" : " " + N(static_cast<Thumbnail *>(thumbnail.Get())->mBar->GetValue());
    }
    Log(values);
}

} // namespace

DIFF_TEST(TSPanelHobbies_Lifetime, 0x78a0b7) // and 0x78a263, 0x78a340, 0x661fd3
{
    HobbiesStands stands;
    // What the grid leaves unset, the head of the set, and the bytes after the flag.
    const std::set<uint32_t> skipped = {0x2c, 0x30, 0x80, 0x88, 0x8c, 0x90, 0xa0, 0xac, 0xb0, 0xb4, 0xb8, 0xbc, 0xc0, 0xc4,
                                        0xc8, 0xcc, 0xd0, 0xd4, 0xd8, 0xdc, 0xe0, 0xe4, 0xe8, 0xec, 0xf0, 0xf4, 0xf8, 0xfc,
                                        0x100, 0x104, 0x108, 0x10c, 0x110, 0x114, 0x118, 0x17c, 0x188};
    for (const bool forHumans : kBools) {
        livefin::CheckConstructed<Panel>(ctx, skipped, forHumans);
        bool made[2];
        for (const Route route : livefin::kBoth) {
            alignas(8) uint8_t memory[sizeof(Panel)];
            livefin::ConstructAt<Panel>(ctx, route, memory, forHumans);
            made[route == Route::kOurs] = reinterpret_cast<Panel *>(memory)->mForHumans;
            livefin::DestructAt<Panel>(ctx, route, memory);
        }
        ++ctx.cases;
        if (made[0] != forHumans || made[1] != forHumans) ctx.Fail("made for others: %d, ours %d", made[0], made[1]);
    }
    livefin::CheckDeleted<Panel>(ctx, 5, [](Panel &panel) { panel.mWindowMessages.mIds.insert(5); }, true);
    livefin::CheckInterfaces<Panel, HobbiesWorld>(ctx, {0x2c4484bfu, livefin::kSubPanelIid, 0x452294aau,
                                                       0x2c69749du, 1u, livefin::kWinProcIid, 0u, kThumbnailIid});
    Play<Panel, HobbiesWorld>(ctx, "message ids", "window id 0x33de9a8d", kAsItIs, [](PanelCalls &call) {
        for (const uint32_t id : call->mWindowMessages.mIds) Log("window id " + X(id));
    });
    Play<Panel, HobbiesWorld>(ctx, "the destructor lets go", "listener released", kAsItIs, [](PanelCalls &call) {
        Open(call, 2);
        call.Face<void>(0x160, 6, static_cast<void *>(&call.world.listener));
        gLogReleases = true;
    });
}

DIFF_TEST(TSPanelHobbies_Attach, 0x78bab2) // and 0x78bc1b, 0x78b277
{
    HobbiesStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"the grid does not attach", [](HobbiesWorld &w) { w.gridAttaches = false; }},
        {"no globals", [](HobbiesWorld &w) { w.RemoveGlobals(); }},
    };
    for (const auto &[what, tweak] : variants) {
        Play<Panel, HobbiesWorld>(ctx, what, "detached true", tweak, [](PanelCalls &call) {
            call->mFlags = 0xffffffff;
            for (int i = 0; i < 2; ++i)
                call->mThumbMarginX[i] = call->mThumbMarginY[i] = 9, call->mRows[i] = call->mMaxCells[i] = 77;
            Log("attached " + B(call.Attach(&call.world.window)));
            LogPanel(call);
            call.Do<void>(0x78b277, &Panel::ListHobbies); // again, over what it has
            call.Face<void>(0x160, 6, static_cast<void *>(&call.world.listener));
            LogPanel(call);
            gLogReleases = true;
            Log("detached " + B(call.Detach(&call.world.window)));
            gLogReleases = false;
            LogPanel(call);
        });
    }
}

DIFF_TEST(TSPanelHobbies_Cells, 0x78a362) // and 0x78b19e, 0x66235f, 0x661f12
{
    HobbiesStands stands;
    Play<Panel, HobbiesWorld>(ctx, "cells", "values 300 0 900", [](HobbiesWorld &w) { w.AddToken({kFirstHobby + 9}); },
                              [](PanelCalls &call) {
        Open(call, 3);
        const auto fill = [&call](Panel::GridCell &cell, uint32_t index) {
            Log("filled " + N(static_cast<int32_t>(index)) + " " + B(call.Slot<uint32_t>(27, &cell, index)));
        };
        for (const uint32_t index : {0u, 4u, 8u, 9u, 10u, 0xffffffffu}) fill(call->mCells[index % 3], index);
        LogValues(call);
        // The first cell has the last hobby now, the second the fifth, and the third the ninth.
        call.world.sim.data[kFirstHobby + 9] = 300;
        call.world.sim.data[kFirstHobby + 4] = 0xffff;
        call.world.sim.data[kFirstHobby + 8] = 900;
        call.Do<void>(0x78b19e, &Panel::RefreshCells);
        LogValues(call);
        Panel::GridCell empty;
        fill(empty, 0);
        call.Slot<void>(35, &empty);
        call.Slot<void>(35, &call->mCells[1]);
        for (uint32_t hobby = 0; hobby < 10; ++hobby) call.world.sim.data[kFirstHobby + hobby] = 440;
        call->mVisibleCellCount = 2; // not the third
        call.Do<void>(0x78b19e, &Panel::RefreshCells);
        LogValues(call);
        // A cell with something else in it.
        Obj foreign("other");
        empty.mWinProc = foreign.As<cIGZWinProc>();
        empty.mWindow = call.world.listener.As<ifaces::cIGZWin>();
        fill(empty, 0);
        call.Slot<void>(35, &empty);
        call->mCells.push_back(empty);
        call->mCells.emplace_back();
        call->mVisibleCellCount = 5;
        call.Do<void>(0x78b19e, &Panel::RefreshCells);
        LogValues(call);
        call->mCells.resize(3);
        empty.mWinProc = nullptr;
        Log("foreign " + N(foreign.refs));
    });
    const std::pair<const char *, Tweak> variants[] = {
        {"no script", [](HobbiesWorld &w) { w.scriptsLoad = false; }},
        {"no report", [](HobbiesWorld &w) { w.scriptsReport = false; }},
        {"no window", [](HobbiesWorld &w) { w.makePanel = [] { return nullptr; }; }},
    };
    for (const auto &[what, tweak] : variants) {
        Play<Panel, HobbiesWorld>(ctx, what, "made false", tweak, [](PanelCalls &call) {
            Panel::GridCell cell;
            Log("made " + B(call.Slot<uint32_t>(28, static_cast<void *>(&call.world.window), &cell)));
            Log("window " + NameOf(U(cell.mWindow.Get())) + (cell.mWinProc ? ", procedure" : ""));
        });
    }
}

DIFF_TEST(TSPanelHobbies_Messages, 0x78a470) // and 0x6627f0
{
    HobbiesStands stands;
    for (const bool shown : kBools) {
        for (const bool outerShown : kBools) {
            Play<Panel, HobbiesWorld>(ctx, "messages", shown && outerShown ? "values 0 500" : "answer ", [=](HobbiesWorld &w) {
                w.window.flags = shown, w.outer.flags = outerShown;
            }, [](PanelCalls &call) {
                Open(call, 2);
                for (uint32_t i = 0; i < 2; ++i) call.Slot<uint32_t>(27, &call->mCells[i], i);
                call.world.sim.data[kFirstHobby + 1] = 555;
                for (const uint32_t id : {3u, kEnthusiasmChanged + 1, kEnthusiasmChanged}) {
                    Log("answer " + X(id) + " " + B(call.Send(3, &call.world.window, id)));
                    LogValues(call);
                }
            });
        }
    }
    Play<Panel, HobbiesWorld>(ctx, "a new size", "listener.DoMessage(0x3,0x2c6b2ef8", kAsItIs, [](PanelCalls &call) {
        Open(call, 0);
        call.Slot<void>(41);
        call.Face<void>(0x160, 6, static_cast<void *>(&call.world.listener));
        call.Slot<void>(41);
    });
}

DIFF_TEST(TSPanelHobbies_SubPanel, 0x662417) // the slots at +0x160, whose bodies are folded
{
    HobbiesStands stands;
    Play<Panel, HobbiesWorld>(ctx, "sub-panel", "look0xb2", kAsItIs, [](PanelCalls &call) {
        const auto all = [&call](const std::string &when) {
            Log(when);
            CallSubPanel(call, 0x160, [&call] { LogPanel(call); });
        };
        all("without a window");
        call.Face<void>(0x160, 14, static_cast<void *>(&call.world.window));
        all("with one");
        call.Face<void>(0x160, 14, static_cast<void *>(nullptr));
        all("without it again");
    });
}
