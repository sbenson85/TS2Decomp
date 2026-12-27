// Differential tests for cTSWinProcGradientFillBar (0xc0 bytes, vtable 0xde2570, +8 0xde25d8, +12 0xde2644), the bar whose
// colour changes with its value.
//
// The world is tests/ui_hud_widgets_fx.h's with a bar's windows in it (BarWindows). The logs hold the calls with an effect,
// everything drawn and every message to the host window, not how often or in which order a getter is asked.
//
// Narrowings:
//   - 0x625889 leaves the style, the pattern's pace and the glide's start unset (+0x6c, +0x84, +0x8c; its last store is at
//     0x62593b); they are not compared before something sets them.
//   - 0x626d74 asks the more button for its style unchecked while the hold watch runs, and the less button after it
//     (0x626daa, 0x626dbb): only a button starts that watch, and the scripts have both or none, so no button is held here
//     when one is missing.
//   - 0x626568: a step with no image to take the length from divides by 0 (in the scaling called at 0x626619) and rounds
//     the infinity by arithmetic on its bits (0x626647, 0x62666a). The value the host is told is out of the limits is not
//     compared there (the messages themselves are).
//   - 0x6262f8: a range that is empty (the minimum is the maximum) divides by 0 in the same way (0x624359); no script has one.
//   - 0x625bf1 divides by the pattern's height or width (0x625c3b, 0x625cf1): a pattern without a pixel is not used.
#include "ui_hud_widgets_fx.h"
#include "ui_inventory_routes.h"
#include "vt_pairs.h"

#include "ui/cTSWinProcGradientFillBar.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace invfx {

using GradientBar = cTSWinProcGradientFillBar;

template <> const Facts &FactsFor<GradientBar>()
{
    static const Facts facts{GradientBar::kSize, 0x625889, 0x625957, false, nullptr,
                             {{0, GradientBar::kOriginalVTable, 25},
                              {8, GradientBar::kOriginalBarVTable, 26},
                              {12, GradientBar::kOriginalFilterVTable, 4}}};
    return facts;
}

} // namespace invfx

using namespace invfx;
using namespace hudfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcGradientFillBar+0", GradientBar::kOriginalVTable, &GradientBar::OwnVTable},
    {"cTSWinProcGradientFillBar+8", GradientBar::kOriginalBarVTable, &GradientBar::OwnBarVTable},
    {"cTSWinProcGradientFillBar+12", GradientBar::kOriginalFilterVTable, &GradientBar::OwnFilterVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kBarFace = 8, kFilterFace = 12;
constexpr uint32_t kButtonClicked = 0x287259f6;
constexpr uint32_t kVertical = 0, kHorizontal = 1;
constexpr uint32_t kPressed = cIGZWinBtn::kStylePressed;

struct BarStands : InventoryStands {
    HudStands hud;
};

// ---- the bar's windows -----------------------------------------------------------------------------------------------

const void *gBar = nullptr; // the tested bar, for the messages and hooks that carry one of its faces
bool gLengthless = false;   // the value of an out-of-limits message is not compared
std::string FaceOfBar(uint32_t object)
{
    const uint32_t offset = object - U(gBar);
    return offset < GradientBar::kSize ? "the bar +" + N(static_cast<int32_t>(offset)) : X(object);
}

struct Setup {
    uint32_t orientation = kHorizontal;
    int32_t min = 0, max = 100;
    int32_t width = 12, height = 5, left = 5, top = 3;
    int32_t gradientWidth = 6, gradientHeight = 20;
    int32_t patternWidth = 4, patternHeight = 7;
    bool hasBar = true, hasShape = true, hasGradient = true, hasGradientImage = true, hasPattern = true,
         hasPatternImage = true, hasMore = true, hasLess = true, hasHost = true, hasProperties = true;
    std::string duration = "300", fillType; // properties, "" for none
    bool locks = true;
};

struct BarWindows {
    Win window{"window", 0x40}, host{"host", 0x41}, properties{"properties", 6};
    Win other{"other", 0x42}; // the window under the mouse, which the bar's coordinates are not those of
    Bitmap bar{"bar", 3}, gradientWindow{"gradientWindow", 4}, patternWindow{"patternWindow", 5};
    StyledButton less{"less", 1}, more{"more", 2};
    PictureBuffer shape, gradient, pattern, newPattern{"newPattern", 3, 2};
    Obj *capture = nullptr;
    int outOfLimits = 0;

    BarWindows(InventoryWorld &world, const Setup &setup)
        : shape("shape", static_cast<uint32_t>(setup.width), static_cast<uint32_t>(setup.height)),
          gradient("gradient", static_cast<uint32_t>(setup.gradientWidth), static_cast<uint32_t>(setup.gradientHeight)),
          pattern("pattern", static_cast<uint32_t>(setup.patternWidth), static_cast<uint32_t>(setup.patternHeight))
    {
        for (Win *each : {&window, &host, &properties, &other}) world.AddWindow(*each);
        for (Control *each : std::initializer_list<Control *>{&bar, &gradientWindow, &patternWindow, &less, &more})
            world.AddControl(*each);
        for (const Obj *each : {&shape, &gradient, &pattern, &newPattern}) world.watched.push_back(each);

        if (setup.hasBar) window.children.push_back(&bar);
        if (setup.hasGradient) window.children.push_back(&gradientWindow);
        if (setup.hasPattern) window.children.push_back(&patternWindow);
        if (setup.hasLess) window.children.push_back(&less);
        if (setup.hasMore) window.children.push_back(&more);
        if (setup.hasProperties) window.children.push_back(&properties);
        if (setup.hasShape) bar.image = &shape;
        if (setup.hasGradientImage) gradientWindow.image = &gradient;
        if (setup.hasPatternImage) patternWindow.image = &pattern;
        gCopyLocks = setup.locks;
        gCopies = 0;

        bar.window.left = setup.left, bar.window.top = setup.top;
        bar.window.width = setup.width, bar.window.height = setup.height;
        world.properties.clear();
        if (!setup.duration.empty()) world.properties["kAnimationDuration"] = setup.duration;
        if (!setup.fillType.empty()) world.properties["kFillType"] = setup.fillType;

        for (StyledButton *each : {&less, &more}) {
            each->window.On<129, 1>([each](const uint32_t *a) {
                return Log(each->name + ".AddMessageHook(" + FaceOfBar(a[0]) + ")"), true;
            });
            each->window.On<130, 1>([each](const uint32_t *a) {
                return Log(each->name + ".RemoveMessageHook(" + FaceOfBar(a[0]) + ")"), true;
            });
        }
        host.On<3, 1>([this](const uint32_t *a) {
            const auto *const message = reinterpret_cast<const WindowMessage *>(a[0]);
            const bool isOutOfLimits = static_cast<uint32_t>(message->param1) == cITSWinProcFillBar::kValueOutOfLimits;
            outOfLimits += isOutOfLimits;
            Log("host told " + X(message->id) + " " + X(static_cast<uint32_t>(message->param1)) + " " +
                FaceOfBar(static_cast<uint32_t>(message->param2)) + " " +
                (isOutOfLimits && gLengthless ? "beyond" : N(static_cast<int32_t>(message->param3))));
            return true;
        });
        for (Win *each : {&window, &other}) {
            each->On<76, 3>([this, each](const uint32_t *a) {
                Log(each->name + ".ConvertPointTo(" + NameOf(a[0]) + ")");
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
        // A message no handler takes ends at the window.
        window.On<3, 1>([](const uint32_t *) { return Log("window.DoMessage"), false; });
    }
};

void LogBar(const GradientBar &bar)
{
    Log("value " + N(bar.mValue) + " of " + N(bar.mMin) + ".." + N(bar.mMax) + " limits " + N(bar.mLowerLimit) + ".." +
        N(bar.mUpperLimit) + " from " + N(bar.mAnimationStart) + " in " + N(static_cast<int32_t>(bar.mAnimationTime)) +
        " pace " + N(static_cast<int32_t>(bar.mPatternPixelTime)) + " looks " + N(static_cast<int32_t>(bar.mOrientation)) + "/" +
        N(static_cast<int32_t>(bar.mStyle)) + " watches " + N(static_cast<int32_t>(bar.mHoldWatch.mStart)) + "," +
        N(static_cast<int32_t>(bar.mAnimationWatch.mStart)) + (bar.mChanged ? " changed" : "") +
        (bar.mEditable ? " editable" : "") + (bar.mPropertiesLoaded ? " loaded" : "") + (bar.mDrawn ? " drawn" : "") +
        (bar.mRangeChanged ? " range changed" : ""));
}
void LogParts(const GradientBar &bar)
{
    Log(Names({bar.mWindow, bar.mHostWindow, bar.mBar.Get(), bar.mImage.Get(), bar.mAnimationImage.Get(), bar.mGradient.Get(),
               bar.mShape.Get(), bar.mPattern.Get(), bar.mMoreButton.Get(), bar.mLessButton.Get()}) +
        " and " + Count(bar.mProperties.mProperties.size()) + " properties");
}

// The bar as a panel makes it: set up, then attached.
void Prepare(Tested<GradientBar> &subject, BarWindows &windows, const Setup &setup)
{
    gBar = subject.get();
    subject.CallFace<void>(kBarFace, 4, setup.orientation);
    subject.CallFace<void>(kBarFace, 5, 2u);
    subject.CallFace<void>(kBarFace, 6, setup.min);
    subject.CallFace<void>(kBarFace, 7, setup.max);
    if (setup.hasHost) subject.CallFace<void>(kBarFace, 14, &windows.host);
    // The constructors leave these to the attach and to the first glide.
    subject->mAnimationStart = 0;
    subject->mPatternPixelTime = 0;
    Log("attached " + N(subject.Call<bool>(6, &windows.window, static_cast<void *>(nullptr))));
    LogBar(*subject.get());
    LogParts(*subject.get());
}

using BarScenario = std::function<void(Tested<GradientBar> &, BarWindows &)>;

void CompareBars(difftest::Context &ctx, const std::string &what, const std::string &expected, const Setup &setup,
                 const BarScenario &scenario)
{
    std::unique_ptr<BarWindows> windows;
    CompareRoutes<GradientBar>(
        ctx, what, expected,
        [&](InventoryWorld &world) {
            difftest::NotCounted quiet;
            gNow = 1000;
            windows = std::make_unique<BarWindows>(world, setup);
        },
        [&](Tested<GradientBar> &subject, InventoryWorld &) {
            Prepare(subject, *windows, setup);
            scenario(subject, *windows);
            LogBar(*subject.get());
            LogParts(*subject.get());
            Log("detached " + N(subject.Call<bool>(7, &windows->window, static_cast<void *>(nullptr))));
            LogParts(*subject.get());
        });
}

void SetValue(Tested<GradientBar> &subject, int32_t value, bool notify, bool animate)
{
    Log("SetValue(" + N(value) + "," + N(notify) + "," + N(animate) + ")");
    subject.CallFace<void>(kBarFace, 8, value, fuzz::DirtyBool(notify, 1), fuzz::DirtyBool(animate, 2));
}
void Tick(Tested<GradientBar> &subject, BarWindows &windows, uint32_t passed)
{
    gNow += passed;
    Log("tick " + N(static_cast<int32_t>(gNow)) + " " + N(subject.Call<bool>(24, &windows.window)));
}
void Click(Tested<GradientBar> &subject, BarWindows &windows, uint32_t id, uint32_t param1, uint32_t button)
{
    WindowMessage message = Message(id, param1, button);
    Log("click " + X(id) + " " + X(param1) + " " + X(button) + ": " + N(subject.Call<bool>(3, &windows.window, &message)));
}
void Filter(Tested<GradientBar> &subject, StyledButton &button, uint32_t id)
{
    WindowMessage message = Message(id);
    if (id == WindowMessage::kMouseDown) button.styles = kPressed;
    if (id == WindowMessage::kMouseUp) button.styles = 0;
    Log("filtered " + X(id) + " " + N(subject.CallFace<bool>(kFilterFace, 3, &button.window, &message)) + " hold watch " +
        N(static_cast<int32_t>(subject->mHoldWatch.mStart)));
}
void Mouse(Tested<GradientBar> &bar, Win &window, unsigned slot, int32_t x, int32_t y)
{
    Log("mouse " + N(static_cast<int32_t>(slot)) + " at " + N(x) + "," + N(y) + ": " +
        N(bar.Call<bool>(slot, &window, x, y, 0x5a5au)));
}

Setup LookSetup(uint32_t orientation)
{
    Setup setup;
    setup.orientation = orientation;
    if (orientation != kHorizontal) {
        std::swap(setup.width, setup.height);
        std::swap(setup.gradientWidth, setup.gradientHeight);
        std::swap(setup.patternWidth, setup.patternHeight);
    }
    return setup;
}
constexpr uint32_t kLooks[] = {kHorizontal, kVertical, 2};

using Change = std::pair<const char *, void (*)(Setup &)>;
const Change kChanges[] = {
    {"as it is", [](Setup &) {}},
    {"no bar", [](Setup &s) { s.hasBar = false; }},
    {"no shape", [](Setup &s) { s.hasShape = false; }},
    {"no gradient", [](Setup &s) { s.hasGradient = false; }},
    {"no gradient image", [](Setup &s) { s.hasGradientImage = false; }},
    {"no pattern", [](Setup &s) { s.hasPattern = false; }},
    {"no pattern image", [](Setup &s) { s.hasPatternImage = false; }},
    {"no buttons", [](Setup &s) { s.hasMore = s.hasLess = false; }},
    {"no more button", [](Setup &s) { s.hasMore = false; }},
    {"no less button", [](Setup &s) { s.hasLess = false; }},
    {"no host", [](Setup &s) { s.hasHost = false; }},
    {"no properties", [](Setup &s) { s.hasProperties = false; }},
    {"no duration", [](Setup &s) { s.duration = ""; }},
    {"no glide", [](Setup &s) { s.duration = "0"; }},
    {"no lock", [](Setup &s) { s.locks = false; }},
};

// ---- the object ------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSWinProcGradientFillBar_Object, 0x625889) // and 0x625957, 0x625a3b, 0x625b9a, 0x625aeb
{
    BarStands stands;
    CheckInterfaces<GradientBar>(ctx, "bar", {GradientBar::kIid, cITSWinProcFillBar::kIid});
    const std::function<void(GradientBar &, World &)> fill = [](GradientBar &bar, World &world) {
        Fill(world, bar.mBar, "bar"), Fill(world, bar.mImage, "image"), Fill(world, bar.mAnimationImage, "animation");
        Fill(world, bar.mGradient, "gradient"), Fill(world, bar.mShape, "shape"), Fill(world, bar.mPattern, "pattern");
        Fill(world, bar.mMoreButton, "more"), Fill(world, bar.mLessButton, "less");
        bar.mWindow = world.Make<Obj>("window").As<cIGZWin>();
        bar.mHostWindow = world.Make<Obj>("host").As<ifaces::cIGZWin>();
    };
    CheckDeleting<GradientBar>(ctx, "bar", fill);
    CheckLifetime<GradientBar>(ctx, "bar", fill, [](const GradientBar &bar) {
        Log("value " + N(bar.mValue) + " " + N(bar.mMin) + " " + N(bar.mMax) + " " + N(bar.mLowerLimit) + " " +
            N(bar.mUpperLimit) + " " + N(static_cast<int32_t>(bar.mAnimationTime)) + " " +
            N(static_cast<int32_t>(bar.mOrientation)) + " " + N(bar.mChanged) + N(bar.mEditable) + N(bar.mPropertiesLoaded) +
            N(bar.mDrawn) + N(bar.mRangeChanged) + " " + N(static_cast<int32_t>(bar.mRefCount)));
        for (const cRZStopwatch *watch : {&bar.mHoldWatch, &bar.mAnimationWatch})
            Log("watch " + N(watch->mMode) + " " + N(static_cast<int32_t>(watch->mStart)) + " " +
                N(static_cast<int32_t>(watch->mAccumulated)));
        LogParts(bar);
    });

    // The factory: the bar's interface, not yet counted, of an object a Release takes away.
    std::vector<std::string> expected;
    for (const bool isOriginal : {true, false}) {
        InventoryWorld world(ctx);
        gLog.clear();
        difftest::AllocationCounter counter;
        auto *const face =
            isOriginal ? ctx.Original<cITSWinProcGradientFillBar *(__cdecl *)()>(0x625aeb)() : GradientBar::Create();
        const auto *const bar = reinterpret_cast<const GradientBar *>(reinterpret_cast<const uint8_t *>(face) - kBarFace);
        Log("made, up to " + N(bar->mMax) + ", references " + N(static_cast<int32_t>(bar->mRefCount)));
        Log("count " + N(static_cast<int32_t>(CallSlot<uint32_t>(face, 1))));
        CallSlot<uint32_t>(face, 2);
        const int64_t blocks = counter.Blocks();
        Expect(ctx, 0, static_cast<uint32_t>(blocks), "Create: blocks left");
        if (isOriginal) expected = gLog;
        else SameLogs(ctx, "Create", expected, gLog);
    }
}

// ---- the settings ----------------------------------------------------------------------------------------------------

DIFF_TEST(cTSWinProcGradientFillBar_Settings, 0x6262df) // and 0x6262b2, 0x62629e, 0x6262cb, 0x62628c, 0x625a5d, 0x625b31
{
    // The folded slots too: 0x5bde30 (the procedure), 0x625390 and 0x624f5b (SetChanged and SetEditable), 0x6245fe
    // (IsEditable) and the other getters and setters of a field.
    BarStands stands;
    CompareBars(ctx, "settings", "limits", Setup{}, [](Tested<GradientBar> &bar, BarWindows &windows) {
        const auto get = [&bar](const char *name, unsigned slot) {
            Log(std::string(name) + " " + N(bar.CallFace<int32_t>(kBarFace, slot)));
        };
        const auto getAll = [&] {
            for (const auto &[name, slot] : {std::pair{"value", 15u}, {"min", 16u}, {"max", 17u}, {"upper", 18u}, {"lower", 19u},
                                             {"time", 20u}})
                get(name, slot);
            for (unsigned slot : {21u, 22u, 23u})
                Log("is " + N(static_cast<int32_t>(slot)) + " " + N(bar.CallFace<bool>(kBarFace, slot)));
            Log(NameOf(bar.CallFace<uint32_t>(kBarFace, 24)));
            LogBar(*bar.get());
        };
        Log("procedure at " + N(static_cast<int32_t>(bar.CallFace<uint32_t>(kBarFace, 3) - U(bar.get()))));
        getAll();
        for (int32_t value : {-20, 0, 1, 55, 99, 100, 101, 5000}) {
            bar.CallFace<void>(kBarFace, 9, value);
            get("upper", 18);
            bar.CallFace<void>(kBarFace, 10, value);
            get("lower", 19);
        }
        bar.CallFace<void>(kBarFace, 9, 60), bar.CallFace<void>(kBarFace, 10, 20);
        SetValue(bar, 50, false, false); // the range is no longer new
        for (const auto &[slot, value] : {std::pair{6u, 0}, {7u, 100}, {6u, -7}, {7u, 100}, {7u, 33}}) {
            bar.CallFace<void>(kBarFace, slot, value);
            getAll();
            SetValue(bar, 25, false, false);
            getAll();
        }
        for (bool on : {true, false, true}) {
            bar.CallFace<void>(kBarFace, 11, fuzz::DirtyBool(on, 11)), bar.CallFace<void>(kBarFace, 12, fuzz::DirtyBool(!on, 12));
            getAll();
        }
        for (uint32_t orientation : {0u, 5u}) {
            bar.CallFace<void>(kBarFace, 4, orientation), bar.CallFace<void>(kBarFace, 5, orientation + 1);
            LogBar(*bar.get());
        }
        bar.CallFace<void>(kBarFace, 14, static_cast<void *>(nullptr));
        LogParts(*bar.get());
        bar.CallFace<void>(kBarFace, 14, &windows.other);
        LogParts(*bar.get());
    });
    // Another pattern, and an image to run it on for a bar whose script has none.
    for (const auto &[name, change] : kChanges) {
        Setup setup;
        change(setup);
        CompareBars(ctx, std::string("another pattern, ") + name, "newPattern", setup,
                    [](Tested<GradientBar> &bar, BarWindows &windows) {
                        SetValue(bar, 20, false, false);
                        bar.CallFace<void>(kBarFace, 13, static_cast<void *>(nullptr));
                        LogParts(*bar.get());
                        bar.CallFace<void>(kBarFace, 13, &windows.newPattern);
                        LogParts(*bar.get());
                        for (int i = 0; i < 2; ++i) bar.CallFace<void>(kBarFace, 25), LogParts(*bar.get());
                        SetValue(bar, 70, false, true);
                        Tick(bar, windows, 40);
                    });
    }
}

// ---- the window ------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSWinProcGradientFillBar_Attach, 0x626698) // and 0x626988, 0x625b39
{
    BarStands stands;
    for (uint32_t look : kLooks) {
        for (const auto &[name, change] : kChanges) {
            Setup setup = LookSetup(look);
            change(setup);
            CompareBars(ctx, std::string("attach twice, ") + name, "attached 1", setup,
                        [&](Tested<GradientBar> &bar, BarWindows &windows) {
                            Log("again " + N(bar.Call<bool>(6, &windows.window, static_cast<void *>(nullptr))));
                            LogBar(*bar.get());
                            LogParts(*bar.get());
                        });
        }
        for (const char *fillType : {"vertical", "horizontal", "Vertical", "HORIZONTAL", "vertical ", "other"}) {
            for (const char *duration : {"", "42"}) {
                Setup setup = LookSetup(look);
                setup.fillType = fillType, setup.duration = duration;
                CompareBars(ctx, std::string("fill type ") + fillType, "looks", setup, [](Tested<GradientBar> &, BarWindows &) {});
            }
        }
    }
    // Attached anew with a button held and the value on its way: both watches start over.
    for (uint32_t look : kLooks) {
        for (const bool detaches : {true, false}) {
            CompareBars(ctx, "attach while busy, detached " + N(detaches), "watch.SetMode(4)", LookSetup(look),
                        [&](Tested<GradientBar> &bar, BarWindows &windows) {
                            SetValue(bar, 20, true, true);
                            SetValue(bar, 80, true, true);
                            Filter(bar, windows.more, WindowMessage::kMouseDown);
                            Tick(bar, windows, 40);
                            if (detaches) Log("detached " + N(bar.Call<bool>(7, &windows.window, static_cast<void *>(nullptr))));
                            LogBar(*bar.get());
                            Log("again " + N(bar.Call<bool>(6, &windows.window, static_cast<void *>(nullptr))));
                            LogBar(*bar.get());
                            Tick(bar, windows, 400);
                            SetValue(bar, 40, true, true);
                            Tick(bar, windows, 30);
                        });
        }
    }
    CompareBars(ctx, "attach to nothing", "again 0", Setup{}, [](Tested<GradientBar> &bar, BarWindows &) {
        Log("again " + N(bar.Call<bool>(6, static_cast<void *>(nullptr), static_cast<void *>(nullptr))));
        LogParts(*bar.get());
        SetValue(bar, 40, true, false); // a bar without its window
    });
}

// ---- the value -------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSWinProcGradientFillBar_Value, 0x6262f8) // and 0x625dae
{
    BarStands stands;
    for (uint32_t look : kLooks) {
        for (const auto &[name, change] : kChanges) {
            Setup setup = LookSetup(look);
            change(setup);
            CompareBars(ctx, std::string("values, ") + name, "SetValue", setup, [](Tested<GradientBar> &bar, BarWindows &windows) {
                for (int32_t value : {0, 0, 1, 9, 10, 37, 50, 99, 100, 101, -1, -50, 100, 60}) SetValue(bar, value, true, false);
                SetValue(bar, 20, false, false);
                SetValue(bar, 200, false, false);
                SetValue(bar, -200, false, false);
                bar.CallFace<void>(kBarFace, 9, 70), bar.CallFace<void>(kBarFace, 10, 30);
                for (int32_t value : {29, 30, 31, 69, 70, 71, 50}) SetValue(bar, value, true, false);
                for (int32_t value : {20, 50, 50, 130}) SetValue(bar, value, true, true);
                Tick(bar, windows, 100);
                SetValue(bar, 40, true, false);
            });
        }
    }
    struct Range {
        int32_t min, max;
    };
    for (const Range &range : {Range{-100, 100}, {5, 33}, {0, 7}, {-3, 50}, {0, 1000000}, {-1000, -200}}) {
        for (uint32_t look : {kHorizontal, kVertical}) {
            Setup setup = LookSetup(look);
            setup.min = range.min, setup.max = range.max;
            CompareBars(ctx, "range " + N(range.min) + ".." + N(range.max), "value ", setup,
                        [&range](Tested<GradientBar> &bar, BarWindows &) {
                            for (int32_t value = range.min - 2; value <= range.max + 2; value += 1 + (range.max - range.min) / 13)
                                SetValue(bar, value, true, false);
                        });
        }
    }
}

// ---- the glide -------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSWinProcGradientFillBar_Glide, 0x626d74) // and 0x625bf1
{
    BarStands stands;
    for (uint32_t look : kLooks) {
        for (const auto &[name, change] : kChanges) {
            Setup setup = LookSetup(look);
            change(setup);
            CompareBars(ctx, std::string("glide, ") + name, "SetValue", setup, [](Tested<GradientBar> &bar, BarWindows &windows) {
                Tick(bar, windows, 5);         // nothing to do yet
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
                SetValue(bar, 90, true, true);  // where it goes already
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

DIFF_TEST(cTSWinProcGradientFillBar_Mouse, 0x626a2f) // and 0x626aeb, 0x626d33
{
    BarStands stands;
    for (uint32_t look : kLooks) {
        for (const auto &[name, change] : kChanges) {
            Setup setup = LookSetup(look);
            change(setup);
            setup.width *= 7, setup.height *= 7;
            CompareBars(ctx, std::string("mouse, ") + name, "ReleaseCapture", setup, [](Tested<GradientBar> &bar, BarWindows &windows) {
                SetValue(bar, 30, false, false);
                bar.CallFace<void>(kBarFace, 9, 90), bar.CallFace<void>(kBarFace, 10, 20);
                for (int32_t at : {-5, 3, 4, 5, 6, 17, 37, 38, 39, 40, 77, 86, 87, 88, 89, 90, 300}) {
                    Mouse(bar, windows.window, 19, at, at); // not held
                    for (const auto &[x, y] : {std::pair{at, at}, {at, 20}, {20, at}}) {
                        Mouse(bar, windows.window, 17, x, y);
                        Mouse(bar, windows.other, 17, x, y);
                        Mouse(bar, windows.window, 19, x + 20, y + 20);
                        Mouse(bar, windows.window, 19, x - 20, y - 20);
                        Mouse(bar, windows.window, 20, x, y);
                    }
                }
                windows.capture = &windows.window;
                Mouse(bar, windows.window, 19, 30, 25);
                windows.capture = &windows.other;
                Mouse(bar, windows.window, 19, 10, 5);
                bar.CallFace<void>(kBarFace, 12, 0xffffff00u); // not editable
                Mouse(bar, windows.window, 17, 20, 20);
            });
        }
    }
}

// ---- the buttons -----------------------------------------------------------------------------------------------------

DIFF_TEST(cTSWinProcGradientFillBar_Buttons, 0x625aa2) // and 0x626568, 0x625a7d, 0x626d74
{
    BarStands stands;
    for (uint32_t look : kLooks) {
        for (const auto &[name, change] : kChanges) {
            Setup setup = LookSetup(look);
            change(setup);
            gLengthless = !setup.hasBar || !setup.hasShape || !setup.hasGradient || !setup.hasGradientImage || look == 2;
            CompareBars(ctx, std::string("buttons, ") + name, "click", setup, [&](Tested<GradientBar> &bar, BarWindows &windows) {
                SetValue(bar, 50, false, false);
                for (uint32_t button : {2u, 2u, 2u, 1u, 0u, 3u, 6u, 0xffffffffu, 1u, 1u, 1u, 1u, 1u}) {
                    Click(bar, windows, WindowMessage::kCommand, kButtonClicked, button);
                    LogBar(*bar.get());
                }
                Click(bar, windows, WindowMessage::kCommand, kButtonClicked + 1, 2);
                Click(bar, windows, 4, kButtonClicked, 2);
                for (int i = 0; i < 12; ++i) Click(bar, windows, WindowMessage::kCommand, kButtonClicked, 2);
                for (uint32_t id : {0u, 5u, 0x10u}) Filter(bar, windows.more, id);
                if (!setup.hasMore || !setup.hasLess) return;
                for (StyledButton *button : {&windows.less, &windows.more}) {
                    Filter(bar, *button, WindowMessage::kMouseDown);
                    for (uint32_t passed : {0u, 150u, 149u, 1u, 1u, 1u, 16u, 17u}) Tick(bar, windows, passed);
                    button->styles = 0; // the mouse has left it
                    Tick(bar, windows, 15);
                    Tick(bar, windows, 2);
                    Filter(bar, *button, WindowMessage::kMouseUp);
                    Tick(bar, windows, 2);
                }
                windows.more.styles = windows.less.styles = kPressed;
                Filter(bar, windows.more, WindowMessage::kMouseDown);
                Tick(bar, windows, 400);
            });
        }
    }
    gLengthless = false;
}

// ---- whatever may happen to a bar ------------------------------------------------------------------------------------

DIFF_TEST(cTSWinProcGradientFillBar_Random, 0x6262f8) // and the rest of the bar
{
    BarStands stands;
    uint64_t glides = 0, drags = 0, steps = 0, repeats = 0, outOfLimits = 0;
    for (uint32_t seed : fuzz::Seeds(300)) {
        std::mt19937 rng(seed);
        const auto pick = [&rng](int32_t from, int32_t to) {
            return from + static_cast<int32_t>(rng() % static_cast<uint32_t>(to - from + 1));
        };
        Setup setup = LookSetup(static_cast<uint32_t>(pick(0, 1)));
        setup.width = pick(1, 60), setup.height = pick(1, 60), setup.left = pick(-20, 40), setup.top = pick(-20, 40);
        setup.gradientWidth = pick(1, 200), setup.gradientHeight = pick(1, 200);
        setup.patternWidth = pick(1, 40), setup.patternHeight = pick(1, 40);
        setup.min = pick(0, 2) ? 0 : pick(-200, 40);
        setup.max = setup.min + pick(1, 1000);
        setup.hasPattern = pick(0, 4) != 0;
        setup.duration = N(pick(1, 900));
        const uint32_t moveSeed = rng();
        CompareBars(ctx, "random " + N(static_cast<int32_t>(seed)), "SetValue", setup, [&](Tested<GradientBar> &bar, BarWindows &windows) {
            std::mt19937 moves(moveSeed);
            const auto draw = [&moves](int32_t from, int32_t to) {
                return from + static_cast<int32_t>(moves() % static_cast<uint32_t>(to - from + 1));
            };
            SetValue(bar, draw(setup.min, setup.max), false, false);
            for (int i = 0; i < 40; ++i) {
                // On the bar more often than beside it.
                const int32_t margin = draw(0, 3) ? 0 : 30;
                const int32_t x = setup.left + draw(-margin, setup.width + margin), y = setup.top + draw(-margin, setup.height + margin);
                const int32_t before = bar->mValue;
                switch (draw(0, 12)) {
                case 0: case 1: SetValue(bar, draw(setup.min - 20, setup.max + 20), draw(0, 1), true); break;
                case 2: SetValue(bar, draw(setup.min - 20, setup.max + 20), draw(0, 1), false); break;
                case 3: case 4: case 5:
                    Tick(bar, windows, static_cast<uint32_t>(draw(0, 120)));
                    repeats += bar->mValue != before;
                    break;
                case 6: Mouse(bar, windows.window, 17, x, y); break;
                case 7: Mouse(bar, windows.window, 19, x, y); drags += windows.capture && bar->mValue != before; break;
                case 8: Mouse(bar, windows.window, 20, x, y); break;
                case 9:
                    Click(bar, windows, WindowMessage::kCommand, kButtonClicked, static_cast<uint32_t>(draw(0, 3)));
                    steps += bar->mValue != before;
                    break;
                case 10: bar.CallFace<void>(kBarFace, 9, draw(setup.min, setup.max)); break;
                case 11: bar.CallFace<void>(kBarFace, 10, draw(setup.min, bar->mUpperLimit)); break;
                case 12:
                    Filter(bar, draw(0, 1) ? windows.more : windows.less,
                           draw(0, 3) ? WindowMessage::kMouseDown : WindowMessage::kMouseUp);
                    gNow += static_cast<uint32_t>(draw(0, 400));
                    break;
                }
                glides += bar.CallFace<bool>(kBarFace, 21);
                LogBar(*bar.get());
            }
            outOfLimits += static_cast<uint64_t>(windows.outOfLimits);
        });
    }
    fuzz::RequireOccurred(ctx, "a bar glided", glides, 100);
    fuzz::RequireOccurred(ctx, "a bar was dragged", drags, 100);
    fuzz::RequireOccurred(ctx, "a button moved a bar", steps, 100);
    fuzz::RequireOccurred(ctx, "a held button moved a bar", repeats, 100);
    fuzz::RequireOccurred(ctx, "a value was out of the limits", outOfLimits, 100);
}

} // namespace
