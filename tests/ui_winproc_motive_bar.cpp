// Differential tests for cTSWinProcMotiveBar (0xd0 bytes, vtable 0xde22cc, +8 0xde2334, +12 0xde2350), a bar of the motives
// panel with its name and the arrows that show where the level is going.
//
// The world is tests/ui_inventory_routes.h's with a bar's window, a selected Sim and a fill bar the COM makes
// (MotiveWindows). The private helpers run through the slots that call them; the private members are compared after each
// step. The logs hold the calls with an effect, not how often or in which order a getter is asked.
//
// Narrowings:
//   - 0x6225f6 leaves the need, the sum of the levels and the shown trend unset (+0x28, +0x90, +0xb0; what it does last is
//     the stopwatch's mode at 0x6226f0); they are not compared before something sets them.
//   - 0x623647 uses the arrows unchecked (0x6236f0, 0x6236f5) where 0x622cad checks them: no trend is shown here on a bar whose
//     script lacks an arrow.
#include "ui_hud_widgets_fx.h"
#include "ui_inventory_routes.h"
#include "vt_pairs.h"

#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessage2Standard.h"
#include "ui/cTSWinProcMotiveBar.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include <vector>

using MotiveBar = cTSWinProcMotiveBar;

namespace invfx {

template <> const Facts &FactsFor<MotiveBar>()
{
    static const Facts facts{MotiveBar::kSize, 0x6225f6, 0x622794, false, nullptr,
                             {{0, MotiveBar::kOriginalVTable, 25},
                              {8, MotiveBar::kOriginalMotiveVTable, 6},
                              {12, MotiveBar::kOriginalMessageVTable, 4}}};
    return facts;
}

} // namespace invfx

using namespace invfx;
using namespace hudfx;

struct cTSWinProcMotiveBarTestAccess {
    static std::string List(const std::vector<int32_t> &values)
    {
        std::string line = "[";
        for (int32_t value : values) line += N(value) + " ";
        return line + "]";
    }
    static void LogState(const MotiveBar &bar)
    {
        Log("need " + N(static_cast<int32_t>(bar.mNeed)) + (bar.mIsMotive ? " a motive" : " person data") + " '" +
            bar.mName.mString.c_str() + "' '" + bar.mDescription.mString.c_str() + "'");
        Log("levels " + List(bar.mLevels) + " averages " + List(bar.mAverages) + " sum " + N(bar.mLevelSum) + " trend " +
            N(bar.mShownTrend) + " watch " + N(static_cast<int32_t>(bar.mRecordWatch.mStart)));
        LogParts(bar);
    }
    static void LogParts(const MotiveBar &bar)
    {
        Log(Names({bar.mWindow.Get(), bar.mPerson.Get(), bar.mBar.Get(), bar.mFallingArrows[0], bar.mFallingArrows[1],
                   bar.mFallingArrows[2], bar.mRisingArrows[0], bar.mRisingArrows[1], bar.mRisingArrows[2]}));
    }
    static void LogNew(const MotiveBar &bar)
    {
        std::string line = "ids";
        for (uint32_t id : bar.mWindowMessages.mIds) line += " " + X(id);
        line += " and";
        for (uint32_t id : bar.mMessageIds) line += " " + X(id);
        Log(line + (bar.mIsMotive ? " a motive" : " person data") + " '" + bar.mName.mString.c_str() + "' '" +
            bar.mDescription.mString.c_str() + "' " + List(bar.mLevels) + List(bar.mAverages) + " references " +
            N(static_cast<int32_t>(bar.mRefCount)));
        Log("watch " + N(bar.mRecordWatch.mMode) + " " + N(static_cast<int32_t>(bar.mRecordWatch.mStart)) + " " +
            N(static_cast<int32_t>(bar.mRecordWatch.mAccumulated)));
        LogParts(bar);
    }
    static void Fill(MotiveBar &bar, World &world)
    {
        invfx::Fill(world, bar.mWindow, "window"), invfx::Fill(world, bar.mPerson, "person"), invfx::Fill(world, bar.mBar, "bar");
        bar.mLevels = {1, 2, 3};
        bar.mAverages = {1, 2};
        bar.mName = "a name that is too long for the string itself";
        bar.mDescription = "a description that is too long for the string itself";
    }
    static int32_t Trend(const MotiveBar &bar) { return bar.mShownTrend; }
};
using Access = cTSWinProcMotiveBarTestAccess;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcMotiveBar+0", MotiveBar::kOriginalVTable, &MotiveBar::OwnVTable},
    {"cTSWinProcMotiveBar+8", MotiveBar::kOriginalMotiveVTable, &MotiveBar::OwnMotiveVTable},
    {"cTSWinProcMotiveBar+12", MotiveBar::kOriginalMessageVTable, &MotiveBar::OwnMessageVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kMotiveFace = 8, kMessageFace = 12;
constexpr uint32_t kLevelMessage = 0x7ab56431, kDeletedMessage = 0x82;
constexpr uint32_t kTextGroup = 0x7f96c284;
constexpr uint32_t kSpeciesData = 0xba, kMonsterData = 0x54;

// ---- the Sim ---------------------------------------------------------------------------------------------------------

struct BarSim : Obj {
    Obj object;
    std::map<uint32_t, uint32_t> data;
    float motive = 0.0f;
    bool isHuman = true;
    uint32_t objectId = 40;
    explicit BarSim(const std::string &label) : Obj(label), object(label + ".object")
    {
        GetObj<8>(objectFace);
        On<10, 2>([this](const uint32_t *a) {
            if ((a[1] & 0xff) != 1) Log(name + ".GetPersonData(" + X(a[0]) + "," + X(a[1]) + ")");
            return Low16(Find(data, a[0]));
        });
        On<11, 3>([this](const uint32_t *a) {
            Log(name + ".SetPersonData(" + X(a[0]) + "," + N(static_cast<int32_t>(a[1])) + "," + N(static_cast<int32_t>(a[2])) + ")");
            return 0u;
        });
        table[13] = reinterpret_cast<void *>(&GetMotive);
        On<14, 2>([this](const uint32_t *a) {
            float value;
            std::memcpy(&value, &a[1], sizeof value);
            Log(name + ".SetMotive(" + N(static_cast<int32_t>(a[0])) + "," + std::to_string(value) + ")");
            return 0u;
        });
        On<38, 0>([this](const uint32_t *) { return Low8(isHuman); });
        object.On<47, 0>([this](const uint32_t *) { return Low16(objectId); });
    }
    Obj *objectFace = &object;
    uint32_t asked = 0; // the motive
    static float __fastcall GetMotive(BarSim *self, void *, uint32_t which)
    {
        if (which != self->asked) Log(self->name + ".GetMotive(" + N(static_cast<int32_t>(which)) + ")");
        self->asked = which;
        return self->motive;
    }
};

// ---- the bar the COM makes -------------------------------------------------------------------------------------------

struct FillBarFake : Obj {
    Obj proc{"fillBar.proc"};
    Win window{"fillBar.window", 0x77};
    Obj *procObj = &proc, *windowObj = &window;
    int32_t value = 0;
    bool changed = false;
    FillBarFake() : Obj("fillBar")
    {
        faces[cITSWinProcFillBar::kIid] = this;
        GetObj<3>(procObj);
        Note<4>("SetOrientation"), Note<6>("SetMin"), Note<7>("SetMax");
        On<8, 3>([](const uint32_t *a) {
            return Log("fillBar.SetValue(" + N(static_cast<int32_t>(a[0])) + "," + N(a[1] & 0xff) + "," + N(a[2] & 0xff) + ")"), 0u;
        });
        On<11, 1>([this](const uint32_t *a) {
            changed = (a[0] & 0xff) != 0;
            return Log("fillBar.SetChanged(" + N(changed) + ")"), 0u;
        });
        On<12, 1>([](const uint32_t *a) { return Log("fillBar.SetEditable(" + N(a[0] & 0xff) + ")"), 0u; });
        On<14, 1>([](const uint32_t *a) { return Log("fillBar.SetHostWindow(" + NameOf(a[0]) + ")"), 0u; });
        Get<15>(value);
        Get<22>(changed);
        GetObj<24>(windowObj);
    }
    template <int S> void Note(const char *what)
    {
        On<S, 1>([what](const uint32_t *a) {
            return Log(std::string("fillBar.") + what + "(" + N(static_cast<int32_t>(a[0])) + ")"), 0u;
        });
    }
};
FillBarFake *gFillBar = nullptr; // none: the class is not there
cIGZCOM *__cdecl StandBarCOM()
{
    static Obj com("com");
    com.On<3, 3>([](const uint32_t *a) {
        if (a[0] != cITSWinProcFillBar::kClassId) return CallSlot<bool>(StandCOM(), 3, a[0], a[1], a[2]); // the world's
        Log("make the bar");
        if (gFillBar) return gFillBar->Query(a[1], a[2]);
        Put(a[2], nullptr);
        return false;
    });
    return com.As<cIGZCOM>();
}

struct BarStands : InventoryStands {
    WatchStands watches;
    shape::StandIn barCOM{0x1ae18d, &GZCOM, &StandBarCOM};
};

// ---- the windows -----------------------------------------------------------------------------------------------------

struct CaptionButton : Button {
    CaptionButton(const std::string &label, uint32_t id) : Button(label, id)
    {
        On<49, 1>([this](const uint32_t *a) { return Log(name + ".SetCaption(" + Text(a[0]) + ")"), true; });
    }
};

struct DeletedMessage : Obj {
    uint32_t type = kDeletedMessage, data = 40;
    DeletedMessage() : Obj("message")
    {
        faces[cIGZMessage2Standard::kIid] = this;
        Get<4>(type);
        Get<9>(data);
    }
};

struct MotiveWindows {
    Win window{"window", 0x40}, parent{"parent", 0x41}, place{"place", 7};
    Win arrow1{"rising3", 1}, arrow2{"rising2", 2}, arrow3{"rising1", 3}, arrow4{"falling1", 4}, arrow5{"falling2", 5},
        arrow6{"falling3", 6};
    CaptionButton nameButton{"nameButton", 8};
    FillBarFake fillBar;
    BarSim sim{"sim"}, otherSim{"otherSim"};
    Obj *selected = &sim;
    Obj messageServer2{"messageServer2"};
    DeletedMessage message;
    bool testingCheats = false;

    explicit MotiveWindows(InventoryWorld &world)
    {
        for (Win *each : {&window, &parent, &place, &arrow1, &arrow2, &arrow3, &arrow4, &arrow5, &arrow6, &fillBar.window})
            world.AddWindow(*each);
        world.AddControl(nameButton);
        for (const Obj *each : std::initializer_list<const Obj *>{&fillBar, &fillBar.proc, &sim, &otherSim, &messageServer2,
                                                                  &message, &window.gen, &place.gen})
            world.watched.push_back(each);
        window.children = {&arrow1, &arrow2, &arrow3, &arrow4, &arrow5, &arrow6, &place, &nameButton};
        window.parent = &parent;
        window.flags = parent.flags = 1;
        window.gen.On<6, 2>([](const uint32_t *a) {
            return Log("window.SetGenFlag(" + X(a[0]) + "," + N(a[1] & 0xff) + ")"), true;
        });
        place.gen.On<7, 1>([](const uint32_t *a) { return Log("place.SetWinProc(" + NameOf(a[0]) + ")"), true; });
        window.On<3, 1>([](const uint32_t *) { return Log("window.DoMessage"), false; });
        gFillBar = &fillBar;

        world.services[{cGZMessageServer2::kServiceId, cIGZMessageServer2::kIid}] = &messageServer2;
        messageServer2.faces[cIGZMessageServer2::kIid] = &messageServer2;
        messageServer2.On<5, 2>([this](const uint32_t *a) { return Log("notify2 " + BarFace(a[0]) + " of " + X(a[1])), 1u; });
        messageServer2.On<6, 2>([this](const uint32_t *a) { return Log("forget2 " + BarFace(a[0]) + " of " + X(a[1])), 1u; });
        world.globals.Get<31>(testingCheats);
        world.bridge.GetObj<9>(selected);
        for (uint16_t entry = 0; entry <= 0x2d; ++entry) world.Text_(kTextGroup, 0x82, entry, "motive text " + N(entry));
        for (uint16_t entry = 0; entry <= 2; ++entry) world.Text_(kTextGroup, 0xda, entry, "Servo text " + N(entry));
    }
    ~MotiveWindows() { gFillBar = nullptr; }
    std::string BarFace(uint32_t object) const { return "the bar +" + N(static_cast<int32_t>(object - U(bar))); }
    const void *bar = nullptr;
};

using MotiveScenario = std::function<void(Tested<MotiveBar> &, MotiveWindows &)>;
using WindowsTweak = std::function<void(MotiveWindows &, InventoryWorld &)>;
const WindowsTweak kPlain = [](MotiveWindows &, InventoryWorld &) {};

void CompareMotive(difftest::Context &ctx, const std::string &what, const std::string &expected, const WindowsTweak &tweak,
                   const MotiveScenario &scenario)
{
    std::unique_ptr<MotiveWindows> windows;
    CompareRoutes<MotiveBar>(
        ctx, what, expected,
        [&](InventoryWorld &world) {
            difftest::NotCounted quiet;
            gNow = 1000;
            windows.reset(); // before the next takes its place as gFillBar's owner
            windows = std::make_unique<MotiveWindows>(world);
            tweak(*windows, world);
        },
        [&](Tested<MotiveBar> &bar, InventoryWorld &) {
            windows->bar = bar.get();
            scenario(bar, *windows);
            Access::LogState(*bar.get());
        });
}

void Attach(Tested<MotiveBar> &bar, MotiveWindows &windows)
{
    Log("attached " + N(bar.Call<bool>(6, &windows.window, static_cast<void *>(nullptr))));
    Access::LogState(*bar.get());
}
void Detach(Tested<MotiveBar> &bar, MotiveWindows &windows)
{
    Log("detached " + N(bar.Call<bool>(7, &windows.window, static_cast<void *>(nullptr))));
    Access::LogState(*bar.get());
}
void SetMotive(Tested<MotiveBar> &bar, uint32_t motive, bool isSim)
{
    Log("SetMotive(" + N(static_cast<int32_t>(motive)) + "," + N(isSim) + ")");
    bar.CallFace<void>(kMotiveFace, 3, motive, fuzz::DirtyBool(isSim, 3));
    Access::LogState(*bar.get());
}
void SetPersonData(Tested<MotiveBar> &bar, uint32_t index)
{
    Log("SetPersonData(" + X(index) + ")");
    bar.CallFace<void>(kMotiveFace, 4, index);
    Access::LogState(*bar.get());
}
void Refresh(Tested<MotiveBar> &bar)
{
    Log("Refresh");
    bar.CallFace<void>(kMotiveFace, 5);
    Access::LogState(*bar.get());
}
void Tick(Tested<MotiveBar> &bar, MotiveWindows &windows, uint32_t passed)
{
    gNow += passed;
    Log("tick " + N(static_cast<int32_t>(gNow)) + " " + N(bar.Call<bool>(24, &windows.window)));
    Access::LogState(*bar.get());
}

const std::pair<const char *, WindowsTweak> kSims[] = {
    {"a Sim", kPlain},
    {"a PlantSim", [](MotiveWindows &w, InventoryWorld &) { w.sim.data[kMonsterData] = 0x100; }},
    {"a large dog", [](MotiveWindows &w, InventoryWorld &) { w.sim.data[kSpeciesData] = 1, w.sim.isHuman = false; }},
    {"a small dog", [](MotiveWindows &w, InventoryWorld &) { w.sim.data[kSpeciesData] = 2, w.sim.isHuman = false; }},
    {"a cat", [](MotiveWindows &w, InventoryWorld &) { w.sim.data[kSpeciesData] = 3, w.sim.isHuman = false; }},
    {"another species", [](MotiveWindows &w, InventoryWorld &) { w.sim.data[kSpeciesData] = 4, w.sim.isHuman = false; }},
    {"nobody", [](MotiveWindows &w, InventoryWorld &) { w.selected = nullptr; }},
};

// ---- the object ------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSWinProcMotiveBar_Object, 0x6225f6) // and 0x622794, 0x62287a, 0x622da1, 0x622bae
{
    BarStands stands;
    CheckInterfaces<MotiveBar>(ctx, "bar", {cITSWinProcMotiveBar::kIID, cIGZMessageTarget2::kMessageTarget2Iid});
    CheckDeleting<MotiveBar>(ctx, "bar", &Access::Fill);
    CheckLifetime<MotiveBar>(ctx, "bar", &Access::Fill, &Access::LogNew);

    // The factory: the motive bar's interface, not yet counted, of an object a Release takes away.
    std::vector<std::string> expected;
    for (const bool isOriginal : {true, false}) {
        InventoryWorld world(ctx);
        gLog.clear();
        difftest::AllocationCounter counter;
        auto *const face = isOriginal ? ctx.Original<cITSWinProcMotiveBar *(__cdecl *)()>(0x622bae)() : MotiveBar::Create();
        const auto *const bar = reinterpret_cast<const MotiveBar *>(reinterpret_cast<const uint8_t *>(face) - kMotiveFace);
        Log("made, references " + N(static_cast<int32_t>(bar->mRefCount)));
        Log("count " + N(static_cast<int32_t>(CallSlot<uint32_t>(face, 1))));
        CallSlot<uint32_t>(face, 2);
        const int64_t blocks = counter.Blocks();
        Expect(ctx, 0, static_cast<uint32_t>(blocks), "Create: blocks left");
        if (isOriginal) expected = gLog;
        else SameLogs(ctx, "Create", expected, gLog);
    }
}

// ---- the window ------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSWinProcMotiveBar_Attach, 0x6237d4) // and 0x623ec1, 0x62318c
{
    BarStands stands;
    const auto without = [](Win &(*pick)(MotiveWindows &)) {
        return [pick](MotiveWindows &w, InventoryWorld &) {
            Win &gone = pick(w);
            std::erase_if(w.window.children, [&gone](const Obj *child) { return child->win == &gone; });
        };
    };
    const std::pair<const char *, WindowsTweak> variants[] = {
        {"as it is", kPlain},
        {"testing cheats", [](MotiveWindows &w, InventoryWorld &) { w.testingCheats = true; }},
        {"no script", [](MotiveWindows &, InventoryWorld &world) { world.scriptsReport = false; }},
        {"no generic window", [](MotiveWindows &w, InventoryWorld &) { w.window.faces.erase(kIidWinGen); }},
        {"no bar class", [](MotiveWindows &, InventoryWorld &) { gFillBar = nullptr; }},
        {"no window of the bar", [](MotiveWindows &w, InventoryWorld &) { w.fillBar.windowObj = nullptr; }},
        {"no place", without([](MotiveWindows &w) -> Win & { return w.place; })},
        {"a plain place", [](MotiveWindows &w, InventoryWorld &) { w.place.faces.erase(kIidWinGen); }},
        {"no name", without([](MotiveWindows &w) -> Win & { return w.nameButton.window; })},
        {"no arrow 1", without([](MotiveWindows &w) -> Win & { return w.arrow1; })},
        {"no arrow 2", without([](MotiveWindows &w) -> Win & { return w.arrow2; })},
        {"no arrow 3", without([](MotiveWindows &w) -> Win & { return w.arrow3; })},
        {"no arrow 4", without([](MotiveWindows &w) -> Win & { return w.arrow4; })},
        {"no arrow 5", without([](MotiveWindows &w) -> Win & { return w.arrow5; })},
        {"no arrow 6", without([](MotiveWindows &w) -> Win & { return w.arrow6; })},
        {"nothing", [](MotiveWindows &w, InventoryWorld &) { w.window.children.clear(); }},
        {"no message target", [](MotiveWindows &w, InventoryWorld &) { w.window.faces.erase(cIGZMessageTarget::kIid); }},
    };
    for (const auto &[what, tweak] : variants) {
        CompareMotive(ctx, what, "attached ", tweak, [](Tested<MotiveBar> &bar, MotiveWindows &windows) {
            SetMotive(bar, 7, true); // the texts wait for the window
            Attach(bar, windows);
            Refresh(bar);
            Detach(bar, windows);
            Refresh(bar);
            Tick(bar, windows, 600);
            Attach(bar, windows);
        });
    }
    CompareMotive(ctx, "attach to nothing", "attached 0", kPlain, [](Tested<MotiveBar> &bar, MotiveWindows &) {
        Log("attached " + N(bar.Call<bool>(6, static_cast<void *>(nullptr), static_cast<void *>(nullptr))));
        Access::LogState(*bar.get());
        Log("detached " + N(bar.Call<bool>(7, static_cast<void *>(nullptr), static_cast<void *>(nullptr))));
    });
}

// ---- the need --------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSWinProcMotiveBar_Need, 0x62326f) // and 0x623471, 0x623483, 0x622d19, 0x622cd1, 0x622e4a, 0x62318c
{
    BarStands stands;
    for (const auto &[who, tweak] : kSims) {
        CompareMotive(ctx, std::string("needs of ") + who, "nameButton.SetCaption(motive text 4)", tweak,
                      [](Tested<MotiveBar> &bar, MotiveWindows &windows) {
                          Attach(bar, windows);
                          for (uint32_t motive = 0; motive <= 0x11; ++motive) {
                              for (bool isSim : {true, false}) {
                                  SetMotive(bar, motive, isSim);
                                  windows.sim.motive = static_cast<float>(motive) * 7.3f - 50.0f;
                                  Refresh(bar);
                                  SetMotive(bar, motive, isSim); // of the person it knows now
                              }
                          }
                          for (uint32_t index : {0u, 5u, 0x54u, 0x67u, 0x68u, 0x69u, 0x6eu, 0x6fu, 0x70u, 0xfffffff1u}) {
                              windows.sim.data[index] = index == 0x54 ? 0x100 : 0xfff0 + (index & 0xf);
                              SetPersonData(bar, index);
                              Refresh(bar);
                          }
                      });
    }
    CompareMotive(ctx, "missing texts", "no text", [](MotiveWindows &, InventoryWorld &world) { world.strings.clear(); },
                  [](Tested<MotiveBar> &bar, MotiveWindows &windows) {
                      Attach(bar, windows);
                      SetMotive(bar, 5, true);
                  });
}

DIFF_TEST(cTSWinProcMotiveBar_Refresh, 0x622e4a) // and 0x622d19, 0x622cd1
{
    BarStands stands;
    const std::pair<const char *, WindowsTweak> variants[] = {
        {"as it is", kPlain},
        {"hidden", [](MotiveWindows &w, InventoryWorld &) { w.window.flags = 0; }},
        {"in a hidden window", [](MotiveWindows &w, InventoryWorld &) { w.parent.flags = 0; }},
        {"no globals", [](MotiveWindows &, InventoryWorld &world) { world.cells.Set(0x10cc288, nullptr); }},
        {"no bridge", [](MotiveWindows &, InventoryWorld &world) { world.bridgeObj = nullptr; }},
        {"nobody selected", [](MotiveWindows &w, InventoryWorld &) { w.selected = nullptr; }},
    };
    for (const auto &[what, tweak] : variants) {
        for (bool attached : {true, false}) {
            CompareMotive(ctx, std::string("refresh, ") + what, "Refresh", kPlain,
                          [&, change = &tweak](Tested<MotiveBar> &bar, MotiveWindows &windows) {
                              if (attached) Attach(bar, windows);
                              (*change)(windows, Here());
                              SetMotive(bar, 14, true);
                              windows.sim.motive = -33.9f;
                              Refresh(bar);
                              for (float motive : {99.99f, -0.5f, 0.0f, -100.0f, 100.0f}) windows.sim.motive = motive, Refresh(bar);
                              windows.selected = windows.selected ? &windows.otherSim : nullptr;
                              Refresh(bar);
                          });
        }
    }
}

// ---- the messages ----------------------------------------------------------------------------------------------------

DIFF_TEST(cTSWinProcMotiveBar_Messages, 0x622b36) // and 0x623e49, 0x622a6a
{
    BarStands stands;
    const std::pair<const char *, WindowsTweak> variants[] = {
        {"as it is", kPlain},
        {"hidden", [](MotiveWindows &w, InventoryWorld &) { w.window.flags = 0; }},
        {"in a hidden window", [](MotiveWindows &w, InventoryWorld &) { w.parent.flags = 0; }},
        {"nobody selected", [](MotiveWindows &w, InventoryWorld &) { w.selected = nullptr; }},
        {"no bar", [](MotiveWindows &, InventoryWorld &) { gFillBar = nullptr; }},
    };
    const auto send = [](Tested<MotiveBar> &bar, Win *window, uint32_t id, uint32_t param1) {
        WindowMessage message = Message(id, param1);
        Log("message " + X(id) + " " + X(param1) + ": " + N(bar.Call<bool>(3, window, &message)));
        Access::LogState(*bar.get());
    };
    for (const auto &[what, tweak] : variants) {
        for (bool isMotive : {true, false}) {
            CompareMotive(ctx, std::string("messages, ") + what, "message", kPlain,
                          [&, change = &tweak](Tested<MotiveBar> &bar, MotiveWindows &windows) {
                              (*change)(windows, Here());
                              const uint32_t windowFlags = std::exchange(windows.window.flags, 1u);
                              const uint32_t parentFlags = std::exchange(windows.parent.flags, 1u);
                              Attach(bar, windows);
                              if (isMotive) SetMotive(bar, 6, true);
                              else SetPersonData(bar, 0x68);
                              Refresh(bar);
                              windows.window.flags = windowFlags, windows.parent.flags = parentFlags;
                              windows.sim.motive = 12.6f, windows.sim.data[0x68] = 0xffd0;
                              for (uint32_t id : {kLevelMessage, kLevelMessage + 1, 5u}) {
                                  send(bar, &windows.window, id, 0);
                                  send(bar, nullptr, id, 0);
                              }
                              // The player drags the bar.
                              for (int32_t value : {-100, -7, 0, 64, 70000}) {
                                  windows.fillBar.value = value;
                                  windows.fillBar.changed = value != 0;
                                  for (uint32_t param1 : {0x2c43a896u, 0x2c43a897u, 0x2c43a897u, 0x8d26253cu})
                                      send(bar, &windows.window, WindowMessage::kCommand, param1);
                              }
                          });
        }
    }
    // The person is deleted.
    const std::pair<const char *, WindowsTweak> deletions[] = {
        {"as it is", kPlain},
        {"hidden", [](MotiveWindows &w, InventoryWorld &) { w.window.flags = 0; }},
        {"in a hidden window", [](MotiveWindows &w, InventoryWorld &) { w.parent.flags = 0; }},
        {"nobody selected", [](MotiveWindows &w, InventoryWorld &) { w.selected = nullptr; }},
        {"another object", [](MotiveWindows &w, InventoryWorld &) { w.message.data = 41; }},
        {"an id past 16 bits", [](MotiveWindows &w, InventoryWorld &) { w.message.data = 0x10028; }},
        {"a negative id", [](MotiveWindows &w, InventoryWorld &) { w.message.data = 0xfffffffb, w.sim.objectId = 0xfffb; }},
        {"a negative id of 16 bits", [](MotiveWindows &w, InventoryWorld &) { w.message.data = 0xfffb, w.sim.objectId = 0xfffb; }},
        {"another message", [](MotiveWindows &w, InventoryWorld &) { w.message.type = 0x83; }},
        {"another kind of message", [](MotiveWindows &w, InventoryWorld &) { w.message.faces.clear(); }},
    };
    for (const auto &[what, tweak] : deletions) {
        for (bool attached : {true, false}) {
            CompareMotive(ctx, std::string("deleted, ") + what, "told ", kPlain,
                          [&, change = &tweak](Tested<MotiveBar> &bar, MotiveWindows &windows) {
                              if (attached) Attach(bar, windows);
                              if (std::strcmp(what, "nobody selected") == 0) (*change)(windows, Here());
                              Refresh(bar);
                              (*change)(windows, Here());
                              Log("told " + N(bar.CallFace<bool>(kMessageFace, 3, static_cast<void *>(nullptr))));
                              for (int i = 0; i < 2; ++i) {
                                  Log("told " + N(bar.CallFace<bool>(kMessageFace, 3, static_cast<void *>(&windows.message))));
                                  Access::LogState(*bar.get());
                              }
                          });
        }
    }
}

// ---- the arrows ------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSWinProcMotiveBar_Arrows, 0x623647) // and 0x623f37, 0x623096, 0x622c37, 0x622cad
{
    BarStands stands;
    CompareMotive(ctx, "arrows", "rising3.SetVisible(1)", kPlain, [](Tested<MotiveBar> &bar, MotiveWindows &windows) {
        Tick(bar, windows, 600); // no window, nobody
        Attach(bar, windows);
        SetMotive(bar, 5, true);
        Tick(bar, windows, 600); // nobody yet
        Refresh(bar);
        for (uint32_t passed : {0u, 499u, 1u, 499u, 1u, 501u}) Tick(bar, windows, passed);
        for (float level : {4.0f, 9.0f, 30.0f, 30.0f, 28.0f, 10.0f, -60.0f, -61.0f, -61.0f, -61.0f, -61.0f, -61.0f, -61.0f, -61.0f, -61.0f,
                            -61.0f, -61.0f, -61.0f, -61.0f, -50.0f, 0.0f, 100.0f}) {
            windows.sim.motive = level;
            Tick(bar, windows, 500);
        }
        windows.window.flags = 0;
        Tick(bar, windows, 500);
        windows.window.flags = 1, windows.parent.flags = 0;
        Tick(bar, windows, 500);
        windows.parent.flags = 1;
        SetPersonData(bar, 0x68);
        windows.sim.data[0x68] = 0xff9c;
        Tick(bar, windows, 500);
        Refresh(bar);
        Tick(bar, windows, 500);
        Detach(bar, windows);
        Tick(bar, windows, 500);
    });

    uint64_t shown[7] = {}, turns = 0;
    for (uint32_t seed : fuzz::Seeds(200)) {
        CompareMotive(ctx, "random " + N(static_cast<int32_t>(seed)), "tick", kPlain, [&](Tested<MotiveBar> &bar, MotiveWindows &windows) {
            std::mt19937 rng(seed);
            const auto pick = [&rng](int32_t from, int32_t to) {
                return from + static_cast<int32_t>(rng() % static_cast<uint32_t>(to - from + 1));
            };
            Attach(bar, windows);
            if (pick(0, 2)) SetMotive(bar, 7, true);
            else SetPersonData(bar, 0x6f);
            Refresh(bar);
            const int32_t reach = pick(1, 12);
            int32_t level = pick(-80, 80), going = pick(-reach, reach);
            for (int i = 0; i < 60; ++i) {
                if (pick(0, 7) == 0) going = pick(-reach, reach);
                if (pick(0, 7) == 0) going = 0;
                level = std::clamp(level + going, -100, 100);
                windows.sim.motive = static_cast<float>(level) + static_cast<float>(pick(-9, 9)) * 0.1f;
                windows.sim.data[0x6f] = static_cast<uint32_t>(level) & 0xffff;
                if (pick(0, 40) == 0) Refresh(bar);
                const int32_t before = Access::Trend(*bar.get());
                Tick(bar, windows, static_cast<uint32_t>(pick(400, 700)));
                const int32_t trend = Access::Trend(*bar.get());
                ++shown[trend + 3];
                turns += (trend < 0 && before > 0) || (trend > 0 && before < 0);
            }
        });
    }
    for (int32_t trend = -3; trend <= 3; ++trend)
        fuzz::RequireOccurred(ctx, ("trend " + N(trend)).c_str(), shown[trend + 3], 100);
    fuzz::RequireOccurred(ctx, "a trend turned at once", turns, 5);
}

} // namespace
