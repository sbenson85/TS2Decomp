// Differential tests for the base of the live mode panels (docs/subsystems/ui-game.md, "UI bridge and live mode panels"):
//   - cTSWinProcLivePanelBase  (0xb8 bytes, vtables 0xdfc040, +8 0xdfc0c4, +0x14 0xdfc108, +0x18 0xdfc11c)
//   - the small functions the panels call: SetChildUserData (0x9352b0), the stopwatch's mode (0x1c981d) and the
//     constructor of the notification set (0x6225c9)
//
// A scenario runs on an object the original's constructor made, on ours, and on ours with the image's tables and the hook
// rows in them (tests/ui_vacation_dialogs_fx.h); functions that are no slots are the original's code or what their hook row
// installs. The class is abstract, so slot 25 (SelectPanel) is the test's on all three.
// Only calls with an effect are logged: a getter's answer shows in what is done with it. The stopwatches' readings are stood
// in on both sides (0x1c95cf, 0x1c9256, 0x1c95ec, 0x1c9842), so a scenario sets the time.
//
// Slots: 0 0x778d46, 3 0x77889e, 5 0x778665, 6 0x77920c, 7 0x779525, 24 0x779776, 26 0x77943c, 27 0x779676, 28 0x7795a2,
// 29 0x778b77, 30 0x778ca6, 31 0x778bf7; at +8 slot 9 0x778d1e; at +0x18 slot 3 0x7786ed.
//
// Narrowings:
//   - 0x778514: the heads of the two sets (+0x44, made at 0x778582, and +0x50, at 0x778593) are nodes of their own on each
//     side; the ids in them are compared instead.
//   - 0x779776: only runs with the blinking button, which the original uses unchecked (0x7798ad, 0x779869), as ours.
//   - 0x7795a2: a Sim with person data always has a neighbour here; the original uses it unchecked (0x77964d), as ours.
//   - 0x6225c9: the original stores the table of an abstract base (0x6225ec) that ours has no class for; ours stores
//     cNotificationHelp1's. The callers store that one next (0x778598). The table word is not compared.
#include "ui_live_panel_fx.h"

#include "rz/cNotificationHelp1.h"
#include "rz/cRZStopwatch.h"
#include "ui/cTSWinProcLivePanelBase.h"

#include <cstdint>
#include <functional>
#include <random>
#include <string>

using namespace livefx;
using Base = cTSWinProcLivePanelBase;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcLivePanelBase+0", Base::kOriginalVTable, &Base::OwnVTable},
    {"cTSWinProcLivePanelBase+8", Base::kOriginalFaceVTable, &Base::OwnFaceVTable},
    {"cTSWinProcLivePanelBase+20", Base::kOriginalLiveVTable, &Base::OwnLiveVTable},
    {"cTSWinProcLivePanelBase+24", Base::kOriginalTargetVTable, &Base::OwnTargetVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

void LogSelect(int32_t index, uint32_t sound) { Log("SelectPanel(" + N(index) + "," + N(sound & 0xff) + ")"); }

// The least a derived panel must have.
struct Panel final : Base {
    void SelectPanel(int32_t index, bool sound) override { LogSelect(index, sound); }
    void TogglePanel() override { std::abort(); }
};
static_assert(sizeof(Panel) == sizeof(Base));

const ClassFacts kPanel{
    0xb8, 0x778514, 0x63e7dc, {{0, 0xdfc040, 32}, {8, 0xdfc0c4, 16}, {0x14, 0xdfc108, 4}, {0x18, 0xdfc11c, 4}}};

} // namespace

namespace vacdlg {
template <> const ClassFacts &FactsOf<Panel>() { return kPanel; }
} // namespace vacdlg

namespace {

constexpr uint32_t kMessageServerService = 0x64063387, kMessageServerIid = 0xc1085722, kMessageTargetIid = 0xe98b2f57,
                   kMessageServer2Service = 0x04fa845b, kMessageServer2Iid = 0x652294c7, kMessage2StandardIid = 0x65297976;

struct SubPanel : Obj {
    explicit SubPanel(const std::string &label) : Obj(label)
    {
        On<9, 1>([this](const uint32_t *a) { return Log(name + ".Shown(" + N(a[0] & 0xff) + ")"), 0u; });
        On<13, 1>([this](const uint32_t *a) { return Log(name + ".SetPerson(" + NameOf(a[0]) + ")"), 0u; });
    }
};

struct PanelWorld : SeasonsWorld {
    Win window{"panel", 0x500}, mark{"mark", Base::kOnActiveLotMark}, picturePlace{"picturePlace", Base::kSelectedPersonPicture};
    Button pause{"pause", Base::kPauseButton}, normal{"normal", Base::kNormalSpeedButton}, fast{"fast", Base::kFastSpeedButton},
        fastest{"fastest", Base::kFastestSpeedButton}, blinking{"blinking", Base::kClockButton};
    WheelWindow wheel;
    Obj messageServer2{"messageServer2"}, target{"windowTarget"}, picture{"picture"}, held{"held"};
    SubPanel panels[3] = {SubPanel("panel0"), SubPanel("panel1"), SubPanel("panel2")};
    Person person{"person"}, otherPerson{"otherPerson"};
    Obj *selected = &person;
    uint32_t activeLot = 0x1234, panelMode = 0;
    int32_t gameSpeed = 2, blinkGlobal = 0;
    bool paused = false;
    uint32_t buttonStyle = 0;
    uint32_t elapsed[2] = {0, 0}; // by stopwatch, +0x58 and +0xa0
    const Base *subject = nullptr; // whose stopwatches are running
    static inline PanelWorld *sWorld = nullptr;

    explicit PanelWorld(difftest::Context &ctx) : SeasonsWorld(ctx)
    {
        const Handler services = framework.on[5];
        framework.On<5, 3>([this, services](const uint32_t *a) {
            Obj *server = nullptr;
            if (a[0] == kMessageServerService && a[1] == kMessageServerIid) server = &messageServer;
            if (a[0] == kMessageServer2Service && a[1] == kMessageServer2Iid) server = &messageServer2;
            if (!server) return services(a);
            ++server->refs;
            Put(a[2], server);
            return 1u;
        });
        messageServer.faces[kMessageServerIid] = &messageServer;
        messageServer.On<4, 2>([](const uint32_t *a) {
            const auto *const message = reinterpret_cast<const uint32_t *>(a[0]);
            Log("post " + X(message[0]) + " " + X(message[1]) + " " + X(message[2]) + " " + X(message[3]) + ", " + N(a[1] & 0xff));
            return 1u;
        });
        messageServer.On<5, 2>([](const uint32_t *a) { return Log("add " + NameOf(a[0]) + " " + X(a[1])), 1u; });
        messageServer.On<6, 2>([](const uint32_t *a) { return Log("remove " + NameOf(a[0]) + " " + X(a[1])), 1u; });
        // The targets here are the panel's own face and its picture's.
        messageServer2.On<5, 2>([](const uint32_t *a) { return Log("add2 " + X(a[1])), 1u; });
        messageServer2.On<6, 2>([](const uint32_t *a) { return Log("remove2 " + X(a[1])), 1u; });

        for (Win *w : {&window, &mark, &picturePlace, &pause.window, &normal.window, &fast.window, &fastest.window,
                       &blinking.window}) {
            KeepsVisibility(*w);
            w->flags = 1;
            w->On<99, 1>([w](const uint32_t *a) { return Log(w->name + ".SetUserData(" + NameOf(a[0]) + ")"), 0u; });
            watched.push_back(w);
        }
        window.faces[kMessageTargetIid] = &target;
        for (Button *button : {&pause, &normal, &fast, &fastest, &blinking}) watched.push_back(button);
        window.children = {&pause, &normal, &fast, &fastest, &blinking, &mark, &picturePlace, &wheel.window};
        pause.On<4, 1>([this](const uint32_t *a) { return (buttonStyle & a[0]) ? 0xffu : 0xabcdef00u; });
        pause.On<5, 2>([this](const uint32_t *a) {
            buttonStyle = (a[1] & 0xff) != 0 ? buttonStyle | a[0] : buttonStyle & ~a[0];
            return Log("pause.SetStyle(" + X(a[0]) + "," + N(a[1] & 0xff) + ")"), 1u;
        });

        toolbar.On<16, 3>([](const uint32_t *a) {
            return Log("toolbar.SetGameSpeed(" + N(a[0]) + "," + N(a[1] & 0xff) + "," + N(a[2] & 0xff) + ")"), 0u;
        });
        toolbar.On<17, 2>([](const uint32_t *a) {
            return Log("toolbar.SetPaused(" + N(a[0] & 0xff) + "," + N(a[1] & 0xff) + ")"), 0u;
        });
        toolbar.Get<23>(panelMode);
        toolbar.On<38, 1>([](const uint32_t *a) { return Log("toolbar.FollowPerson(" + NameOf(a[0]) + ")"), 1u; });
        toolbar.On<41, 2>([](const uint32_t *a) { return Log("toolbar.41(" + NameOf(a[0]) + "," + N(a[1]) + ")"), 0u; });
        toolbar.Get<43>(activeLot);
        simulator.On<15, 1>([this](const uint32_t *a) {
            if (a[0] != 0x33) std::abort();
            return static_cast<uint32_t>(blinkGlobal);
        });
        simulator.Get<21>(gameSpeed);
        simulator.Get<26>(paused);
        bridge.GetObj<9>(selected);
        picture.On<8, 1>([](const uint32_t *a) { return Log("picture.SetImageKey(" + NameOf(a[0]) + ")"), 1u; });
        picture.On<12, 1>([](const uint32_t *a) { return Log("picture.SetCaption(" + std::string(Text(a[0])) + ")"), 0u; });
        AddNeighbor(12, 0x1234, "Ada", "Bee");
        AddNeighbor(-3, 0x1235, "Cy", "Dee");
        otherPerson.row = 0xfffd;
        otherPerson.guid = 0x1235;
        for (uint16_t entry = 0x1f; entry <= 0x22; ++entry) Text_(0x7f96c284, 0x89, entry, "state" + N(entry));
        Text_(0x7f96c284, 0xc8, 0x1b, "young state");
        wheel.Watch(*this);
        for (const Obj *object : std::initializer_list<const Obj *>{&messageServer, &messageServer2, &target, &picture, &held,
                                                                     &person, &otherPerson, &panels[0], &panels[1], &panels[2],
                                                                     &simulator})
            watched.push_back(object);
        sWorld = this;
    }
    template <class T> void RemovePart(T &part) { std::erase(window.children, static_cast<Obj *>(&part)); }
    void RemoveToolbar() { cells.Set(0x10cc28c, nullptr), cells.Set(0x10c9378, nullptr); }
    void RemoveSimulator()
    {
        cells.Set(0x10cc2ac, nullptr);
        globals.On<3, 0>([](const uint32_t *) { return 0u; });
    }
};

// ---- the stopwatches -------------------------------------------------------------------------------------------------

int WatchIndex(const cRZStopwatch *watch)
{
    const auto at = reinterpret_cast<const uint8_t *>(watch) - reinterpret_cast<const uint8_t *>(PanelWorld::sWorld->subject);
    if (at == 0x58) return 0;
    if (at == 0xa0) return 1;
    std::abort();
}
// Not the plain comparison: the linker would fold it with cRZStopwatch::IsRunning, which then jumps to itself.
bool __fastcall StandIsRunning(const cRZStopwatch *watch) { return WatchIndex(watch) >= 0 && watch->mStart != 0; }
uint32_t __fastcall StandElapsed(const cRZStopwatch *watch) { return PanelWorld::sWorld->elapsed[WatchIndex(watch)]; }
void __fastcall StandRestart(cRZStopwatch *watch)
{
    Log("restart " + N(WatchIndex(watch)));
    watch->mStart = 1;
}
void __fastcall StandStop(cRZStopwatch *watch)
{
    Log("stop " + N(WatchIndex(watch)));
    watch->mStart = 0;
}
struct WatchStands {
    shape::StandIn isRunning{0x1c95cf, &cRZStopwatch::IsRunning, &StandIsRunning};
    shape::StandIn elapsed{0x1c9256, &cRZStopwatch::Elapsed, &StandElapsed};
    shape::StandIn restart{0x1c95ec, &cRZStopwatch::Restart, &StandRestart};
    shape::StandIn stop{0x1c9842, &cRZStopwatch::Stop, &StandStop};
};

// ---- scenarios -------------------------------------------------------------------------------------------------------

void __fastcall StandSelectPanel(void *, void *, int32_t index, uint32_t sound) { LogSelect(index, sound); }

struct Calls {
    difftest::Context &ctx;
    Subject<Panel> &subject;
    PanelWorld &world;
    template <class R, class... A> R Rva(uint32_t rva, A... a) { return CallRva<R>(ctx, subject.route, rva, subject.get(), a...); }
    template <class R, class... A> R Slot(unsigned slot, A... a) { return subject.Call<R>(slot, a...); }

    bool Attach() { return Slot<bool>(6, world.window.As<void>(), static_cast<void *>(nullptr)); }
    bool Detach() { return Slot<bool>(7, world.window.As<void>(), static_cast<void *>(nullptr)); }
    // What Attach would set, without its picture.
    void SetFields()
    {
        Panel *const panel = subject.get();
        panel->mSecond.Assign(&world.window);
        panel->mPauseButton = world.pause.As<cIGZWinBtn>();
        panel->mBlinkingButton = world.blinking.As<cIGZWinBtn>();
        panel->mOnActiveLotMark = world.mark.As<ifaces::cIGZWin>();
        panel->mPersonPicture = world.picture.As<cITSWinProcThumbnail>();
        panel->mPerson = world.person.As<cITSPerson>();
    }
    void AddPanels()
    {
        Obj *const windows[] = {&world.mark, &world.picturePlace, nullptr};
        Obj *const panels[] = {&world.panels[0], nullptr, &world.panels[2]};
        for (int i = 0; i < 3; ++i)
            Log("panel " + N(Rva<int32_t>(0x778697, static_cast<void *>(windows[i]), static_cast<void *>(panels[i]))));
    }
    void LogState()
    {
        const Panel *const panel = subject.get();
        Log("held: " + NameOf(U(panel->mSecond.mObject)) + ", " + NameOf(U(panel->mPauseButton.Get())) + ", " +
            NameOf(U(panel->mBlinkingButton.Get())) + ", " + NameOf(U(panel->mOnActiveLotMark.Get())) + ", " +
            NameOf(U(panel->mPerson.Get())) + (panel->mPersonPicture ? ", picture" : "") + (panel->mSeasonWheel ? ", wheel" : ""));
        Log("name '" + std::string(panel->mPersonName.ToChar()) + "', state " + N(panel->mPersonState) + ", panels " +
            N(static_cast<int32_t>(panel->mPanels.size())) + ", open " + N(panel->mOpenPanel) + ", last " + N(panel->mLastOpenPanel));
    }
    void LogIds()
    {
        for (uint32_t id : subject->mMessageIds) Log("id " + X(id));
        for (uint32_t id : subject->mWindowMessages.mIds) Log("window id " + X(id));
    }
};

using Tweak = std::function<void(PanelWorld &)>;
const Tweak kAsItIs = [](PanelWorld &) {};

template <class Scenario>
void ComparePanel(difftest::Context &ctx, const std::string &what, const std::string &expected, const Tweak &tweak,
                  Scenario scenario)
{
    Compare<Panel, PanelWorld>(ctx, what, expected, tweak, [&](Subject<Panel> &subject, PanelWorld &world) {
        gLogReleases = false; // a scenario that turns it on means the destructor's too
        static void *sTable[32]; // still there when the object goes
        if (subject.route != Route::kOurs) { // the image's slot 25 is __purecall
            const void *table;
            std::memcpy(&table, subject.get(), sizeof table);
            std::memcpy(sTable, table, sizeof sTable);
            sTable[25] = reinterpret_cast<void *>(&StandSelectPanel);
            table = sTable;
            std::memcpy(static_cast<void *>(subject.get()), &table, sizeof table);
        }
        world.subject = subject.get();
        Calls call{ctx, subject, world};
        scenario(call);
    });
    gLogReleases = false;
}

} // namespace

DIFF_TEST(TSLivePanelBase_Construct, 0x778514)
{
    Stands stands;
    CheckConstructor<Panel>(ctx, 0x778514, 0x63e7dc, {0x44, 0x50}); // the heads of the two sets
    CheckDeleting<Panel>(ctx, 5, [](Panel &panel) { panel.mPersonName.FromChar("a person's name too long to be kept in place"); });
    ComparePanel(ctx, "message ids", "id 0xaceca4ee", kAsItIs, [](Calls &call) {
        call.LogIds();
        for (uint32_t rva : {0x778687u, 0x77868fu})
            for (uint32_t id : {0x82u, 0x7ab7ea7cu, 5u, 5u}) Log("listen " + N(call.Rva<bool>(rva, id)));
        call.LogIds();
        call.LogState();
    });
    ComparePanel(ctx, "the destructor lets go", "released", kAsItIs, [](Calls &call) {
        call.SetFields();
        call.AddPanels();
        call.subject->mUnidentified28 = call.world.held.As<cIGZUnknown>();
        call.subject->mFirst.Assign(&call.world.held);
        call.Rva<void>(0x778acf); // the season wheel
        gLogReleases = true;
    });
}

DIFF_TEST(TSLivePanelBase_QueryInterface, 0x778d46)
{
    Stands stands;
    ComparePanel(ctx, "interfaces", "+0x18", kAsItIs, [](Calls &call) {
        call.subject.Call<uint32_t>(1); // never down to none: that deletes it
        for (uint32_t face : {0u, 8u, 0x14u, 0x18u}) {
            for (uint32_t iid : {0x452294aau, 0x9154a270u, 0xcbb39432u, 1u, 0x8810u, 0u, 0x6727e2bcu}) {
                void *out = nullptr;
                const bool found = call.subject.CallFace<bool>(face, 0, iid, &out);
                Log(X(face) + ": " + X(iid) + " " + N(found) + (out ? " +" + X(U(out) - U(call.subject.get())) : " none") + ", " +
                    N(static_cast<int32_t>(call.subject.CallFace<uint32_t>(face, 1))));
                call.subject.CallFace<uint32_t>(face, 2);
                if (found) call.subject.CallFace<uint32_t>(face, 2);
            }
            Log("none " + N(call.subject.CallFace<bool>(face, 0, 0x452294aau, static_cast<void **>(nullptr))));
        }
    });
}

DIFF_TEST(TSLivePanelBase_Attach, 0x77920c)
{
    Stands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"no wheel", [](PanelWorld &w) { w.RemovePart(w.wheel.window); }},
        {"no picture", [](PanelWorld &w) { w.RemovePart(w.picturePlace); }},
        {"no buttons", [](PanelWorld &w) { w.RemovePart(w.pause), w.RemovePart(w.fast), w.RemovePart(w.blinking); }},
        {"no mark", [](PanelWorld &w) { w.RemovePart(w.mark); }},
    };
    for (const auto &[what, tweak] : variants) {
        ComparePanel(ctx, what, "attached ", tweak, [](Calls &call) {
            Log("attached " + N(call.Attach()));
            call.LogState();
            if (call.subject->mPersonPicture) {
                const auto *const picture = static_cast<cTSWinProcThumbnail *>(call.subject->mPersonPicture.Get());
                Log("small icon " + N(picture->mUseSmallIcon) + ", flag " + N(picture->mUsesCache));
            }
            call.AddPanels();
            call.subject->mPerson = call.world.person.As<cITSPerson>();
            gLogReleases = true;
            Log("detached " + N(call.Detach()));
            call.LogState();
        });
    }
    ComparePanel(ctx, "twice", "attached 1", kAsItIs, [](Calls &call) {
        for (int i = 0; i < 2; ++i) Log("attached " + N(call.Attach()));
        call.LogState();
        call.Detach();
    });
    ComparePanel(ctx, "no window", "attached 0", kAsItIs, [](Calls &call) {
        Log("attached " + N(call.Slot<bool>(6, static_cast<void *>(nullptr), static_cast<void *>(nullptr))));
        call.LogState();
    });
    ComparePanel(ctx, "user data", "found 1", kAsItIs, [](Calls &call) {
        for (uint32_t id : {uint32_t{Base::kFastSpeedButton}, 0x123u})
            Log("found " + N(CallFree<bool>(call.ctx, call.subject.route, 0x9352b0, call.world.window.As<void>(), id,
                                            call.world.held.As<void>())));
    });
}

DIFF_TEST(TSLivePanelBase_WindowMessages, 0x77889e)
{
    Stands stands;
    WatchStands watches;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"another lot", [](PanelWorld &w) { w.activeLot = 0x99; }},
        {"no person data", [](PanelWorld &w) { w.person.infoObj = nullptr; }},
        {"no toolbar", [](PanelWorld &w) { w.RemoveToolbar(); }},
        {"hidden", [](PanelWorld &w) { w.window.flags = 0; }},
        {"in a hidden window", [](PanelWorld &w) { w.window.parent = &w.wheel.window; }},
    };
    for (const auto &[what, tweak] : variants) {
        for (bool hasPerson : {true, false}) {
            ComparePanel(ctx, what + std::string(hasPerson ? "" : ", nobody"), "answer ", tweak, [&](Calls &call) {
                call.SetFields();
                if (!hasPerson) call.subject->mPerson = nullptr;
                for (uint32_t id : {0x2d924258u, 0x4d92425cu, 0x7ab7ea7cu, 0x12345u}) {
                    WindowMessage message{};
                    message.id = id;
                    Log("answer " + N(call.Slot<bool>(3, call.world.window.As<void>(), &message)));
                }
            });
        }
    }
    ComparePanel(ctx, "no window", "answer ", kAsItIs, [](Calls &call) {
        WindowMessage message{};
        message.id = 0x2d924258;
        Log("answer " + N(call.Slot<bool>(3, static_cast<void *>(nullptr), &message)));
    });
}

DIFF_TEST(TSLivePanelBase_SpeedButtons, 0x77943c)
{
    Stands stands;
    WatchStands watches;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"paused", [](PanelWorld &w) { w.paused = true; }},
        {"fast", [](PanelWorld &w) { w.gameSpeed = 3; }},
        {"fastest", [](PanelWorld &w) { w.gameSpeed = 4; }},
        {"another speed", [](PanelWorld &w) { w.gameSpeed = 1; }},
        {"mode 11", [](PanelWorld &w) { w.panelMode = 0xb; }},
        {"mode 11, paused", [](PanelWorld &w) { w.panelMode = 0xb, w.paused = true; }},
        {"no simulator", [](PanelWorld &w) { w.RemoveSimulator(); }},
        {"no toolbar", [](PanelWorld &w) { w.RemoveToolbar(); }},
        {"hidden", [](PanelWorld &w) { w.window.flags = 0; }},
    };
    for (const auto &[what, tweak] : variants) {
        ComparePanel(ctx, what, "answer ", tweak, [](Calls &call) {
            call.SetFields();
            for (int32_t button : {0x27d7258f, 0x57e01cc1, 0x37e01cc3, 0x47e01cc5, 0x37d82a93, 0}) {
                WindowMessage message{};
                message.id = WindowMessage::kCommand;
                message.param1 = 0x27d7258f;
                message.param2 = button;
                Log(X(static_cast<uint32_t>(button)));
                Log("answer " + N(call.Slot<bool>(26, call.world.window.As<void>(), &message)));
            }
            Log("answer " + N(call.Slot<bool>(27)));
        });
    }
    ComparePanel(ctx, "no window", "answer 0", kAsItIs, [](Calls &call) {
        WindowMessage message{};
        message.param2 = 0x27d7258f;
        Log("answer " + N(call.Slot<bool>(26, static_cast<void *>(nullptr), &message)));
        Log("answer " + N(call.Slot<bool>(27)));
    });
}

DIFF_TEST(TSLivePanelBase_Tick, 0x779776)
{
    Stands stands;
    WatchStands watches;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"another lot", [](PanelWorld &w) { w.activeLot = 0x99; }},
        {"no person data", [](PanelWorld &w) { w.person.infoObj = nullptr; }},
        {"blinking", [](PanelWorld &w) { w.blinkGlobal = 2; }},
        {"other bits", [](PanelWorld &w) { w.blinkGlobal = 0x7ffd; }},
        {"every bit", [](PanelWorld &w) { w.blinkGlobal = -1; }},
        {"a hidden button", [](PanelWorld &w) { w.blinking.window.flags = 0; }},
        {"no simulator", [](PanelWorld &w) { w.RemoveSimulator(); }},
        {"no toolbar", [](PanelWorld &w) { w.RemoveToolbar(); }},
    };
    for (const auto &[what, tweak] : variants) {
        for (int without = 0; without < 4; ++without) {
            ComparePanel(ctx, what + (without ? ", without " + N(without) : std::string()), "tick 1", tweak, [&](Calls &call) {
                call.SetFields();
                call.subject->mPersonName.FromChar("Ada");
                if (without == 1) call.subject->mPerson = nullptr;
                if (without == 2) call.subject->mOnActiveLotMark = nullptr;
                if (without == 3) call.subject->mPauseButton = nullptr;
                for (uint32_t running : {0u, 3u, 2u, 1u}) {
                    call.subject->mPauseBlink.mStart = running & 1;
                    call.subject->mButtonBlink.mStart = running >> 1;
                    for (uint32_t elapsed : {0u, 499u, 500u, 501u, 500u, 0xffffffffu}) {
                        call.world.elapsed[0] = elapsed;
                        call.world.elapsed[1] = elapsed;
                        Log("tick " + N(call.Slot<bool>(24, static_cast<void *>(nullptr))));
                    }
                }
                call.world.person.state = 4; // the caption follows the Sim's state
                call.Slot<bool>(24, static_cast<void *>(nullptr));
                call.LogState();
            });
        }
    }
}

DIFF_TEST(TSLivePanelBase_SelectedPerson, 0x7795a2)
{
    Stands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"another one", [](PanelWorld &w) { w.selected = &w.otherPerson; }},
        {"nobody", [](PanelWorld &w) { w.selected = nullptr; }},
        {"no person data", [](PanelWorld &w) { w.person.infoObj = nullptr; }},
        {"no bridge", [](PanelWorld &w) { w.bridgeObj = nullptr; }},
        {"no globals", [](PanelWorld &w) {
             w.person.infoObj = nullptr;
             w.cells.Set(0x10cc288, nullptr);
             w.cells.Set(0x10c9378, nullptr);
         }},
        {"in a state", [](PanelWorld &w) { w.person.state = 1; }},
    };
    for (const auto &[what, tweak] : variants) {
        for (bool hasPicture : {true, false}) {
            ComparePanel(ctx, what + std::string(hasPicture ? "" : ", no picture"), "updated 1", tweak, [&](Calls &call) {
                call.SetFields();
                call.AddPanels();
                if (!hasPicture) call.subject->mPersonPicture = nullptr;
                for (int i = 0; i < 2; ++i) {
                    Log("updated " + N(call.Slot<bool>(28)));
                    call.LogState();
                }
            });
        }
    }
}

DIFF_TEST(TSLivePanelBase_Caption, 0x778dea)
{
    Stands stands;
    for (bool youngAdult : {false, true}) {
        ComparePanel(ctx, youngAdult ? "a young adult" : "an adult", "SetCaption(Ada", kAsItIs, [&](Calls &call) {
            call.SetFields();
            call.world.person.youngAdult = youngAdult;
            call.subject->mPersonName.FromChar("Ada");
            for (uint32_t force : {0u, 1u, 0x100u, 0x80u}) {
                for (uint32_t state = 0; state < 17; ++state) {
                    call.world.person.state = state;
                    Log("state " + N(state));
                    call.Rva<void>(0x778dea, force);
                    call.Rva<void>(0x778dea, force);
                }
                call.world.person.state = 0xfffe;
                call.Rva<void>(0x778dea, force);
                call.LogState();
            }
        });
    }
    ComparePanel(ctx, "without a picture, data or person", "state 3", kAsItIs, [](Calls &call) {
        call.SetFields();
        call.world.person.state = 3;
        call.subject->mPersonPicture = nullptr;
        call.Rva<void>(0x778dea, 0u);
        call.LogState();
        call.world.person.state = 4;
        call.world.person.infoObj = nullptr;
        call.Rva<void>(0x778dea, 1u);
        call.subject->mPerson = nullptr;
        call.Rva<void>(0x778dea, 1u);
        call.LogState();
    });
}

DIFF_TEST(TSLivePanelBase_Panels, 0x778aac)
{
    Stands stands;
    for (bool hasPanels : {true, false}) {
        ComparePanel(ctx, hasPanels ? "panels" : "no panels", "entry ", kAsItIs, [&](Calls &call) {
            if (hasPanels) call.AddPanels();
            for (int32_t index : {0, 1, 2, 3, -1, -2, INT32_MIN, INT32_MAX}) {
                const auto *const entry = call.Rva<Base::PanelEntry *>(0x778aac, index);
                Log("entry " + N(index) + ": " + (entry ? N(static_cast<int32_t>(entry - call.subject->mPanels.data())) : "none"));
                call.Rva<void>(0x778daa, index);
                call.LogState();
                call.Rva<void>(0x7786e4);
                call.LogState();
                call.Rva<void>(0x778dca, index);
                call.LogState();
                call.subject->mOpenPanel = index;
                Log("open panel " + NameOf(U(call.Rva<void *>(0x778983))));
                Log("its window " + NameOf(U(call.Rva<void *>(0x778a18))));
                for (uint32_t shown : {1u, 0u, 0x100u, 0x80u}) call.subject.CallFace<void>(8, 9, shown);
            }
            Log("references " + N(call.world.panels[0].refs));
        });
    }
}

DIFF_TEST(TSLivePanelBase_Seasons, 0x778bf7)
{
    Stands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"no place for the wheel", [](PanelWorld &w) { w.RemovePart(w.wheel.window); }},
        {"no weather", [](PanelWorld &w) { w.weatherObj = nullptr; }},
        {"no such quadrant", [](PanelWorld &w) { w.quadrant = 4; }},
        {"no such season", [](PanelWorld &w) { w.season = 4; }},
        {"added days", [](PanelWorld &w) { w.daysAdded = 2, w.quadrant = 0, w.season = 3; }},
        {"too many days", [](PanelWorld &w) { w.daysLeft = 100; }},
    };
    for (const auto &[what, tweak] : variants) {
        ComparePanel(ctx, what, "season ", tweak, [](Calls &call) {
            call.SetFields();
            for (int i = 0; i < 2; ++i) {
                Log("season " + N(call.Slot<bool>(29)));
                Log("quadrant " + N(call.Slot<bool>(30)));
                Log("days " + N(call.Slot<bool>(31)));
                call.Rva<void>(0x779200);
                call.subject.CallFace<void>(8, 9, 1u);
                call.subject.CallFace<void>(8, 9, 0x100u);
                if (i == 0) call.Rva<void>(0x778acf);
            }
            call.LogState();
        });
    }
}

DIFF_TEST(TSLivePanelBase_Messages, 0x7786ed)
{
    Stands stands;
    WatchStands watches;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"hidden", [](PanelWorld &w) { w.window.flags = 0; }},
        {"no toolbar", [](PanelWorld &w) { w.RemoveToolbar(); }},
        {"a high object id", [](PanelWorld &w) { w.person.objectId = 0xffd8; }},
    };
    for (const auto &[what, tweak] : variants) {
        for (int without = 0; without < 3; ++without) {
            ComparePanel(ctx, what + (without ? ", without " + N(without) : std::string()), "done ", tweak, [&](Calls &call) {
                call.SetFields();
                call.Rva<void>(0x778acf);
                if (without == 1) call.subject->mPerson = nullptr;
                if (without != 2) call.AddPanels();
                Obj &message = call.world.Make<Obj>("message");
                uint32_t type = 0, data1 = 0;
                {
                    difftest::NotCounted quiet;
                    message.faces[kMessage2StandardIid] = &message;
                    message.Get<4>(type);
                    message.Get<9>(data1);
                }
                for (uint32_t id : {0x4b46aebfu, 0xaceca4eeu, 0xb23b7d66u, 0x1248d9c4u, 0x524924b7u, 0x524924bbu, 0x1234u}) {
                    type = id;
                    Log(X(id));
                    Log("done " + N(call.subject.CallFace<bool>(0x18, 3, &message)));
                }
                type = 0x82;
                for (uint32_t id : {41u, 0x10028u, 0xffd8u, 40u, 0xffffffd8u, 40u}) {
                    data1 = id;
                    Log("deleted " + X(id));
                    Log("done " + N(call.subject.CallFace<bool>(0x18, 3, &message)));
                    call.LogState();
                }
                {
                    difftest::NotCounted quiet;
                    message.faces.clear();
                }
                Log("done " + N(call.subject.CallFace<bool>(0x18, 3, &message)));
                Log("done " + N(call.subject.CallFace<bool>(0x18, 3, static_cast<void *>(nullptr))));
            });
        }
    }
    ComparePanel(ctx, "no window", "done 0", kAsItIs, [](Calls &call) {
        Log("done " + N(call.subject.CallFace<bool>(0x18, 3, &call.world.held)));
    });
}

// ---- the helper objects ----------------------------------------------------------------------------------------------

DIFF_TEST(LivePanel_SetStopwatchMode, 0x1c981d)
{
    std::mt19937 rng(0x1c981d);
    for (int32_t mode : {0, 1, 4, 6, -1, 0x12345678}) {
        uint32_t words[2][sizeof(cRZStopwatch) / 4];
        for (uint32_t &word : words[0]) word = rng();
        std::memcpy(words[1], words[0], sizeof words[0]);
        CallRva<void>(ctx, Route::kOriginal, 0x1c981d, words[0], mode);
        CallRva<void>(ctx, Route::kOurs, 0x1c981d, words[1], mode);
        ++ctx.cases;
        if (std::memcmp(words[0], words[1], sizeof words[0]) != 0) ctx.Fail("mode %d: the stopwatches differ", mode);
    }
}

DIFF_TEST(LivePanel_NotificationHelp, 0x6225c9)
{
    Stands stands;
    for (Route route : {Route::kOriginal, Route::kOurs}) {
        alignas(4) uint8_t memory[nRZSTD::cNotificationHelp1::kSize];
        std::memset(memory, 0xcd, sizeof memory);
        ctx.cases += 3;
        if (CallRva<void *>(ctx, route, 0x6225c9, memory) != memory) ctx.Fail("%s: does not return the object", RouteName(route));
        auto &ids = reinterpret_cast<nRZSTD::cNotificationHelp1 *>(memory)->mIds;
        if (!ids.empty() || ids.begin() != ids.end()) ctx.Fail("%s: the set is not empty", RouteName(route));
        ids.insert(3);
        ids.insert(1);
        if (*ids.begin() != 1 || ids.size() != 2) ctx.Fail("%s: the set does not work", RouteName(route));
        ids.~set();
    }
}
