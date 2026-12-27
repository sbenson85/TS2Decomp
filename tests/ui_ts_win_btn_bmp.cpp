// Differential tests for the game's bitmap window, cTSWinBMP (src/ui/cTSWinBMP.h, vtables 0xde2f68 and 0xde3220), and its
// button, cTSWinBtn (src/ui/cTSWinBtn.h, vtables 0xde2bb0, 0xde2bd4 and 0xde2cac).
//
// Windows are built, called through their own tables and destroyed by their own side's code, their base classes' included.
// The services, the images, the buffers and the draw context are fakes; images and buffers have real pixels. Compared:
// results, what is asked of the fakes that changes something, the windows' own words that the functions change, the pixels
// drawn into the window's buffer, and the blocks left.
//
// Narrowings (docs/verification.md):
// 0x6287d0 narrowed: a button's four pairs of scales are filled in by the test before anything reads them; the original's
//   constructor leaves what was in the block (0x628871 and 0x628877 set the words around them), ours 1.
// 0x62927d narrowed: an image has one of the formats 4 to 9, which are all a buffer gets; for another one 0x742f8d
//   (CoverageOf) goes on with what was on the stack at 0x742fde.
// 0x628a39 narrowed: the window's buffer has room for the whole scaled image, as 0x628d97 writes all four states whatever
//   the buffer's size, and it has a transparent colour: without one 0x628c66 fills it with what was on the stack. The
//   scaled image has a pixel or more: BicubicResample divides by its size (0x743fdf).
// 0x628f80 narrowed: as 0x62927d.
#include "rz_timer_standins.h"
#include "ui_ts_win_btn_bmp_fx.h"
#include "vtable_faces.h"

#include "gz/cGZTimerService.h"
#include "gz/cIGZMessage2Standard.h"
#include "rz/cRZCallbackTimer.h"
#include "ui/cTSWinBMP.h"
#include "ui/cTSWinBtn.h"

#include <cstdint>
#include <cstring>
#include <iterator>

using namespace hitfx;

// Named, not taken from an object: a window's constructor looks for the window manager.
#define BTN_BMP_TABLES(X)                                                                                                   \
    X(BtnVt, "??_7cTSWinBtn@@6B@", 0xde2bb0)                                                                               \
    X(BtnButtonVt, "??_7cTSWinBtn@@6BcIGZWinBtn@@@", 0xde2bd4)                                                              \
    X(BtnWinVt, "??_7cTSWinBtn@@6BcGZWin@@@", 0xde2cac)                                                                     \
    X(BmpVt, "??_7cTSWinBMP@@6BcGZWin@@@", 0xde2f68)                                                                        \
    X(BmpBitmapVt, "??_7cTSWinBMP@@6BcGZWinBMPFaceBase@@@", 0xde3220)
#define BTN_BMP_PAIR(n, sym, rva) {#n, rva, []() -> const void * { return &VTF_##n; }},
VTFACES_TABLES(BTN_BMP_TABLES);

namespace {

using Bmp = cTSWinBMP;
using Btn = cTSWinBtn;

const vtpair::Entry kPairs[] = {BTN_BMP_TABLES(BTN_BMP_PAIR)};
REGISTER_VT_PAIRS(kPairs);

constexpr size_t kBitmapFace = 0xf8, kButtonFace = 4, kWinFace = 8;
// Of the +0 table of cTSWinBtn.
enum ScaleSlot { kSetStateScale = 3, kSetScaleSteps, kSetSmallestScaleChange, kSetScaled, kPrepareScaling, kScaleSlots };
constexpr int kBitmapSetImage = 4, kButtonSetImage = 12;
enum WinSlot {
    kTeardown = 5,
    kDraw = 101,
    kOnMouseEnter = 162,
    kOnMouseExit = 163,
    kDeletingDestructor = 170,
    kIsBufferPixelTransparent = 171
};

// ---- the services ----

struct WindowWorld {
    Plain manager, messages, framework, timer, context;
    FakeImage image[2], buffer;
    uint32_t now;
};
WindowWorld gWin;

struct WindowTables {
    Table manager, messages, framework, timer, context, callbackTimer;

    WindowTables()
    {
        Refs(manager)
            .On(13, [](Plain *, void *, void *, const WindowMessage *message) -> void {
                Log("posts %#x: %#x %u %u", message->id, message->param1, message->param2, message->param3);
            })
            .On(18, [](Plain *, void *, void *) -> bool { return true; })     // RegisterWindow
            .On(25, [](Plain *, void *) -> void * { return nullptr; })        // GetMouseOverWindow
            .On(29, [](Plain *, void *) -> void * { return nullptr; })        // GetCapture
            .On(37, [](Plain *, void *) -> void * { return nullptr; })        // GetFocus
            .On(39, [](Plain *, void *) -> void * { return nullptr; });       // GetKeyboard
        messages.On(3, [](Plain *, void *, const cGZMessage *message) -> bool {
            Log("sends %#x", message->mId);
            return true;
        });
        framework.On(5, [](Plain *, void *, uint32_t service, uint32_t iid, void **out) -> bool {
            // A window's destructor asks for the window manager here, and does without it.
            if (service != cGZTimerService::kServiceId || iid != cIGZTimerService::kIid) return false;
            gWin.timer.count.Add();
            *out = &gWin.timer;
            return true;
        });
        Refs(timer).On(3, [](Plain *, void *) -> uint32_t { return gWin.now; });
        context
            .On(29, [](Plain *, void *) -> void { Log("no texture"); })
            .On(30, [](Plain *, void *, void *texture, float x, float y, float sx, float sy) -> void {
                Log("texture %s at %08x %08x by %08x %08x", Name(texture).c_str(), Bits(x), Bits(y), Bits(sx), Bits(sy));
            })
            .On(31, [](Plain *, void *) -> void { Log("no clip"); })
            .On(39, [](Plain *, void *, void *texture, const cGZRect *from, const cGZRect *to) -> void {
                Log("draws %s", Name(texture).c_str());
                LogRect("from", from);
                LogRect("to", to);
            })
            .On(45, [](Plain *, void *, uint32_t kind, const float *points, int32_t count) -> void {
                Log("draws %d of kind %u: %s", count, kind, Words(points, 2 * count).c_str());
            });
        callbackTimer.On(7, [](void *, void *) -> bool { return true; }).On(8, [](void *, void *) -> bool { return false; });
    }
};
WindowTables &Tables()
{
    static WindowTables tables;
    return tables;
}

struct WindowServices {
    // A callback timer's constructor and destructor keep a set of live timers that the harness does not make.
    static void *__fastcall MakeTimer(void *timer, void *)
    {
        void **const table = Tables().callbackTimer.Slots();
        std::memcpy(timer, &table, sizeof(table));
        return timer;
    }
    static void __fastcall EndTimer(void *, void *) {}

    recordfx::Cell manager{0x10f51ac, &gWin.manager}, messages{0x10f5198, &gWin.messages};
    shape::StandIn makeTimer{0x9ccf32, reinterpret_cast<void *>(&cRZCallbackTimer_Constructor), &MakeTimer};
    shape::StandIn endTimer{0x9ccfa9, reinterpret_cast<void *>(&cRZCallbackTimer_Destructor), &EndTimer};
    TimerStandIns timerCalls;

    void Reset(Rng &rng, uint32_t states = 1)
    {
        WindowTables &tables = Tables();
        Place(gWin.manager, tables.manager, "windowmanager");
        Place(gWin.messages, tables.messages, "messages");
        Place(gWin.framework, tables.framework, "framework");
        Place(gWin.timer, tables.timer, "timer");
        Place(gWin.context, tables.context, "context");
        for (int id = 0; id < 2; ++id) {
            const uint32_t format = 4 + rng.Below(6);
            PlaceImage(rng, gWin.image[id], "image", id, format, BitsOf(format), states * rng.Below(states > 1 ? 7 : 12),
                       rng.Below(6));
        }
    }
};

FakeImage *AnyImage(Rng &rng) { return rng.Chance(15) ? nullptr : &gWin.image[rng.Below(2)]; }

// Calls a slot of the face at `offset`.
template <class R, class... A> R FaceSlot(void *window, size_t offset, int slot, A... arguments)
{
    void *const face = static_cast<uint8_t *>(window) + offset;
    return reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(face))[slot])(face, arguments...);
}

void LogWindow(const cGZWin &window)
{
    Log("references %u flags %#x id %u, redraws %d", window.mRefCount, window.mFlags, window.mID, window.mNeedsRedraw);
}
void LogContents(const Bmp &window)
{
    Log("tables %d %d", HasTable(&window, 0, Bmp::kVTable), HasTable(&window, kBitmapFace, Bmp::kBitmapVTable));
    LogWindow(window);
    LogRect(Name(window.mImage).c_str(), &window.mImageRect);
    Log("alpha %d %08x flags %#x", window.mAlphaEnabled, Bits(window.mAlpha), window.mBitmapFlags);
    LogRegion(window.mSolidPart);
}
void LogScale(const Btn &window)
{
    Log("scaled %d, last step %u, steps %d smallest %08x %08x", window.mIsScaled, window.mLastStep, window.mScale.mSteps,
        Bits(window.mScale.mMinChange), Bits(window.mScale.mMinChangeSq));
    Log("scale %08x to %08x, started %d", Bits(window.mScale.mCurrent), Bits(window.mScale.mTarget), window.mScale.mStarted);
}
void LogContents(const Btn &window)
{
    Log("tables %d %d %d", HasTable(&window, 0, Btn::kVTable), HasTable(&window, kButtonFace, Btn::kButtonVTable),
        HasTable(&window, kWinFace, Btn::kWinVTable));
    LogWindow(window);
    Log("%s type %u mode %u style %#x at %d, rect %s", Name(window.mImage.Get()).c_str(), window.mType, window.mImageMode,
        window.mButtonStyle, window.mImageX, Words(window.mImageRect, 4).c_str());
    LogScale(window);
    LogRegion(window.mSolidPart);
}

void SetArea(cGZWin &window, int32_t left, int32_t top, int32_t width, int32_t height)
{
    const int32_t area[] = {left, top, left + width, top + height}, local[] = {0, 0, width, height};
    std::memcpy(window.mArea, area, sizeof(area));
    std::memcpy(window.mLocalArea, local, sizeof(local));
}

// The factory's answer is the face at `kFace`; the deleting destructor (0x6291bf and 0x6288cb), with each flag, is the
// cGZWin table's.
template <class T, size_t kFace, size_t kWindow> void CompareCreate(difftest::Context &ctx, uint32_t create)
{
    const auto original = ctx.Original<void *(__cdecl *)()>(create);
    WindowServices services;
    CompareSeeded(ctx, 4, 200, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        void *const made = gSide ? static_cast<void *>(T::Create()) : original();
        uint8_t *const block = static_cast<uint8_t *>(made) - kFace;
        LogContents(*reinterpret_cast<T *>(block));
        Log("holds %llu", static_cast<unsigned long long>(allocations.Blocks()));
        const uint32_t flags = rng.Below(4);
        Log("flags %u returns the block %d", flags,
            FaceSlot<void *>(block, kWindow, kDeletingDestructor, flags) == block);
        if (!(flags & 1)) ::operator delete(block, sizeof(T));
        undofx::LogLeft(allocations);
    });
}

// ---- cTSWinBMP ----

struct MadeBmp : Made<Bmp> {
    explicit MadeBmp(difftest::Context &ctx) : Made(ctx, 0x62914c, 0x629190) {}

    void SetImage(FakeImage *image)
    {
        Log("image %s", Name(image).c_str());
        FaceSlot<void>(Get(), kBitmapFace, kBitmapSetImage, image);
    }
};

// ---- cTSWinBtn ----

struct MadeBtn : Made<Btn> {
    MadeBtn(difftest::Context &ctx, Rng &rng) : Made(ctx, 0x6287d0, 0x628889)
    {
        static constexpr float kScales[] = {0.25f, 0.5f, 0.8f, 1.0f, 1.0f, 1.25f, 1.5f};
        for (Btn::StateScale &scale : Get()->mStateScales) scale = {rng.Pick(kScales), rng.Pick(kScales)};
        Replace(kPrepareScaling, kScaleSlots, [](void *, void *) -> void { Log("prepares"); });
        SetArea(*Get(), int32_t(rng.Below(9)), int32_t(rng.Below(9)), int32_t(rng.Below(12)), int32_t(rng.Below(12)));
    }

    // The image's rectangle is given or taken from the image.
    void SetImage(Rng &rng, FakeImage *image, uint32_t type)
    {
        int32_t rect[4] = {int32_t(rng.Below(3)), int32_t(rng.Below(3)), 0, 0};
        rect[2] = rect[0] + int32_t(rng.Below(20));
        rect[3] = rect[1] + int32_t(rng.Below(6));
        const bool answer =
            FaceSlot<bool>(Get(), kButtonFace, kButtonSetImage, type, image, rng.Chance(40) ? rect : nullptr);
        Log("image %s of type %u: %d", Name(image).c_str(), type, answer);
    }
};

} // namespace

DIFF_TEST(TSWinBMP_Constructor, 0x62914c)
{
    WindowServices services;
    CompareSeeded(ctx, 1, 100, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        {
            MadeBmp window(ctx);
            LogContents(*window.Get());
        }
        undofx::LogLeft(allocations);
    });
}
DIFF_TEST(TSWinBMP_Create, 0x6291e1) { CompareCreate<Bmp, 0, 0>(ctx, 0x6291e1); }
// The destructor lets the image go.
DIFF_TEST(TSWinBMP_Destructor, 0x629190)
{
    WindowServices services;
    CompareSeeded(ctx, 100, 500, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        {
            MadeBmp window(ctx);
            window.SetImage(AnyImage(rng));
            if (rng.Chance(30)) window->mFlags |= cGZWin::kFlagActivated;
        }
        undofx::LogLeft(allocations);
    });
}
DIFF_TEST(TSWinBMP_SetImage, 0x62927d)
{
    WindowServices services;
    uint64_t opaque = 0, added = 0;
    CompareSeeded(ctx, 1000, 4000, [&](Rng &rng) {
        services.Reset(rng);
        MadeBmp window(ctx);
        SetArea(*window.Get(), 0, 0, int32_t(rng.Below(14)), int32_t(rng.Below(7)));
        for (uint32_t n = 1 + rng.Below(3); n; --n) {
            FakeImage *const image = AnyImage(rng);
            const bool hadPart = !window->mSolidPart.IsEmpty();
            const uint32_t before = image ? image->transparent : 0;
            window.SetImage(image);
            LogContents(*window.Get());
            if (!image) continue;
            Log("%d locks", image->locks);
            if (image->transparent != before) ++opaque;
            else added += hadPart && !window->mSolidPart.IsEmpty();
        }
    });
    fuzz::RequireOccurred(ctx, "an opaque image", opaque, 500);
    fuzz::RequireOccurred(ctx, "one with alpha after another", added, 500);
}
DIFF_TEST(TSWinBMP_Draw, 0x62921c)
{
    WindowServices services;
    uint64_t refused = 0;
    CompareSeeded(ctx, 200, 1000, [&](Rng &rng) {
        services.Reset(rng);
        PlaceImage(rng, gWin.buffer, "buffer", -1, 9, 32, 4, 4);
        MadeBmp window(ctx);
        SetArea(*window.Get(), 3, 5, int32_t(rng.Below(14)), int32_t(rng.Below(7)));
        window.SetImage(AnyImage(rng));
        window->mImageRect.left = int32_t(rng.Below(5));
        window->mTargetBuffer = gWin.buffer.Buffer();
        Log("draws %d, %d locks", window.Slot<bool>(kDraw), gWin.buffer.locks);
        refused += gWin.buffer.noLock;
        window->mTargetBuffer = nullptr;
    });
    fuzz::RequireOccurred(ctx, "a buffer that can't be locked", refused, 50);
}
DIFF_TEST(TSWinBMP_IsBufferPixelTransparent, 0x629466)
{
    WindowServices services;
    uint64_t solid = 0;
    CompareSeeded(ctx, 500, 2000, [&](Rng &rng) {
        services.Reset(rng);
        MadeBmp window(ctx);
        window->mSolidPart = MakeRegion(rng);
        window->mImageRect.left = int32_t(rng.Below(5));
        window->mImageRect.top = int32_t(rng.Below(3));
        for (int n = 0; n < 8; ++n) {
            const int32_t x = int32_t(rng.Below(12)) - 2, y = int32_t(rng.Below(6)) - 2;
            const bool answer = window.Slot<bool>(kIsBufferPixelTransparent, x, y);
            Log("%d %d: %d", x, y, answer);
            solid += !answer;
        }
    });
    fuzz::RequireOccurred(ctx, "a solid pixel", solid, 500);
}

DIFF_TEST(TSWinBtn_Constructor, 0x6287d0)
{
    WindowServices services;
    CompareSeeded(ctx, 1, 100, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        {
            Made<Btn> window(ctx, 0x6287d0, 0x628889);
            LogContents(*window.Get());
        }
        undofx::LogLeft(allocations);
    });
}
DIFF_TEST(TSWinBtn_Create, 0x628905) { CompareCreate<Btn, kButtonFace, kWinFace>(ctx, 0x628905); }
DIFF_TEST(TSWinBtn_Destructor, 0x628889)
{
    WindowServices services;
    CompareSeeded(ctx, 100, 500, [&](Rng &rng) {
        services.Reset(rng, 4);
        const difftest::AllocationCounter allocations;
        {
            MadeBtn window(ctx, rng);
            window.SetImage(rng, AnyImage(rng), rng.Below(6));
            if (rng.Chance(30)) window->mFlags |= cGZWin::kFlagActivated;
        }
        undofx::LogLeft(allocations);
    });
}
DIFF_TEST(TSWinBtn_QueryInterface, 0x628ec4)
{
    WindowServices services;
    uint64_t controls = 0;
    CompareSeeded(ctx, 10, 500, [&](Rng &rng) {
        services.Reset(rng);
        MadeBtn window(ctx, rng);
        window->mRefCount = 5;
        static constexpr uint32_t kIids[] = {cITSWinBtn::kIid, cIGZWinBtn::kIID, 1, 0x22ba0121, 0xe98b2f57, 0x12345678};
        const uint32_t iid = rng.Pick(kIids);
        const size_t face = 4 * rng.Below(3);
        void *out = nullptr;
        const bool answer = FaceSlot<bool>(window.Get(), face, 0, iid, &out);
        const ptrdiff_t at = out ? static_cast<uint8_t *>(out) - reinterpret_cast<uint8_t *>(window.Get()) : -1;
        Log("%#x from %zu: %d, the face at %d", iid, face, answer, int(at));
        LogWindow(*window.Get());
        Log("one more %u", FaceSlot<uint32_t>(window.Get(), face, 1));
        Log("one less %u", FaceSlot<uint32_t>(window.Get(), face, 2));
        controls += iid == cITSWinBtn::kIid && answer;
    });
    fuzz::RequireOccurred(ctx, "the button's own controls", controls, 50);
}

namespace {

// Calls the four slots that set how a button's image is scaled, `slot` first.
void CompareScaleSetting(difftest::Context &ctx, ScaleSlot slot)
{
    WindowServices services;
    CompareSeeded(ctx, 100, 1000, [&](Rng &rng) {
        services.Reset(rng);
        MadeBtn window(ctx, rng);
        ScaleSlot next = slot;
        for (uint32_t n = 1 + rng.Below(5); n; --n, next = ScaleSlot(kSetStateScale + rng.Below(4))) {
            switch (next) {
            case kSetStateScale:
                window.Slot<void>(next, rng.Below(6), rng.Quarter(0, 9), rng.Quarter(0, 9));
                break;
            case kSetScaleSteps: window.Slot<void>(next, int32_t(rng.Below(30))); break;
            case kSetSmallestScaleChange: window.Slot<void>(next, float(rng.Below(50)) / 100.0f); break;
            default: window.Slot<void>(next, rng.Below(2) | rng.Next() << 8); break; // a bool's byte
            }
            LogScale(*window.Get());
            Log("states %s", Words(window->mStateScales, 8).c_str());
        }
    });
}

} // namespace

DIFF_TEST(TSWinBtn_SetStateScale, 0x628f16) { CompareScaleSetting(ctx, kSetStateScale); }
DIFF_TEST(TSWinBtn_SetScaleSteps, 0x628f73) { CompareScaleSetting(ctx, kSetScaleSteps); }
DIFF_TEST(TSWinBtn_SetSmallestScaleChange, 0x628f53) { CompareScaleSetting(ctx, kSetSmallestScaleChange); }
DIFF_TEST(TSWinBtn_SetScaled, 0x629028) { CompareScaleSetting(ctx, kSetScaled); }

DIFF_TEST(TSWinBtn_SetImage, 0x628f80)
{
    WindowServices services;
    CompareSeeded(ctx, 1000, 4000, [&](Rng &rng) {
        services.Reset(rng, 4);
        MadeBtn window(ctx, rng);
        window->mIsScaled = rng.Chance(50);
        for (uint32_t n = 1 + rng.Below(3); n; --n) {
            window.SetImage(rng, AnyImage(rng), rng.Below(6));
            LogContents(*window.Get());
        }
    });
}
DIFF_TEST(TSWinBtn_Teardown, 0x629078)
{
    WindowServices services;
    uint64_t active = 0;
    CompareSeeded(ctx, 50, 500, [&](Rng &rng) {
        services.Reset(rng, 4);
        MadeBtn window(ctx, rng);
        window->mSolidPart = MakeRegion(rng);
        if (rng.Chance(60)) window->mFlags |= cGZWin::kFlagActivated;
        active += window->IsActivated() && !window->mSolidPart.IsEmpty();
        Log("torn down %d", FaceSlot<bool>(window.Get(), kWinFace, kTeardown));
        LogContents(*window.Get());
    });
    fuzz::RequireOccurred(ctx, "an active button", active, 200);
}

namespace {

// The mouse comes or goes.
void CompareMouse(difftest::Context &ctx, WinSlot slot)
{
    WindowServices services;
    uint64_t started = 0;
    CompareSeeded(ctx, 500, 3000, [&](Rng &rng) {
        services.Reset(rng, 4);
        MadeBtn window(ctx, rng);
        window->mIsScaled = rng.Chance(60);
        window.SetImage(rng, &gWin.image[0], 1 + rng.Below(5));
        window->mScale.mCurrent = 3.0f;
        window->mScale.mStarted = rng.Chance(80);
        window->mNeedsRedraw = false;
        if (rng.Chance(30)) window->mFlags &= ~cGZWin::kFlagEnabled;
        window->mButtonStyle |= (rng.Chance(30) ? cIGZWinBtn::kStyleOn : 0) | (rng.Chance(50) ? cIGZWinBtn::kStyleMouseOver : 0);
        Log("answers %d", FaceSlot<bool>(window.Get(), kWinFace, slot, rng.Next()));
        LogContents(*window.Get());
        started += window->mScale.mCurrent != 3.0f;
    });
    fuzz::RequireOccurred(ctx, "a scale started", started, 400);
}

} // namespace

DIFF_TEST(TSWinBtn_OnMouseEnter, 0x62894b) { CompareMouse(ctx, kOnMouseEnter); }
DIFF_TEST(TSWinBtn_OnMouseExit, 0x6289bd) { CompareMouse(ctx, kOnMouseExit); }

DIFF_TEST(TSWinBtn_IsBufferPixelTransparent, 0x6290a0)
{
    WindowServices services;
    uint64_t solid = 0;
    CompareSeeded(ctx, 500, 2000, [&](Rng &rng) {
        services.Reset(rng);
        MadeBtn window(ctx, rng);
        window->mSolidPart = MakeRegion(rng);
        window->mImageX = int32_t(rng.Below(6));
        window->mImageRect[1] = int32_t(rng.Below(3));
        window->mScale.mCurrent = window->mStateScales[0].to;
        for (int n = 0; n < 8; ++n) {
            const int32_t x = int32_t(rng.Below(12)) - 2, y = int32_t(rng.Below(6)) - 2;
            const bool answer = FaceSlot<bool>(window.Get(), kWinFace, kIsBufferPixelTransparent, x, y);
            Log("%d %d: %d", x, y, answer);
            solid += !answer;
        }
    });
    fuzz::RequireOccurred(ctx, "a solid pixel", solid, 500);
}

DIFF_TEST(TSWinBtn_Draw, 0x628a39)
{
    // The base class's drawing has tests of its own (tests/ui_gz_win_btn.cpp).
    const auto drawBase = [](void *, void *) -> bool {
        Log("draws as any button");
        return gWin.now & 1;
    };
    bool(__fastcall *const standIn)(void *, void *) = drawBase;
    const shape::StandIn baseDraw(0x935b5f, static_cast<void *const *>(cGZWinBtn::OwnWinVTable())[kDraw], standIn);
    WindowServices services;
    uint64_t base = 0, between = 0, there = 0;
    CompareSeeded(ctx, 1500, 4000, [&](Rng &rng) {
        const recordfx::Cell framework(0x10c9378, &gWin.framework);
        services.Reset(rng, 4);
        gWin.now = rng.Next();
        MadeBtn window(ctx, rng);
        FakeImage &image = gWin.image[0];
        PlaceImage(rng, image, "image", 0, 9, 32, 4 * (1 + rng.Below(6)), 4 + rng.Below(3)); // a pixel or more at any scale
        window.SetImage(rng, rng.Chance(95) ? &image : nullptr, 2 + rng.Below(3));
        window->mIsScaled = rng.Chance(85);
        window->mDrawContext = reinterpret_cast<cIGZDrawContext *>(&gWin.context);
        window->mButtonStyle &= ~(cIGZWinBtn::kStyleSizeToFit | cIGZWinBtn::kStyleCaption);
        window->mButtonStyle |=
            (rng.Chance(80) ? cIGZWinBtn::kStyleSizeToFit : 0) | (rng.Chance(30) ? cIGZWinBtn::kStyleCaption : 0);
        const int32_t width = window->mImageRect[2] - window->mImageRect[0];
        if (rng.Chance(40)) window->mLocalArea[2] = window->mLocalArea[0] + width;
        window->mImageOffsetX = int32_t(rng.Below(5));
        window->mImageOffsetY = int32_t(rng.Below(5));
        const uint32_t format = 4 + rng.Below(6);
        PlaceImage(rng, gWin.buffer, "buffer", -1, format, BitsOf(format), 2 * image.Width(), 2 * image.Height());
        gWin.buffer.hasTransparent = true;
        if (rng.Chance(95)) window->mBuffer = gWin.buffer.Buffer();
        window->mScale.mSteps = int32_t(1 + rng.Below(4));
        window->mScale.mMinChange = float(rng.Below(3)) * 0.05f;
        window->mScale.mMinChangeSq = window->mScale.mMinChange * window->mScale.mMinChange;
        const Btn::StateScale &scale = window->mStateScales[rng.Below(4)];
        window->mScale.mCurrent = scale.from;
        window->mScale.mTarget = scale.to;
        if (rng.Chance(60)) window->mLastStep = gWin.now - rng.Below(60);
        for (uint32_t n = 1 + rng.Below(3); n; --n, gWin.now += rng.Below(60)) {
            window->mNeedsRedraw = false;
            const size_t at = gLog.size();
            Log("answers %d", FaceSlot<bool>(window.Get(), kWinFace, kDraw));
            LogWindow(*window.Get());
            LogScale(*window.Get());
            uint32_t sum = 0;
            for (const uint8_t byte : gWin.buffer.pixels) sum = sum * 31 + byte;
            Log("pixels %08x, %d and %d locks", sum, image.locks, gWin.buffer.locks);
            if (gLog[at].starts_with("draws as")) ++base;
            else if (gLog[at].starts_with("draws")) ++there;
            else ++between;
        }
        window->mBuffer = nullptr;
        window->mDrawContext = nullptr;
    });
    fuzz::RequireOccurred(ctx, "drawn by the base class", base, 500);
    fuzz::RequireOccurred(ctx, "drawn between two scales", between, 500);
    fuzz::RequireOccurred(ctx, "drawn at its scale", there, 500);
}
