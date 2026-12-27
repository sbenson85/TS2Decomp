// Differential tests for the meter of a date or a group outing (docs/subsystems/ui-game.md):
//   - cTSWinProcDatingScoreMeter  (0xf0 bytes, vtables 0xde47a4, +8 0xde4810, +0xc 0xde4840)
//
// A scenario runs on an object the original's constructor made, on ours through our tables, and on ours through the image's
// tables with the hook rows in them (tests/ui_vacation_dialogs_fx.h). The functions that are no slots are called at their
// RVAs: the original's code, or what the hook row there installs. The world is the live mode panel's
// (tests/ui_winproc_live_panel_fx.h) with the meter's window and all its parts beside it.
//
// Narrowings:
//   - 0x62ad06 (the constructor) leaves +0x10, +0x14 and +0xc4 unset (0x62ae19 fills +0xc0, 0x62ae1f +0xc8), and +0xb7
//     (0x62adfd fills the byte before it).
//   - Getters without an effect are not compared: 0x62c383 asks for the person data 0xbf and drops it, and 0x62be46 asks the
//     partner's name of a neighbour it looks up anew.
//   - 0x62bb79 and 0x62b4af show and hide several windows, each on its own (0x62bbee, 0x62b641); the order among the windows
//     is not compared, the order of what is done to one window is.
//   - 0x62c6f0 is not run without a framework: 0x1c0485 calls the message server it did not get.
//   - 0x62aef8 frees the score curve without its points at 0x62af38 (DEVIATION(leak-fix)); blocks left are only counted for
//     ours.
//   - 0x62be46 (a partner) uses the window (0x62bf26) and the globals (0x62c127) unchecked, and 0x62ba0f (the wants, with the
//     wants' part) the globals (0x62ba9e), as ours; not run without.
#include "ui_winproc_live_panel_fx.h"

#include "ui/cTSWinProcDatingScoreMeter.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <random>

using Meter = cTSWinProcDatingScoreMeter;

namespace {
const vacdlg::ClassFacts kMeterFacts{Meter::kSize,
                                     0x62ad06,
                                     0x62aef8,
                                     {{0, Meter::kOriginalVTable, 26},
                                      {8, Meter::kOriginalFaceVTable, 11},
                                      {0xc, Meter::kOriginalTargetVTable, 4}}};
}
namespace vacdlg {
template <> inline const ClassFacts &FactsOf<Meter>() { return kMeterFacts; }
} // namespace vacdlg

namespace {

using namespace simpanel;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcDatingScoreMeter+0", Meter::kOriginalVTable, &Meter::OwnVTable},
    {"cTSWinProcDatingScoreMeter+8", Meter::kOriginalFaceVTable, &Meter::OwnFaceVTable},
    {"cTSWinProcDatingScoreMeter+12", Meter::kOriginalTargetVTable, &Meter::OwnTargetVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kPersonSelected = 0x2d1bd953, kPersonDataChanged = 0xfabce39a, kSlotCountChanged = 0x8fce6d74;
constexpr uint32_t kModeEntered = 0x8b, kModeExited = 0x8c, kThumbnailChanged = 0xc7, kSimHead = 0x6c27daef;
constexpr uint32_t kClicked = 0x287259f6;
constexpr uint32_t kDateTuning = 0x4f7ab31a, kOutingTuning = 0x8f277757;
constexpr uint32_t kFace = 8, kTarget = 0xc;

// ---- the world -------------------------------------------------------------------------------------------------------

struct MeterPicture : Picture {
    Obj bitmap;
    Obj *image = nullptr;
    MeterPicture(const std::string &label, uint32_t id) : Picture(label, id), bitmap(label + ".bitmap")
    {
        On<4, 0>([this](const uint32_t *) { return U(&bitmap); });
        On<14, 1>([this](const uint32_t *a) { return Log(name + ".SetLoopCount(" + S(a[0]) + ")"), 0u; });
        bitmap.On<5, 2>([this](const uint32_t *a) {
            if (image) return Al(image->Query(a[0], a[1]));
            Put(a[1], nullptr);
            return Al(false);
        });
    }
};

struct MeterWorld : PanelWorld {
    PlainWin meter{"meter", 0x900}, lotView{"lotView", 0x901}, topPanel{"topPanel", 0x902};
    Obj *lotViewObj = &lotView, *topPanelObj = &topPanel;
    Buffer rise{"riseImage", 30, 8}, fall{"fallImage", 31, 8}, maskImage{"maskImage", 64, 72};
    std::map<uint32_t, Obj *> peopleByHandle;
    std::set<uint32_t> noConstants;
    bool scriptLoads = true;
    static inline MeterWorld *sMeterWorld = nullptr;

    explicit MeterWorld(difftest::Context &ctx) : PanelWorld(ctx)
    {
        sMeterWorld = this;
        portraitWidth = 64;
        toolbar.GetObj<13>(lotViewObj);
        toolbar.On<15, 1>([this](const uint32_t *a) { return a[0] == 0x30899910 ? U(topPanelObj) : 0u; });
        objects.On<43, 1>([this](const uint32_t *a) { return U(vacdlg::Find(peopleByHandle, a[0])); });
        peopleByHandle[0x1234] = &otherSim;
        topPanel.flags = 0, topPanel.top = 5, topPanel.height = 60;
        for (auto &[id, neighbor] : neighborById)
            neighbor->On<16, 1>([](const uint32_t *a) { return Ax(a[0] == 0x2e ? 0x20 : 0x77); });
        Neighbor &unknown = AddNeighbor(7, 0x1236, "No", "Data");
        unknown.On<10, 0>([](const uint32_t *) { return 0u; });
        AddTuning(kDateTuning, "dateTuning", 100, 45);
        AddTuning(kOutingTuning, "outingTuning", 90, 30);
        AddMeter();
        for (const Obj *object : {&rise, &fall, &maskImage}) watched.push_back(object);
        for (const Win *w : {&meter, &lotView, &topPanel}) Watch(*w);
    }
    ~MeterWorld() { sMeterWorld = nullptr; }

    void AddTuning(uint32_t id, const std::string &label, int16_t step, int16_t minutes)
    {
        Record &record = AddRecord(id, label, kSourceGroup);
        difftest::NotCounted quiet;
        for (int16_t i = 0; i < 7; ++i) record.values[i] = static_cast<int16_t>(step * (i + 1) + i * i);
        record.values[10] = 321;
        record.values[12] = minutes;
        record.behavior.On<29, 3>([this, &record](const uint32_t *a) {
            Log(record.name + ".GetConstants(" + X(a[0]) + ")");
            if (!noConstants.count(a[0])) return Al(record.constants.Query(a[1], a[2]));
            Put(a[2], nullptr);
            return Al(false);
        });
        watched.push_back(&record.constants);
    }
    MeterPicture &AddPicture(Win &parent, const std::string &label, uint32_t id, Obj *image)
    {
        auto &picture = AddControl<MeterPicture>(parent, label, id);
        picture.image = image;
        return picture;
    }
    void AddMeter()
    {
        meter.faces[0xe98b2f57] = &target;
        meter.width = 180, meter.left = 11, meter.top = 12;
        AddWin(meter, "meterPart", 0xca);
        AddWin(meter, "meterPartEmpty", 0xcc);
        Win &bar = AddWin(meter, "barArea", 0x1000);
        AddWin(bar, "barHost", 0x2000);
        AddPicture(bar, "riseAnimation", 0xb, nullptr);
        AddPicture(bar, "fallAnimation", 0xc, nullptr);
        AddPicture(bar, "topAnimation", 0xe, nullptr);
        AddWin(bar, "barPart", 0xda);
        AddWin(bar, "barPartEmpty", 0xdc);
        AddPicture(bar, "risePicture", 0x2003, &rise);
        AddPicture(bar, "fallPicture", 0x2004, &fall);
        for (uint32_t i = 0; i < 7; ++i) {
            AddWin(meter, "off" + S(i), 0x3001 + i);
            AddWin(meter, "on" + S(i), 0x4001 + i);
        }
        AddControl<PanelText>(meter, "time", 0x5000);
        AddControl<PanelText>(meter, "timeWarning", 0x5001);
        Win &frameWindow = AddWin(meter, "portrait", 0x9000);
        AddControl<PanelBitmap>(frameWindow, "portraitMask", 0x9001).image = &maskImage;
        AddControl<PanelBitmap>(frameWindow, "portraitPicture", 0x9002);
        AddControl<PanelButton>(frameWindow, "portraitButton", 0x900e);
        Win &aspirations = AddWin(meter, "aspirations", 0xd000);
        for (uint32_t i = 1; i < 8; ++i) AddWin(aspirations, "mark" + S(i), 0xd000 + i);
        Win &wantsArea = AddWin(meter, "wantsArea", 0xf000);
        AddWin(wantsArea, "fewWants", 0xf001);
        AddWin(wantsArea, "manyWants", 0xf002);
        AddWin(wantsArea, "fewWantsEmpty", 0xf003);
        AddWin(wantsArea, "manyWantsEmpty", 0xf004);
        AddWin(wantsArea, "partnerWantsHost", 0xf0ff);
    }
    void Take(uint32_t id) { Remove(meter, id); }
    uint32_t MakePart(uint32_t classId, uint32_t iid, uint32_t out)
    {
        const uint32_t made = MakeObject(classId, iid, out);
        if ((made & 0xff) == 0) return made;
        difftest::NotCounted quiet;
        if (classId == kFillBarClass) {
            PanelBar &bar = *bars.back();
            bar.On<25, 0>([&bar](const uint32_t *) { return Log(bar.name + ".CopyFilledImage"), 0u; });
        } else if (classId == kWantsClass) {
            SubPanel &panel = *panels[classId];
            const auto note = [&panel](const char *what) {
                return [&panel, what](const uint32_t *a) { return Log(panel.name + what + B(a[0]) + ")"), 0u; };
            };
            panel.wants.On<3, 0>([&panel](const uint32_t *) { return U(&panel); });
            panel.wants.On<5, 1>(note(".wants5("));
            panel.wants.On<6, 1>(note(".wants6("));
            panel.wants.On<7, 1>(note(".wants7("));
        }
        return made;
    }
};

cIGZCOM *__cdecl StandMeterCOM()
{
    static Obj com("com");
    com.On<3, 3>([](const uint32_t *a) { return MeterWorld::sMeterWorld->MakePart(a[0], a[1], a[2]); });
    return com.As<cIGZCOM>();
}
bool __cdecl StandLoadMeterScript(uint32_t script, cIGZUnknown *host, cIGZWinProc *procedure, cIGZScriptableControlSet **out,
                                  bool screenSized)
{
    MeterWorld &world = *MeterWorld::sMeterWorld;
    const bool isWants = script == kWantsScript;
    Log("LoadUIScript(" + X(script) + "," + NameOf(U(host)) + "," +
        (isWants ? NameOf(U(procedure)) : procedure ? "the meter" : "null") + "," + (out ? "out" : "null") + "," +
        N(screenSized) + ")");
    if (isWants) return world.LoadScript(script, reinterpret_cast<Win *>(host), reinterpret_cast<Obj *>(procedure));
    return world.scriptLoads;
}

struct MeterStands {
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624, shape::CodeOf(&GameDelete)};
    shape::CodePatch gameAtexit{0x824cbe, shape::CodeOf(&NoAtexit)};
    shape::StandIn com{0x1ae18d, &GZCOM, &StandMeterCOM};
    shape::StandIn loadScript{0xb41b50, &LoadUIScript, &StandLoadMeterScript};
    shape::StandIn mask{0x741d03, &ui_image::ApplyAlphaMask, &StandMask};
    shape::StandIn secondary{0x54add0, &WantGetSecondaryAspiration, &StandSecondary};
    shape::StandIn keyDown{0x9d0006, &cRZKeyboard::AsyncKeyDown, &StandKeyDown};
    svcfx::AllocatorScope allocator;
};

// ---- scenarios -------------------------------------------------------------------------------------------------------

// What several windows are told one after the other has no order among them (the header): each unbroken run of these lines
// is sorted by window.
void SortWindows()
{
    difftest::NotCounted quiet;
    const auto window = [](const std::string &line) { return line.substr(0, line.find('.')); };
    const auto shows = [&](const std::string &line) {
        const std::string what = line.substr(window(line).size());
        return what.rfind(".SetFlag(", 0) == 0 || what.rfind(".SetVisible(", 0) == 0 || what == ".Hide";
    };
    for (auto from = gLog.begin(); from != gLog.end();) {
        from = std::find_if(from, gLog.end(), shows);
        const auto to = std::find_if_not(from, gLog.end(), shows);
        std::stable_sort(from, to, [&](const std::string &a, const std::string &b) { return window(a) < window(b); });
        from = to;
    }
}

// A bool as the game may push it: only the low byte counts.
uint32_t Pushed(bool value) { return 0x5a5a5a00u | (value ? 1u : 0u); }

struct MeterCalls {
    difftest::Context &ctx;
    Subject<Meter> &subject;
    MeterWorld &world;
    Meter *operator->() { return subject.get(); }
    template <class R, class... A> R Do(uint32_t rva, A... a) { return CallRva<R>(ctx, subject.route, rva, subject.get(), a...); }
    template <class R, class... A> R Slot(unsigned slot, A... a) { return subject.Call<R>(slot, a...); }
    template <class R, class... A> R Face(unsigned slot, A... a) { return subject.CallFace<R>(kFace, slot, a...); }

    void Answer(const char *what, uint32_t answer) { Log(std::string(what) + " -> " + B(answer)); }
    void Attach(Win *window)
    {
        Answer("attach", Slot<uint32_t>(6, static_cast<void *>(window), static_cast<void *>(nullptr)));
    }
    void Detach() { Answer("detach", Slot<uint32_t>(7, static_cast<void *>(&world.meter), static_cast<void *>(nullptr))); }
    void Send(unsigned slot, uint32_t id, uint32_t param1 = 0, uint32_t param2 = 0)
    {
        WindowMessage message = Message(id, param1, param2);
        Answer("message", Slot<uint32_t>(slot, static_cast<void *>(&world.meter), &message));
    }
    void Post(GameMessage &message)
    {
        Answer("game message", subject.CallFace<uint32_t>(kTarget, 3, static_cast<void *>(&message)));
    }
    void SetShown(bool shown, bool force) { Face<void>(10, Pushed(shown), Pushed(force)); }
    void SetAllowed(bool allowed) { Face<void>(9, Pushed(allowed)); }
    void Tick() { Answer("tick", Slot<uint32_t>(24, static_cast<void *>(&world.meter))); }
    void Refresh() { Do<void>(0x62c383); }
    void SetPartner(uint32_t dataId, int16_t id, uint32_t aspiration, bool force)
    {
        Do<void>(0x62be46, dataId, 0x7b7b0000u | static_cast<uint16_t>(id), 0x7b7b0000u | aspiration, Pushed(force));
    }
    void SetExpanded(bool expanded, bool force, bool fade)
    {
        Do<void>(0x62ba0f, Pushed(expanded), Pushed(force), Pushed(fade));
    }
    void UpdateFrames(bool fade, bool ofMeter, bool ofWants)
    {
        Do<void>(0x62bb79, Pushed(fade), Pushed(ofMeter), Pushed(ofWants));
    }
    void SetScore(float fraction, bool atOnce) { Do<void>(0x62b4af, fraction, Pushed(atOnce)); }
    void SetTimeLeft(int32_t minutes, bool atOnce) { Do<void>(0x62b7ae, minutes, Pushed(atOnce)); }

    void LogState()
    {
        const Meter *const meter = subject.get();
        std::string line = "held:";
        const auto add = [&line](const auto &...held) { ((line += " " + NameOf(U(held.Get()))), ...); };
        add(meter->mWindow, meter->mBar, meter->mTime, meter->mTimeWarning, meter->mMeterPart, meter->mMeterPartEmpty,
            meter->mBarPart, meter->mBarPartEmpty, meter->mRiseAnimation, meter->mFallAnimation, meter->mTopAnimation,
            meter->mRiseImage, meter->mFallImage, meter->mWantsWindow, meter->mWantsPanel, meter->mWantsArea,
            meter->mFewWants, meter->mManyWants, meter->mFewWantsEmpty, meter->mManyWantsEmpty, meter->mWantsHost);
        for (int i = 0; i < Meter::kLevelCount; ++i) add(meter->mLevelOff[i], meter->mLevelOn[i]);
        Log(line);
        Log("at " + N(meter->mRightMargin) + "," + N(meter->mTop) + ", kind " + S(meter->mKind) + ", level " + N(meter->mLevel) +
            ", warns at " + N(meter->mWarningMinutes) + ", constant " + N(meter->mUnidentifiedC4) + ", shown " +
            N(meter->mShown) + N(meter->mModeEntered) + N(meter->mAllowed) + ", of " + N(meter->mPersonObjectId) + ", partner " +
            X(meter->mPartnerDataId) + "," + N(meter->mPartnerId) + "," + N(meter->mPartnerAspiration) + ", ticks " +
            N(meter->mTicks) + ", short " + N(meter->mTimeIsShort) + ", empty " + N(meter->mScoreIsEmpty) + ", script " +
            X(meter->mScript) + ", wants " + N(meter->mExpanded) + N(meter->mPlayerExpanded) + N(meter->mHasFewWants));
        if (!meter->mScoreCurve) return Log("no curve");
        char curve[96];
        const auto at = [meter](float x) { return static_cast<double>(meter->mScoreCurve->Evaluate(x)); };
        std::snprintf(curve, sizeof curve, "curve %d %g %g %g %g", meter->mScoreCurve->GetPointCount(), at(0), at(150), at(333),
                      at(2000));
        Log(curve);
    }
};

using MeterTweak = std::function<void(MeterWorld &)>;
const MeterTweak kPlain = [](MeterWorld &) {};

template <class Scenario>
void RunMeter(difftest::Context &ctx, const std::string &what, const std::string &expected, const MeterTweak &tweak,
              Scenario scenario)
{
    Compare<Meter, MeterWorld>(ctx, what, expected, tweak, [&](Subject<Meter> &subject, MeterWorld &world) {
        MeterCalls call{ctx, subject, world};
        scenario(call);
        SortWindows();
        call.LogState();
    });
}
template <class Scenario>
void RunAttached(difftest::Context &ctx, const std::string &what, const std::string &expected, const MeterTweak &tweak,
                 Scenario scenario)
{
    RunMeter(ctx, what, expected, tweak, [&](MeterCalls &call) {
        call.Attach(&call.world.meter);
        ForgetLog();
        scenario(call);
    });
}

// The selected Sim on a date with a partner, a score and minutes left.
void Date(MeterWorld &world, int16_t partner, int16_t score, int16_t minutes)
{
    world.sim.data[0xc2] = static_cast<uint16_t>(partner);
    world.sim.data[0xbe] = static_cast<uint16_t>(score);
    world.sim.data[0xbd] = static_cast<uint16_t>(minutes);
}

} // namespace

DIFF_TEST(TSWinProcDatingScoreMeter_Lifetime, 0x62ad06) // and 0x62aef8, 0x62b13e, 0x62b2a4
{
    MeterStands stands;
    CheckConstructor<Meter>(ctx, 0x62ad06, 0x62aef8, {0x10, 0x14, 0xc4, 0xc8, 0xe0, 0xe8});
    RunMeter(ctx, "message ids", "window id 0xfabce39a", kPlain, [](MeterCalls &call) {
        for (const uint32_t id : call->mMessageIds) Log("id " + X(id));
        for (const uint32_t id : call->mWindowMessages.mIds) Log("window id " + X(id));
    });
    // Without a detach the destructor gives back all it holds.
    RunMeter(ctx, "the destructor lets go", "attach -> true", kPlain, [](MeterCalls &call) { call.Attach(&call.world.meter); });

    gLog.reserve(4096); // nothing of the test's own is freed while deletes are recorded
    CheckDeleting<Meter>(ctx, 5, +[](Meter &) {});

    for (const Route route : {Route::kOriginal, Route::kHooked}) {
        difftest::AllocationCounter counter;
        void *const face = CallFree<void *>(ctx, route, 0x62b2a4);
        void *out = nullptr;
        ++ctx.cases;
        if (!CallSlot<bool>(face, 0, cITSWinProcDatingScoreMeter::kIid, &out) || out != face)
            ctx.Fail("%s: not the face it hands out", RouteName(route));
        const auto side = route == Route::kOriginal ? vtpair::Side::Original : vtpair::Side::Ours;
        ++ctx.cases;
        if (!vtpair::IsTableOf(vtpair::WordAt(static_cast<uint8_t *>(face) - kFace), side, Meter::kOriginalVTable))
            ctx.Fail("%s: no meter", RouteName(route));
        const uint32_t left = CallSlot<uint32_t>(face, 2); // the last reference deletes it
        ++ctx.cases;
        if (left != 0) ctx.Fail("%s: %u references", RouteName(route), left);
        const int64_t blocks = counter.Blocks();
        ++ctx.cases;
        if (route != Route::kOriginal && blocks != 0) ctx.Fail("%d blocks left", static_cast<int>(blocks));
    }
}

DIFF_TEST(TSWinProcDatingScoreMeter_QueryInterface, 0x62b3f2)
{
    MeterStands stands;
    RunMeter(ctx, "interfaces", "0xaf85e20f: true +0x8", kPlain, [](MeterCalls &call) {
        call.Slot<uint32_t>(1); // never down to none: that deletes it
        for (const uint32_t iid : {1u, 0xaf85e20fu, cIGZWinProc::kIid, 0x652294c7u, 0u}) {
            for (const uint32_t offset : {0u, kFace, kTarget}) {
                void *out = reinterpret_cast<void *>(0x77);
                const uint32_t answer = call.subject.CallFace<uint32_t>(offset, 0, iid, &out);
                const uint32_t at = U(out) == 0x77 ? 0x77 : U(out) - U(call.subject.get());
                Log(X(iid) + ": " + B(answer) + " +" + X(at));
                if (answer & 0xff) Log("references " + S(call.Slot<uint32_t>(2)));
            }
            call.Answer("nowhere to put it", call.Slot<uint32_t>(0, iid, static_cast<void **>(nullptr)));
        }
        Log("references " + S(call.subject.CallFace<uint32_t>(kFace, 1)) + S(call.subject.CallFace<uint32_t>(kTarget, 1)));
        Log("references " + S(call.subject.CallFace<uint32_t>(kFace, 2)) + S(call.subject.CallFace<uint32_t>(kTarget, 2)));
    });
}

DIFF_TEST(TSWinProcDatingScoreMeter_LoadWindow, 0x62b2fa)
{
    MeterStands stands;
    const auto load = [](MeterCalls &call) {
        for (const uint32_t kind : {0u, 1u, 0u, 2u}) call.Answer("load", call.Face<uint32_t>(5, kind));
        Log(call.Face<void *>(3) == call.subject.get() ? "its own procedure" : "another procedure");
        Log("window " + NameOf(call.Face<uint32_t>(4)));
    };
    RunMeter(ctx, "load", "LoadUIScript(0xcafe0070,lotView,the meter,null,1)", kPlain, load);
    RunMeter(ctx, "script missing", "load -> false", [](MeterWorld &world) { world.scriptLoads = false; }, load);
    RunMeter(ctx, "no lot view", "load -> false", [](MeterWorld &world) { world.lotViewObj = nullptr; }, load);
    RunMeter(ctx, "no toolbar", "load -> false", [](MeterWorld &world) { world.RemoveToolbar(); }, load);
}

DIFF_TEST(TSWinProcDatingScoreMeter_AttachAndDetach, 0x62c6f0) // and 0x62d028, 0x62b85a
{
    MeterStands stands;
    const auto attach = [](MeterCalls &call) {
        call.Attach(&call.world.meter);
        call.LogState();
        Log("window " + NameOf(call.Face<uint32_t>(4)));
        call->mShown = true;
        call.Detach();
    };
    RunMeter(ctx, "attach", "fallPicture", kPlain, attach);
    RunMeter(ctx, "an outing", "kind 1", kPlain, [&](MeterCalls &call) {
        call->mKind = Meter::kGroupOuting;
        attach(call);
    });
    RunMeter(ctx, "no window", "attach -> false", kPlain, [](MeterCalls &call) { call.Attach(nullptr); });
    RunMeter(ctx, "attached twice", "attach -> true", kPlain, [&](MeterCalls &call) {
        call.Attach(&call.world.meter);
        attach(call);
    });
    for (const uint32_t id : {0xcau, 0xccu, 0x1000u, 0x2000u, 0xbu, 0xcu, 0xeu, 0xdau, 0xdcu, 0x2003u, 0x2004u, 0x3001u, 0x3007u,
                              0x4001u, 0x4007u, 0x5000u, 0x5001u, 0xf000u, 0xf001u, 0xf002u, 0xf003u, 0xf004u, 0xf0ffu})
        RunMeter(ctx, "without " + X(id), "attach -> true", [id](MeterWorld &world) { world.Take(id); }, attach);
    RunMeter(ctx, "no bar", "create 0x4bdf049e", [](MeterWorld &world) { world.noClass = {kFillBarClass}; }, attach);
    RunMeter(ctx, "no wants panel", "create 0x4d8fb500", [](MeterWorld &world) { world.noClass = {kWantsClass}; }, attach);
    RunMeter(ctx, "no wants script", "attach -> true", [](MeterWorld &world) { world.noScript = {kWantsScript}; }, attach);
    RunMeter(ctx, "no window of the wants", "attach -> true", [](MeterWorld &world) { world.noScriptWindow = {kWantsScript}; },
             attach);
    RunAttached(ctx, "tuning without globals", "constant 321", kPlain, [](MeterCalls &call) {
        call.world.RemoveGlobals();
        call.Do<void>(0x62b85a);
    });
    RunMeter(ctx, "no definitions", "attach -> true", [](MeterWorld &world) { world.definitionsObj = nullptr; }, attach);
    RunMeter(ctx, "no tuning", "attach -> true", [](MeterWorld &world) { world.records.erase(kDateTuning); }, attach);
    RunMeter(ctx, "no score constants", "attach -> true", [](MeterWorld &world) { world.noConstants = {0x100d}; }, attach);
    RunMeter(ctx, "no date constants", "attach -> true", [](MeterWorld &world) { world.noConstants = {0x1001}; }, attach);
    RunMeter(ctx, "tuning again", "curve 8", kPlain, [](MeterCalls &call) {
        call->mKind = Meter::kGroupOuting;
        call.Do<void>(0x62b85a);
        call.LogState();
        call->mKind = Meter::kDate;
        call.Do<void>(0x62b85a);
    });
}

DIFF_TEST(TSWinProcDatingScoreMeter_Showing, 0x62b460) // and 0x62b83e, 0x62bb67, 0x62b2ea
{
    MeterStands stands;
    const auto show = [](MeterCalls &call) {
        for (uint32_t bits = 0; bits < 32; ++bits) {
            call->mShown = bits & 1, call->mModeEntered = bits & 2, call->mAllowed = bits & 4;
            call.SetShown(bits & 8, bits & 16);
            Log("shown " + N(call->mShown));
            call->mShown = bits & 1, call->mAllowed = bits & 4;
            call.SetAllowed(bits & 8);
            Log("allowed " + N(call->mAllowed));
        }
        call.Face<void>(7);
        call.Face<void>(8);
    };
    RunMeter(ctx, "no window", "shown 1", kPlain, show);
    RunAttached(ctx, "shown and hidden", "meter.SetVisible(1)", kPlain, show);
    RunAttached(ctx, "slot 8", "yes", kPlain, [](MeterCalls &call) {
        Log(call.Slot<uint32_t>(8, static_cast<void *>(nullptr), 3) & 0xff ? "yes" : "no");
    });
}

DIFF_TEST(TSWinProcDatingScoreMeter_UpdatePosition, 0x62b363)
{
    MeterStands stands;
    const auto update = [](MeterCalls &call) {
        call.Face<void>(6);
        call.Face<void>(6); // it is there already
        call.world.topPanel.flags = 1;
        call.Face<void>(6);
        call.world.main.width = 800;
        call.Face<void>(6);
        call.world.topPanelObj = nullptr;
        call.Face<void>(6);
    };
    RunAttached(ctx, "position", "meter.MoveTo(824,20)", kPlain, update);
    RunAttached(ctx, "below the panel", "meter.MoveTo(824,85)", [](MeterWorld &world) { world.topPanel.flags = 1; }, update);
    RunMeter(ctx, "no window", "held", kPlain, update);
    RunAttached(ctx, "no main window", "held", [](MeterWorld &world) { world.mainWindow = nullptr; }, update);
}

DIFF_TEST(TSWinProcDatingScoreMeter_Messages, 0x62b249) // and 0x62b160
{
    MeterStands stands;
    const MeterTweak onDate = [](MeterWorld &world) { Date(world, 12, 400, 90); };
    for (const uint32_t id : {kPersonSelected, kPersonDataChanged, kSlotCountChanged, 0x123u})
        RunAttached(ctx, "message " + X(id), "message -> ", onDate, [id](MeterCalls &call) {
            call.Send(3, id, 12);
            call->mPartnerId = 0xfffd;
            for (const uint32_t whose : {12u, 0xfffdu, 0xfffffffdu}) call.Send(3, id, whose);
        });
    RunAttached(ctx, "nobody's slots", "message -> ", onDate, [](MeterCalls &call) { call.Send(3, kSlotCountChanged, 0); });
    RunAttached(ctx, "a tick and a command", "message -> ", onDate, [](MeterCalls &call) {
        call.Send(3, WindowMessage::kCommand, kClicked, 0xd001);
        call.Send(3, WindowMessage::kCommand, 0x1234, 0xd001);
    });
    RunAttached(ctx, "game messages", "meter.SetVisible(1)", onDate, [](MeterCalls &call) {
        call.Answer("no message", call.subject.CallFace<uint32_t>(kTarget, 3, static_cast<void *>(nullptr)));
        call->mShown = true;
        uint32_t whose = 0x1234;
        for (const uint32_t type : {kModeEntered, kModeExited, kThumbnailChanged, 0x8du}) {
            for (const uint32_t picture : {kSimHead, kSimHead + 1}) {
                for (const uint32_t partner : {0x1234u, 0x1235u}) {
                    GameMessage message(type, picture);
                    message.Get<14>(whose);
                    call->mPartnerDataId = partner, call->mPartnerId = 12, call->mPartnerAspiration = 4;
                    call.Post(message);
                    Log("entered " + N(call->mModeEntered) + ", message " + N(message.refs));
                }
            }
        }
        GameMessage other(kModeEntered, 0);
        other.faces.clear();
        call.Post(other);
    });
}

DIFF_TEST(TSWinProcDatingScoreMeter_Commands, 0x62cf52) // and 0x62d007
{
    MeterStands stands;
    const auto click = [](MeterCalls &call) {
        for (const uint32_t button : {0xd000u, 0xd001u, 0xd004u, 0xd007u, 0xd008u, 0u}) {
            call.Send(13, 3, kClicked, button);
            call.Send(25, 3, 0, button);
        }
        call.Send(13, 3, kClicked + 1, 0xd001);
        call.Send(25, 3, 0, 0xd002); // so it stays open
    };
    const MeterTweak ctrl = [](MeterWorld &world) { world.keysDown = {0x11}, world.cheats = true; };
    RunAttached(ctx, "clicks", "sound 1,0x501", kPlain, click);
    RunAttached(ctx, "with Ctrl", "sound 1,0x501", [](MeterWorld &world) { world.keysDown = {0x11}; }, click);
    RunAttached(ctx, "with cheats", "sound 1,0x501", [](MeterWorld &world) { world.cheats = true; }, click);
    RunAttached(ctx, "with both, no partner", "message -> true", ctrl, click);
    const auto partnered = [&](MeterCalls &call) {
        call->mPartnerId = 0xfffd;
        click(call);
    };
    RunAttached(ctx, "with both", "wants.QueueSimUpdate(-3,0)", ctrl, partnered);
    RunAttached(ctx, "with both, no want simulator", "message -> true",
                [&](MeterWorld &world) { ctrl(world), world.wantsObj = nullptr; }, partnered);
}

DIFF_TEST(TSWinProcDatingScoreMeter_Tick, 0x62d171) // and 0x62c309, 0x62c67e
{
    MeterStands stands;
    const auto tick = [](MeterCalls &call) {
        for (uint32_t bits = 0; bits < 16; ++bits) {
            call->mShown = bits & 1, call->mTimeIsShort = bits & 2, call->mExpanded = bits & 4;
            call->mHasFewWants = bits & 8, call->mTicks = static_cast<int32_t>(bits) * 37;
            for (int i = 0; i < 64; ++i) call.Tick();
            Log("ticks " + N(call->mTicks));
            call.Do<void>(0x62c309);
            call.Do<void>(0x62c67e);
        }
    };
    RunAttached(ctx, "ticks", "wants.Animate(true,true)", kPlain, tick);
    RunMeter(ctx, "no window", "tick -> true", kPlain, tick);
    for (const uint32_t id : {0x5000u, 0x5001u, 0xf000u})
        RunAttached(ctx, "without " + X(id), "tick -> true", [id](MeterWorld &world) { world.Take(id); }, tick);
}

DIFF_TEST(TSWinProcDatingScoreMeter_Score, 0x62b4af) // and 0x62bb79, 0x62b7ae
{
    MeterStands stands;
    const auto scores = [](MeterCalls &call) {
        for (int32_t from = -1; from < 7; ++from) {
            for (const float fraction : {0.0f, -0.5f, 0.0004f, 0.0005f, 0.001f, 0.1428f, 0.1434f, 0.2f, 0.4289f, 0.43f, 0.6f,
                                         0.8574f, 0.8577f, 0.95f, 1.0f, 1.3f}) {
                for (const bool atOnce : {false, true}) {
                    call->mLevel = from, call->mExpanded = from & 1, call->mHasFewWants = from & 2;
                    call.SetScore(fraction, atOnce);
                    Log("level " + N(call->mLevel) + ", empty " + N(call->mScoreIsEmpty));
                }
            }
        }
    };
    RunAttached(ctx, "scores", "topAnimation.SetLoopCount(100000)", kPlain, scores);
    RunAttached(ctx, "no sound", "topAnimation.Start", kPlain, [&](MeterCalls &call) {
        call.world.cells.Set(0x10f51b4, nullptr), call.world.cells.Set(0x10c9378, nullptr);
        scores(call);
    });
    RunMeter(ctx, "no window", "level 6", kPlain, scores);
    for (const uint32_t id : {0xbu, 0xcu, 0xeu, 0x2003u, 0x2004u, 0xcau, 0xccu, 0xdau, 0xdcu, 0x3002u, 0x4002u, 0xf001u, 0xf002u,
                              0xf003u, 0xf004u, 0xf000u})
        RunAttached(ctx, "without " + X(id), "level 6", [id](MeterWorld &world) { world.Take(id); }, scores);
    RunAttached(ctx, "no pictures", "bar0.SetFilledImage(null)",
                [](MeterWorld &world) {
                    for (const uint32_t id : {0x2003u, 0x2004u})
                        static_cast<MeterPicture &>(*world.meter.Find(id, true)).image = nullptr;
                },
                scores);

    int levels = 0;
    for (const uint32_t seed : fuzz::Seeds(40)) {
        RunAttached(ctx, "drawn scores " + N(static_cast<int32_t>(seed)), "level", kPlain, [&, seed](MeterCalls &call) {
            std::mt19937 rng(seed);
            for (int i = 0; i < 40; ++i) {
                const int32_t before = call->mLevel;
                call.SetScore(static_cast<float>(rng() % 10500) / 10000.0f, rng() % 4 == 0);
                Log("level " + N(call->mLevel));
                levels += call->mLevel != before;
            }
        });
    }
    fuzz::RequireOccurred(ctx, "a level changed", levels);

    const auto frames = [](MeterCalls &call) {
        for (uint32_t bits = 0; bits < 64; ++bits) {
            call->mExpanded = bits & 8, call->mHasFewWants = bits & 16, call->mScoreIsEmpty = bits & 32;
            call.UpdateFrames(bits & 1, bits & 2, bits & 4);
            Log("---");
        }
    };
    RunAttached(ctx, "frames", "wants.wants6(true)", kPlain, frames);
    RunAttached(ctx, "frames, no wants", "---", [](MeterWorld &world) { world.Take(0xf000); }, frames);

    const auto times = [](MeterCalls &call) {
        for (const int32_t minutes : {0, 1, 29, 30, 31, 44, 45, 46, 59, 60, 61, 600, 3725, -5}) {
            call.SetTimeLeft(minutes, minutes & 1);
            Log("short " + N(call->mTimeIsShort));
        }
    };
    RunAttached(ctx, "times", "timeWarning.SetCaption(01:01)", kPlain, times);
    RunMeter(ctx, "times without a window", "short 1", kPlain, times);
}

DIFF_TEST(TSWinProcDatingScoreMeter_Partner, 0x62be46) // and 0x62ba0f
{
    MeterStands stands;
    const auto partners = [](MeterCalls &call) {
        call->mPlayerExpanded = true;
        call.SetPartner(0, 0, 0, false); // nothing new
        call.SetPartner(0x1234, 12, 4, false);
        call.SetPartner(0x1234, 12, 4, false);
        call.LogState();
        for (const uint32_t mark : {1u, 2u, 0x10u, 0x20u, 0x80u, 0x100u, 0x40u, 3u}) call.SetPartner(0x1234, 12, mark, false);
        call.SetPartner(0x1235, 12, 3, false);
        call.SetPartner(0x1235, -3, 3, false);
        call->mPlayerExpanded = false;
        call.SetPartner(0x1235, -3, 3, true);
        call.SetPartner(0, 0, 0, false);
        call.SetPartner(0, 0, 0, true);
        call->mExpanded = true;
        call.SetPartner(0, 5, 0, false); // nobody's id
    };
    RunAttached(ctx, "partners", "portraitButton.SetTooltip(Cy-Dee)", kPlain, partners);
    for (const uint32_t id : {0x9000u, 0x9001u, 0x9002u, 0x900eu, 0xd000u, 0xd003u, 0xf000u, 0xf0ffu})
        RunAttached(ctx, "without " + X(id), "held", [id](MeterWorld &world) { world.Take(id); }, partners);
    RunAttached(ctx, "no mask", "portrait.Hide",
                [](MeterWorld &world) { static_cast<PanelBitmap &>(*world.meter.Find(0x9001, true)).image = nullptr; }, partners);
    RunAttached(ctx, "no portraits", "portrait.Hide", [](MeterWorld &world) { world.portraitWidth = 0; }, partners);
    RunAttached(ctx, "no panel's face", "portrait.Hide", [](MeterWorld &world) { world.noFace = {kWantsClass}; }, partners);

    const auto expand = [](MeterCalls &call) {
        for (const int32_t slots : {3, 4, 5, -1}) {
            call.world.wantSlots = slots;
            for (uint32_t bits = 0; bits < 32; ++bits) {
                call->mExpanded = bits & 1, call->mPartnerId = bits & 2 ? 12 : 0;
                call.SetExpanded(bits & 4, bits & 8, bits & 16);
                Log("expanded " + N(call->mExpanded) + ", few " + N(call->mHasFewWants));
            }
        }
    };
    RunAttached(ctx, "expand", "sound 1,0x502", kPlain, expand);
    RunAttached(ctx, "expand, no counts", "few 1", [](MeterWorld &world) { world.hasCounts = false; }, expand);
    RunAttached(ctx, "expand, no simulator", "few 1", [](MeterWorld &world) { world.wantsObj = nullptr; }, expand);
    RunAttached(ctx, "expand, no part", "expanded 0", [](MeterWorld &world) { world.Take(0xf000); }, expand);
    RunAttached(ctx, "expand, no host", "expanded 0", [](MeterWorld &world) { world.Take(0xf0ff); }, expand);
    RunAttached(ctx, "expand, no panel's face", "expanded 0", [](MeterWorld &world) { world.noFace = {kWantsClass}; }, expand);
}

DIFF_TEST(TSWinProcDatingScoreMeter_Refresh, 0x62c383)
{
    MeterStands stands;
    const auto refresh = [](MeterCalls &call) {
        call->mModeEntered = true;
        call.Refresh();
        call.LogState();
        call.Refresh();
    };
    const auto dates = [&](const std::string &what, const std::string &expected, const MeterTweak &tweak) {
        RunAttached(ctx, what, expected, [&](MeterWorld &world) { Date(world, 12, 400, 90), tweak(world); }, refresh);
    };
    dates("a date", "time.SetCaption(01:30)", kPlain);
    dates("nobody selected", "shown 011", [](MeterWorld &world) { world.selected = nullptr; });
    dates("no bridge", "shown 011", [](MeterWorld &world) { world.bridgeObj = nullptr; });
    RunAttached(ctx, "no globals", "shown 011", [](MeterWorld &world) { Date(world, 12, 400, 90); }, [&](MeterCalls &call) {
        call.world.RemoveGlobals();
        refresh(call);
    });
    dates("time over", "shown 011", [](MeterWorld &world) { Date(world, 12, 400, 0); });
    dates("past", "shown 011", [](MeterWorld &world) { Date(world, 12, 400, -3); });
    dates("an outing", "shown 011", [](MeterWorld &world) { Date(world, 0, 400, 90); });
    dates("a partner unknown", "partner 0x0", [](MeterWorld &world) { Date(world, 99, 400, 90); });
    dates("a partner without data", "partner 0x0", [](MeterWorld &world) { Date(world, 7, 400, 90); });
    dates("two aspirations", "partner 0x1234,12,2", [](MeterWorld &world) {
        world.otherSim.data[0x2e] = 0x12, world.secondary = 0x10;
    });
    dates("one aspiration", "partner 0x1234,12,16", [](MeterWorld &world) { world.otherSim.data[0x2e] = 0x10, world.secondary = 0; });
    dates("a partner elsewhere", "partner 0x1234,12,32", [](MeterWorld &world) { world.peopleByHandle.clear(); });
    dates("no object table", "partner 0x1234,12,32", [](MeterWorld &world) { world.objectsObj = nullptr; });
    RunAttached(ctx, "an outing's meter", "partner 0x0", [](MeterWorld &world) { Date(world, 0, 400, 20); },
                [&](MeterCalls &call) {
                    call->mKind = Meter::kGroupOuting;
                    refresh(call);
                    Date(call.world, 12, 400, 20);
                    refresh(call);
                });
    RunMeter(ctx, "no window", "held", kPlain, refresh);
    RunAttached(ctx, "no curve", "bar0.SetValue(400,false,false)", [](MeterWorld &world) { Date(world, 12, 400, 90); },
                [&](MeterCalls &call) {
                    cITSPiecewiseFunction *const curve = call->mScoreCurve.release();
                    refresh(call);
                    call->mScoreCurve.reset(curve);
                });

    // An evening with drawn events.
    int shown = 0, blinked = 0;
    for (const uint32_t seed : fuzz::Seeds(120)) {
        RunAttached(ctx, "evening " + N(static_cast<int32_t>(seed)), "held", [seed](MeterWorld &world) {
            std::mt19937 rng(seed);
            if (rng() % 4 == 0) world.Take(std::array{0x5000u, 0x5001u, 0xf000u, 0xf0ffu, 0xeu, 0x9001u}[rng() % 6]);
        }, [&, seed](MeterCalls &call) {
            std::mt19937 rng(seed);
            int16_t score = 300, minutes = 120, partner = 12;
            for (int i = 0; i < 40; ++i) {
                switch (rng() % 10) {
                case 0: call.SetAllowed(rng() % 3 != 0); break;
                case 1: {
                    GameMessage message(rng() % 3 ? kModeEntered : kModeExited, 0);
                    call.Post(message);
                    break;
                }
                case 2: call.Send(3, WindowMessage::kCommand, kClicked, 0xd001 + rng() % 7); break;
                case 3: partner = std::array<int16_t, 5>{12, 12, -3, 0, 99}[rng() % 5]; break;
                case 4: minutes = static_cast<int16_t>(rng() % 90) - 2; break;
                case 5: call.world.selected = rng() % 5 == 0 ? nullptr : rng() % 5 == 0 ? &call.world.otherSim : &call.world.sim; break;
                case 6: {
                    call.world.wantSlots = static_cast<int32_t>(rng() % 7);
                    call.Send(3, kSlotCountChanged, static_cast<uint32_t>(static_cast<int32_t>(partner)));
                    break;
                }
                case 7:
                    for (int tick = 0; tick < 35; ++tick) call.Tick();
                    blinked += call->mTimeIsShort && call->mShown;
                    break;
                default: score = static_cast<int16_t>(rng() % 1000); break;
                }
                Date(call.world, partner, score, minutes);
                call.Send(3, rng() % 2 ? kPersonDataChanged : kPersonSelected);
                shown += call->mShown;
                call.LogState();
            }
        });
    }
    fuzz::RequireOccurred(ctx, "the meter was shown", shown);
    fuzz::RequireOccurred(ctx, "the time blinked", blinked);
}
