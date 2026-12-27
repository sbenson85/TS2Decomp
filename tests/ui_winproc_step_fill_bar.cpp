// Differential tests for cTSWinProcStepFillBar (0x98 bytes, vtable 0xde23f4, +8 0xde245c), the bar that shows a value in
// steps, and for 0x624359, which carries a value from one range into another.
//
// The world is the inventory panel's (tests/ui_inventory_fx.h) with a bar's windows in it (BarWindows). The logs hold the
// calls with an effect and every message to the host window, not how often or in which order a getter is asked. The
// stopwatch (tests/rz_stopwatch.cpp), the property table's loader and the two image helpers have tests of their own and
// stand in on both sides.
//
// Narrowings:
//   - 0x623f89 leaves the filled rectangle, the pattern's pace and the glide's start unset (its last store is at 0x62401e);
//     the three are not compared before the window is attached.
//   - 0x624697: a bar whose minimum is its maximum has no button in these tests: the original places it by a rounding of
//     the bits of a NaN or an infinity (0x624778), which no script has.
//   - 0x624100 and 0x6255fd: a step of 0 (more steps than the maximum has units) is not used with the mouse: the original
//     divides by it (0x624273).
//   - 0x624100 asks the bar's window for an edge a second time (0x62413e) where ours keeps the first answer; how often is
//     not compared, and the windows here do not move meanwhile.
#include "ui_inventory_routes.h"
#include "vt_pairs.h"

#include "fuzz_helpers.h"
#include "ui/FamilyTreeParts.h"
#include "ui/LivePanelHelpers.h"
#include "ui/cTSWinProcStepFillBar.h"

#include <cstdint>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace invfx {

using StepBar = cTSWinProcStepFillBar;

template <> const Facts &FactsFor<StepBar>()
{
    static const Facts facts{StepBar::kSize, 0x623f89, 0x624033, false, &cTSWinProcStepFillBar_Constructor,
                             {{0, StepBar::kOriginalVTable, 25}, {8, StepBar::kOriginalBarVTable, 31}}};
    return facts;
}

} // namespace invfx

using namespace invfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcStepFillBar+0", StepBar::kOriginalVTable, &StepBar::OwnVTable},
    {"cTSWinProcStepFillBar+8", StepBar::kOriginalBarVTable, &StepBar::OwnBarVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kBarFace = 8;
constexpr uint32_t kButtonClicked = 0x287259f6;
constexpr uint32_t kVertical = 0, kHorizontal = 1;
constexpr uint32_t kFromTop = 0, kFromBottom = 1, kFromLeft = 2, kFromRight = 3;

std::string RectText(const int32_t *rect)
{
    return "[" + N(rect[0]) + "," + N(rect[1]) + "," + N(rect[2]) + "," + N(rect[3]) + "]";
}

// ---- the stopwatch: a clock the scenarios move -----------------------------------------------------------------------
// IsRunning is left alone: it reads no clock, and a stand-in for it would be folded with it.

uint32_t gNow = 1;

void __fastcall StandSetMode(cRZStopwatch *watch, void *, int32_t mode)
{
    Log("watch.SetMode(" + N(mode) + ")");
    watch->mMode = mode;
    watch->mStart = 0;
}
uint32_t __fastcall StandElapsed(const cRZStopwatch *watch, void *) { return gNow - static_cast<uint32_t>(watch->mStart); }
void __fastcall StandRestart(cRZStopwatch *watch, void *)
{
    Log("watch.Restart");
    watch->mStart = gNow;
}
void __fastcall StandStop(cRZStopwatch *watch, void *)
{
    Log("watch.Stop");
    watch->mStart = 0;
}
bool __fastcall StandLoadFromWindow(cTSUIPropertyTable *table, void *, cIGZWin *window)
{
    return StandLoadProperties(table, nullptr, window, 0);
}

bool __cdecl StandCopyForDrawing(cIGZBuffer *source, uint32_t iid, void **out); // below, with the pictures

struct BarStands : InventoryStands {
    shape::StandIn drawable{0x7422fc, &ui_image::CopyBuffer, &StandCopyForDrawing};
    shape::CodePatch imageMode{0x1c981d, shape::CodeOf(&StandSetMode)};
    shape::CodePatch ourMode{shape::CodeOf(&SetStopwatchMode), shape::CodeOf(&StandSetModeOurs)}; // ours is cdecl
    shape::StandIn elapsed{0x1c9256, &cRZStopwatch::Elapsed, &StandElapsed};
    shape::StandIn restart{0x1c95ec, &cRZStopwatch::Restart, &StandRestart};
    shape::StandIn stop{0x1c9842, &cRZStopwatch::Stop, &StandStop};
    shape::StandIn window{0x744e65, &cTSUIPropertyTable::LoadFromWindow, &StandLoadFromWindow};

    static void __cdecl StandSetModeOurs(cRZStopwatch *watch, int32_t mode) { StandSetMode(watch, nullptr, mode); }
};

// ---- the bar's windows -----------------------------------------------------------------------------------------------

const void *gFace = nullptr; // the tested bar's interface, for the messages that carry it
std::string FaceName(uint32_t object) { return object == U(gFace) ? "the bar" : X(object); }

struct Setup {
    uint32_t orientation = kHorizontal, style = kFromLeft, flags = 1;
    int32_t min = 0, max = 100, steps = 10;
    int32_t width = 120, height = 14, left = 5, top = 3;
    bool hasBar = true, hasImage = true, hasRising = true, hasFalling = true, hasButton = true, hasHost = true,
         hasArrows = true, hasProperties = true, risingHasImage = true;
    std::string duration = "300"; // the property, "" for none
    bool locks = true;
};

struct PictureBuffer : Buffer {
    cGZRect bounds;
    bool locks = true;
    PictureBuffer(const std::string &label, uint32_t w, uint32_t h)
        : Buffer(label, w, h), bounds{0, 0, static_cast<int32_t>(w), static_cast<int32_t>(h)}
    {
        On<12, 0>([this](const uint32_t *) { return U(&bounds); });
        AddDrawing(*this, locks);
    }
    static void AddDrawing(Buffer &buffer, bool &locks)
    {
        buffer.On<6, 1>([&buffer, &locks](const uint32_t *a) { return Log(buffer.name + ".Lock(" + X(a[0]) + ")"), locks; });
        buffer.On<7, 1>([&buffer](const uint32_t *a) { return Log(buffer.name + ".Unlock(" + X(a[0]) + ")"), true; });
        buffer.On<29, 4>([&buffer](const uint32_t *a) {
            Log(buffer.name + ".Blt(" + NameOf(a[0]) + "," + RectText(reinterpret_cast<const int32_t *>(a[1])) + "," +
                RectText(reinterpret_cast<const int32_t *>(a[2])) + "," + N(static_cast<int32_t>(a[3])) + ")");
            return true;
        });
    }
};

// The copy the patterns are drawn on: the image's twin, that can be drawn on.
bool gCopyLocks = true;
bool __cdecl StandCopyForDrawing(cIGZBuffer *source, uint32_t iid, void **out)
{
    const auto *const from = reinterpret_cast<const Buffer *>(source);
    auto &copy = gWorld->Make<PictureBuffer>("copy(" + from->name + ")", from->width, from->height);
    copy.locks = gCopyLocks;
    Log("CopyBuffer(" + from->name + ")");
    return copy.Query(iid, U(out));
}

struct RectBitmap : Bitmap {
    int32_t rect[4] = {0, 0, 0, 0};
    RectBitmap(const std::string &label, uint32_t id) : Bitmap(label, id)
    {
        On<8, 1>([this](const uint32_t *a) {
            std::memcpy(rect, reinterpret_cast<const void *>(a[0]), sizeof rect);
            Log(name + ".SetImageRect(" + RectText(rect) + ")");
            return 0u;
        });
        On<9, 1>([this](const uint32_t *a) {
            std::memcpy(reinterpret_cast<void *>(a[0]), rect, sizeof rect);
            return 0u;
        });
        On<11, 2>([this](const uint32_t *a) {
            return Log(name + ".SetFlag(" + X(a[0]) + "," + N(a[1] & 0xff) + ")"), 0u;
        });
    }
};

struct BarWindows {
    Win window{"window", 0x40}, host{"host", 0x41}, less{"less", 1}, more{"more", 2}, properties{"properties", 9};
    Win other{"other", 0x42}; // the window under the mouse, which the bar's coordinates are not those of
    RectBitmap bar{"bar", 3}, rising{"rising", 7}, falling{"falling", 8};
    Button button{"button", 6};
    PictureBuffer image, risingImage{"risingImage", 6, 4}, fallingImage{"fallingImage", 5, 3}, newImage{"newImage", 80, 9};
    Obj *capture = nullptr;
    Obj *mouseManager;
    int32_t cursorX = 0, cursorY = 0;

    BarWindows(InventoryWorld &world, const Setup &setup)
        : image("image", static_cast<uint32_t>(setup.width), static_cast<uint32_t>(setup.height)), mouseManager(&world.winMgr)
    {
        for (Win *each : {&window, &host, &less, &more, &properties, &other}) {
            world.AddWindow(*each);
            each->GetObj<6>(mouseManager);
        }
        for (Control *each : std::initializer_list<Control *>{&bar, &rising, &falling, &button}) world.AddControl(*each);
        for (const Obj *each : {&image, &risingImage, &fallingImage, &newImage}) world.watched.push_back(each);

        if (setup.hasBar) window.children.push_back(&bar);
        if (setup.hasRising) window.children.push_back(&rising);
        if (setup.hasFalling) window.children.push_back(&falling);
        if (setup.hasButton) window.children.push_back(&button);
        if (setup.hasArrows) window.children.insert(window.children.end(), {&less, &more});
        if (setup.hasProperties) window.children.push_back(&properties);
        for (Win *each : {&less, &more, &properties}) each->win = each;
        if (setup.hasImage) bar.image = &image;
        if (setup.risingHasImage) rising.image = &risingImage;
        falling.image = &fallingImage;
        gCopyLocks = setup.locks;

        bar.window.left = setup.left, bar.window.top = setup.top;
        bar.window.width = setup.width, bar.window.height = setup.height;
        const int32_t whole[4] = {0, 0, setup.width, setup.height};
        std::memcpy(bar.rect, whole, sizeof whole);
        button.window.left = 2, button.window.top = 1;
        world.properties.clear();
        if (!setup.duration.empty()) world.properties["kAnimationDuration"] = setup.duration;

        window.On<60, 1>([this](const uint32_t *a) { return Log("window.SetWidth(" + N(static_cast<int32_t>(a[0])) + ")"), 0u; });
        bar.window.On<64, 4>([this](const uint32_t *a) {
            int32_t area[4];
            std::memcpy(area, a, sizeof area);
            Log("bar.win.SetArea" + RectText(area));
            bar.window.left = area[0], bar.window.top = area[1];
            bar.window.width = area[2] - area[0], bar.window.height = area[3] - area[1];
            return 0u;
        });
        button.On<5, 2>([](const uint32_t *a) {
            return Log("button.SetStyle(" + X(a[0]) + "," + N(a[1] & 0xff) + ")"), true;
        });
        host.On<3, 1>([](const uint32_t *a) {
            const auto *const message = reinterpret_cast<const WindowMessage *>(a[0]);
            Log("host told " + X(message->id) + " " + X(static_cast<uint32_t>(message->param1)) + " " +
                FaceName(static_cast<uint32_t>(message->param2)) + " " + N(static_cast<int32_t>(message->param3)));
            return true;
        });
        for (Win *each : {&window, &other}) {
            each->On<76, 3>([this, each](const uint32_t *a) {
                if (reinterpret_cast<Obj *>(a[0]) != &window) Log(each->name + ".ConvertPointTo(" + NameOf(a[0]) + ")");
                if (each == &window) return true;
                *reinterpret_cast<int32_t *>(a[1]) += 7;
                *reinterpret_cast<int32_t *>(a[2]) -= 2;
                return true;
            });
        }
        world.winMgr.On<29, 0>([this](const uint32_t *) { return U(capture); });
        world.winMgr.On<30, 1>([this](const uint32_t *a) {
            capture = reinterpret_cast<Obj *>(a[0]);
            return Log("SetCapture(" + NameOf(a[0]) + ")"), true;
        });
        world.winMgr.On<31, 1>([this](const uint32_t *a) {
            capture = nullptr;
            return Log("ReleaseCapture(" + NameOf(a[0]) + ")"), true;
        });
        world.winMgr.On<35, 3>([this](const uint32_t *a) {
            if (reinterpret_cast<Obj *>(a[0]) != &window) Log("GetCursorPosIn(" + NameOf(a[0]) + ")");
            *reinterpret_cast<int32_t *>(a[1]) = cursorX;
            *reinterpret_cast<int32_t *>(a[2]) = cursorY;
            return 0u;
        });
        // A message no handler takes ends at the window.
        window.On<3, 1>([](const uint32_t *) { return Log("window.DoMessage"), false; });
    }
};

void LogBar(const StepBar &bar)
{
    Log("value " + N(bar.mValue) + " of " + N(bar.mMin) + ".." + N(bar.mMax) + " limits " + N(bar.mLowerLimit) + ".." +
        N(bar.mUpperLimit) + " steps " + N(bar.mStepCount) + " from " + N(bar.mAnimationStart) + " in " +
        N(static_cast<int32_t>(bar.mAnimationTime)) + " pace " + N(static_cast<int32_t>(bar.mPatternPixelTime)) + " flags " +
        X(bar.mFlags) + " home " + N(bar.mButtonLeft) + "," + N(bar.mButtonTop) + " area " + RectText(&bar.mFilledArea.left) +
        (bar.mChanged ? " changed" : "") + (bar.mEditable ? " editable" : "") + (bar.mPropertiesLoaded ? " loaded" : "") +
        (bar.mDrawn ? " drawn" : ""));
}

// The bar as a panel makes it: set up, then attached.
void Prepare(Tested<StepBar> &subject, BarWindows &windows, const Setup &setup)
{
    gFace = static_cast<cITSWinProcStepFillBar *>(subject.get());
    subject.CallFace<void>(kBarFace, 4, setup.orientation);
    subject.CallFace<void>(kBarFace, 5, setup.style);
    subject.CallFace<void>(kBarFace, 6, setup.min);
    subject.CallFace<void>(kBarFace, 7, setup.max);
    subject.CallFace<void>(kBarFace, 25, setup.steps);
    subject.CallFace<void>(kBarFace, 27, setup.flags);
    if (setup.hasHost) subject.CallFace<void>(kBarFace, 14, &windows.host);
    // The constructors leave these to the attach and to the first glide.
    subject->mAnimationStart = 0;
    subject->mPatternPixelTime = 0;
    subject->mFilledArea = {};
    Log("attached " + N(subject.Call<bool>(6, &windows.window, static_cast<void *>(nullptr))));
    LogBar(*subject.get());
}

using BarScenario = std::function<void(Tested<StepBar> &, BarWindows &)>;

void CompareBars(difftest::Context &ctx, const std::string &what, const std::string &expected, const Setup &setup,
                 const BarScenario &scenario)
{
    std::unique_ptr<BarWindows> windows;
    CompareRoutes<StepBar>(
        ctx, what, expected,
        [&](InventoryWorld &world) {
            difftest::NotCounted quiet;
            gNow = 1000;
            windows = std::make_unique<BarWindows>(world, setup);
        },
        [&](Tested<StepBar> &subject, InventoryWorld &) {
            Prepare(subject, *windows, setup);
            scenario(subject, *windows);
            LogBar(*subject.get());
            Log("detached " + N(subject.Call<bool>(7, &windows->window, static_cast<void *>(nullptr))));
            Log(Names({subject->mWindow, subject->mHostWindow, subject->mBar.Get(), subject->mButton.Get(), subject->mImage.Get(),
                       subject->mAnimationImage.Get(), subject->mRisingPattern.Get(), subject->mFallingPattern.Get()}));
        });
}

void SetValue(Tested<StepBar> &subject, int32_t value, bool notify, bool animate)
{
    Log("SetValue(" + N(value) + "," + N(notify) + "," + N(animate) + ")");
    subject.CallFace<void>(kBarFace, 8, value, fuzz::DirtyBool(notify, 1), fuzz::DirtyBool(animate, 2));
}
void Tick(Tested<StepBar> &subject, BarWindows &windows, uint32_t passed)
{
    gNow += passed;
    Log("tick " + N(static_cast<int32_t>(gNow)) + " " + N(subject.Call<bool>(24, &windows.window)));
}
void Click(Tested<StepBar> &subject, BarWindows &windows, uint32_t id, uint32_t param1, uint32_t button)
{
    WindowMessage message = Message(id, param1, button);
    Log("click " + X(id) + " " + X(param1) + " " + X(button) + ": " +
        N(subject.Call<bool>(3, &windows.window, &message)));
}

const std::pair<uint32_t, uint32_t> kLooks[] = {{kHorizontal, kFromLeft}, {kHorizontal, kFromRight},
                                                {kVertical, kFromBottom}, {kVertical, kFromTop},
                                                {kHorizontal, kFromTop},  {kVertical, kFromRight},
                                                {2, kFromLeft}};
std::string LookName(const std::pair<uint32_t, uint32_t> &look) { return N(look.first) + "/" + N(look.second); }

Setup LookSetup(const std::pair<uint32_t, uint32_t> &look)
{
    Setup setup;
    setup.orientation = look.first, setup.style = look.second;
    if (look.first != kHorizontal) std::swap(setup.width, setup.height);
    return setup;
}

// ---- the object ------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSWinProcStepFillBar_Object, 0x623f89) // and 0x624033, 0x6240de, 0x62491c, 0x6245b8
{
    BarStands stands;
    CheckInterfaces<StepBar>(ctx, "bar", {StepBar::kIid, cITSWinProcStepFillBar::kIid, cITSWinProcFillBar::kIid});
    const std::function<void(StepBar &, World &)> fill = [](StepBar &bar, World &world) {
        Fill(world, bar.mBar, "bar"), Fill(world, bar.mButton, "button"), Fill(world, bar.mImage, "image");
        Fill(world, bar.mAnimationImage, "animation"), Fill(world, bar.mRisingPattern, "rising");
        Fill(world, bar.mFallingPattern, "falling");
        bar.mWindow = world.Make<Obj>("window").As<cIGZWin>();
        bar.mHostWindow = world.Make<Obj>("host").As<ifaces::cIGZWin>();
    };
    CheckDeleting<StepBar>(ctx, "bar", fill);
    CheckLifetime<StepBar>(ctx, "bar", fill, [](const StepBar &bar) {
        Log("value " + N(bar.mValue) + " " + N(bar.mMin) + " " + N(bar.mMax) + " " + N(bar.mLowerLimit) + " " +
            N(bar.mUpperLimit) + " " + N(bar.mStepCount) + " " + N(static_cast<int32_t>(bar.mAnimationTime)) + " " +
            X(bar.mFlags) + " " + N(bar.mButtonLeft) + " " + N(bar.mButtonTop) + " " + N(static_cast<int32_t>(bar.mOrientation)) +
            " " + N(static_cast<int32_t>(bar.mStyle)) + " " + N(bar.mChanged) + N(bar.mEditable) + N(bar.mPropertiesLoaded) +
            N(bar.mDrawn) + " " + N(bar.mAnimationWatch.mMode) + " " + N(static_cast<int32_t>(bar.mAnimationWatch.mStart)) + " " +
            N(static_cast<int32_t>(bar.mAnimationWatch.mAccumulated)) + " " + N(static_cast<int32_t>(bar.mRefCount)));
        Log(Names({bar.mWindow, bar.mHostWindow, bar.mBar.Get(), bar.mButton.Get(), bar.mImage.Get(), bar.mAnimationImage.Get(),
                   bar.mRisingPattern.Get(), bar.mFallingPattern.Get()}));
    });

    // The factory: the bar's interface, not yet counted, of an object a Release takes away.
    std::vector<std::string> expected;
    for (const bool isOriginal : {true, false}) {
        InventoryWorld world(ctx);
        gLog.clear();
        difftest::AllocationCounter counter;
        auto *const face = isOriginal ? ctx.Original<cITSWinProcStepFillBar *(__cdecl *)()>(0x6245b8)()
                                      : cTSWinProcStepFillBar::Create();
        const auto *const bar = reinterpret_cast<const StepBar *>(reinterpret_cast<const uint8_t *>(face) - kBarFace);
        Log("made, value " + N(bar->mValue) + ", references " + N(static_cast<int32_t>(bar->mRefCount)));
        Log("count " + N(static_cast<int32_t>(CallSlot<uint32_t>(face, 1))));
        CallSlot<uint32_t>(face, 2);
        const int64_t blocks = counter.Blocks();
        Expect(ctx, 0, static_cast<uint32_t>(blocks), "Create: blocks left");
        if (isOriginal) expected = gLog;
        else SameLogs(ctx, "Create", expected, gLog);
    }
}

// ---- the settings ----------------------------------------------------------------------------------------------------

DIFF_TEST(cTSWinProcStepFillBar_Settings, 0x625046) // and 0x625076, 0x62508a, 0x625097, 0x6250ab, 0x6250b8
{
    // The folded slots too: 0x5bde30 (the procedure), 0x625390 and 0x624f5b (SetChanged and SetEditable), 0x6245fe
    // (IsEditable) and the other getters and setters of a field.
    BarStands stands;
    CompareBars(ctx, "settings", "limits", Setup{}, [](Tested<StepBar> &bar, BarWindows &windows) {
        const auto get = [&bar](const char *name, unsigned slot) {
            Log(std::string(name) + " " + N(bar.CallFace<int32_t>(kBarFace, slot)));
        };
        const auto getAll = [&] {
            for (const auto &[name, slot] : {std::pair{"value", 15u}, {"min", 16u}, {"max", 17u}, {"upper", 18u}, {"lower", 19u},
                                             {"time", 20u}, {"step", 26u}, {"flags", 28u}})
                get(name, slot);
            for (unsigned slot : {21u, 22u, 23u}) Log("is " + N(static_cast<int32_t>(slot)) + " " + N(bar.CallFace<bool>(kBarFace, slot)));
            Log(NameOf(bar.CallFace<uint32_t>(kBarFace, 24)) + " " + NameOf(bar.CallFace<uint32_t>(kBarFace, 29)));
            LogBar(*bar.get());
        };
        Log("procedure at " + N(static_cast<int32_t>(bar.CallFace<uint32_t>(kBarFace, 3) - U(bar.get()))));
        getAll();
        for (int32_t value : {-20, 0, 1, 55, 99, 100, 101, 5000}) {
            bar.CallFace<void>(kBarFace, 9, value);
            get("upper", 18);
            bar.CallFace<void>(kBarFace, 10, value);
            get("lower", 19);
            bar.CallFace<void>(kBarFace, 25, value);
            get("step", 26);
        }
        bar.CallFace<void>(kBarFace, 6, -7), bar.CallFace<void>(kBarFace, 7, 33);
        getAll();
        for (bool on : {true, false, true}) {
            bar.CallFace<void>(kBarFace, 11, fuzz::DirtyBool(on, 11)), bar.CallFace<void>(kBarFace, 12, fuzz::DirtyBool(!on, 12));
            getAll();
        }
        for (uint32_t flags : {0u, 7u, 6u, 0x101u}) {
            bar.CallFace<void>(kBarFace, 27, flags);
            get("flags", 28);
        }
        bar.CallFace<void>(kBarFace, 13, &windows.newImage); // does nothing
        for (uint32_t orientation : {0u, 5u}) bar.CallFace<void>(kBarFace, 4, orientation), bar.CallFace<void>(kBarFace, 5, orientation + 1);
        Log(N(static_cast<int32_t>(bar->mOrientation)) + "/" + N(static_cast<int32_t>(bar->mStyle)));
        bar.CallFace<void>(kBarFace, 14, static_cast<void *>(nullptr));
        getAll();
    });
}

// ---- the window ------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSWinProcStepFillBar_Attach, 0x62539d) // and 0x6255b4
{
    BarStands stands;
    const auto nothing = [](Tested<StepBar> &bar, BarWindows &) {
        Log(Names({bar->mWindow, bar->mHostWindow, bar->mBar.Get(), bar->mButton.Get(), bar->mImage.Get(),
                   bar->mAnimationImage.Get(), bar->mRisingPattern.Get(), bar->mFallingPattern.Get()}));
    };
    for (const auto &look : kLooks) CompareBars(ctx, "attach " + LookName(look), "bar.SetFlag(", LookSetup(look), nothing);
    const std::pair<const char *, void (*)(Setup &)> variants[] = {
        {"no bar", [](Setup &s) { s.hasBar = false; }},
        {"no image", [](Setup &s) { s.hasImage = false; }},
        {"no rising pattern", [](Setup &s) { s.hasRising = false; }},
        {"no falling pattern", [](Setup &s) { s.hasFalling = false; }},
        {"no patterns", [](Setup &s) { s.hasRising = s.hasFalling = false; }},
        {"empty rising pattern", [](Setup &s) { s.risingHasImage = false; }},
        {"no button", [](Setup &s) { s.hasButton = false; }},
        {"hidden button", [](Setup &s) { s.flags = 6; }},
    };
    for (const auto &[name, change] : variants) {
        Setup setup;
        change(setup);
        CompareBars(ctx, std::string("attach, ") + name, "attached 1", setup, nothing);
        CompareBars(ctx, std::string("attach twice, ") + name, "attached 1", setup, [&](Tested<StepBar> &bar, BarWindows &windows) {
            windows.bar.image = &windows.newImage;
            Log("again " + N(bar.Call<bool>(6, &windows.window, static_cast<void *>(nullptr))));
            nothing(bar, windows);
        });
    }
    CompareBars(ctx, "attach to nothing", "again 0", Setup{}, [](Tested<StepBar> &bar, BarWindows &) {
        Log("again " + N(bar.Call<bool>(6, static_cast<void *>(nullptr), static_cast<void *>(nullptr))));
        Log(Names({bar->mWindow, bar->mBar.Get()}));
        SetValue(bar, 40, true, true); // a bar without its window
    });
}

DIFF_TEST(cTSWinProcStepFillBar_Image, 0x624f68)
{
    BarStands stands;
    for (const bool hasPatterns : {true, false}) {
        Setup setup;
        setup.hasRising = setup.hasFalling = hasPatterns;
        CompareBars(ctx, "another image, patterns " + N(hasPatterns), "window.SetWidth(73)", setup,
                    [](Tested<StepBar> &bar, BarWindows &windows) {
                        SetValue(bar, 30, false, false);
                        windows.newImage.bounds = {4, 1, 77, 10};
                        Log("set " + N(bar.CallFace<bool>(kBarFace, 30, &windows.newImage)));
                        LogBar(*bar.get());
                        SetValue(bar, 30, true, true); // drawn again, though the same
                        Log("none " + N(bar.CallFace<bool>(kBarFace, 30, static_cast<void *>(nullptr))));
                    });
    }
    Setup falling;
    falling.hasRising = false;
    CompareBars(ctx, "another image, one pattern", "set 1", falling, [](Tested<StepBar> &bar, BarWindows &windows) {
        Log("set " + N(bar.CallFace<bool>(kBarFace, 30, &windows.newImage)));
    });
    Setup setup;
    setup.hasBar = false;
    CompareBars(ctx, "another image without a bar", "set 0", setup, [](Tested<StepBar> &bar, BarWindows &windows) {
        Log("set " + N(bar.CallFace<bool>(kBarFace, 30, &windows.newImage)));
        bar.Call<bool>(7, &windows.window, static_cast<void *>(nullptr));
        Log("set " + N(bar.CallFace<bool>(kBarFace, 30, &windows.newImage)));
    });
}

// ---- the value -------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSWinProcStepFillBar_Value, 0x6250cd) // and 0x624b29, 0x624697, 0x624f45, 0x62460d
{
    BarStands stands;
    for (const auto &look : kLooks) {
        for (uint32_t flags : {1u, 3u}) {
            Setup setup = LookSetup(look);
            setup.flags = flags;
            CompareBars(ctx, "values " + LookName(look) + " flags " + N(static_cast<int32_t>(flags)), "host told 0x3 0x2c43a897", setup,
                        [](Tested<StepBar> &bar, BarWindows &) {
                            for (int32_t value : {0, 1, 9, 10, 37, 50, 99, 100, 101, -1, -50, 100, 60})
                                SetValue(bar, value, true, false);
                            SetValue(bar, 20, false, false);
                            SetValue(bar, 200, false, false);
                            SetValue(bar, -200, false, false);
                            bar.CallFace<void>(kBarFace, 9, 70), bar.CallFace<void>(kBarFace, 10, 30);
                            for (int32_t value : {29, 30, 31, 69, 70, 71, 50}) SetValue(bar, value, true, false);
                        });
        }
    }
    struct Range {
        int32_t min, max, steps;
        bool hasButton;
    };
    for (const Range &range : {Range{-100, 100, 20, true}, {5, 33, 3, true}, {0, 7, 7, true}, {-3, 50, 100, false},
                               {0, 0, 1, false}, {4, 4, 1, false}, {0, 1000000, 1, true}}) {
        for (const auto &look : kLooks) {
            Setup setup = LookSetup(look);
            setup.min = range.min, setup.max = range.max, setup.steps = range.steps, setup.hasButton = range.hasButton;
            CompareBars(ctx, "range " + N(range.min) + ".." + N(range.max) + " " + LookName(look), "value ", setup,
                        [&range](Tested<StepBar> &bar, BarWindows &) {
                            for (int32_t value = range.min - 2; value <= range.max + 2; value += 1 + (range.max - range.min) / 13)
                                SetValue(bar, value, true, false);
                        });
        }
    }
    // Who is there to be told, and what there is to show.
    const std::pair<const char *, void (*)(Setup &)> variants[] = {
        {"no bar", [](Setup &s) { s.hasBar = false; }},
        {"no button", [](Setup &s) { s.hasButton = false; }},
        {"no host", [](Setup &s) { s.hasHost = false; }},
        {"no arrows", [](Setup &s) { s.hasArrows = false; }},
        {"no properties", [](Setup &s) { s.hasProperties = false; }},
        {"no duration", [](Setup &s) { s.duration = ""; }},
        {"no glide", [](Setup &s) { s.duration = "0"; }},
        {"no image", [](Setup &s) { s.hasImage = false; }},
    };
    for (const auto &[name, change] : variants) {
        Setup setup;
        change(setup);
        CompareBars(ctx, std::string("values, ") + name, "SetValue", setup, [](Tested<StepBar> &bar, BarWindows &windows) {
            for (int32_t value : {20, 50, 50, 130}) SetValue(bar, value, true, true);
            Tick(bar, windows, 100);
            SetValue(bar, 10, true, false);
        });
    }
}

// ---- the glide -------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSWinProcStepFillBar_Glide, 0x6257b2) // and 0x62496b, 0x624605
{
    BarStands stands;
    const std::pair<const char *, void (*)(Setup &)> variants[] = {
        {"both patterns", [](Setup &) {}},
        {"rising only", [](Setup &s) { s.hasFalling = false; }},
        {"falling only", [](Setup &s) { s.hasRising = false; }},
        {"no patterns", [](Setup &s) { s.hasRising = s.hasFalling = false; }},
        {"no lock", [](Setup &s) { s.locks = false; }},
        {"no button", [](Setup &s) { s.hasButton = false; }},
    };
    for (const auto &look : kLooks) {
        for (const auto &[name, change] : variants) {
            Setup setup = LookSetup(look);
            change(setup);
            CompareBars(ctx, "glide " + LookName(look) + ", " + name, "watch.Restart", setup,
                        [](Tested<StepBar> &bar, BarWindows &windows) {
                            Tick(bar, windows, 5); // nothing to do yet
                            SetValue(bar, 20, true, true); // the first is shown at once
                            SetValue(bar, 80, true, true);
                            for (uint32_t passed : {0u, 1u, 40u, 33u, 90u}) Tick(bar, windows, passed);
                            SetValue(bar, 40, false, true); // turns round on its way
                            for (uint32_t passed : {35u, 34u, 60u, 170u, 1u}) Tick(bar, windows, passed);
                            Log("gliding " + N(bar.CallFace<bool>(kBarFace, 21)));
                            Tick(bar, windows, 1); // past the end
                            Log("gliding " + N(bar.CallFace<bool>(kBarFace, 21)));
                            Tick(bar, windows, 1);
                            SetValue(bar, 90, true, true);
                            Tick(bar, windows, 50);
                            SetValue(bar, 90, true, true); // where it goes already
                            SetValue(bar, 10, true, false); // at once, on its way
                            Tick(bar, windows, 50);
                            bar.CallFace<void>(kBarFace, 10, 50); // the value is out of the limits when it starts
                            SetValue(bar, 70, true, true);
                            Tick(bar, windows, 100);
                            Tick(bar, windows, 400);
                            bar.CallFace<void>(kBarFace, 10, 0), bar.CallFace<void>(kBarFace, 9, 30);
                            SetValue(bar, 0, true, true);
                            Tick(bar, windows, 300);
                        });
        }
    }
}

// ---- the mouse -------------------------------------------------------------------------------------------------------

void Mouse(Tested<StepBar> &bar, Win &window, unsigned slot, int32_t x, int32_t y)
{
    Log("mouse " + N(static_cast<int32_t>(slot)) + " at " + N(x) + "," + N(y) + ": " + N(bar.Call<bool>(slot, &window, x, y, 0x5a5au)));
}

DIFF_TEST(cTSWinProcStepFillBar_Mouse, 0x6255fd) // and 0x62570b, 0x62576f, 0x625685, 0x6256e8, 0x624100
{
    BarStands stands;
    for (const auto &look : kLooks) {
        for (uint32_t flags : {1u, 7u}) {
            Setup setup = LookSetup(look);
            setup.flags = flags;
            CompareBars(ctx, "mouse " + LookName(look) + " flags " + N(static_cast<int32_t>(flags)), "host told 0x3 0x8d26253c", setup,
                        [](Tested<StepBar> &bar, BarWindows &windows) {
                            SetValue(bar, 30, false, false);
                            bar.CallFace<void>(kBarFace, 9, 90), bar.CallFace<void>(kBarFace, 10, 20);
                            for (int32_t at : {-5, 3, 5, 6, 17, 40, 77, 124, 125, 126, 300}) {
                                Mouse(bar, windows.window, 19, at, at);
                                Mouse(bar, windows.other, 17, at, at);
                                Mouse(bar, windows.other, 17, at, at); // on the value it has
                                Mouse(bar, windows.window, 19, at + 20, at + 20);
                                Mouse(bar, windows.window, 20, at, at);
                                windows.cursorX = at, windows.cursorY = at + 1;
                                Log("enter " + N(bar.Call<bool>(22, &windows.window, 3)));
                                Log("exit " + N(bar.Call<bool>(23, &windows.window, 3)));
                            }
                            Log("enter another " + N(bar.Call<bool>(22, &windows.other, 3)));
                            Log("exit another " + N(bar.Call<bool>(23, &windows.other, 3)));
                            bar.CallFace<void>(kBarFace, 12, 0xffffff00u); // not editable
                            Mouse(bar, windows.window, 17, 50, 50);
                            windows.mouseManager = nullptr;
                            Log("enter " + N(bar.Call<bool>(22, &windows.window, 3)));
                        });
        }
    }
    Setup whole;
    whole.flags = 7, whole.steps = 100; // as many steps as units: a click never lowers
    CompareBars(ctx, "mouse, a step a unit", "SetCapture", whole, [](Tested<StepBar> &bar, BarWindows &windows) {
        for (int32_t at : {50, 50, 80, 80}) Mouse(bar, windows.window, 17, at, 5);
    });
    const std::pair<const char *, void (*)(Setup &)> variants[] = {
        {"no bar", [](Setup &s) { s.hasBar = false; }},
        {"no button", [](Setup &s) { s.hasButton = false; }},
        {"no host", [](Setup &s) { s.hasHost = false; }},
    };
    for (const auto &[name, change] : variants) {
        Setup setup;
        change(setup);
        CompareBars(ctx, std::string("mouse, ") + name, "mouse 17", setup, [](Tested<StepBar> &bar, BarWindows &windows) {
            Mouse(bar, windows.window, 19, 60, 6);
            Mouse(bar, windows.window, 17, 60, 6);
            windows.capture = &windows.window;
            Mouse(bar, windows.window, 19, 80, 6);
            Mouse(bar, windows.window, 20, 80, 6);
            Log("enter " + N(bar.Call<bool>(22, &windows.window, 3)));
            Log("exit " + N(bar.Call<bool>(23, &windows.window, 3)));
        });
    }
}

DIFF_TEST(cTSWinProcStepFillBar_Arrows, 0x624391)
{
    BarStands stands;
    for (const auto &look : kLooks) {
        CompareBars(ctx, "arrows " + LookName(look), "click", LookSetup(look), [](Tested<StepBar> &bar, BarWindows &windows) {
            SetValue(bar, 50, false, false);
            for (uint32_t button : {2u, 2u, 2u, 1u, 0u, 3u, 6u, 0xffffffffu, 1u, 1u, 1u, 1u, 1u}) Click(bar, windows, 3, kButtonClicked, button);
            Click(bar, windows, 3, kButtonClicked + 1, 2);
            Click(bar, windows, 4, kButtonClicked, 2);
        });
    }
    Setup setup;
    setup.hasBar = false;
    CompareBars(ctx, "arrows without a bar", "click", setup, [](Tested<StepBar> &bar, BarWindows &windows) {
        SetValue(bar, 50, false, false);
        for (uint32_t button : {2u, 1u}) Click(bar, windows, 3, kButtonClicked, button);
    });
}

// ---- whatever may happen to a bar ------------------------------------------------------------------------------------

DIFF_TEST(cTSWinProcStepFillBar_Random, 0x6250cd) // and the rest of the bar
{
    BarStands stands;
    uint64_t glides = 0, drags = 0, lowered = 0;
    for (uint32_t seed : fuzz::Seeds(400)) {
        std::mt19937 rng(seed);
        const auto pick = [&rng](int32_t from, int32_t to) {
            return from + static_cast<int32_t>(rng() % static_cast<uint32_t>(to - from + 1));
        };
        Setup setup = LookSetup(kLooks[pick(0, 3)]);
        setup.width = pick(4, 300), setup.height = pick(4, 300), setup.left = pick(-20, 40), setup.top = pick(-20, 40);
        setup.min = pick(0, 2) ? 0 : pick(-200, 40);
        setup.max = std::max<int32_t>(setup.min + 1, 1) + pick(0, 1000);
        setup.steps = pick(1, std::min<int32_t>(setup.max, 60));
        setup.flags = static_cast<uint32_t>(pick(0, 7));
        setup.hasRising = pick(0, 4) != 0, setup.hasFalling = pick(0, 2) != 0, setup.hasButton = pick(0, 5) != 0;
        setup.duration = N(pick(1, 900));
        const uint32_t steps = rng();
        CompareBars(ctx, "random " + N(static_cast<int32_t>(seed)), "SetValue", setup, [&](Tested<StepBar> &bar, BarWindows &windows) {
            std::mt19937 moves(steps);
            const auto draw = [&moves](int32_t from, int32_t to) {
                return from + static_cast<int32_t>(moves() % static_cast<uint32_t>(to - from + 1));
            };
            SetValue(bar, draw(setup.min, setup.max), false, false);
            for (int i = 0; i < 40; ++i) {
                const int32_t x = draw(-30, 350), y = draw(-30, 350);
                const int32_t before = bar->mValue;
                switch (draw(0, 11)) {
                case 0: case 1: SetValue(bar, draw(setup.min - 20, setup.max + 20), draw(0, 1), true); break;
                case 2: SetValue(bar, draw(setup.min - 20, setup.max + 20), draw(0, 1), false); break;
                case 3: case 4: case 5: Tick(bar, windows, static_cast<uint32_t>(draw(0, 120))); break;
                case 6: Mouse(bar, windows.window, 17, x, y); lowered += bar->mValue < before; break;
                case 7: Mouse(bar, windows.window, 19, x, y); drags += windows.capture && bar->mValue != before; break;
                case 8: Mouse(bar, windows.window, 20, x, y); break;
                case 9: Click(bar, windows, 3, kButtonClicked, static_cast<uint32_t>(draw(0, 3))); break;
                case 10: bar.CallFace<void>(kBarFace, 9, draw(setup.min, setup.max)); break;
                case 11: bar.CallFace<void>(kBarFace, 10, draw(setup.min, bar->mUpperLimit)); break;
                }
                glides += bar.CallFace<bool>(kBarFace, 21);
                LogBar(*bar.get());
            }
        });
    }
    fuzz::RequireOccurred(ctx, "a bar glided", glides, 100);
    fuzz::RequireOccurred(ctx, "a bar was dragged", drags, 100);
    fuzz::RequireOccurred(ctx, "a click lowered a bar", lowered, 100);
}

DIFF_TEST(ScaleBetweenRanges_Values, 0x624359)
{
    const auto original = ctx.Original<float(__cdecl *)(float, float, float, float, float)>(0x624359);
    const auto compare = [&](float value, float fromMin, float fromMax, float toMin, float toMax) {
        const float a = original(value, fromMin, fromMax, toMin, toMax);
        const float b = ScaleBetweenRanges(value, fromMin, fromMax, toMin, toMax);
        ++ctx.cases;
        if (std::memcmp(&a, &b, sizeof a) != 0)
            ctx.Fail("%g from %g..%g to %g..%g: original %g, ours %g", value, fromMin, fromMax, toMin, toMax, a, b);
    };
    compare(3, 0, 10, 0, 100);
    compare(3, 4, 4, 0, 100); // an empty range: an infinity
    for (uint32_t seed : fuzz::Seeds(20000)) {
        std::mt19937 rng(seed);
        std::uniform_real_distribution<float> any(-1000.0f, 1000.0f);
        const float fromMin = any(rng), toMin = any(rng);
        compare(any(rng), fromMin, any(rng), toMin, any(rng));
        compare(static_cast<float>(rng() % 101), 0.0f, 100.0f, 0.0f, static_cast<float>(rng() % 400));
    }
}

} // namespace
