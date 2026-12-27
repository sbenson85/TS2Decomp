#pragma once
// The world of the live mode panel for a Sim (tests/ui_winproc_live_panel*.cpp): on the live mode panels' world
// (tests/ui_live_panel_fx.h) the panel's window with all its parts, a Sim with a life, a school and wants, the sub-panels
// as the COM makes them, and stand-ins on both sides for what has tests of its own or is not ours yet.
//
// A scenario runs on an object the original's constructor made and on ours. The rows of the class are not hooked but for
// Create (0x63f0fb), so there are no adapters to go through (docs/standalone-shape/dropping-adapters.md).
//
// Only calls with an effect are logged; a getter's answer shows in what is done with it.
//
// fakes: cITSWinProcFillBar, cITSWinProcStepFillBar, cITSWinAnimatedBMP, cITSWinProcUCPSubPanel, cITSWinProcPopup,
// fakes: cITSWinProcPanelWantsAndFears, cITSWinProcPanelRewards, cITSWinProcPanelJob, cITSWantSimulator, cITSUCPState,
// fakes: cITSMainToolbar, cIGZSndSys, cITSPerson, cITSNeighborhoodInfo, cITSGameStateController
#include "ui_winproc_panel_job_parts_fx.h"

#include "gz/cRZKeyboard.h"
#include "ts/VacationBooking.h"
#include "ts/cTSWantSimulator.h"
#include "ui/HoverProxies.h"
#include "ui/MotiveSimKinds.h"
#include "ui/cTSUIKeyboardAndMouseRouter.h"
#include "ui/cTSWinProcLivePanel.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <malloc.h>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace simpanel {
using namespace jobfx;

using Panel = cTSWinProcLivePanel;

inline const ClassFacts kFacts{Panel::kSize,
                               0x63de93,
                               0x63e1f7,
                               {{0, Panel::kOriginalVTable, 32},
                                {8, Panel::kOriginalFaceVTable, 16},
                                {0x14, Panel::kOriginalToggleVTable, 4},
                                {0x18, Panel::kOriginalTargetVTable, 4},
                                {0xb8, Panel::kOriginalPanelVTable, 5}}};
} // namespace simpanel

namespace vacdlg {
template <> inline const ClassFacts &FactsOf<simpanel::Panel>() { return simpanel::kFacts; }
} // namespace vacdlg

namespace simpanel {

constexpr uint32_t kTexts = 0x7f96c284; // their group
constexpr uint32_t kButtonIds[6] = {0x0d8ab291, 0x17defbf5, 0x57defbf4, 0x47defbf2, 0x8b85ba4e, 0x8b85badd};
constexpr uint32_t kPanelScripts[6] = {0x49064905, 0x49065002, 0x49065003, 0x49064820, 0x49064800, 0xc11f0009};
constexpr uint32_t kPanelClasses[6] = {0x47e17d13, 0x47e17d0e, 0x77e17d08, 0x0da73b79, 0x0d98cf24, 0xb534225f};
constexpr uint32_t kWantsClass = 0x4d8fb500, kWantsScript = 0x49064900;
constexpr uint32_t kFillBarClass = 0x4bdf049e, kStepBarClass = 0xcc30c4fb;
constexpr uint32_t kMarks[8] = {0xcd8b8b13, 0xcd8b8b11, 0xcd8b8b14, 0xcd8b8b15, 0xcd8b8b16, 0xcd8b8b12, 0xcd8b8b17, 0xcd8b8b18};
constexpr uint32_t kAgeWindows[11] = {0xad8a9f0b, 0xad8a9f0c, 0xad8a9f0d, 0xad8a9f0e, 0xad8a9f0f, 0xad8a9f1d,
                                      0xad8a9f1e, 0xad8a9f1f, 0xad8a9f1a, 0xad8a9f1b, 0xad8a9f1c};
constexpr uint32_t kAspirationTrigger = 0xbb0001, kInfluenceTrigger = 0xcc0001, kLifetimeTrigger = 0xaa0001,
                   kMoodTrigger = 0x49064809;
constexpr uint32_t kNarrowFrame = 0xa94e97e5, kWideFrame = 0x2e9cac56, kFrameEnd = 0xa94e97f1, kFrameAnimation = 0x0eb70b73,
                   kWantsHost = 0xa94e97e7, kSubPanelHost = 0xa94e97ea, kButtons = 0xa94e97f4, kFoldedButtons = 0xa94e97e8,
                   kMoodHost = 0x49064802, kFoldedMoodHost = 0x49064801, kRankWindow = 0x7235f4c8,
                   kVacationPart = 0x1320bd2f, kVacationLabel = 0x1320bd2c, kVacationHost = 0x1320bd2a,
                   kVacationChild = 0x1320bd2b, kFirstInfluence = 0xce9375a1, kFirstYear = 0xee9af901,
                   kGraduate = 0xee9af905, kLifetimeMark = 0x4bdeffb2, kPlatinumScoreMark = 0x4bdeffa2,
                   kAgeButton = 0xad8a9f10, kSemesterButton = 0xee9758c0, kVacationButton = 0x1320bd3a;

// A window procedure of a sub-panel as the COM makes it, with all its faces in one object.
struct SubPanel : Obj {
    Obj wants, job, rewards;
    bool shown = false, textChanges = true, showChanges = true;
    explicit SubPanel(const std::string &label)
        : Obj(label), wants(label + ".wants"), job(label + ".job"), rewards(label + ".rewards")
    {
        faces[0x22e85d8e] = this;
        faces[0xcbb39432] = this;
        On<4, 0>([this](const uint32_t *) { return Log(name + ".Update"), 0u; });
        On<5, 0>([this](const uint32_t *) { return Log(name + ".Layout"), 0u; });
        On<6, 1>([this](const uint32_t *a) { return Log(name + ".SetFirst(" + NameOf(a[0]) + ")"), 0u; });
        On<7, 1>([this](const uint32_t *a) {
            shown = (a[0] & 0xff) != 0;
            return Log(name + ".SetShown(" + B(a[0]) + ")"), 0u;
        });
        On<8, 0>([this](const uint32_t *) { return Al(shown); });
        On<9, 1>([this](const uint32_t *a) { return Log(name + ".Shown(" + S(a[0] & 0xff) + ")"), 0u; });
        On<10, 1>([this](const uint32_t *a) { return Log(name + ".10(" + S(a[0] & 0xff) + ")"), 0u; });
        On<13, 1>([this](const uint32_t *a) { return Log(name + ".SetPerson(" + NameOf(a[0]) + ")"), 0u; });
        wants.On<4, 1>([this](const uint32_t *a) {
            return Log(name + ".SetNeighbor(" + N(static_cast<int16_t>(a[0])) + ")"), 0u;
        });
        wants.On<8, 2>([this](const uint32_t *a) { return Log(name + ".Animate(" + B(a[0]) + "," + B(a[1]) + ")"), 0u; });
        job.On<3, 0>([this](const uint32_t *) { return Log(name + ".ShowSelectedSim"), 0u; });
        job.On<5, 1>([this](const uint32_t *a) {
            return Log(name + ".SetShowsCustomText(" + B(a[0]) + ")"), Al(showChanges);
        });
        job.On<6, 1>([this](const uint32_t *a) {
            return Log(name + ".SetCustomText(" + Text(a[0]) + ")"), Al(textChanges);
        });
        rewards.On<4, 1>([this](const uint32_t *a) { return Log(name + ".SetEnabled(" + B(a[0]) + ")"), 0u; });
    }
    void Watch(World &world) const
    {
        for (const Obj *part : std::initializer_list<const Obj *>{&wants, &job, &rewards}) world.watched.push_back(part);
    }
};

struct PanelBar : FillBar {
    bool animating = false;
    uint32_t time = 0;
    explicit PanelBar(const std::string &label) : FillBar(label)
    {
        // The references say whether the panel has stored the bar by now.
        On<4, 1>([this](const uint32_t *a) {
            return Log(name + ".SetOrientation(" + S(a[0]) + "), references " + N(static_cast<int32_t>(refs))), 0u;
        });
        Note<9>("SetUpperLimit");
        Note<10>("SetLowerLimit");
        On<13, 1>([this](const uint32_t *a) { return Log(name + ".SetFilledImage(" + NameOf(a[0]) + ")"), 0u; });
        Get<20>(time);
        On<21, 0>([this](const uint32_t *) { return Al(animating); });
        // It answers for a step bar and for a fill bar.
        for (const uint32_t iid : {0x6bdf04bau, 0xcc30c503u}) faces[iid] = this;
        proc.faces[kIidWin] = nullptr;
    }
};

struct Picture : Animation {
    bool running = false;
    uint32_t duration = 0;
    Picture(const std::string &label, uint32_t id) : Animation(label, id), duration(300 + (id & 0xf))
    {
        On<5, 2>([this](const uint32_t *a) { return Log(name + ".SetFaceFlag(" + S(a[0]) + "," + B(a[1]) + ")"), 0u; });
        On<16, 0>([this](const uint32_t *) { return running = true, Log(name + ".Start"), 0u; });
        On<17, 0>([this](const uint32_t *) { return running = false, Log(name + ".Stop"), 0u; });
        On<21, 0>([this](const uint32_t *) { return Al(running); });
        Get<24>(duration);
    }
};

// A Sim (parts of tests/ui_winproc_panel_job_parts_fx.h) with what the live mode panel asks beside.
struct LiveSim : Sim {
    Info info;
    Obj *infoObj = &info;
    uint32_t row = 12;
    float mood = 37.9f;
    bool servo = false, flag3 = false, autonomyForced = false;
    int32_t rank = 2;
    int16_t hours = 40, hoursInSemester = 72, hoursOfGraduate = 48, vacationDays = 3;
    explicit LiveSim(const std::string &label) : Sim(label), info(label + ".info", 0x1234)
    {
        object.GetObj<61>(infoObj);
        table[13] = reinterpret_cast<void *>(&Motive);
        On<31, 0>([](const uint32_t *) { return Al(true); });
        On<55, 0>([this](const uint32_t *) { return Al(flag3); });
        On<56, 0>([this](const uint32_t *) { return Al(autonomyForced); });
        On<57, 0>([this](const uint32_t *) { return 0x5a5a0000u | (row & 0xffff); });
        On<94, 0>([this](const uint32_t *) { return Ax(year); });
        On<95, 0>([this](const uint32_t *) { return Ax(semester); });
        On<107, 0>([this](const uint32_t *) { return Ax(hours); });
        On<108, 0>([this](const uint32_t *) { return Ax(hoursInSemester); });
        On<109, 0>([this](const uint32_t *) { return Ax(hoursOfGraduate); });
        On<113, 0>([this](const uint32_t *) { return Ax(vacationDays); });
        On<122, 1>([this](const uint32_t *a) { return Log(name + ".PushInteraction(" + NameOf(a[0]) + ")"), true; });
        On<165, 0>([this](const uint32_t *) { return 0x5a5a0000u | (static_cast<uint32_t>(rank) & 0xffff); });
        data[0x2e] = 4;             // the aspiration
        data[0x5b] = 7;             // the days left in the age, and all of them
        data[0x9c] = 20;
        data[0x5c] = 100;
        data[0xd8] = 6000;          // the lifetime score
    }
    static float __fastcall Motive(LiveSim *self, void *, uint32_t which)
    {
        if (which != 3) std::abort();
        return self->mood;
    }
    void SetPlant(bool isPlant) { data[0x54] = isPlant ? 0x100 : 0; }
    void Watch(World &world) const
    {
        Sim::Watch(world);
        world.watched.push_back(&info);
    }
};

// The face of a callout, and the popup it is.
struct Callout : Obj {
    Obj popup;
    bool loads = true;
    explicit Callout(const std::string &label) : Obj(label), popup(label + ".popup")
    {
        On<3, 0>([this](const uint32_t *) { return U(&popup); });
        popup.On<3, 0>([this](const uint32_t *) { return Log(name + ".LoadWindow"), Al(loads); });
        popup.On<4, 0>([this](const uint32_t *) { return Log(name + ".DestroyWindow"), true; });
        popup.On<5, 0>([this](const uint32_t *) { return Log(name + ".Hide"), 0u; });
        popup.On<6, 0>([this](const uint32_t *) { return Log(name + ".Show"), 0u; });
        popup.On<8, 3>([this](const uint32_t *a) {
            return Log(name + ".SetAnchorPosition(" + S(a[0]) + "," + S(a[1]) + "," + S(a[2]) + ")"), 0u;
        });
        popup.On<9, 1>([this](const uint32_t *a) { return Log(name + ".SetParentWindow(" + NameOf(a[0]) + ")"), 0u; });
        popup.On<10, 1>([this](const uint32_t *a) { return Log(name + ".SetAvoidRect(" + RectText(a[0]) + ")"), 0u; });
        popup.On<16, 2>([this](const uint32_t *a) {
            return Log(name + ".RequestShow(" + NameOf(a[0]) + "," + S(a[1]) + ")"), 0u;
        });
        popup.On<17, 1>([this](const uint32_t *a) { return Log(name + ".SetPointerHeightDelta(" + S(a[0]) + ")"), 0u; });
    }
};

struct PanelWorld : SeasonsWorld {
    PlainWin window{"panel", 0x500}, outer{"outer", 0x501};
    Win *parts = nullptr; // holds what is looked for anywhere below the window
    Obj messageServer2{"messageServer2"}, target{"windowTarget"}, sound{"sound"}, state{"state"}, wants{"wantSimulator"},
        game{"game"}, place{"place"};
    Obj *stateObj = &state, *wantsObj = &wants, *placeObj = &place;
    LiveSim sim{"sim"}, otherSim{"otherSim"};
    Obj *selected = &sim;
    std::map<uint32_t, SubPanel *> panels; // by class
    std::map<uint32_t, int32_t> saved;     // by key
    std::set<uint32_t> noClass, noScript, noScriptWindow, noFace;
    std::vector<PanelBar *> bars;
    uint32_t panelMode = 2;
    bool cheats = false, onVacation = false;
    int32_t globalOf[0x40] = {};
    // What the want simulator tells.
    int32_t wantSlots = 4, score = 30, influence = 64, level = 0;
    bool hasCounts = true;
    int16_t secondary = -1;
    uint16_t bookedDays = 5;
    std::set<uint32_t> keysDown;
    bool calloutsLoad = true;
    static inline PanelWorld *sWorld = nullptr;

    explicit PanelWorld(difftest::Context &ctx) : SeasonsWorld(ctx)
    {
        sWorld = this;
        AddServices();
        AddToolbar();
        AddWants();
        AddTexts();
        AddPanel();
        sim.Watch(*this);
        otherSim.Watch(*this);
        otherSim.row = 0xfffd;
        AddNeighbor(12, 0x1234, "Ada", "Bee");
        AddNeighbor(-3, 0x1235, "Cy", "Dee");
    }
    ~PanelWorld() { sWorld = nullptr; }

    void AddServices()
    {
        const Handler services = framework.on[5];
        framework.On<5, 3>([this, services](const uint32_t *a) {
            Obj *server = nullptr;
            if (a[0] == 0x441e5070 && a[1] == 0x54b7d5) server = &languages;
            if (a[0] == 0x64063387 && a[1] == 0xc1085722) server = &messageServer;
            if (a[0] == 0x04fa845b && a[1] == 0x652294c7) server = &messageServer2;
            if (!server) return services(a);
            ++server->refs;
            Put(a[2], server);
            return fuzz::DirtyBool(true, 5);
        });
        messageServer.faces[0xc1085722] = &messageServer;
        messageServer.On<4, 2>([](const uint32_t *a) {
            const auto *const message = reinterpret_cast<const uint32_t *>(a[0]);
            Log("post " + X(message[0]) + " " + X(message[1]) + " " + X(message[2]) + " " + X(message[3]) + ", " + B(a[1]));
            return true;
        });
        messageServer.On<5, 2>([](const uint32_t *a) { return Log("add " + NameOf(a[0]) + " " + X(a[1])), true; });
        messageServer.On<6, 2>([](const uint32_t *a) { return Log("remove " + NameOf(a[0]) + " " + X(a[1])), true; });
        // The target here is a face of the object under test.
        messageServer2.On<5, 2>([](const uint32_t *a) { return Log("add2 " + X(a[1])), true; });
        messageServer2.On<6, 2>([](const uint32_t *a) { return Log("remove2 " + X(a[1])), true; });
        cells.Set(0x10f51b4, &sound);
        cells.Set(0x10cc2dc, &languages);
        cells.Set(0x10de568, uint32_t{0x501});
        cells.Set(0x10de56c, uint32_t{0x502});
        cells.Set(0x10de654, uint32_t{0x503});
        cells.Set(0x10de658, uint32_t{0x504});
        sound.On<11, 5>([](const uint32_t *a) {
            return Log("sound " + S(a[0]) + "," + X(a[1]) + "," + S(a[2]) + "," + S(a[3]) + "," + S(a[4])), true;
        });
        globals.On<31, 0>([this](const uint32_t *) { return Al(cheats); });
        globals.On<3, 0>([](const uint32_t *) { return 0u; }); // services, once they are no longer kept
        bridge.GetObj<9>(selected);
        languages.On<38, 1>([this](const uint32_t *) { return U(&language); });
        language.On<9, 4>([](const uint32_t *a) {
            return HandText(a[3], S(a[0]) + ":" + S(a[1]) + "," + S(a[2]));
        });
        simulator.On<15, 1>([this](const uint32_t *a) {
            if (a[0] >= std::size(globalOf)) std::abort();
            return Ax(static_cast<int16_t>(globalOf[a[0]]));
        });
        globalOf[0] = 17, globalOf[5] = 42, globalOf[0x22] = 3;
        static uint32_t speed;
        speed = 2;
        static bool paused;
        paused = false;
        simulator.Get<21>(speed);
        simulator.Get<26>(paused);
        cells.Set(0x10cc2a8, &game);
        game.GetObj<6>(placeObj);
        place.On<31, 0>([this](const uint32_t *) { return Al(onVacation); });
        for (const Obj *object : std::initializer_list<const Obj *>{&messageServer, &messageServer2, &target, &sound, &state,
                                                                    &wants, &game, &place, &simulator, &bridge})
            watched.push_back(object);
    }
    void AddToolbar()
    {
        toolbar.On<16, 3>([](const uint32_t *a) {
            return Log("toolbar.SetGameSpeed(" + S(a[0]) + "," + B(a[1]) + "," + B(a[2]) + ")"), 0u;
        });
        toolbar.On<17, 2>([](const uint32_t *a) { return Log("toolbar.SetPaused(" + B(a[0]) + "," + B(a[1]) + ")"), 0u; });
        toolbar.GetObj<14>(stateObj);
        toolbar.Get<23>(panelMode);
        toolbar.On<25, 2>([this](const uint32_t *a) {
            panelMode = a[0];
            return Log("toolbar.SetPanelMode(" + S(a[0]) + "," + B(a[1]) + ")"), 0u;
        });
        toolbar.On<38, 1>([](const uint32_t *a) { return Log("toolbar.FollowPerson(" + NameOf(a[0]) + ")"), 1u; });
        toolbar.On<41, 2>([](const uint32_t *a) { return Log("toolbar.41(" + NameOf(a[0]) + "," + S(a[1]) + ")"), 0u; });
        static uint32_t activeLot;
        activeLot = 0x99;
        toolbar.Get<43>(activeLot);
        state.On<3, 2>([this](const uint32_t *a) { return Save("bool", a[0], static_cast<int32_t>(a[1] & 0xff)); });
        state.On<5, 2>([this](const uint32_t *a) { return Save("sint32", a[0], static_cast<int32_t>(a[1])); });
        state.On<6, 2>([this](const uint32_t *a) {
            Log("read bool " + X(a[0]));
            const auto found = saved.find(a[0]);
            if (found == saved.end()) return Al(false);
            *reinterpret_cast<uint8_t *>(a[1]) = static_cast<uint8_t>(found->second);
            return Al(true);
        });
        state.On<8, 2>([this](const uint32_t *a) {
            Log("read sint32 " + X(a[0]));
            const auto found = saved.find(a[0]);
            if (found == saved.end()) return Al(false);
            std::memcpy(reinterpret_cast<void *>(a[1]), &found->second, sizeof(int32_t));
            return Al(true);
        });
    }
    bool Save(const char *type, uint32_t key, int32_t value)
    {
        return Log(std::string("save ") + type + " " + X(key) + " " + N(value)), true;
    }
    void AddWants()
    {
        globals.GetObj<4>(wantsObj);
        const auto person = [](const uint32_t *a) { return NameOf(a[0]) + (a[1] & 0xff ? "+" : "-"); };
        wants.On<12, 2>([this, person](const uint32_t *a) {
            if (person(a) != "sim+" && person(a) != "otherSim+") Log("score of " + person(a));
            return static_cast<uint32_t>(score);
        });
        wants.On<13, 2>([this, person](const uint32_t *a) {
            if (person(a) != "sim+" && person(a) != "otherSim+") Log("influence of " + person(a));
            return static_cast<uint32_t>(influence);
        });
        wants.On<14, 1>([this](const uint32_t *) { return static_cast<uint32_t>(level); });
        wants.On<17, 3>([this](const uint32_t *a) {
            if ((a[0] & 0xffff) != 12 && (a[0] & 0xffff) != 0xfffd) Log("wants of " + X(a[0]));
            if (!hasCounts) return Al(false);
            if (a[1]) std::memcpy(reinterpret_cast<void *>(a[1]), &wantSlots, sizeof wantSlots);
            const int32_t fears = 77;
            if (a[2]) std::memcpy(reinterpret_cast<void *>(a[2]), &fears, sizeof fears);
            return Al(true);
        });
        const auto id = [](uint32_t a) { return N(static_cast<int16_t>(a)); };
        wants.On<35, 2>([id](const uint32_t *a) {
            return Log("wants.QueueSimUpdate(" + id(a[0]) + "," + S(a[1]) + ")"), 0u;
        });
        wants.On<45, 1>([id](const uint32_t *a) { return Log("wants.ResetMemories(" + id(a[0]) + ")"), 0u; });
    }
    void AddTexts()
    {
        const struct {
            uint16_t table, entry;
            const char *text;
        } texts[] = {{0x83, 0x2c, "adult, %d left"},  {0x83, 0x2d, "teen, %d left"},   {0x83, 0x2e, "child, %d left"},
                     {0x83, 0x2f, "toddler, %d left"}, {0x83, 0x30, "adult's last"},    {0x83, 0x31, "teen's last"},
                     {0x83, 0x32, "child's last"},     {0x83, 0x33, "toddler's last"},  {0x83, 0x34, "elder, %d days"},
                     {0x83, 0x3e, "plant, %d left"},   {0x83, 0x3f, "plant's last"},    {0xda, 3, "a servo"},
                     {200, 0xf, "%d hours"},           {200, 0x10, "one hour (%d)"},    {200, 0x11, "%d hours for %s"},
                     {200, 0x12, "%s: %d hour"},       {200, 0x1e, "exam now"},         {200, 0x1f, "leave now"},
                     {200, 0x26, "%d days off"},       {200, 0x27, "over (%d)"},        {200, 0x28, "no vacation"}};
        for (const auto &text : texts) Text_(kTexts, text.table, text.entry, text.text);
        for (uint16_t entry = 0x1f; entry <= 0x22; ++entry) Text_(kTexts, 0x89, entry, "state" + N(entry));
        Text_(kTexts, 0xc8, 0x1b, "young state");
    }

    void Watch(const Win &w)
    {
        watched.push_back(&w);
        watched.push_back(&w.gen);
    }
    Win &AddWin(Win &parent, const std::string &label, uint32_t id)
    {
        Win &child = Make<PlainWin>(label, id);
        Settle(parent, child, &child);
        return child;
    }
    template <class T> T &AddControl(Win &parent, const std::string &label, uint32_t id)
    {
        T &child = Make<T>(label, id);
        Settle(parent, child.window, &child);
        return child;
    }
    // Every window at a place and of a size of its own.
    int32_t windowCount = 0;
    void Settle(Win &parent, Win &child, Obj *entry)
    {
        difftest::NotCounted quiet;
        ++windowCount;
        child.left = 3 + 7 * windowCount, child.top = 400 - 2 * windowCount;
        child.width = 20 + windowCount % 11, child.height = 10 + windowCount % 7;
        child.screen[0] = child.left + 1000, child.screen[1] = child.top + 500;
        child.screen[2] = child.screen[0] + child.width, child.screen[3] = child.screen[1] + child.height;
        child.flags = 3; // shown, and to be used
        child.On<88, 0>([&child](const uint32_t *) { return Al((child.flags & 2) != 0); });
        child.parent = &parent;
        child.On<122, 2>([&child](const uint32_t *a) {
            return Log(child.name + ".SetDelays(" + S(a[0]) + "," + S(a[1]) + ")"), 0u;
        });
        child.On<85, 0>([&child](const uint32_t *) { return child.flags &= ~1u, Log(child.name + ".Hide"), 0u; });
        Watch(child);
        parent.children.push_back(entry);
    }
    // The control or window `id` anywhere below the panel's window.
    Obj &At(uint32_t id)
    {
        Obj *const found = window.Find(id, true);
        if (!found) std::abort();
        return *found;
    }
    Win &WinAt(uint32_t id) { return *At(id).win; }
    Picture &PictureIn(uint32_t windowId, uint32_t id) { return static_cast<Picture &>(*WinAt(windowId).Find(id, true)); }
    void Remove(uint32_t id) { Remove(window, id); }
    // Takes the child `id` of the window `below` away.
    void Remove(uint32_t below, uint32_t id) { Remove(WinAt(below), id); }
    static void Remove(Win &from, uint32_t id)
    {
        if (!Erase(from, id)) std::abort();
    }
    static bool Erase(Win &from, uint32_t id)
    {
        if (std::erase_if(from.children, [id](const Obj *child) { return child->win->id == id; }) != 0) return true;
        for (Obj *child : from.children)
            if (Erase(*child->win, id)) return true;
        return false;
    }
    void RemoveToolbar() { cells.Set(0x10cc28c, nullptr), cells.Set(0x10c9378, nullptr); }
    void RemoveGlobals() { cells.Set(0x10cc288, nullptr), cells.Set(0x10c9378, nullptr); }

    void AddButtonRow(const std::string &label, uint32_t id)
    {
        Win &row = AddWin(*parts, label, id);
        for (int i = 0; i < 6; ++i) AddControl<PanelButton>(row, label + ".button" + N(i), kButtonIds[i]);
    }
    void AddPanel()
    {
        window.faces[0xe98b2f57] = &target;
        window.parent = &outer;
        for (PlainWin *w : {&window, &outer}) {
            w->flags = 1;
            w->height = 220;
            Watch(*w);
        }
        AddWin(window, "aspirationBarHost", 0x4bdeffa1);
        AddWin(window, "lifetimeBarHost", 0x4bdeffb1);
        AddWin(window, "aspirationTrigger", kAspirationTrigger);
        AddWin(window, "influenceTrigger", kInfluenceTrigger);
        parts = &AddWin(window, "parts", 0x502);
        AddWin(*parts, "lifetimeTrigger", kLifetimeTrigger);
        AddControl<PanelButton>(*parts, "clock", 0x37d82a93);
        const struct {
            uint32_t id;
            const char *name;
        } windows[] = {{0xa94e97e4, "leftEnd"},        {0xa94e97e3, "secondLeftEnd"},  {kNarrowFrame, "narrowFrame"},
                       {kWideFrame, "wideFrame"},      {0xa94e97f5, "subPanelFrame"},  {0xa94e97e6, "rightEnd"},
                       {0xa94e97ec, "openRightEnd"},   {0xa94e97f2, "foldedRightEnd"}, {0xa94e97eb, "foldedOpenRightEnd"},
                       {kFrameEnd, "frameEnd"},        {0xa94e97f3, "foldedWants"},    {0x4906480b, "foldedClosedMark"},
                       {0x4906480c, "closedMark"},     {kWantsHost, "wantsHost"},      {kSubPanelHost, "subPanelHost"},
                       {kMoodHost, "moodHost"},        {kFoldedMoodHost, "foldedMoodHost"},
                       {kPlatinumScoreMark, "scoreMark"}, {kLifetimeMark, "lifetimeMark"},
                       {0xa94e97f6, "background"},     {0xa94e97f7, "foldedBackground"},
                       {0xcd8b8b20, "aspirationAnchor"}, {0x8e9b1ab7, "influenceAnchor"}, {0x8e9b1ab8, "lifetimeAnchor"},
                       {0x4906480d, "foldedMoodAnchor"}, {0x4906480e, "moodAnchor"},
                       {0x49064805, "mark5"},          {0x49064806, "mark6"},          {0x49064807, "mark7"},
                       {0x49064808, "mark8"}};
        for (const auto &entry : windows) AddWin(*parts, entry.name, entry.id);
        for (int i = 0; i < 2; ++i) {
            AddWin(WinAt(i ? kMoodHost : kFoldedMoodHost), "moodBarHost" + N(i), 0x49064803 + i);
            AddWin(*parts, "moodTrigger" + N(i), kMoodTrigger + i);
        }
        AddButtonRow("buttons", kButtons);
        AddButtonRow("foldedButtons", kFoldedButtons);
        for (int i = 0; i < 8; ++i) AddControl<PanelButton>(*parts, "aspiration" + N(i), kMarks[i]);
        AddControl<Picture>(*parts, "frameAnimation", kFrameAnimation);
        for (int i = 0; i < 5; ++i) {
            const std::string label = "influence" + N(i);
            Win &pictures = AddWin(AddWin(*parts, label, kFirstInfluence + i), label + ".pictures", 0x503);
            for (uint32_t id = 0xa; id < 0x10; ++id) AddControl<Picture>(pictures, label + "." + X(id), id);
        }
        AddAges();
        AddSemesters();
        Win &rank = AddWin(*parts, "rank", kRankWindow);
        for (uint32_t id = 0xc0a0; id < 0xc0a5; ++id) AddWin(rank, "rank" + X(id), id);
    }
    void AddAges()
    {
        Win &ages = AddWin(*parts, "ages", 0x2e9af844);
        for (int i = 0; i < 11; ++i) {
            const std::string label = "age" + N(i);
            Win &age = AddWin(ages, label, kAgeWindows[i]);
            AddWin(age, label + ".barHost", 1);
            for (uint32_t id : {2u, 3u}) AddControl<Picture>(age, label + ".day" + S(id), id);
            for (uint32_t id = 0xa; id < 0xe; ++id) AddWin(age, label + "." + X(id), id);
        }
        AddControl<PanelButton>(*parts, "ageButton", kAgeButton);
    }
    void AddSemesters()
    {
        Win &semesters = AddWin(*parts, "semesters", 0x2e9af849);
        for (int i = 0; i < 4; ++i) {
            Win &year = AddWin(semesters, "year" + N(i), kFirstYear + i);
            for (uint32_t id : {0x101u, 0x102u, 0x201u, 0x202u}) AddWin(year, "year" + N(i) + "." + X(id), id);
        }
        AddWin(AddWin(semesters, "graduate", kGraduate), "graduate.bar", 0x101);
        AddControl<PanelButton>(*parts, "semesterButton", kSemesterButton);
        Win &vacation = AddWin(*parts, "vacation", kVacationPart);
        AddWin(AddWin(vacation, "vacation.barHost", kVacationHost), "vacation.bar", kVacationChild);
        AddWin(vacation, "vacation.label", kVacationLabel);
        AddControl<PanelButton>(*parts, "vacationButton", kVacationButton);
    }

    uint32_t MakeObject(uint32_t classId, uint32_t iid, uint32_t out)
    {
        Log("create " + X(classId) + " " + X(iid));
        Put(out, nullptr);
        if (noClass.count(classId)) return Al(false);
        Obj *object = nullptr;
        if ((classId == kFillBarClass && iid == 0x6bdf04ba) || (classId == kStepBarClass && iid == 0xcc30c503)) {
            PanelBar &bar = Make<PanelBar>("bar" + S(static_cast<uint32_t>(bars.size())));
            bar.time = 400 + static_cast<uint32_t>(bars.size());
            difftest::NotCounted quiet;
            bars.push_back(&bar);
            object = &bar;
        } else if (iid == 0x22e85d8e) {
            object = &AddSubPanel(classId);
        }
        if (!object) std::abort(); // a class no test expects
        ++object->refs;
        Put(out, object);
        return Al(true);
    }
    SubPanel &AddSubPanel(uint32_t classId)
    {
        std::string label = "wants";
        for (int i = 0; i < 6; ++i)
            if (classId == kPanelClasses[i]) label = "panel" + N(i);
        SubPanel &panel = Make<SubPanel>(label);
        panel.Watch(*this);
        difftest::NotCounted quiet;
        if (classId == kWantsClass) panel.faces[0x4d8fb504] = &panel.wants;
        else if (classId == kPanelClasses[2]) panel.faces[0x27e17d0a] = &panel.job;
        else if (classId == kPanelClasses[4]) panel.faces[0x0d98cf28] = &panel.rewards;
        else if (label == "wants") std::abort(); // no such class
        if (noFace.count(classId)) panel.faces.erase(0xcbb39432);
        panels[classId] = &panel;
        return panel;
    }
    // The window of a sub-panel's script, in `host`.
    int32_t scriptWidth = 150, scriptHeight = 90;
    bool LoadScript(uint32_t script, Win *host, Obj *procedure)
    {
        if (noScript.count(script)) return false;
        if (noScriptWindow.count(script)) return true;
        const bool isWants = script == kWantsScript;
        Win &made = AddWin(*host, isWants ? "wantsWindow" : "window" + X(script), script);
        made.width = scriptWidth + static_cast<int32_t>(script & 0xf);
        made.height = scriptHeight + static_cast<int32_t>(script >> 4 & 0xf);
        Log("  for " + NameOf(U(procedure)));
        return true;
    }
    PanelBar &BarOf(const cRZAutoRefCount<cITSWinProcFillBar> &bar) { return *reinterpret_cast<PanelBar *>(bar.Get()); }
};

inline void ForgetLog()
{
    difftest::NotCounted quiet;
    gLog.clear();
}
inline WindowMessage Message(uint32_t id, uint32_t param1 = 0, uint32_t param2 = 0)
{
    WindowMessage message{};
    message.id = id;
    message.param1 = static_cast<int32_t>(param1);
    message.param2 = static_cast<int32_t>(param2);
    return message;
}

// ---- stand-ins -------------------------------------------------------------------------------------------------------

inline cIGZCOM *__cdecl StandCOM()
{
    static Obj com("com");
    com.On<3, 3>([](const uint32_t *a) { return PanelWorld::sWorld->MakeObject(a[0], a[1], a[2]); });
    return com.As<cIGZCOM>();
}
inline bool __cdecl StandLoadPanelScript(uint32_t script, cIGZUnknown *host, cIGZWinProc *procedure,
                                         cIGZScriptableControlSet **out, bool screenSized)
{
    Log("LoadUIScript(" + X(script) + "," + NameOf(U(host)) + "," + NameOf(U(procedure)) + "," + (out ? "out" : "null") + "," +
        N(screenSized) + ")");
    return PanelWorld::sWorld->LoadScript(script, reinterpret_cast<Win *>(host), reinterpret_cast<Obj *>(procedure));
}
inline bool __cdecl StandInstallHover(cIGZWin *window)
{
    Log("InstallHoverProxies(" + NameOf(U(window)) + ")");
    return true;
}
inline void __fastcall StandAttachRouter(cTSUIKeyboardAndMouseRouter *router, void *, void *window)
{
    Log("router.Attach(" + NameOf(U(window)) + ") for " + NameOf(U(router->mTarget)) + ", references " +
        N(static_cast<int32_t>(vtpair::WordAt(router, 4))));
}
inline int16_t __cdecl StandSecondary(void *person)
{
    if (!person) std::abort();
    return PanelWorld::sWorld->secondary;
}
inline bool __cdecl StandIsServo(cITSPerson *person) { return reinterpret_cast<LiveSim *>(person)->servo; }
inline bool __cdecl StandKeyDown(uint32_t key) { return PanelWorld::sWorld->keysDown.count(key) != 0; }
inline uint16_t __cdecl StandBookedDays() { return PanelWorld::sWorld->bookedDays; }

// The callouts' classes are the game's own: an object of the size it is made with, whose face at +0x90 counts, logs, and
// answers for its popup.
struct UnownedCallout {
    uint8_t mPopup[cTSWinProcPopup::kSize];
    const void *const *mTable;
    int32_t mReferences;
    Callout *mCallout;
    static UnownedCallout *Of(void *face)
    {
        return reinterpret_cast<UnownedCallout *>(static_cast<uint8_t *>(face) - cTSWinProcPopup::kSize);
    }
};
inline uint32_t __fastcall CalloutAddRef(void *face) { return static_cast<uint32_t>(++UnownedCallout::Of(face)->mReferences); }
inline uint32_t __fastcall CalloutRelease(void *face)
{
    UnownedCallout *const callout = UnownedCallout::Of(face);
    if (--callout->mReferences != 0) return static_cast<uint32_t>(callout->mReferences);
    Log(callout->mCallout->name + " gone");
    ::operator delete(callout);
    return 0;
}
inline void *__fastcall CalloutAsPopup(void *face) { return &UnownedCallout::Of(face)->mCallout->popup; }
inline void *NewCallout(void *memory, const char *label, uint32_t script)
{
    static const void *const table[] = {nullptr, reinterpret_cast<void *>(&CalloutAddRef),
                                        reinterpret_cast<void *>(&CalloutRelease), reinterpret_cast<void *>(&CalloutAsPopup)};
    Log(std::string("new ") + label + " callout(" + S(script) + "), " + X(static_cast<uint32_t>(_msize(memory))) + " bytes");
    auto *const callout = static_cast<UnownedCallout *>(memory);
    callout->mTable = table;
    callout->mReferences = 0;
    callout->mCallout = &PanelWorld::sWorld->Make<Callout>(label);
    callout->mCallout->loads = PanelWorld::sWorld->calloutsLoad;
    return callout;
}
inline void *__fastcall StandNewAspiration(void *memory, void *, uint32_t script) { return NewCallout(memory, "aspiration", script); }
inline void *__fastcall StandNewInfluence(void *memory, void *, uint32_t script) { return NewCallout(memory, "influence", script); }
inline void *__fastcall StandNewLifetime(void *memory, void *, uint32_t script) { return NewCallout(memory, "lifetime", script); }
inline void *__fastcall StandNewMood(void *memory, void *, uint32_t script) { return NewCallout(memory, "mood", script); }

struct PanelStands {
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624, shape::CodeOf(&GameDelete)};
    shape::CodePatch gameAtexit{0x824cbe, shape::CodeOf(&NoAtexit)};
    shape::StandIn com{0x1ae18d, &GZCOM, &StandCOM};
    shape::StandIn loadScript{0xb41b50, &LoadUIScript, &StandLoadPanelScript};
    shape::StandIn loadImage{0x743877, &ui_image::LoadUIImageResource, &StandLoadUIImage};
    shape::StandIn hover{0x744829, &hover_proxies::Install, &StandInstallHover};
    shape::StandIn router{0x741eff, &cTSUIKeyboardAndMouseRouter::Attach, &StandAttachRouter};
    shape::StandIn secondary{0x54add0, &WantGetSecondaryAspiration, &StandSecondary};
    shape::StandIn servo{0x54b290, &IsServo, &StandIsServo};
    shape::StandIn keyDown{0x9d0006, &cRZKeyboard::AsyncKeyDown, &StandKeyDown};
    shape::StandIn bookedDays{0x54af60, &BookedVacationDays, &StandBookedDays};
    shape::StandIn newAspiration{0x759871, const_cast<uint8_t *>(&cTSWinProcAspirationScorePopup_Constructor),
                                 &StandNewAspiration};
    shape::StandIn newInfluence{0x7598b1, const_cast<uint8_t *>(&cTSWinProcInfluenceScorePopup_Constructor),
                                &StandNewInfluence};
    shape::StandIn newLifetime{0x7598f1, const_cast<uint8_t *>(&cTSWinProcLTAScorePopup_Constructor),
                               &StandNewLifetime};
    shape::StandIn newMood{0x759962, const_cast<uint8_t *>(&cTSWinProcMoodPopup_Constructor), &StandNewMood};
    svcfx::AllocatorScope allocator;
};

// ---- scenarios -------------------------------------------------------------------------------------------------------

struct Calls {
    difftest::Context &ctx;
    Subject<Panel> &subject;
    PanelWorld &world;
    Panel *operator->() { return subject.get(); }
    // A member that is no slot: the original's at `rva`, or ours.
    template <class R, class... P, class... A> R Do(uint32_t rva, R (Panel::*member)(P...), A... a)
    {
        if (subject.route == Route::kOriginal) return ctx.Original<R(__thiscall *)(void *, P...)>(rva)(subject.get(), a...);
        return (subject.get()->*member)(a...);
    }
    template <class R, class... A> R Slot(unsigned slot, A... a) { return subject.Call<R>(slot, a...); }
    template <class R, class... A> R Face(uint32_t offset, unsigned slot, A... a)
    {
        return subject.CallFace<R>(offset, slot, a...);
    }
    uint32_t Attach(Win *window) { return Slot<uint32_t>(6, static_cast<void *>(window), static_cast<void *>(nullptr)); }
    uint32_t Detach() { return Slot<uint32_t>(7, static_cast<void *>(&world.window), static_cast<void *>(nullptr)); }
    uint32_t Send(uint32_t slot, WindowMessage message)
    {
        return Slot<uint32_t>(slot, static_cast<void *>(&world.window), &message);
    }
    // Attached, with a Sim of which nothing has been shown yet.
    void Open()
    {
        Attach(&world.window);
        subject->mPerson = world.sim.As<cITSPerson>();
        ForgetLog();
    }
    SubPanel &PanelAt(int index) { return *world.panels.at(index < 0 ? kWantsClass : kPanelClasses[index]); }

    void LogHeld()
    {
        std::string line = "held:";
        Panel *const panel = subject.get();
        const auto add = [&line](const auto &...held) { ((line += " " + NameOf(U(held.Get()))), ...); };
        add(panel->mAspirationBar, panel->mLifetimeBar, panel->mGraduateBar, panel->mVacationBar);
        for (int i = 0; i < 5; ++i) {
            add(panel->mInfluenceBars[i]);
            for (const auto &animation : panel->mLevelAnimations[i]) add(animation);
        }
        for (int i = 0; i < 2; ++i) add(panel->mMoodBars[i], panel->mPlatinumMoodMarks[i][0], panel->mPlatinumMoodMarks[i][1]);
        for (const auto &bar : panel->mAgeBars) add(bar);
        for (int i = 0; i < 4; ++i) {
            for (int half = 0; half < 2; ++half) add(panel->mSemesterBars[i][half], panel->mExamTakenBars[i][half]);
        }
        add(panel->mPlatinumScoreMark, panel->mAspirationImage, panel->mPlatinumAspirationImage, panel->mGoldAspirationImage,
            panel->mAgeButton, panel->mSemesterButton, panel->mLeftEnd, panel->mSecondLeftEnd, panel->mNarrowWantsFrame,
            panel->mWideWantsFrame, panel->mWantsFrameAnimation, panel->mSubPanelFrame, panel->mRightEnd, panel->mOpenRightEnd,
            panel->mFoldedRightEnd, panel->mFoldedOpenRightEnd, panel->mWantsFrameEnd, panel->mFoldedWantsPart,
            panel->mFoldedClosedMark, panel->mClosedMark, panel->mWantsHost, panel->mSubPanelHost, panel->mPanelButtons,
            panel->mFoldedPanelButtons, panel->mMoodHost, panel->mFoldedMoodHost, panel->mSemesterPart, panel->mAgeParts,
            panel->mRankWindow, panel->mWantsPanel.mWindow, panel->mWantsPanel.mPanel, panel->mVacationPart,
            panel->mVacationButton, panel->mLifetimeMark, panel->mRisenLifetimeImage, panel->mLifetimeImage);
        for (const auto &entry : panel->mPanels) add(entry.mWindow, entry.mPanel);
        line += panel->mAspirationCallout ? ", aspiration" : "";
        line += panel->mInfluenceCallout ? ", influence" : "";
        line += panel->mLifetimeCallout ? ", lifetime" : "";
        line += panel->mMoodCallout ? ", mood" : "";
        Log(line);
    }
    void LogState()
    {
        const Panel *const panel = subject.get();
        Log("open " + N(panel->mOpenPanel) + ", last " + N(panel->mLastOpenPanel) + ", closed " + N(panel->mClosedByToggle) +
            ", wants " + N(panel->mShowsWants) + "/" + N(panel->mShowedWants) + ", narrow " + N(panel->mIsScreenNarrow) +
            ", platinum " + N(panel->mIsPlatinum) + ", rewards " + N(panel->mRewardsEnabled) + ", second " +
            N(panel->mUsesSecondLeftEnd));
        Log("level " + N(panel->mShownInfluenceLevel) + "->" + N(panel->mInfluenceLevel) + " in " + N(panel->mLevelState) +
            ", frame " + N(panel->mWantsFrame) + ", rank " + N(panel->mShownRank) + ", days " + N(panel->mShownDaysLeft) +
            ", hours " + N(panel->mShownSemesterHours) + ", flags " + N(panel->mShownCollegeFlags) + ", semester " +
            N(panel->mShownSemester) + ", vacation " + N(panel->mShownVacationDays) + ", lifetime " +
            N(panel->mLifetimeScoreAtSelection) + ", '" + panel->mSemesterText.ToChar() + "', '" +
            panel->mVacationText.ToChar() + "'");
    }
};

using Tweak = std::function<void(PanelWorld &)>;
inline const Tweak kAsItIs = [](PanelWorld &) {};

// The parts of the ages are shown and hidden one after the other, each its own window: 0x643131 has an order of its own for
// it (0x64326e to 0x643474), ours that of the enumeration. Each unbroken run of these lines is sorted by window here, so the
// order among the windows is not compared; what is done to one window is, in its order.
inline void SortAgeWindows()
{
    difftest::NotCounted quiet;
    const auto window = [](const std::string &line) { return line.substr(0, line.find('.')); };
    const auto isAge = [&](const std::string &line) {
        return line.rfind("age", 0) == 0 && line.compare(window(line).size(), 13, ".SetFlag(0x1,") == 0;
    };
    for (auto from = gLog.begin(); from != gLog.end();) {
        from = std::find_if(from, gLog.end(), isAge);
        const auto to = std::find_if_not(from, gLog.end(), isAge);
        std::stable_sort(from, to, [&](const std::string &a, const std::string &b) { return window(a) < window(b); });
        from = to;
    }
}

// `scenario(call)` on the original's object and on ours, in a world with `tweak` applied.
template <class Scenario>
void Run(difftest::Context &ctx, const std::string &what, const std::string &expected, const Tweak &tweak, Scenario scenario)
{
    Compare<Panel, PanelWorld>(
        ctx, what, expected, tweak,
        [&](Subject<Panel> &subject, PanelWorld &world) {
            Calls call{ctx, subject, world};
            scenario(call);
            SortAgeWindows();
        },
        {Route::kOriginal, Route::kOurs});
}
// The same with the panel attached.
template <class Scenario>
void RunOpen(difftest::Context &ctx, const std::string &what, const std::string &expected, const Tweak &tweak, Scenario scenario)
{
    Run(ctx, what, expected, tweak, [&](Calls &call) {
        call.Open();
        scenario(call);
    });
}

} // namespace simpanel
