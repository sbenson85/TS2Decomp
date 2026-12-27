// Differential tests for the two windows that let what is behind them show, cTSWinGenTransl (vtables 0xde3a44 and 0xde3d00)
// and cTSWinFlatRectTransp (0xde3d88 and 0xde4040), and for ui_image::CoverageOf (src/ui/cTSWinTransl.h).
//
// Windows are built, called through their own tables and destroyed by their own side's code. The window manager, the images
// and the children are fakes. Compared: results, what is asked of the fakes that changes something, the windows' own words
// that the functions change, and the blocks left.
//
// Narrowings (docs/verification.md):
// 0x742f8d narrowed: an image has one of the formats 4 to 9, which are all a buffer gets; for another one 0x742fde goes on
//   with what was on the stack.
#include "user_tool_undoable_fx.h"

#include "gz/cIGZBuffer.h"
#include "ui/cTSWinTransl.h"
#include "vtable_faces.h"

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

using namespace madefx;

// Named, not taken from an object: a window's constructor looks for the window manager.
#define TRANSL_TABLES(X)                                                                                                    \
    X(GenTranslVt, "??_7cTSWinGenTransl@@6BcGZWin@@@", 0xde3a44)                                                            \
    X(GenTranslGenVt, "??_7cTSWinGenTransl@@6BcIGZWinGen@@@", 0xde3d00)                                                     \
    X(FlatRectTranspVt, "??_7cTSWinFlatRectTransp@@6BcGZWin@@@", 0xde3d88)                                                  \
    X(FlatRectTranspRectVt, "??_7cTSWinFlatRectTransp@@6BcGZWinFlatRectFace@@@", 0xde4040)
#define TRANSL_PAIR(n, sym, rva) {#n, rva, []() -> const void * { return &VTF_##n; }},
VTFACES_TABLES(TRANSL_TABLES);

namespace {

using Gen = cTSWinGenTransl;
using Rect = cTSWinFlatRectTransp;

constexpr size_t kFace = 0xf8;
enum Slot { kSetFlag = 83, kDeletingDestructor = 170, kIsBufferPixelTransparent = 171, kFaceSetBackImage = 13 };

const vtpair::Entry kPairs[] = {TRANSL_TABLES(TRANSL_PAIR)};
REGISTER_VT_PAIRS(kPairs);

// ---- the fakes ----

struct FakeImage {
    void **vt;
    Counted count;
    uint32_t format, stride;
    cGZRect bounds;
    bool noLock;
    int locks;
    std::vector<uint8_t> pixels;
};
struct FakeChild {
    void **vt;
    int id;
    bool visible;
    FakeChild *under; // what it finds under the point
};
struct WindowWorld {
    Plain manager;
    FakeImage image[2];
    FakeChild child[4];
};
WindowWorld gWin;

struct WindowTables {
    Table manager, image, child;

    WindowTables()
    {
        Refs(manager)
            .On(18, [](Plain *, void *, void *) -> bool { return true; })   // RegisterWindow
            .On(39, [](Plain *, void *) -> void * { return nullptr; });     // GetKeyboard
        image.On(1, [](FakeImage *self, void *) -> uint32_t { return self->count.Add(); })
            .On(2, [](FakeImage *self, void *) -> uint32_t { return self->count.Drop(); })
            .On(6, [](FakeImage *self, void *, uint32_t flags) -> bool {
                Log("lock %#x", flags);
                if (self->noLock) return false;
                ++self->locks;
                return true;
            })
            .On(7, [](FakeImage *self, void *, uint32_t flags) -> bool {
                Log("unlock %#x", flags);
                --self->locks;
                return true;
            })
            .On(12, [](FakeImage *self, void *) -> const cGZRect * { return &self->bounds; })
            .On(15, [](FakeImage *self, void *, uint32_t *out) -> void * {
                *out = self->format;
                return out;
            })
            .On(23, [](FakeImage *, void *, uint32_t colour) -> void { Log("transparent colour %#x", colour); })
            .On(30, [](FakeImage *self, void *, uint32_t r, uint32_t g, uint32_t b) -> uint32_t {
                return (r & 0xff) << 16 | (g & 0xff) << 8 | (b & 0xff) | self->format << 24;
            })
            .On(34, [](FakeImage *self, void *) -> void * {
                if (!self->locks) Die("image", "bits without a lock");
                return self->pixels.data();
            })
            .On(35, [](FakeImage *self, void *) -> uint32_t { return self->stride; });
        child
            .On(82, [](FakeChild *self, void *, uint32_t flag) -> bool {
                if (flag != cGZWin::kFlagVisible) Die("child flag", std::to_string(flag).c_str());
                return self->visible;
            })
            .On(47, [](FakeChild *self, void *, int32_t x, int32_t y) -> void * {
                Log("child %d asked at %d %d", self->id, x, y);
                return self->under;
            });
    }
};

// Pixels all opaque, all of some alpha, or of a few alphas; the other bytes and what is right of a row are noise.
void ResetImage(Rng &rng, FakeImage &image, WindowTables &tables, int id)
{
    image.vt = tables.image.Slots();
    Register(&image, &image.count, "image", id);
    image.format = 4 + rng.Below(6);
    image.noLock = rng.Chance(10);
    image.locks = 0;
    const int32_t width = int32_t(rng.Below(5)), height = int32_t(rng.Below(5));
    const int32_t left = int32_t(rng.Below(4)), top = int32_t(rng.Below(4));
    image.bounds.left = left;
    image.bounds.top = top;
    image.bounds.right = left + width;
    image.bounds.bottom = top + height;
    const uint32_t bytes = image.format == 9 ? 4 : image.format == 8 ? 3 : 2;
    image.stride = uint32_t(width) * bytes + rng.Below(5);
    image.pixels.assign(size_t(image.stride) * size_t(height) + 8, 0);
    for (uint8_t &byte : image.pixels) byte = uint8_t(rng.Next());
    static constexpr uint8_t kAlphas[] = {0, 0x0f, 0x7f, 0x80, 0xf0, 0xff, 0xe0, 1};
    const uint8_t alphas[] = {rng.Pick(kAlphas), rng.Chance(50) ? uint8_t(0xff) : rng.Pick(kAlphas)};
    const uint32_t mixed = rng.Chance(50) ? 0 : 1 + rng.Below(99);
    for (int32_t y = 0; y < height; ++y) {
        for (int32_t x = 0; x < width; ++x) {
            image.pixels[size_t(y) * image.stride + size_t(x + 1) * bytes - 1] = alphas[rng.Chance(mixed)];
        }
    }
}

struct WindowServices {
    recordfx::Cell manager{0x10f51ac, &gWin.manager};

    void Reset(Rng &rng)
    {
        static WindowTables tables;
        Place(gWin.manager, tables.manager, "windowmanager");
        for (int id = 0; id < 2; ++id) ResetImage(rng, gWin.image[id], tables, id);
        for (int id = 0; id < 4; ++id) {
            FakeChild &child = gWin.child[id];
            child = {tables.child.Slots(), id, rng.Chance(60), rng.Chance(35) ? &gWin.child[rng.Below(4)] : nullptr};
        }
    }
};

template <class T> void LogTables(const T *window, uint32_t faceTable)
{
    Log("tables %d %d", HasTable(window, 0, T::kVTable), HasTable(window, kFace, faceTable));
}
void LogWindow(const cGZWin &window)
{
    Log("references %u flags %#x id %u, %d children", window.mRefCount, window.mFlags, window.mID,
        int(window.mChildren->windows.size()));
}
void LogContents(const Gen &window)
{
    LogTables(&window, Gen::kGenVTable);
    LogWindow(window);
    Log("gen flags %#x, image %s of type %d", window.mGenFlags, Name(window.mBackImage).c_str(), window.mBackImageType);
}
void LogContents(const Rect &window)
{
    LogTables(&window, Rect::kFlatRectVTable);
    LogWindow(window);
    Log("fit %u style %u borders %s", window.mFitMode, window.mFlatRectStyle, Words(window.mBorderColors, 4).c_str());
}

// Calls a slot of the +0xf8 face.
template <class R, class... A> R FaceSlot(void *window, int slot, A... arguments)
{
    void *const face = static_cast<uint8_t *>(window) + kFace;
    return reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(face))[slot])(face, arguments...);
}

void SetImage(Rng &rng, Gen &window)
{
    FakeImage *const image = rng.Chance(20) ? nullptr : &gWin.image[rng.Below(2)];
    const int32_t type = int32_t(rng.Below(3));
    Log("image %s: %d", Name(image).c_str(), FaceSlot<bool>(&window, kFaceSetBackImage, type, image));
}

template <class T> void CompareLife(difftest::Context &ctx, uint32_t constructor, uint32_t destructor)
{
    WindowServices services;
    CompareSeeded(ctx, 1, 100, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        {
            Made<T> window(ctx, constructor, destructor);
            LogContents(*window.Get());
        }
        undofx::LogLeft(allocations);
    });
}
// The factory's answer is the +0xf8 face; the deleting destructor (0x62a2e4 and 0x62a51c), with each flag, is the +0
// table's.
template <class T> void CompareCreate(difftest::Context &ctx, uint32_t create)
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
        void *const *table;
        std::memcpy(&table, block, sizeof(table));
        void *const result =
            reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[kDeletingDestructor])(block, flags);
        Log("flags %u returns the block %d", flags, result == block);
        if (!(flags & 1)) ::operator delete(block, sizeof(T));
        undofx::LogLeft(allocations);
    });
}

} // namespace

DIFF_TEST(UIImage_CoverageOf, 0x742f8d)
{
    WindowServices services;
    uint64_t answers[3] = {};
    CompareSeeded(ctx, 100, 4000, [&](Rng &rng) {
        services.Reset(rng);
        auto *const image = reinterpret_cast<cIGZBuffer *>(&gWin.image[0]);
        const auto answer = gSide ? uint32_t(ui_image::CoverageOf(image))
                                  : ctx.Original<uint32_t(__cdecl *)(cIGZBuffer *)>(0x742f8d)(image);
        Log("format %u, %d by %d: %u, %d locks", gWin.image[0].format, gWin.image[0].bounds.right - gWin.image[0].bounds.left,
            gWin.image[0].bounds.bottom - gWin.image[0].bounds.top, answer, gWin.image[0].locks);
        if (answer < 3) ++answers[answer];
    });
    fuzz::RequireOccurred(ctx, "an opaque image", answers[0], 500);
    fuzz::RequireOccurred(ctx, "an image cut out", answers[1], 50);
    fuzz::RequireOccurred(ctx, "a translucent image", answers[2], 500);
}

DIFF_TEST(WinGenTransl_Constructor, 0x62a276) { CompareLife<Gen>(ctx, 0x62a276, 0x62a2ba); }
DIFF_TEST(WinGenTransl_Create, 0x62a328) { CompareCreate<Gen>(ctx, 0x62a328); }
// The destructor lets the image go.
DIFF_TEST(WinGenTransl_Destructor, 0x62a2ba)
{
    WindowServices services;
    CompareSeeded(ctx, 20, 300, [&](Rng &rng) {
        services.Reset(rng);
        Made<Gen> window(ctx, 0x62a276, 0x62a2ba);
        SetImage(rng, *window.Get());
    });
}
DIFF_TEST(WinGenTransl_SetBackImage, 0x62a3c5)
{
    WindowServices services;
    CompareSeeded(ctx, 200, 2000, [&](Rng &rng) {
        services.Reset(rng);
        Made<Gen> window(ctx, 0x62a276, 0x62a2ba);
        for (uint32_t n = 1 + rng.Below(4); n; --n) {
            SetImage(rng, *window.Get());
            LogContents(*window.Get());
        }
        SetImage(rng, *window.Get());
        FaceSlot<bool>(window.Get(), kFaceSetBackImage, 0, static_cast<FakeImage *>(nullptr));
    });
}
DIFF_TEST(WinGenTransl_SetFlag, 0x62a405)
{
    WindowServices services;
    uint64_t kept = 0;
    CompareSeeded(ctx, 50, 2000, [&](Rng &rng) {
        services.Reset(rng);
        Made<Gen> window(ctx, 0x62a276, 0x62a2ba);
        // The flags that only change the word.
        static constexpr uint32_t kFlags[] = {cGZWin::kFlagOwnBuffer, cGZWin::kFlagIgnoresMouse, cGZWin::kFlagEnabled,
                                              cGZWin::kFlagOwnBuffer | cGZWin::kFlagIgnoresMouse};
        if (rng.Chance(30)) window->mFlags |= cGZWin::kFlagOwnBuffer;
        for (uint32_t n = 1 + rng.Below(4); n; --n) {
            const uint32_t flag = rng.Pick(kFlags);
            const bool on = flag == cGZWin::kFlagEnabled || rng.Chance(60);
            const uint32_t value = (on ? 1u << rng.Below(8) : 0u) | (rng.Next() << 8); // a bool's byte
            const uint32_t answer = window.Slot<uint32_t>(kSetFlag, flag, value);
            Log("flag %#x %d answers %#x", flag, on, answer);
            kept += flag == cGZWin::kFlagOwnBuffer && on && !(answer & flag);
        }
        LogContents(*window.Get());
    });
    fuzz::RequireOccurred(ctx, "the buffer refused", kept, 300);
}

DIFF_TEST(WinFlatRectTransp_Constructor, 0x62a4e5) { CompareLife<Rect>(ctx, 0x62a4e5, 0x62a507); }
DIFF_TEST(WinFlatRectTransp_Destructor, 0x62a507) { CompareLife<Rect>(ctx, 0x62a4e5, 0x62a507); }
DIFF_TEST(WinFlatRectTransp_Create, 0x62a53e) { CompareCreate<Rect>(ctx, 0x62a53e); }
DIFF_TEST(WinFlatRectTransp_IsBufferPixelTransparent, 0x62a5be)
{
    WindowServices services;
    uint64_t covered = 0, open = 0;
    CompareSeeded(ctx, 200, 2000, [&](Rng &rng) {
        services.Reset(rng);
        Made<Rect> window(ctx, 0x62a4e5, 0x62a507);
        auto &children = window->mChildren->windows;
        for (int id = 0, count = int(rng.Below(5)); id < count; ++id) {
            children.push_back(reinterpret_cast<ifaces::cIGZWin *>(&gWin.child[id]));
        }
        window->mScreenArea[0] = int32_t(rng.Below(50)) - 10;
        window->mScreenArea[1] = int32_t(rng.Below(50)) - 10;
        const bool answer = window.Slot<bool>(kIsBufferPixelTransparent, int32_t(rng.Below(100)), int32_t(rng.Below(100)));
        Log("transparent %d, locked %u times", answer, window->mChildren->lockCount);
        if (!answer) ++covered;
        else open += !children.empty();
        children.clear(); // the destructor would destroy them
    });
    fuzz::RequireOccurred(ctx, "a child there", covered, 300);
    fuzz::RequireOccurred(ctx, "no child there", open, 300);
}
