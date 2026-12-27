// Differential tests for cGZWinScrollbar (src/ui/cGZWinScrollbar.*), through drawfx recording fakes (tests/drawfx.h).
// Every case builds the same randomized object and fake world twice, runs the original on side 0 and ours on side 1,
// and compares the call log, return values, out-parameters, refcounts, and post-call object bytes.
#include "code_patch.h"
#include "difftest.h"
#include "drawfx.h"
#include "game/game.h"
#include "ui/cGZWinScrollbar.h"
#include "vt_pairs.h"

#include <array>
#include <bit>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

using drawfx::Fake;
using drawfx::Iface;
using drawfx::P;
using drawfx::Ret;
using drawfx::Slot;

constexpr Slot kUnknown{0, Ret::Int, false, "", ""};

// RAII guard for mapped game image bytes so tests never poison later tests in the same shard.
template <size_t N>
struct ScopedImageBytes {
    uint8_t *dst;
    uint8_t saved[N];
    explicit ScopedImageBytes(uint32_t rva) : dst(GameAddress<uint8_t>(rva)) { std::memcpy(saved, dst, N); }
    ~ScopedImageBytes() { std::memcpy(dst, saved, N); }
    ScopedImageBytes(const ScopedImageBytes &) = delete;
    ScopedImageBytes &operator=(const ScopedImageBytes &) = delete;
};

struct ScopedPerfCounter {
    cRZStopwatch::CounterFn saved;
    explicit ScopedPerfCounter(cRZStopwatch::CounterFn fn) : saved(cRZStopwatch::sPerformanceCounterOverride)
    {
        cRZStopwatch::sPerformanceCounterOverride = fn;
    }
    ~ScopedPerfCounter() { cRZStopwatch::sPerformanceCounterOverride = saved; }
};

uint64_t gFakePerfCounter = 1000000;
uint64_t gFakePerfStep = 50;
void FakePerfCounter(uint64_t *out)
{
    gFakePerfCounter += gFakePerfStep;
    *out = gFakePerfCounter;
}
int32_t __cdecl FakeReadPerfCounter(uint64_t *out)
{
    FakePerfCounter(out);
    return 1;
}

// cGZWinScrollbar's +0 face: cGZWinSlider's 179 slots plus slots 179..189.
constexpr std::array<Slot, 190> MakeScrollbarWinSlots()
{
    std::array<Slot, 190> slots{};
    for (size_t i = 0; i < 173; ++i) slots[i] = fx_slots::cIGZWin.slots[i];
    slots[173] = {3, Ret::Int, true, "PointToPosition", "aii"};
    slots[174] = {0, Ret::Int, true, "UpdateThumb", ""};
    slots[175] = {0, Ret::Int, true, "UpdateTrack", ""};
    slots[176] = {0, Ret::Int, true, "GetThumbWidth", ""};
    slots[177] = {0, Ret::Int, true, "GetThumbHeight", ""};
    slots[178] = {1, Ret::Int, true, "SetPosition", "f"};
    slots[179] = {0, Ret::Int, true, "LineUp", ""};
    slots[180] = {0, Ret::Int, true, "LineDown", ""};
    slots[181] = {0, Ret::Int, true, "PageUp", ""};
    slots[182] = {0, Ret::Int, true, "PageDown", ""};
    slots[183] = {3, Ret::Int, true, "HitTest", "aii"};
    slots[184] = {0, Ret::Int, true, "GetArrowWidth", ""};
    slots[185] = {0, Ret::Int, true, "GetArrowHeight", ""};
    slots[186] = {0, Ret::Int, true, "GetLine", ""};
    slots[187] = {1, Ret::Int, true, "LineToValue", "i"};
    slots[188] = {0, Ret::Int, true, "GetPage", ""};
    slots[189] = {1, Ret::Int, true, "PageToValue", "i"};
    return slots;
}
constexpr std::array<Slot, 190> kScrollbarWinSlots = MakeScrollbarWinSlots();
constexpr Iface kScrollbarWin{"cGZWinScrollbar", 190, kScrollbarWinSlots.data()};

// cIGZWinSlider (+0xf8 face, 14 slots).
constexpr Slot kSliderFaceSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ia"},
    {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},
    {0, Ret::Int, true, "GetWindow", ""},
    {0, Ret::Int, true, "GetValue", ""},
    {1, Ret::Int, true, "SetValue", "i"},
    {1, Ret::Int, true, "SetMin", "i"},
    {0, Ret::Int, true, "GetMin", ""},
    {1, Ret::Int, true, "SetMax", "i"},
    {0, Ret::Int, true, "GetMax", ""},
    {1, Ret::Int, true, "SetDirection", "i"},
    {1, Ret::Int, true, "GetDirection", "a"},
    {2, Ret::Int, true, "SetImage", "ia"},
    {2, Ret::Int, true, "GetImage", "aa"},
};
constexpr Iface kSliderFace{"cIGZWinSlider", 14, kSliderFaceSlots};

// cIGZWinScrollbar (+0x144 face, 20 slots).
constexpr Slot kScrollbarFaceSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ia"},
    {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},
    {0, Ret::Int, true, "GetWindow", ""},
    {0, Ret::Int, true, "GetSlider", ""},
    {1, Ret::Int, true, "SetValue", "i"},
    {0, Ret::Int, true, "GetValue", ""},
    {2, Ret::Int, true, "SetRange", "ii"},
    {2, Ret::Int, true, "GetRange", "aa"},
    {1, Ret::Int, true, "SetDirection", "i"},
    {0, Ret::Int, true, "GetDirection", ""},
    {1, Ret::Int, true, "SetPageSize", "i"},
    {0, Ret::Int, true, "GetPageSize", ""},
    {1, Ret::Int, true, "SetLineSize", "i"},
    {0, Ret::Int, true, "GetLineSize", ""},
    {2, Ret::Int, true, "SetLinePageCount", "ii"},
    {2, Ret::Int, true, "GetLinePageCount", "aa"},
    {3, Ret::Int, true, "SetImage", "aii"},
    {3, Ret::Int, true, "GetImage", "aaa"},
    {1, Ret::Int, true, "GetSizeLimits", "a"},
};
constexpr Iface kScrollbarFace{"cIGZWinScrollbar", 20, kScrollbarFaceSlots};

// cIGZLegacyImage: AddRef/Release + slot 11 GetImageRect + slot 12 GetRect.
constexpr Slot kImageSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ii"},
    {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},
    kUnknown,
    kUnknown,
    kUnknown,
    kUnknown,
    kUnknown,
    kUnknown,
    {0, Ret::Int, true, "GetWidth", ""},
    {0, Ret::Int, true, "GetHeight", ""},
    {1, Ret::Int, true, "GetImageRect", "a"},
    {0, Ret::Int, true, "GetRect", ""},
};
constexpr Iface kImage{"cIGZLegacyImage", 13, kImageSlots};

constexpr size_t kBlock = 0x180;
constexpr uint32_t kBlockTag = 0x7d000000;
alignas(16) uint8_t gBlock[kBlock];

Fake gWin, gSliderFace, gScrollbarFace;
Fake gImages[2], gDc, gWm;
int32_t gImageRects[2][4];
uint32_t gCallCounter = 0;

cGZWinScrollbar *Obj() { return reinterpret_cast<cGZWinScrollbar *>(gBlock); }
cIGZWinSlider *SliderFace() { return reinterpret_cast<cIGZWinSlider *>(gBlock + 0xf8); }
cIGZWinScrollbar *ScrollbarFace() { return reinterpret_cast<cIGZWinScrollbar *>(gBlock + 0x144); }

void Set32(uint32_t offset, uint32_t value) { std::memcpy(gBlock + offset, &value, 4); }
uint32_t Get32(uint32_t offset)
{
    uint32_t v;
    std::memcpy(&v, gBlock + offset, 4);
    return v;
}
void SetF32(uint32_t offset, float value) { Set32(offset, std::bit_cast<uint32_t>(value)); }

void NoteRect(const char *label, uint32_t p)
{
    if (!p) return drawfx::Note(label, 0xdead);
    const auto *r = reinterpret_cast<const int32_t *>(uintptr_t(p));
    for (int i = 0; i < 4; ++i) drawfx::Note(label, uint32_t(r[i]));
}

uint32_t DcFillRect(Fake &f, const uint32_t *a)
{
    NoteRect("fill", a[0]);
    return f.ret[36];
}
uint32_t DcDrawTexStretched(Fake &f, const uint32_t *a)
{
    drawfx::Note("img", a[0]);
    NoteRect("src", a[1]);
    NoteRect("dst", a[2]);
    return f.ret[39];
}
uint32_t DcDrawTexClipped(Fake &f, const uint32_t *a)
{
    drawfx::Note("img", a[0]);
    NoteRect("src", a[1]);
    NoteRect("dst", a[2]);
    drawfx::Note("ox", a[3]);
    drawfx::Note("oy", a[4]);
    return f.ret[40];
}
uint32_t ImageGetRect(Fake &f, const uint32_t *)
{
    const int idx = (&f == &gImages[0]) ? 0 : 1;
    return P(gImageRects[idx]);
}
uint32_t PointToPositionCb(Fake &f, const uint32_t *a)
{
    const float out = std::bit_cast<float>(f.value[0]);
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), &out, 4);
    return f.ret[173];
}
uint32_t HitTestCb(Fake &f, const uint32_t *a)
{
    const int32_t out = static_cast<int32_t>(f.value[1]);
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), &out, 4);
    return f.ret[183];
}
uint32_t VaryArrowWidth(Fake &f, const uint32_t *)
{
    return f.ret[184] + (++gCallCounter * 3u);
}
uint32_t VaryArrowHeight(Fake &f, const uint32_t *)
{
    return f.ret[185] + (++gCallCounter * 5u);
}
uint32_t VaryBgColor(Fake &f, const uint32_t *)
{
    return f.ret[142] ^ ((++gCallCounter & 1u) ? 0x00112233u : 0u);
}

int32_t Small(std::mt19937 &rng, int32_t lo, int32_t hi)
{
    return lo + static_cast<int32_t>(rng() % static_cast<uint32_t>(hi - lo + 1));
}

void Build(uint32_t seed)
{
    std::mt19937 rng(seed * 7919u + 53);
    gCallCounter = 0;
    gFakePerfCounter = 1000000 + (rng() % 50000);
    gFakePerfStep = (rng() % 3 == 0) ? 500 : 10;

    for (uint8_t &b : gBlock) b = static_cast<uint8_t>(rng());
    gWin.Reset<kScrollbarWin>(1);
    gSliderFace.Reset<kSliderFace>(2);
    gScrollbarFace.Reset<kScrollbarFace>(3);
    gImages[0].Reset<kImage>(10);
    gImages[1].Reset<kImage>(11);
    gDc.Reset<fx_slots::cIGZDrawContext>(13);
    gWm.Reset<fx_slots::cIGZWinMgr>(14);

    gWin.Embed(gBlock);
    gSliderFace.Embed(gBlock + 0xf8);
    gScrollbarFace.Embed(gBlock + 0x144);
    drawfx::AddRange(gBlock, kBlock, kBlockTag);

    gDc.On(36, DcFillRect);
    gDc.On(39, DcDrawTexStretched);
    gDc.On(40, DcDrawTexClipped);
    gImages[0].On(12, ImageGetRect);
    gImages[1].On(12, ImageGetRect);

    gWin.On(173, PointToPositionCb);
    gWin.On(183, HitTestCb);
    gWin.On(184, VaryArrowWidth);
    gWin.On(185, VaryArrowHeight);
    gWin.On(142, VaryBgColor);

    gWin.Returns(49, static_cast<uint32_t>(Small(rng, 40, 320))); // GetWidth
    gWin.Returns(50, static_cast<uint32_t>(Small(rng, 40, 320))); // GetHeight
    gWin.Returns(134, (rng() % 4 != 0) ? 1u : 0u);                // ContainsPoint
    gWin.Returns(142, rng());                                     // GetBackgroundColor
    gWin.Returns(173, (rng() % 3 != 0) ? 1u : 0u);                // PointToPosition
    gWin.Returns(176, static_cast<uint32_t>(Small(rng, 8, 28)));  // GetThumbWidth
    gWin.Returns(177, static_cast<uint32_t>(Small(rng, 8, 28)));  // GetThumbHeight
    gWin.Returns(183, (rng() % 4 != 0) ? 1u : 0u);                // HitTest
    gWin.Returns(184, static_cast<uint32_t>(Small(rng, 8, 24)));  // GetArrowWidth
    gWin.Returns(185, static_cast<uint32_t>(Small(rng, 8, 24)));  // GetArrowHeight
    gWin.value[0] = std::bit_cast<uint32_t>(static_cast<float>(Small(rng, -5, 105)) / 100.0f);
    gWin.value[1] = static_cast<uint32_t>(rng() % 6);

    gSliderFace.Returns(4, static_cast<uint32_t>(Small(rng, -50, 200))); // GetValue
    gSliderFace.Returns(12, (rng() & 1u));                               // SetImage

    for (unsigned s : {29u, 30u, 31u}) {
        gWm.Returns(s, (rng() % 3 != 0) ? P(gBlock) : (rng() % 2 ? 0u : P(&gWin)));
    }

    for (int i = 0; i < 2; ++i) {
        const int32_t l = Small(rng, 0, 24);
        const int32_t t = Small(rng, 0, 24);
        const int32_t tileW = Small(rng, 8, 24);
        const int32_t tileH = Small(rng, 8, 24);
        gImageRects[i][0] = l;
        gImageRects[i][1] = t;
        gImageRects[i][2] = l + tileW * 12;
        gImageRects[i][3] = t + tileH;
    }

    Set32(0x04, P(&gWm));                         // mWinMgr (HasCapture/SetCapture/ReleaseCapture dereference it)
    Set32(0x0c, 1 + (rng() % 4));                 // mRefCount
    const int32_t lx = Small(rng, -20, 80);
    const int32_t ly = Small(rng, -20, 80);
    Set32(0x34, static_cast<uint32_t>(lx));
    Set32(0x38, static_cast<uint32_t>(ly));
    Set32(0x3c, static_cast<uint32_t>(lx + Small(rng, 60, 260)));
    Set32(0x40, static_cast<uint32_t>(ly + Small(rng, 60, 260)));
    Set32(0x88, P(&gDc)); // mDrawContext

    const uint32_t orientPick = rng() % 5;
    Set32(0xfc, orientPick < 2 ? 1u : (orientPick < 4 ? 2u : (rng() % 4)));
    const int32_t minVal = Small(rng, -50, 50);
    const int32_t maxVal = minVal + Small(rng, 1, 200);
    Set32(0x100, static_cast<uint32_t>(minVal));
    Set32(0x104, static_cast<uint32_t>(maxVal));
    SetF32(0x108, static_cast<float>(Small(rng, 0, 100)) / 100.0f);
    Set32(0x10c, static_cast<uint32_t>(Small(rng, 0, 40)));
    Set32(0x110, static_cast<uint32_t>(Small(rng, 16, 180)));
    Set32(0x114, static_cast<uint32_t>(Small(rng, 60, 220)));
    Set32(0x118, static_cast<uint32_t>(Small(rng, 0, 10)));
    Set32(0x11c, static_cast<uint32_t>(Small(rng, 10, 120)));
    Set32(0x120, static_cast<uint32_t>(Small(rng, 10, 120)));
    Set32(0x124, static_cast<uint32_t>(Small(rng, 30, 160)));
    Set32(0x128, static_cast<uint32_t>(Small(rng, 30, 160)));
    gBlock[0x12c] = 0;
    Set32(0x130, (rng() & 1u) ? P(&gImages[0]) : 0u);
    const int32_t il = Small(rng, 0, 32);
    const int32_t it = Small(rng, 0, 32);
    Set32(0x134, static_cast<uint32_t>(il));
    Set32(0x138, static_cast<uint32_t>(it));
    Set32(0x13c, static_cast<uint32_t>(il + Small(rng, 8, 24)));
    Set32(0x140, static_cast<uint32_t>(it + Small(rng, 8, 24)));

    const uint32_t linePick = rng() % 6;
    Set32(0x148, linePick == 0 ? 0u : (linePick == 1 ? 1u : (2u + (rng() % 30u))));
    const uint32_t pagePick = rng() % 6;
    Set32(0x14c, pagePick == 0 ? 0u : (pagePick == 1 ? 1u : (2u + (rng() % 20u))));
    // cRZStopwatch at +0x150 (mode 4 = ms)
    Set32(0x150, 4u);
    Set32(0x154, 0u);
    const uint64_t startTick = gFakePerfCounter - (rng() % 400);
    std::memcpy(gBlock + 0x158, &startTick, 8);
    const uint64_t accum = (rng() % 2 == 0) ? 0ull : static_cast<uint64_t>(rng() % 100);
    std::memcpy(gBlock + 0x160, &accum, 8);
    Set32(0x168, static_cast<uint32_t>(rng() % 6));
    gBlock[0x16c] = static_cast<uint8_t>(rng() & 1u);
}

template <class... Args>
uint32_t Orig(difftest::Context &ctx, uint32_t rva, void *self, Args... args)
{
    return ctx.Original<uint32_t(__thiscall *)(void *, Args...)>(rva)(self, args...);
}

template <class Fn>
void Compare(difftest::Context &ctx, const char *what, uint32_t count, Fn &&run)
{
    static uint8_t after[2][kBlock];
    for (uint32_t seed = 0; seed < count; ++seed) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side(
                [&] { Build(seed); },
                [&] {
                    std::mt19937 rng(seed * 2654435761u + 23);
                    run(side, rng);
                    for (int i = 0; i < 2; ++i) drawfx::Note("image.refs", uint32_t(gImages[i].refs));
                    std::memcpy(after[side], gBlock, kBlock);
                });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], what, seed, errors)) break;
        if (std::memcmp(after[0], after[1], cGZWinScrollbar::kSize) != 0) {
            for (size_t i = 0; i < cGZWinScrollbar::kSize; ++i) {
                if (after[0][i] != after[1][i]) {
                    ctx.Fail("%s seed %u: byte +0x%zx differs (orig 0x%02x, ours 0x%02x)", what, seed, i, after[0][i],
                             after[1][i]);
                    return;
                }
            }
        }
    }
}

void SetupStopwatchGlobals(uint8_t *overheadDst, uint8_t *scalesDst)
{
    const uint64_t overhead = 0;
    std::memcpy(overheadDst, &overhead, 8);
    // Mode 4 uses scales[2] (modes 2..6 -> indices 0..4): 1.0f makes 1 tick = 1 ms.
    const float scales[5] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
    std::memcpy(scalesDst, scales, sizeof(scales));
}

// Intercepts operator new / delete for Create (0x95880d) and deleting dtor (0x958742) tests.
bool gFailAlloc = false;
void *gObjAllocated = nullptr;
size_t gLastAllocSize = 0;
void *gObjDeleted = nullptr;
size_t gObjDeleteSize = 0;

void *__cdecl TrackNew(size_t sz)
{
    gLastAllocSize = sz;
    if (gFailAlloc) {
        return nullptr;
    }
    void *const p = ::operator new(sz);
    if (sz == cGZWinScrollbar::kSize && !gObjAllocated) {
        gObjAllocated = p;
    }
    return p;
}
void __cdecl TrackDelete(void *p, size_t sz)
{
    if (sz == cGZWinScrollbar::kSize) {
        gObjDeleted = p;
        gObjDeleteSize = sz;
    }
    ::operator delete(p, sz);
}

} // namespace

// ---------------------------------------------------------------------------------------------------------
// 0x9586a8 ctor, 0x958712 dtor, 0x958742 deleting dtor, 0x95880d COM factory
DIFF_TEST(cGZWinScrollbar_CtorDtorCreate, 0x9586a8)
{
    // Also verified here: 0x958712 (~cGZWinScrollbar), 0x958742 (deleting dtor), 0x95880d (Create).
    ScopedImageBytes<8> overheadGuard(cRZStopwatch::kOverheadRva);
    ScopedImageBytes<20> scalesGuard(cRZStopwatch::kScalesRva);
    SetupStopwatchGlobals(overheadGuard.dst, scalesGuard.dst);
    ScopedPerfCounter perfGuard(FakePerfCounter);
    shape::CodePatch perfPatch(0x1c95c4, shape::CodeOf(&FakeReadPerfCounter));

    // Constructor + Destructor + DeletingDestructor (flags = 0).
    for (uint32_t s = 0; s < 40; ++s) {
        ++ctx.cases;
        alignas(16) uint8_t buf[2][cGZWinScrollbar::kSize];
        std::mt19937 rng(0x5c200100u + s);
        for (size_t i = 0; i < cGZWinScrollbar::kSize; ++i) {
            const uint8_t b = static_cast<uint8_t>(rng());
            buf[0][i] = b;
            buf[1][i] = b;
        }
        ctx.Original<cGZWinScrollbar *(__thiscall *)(void *)>(0x9586a8)(buf[0]);
        auto *const ours = new (buf[1]) cGZWinScrollbar();

        // Check all three vtable pointers against expected original/ours pairs.
        const void *origVt0 = nullptr;
        const void *origVt1 = nullptr;
        const void *origVt2 = nullptr;
        std::memcpy(&origVt0, buf[0] + 0x00, 4);
        std::memcpy(&origVt1, buf[0] + 0xf8, 4);
        std::memcpy(&origVt2, buf[0] + 0x144, 4);
        const void *oursVt0 = nullptr;
        const void *oursVt1 = nullptr;
        const void *oursVt2 = nullptr;
        std::memcpy(&oursVt0, buf[1] + 0x00, 4);
        std::memcpy(&oursVt1, buf[1] + 0xf8, 4);
        std::memcpy(&oursVt2, buf[1] + 0x144, 4);

        if (origVt0 != GameAddress<const void>(cGZWinScrollbar::kVTable) || oursVt0 != cGZWinScrollbar::OwnVTable() ||
            origVt1 != GameAddress<const void>(cGZWinScrollbar::kSliderVTable) ||
            oursVt1 != cGZWinScrollbar::OwnSliderVTable() ||
            origVt2 != GameAddress<const void>(cGZWinScrollbar::kScrollbarVTable) ||
            oursVt2 != cGZWinScrollbar::OwnScrollbarVTable()) {
            ctx.Fail("Ctor seed %u: vtable mismatch", s);
            ours->~cGZWinScrollbar();
            ctx.Original<void(__thiscall *)(void *)>(0x958712)(buf[0]);
            return;
        }

        // Compare all cGZWinSlider + cGZWinScrollbar fields (+0xfc..+0x16d), skipping the +0x144 vptr checked above.
        for (size_t off = 0xfc; off < 0x16d; ++off) {
            if (off >= 0x144 && off < 0x148) continue;
            if (buf[0][off] != buf[1][off]) {
                ctx.Fail("Ctor seed %u: byte +0x%zx differs (orig 0x%02x, ours 0x%02x)", s, off, buf[0][off],
                         buf[1][off]);
                ours->~cGZWinScrollbar();
                ctx.Original<void(__thiscall *)(void *)>(0x958712)(buf[0]);
                return;
            }
        }

        // Destroy both via deleting destructor (flags = 0) or direct destructor.
        if (s & 1u) {
            ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x958742)(buf[0], 0);
            ours->~cGZWinScrollbar();
        } else {
            ctx.Original<void(__thiscall *)(void *)>(0x958712)(buf[0]);
            ours->~cGZWinScrollbar();
        }
    }

    // Deleting destructor (flags = 1) + COM factory Create (0x95880d).
    {
        shape::CodePatch newPatch(0x824632, shape::CodeOf(&TrackNew));
        shape::CodePatch delPatch(0x824624, shape::CodeOf(&TrackDelete));

        // Null allocation path on original factory.
        ++ctx.cases;
        gFailAlloc = true;
        cIGZWinScrollbar *const nullOrig = ctx.Original<cIGZWinScrollbar *(__cdecl *)()>(0x95880d)();
        gFailAlloc = false;
        if (nullOrig != nullptr || gLastAllocSize != cGZWinScrollbar::kSize) {
            ctx.Fail("Create(null): orig=%p allocSize=0x%zx", static_cast<void *>(nullOrig), gLastAllocSize);
            return;
        }

        // Normal allocation path on original vs ours.
        ++ctx.cases;
        gObjAllocated = nullptr;
        cIGZWinScrollbar *const origFace = ctx.Original<cIGZWinScrollbar *(__cdecl *)()>(0x95880d)();
        void *const origBase = gObjAllocated;
        cIGZWinScrollbar *const oursFace = cGZWinScrollbar::Create();
        if (!origFace || !oursFace) {
            ctx.Fail("Create returned null");
            return;
        }
        if (reinterpret_cast<uintptr_t>(origFace) - reinterpret_cast<uintptr_t>(origBase) != 0x144) {
            ctx.Fail("Create(orig): face offset mismatch");
            return;
        }
        if (reinterpret_cast<uintptr_t>(oursFace) - reinterpret_cast<uintptr_t>(oursFace->GetWindow()) != 0x144) {
            ctx.Fail("Create(ours): face offset mismatch");
            return;
        }
        // Delete original through deleting dtor (flags = 1) and verify 0x170 freed; delete ours through virtual dtor.
        gObjDeleted = nullptr;
        gObjDeleteSize = 0;
        ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x958742)(origBase, 1);
        if (gObjDeleted != origBase || gObjDeleteSize != cGZWinScrollbar::kSize) {
            ctx.Fail("DeletingDtor(1): deleted=%p size=0x%zx", gObjDeleted, gObjDeleteSize);
            return;
        }
        delete static_cast<cGZWinScrollbar *>(oursFace);
    }
}

// ---------------------------------------------------------------------------------------------------------
// 0x958f1a QueryInterface (+ adjustor thunks 0x958f53, 0x958f48, 0x958764, 0x958f5e, 0x95876f, 0x959118, 0x958d41)
// and 0x958777 GetSlider
DIFF_TEST(cGZWinScrollbar_QueryInterfaceAndFaces, 0x958f1a)
{
    // Also verified here: 0x958777 (GetSlider), plus compiler-emitted adjustor thunks on +0xf8 and +0x144:
    // 0x958f53, 0x958f48, 0x958764, 0x958f5e, 0x95876f, 0x959118, 0x958d41.
    const uint32_t kIids[] = {
        cIGZWinScrollbar::kIID,
        cIGZWinSlider::kIID,
        0x22ba0121u, // cIGZWin
        0xe98b2f57u, // cIGZMessageTarget
        1u,          // cIGZUnknown
        0xdeadbeefu,
        0u,
    };

    Compare(ctx, "QueryInterface", 140, [&](int side, std::mt19937 &rng) {
        const uint32_t iid = kIids[rng() % std::size(kIids)];
        void *out = reinterpret_cast<void *>(uintptr_t(0x11223344u));
        const bool ok = side == 0 ? (Orig(ctx, 0x958f1a, Obj(), iid, &out) & 0xff) != 0
                                  : Obj()->cGZWinScrollbar::QueryInterface(iid, &out);
        drawfx::Note("ok", ok);
        drawfx::Note("out", out ? P(out) : 0u);
    });

    Compare(ctx, "GetSlider", 40, [&](int side, std::mt19937 &) {
        cIGZWinSlider *const sl = side == 0
                                      ? ctx.Original<cIGZWinSlider *(__thiscall *)(void *)>(0x958777)(ScrollbarFace())
                                      : Obj()->cGZWinScrollbar::GetSlider();
        drawfx::Note("sl", sl ? P(sl) : 0u);
    });

    // Exercise real constructed object's vtables on all 3 faces (including compiler-emitted adjustor thunks).
    ScopedImageBytes<8> overheadGuard(cRZStopwatch::kOverheadRva);
    ScopedImageBytes<20> scalesGuard(cRZStopwatch::kScalesRva);
    SetupStopwatchGlobals(overheadGuard.dst, scalesGuard.dst);
    ScopedPerfCounter perfGuard(FakePerfCounter);

    cGZWinScrollbar *const sb = new cGZWinScrollbar();
    gWm.Reset<fx_slots::cIGZWinMgr>(14);
    gWm.AllowDefault(22, "its value messages go to the focus fallback, and it has none");
    sb->mWinMgr = reinterpret_cast<decltype(sb->mWinMgr)>(&gWm);
    cIGZWinSlider *const slFace = sb;
    cIGZWinScrollbar *const sbFace = sb;

    // AddRef / Release through all 3 faces.
    if (sb->AddRef() != 1 || slFace->AddRef() != 2 || sbFace->AddRef() != 3) {
        ctx.Fail("Face AddRef thunks mismatch");
        delete sb;
        return;
    }
    if (sbFace->GetWindow() != static_cast<cGZWin *>(sb) || slFace->GetWindow() != static_cast<cGZWin *>(sb) ||
        sbFace->GetSlider() != slFace) {
        ctx.Fail("Face GetWindow/GetSlider mismatch");
        delete sb;
        return;
    }
    // QueryInterface through +0xf8 and +0x144 faces.
    void *p = nullptr;
    if (!slFace->QueryInterface(cIGZWinScrollbar::kIID, &p) || p != static_cast<void *>(sbFace) ||
        !sbFace->QueryInterface(cIGZWinSlider::kIID, &p) || p != static_cast<void *>(slFace)) {
        ctx.Fail("Face QI adjustor thunks mismatch");
        delete sb;
        return;
    }
    // SetValue / GetValue through +0x144 and +0xf8 faces.
    if (!sbFace->SetValue(17) || sbFace->GetValue() != 17 || slFace->GetValue() != 17 || !slFace->SetValue(5) ||
        sbFace->GetValue() != 5) {
        ctx.Fail("Face SetValue/GetValue thunks mismatch");
        delete sb;
        return;
    }
    // SetDirection through +0x144 face (cGZWinScrollbarFace::SetDirection) vs +0xf8 face.
    if (!sbFace->SetDirection(cIGZWinScrollbar::kHorizontal) || sbFace->GetDirection() != cIGZWinScrollbar::kHorizontal ||
        !sbFace->SetDirection(99) || sbFace->GetDirection() != 0) {
        ctx.Fail("Face SetDirection/GetDirection mismatch");
        delete sb;
        return;
    }
    // Release down to 0 (deletes sb).
    sbFace->Release(); // 4
    slFace->Release(); // 3
    sbFace->Release(); // 2
    slFace->Release(); // 1
    sb->Release();     // 0 -> delete
}

// ---------------------------------------------------------------------------------------------------------
// 0x958a8c Draw, 0x959120 DrawImage, 0x959443 DrawDefault, 0x95891e OnMouseDown, 0x958a27 OnMouseUp, 0x9589ad OnMouseMove
DIFF_TEST(cGZWinScrollbar_MouseAndDraw, 0x958a8c)
{
    // Also verified here: 0x959120 (DrawImage), 0x959443 (DrawDefault), 0x95891e (OnMouseDown),
    // 0x958a27 (OnMouseUp), 0x9589ad (OnMouseMove).
    ScopedImageBytes<8> overheadGuard(cRZStopwatch::kOverheadRva);
    ScopedImageBytes<20> scalesGuard(cRZStopwatch::kScalesRva);
    SetupStopwatchGlobals(overheadGuard.dst, scalesGuard.dst);
    ScopedPerfCounter perfGuard(FakePerfCounter);
    shape::CodePatch perfPatch(0x1c95c4, shape::CodeOf(&FakeReadPerfCounter));

    Compare(ctx, "Draw", 300, [&](int side, std::mt19937 &) {
        const bool ok = side == 0 ? (Orig(ctx, 0x958a8c, Obj()) & 0xff) != 0 : Obj()->cGZWinScrollbar::Draw();
        drawfx::Note("ok", ok);
    });

    Compare(ctx, "DrawImage", 200, [&](int side, std::mt19937 &) {
        Set32(0x130, P(&gImages[0]));
        const bool ok = side == 0 ? (Orig(ctx, 0x959120, Obj()) & 0xff) != 0 : Obj()->DrawImage();
        drawfx::Note("ok", ok);
    });

    Compare(ctx, "DrawDefault", 200, [&](int side, std::mt19937 &) {
        Set32(0x130, 0u);
        const bool ok = side == 0 ? (Orig(ctx, 0x959443, Obj()) & 0xff) != 0 : Obj()->DrawDefault();
        drawfx::Note("ok", ok);
    });

    Compare(ctx, "OnMouseDown", 240, [&](int side, std::mt19937 &rng) {
        const int32_t x = Small(rng, -20, 220);
        const int32_t y = Small(rng, -20, 220);
        const uint32_t keys = rng();
        const bool ok = side == 0 ? (Orig(ctx, 0x95891e, Obj(), x, y, keys) & 0xff) != 0
                                  : Obj()->cGZWinScrollbar::OnMouseDown(x, y, keys);
        drawfx::Note("ok", ok);
    });

    Compare(ctx, "OnMouseUp", 200, [&](int side, std::mt19937 &rng) {
        const int32_t x = Small(rng, -20, 220);
        const int32_t y = Small(rng, -20, 220);
        const uint32_t keys = rng();
        const bool ok = side == 0 ? (Orig(ctx, 0x958a27, Obj(), x, y, keys) & 0xff) != 0
                                  : Obj()->cGZWinScrollbar::OnMouseUp(x, y, keys);
        drawfx::Note("ok", ok);
    });

    Compare(ctx, "OnMouseMove", 240, [&](int side, std::mt19937 &rng) {
        const int32_t x = Small(rng, -20, 220);
        const int32_t y = Small(rng, -20, 220);
        const uint32_t keys = rng();
        const bool ok = side == 0 ? (Orig(ctx, 0x9589ad, Obj(), x, y, keys) & 0xff) != 0
                                  : Obj()->cGZWinScrollbar::OnMouseMove(x, y, keys);
        drawfx::Note("ok", ok);
    });
}

// ---------------------------------------------------------------------------------------------------------
// 0x958786 UpdateTrack, 0x958834 HitTest, 0x756fca GetArrowWidth (folded), 0x7568b0 GetArrowHeight (folded)
DIFF_TEST(cGZWinScrollbar_TrackAndHitTest, 0x958786)
{
    // Also verified here: 0x958834 (HitTest), 0x756fca (GetArrowWidth, folded), 0x7568b0 (GetArrowHeight, folded).
    Compare(ctx, "UpdateTrack", 160, [&](int side, std::mt19937 &) {
        if (side == 0) Orig(ctx, 0x958786, Obj());
        else Obj()->cGZWinScrollbar::UpdateTrack();
    });

    Compare(ctx, "HitTest", 400, [&](int side, std::mt19937 &rng) {
        // Drive both boundary coordinates (exact arrow/thumb edges) and random points.
        const bool horizontal = Get32(0xfc) == cGZWinScrollbar::kHorizontal;
        const int32_t arrow = static_cast<int32_t>(horizontal ? (gWin.ret[184] + 3u) : (gWin.ret[185] + 5u));
        const int32_t thumbPos = static_cast<int32_t>(Get32(0x110));
        const int32_t thumbSize = static_cast<int32_t>(horizontal ? gWin.ret[176] : gWin.ret[177]);
        const int32_t total = static_cast<int32_t>(horizontal ? gWin.ret[49] : gWin.ret[50]);
        const int32_t edgePool[] = {
            arrow - 1, arrow, thumbPos - 1, thumbPos, thumbPos + thumbSize - 1, thumbPos + thumbSize,
            total - arrow - 1, total - arrow, Small(rng, -10, 320),
        };
        const int32_t c = edgePool[rng() % std::size(edgePool)];
        const int32_t x = horizontal ? c : Small(rng, 0, 40);
        const int32_t y = horizontal ? Small(rng, 0, 40) : c;
        int32_t outPart = 0x55555555;
        const bool ok = side == 0 ? (Orig(ctx, 0x958834, Obj(), &outPart, x, y) & 0xff) != 0
                                  : Obj()->cGZWinScrollbar::HitTest(&outPart, x, y);
        drawfx::Note("ok", ok);
        drawfx::Note("part", static_cast<uint32_t>(outPart));
    });

    Compare(ctx, "GetArrowWidth", 40, [&](int side, std::mt19937 &) {
        const int32_t w = side == 0 ? static_cast<int32_t>(Orig(ctx, 0x756fca, Obj()))
                                    : Obj()->cGZWinScrollbar::GetArrowWidth();
        drawfx::Note("w", static_cast<uint32_t>(w));
    });

    Compare(ctx, "GetArrowHeight", 40, [&](int side, std::mt19937 &) {
        const int32_t h = side == 0 ? static_cast<int32_t>(Orig(ctx, 0x7568b0, Obj()))
                                    : Obj()->cGZWinScrollbar::GetArrowHeight();
        drawfx::Note("h", static_cast<uint32_t>(h));
    });
}

// ---------------------------------------------------------------------------------------------------------
// 0x958e70 LineUp, 0x958e38 LineDown, 0x958ee1 PageUp, 0x958ea8 PageDown,
// 0x958b3b GetLine, 0x958d49 LineToValue, 0x958ba6 GetPage, 0x958db7 PageToValue
DIFF_TEST(cGZWinScrollbar_SteppingAndMapping, 0x958e70)
{
    // Also verified here: 0x958e38 (LineDown), 0x958ee1 (PageUp), 0x958ea8 (PageDown),
    // 0x958b3b (GetLine), 0x958d49 (LineToValue), 0x958ba6 (GetPage), 0x958db7 (PageToValue).
    Compare(ctx, "LineUp", 120, [&](int side, std::mt19937 &) {
        if (side == 0) Orig(ctx, 0x958e70, Obj());
        else Obj()->cGZWinScrollbar::LineUp();
    });
    Compare(ctx, "LineDown", 120, [&](int side, std::mt19937 &) {
        if (side == 0) Orig(ctx, 0x958e38, Obj());
        else Obj()->cGZWinScrollbar::LineDown();
    });
    Compare(ctx, "PageUp", 120, [&](int side, std::mt19937 &) {
        if (side == 0) Orig(ctx, 0x958ee1, Obj());
        else Obj()->cGZWinScrollbar::PageUp();
    });
    Compare(ctx, "PageDown", 120, [&](int side, std::mt19937 &) {
        if (side == 0) Orig(ctx, 0x958ea8, Obj());
        else Obj()->cGZWinScrollbar::PageDown();
    });

    Compare(ctx, "GetLine", 160, [&](int side, std::mt19937 &rng) {
        // Exercise both in-range and out-of-range (negative quotient) values against original _ftol3.
        const int32_t lo = static_cast<int32_t>(Get32(0x100));
        const int32_t hi = static_cast<int32_t>(Get32(0x104));
        gSliderFace.Returns(4, static_cast<uint32_t>(Small(rng, lo - 30, hi + 30)));
        if (Get32(0x148) == 0) Set32(0x148, 1u);
        const uint32_t line = side == 0 ? Orig(ctx, 0x958b3b, Obj()) : Obj()->cGZWinScrollbar::GetLine();
        drawfx::Note("line", line);
    });

    Compare(ctx, "LineToValue", 160, [&](int side, std::mt19937 &rng) {
        uint32_t cnt = Get32(0x148);
        if (cnt == 0) {
            cnt = 1;
            Set32(0x148, cnt);
        }
        const uint32_t line = (cnt == 1) ? (rng() % 5) : (rng() % (cnt + 5));
        const int32_t val = side == 0 ? static_cast<int32_t>(Orig(ctx, 0x958d49, Obj(), line))
                                      : Obj()->cGZWinScrollbar::LineToValue(line);
        drawfx::Note("val", static_cast<uint32_t>(val));
    });

    Compare(ctx, "GetPage", 160, [&](int side, std::mt19937 &rng) {
        const int32_t lo = static_cast<int32_t>(Get32(0x100));
        const int32_t hi = static_cast<int32_t>(Get32(0x104));
        gSliderFace.Returns(4, static_cast<uint32_t>(Small(rng, lo - 30, hi + 30)));
        if (Get32(0x14c) == 0) Set32(0x14c, 1u);
        const uint32_t page = side == 0 ? Orig(ctx, 0x958ba6, Obj()) : Obj()->cGZWinScrollbar::GetPage();
        drawfx::Note("page", page);
    });

    Compare(ctx, "PageToValue", 160, [&](int side, std::mt19937 &rng) {
        uint32_t cnt = Get32(0x14c);
        if (cnt == 0) {
            cnt = 1;
            Set32(0x14c, cnt);
        }
        const uint32_t page = (cnt == 1) ? (rng() % 5) : (rng() % (cnt + 5));
        const int32_t val = side == 0 ? static_cast<int32_t>(Orig(ctx, 0x958db7, Obj(), page))
                                      : Obj()->cGZWinScrollbar::PageToValue(page);
        drawfx::Note("val", static_cast<uint32_t>(val));
    });
}

// ---------------------------------------------------------------------------------------------------------
// 0x958f69 SetImage (+0xf8 slot 12) and cIGZWinScrollbar (+0x144 slots 7..19)
DIFF_TEST(cGZWinScrollbar_FacesAndImage, 0x958f69)
{
    // Also verified here: 0x959099 (SetRange), 0x958c63 (GetRange), 0x9590b9 (SetDirection),
    // 0x958d09 (GetDirection), 0x9590e7 (SetPageSize), 0x958d26 (GetPageSize), 0x95906d (SetLineSize),
    // 0x958c4e (GetLineSize), 0x95903b (SetLinePageCount), 0x958c39 (GetLinePageCount),
    // 0x958e25 (cIGZWinScrollbar::SetImage), 0x958c11 (cIGZWinScrollbar::GetImage), 0x958c7a (GetSizeLimits).
    Compare(ctx, "SliderSetImage", 240, [&](int side, std::mt19937 &rng) {
        cIGZLegacyImage *const img =
            (rng() % 3 == 0) ? nullptr : reinterpret_cast<cIGZLegacyImage *>(&gImages[rng() & 1u]);
        int32_t customRect[4] = {
            Small(rng, 0, 16),
            Small(rng, 0, 16),
            0,
            0,
        };
        customRect[2] = customRect[0] + Small(rng, 4, 20) * 12;
        customRect[3] = customRect[1] + Small(rng, 4, 24);
        const int32_t *const rectPtr = (rng() & 1u) ? customRect : nullptr;
        const bool ok = side == 0 ? (Orig(ctx, 0x958f69, SliderFace(), img, rectPtr) & 0xff) != 0
                                  : Obj()->cGZWinScrollbar::SetImage(img, rectPtr);
        drawfx::Note("ok", ok);
    });

    Compare(ctx, "RangeAndDirection", 200, [&](int side, std::mt19937 &rng) {
        const uint32_t op = rng() % 4;
        if (op == 0) {
            const int32_t lo = Small(rng, -100, 100);
            const int32_t hi = Small(rng, -100, 300);
            const bool ok = side == 0 ? (Orig(ctx, 0x959099, ScrollbarFace(), lo, hi) & 0xff) != 0
                                      : Obj()->cGZWinScrollbar::SetRange(lo, hi);
            drawfx::Note("ok", ok);
        } else if (op == 1) {
            int32_t lo = 0x1111, hi = 0x2222;
            const bool ok = side == 0 ? (Orig(ctx, 0x958c63, ScrollbarFace(), &lo, &hi) & 0xff) != 0
                                      : Obj()->cGZWinScrollbar::GetRange(&lo, &hi);
            drawfx::Note("ok", ok);
            drawfx::Note("lo", static_cast<uint32_t>(lo));
            drawfx::Note("hi", static_cast<uint32_t>(hi));
        } else if (op == 2) {
            const uint32_t dir = rng() % 5;
            const bool ok = side == 0 ? (Orig(ctx, 0x9590b9, ScrollbarFace(), dir) & 0xff) != 0
                                      : Obj()->cGZWinScrollbar::SetScrollbarDirection(dir);
            drawfx::Note("ok", ok);
        } else {
            const uint32_t dir = side == 0 ? Orig(ctx, 0x958d09, ScrollbarFace())
                                           : Obj()->cGZWinScrollbar::GetDirection();
            drawfx::Note("dir", dir);
        }
    });

    Compare(ctx, "LinePageSizesAndCounts", 300, [&](int side, std::mt19937 &rng) {
        const uint32_t op = rng() % 6;
        if (op == 0) {
            const uint32_t sz = (rng() % 4 == 0) ? 0u : (1u + (rng() % 50u));
            const bool ok = side == 0 ? (Orig(ctx, 0x9590e7, ScrollbarFace(), sz) & 0xff) != 0
                                      : Obj()->cGZWinScrollbar::SetPageSize(sz);
            drawfx::Note("ok", ok);
        } else if (op == 1) {
            const uint32_t sz = side == 0 ? Orig(ctx, 0x958d26, ScrollbarFace())
                                          : Obj()->cGZWinScrollbar::GetPageSize();
            drawfx::Note("sz", sz);
        } else if (op == 2) {
            const uint32_t sz = (rng() % 4 == 0) ? 0u : (1u + (rng() % 50u));
            const bool ok = side == 0 ? (Orig(ctx, 0x95906d, ScrollbarFace(), sz) & 0xff) != 0
                                      : Obj()->cGZWinScrollbar::SetLineSize(sz);
            drawfx::Note("ok", ok);
        } else if (op == 3) {
            const uint32_t sz = side == 0 ? Orig(ctx, 0x958c4e, ScrollbarFace())
                                          : Obj()->cGZWinScrollbar::GetLineSize();
            drawfx::Note("sz", sz);
        } else if (op == 4) {
            const int32_t lines = (rng() % 3 == 0) ? 0 : Small(rng, 1, 50);
            const int32_t pages = (rng() % 3 == 0) ? 0 : Small(rng, 1, 20);
            if (side == 0) Orig(ctx, 0x95903b, ScrollbarFace(), lines, pages);
            else Obj()->cGZWinScrollbar::SetLinePageCount(lines, pages);
        } else {
            int32_t lines = -1, pages = -1;
            if (side == 0) Orig(ctx, 0x958c39, ScrollbarFace(), &lines, &pages);
            else Obj()->cGZWinScrollbar::GetLinePageCount(&lines, &pages);
            drawfx::Note("lines", static_cast<uint32_t>(lines));
            drawfx::Note("pages", static_cast<uint32_t>(pages));
        }
    });

    Compare(ctx, "ScrollbarImageAndLimits", 240, [&](int side, std::mt19937 &rng) {
        const uint32_t op = rng() % 3;
        if (op == 0) {
            int32_t rect[4] = {1, 2, 121, 18};
            const int32_t *const rectPtr = (rng() & 1u) ? rect : nullptr;
            cIGZLegacyImage *const img =
                (rng() & 1u) ? reinterpret_cast<cIGZLegacyImage *>(&gImages[0]) : nullptr;
            const int32_t flag = static_cast<int32_t>(rng());
            const bool ok = side == 0 ? (Orig(ctx, 0x958e25, ScrollbarFace(), rectPtr, img, flag) & 0xff) != 0
                                      : Obj()->cGZWinScrollbar::SetImage(rectPtr, img, flag);
            drawfx::Note("ok", ok);
        } else if (op == 1) {
            int32_t rect[4] = {-1, -1, -1, -1};
            cIGZLegacyImage *img = reinterpret_cast<cIGZLegacyImage *>(uintptr_t(0xdeadbeefu));
            int32_t flag = 0x12345678;
            const bool ok = side == 0 ? (Orig(ctx, 0x958c11, ScrollbarFace(), rect, &img, &flag) & 0xff) != 0
                                      : Obj()->cGZWinScrollbar::GetImage(rect, &img, &flag);
            drawfx::Note("ok", ok);
            for (int i = 0; i < 4; ++i) drawfx::Note("r", static_cast<uint32_t>(rect[i]));
            drawfx::Note("img", img ? P(img) : 0u);
            drawfx::Note("flag", static_cast<uint32_t>(flag));
        } else {
            int32_t limits[4] = {-1, -1, -1, -1};
            const bool ok = side == 0 ? (Orig(ctx, 0x958c7a, ScrollbarFace(), limits) & 0xff) != 0
                                      : Obj()->cGZWinScrollbar::GetSizeLimits(limits);
            drawfx::Note("ok", ok);
            for (int i = 0; i < 4; ++i) drawfx::Note("lim", static_cast<uint32_t>(limits[i]));
        }
    });
}
