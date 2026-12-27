// Differential tests for cGZWinSlider (src/ui/cGZWinSlider.*), through drawfx recording fakes (tests/drawfx.h).
// Every case builds the same randomized object and fake world twice, runs the original on side 0 and ours on side 1,
// and compares the call log, return values, out-parameters, refcounts, and post-call object bytes.
#include "code_patch.h"
#include "difftest.h"
#include "drawfx.h"
#include "game/game.h"
#include "ui/cGZWinSlider.h"
#include "vt_pairs.h"

#include <array>
#include <bit>
#include <cmath>
#include <cstring>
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

// cGZWinSlider's +0 face: cIGZWin's 173 slots plus slots 173..178.
constexpr std::array<Slot, 179> MakeSliderWinSlots()
{
    std::array<Slot, 179> slots{};
    for (size_t i = 0; i < 173; ++i) slots[i] = fx_slots::cIGZWin.slots[i];
    slots[173] = {3, Ret::Int, true, "PointToPosition", "aii"};
    slots[174] = {0, Ret::Int, true, "UpdateThumb", ""};
    slots[175] = {0, Ret::Int, true, "UpdateTrack", ""};
    slots[176] = {0, Ret::Int, true, "GetThumbWidth", ""};
    slots[177] = {0, Ret::Int, true, "GetThumbHeight", ""};
    slots[178] = {1, Ret::Int, true, "SetPosition", "f"};
    return slots;
}
constexpr std::array<Slot, 179> kSliderWinSlots = MakeSliderWinSlots();
constexpr Iface kSliderWin{"cGZWinSlider", 179, kSliderWinSlots.data()};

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

// cIGZLegacyImage: AddRef/Release + slot 11 GetImageRect.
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
};
constexpr Iface kImage{"cIGZLegacyImage", 12, kImageSlots};

constexpr size_t kBlock = 0x150;
constexpr uint32_t kBlockTag = 0x7c000000;
alignas(16) uint8_t gBlock[kBlock];

Fake gWin, gFace;
Fake gImages[2], gDc, gWm, gOwner;
int32_t gImageRects[2][4];
uint32_t gCallCounter = 0;

// Empty std::map / std::list / ChildList heads for cGZWin's containers (Teardown clears them; nothing is freed).
uint32_t gMapHead[6];
uint32_t gListHead0[3];
uint32_t gListHead1[3];
uint32_t gChildHead[3];
uint32_t gChildren[3];

cGZWinSlider *Obj() { return reinterpret_cast<cGZWinSlider *>(gBlock); }
cIGZWinSlider *Face() { return reinterpret_cast<cIGZWinSlider *>(gBlock + 0xf8); }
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

uint32_t IsFlagSet(Fake &f, const uint32_t *a) { return (f.value[0] & a[0]) != 0; }
uint32_t DcFillRect(Fake &f, const uint32_t *a)
{
    NoteRect("fill", a[0]);
    return f.ret[36];
}
uint32_t DcDrawStretched(Fake &f, const uint32_t *a)
{
    NoteRect("src", a[1]);
    NoteRect("dst", a[2]);
    return f.ret[39];
}
uint32_t DcDrawClipped(Fake &f, const uint32_t *a)
{
    NoteRect("clip", a[1]);
    NoteRect("dst", a[2]);
    return f.ret[40];
}
uint32_t ImageGetRect0(Fake &, const uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gImageRects[0], 16);
    return 0;
}
uint32_t ImageGetRect1(Fake &, const uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gImageRects[1], 16);
    return 0;
}
// Varying getter: returns a different value on each call so repeated-call ordering is verified.
uint32_t VaryingWidth(Fake &f, const uint32_t *) { return f.ret[49] + (++gCallCounter) * 4u; }
uint32_t VaryingHeight(Fake &f, const uint32_t *) { return f.ret[50] + (++gCallCounter) * 4u; }
uint32_t VaryingBgColor(Fake &f, const uint32_t *) { return f.ret[142] ^ ((++gCallCounter) * 0x010101u); }
uint32_t VaryingThumbW(Fake &f, const uint32_t *) { return f.ret[176] + (++gCallCounter) * 2u; }
uint32_t VaryingThumbH(Fake &f, const uint32_t *) { return f.ret[177] + (++gCallCounter) * 2u; }

uint32_t FakePointToPosition(Fake &f, const uint32_t *a)
{
    if (f.ret[173] & 1u) {
        const float v = std::bit_cast<float>(f.value[1]);
        std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), &v, 4);
    }
    return f.ret[173];
}

int32_t Small(std::mt19937 &rng, int32_t lo, int32_t hi) { return lo + int32_t(rng() % uint32_t(hi - lo + 1)); }

void Build(uint32_t seed)
{
    std::mt19937 rng(seed * 7919u + 47);
    gCallCounter = 0;
    for (uint8_t &b : gBlock) b = uint8_t(rng());
    gWin.Reset<kSliderWin>(1);
    gFace.Reset<kSliderFace>(2);
    for (int i = 0; i < 2; ++i) gImages[i].Reset<kImage>(10 + i);
    gDc.Reset<fx_slots::cIGZDrawContext>(13);
    gWm.Reset<fx_slots::cIGZWinMgr>(14);
    gOwner.Reset<fx_slots::cIGZWin>(15);
    gWin.Embed(gBlock);
    gFace.Embed(gBlock + 0xf8);
    drawfx::AddRange(gBlock, kBlock, kBlockTag);

    const auto coin = [&] { return rng() % 2 == 0; };
    Set32(0x04, P(&gWm));
    gChildHead[0] = gChildHead[1] = P(gChildHead);
    gChildren[0] = P(gChildHead);
    gChildren[1] = 0;
    gChildren[2] = 1;
    Set32(0x54, P(gChildren));
    Set32(0x5c, coin() ? P(&gOwner) : rng());
    Set32(0x88, P(&gDc));
    Set32(0x94, coin() ? P(&gOwner) : 0);
    gMapHead[0] = gMapHead[1] = gMapHead[2] = P(gMapHead);
    gMapHead[3] = 0x0101;
    gListHead0[0] = gListHead0[1] = P(gListHead0);
    gListHead1[0] = gListHead1[1] = P(gListHead1);
    Set32(0x98, P(gMapHead));
    Set32(0x9c, 0);
    Set32(0xa0, P(gListHead0));
    Set32(0xa4, 0);
    Set32(0xa8, P(gListHead1));
    Set32(0xac, 0);

    // Local area and window area.
    const int32_t l = Small(rng, -40, 80), t = Small(rng, -40, 80);
    const int32_t w = Small(rng, 4, 240), h = Small(rng, 4, 240);
    Set32(0x34, uint32_t(l));
    Set32(0x38, uint32_t(t));
    Set32(0x3c, uint32_t(l + w));
    Set32(0x40, uint32_t(t + h));
    Set32(0xc8, uint32_t(l));
    Set32(0xcc, uint32_t(t));
    Set32(0xd0, uint32_t(l + w));
    Set32(0xd4, uint32_t(t + h));

    // Slider fields.
    const uint32_t orient = rng() % 5 == 0 ? (rng() % 2 ? 0u : 3u) : (1u + rng() % 2u);
    Set32(0xfc, orient);
    const int32_t minVal = Small(rng, -100, 100);
    const int32_t maxVal = rng() % 5 == 0 ? minVal : minVal + Small(rng, 1, 200);
    Set32(0x100, uint32_t(minVal));
    Set32(0x104, uint32_t(maxVal));
    const float pos = float(Small(rng, -20, 120)) / 100.0f;
    SetF32(0x108, pos);
    const int32_t trackA = Small(rng, -20, 120);
    const int32_t trackB = Small(rng, -20, 120);
    Set32(0x10c, uint32_t(trackA));
    Set32(0x110, uint32_t(Small(rng, -20, 120)));
    Set32(0x114, uint32_t(trackB));
    Set32(0x118, rng() % 3 == 0 ? 0u : uint32_t(Small(rng, -10, 20)));
    for (uint32_t o = 0x11c; o < 0x12c; o += 4) Set32(o, uint32_t(Small(rng, -50, 200)));
    gBlock[0x12c] = uint8_t(rng() % 4 == 0 ? 1 : 0);
    Set32(0x130, coin() ? P(&gImages[0]) : 0);
    for (int i = 0; i < 4; ++i) {
        const int32_t v = Small(rng, -30, 120);
        Set32(0x134 + 4u * i, uint32_t(v));
        gImageRects[0][i] = Small(rng, -40, 160);
        gImageRects[1][i] = Small(rng, -40, 160);
    }

    // Fake answers.
    gWin.value[0] = rng();
    gWin.On(82, IsFlagSet);
    gWin.Returns(49, uint32_t(Small(rng, -20, 200)));
    gWin.Returns(50, uint32_t(Small(rng, -20, 200)));
    gWin.Returns(78, rng());
    gWin.Returns(83, rng());
    gWin.Returns(105, rng());
    gWin.Returns(142, rng());
    gWin.Returns(166, rng() % 2);
    gWin.Returns(173, rng() % 3 == 0 ? 0u : (rng() & ~0xffu) | 1u);
    gWin.value[1] = std::bit_cast<uint32_t>(float(Small(rng, -50, 150)) / 100.0f);
    gWin.On(173, FakePointToPosition);
    gWin.Returns(176, uint32_t(Small(rng, -10, 60)));
    gWin.Returns(177, uint32_t(Small(rng, -10, 60)));
    gWin.Returns(178, rng() % 2);
    gWin.On(49, VaryingWidth);
    gWin.On(50, VaryingHeight);
    gWin.On(142, VaryingBgColor);
    gWin.On(176, VaryingThumbW);
    gWin.On(177, VaryingThumbH);

    gFace.Returns(4, uint32_t(Small(rng, -100, 300)));
    gImages[0].On(11, ImageGetRect0);
    gImages[1].On(11, ImageGetRect1);
    gDc.On(36, DcFillRect);
    gDc.On(39, DcDrawStretched);
    gDc.On(40, DcDrawClipped);
    for (unsigned s : {29u, 30u, 31u}) gWm.Returns(s, rng() % 2 ? P(gBlock) : (rng() % 2 ? 0 : rng()));
}

template <class... Args>
uint32_t Orig(difftest::Context &ctx, uint32_t rva, void *self, Args... args)
{
    return ctx.Original<uint32_t(__thiscall *)(void *, Args...)>(rva)(self, args...);
}

template <class Fn>
void Compare(difftest::Context &ctx, const char *what, uint32_t count, Fn &&run, bool compareBytes = true)
{
    static uint8_t after[2][kBlock];
    for (uint32_t seed = 0; seed < count; ++seed) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side(
                [&] { Build(seed); },
                [&] {
                    std::mt19937 rng(seed * 2654435761u + 19);
                    run(side, rng);
                    for (int i = 0; i < 2; ++i) drawfx::Note("image.refs", uint32_t(gImages[i].refs));
                    std::memcpy(after[side], gBlock, kBlock);
                });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], what, seed, errors)) break;
        if (compareBytes && std::memcmp(after[0], after[1], kBlock) != 0) {
            for (uint32_t i = 0; i < kBlock; ++i)
                if (after[0][i] != after[1][i]) {
                    ctx.Fail("%s seed %u: byte +%#x differs: orig %02x ours %02x", what, seed, i, after[0][i],
                             after[1][i]);
                    return;
                }
        }
    }
}

// ---------------------------------------------------------------------------------------------------------
// Construction and destruction helpers.

constexpr uint32_t kHeapWords[] = {0x54, 0x98, 0xa0, 0xa8};
bool HeapWord(uint32_t offset)
{
    for (uint32_t w : kHeapWords)
        if (offset >= w && offset < w + 4) return true;
    return false;
}

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }
struct GameHeap {
    shape::CodePatch news{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch deletes{0x824624, shape::CodeOf(&GameDelete)};
};

void Lifetime(difftest::Context &ctx, const char *what, bool ctor0, bool ctor1, bool dtor0, bool dtor1)
{
    GameHeap heap;
    static uint8_t afterCtor[2][kBlock];
    static uint8_t afterDtor[2][kBlock];
    for (uint32_t seed = 0; seed < 200; ++seed) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            const bool origCtor = side == 0 ? ctor0 : ctor1;
            const bool origDtor = side == 0 ? dtor0 : dtor1;
            auto out = drawfx::Side(
                [&] { Build(seed); },
                [&] {
                    std::mt19937 rng(seed * 2654435761u + 7);
                    const uint32_t result =
                        origCtor ? Orig(ctx, 0x957b0e, Obj()) : P(cGZWinSliderAdapters::Construct(Obj(), nullptr));
                    drawfx::Note("result", drawfx::Norm(result));
                    std::memcpy(afterCtor[side], gBlock, kBlock);
                    Set32(0x130, rng() % 2 ? P(&gImages[0]) : 0);
                    Set32(0xe8, Get32(0xe8) | (rng() % 2 ? 0x4000u : 0));
                    Set32(0x04, P(&gWm));
                    if (origDtor) Orig(ctx, 0x957b85, Obj());
                    else cGZWinSliderAdapters::Destruct(Obj(), nullptr);
                    for (Fake &image : gImages) drawfx::Note("image.refs", uint32_t(image.refs));
                    std::memcpy(afterDtor[side], gBlock, kBlock);
                });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], what, seed, errors)) break;
        bool failed = false;
        for (int pass = 0; pass < 2 && !failed; ++pass) {
            const uint8_t(*a)[kBlock] = pass == 0 ? afterCtor : afterDtor;
            for (uint32_t i = 0; i < kBlock; ++i)
                if (!HeapWord(i) && a[0][i] != a[1][i] &&
                    !vtpair::Same(vtpair::WordAt(a[0], i & ~3u), vtpair::WordAt(a[1], i & ~3u))) {
                    ctx.Fail("%s seed %u: after the %s, object byte +%#x differs: orig %02x ours %02x", what, seed,
                             pass == 0 ? "constructor" : "destructor", i, a[0][i], a[1][i]);
                    failed = true;
                    break;
                }
        }
        if (failed) break;
    }
}

} // namespace

// ---------------------------------------------------------------------------------------------------------
// Lifecycle

DIFF_TEST(cGZWinSlider_Construct, 0x957b0e) { Lifetime(ctx, "Construct", true, false, true, true); }
DIFF_TEST(cGZWinSlider_Destruct, 0x957b85) { Lifetime(ctx, "Destruct", false, false, true, false); }

DIFF_TEST(cGZWinSlider_DeletingDestructor, 0x957b9a)
{
    GameHeap heap;
    for (uint32_t seed = 0; seed < 200; ++seed) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side(
                [&] { Build(seed); },
                [&] {
                    std::mt19937 rng(seed + 99);
                    const uint32_t flags = (rng() & ~1u) | (seed % 2);
                    cGZWinSlider *slider = Obj();
                    if (flags & 1) {
                        slider = static_cast<cGZWinSlider *>(::operator new(cGZWinSlider::kSize));
                        std::memcpy(static_cast<void *>(slider), gBlock, cGZWinSlider::kSize);
                        drawfx::AddRange(slider, cGZWinSlider::kSize, kBlockTag);
                    }
                    cGZWinSliderAdapters::Construct(slider, nullptr);
                    const uint32_t result =
                        side == 0 ? Orig(ctx, 0x957b9a, slider, flags)
                                  : P(cGZWinSliderAdapters::DeletingDestructor(slider, nullptr, flags));
                    drawfx::Note("result is this", result == P(slider));
                });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "DeletingDestructor", seed, errors)) break;
    }
}

// ---------------------------------------------------------------------------------------------------------
// cIGZUnknown and cGZWin overrides

DIFF_TEST(cGZWinSlider_QueryInterface, 0x957fe3)
{
    constexpr uint32_t kIids[] = {cIGZWinSlider::kIID, 0x00000001u, 0x22ba0121u, 0xe98b2f57u, 0x12345678u, 0u};
    Compare(ctx, "QueryInterface", 300, [&](int side, std::mt19937 &rng) {
        const uint32_t iid = rng() % 6 < 5 ? kIids[rng() % 5] : rng();
        void *out = reinterpret_cast<void *>(0xdeadbeefu);
        const bool ok = side == 0 ? (Orig(ctx, 0x957fe3, Obj(), iid, &out) & 0xff) != 0
                                  : cGZWinSliderAdapters::QueryInterface(Obj(), nullptr, iid, &out);
        drawfx::Note("ok", ok);
        drawfx::Note("out", drawfx::Norm(P(out)));
    });
}

DIFF_TEST(cGZWinSlider_Activate, 0x957fc5)
{
    Compare(ctx, "Activate", 200, [&](int side, std::mt19937 &) {
        const bool ok = side == 0 ? (Orig(ctx, 0x957fc5, Obj()) & 0xff) != 0
                                  : cGZWinSliderAdapters::Activate(Obj(), nullptr);
        drawfx::Note("ok", ok);
    });
}

DIFF_TEST(cGZWinSlider_Teardown, 0x958308)
{
    Compare(ctx, "Teardown", 200, [&](int side, std::mt19937 &) {
        const bool ok = side == 0 ? (Orig(ctx, 0x958308, Obj()) & 0xff) != 0
                                  : cGZWinSliderAdapters::Teardown(Obj(), nullptr);
        drawfx::Note("ok", ok);
    });
}

DIFF_TEST(cGZWinSlider_Draw, 0x957f00)
{
    Compare(ctx, "Draw", 300, [&](int side, std::mt19937 &) {
        const bool ok = side == 0 ? (Orig(ctx, 0x957f00, Obj()) & 0xff) != 0
                                  : cGZWinSliderAdapters::Draw(Obj(), nullptr);
        drawfx::Note("ok", ok);
    });
}

DIFF_TEST(cGZWinSlider_DrawImage, 0x958329)
{
    Compare(ctx, "DrawImage", 400, [&](int side, std::mt19937 &) {
        Set32(0x130, P(&gImages[0]));
        const bool ok = side == 0 ? (Orig(ctx, 0x958329, Obj()) & 0xff) != 0
                                  : cGZWinSliderAdapters::DrawImage(Obj(), nullptr);
        drawfx::Note("ok", ok);
    });
}

DIFF_TEST(cGZWinSlider_DrawDefault, 0x958556)
{
    Compare(ctx, "DrawDefault", 400, [&](int side, std::mt19937 &) {
        Set32(0x130, 0);
        const bool ok = side == 0 ? (Orig(ctx, 0x958556, Obj()) & 0xff) != 0
                                  : cGZWinSliderAdapters::DrawDefault(Obj(), nullptr);
        drawfx::Note("ok", ok);
    });
}

DIFF_TEST(cGZWinSlider_OnKeyDown, 0x937545)
{
    Compare(ctx, "OnKeyDown", 200, [&](int side, std::mt19937 &rng) {
        const uint32_t key = rng();
        const uint32_t mods = rng();
        const bool ok = side == 0 ? (Orig(ctx, 0x937545, Obj(), key, mods) & 0xff) != 0
                                  : Obj()->cGZWinSlider::OnKeyDown(key, mods);
        drawfx::Note("ok", ok);
    });
}

DIFF_TEST(cGZWinSlider_OnKeyUp, 0x93755f)
{
    Compare(ctx, "OnKeyUp", 200, [&](int side, std::mt19937 &rng) {
        const uint32_t key = rng();
        const uint32_t mods = rng();
        const bool ok = side == 0 ? (Orig(ctx, 0x93755f, Obj(), key, mods) & 0xff) != 0
                                  : Obj()->cGZWinSlider::OnKeyUp(key, mods);
        drawfx::Note("ok", ok);
    });
}

DIFF_TEST(cGZWinSlider_OnMouseDown, 0x957e02)
{
    Compare(ctx, "OnMouseDown", 300, [&](int side, std::mt19937 &rng) {
        const int32_t x = Small(rng, -50, 250), y = Small(rng, -50, 250);
        const uint32_t keys = rng();
        const bool ok = side == 0 ? (Orig(ctx, 0x957e02, Obj(), x, y, keys) & 0xff) != 0
                                  : cGZWinSliderAdapters::OnMouseDown(Obj(), nullptr, x, y, keys);
        drawfx::Note("ok", ok);
    });
}

DIFF_TEST(cGZWinSlider_OnMouseUp, 0x957e90)
{
    Compare(ctx, "OnMouseUp", 300, [&](int side, std::mt19937 &rng) {
        const int32_t x = Small(rng, -50, 250), y = Small(rng, -50, 250);
        const uint32_t keys = rng();
        const bool ok = side == 0 ? (Orig(ctx, 0x957e90, Obj(), x, y, keys) & 0xff) != 0
                                  : cGZWinSliderAdapters::OnMouseUp(Obj(), nullptr, x, y, keys);
        drawfx::Note("ok", ok);
    });
}

DIFF_TEST(cGZWinSlider_OnMouseMove, 0x957e49)
{
    Compare(ctx, "OnMouseMove", 300, [&](int side, std::mt19937 &rng) {
        const int32_t x = Small(rng, -50, 250), y = Small(rng, -50, 250);
        const uint32_t keys = rng();
        const bool ok = side == 0 ? (Orig(ctx, 0x957e49, Obj(), x, y, keys) & 0xff) != 0
                                  : cGZWinSliderAdapters::OnMouseMove(Obj(), nullptr, x, y, keys);
        drawfx::Note("ok", ok);
    });
}

// ---------------------------------------------------------------------------------------------------------
// Slider track and thumb layout (slots 173..178)

DIFF_TEST(cGZWinSlider_PointToPosition, 0x957d4c)
{
    Compare(ctx, "PointToPosition", 500, [&](int side, std::mt19937 &rng) {
        // Avoid zero denominator ((mTrackEnd - 2 * mTrackMargin) - mTrackStart == 0 -> NaN/Inf).
        const int32_t start = int32_t(Get32(0x10c));
        const int32_t end = int32_t(Get32(0x114));
        const int32_t margin = int32_t(Get32(0x118));
        if ((end - 2 * margin) - start == 0) Set32(0x114, uint32_t(end + 17));
        const int32_t x = Small(rng, -100, 300), y = Small(rng, -100, 300);
        float out = -999.0f;
        const bool ok = side == 0 ? (Orig(ctx, 0x957d4c, Obj(), &out, x, y) & 0xff) != 0
                                  : cGZWinSliderAdapters::PointToPosition(Obj(), nullptr, &out, x, y);
        drawfx::Note("ok", ok);
        drawfx::Note("pos", std::bit_cast<uint32_t>(out));
    });
}

DIFF_TEST(cGZWinSlider_UpdateThumb, 0x957c35)
{
    Compare(ctx, "UpdateThumb", 400, [&](int side, std::mt19937 &) {
        if (side == 0) Orig(ctx, 0x957c35, Obj());
        else cGZWinSliderAdapters::UpdateThumb(Obj(), nullptr);
    });
}

DIFF_TEST(cGZWinSlider_UpdateTrack, 0x957bbc)
{
    Compare(ctx, "UpdateTrack", 400, [&](int side, std::mt19937 &) {
        if (side == 0) Orig(ctx, 0x957bbc, Obj());
        else cGZWinSliderAdapters::UpdateTrack(Obj(), nullptr);
    });
}

DIFF_TEST(cGZWinSlider_GetThumbWidth, 0x957f76)
{
    Compare(ctx, "GetThumbWidth", 300, [&](int side, std::mt19937 &) {
        const int32_t w = side == 0 ? int32_t(Orig(ctx, 0x957f76, Obj()))
                                    : cGZWinSliderAdapters::GetThumbWidth(Obj(), nullptr);
        drawfx::Note("w", uint32_t(w));
    });
}

DIFF_TEST(cGZWinSlider_GetThumbHeight, 0x957f49)
{
    Compare(ctx, "GetThumbHeight", 300, [&](int side, std::mt19937 &) {
        const int32_t h = side == 0 ? int32_t(Orig(ctx, 0x957f49, Obj()))
                                    : cGZWinSliderAdapters::GetThumbHeight(Obj(), nullptr);
        drawfx::Note("h", uint32_t(h));
    });
}

DIFF_TEST(cGZWinSlider_SetPosition, 0x9581da)
{
    Compare(ctx, "SetPosition", 400, [&](int side, std::mt19937 &rng) {
        const float cur = std::bit_cast<float>(Get32(0x108));
        const float p = rng() % 5 == 0 ? cur : float(Small(rng, -50, 150)) / 100.0f;
        const bool ok = side == 0 ? (Orig(ctx, 0x9581da, Obj(), p) & 0xff) != 0
                                  : cGZWinSliderAdapters::SetPosition(Obj(), nullptr, p);
        drawfx::Note("ok", ok);
    });
}

// ---------------------------------------------------------------------------------------------------------
// cIGZWinSlider face (+0xf8)

DIFF_TEST(cGZWinSlider_GetWindow, 0x5b8509)
{
    Compare(ctx, "GetWindow", 100, [&](int side, std::mt19937 &) {
        void *w = side == 0 ? reinterpret_cast<void *>(uintptr_t(Orig(ctx, 0x5b8509, Face())))
                            : Obj()->cGZWinSlider::GetWindow();
        drawfx::Note("win", drawfx::Norm(P(w)));
    });
}

DIFF_TEST(cGZWinSlider_GetValue, 0x957fa3)
{
    Compare(ctx, "GetValue", 400, [&](int side, std::mt19937 &) {
        const int32_t v = side == 0 ? int32_t(Orig(ctx, 0x957fa3, Face()))
                                    : cGZWinSliderAdapters::GetValue(Face(), nullptr);
        drawfx::Note("val", uint32_t(v));
    });
}

DIFF_TEST(cGZWinSlider_SetValue, 0x958268)
{
    Compare(ctx, "SetValue", 400, [&](int side, std::mt19937 &rng) {
        // Avoid mMax == mMin (0 / 0 NaN).
        const int32_t minVal = int32_t(Get32(0x100));
        const int32_t maxVal = int32_t(Get32(0x104));
        if (maxVal == minVal) Set32(0x104, uint32_t(minVal + 10));
        const int32_t cur = int32_t(gFace.ret[4]);
        const int32_t val = rng() % 5 == 0 ? cur : Small(rng, minVal - 50, maxVal + 50);
        const bool ok = side == 0 ? (Orig(ctx, 0x958268, Face(), val) & 0xff) != 0
                                  : cGZWinSliderAdapters::SetValue(Face(), nullptr, val);
        drawfx::Note("ok", ok);
    });
}

DIFF_TEST(cGZWinSlider_SetMin, 0x9581b4)
{
    Compare(ctx, "SetMin", 200, [&](int side, std::mt19937 &rng) {
        const int32_t v = Small(rng, -200, 200);
        if (side == 0) Orig(ctx, 0x9581b4, Face(), v);
        else cGZWinSliderAdapters::SetMin(Face(), nullptr, v);
    });
}

DIFF_TEST(cGZWinSlider_SetMax, 0x95818e)
{
    Compare(ctx, "SetMax", 200, [&](int side, std::mt19937 &rng) {
        const int32_t v = Small(rng, -200, 200);
        if (side == 0) Orig(ctx, 0x95818e, Face(), v);
        else cGZWinSliderAdapters::SetMax(Face(), nullptr, v);
    });
}

DIFF_TEST(cGZWinSlider_SetImage, 0x958082)
{
    Compare(ctx, "SetImage", 500, [&](int side, std::mt19937 &rng) {
        cIGZLegacyImage *img =
            rng() % 3 == 0 ? nullptr : reinterpret_cast<cIGZLegacyImage *>(&gImages[rng() % 2]);
        int32_t customRect[4] = {Small(rng, -60, 60), Small(rng, -60, 60), Small(rng, -60, 200), Small(rng, -60, 200)};
        const int32_t *rectArg = rng() % 2 == 0 ? nullptr : customRect;
        const bool ok = side == 0 ? (Orig(ctx, 0x958082, Face(), img, rectArg) & 0xff) != 0
                                  : cGZWinSliderAdapters::SetImage(Face(), nullptr, img, rectArg);
        drawfx::Note("ok", ok);
    });
}

DIFF_TEST(cGZWinSlider_GetImage, 0x957f2c)
{
    Compare(ctx, "GetImage", 200, [&](int side, std::mt19937 &) {
        cIGZLegacyImage *img = reinterpret_cast<cIGZLegacyImage *>(0xdeadbeefu);
        int32_t rect[4] = {-1, -1, -1, -1};
        const bool ok = side == 0 ? (Orig(ctx, 0x957f2c, Face(), &img, rect) & 0xff) != 0
                                  : cGZWinSliderAdapters::GetImage(Face(), nullptr, &img, rect);
        drawfx::Note("ok", ok);
        drawfx::Note("img", drawfx::Norm(P(img)));
        for (int i = 0; i < 4; ++i) drawfx::Note("r", uint32_t(rect[i]));
    });
}

// Smoke-check the real-vtable inline accessors (GetMin, GetMax, SetDirection, GetDirection, face QI thunk).
// Note: 0x957f20 (GetDirection) is library-folded and unclaimed in db/status/; listed here as the test RVA only.
DIFF_TEST(cGZWinSlider_FaceAccessors, 0x957f20)
{
    GameHeap heap;
    auto *slider = new cGZWinSlider();
    cIGZWinSlider *face = slider;
    face->AddRef();
    ++ctx.cases;
    if (face->GetWindow() != static_cast<cGZWin *>(slider)) ctx.Fail("GetWindow mismatch");
    if (face->GetMin() != 0 || face->GetMax() != 32) ctx.Fail("initial min/max mismatch");
    face->SetDirection(cGZWinSlider::kHorizontal);
    uint32_t dir = 0;
    face->GetDirection(&dir);
    if (dir != cGZWinSlider::kHorizontal) ctx.Fail("GetDirection mismatch");
    void *qi = nullptr;
    if (!face->QueryInterface(cIGZWinSlider::kIID, &qi) || qi != face) ctx.Fail("face QueryInterface mismatch");
    face->Release();
    face->Release();
}
