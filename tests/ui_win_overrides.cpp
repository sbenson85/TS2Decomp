// Differential tests for the window classes' hit-test and SetArea overrides (ui/cGZWinGen.h, ui/cGZWinBMP.h,
// ui/cGZWinSlider.h, ui/cTSWinTextLabel.h, ui/cTSWinListBox.h).
//
// Both sides run on blocks of random bytes carrying copies of the game's vtables, the slots each body calls replaced by
// recording fakes, and the base cGZWin members each calls directly (ContainsScreenPoint 0x931a81, ContainsPoint
// 0x931a9c, SetArea 0x932914) stood in for on both sides by recorders. The original is called on one block, ours
// (a qualified call) on a copy; the result, the calls in order (with their arguments and which object each was on) and
// the block afterwards are compared.
#include "code_patch.h"
#include "difftest.h"
#include "gz/WrapInt.h"
#include "shape.h"
#include "ui/cGZWinBMP.h"
#include "ui/cGZWinGen.h"
#include "ui/cGZWinSlider.h"
#include "ui/cTSWinListBox.h"
#include "ui/cTSWinTextLabel.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <vector>

namespace {

struct Event {
    int slot;
    int tag;
    uint32_t a, b, c, d, e;
    bool operator==(const Event &o) const
    {
        return slot == o.slot && tag == o.tag && a == o.a && b == o.b && c == o.c && d == o.d && e == o.e;
    }
};

struct TagEntry {
    const void *object;
    int tag;
};

std::vector<Event> gLog;
std::vector<TagEntry> gTags;

uint32_t TagOf(const void *p)
{
    for (const TagEntry &t : gTags)
        if (t.object == p) return static_cast<uint32_t>(t.tag);
    return 0xffffffffu;
}

void Record(int slot, const void *self, uint32_t a = 0, uint32_t b = 0, uint32_t c = 0, uint32_t d = 0, uint32_t e = 0)
{
    gLog.push_back({slot, static_cast<int>(TagOf(self)), a, b, c, d, e});
}

constexpr size_t kBlock = 0x400;

void Randomize(std::mt19937 &rng, uint8_t *mem)
{
    for (size_t k = 0; k < kBlock; ++k) mem[k] = static_cast<uint8_t>(rng());
}

void SetWord(uint8_t *mem, uint32_t offset, uint32_t value) { std::memcpy(mem + offset, &value, sizeof(value)); }
void SetPtr(uint8_t *mem, uint32_t offset, const void *p) { std::memcpy(mem + offset, &p, sizeof(p)); }

// Coordinates: the edges of the signed and 16-bit ranges, small values near a window's edges, random words.
int32_t Coordinate(std::mt19937 &rng)
{
    static const int32_t kEdges[] = {0, 1, -1, 0x7fff, 0x8000, 0xffff, 0x10000, -0x8000, INT32_MAX, INT32_MIN};
    switch (rng() % 4) {
    case 0: return kEdges[rng() % (sizeof(kEdges) / sizeof(kEdges[0]))];
    case 1: return static_cast<int32_t>(rng() % 64) - 16;
    default: return static_cast<int32_t>(rng());
    }
}

// A copy of one of the game's vtables, with slots to replace.
struct VTable {
    std::vector<void *> slots;
    VTable(const difftest::Context &ctx, uint32_t rva, size_t count) : slots(count)
    {
        std::memcpy(slots.data(), ctx.image.At(rva), count * sizeof(void *));
    }
    template <class F> void Set(size_t slot, F f) { slots[slot] = reinterpret_cast<void *>(f); }
    void *const *Table() const { return slots.data(); }
};

// What the fakes do this run (set identically before each side).
uint8_t gRet = 0;     // the base stand-ins' and plain fakes' result
uint8_t gRetBase = 0; // the base member's stand-in
int32_t gShiftX = 0, gShiftY = 0;

// ---- the base members' stand-ins ----

bool __fastcall BaseContainsScreenPoint(void *self, void *, int32_t x, int32_t y)
{
    Record(1077, self, static_cast<uint32_t>(x), static_cast<uint32_t>(y));
    return gRetBase != 0;
}
bool __fastcall BaseContainsPoint(void *self, void *, uint32_t x, uint32_t y)
{
    Record(1134, self, x, y);
    return gRetBase != 0;
}
void __fastcall BaseSetArea(void *self, void *, int32_t l, int32_t t, int32_t r, int32_t b)
{
    Record(1064, self, static_cast<uint32_t>(l), static_cast<uint32_t>(t), static_cast<uint32_t>(r),
           static_cast<uint32_t>(b));
}

// ---- window slot fakes ----

void __fastcall FakeScreenToWindow(void *self, void *, int32_t *x, int32_t *y)
{
    Record(74, self, static_cast<uint32_t>(*x), static_cast<uint32_t>(*y));
    *x = wrapint::Sub(*x, gShiftX);
    *y ^= gShiftY;
}
bool __fastcall FakeContainsPoint(void *self, void *, uint32_t x, uint32_t y)
{
    Record(134, self, x, y);
    return gRet != 0;
}

} // namespace

// ---------------------------------------------------------------------------------------------------------
// cGZWinGen::ContainsScreenPoint, 0x938c51: slot 74 on the point's address pair, then slot 134 on what it left.

DIFF_TEST(cGZWinGen_ContainsScreenPoint, 0x938c51)
{
    auto orig = ctx.Original<uint8_t(__thiscall *)(void *, int32_t, int32_t)>(0x938c51);
    VTable vt(ctx, cGZWinGen::kVTable, 174);
    vt.Set(74, &FakeScreenToWindow);
    vt.Set(134, &FakeContainsPoint);
    std::mt19937 rng(0x938c51);
    for (int i = 0; i < 600; ++i) {
        uint8_t a[kBlock], b[kBlock];
        Randomize(rng, a);
        SetPtr(a, 0, vt.Table());
        std::memcpy(b, a, sizeof(a));
        const int32_t x = Coordinate(rng), y = Coordinate(rng);
        gShiftX = Coordinate(rng);
        gShiftY = Coordinate(rng);
        gRet = static_cast<uint8_t>(rng() % 2);

        gTags = {{a, 1}};
        gLog.clear();
        const uint8_t ra = orig(a, x, y);
        const std::vector<Event> la = gLog;

        gTags = {{b, 1}};
        gLog.clear();
        const bool rb = reinterpret_cast<cGZWinGen *>(b)->cGZWinGen::ContainsScreenPoint(x, y);
        const std::vector<Event> lb = gLog;

        ++ctx.cases;
        if ((ra != 0) != rb) ctx.Fail("ContainsScreenPoint(%d, %d): original %u, ours %d", x, y, ra, rb);
        if (!(la == lb)) ctx.Fail("ContainsScreenPoint(%d, %d): calls differ (original %zu, ours %zu)", x, y, la.size(), lb.size());
        if (std::memcmp(a, b, sizeof(a)) != 0) ctx.Fail("ContainsScreenPoint: the window changed");
    }
}

// ---------------------------------------------------------------------------------------------------------
// cGZWinGen::ContainsPoint, 0x938c7e. The window procedure at +0x12c is null or a fake whose slot 3 and slot 4 record
// the message (the answer byte's value as they find it, and whether param2 still points at it) and, as the run asks,
// write an answer byte (any value: the result is its being nonzero), change the message's words, point param2 at a
// byte of the test's, or clear +0x12c before slot 4's re-check; each returns a chosen bool.

namespace {

struct FakeProc {
    void *const *vtable;
};

struct ProcRun {
    uint8_t ret3, ret4;
    bool write3, write4;      // write the answer byte through param2
    uint8_t answer3, answer4; // the bytes written
    bool changeMessage;       // slot 3 changes param1 and the id
    bool redirect;            // slot 3 points param2 at gOtherAnswer
    bool clearProc;           // slot 3 clears the window's +0x12c
};
ProcRun gProc;
uint8_t gOtherAnswer = 0;
void *gAnswerSeen = nullptr; // param2 as slot 3 found it
uint8_t *gWindowNow = nullptr;

bool __fastcall ProcSlot3(void *self, void *, void *window, WindowMessage *message)
{
    gAnswerSeen = reinterpret_cast<void *>(static_cast<uintptr_t>(static_cast<uint32_t>(message->param2)));
    Record(3, self, TagOf(window), message->id, static_cast<uint32_t>(message->param1),
           *static_cast<uint8_t *>(gAnswerSeen), message->param3);
    if (gProc.write3) *static_cast<uint8_t *>(gAnswerSeen) = gProc.answer3;
    if (gProc.changeMessage) {
        message->id ^= 0x10;
        message->param1 ^= 0x12345;
        message->param3 = 0x77;
    }
    if (gProc.redirect) message->param2 = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&gOtherAnswer));
    if (gProc.clearProc) SetPtr(gWindowNow, 0x12c, nullptr);
    return gProc.ret3 != 0;
}

bool __fastcall ProcSlot4(void *self, void *, uint32_t window, uint32_t id, uint32_t p1, uint32_t p2, uint32_t p3)
{
    void *answer = reinterpret_cast<void *>(static_cast<uintptr_t>(p2));
    const uint32_t where = answer == gAnswerSeen ? 1 : answer == &gOtherAnswer ? 2 : 3;
    Record(4, self, TagOf(reinterpret_cast<void *>(static_cast<uintptr_t>(window))), id, p1, where, p3);
    if (gProc.write4 && where != 3) *static_cast<uint8_t *>(answer) = gProc.answer4;
    return gProc.ret4 != 0;
}

} // namespace

DIFF_TEST(cGZWinGen_ContainsPoint, 0x938c7e)
{
    auto orig = ctx.Original<uint8_t(__thiscall *)(void *, uint32_t, uint32_t)>(0x938c7e);
    shape::StandIn base{0x931a9c, shape::OurVirtualBody<cGZWin>(&cGZWin::ContainsPoint), &BaseContainsPoint};
    VTable vt(ctx, cGZWinGen::kVTable, 174);
    void *procTable[5] = {nullptr, nullptr, nullptr, reinterpret_cast<void *>(&ProcSlot3),
                          reinterpret_cast<void *>(&ProcSlot4)};
    FakeProc proc{procTable};
    std::mt19937 rng(0x938c7e);
    for (int i = 0; i < 1500; ++i) {
        uint8_t a[kBlock], b[kBlock];
        Randomize(rng, a);
        SetPtr(a, 0, vt.Table());
        SetPtr(a, 0x12c, i % 8 == 0 ? nullptr : &proc);
        std::memcpy(b, a, sizeof(a));
        const uint32_t x = static_cast<uint32_t>(Coordinate(rng)), y = static_cast<uint32_t>(Coordinate(rng));
        static const uint8_t kAnswers[] = {0, 1, 2, 0x80, 0xff};
        gProc.ret3 = static_cast<uint8_t>(rng() % 3 == 0);
        gProc.ret4 = static_cast<uint8_t>(rng() % 2);
        gProc.write3 = rng() % 2 != 0;
        gProc.write4 = rng() % 2 != 0;
        gProc.answer3 = kAnswers[rng() % 5];
        gProc.answer4 = kAnswers[rng() % 5];
        gProc.changeMessage = rng() % 4 == 0;
        gProc.redirect = rng() % 4 == 0;
        gProc.clearProc = rng() % 5 == 0;
        gRetBase = static_cast<uint8_t>(rng() % 2);
        const uint8_t otherAnswer = static_cast<uint8_t>(rng() % 2);

        gTags = {{a, 1}, {&proc, 2}};
        gLog.clear();
        gWindowNow = a;
        gOtherAnswer = otherAnswer;
        const uint8_t ra = orig(a, x, y);
        const std::vector<Event> la = gLog;
        const uint8_t oa = gOtherAnswer;

        gTags = {{b, 1}, {&proc, 2}};
        gLog.clear();
        gWindowNow = b;
        gOtherAnswer = otherAnswer;
        const bool rb = reinterpret_cast<cGZWinGen *>(b)->cGZWinGen::ContainsPoint(x, y);
        const std::vector<Event> lb = gLog;
        const uint8_t ob = gOtherAnswer;

        ++ctx.cases;
        if ((ra != 0) != rb || (ra != 0 && ra != 1)) ctx.Fail("ContainsPoint(%08x, %08x) run %d: original %u, ours %d", x, y, i, ra, rb);
        if (!(la == lb)) ctx.Fail("ContainsPoint(%08x, %08x) run %d: calls differ (original %zu, ours %zu)", x, y, i, la.size(), lb.size());
        if (oa != ob) ctx.Fail("ContainsPoint run %d: the redirected answer differs", i);
        if (std::memcmp(a, b, sizeof(a)) != 0) ctx.Fail("ContainsPoint run %d: the window changed differently", i);
    }
}

// ---------------------------------------------------------------------------------------------------------
// cGZWinBMP::ContainsScreenPoint, 0x93780c: the face's slot 10 asked for style 4; set, no hit and no base call; else
// the base test.

namespace {

bool __fastcall FakeIsStyleSet(void *self, void *, uint32_t mask)
{
    Record(10, self, mask);
    return gRet != 0;
}

} // namespace

DIFF_TEST(cGZWinBMP_ContainsScreenPoint, 0x93780c)
{
    auto orig = ctx.Original<uint8_t(__thiscall *)(void *, int32_t, int32_t)>(0x93780c);
    shape::StandIn base{0x931a81, shape::OurVirtualBody<cGZWin>(&cGZWin::ContainsScreenPoint), &BaseContainsScreenPoint};
    VTable vt(ctx, cGZWinBMP::kVTable, 173);
    VTable face(ctx, cGZWinBMP::kFaceVTable, 12);
    face.Set(10, &FakeIsStyleSet);
    std::mt19937 rng(0x93780c);
    for (int i = 0; i < 600; ++i) {
        uint8_t a[kBlock], b[kBlock];
        Randomize(rng, a);
        SetPtr(a, 0, vt.Table());
        SetPtr(a, 0xf8, face.Table());
        std::memcpy(b, a, sizeof(a));
        const int32_t x = Coordinate(rng), y = Coordinate(rng);
        gRet = static_cast<uint8_t>(rng() % 2);
        gRetBase = static_cast<uint8_t>(rng() % 2);

        gTags = {{a, 1}, {a + 0xf8, 2}};
        gLog.clear();
        const uint8_t ra = orig(a, x, y);
        const std::vector<Event> la = gLog;

        gTags = {{b, 1}, {b + 0xf8, 2}};
        gLog.clear();
        const bool rb = reinterpret_cast<cGZWinBMP *>(b)->cGZWinBMP::ContainsScreenPoint(x, y);
        const std::vector<Event> lb = gLog;

        ++ctx.cases;
        if ((ra != 0) != rb) ctx.Fail("ContainsScreenPoint(%d, %d): original %u, ours %d", x, y, ra, rb);
        if (!(la == lb)) ctx.Fail("ContainsScreenPoint(%d, %d): calls differ (original %zu, ours %zu)", x, y, la.size(), lb.size());
        if (std::memcmp(a, b, sizeof(a)) != 0) ctx.Fail("ContainsScreenPoint: the window changed");
    }
    // The face's own slot 10 (0x9377ae: the style word at +0x118 against the mask), unfaked.
    VTable realFace(ctx, cGZWinBMP::kFaceVTable, 12);
    for (int i = 0; i < 400; ++i) {
        uint8_t a[kBlock], b[kBlock];
        Randomize(rng, a);
        SetPtr(a, 0, vt.Table());
        SetPtr(a, 0xf8, realFace.Table());
        SetWord(a, 0x118, i % 2 ? (rng() | 4u) : (rng() & ~4u));
        std::memcpy(b, a, sizeof(a));
        const int32_t x = Coordinate(rng), y = Coordinate(rng);
        gRetBase = static_cast<uint8_t>(rng() % 2);
        gTags = {{a, 1}};
        gLog.clear();
        const uint8_t ra = orig(a, x, y);
        const std::vector<Event> la = gLog;
        gTags = {{b, 1}};
        gLog.clear();
        const bool rb = reinterpret_cast<cGZWinBMP *>(b)->cGZWinBMP::ContainsScreenPoint(x, y);
        const std::vector<Event> lb = gLog;
        ++ctx.cases;
        if ((ra != 0) != rb || !(la == lb)) ctx.Fail("ContainsScreenPoint with the face's own slot 10, run %d: differs", i);
    }
}

// ---------------------------------------------------------------------------------------------------------
// cGZWinSlider::SetArea, 0x95801c: orientations 0 to 3 and random, the fixed-thickness word zero or not, bar areas
// whose differences overflow; then slot 175 always.

namespace {

void __fastcall FakeUpdateTrack(void *self, void *) { Record(175, self); }

} // namespace

DIFF_TEST(cGZWinSlider_SetArea, 0x95801c)
{
    auto orig = ctx.Original<void(__thiscall *)(void *, int32_t, int32_t, int32_t, int32_t)>(0x95801c);
    shape::StandIn base{0x932914, shape::OurVirtualBody<cGZWin>(&cGZWin::SetArea), &BaseSetArea};
    VTable vt(ctx, cGZWinSlider::kVTable, 179);
    vt.Set(175, &FakeUpdateTrack);
    std::mt19937 rng(0x95801c);
    for (int i = 0; i < 1000; ++i) {
        uint8_t a[kBlock], b[kBlock];
        Randomize(rng, a);
        SetPtr(a, 0, vt.Table());
        const uint32_t orientation = i % 5 < 4 ? static_cast<uint32_t>(i % 5) : static_cast<uint32_t>(rng());
        SetWord(a, 0xfc, orientation);
        SetWord(a, 0x130, (i / 5) % 3 == 0 ? 0u : (i / 5) % 3 == 1 ? 1u : static_cast<uint32_t>(rng()) | 0x100u);
        for (uint32_t k = 0; k < 4; ++k) SetWord(a, 0x134 + 4 * k, static_cast<uint32_t>(Coordinate(rng)));
        std::memcpy(b, a, sizeof(a));
        const int32_t l = Coordinate(rng), t = Coordinate(rng), r = Coordinate(rng), bt = Coordinate(rng);

        gTags = {{a, 1}};
        gLog.clear();
        orig(a, l, t, r, bt);
        const std::vector<Event> la = gLog;

        gTags = {{b, 1}};
        gLog.clear();
        reinterpret_cast<cGZWinSlider *>(b)->cGZWinSlider::SetArea(l, t, r, bt);
        const std::vector<Event> lb = gLog;

        ++ctx.cases;
        if (!(la == lb)) ctx.Fail("SetArea(%d, %d, %d, %d), orientation %u: calls differ (original %zu, ours %zu)", l, t, r, bt, orientation, la.size(), lb.size());
        if (std::memcmp(a, b, sizeof(a)) != 0) ctx.Fail("SetArea: the window changed");
    }
}

// ---------------------------------------------------------------------------------------------------------
// cTSWinTextLabel::ContainsScreenPoint, 0x62a6c4 (on the cGZWin face at +4): the base test, then the caption's rect
// (the screen corner at face +0x24 plus the four int16 at +0x120). Points are drawn on and beside the rect's edges.

DIFF_TEST(cTSWinTextLabel_ContainsScreenPoint, 0x62a6c4)
{
    auto orig = ctx.Original<uint8_t(__thiscall *)(void *, int32_t, int32_t)>(0x62a6c4);
    shape::StandIn base{0x931a81, shape::OurVirtualBody<cGZWin>(&cGZWin::ContainsScreenPoint), &BaseContainsScreenPoint};
    VTable btn(ctx, cTSWinTextLabel::kVTable, 53);
    VTable win(ctx, cTSWinTextLabel::kWinVTable, 173);
    std::mt19937 rng(0x62a6c4);
    for (int i = 0; i < 3000; ++i) {
        uint8_t a[kBlock], b[kBlock];
        Randomize(rng, a);
        SetPtr(a, 0, btn.Table());
        SetPtr(a, 4, win.Table());
        const bool nearby = i % 4 != 0;
        int32_t screen[2];
        int16_t text[4];
        for (int k = 0; k < 2; ++k) screen[k] = nearby ? static_cast<int32_t>(rng() % 200) - 50 : Coordinate(rng);
        for (int k = 0; k < 4; ++k) text[k] = static_cast<int16_t>(nearby ? static_cast<int32_t>(rng() % 100) - 20 : static_cast<int32_t>(rng()));
        std::memcpy(a + 4 + 0x24, screen, sizeof(screen));
        std::memcpy(a + 0x120, text, sizeof(text));
        std::memcpy(b, a, sizeof(a));
        const int32_t left = wrapint::Add(screen[0], text[0]), top = wrapint::Add(screen[1], text[1]);
        const int32_t right = wrapint::Add(left, text[2]), bottom = wrapint::Add(top, text[3]);
        auto pick = [&](int32_t lo, int32_t hi) {
            switch (rng() % 6) {
            case 0: return wrapint::Sub(lo, 1);
            case 1: return lo;
            case 2: return wrapint::Sub(hi, 1);
            case 3: return hi;
            case 4: return wrapint::Add(lo, static_cast<int32_t>(rng() % 50));
            default: return Coordinate(rng);
            }
        };
        const int32_t x = pick(left, right), y = pick(top, bottom);
        gRetBase = static_cast<uint8_t>(rng() % 5 != 0);

        gTags = {{a + 4, 1}};
        gLog.clear();
        const uint8_t ra = orig(a + 4, x, y);
        const std::vector<Event> la = gLog;

        gTags = {{b + 4, 1}};
        gLog.clear();
        auto *label = static_cast<cTSWinTextLabel *>(reinterpret_cast<cGZWin *>(b + 4));
        const bool rb = label->cTSWinTextLabel::ContainsScreenPoint(x, y);
        const std::vector<Event> lb = gLog;

        ++ctx.cases;
        if ((ra != 0) != rb) ctx.Fail("ContainsScreenPoint(%d, %d), caption %d %d %d %d: original %u, ours %d", x, y, left, top, right, bottom, ra, rb);
        if (!(la == lb)) ctx.Fail("ContainsScreenPoint(%d, %d): calls differ", x, y);
        if (std::memcmp(a, b, sizeof(a)) != 0) ctx.Fail("ContainsScreenPoint: the label changed");
    }
}

// ---------------------------------------------------------------------------------------------------------
// cTSWinListBox::SetArea, 0xb69dd0 (on the cGZWin face at +4): the base SetArea, then with a scroll bar its window's
// height and place. The fake bar's slot 3 hands out three different windows in turn, so which one is measured and
// which moved shows in the log; the list's own width comes from its face's slot 49 (a fake).

namespace {

struct FakeWin {
    void *const *vtable;
};
FakeWin *gBarWindows[3];
int gNextBarWindow = 0;
int32_t gWidths[4]; // the list's own, then each bar window's

void *__fastcall FakeGetWindow(void *self, void *)
{
    Record(3, self);
    return gBarWindows[gNextBarWindow++ % 3];
}
int32_t __fastcall FakeGetWidth(void *self, void *)
{
    const uint32_t tag = TagOf(self);
    Record(49, self);
    return gWidths[tag == 1 ? 0 : tag >= 10 && tag < 13 ? tag - 9 : 0];
}
void __fastcall FakeSetHeight(void *self, void *, int32_t height)
{
    Record(61, self, static_cast<uint32_t>(height));
}
void __fastcall FakeMoveTo(void *self, void *, int32_t x, int32_t y)
{
    Record(66, self, static_cast<uint32_t>(x), static_cast<uint32_t>(y));
}

} // namespace

DIFF_TEST(cTSWinListBox_SetArea, 0xb69dd0)
{
    auto orig = ctx.Original<void(__thiscall *)(void *, int32_t, int32_t, int32_t, int32_t)>(0xb69dd0);
    shape::StandIn base{0x932914, shape::OurVirtualBody<cGZWin>(&cGZWin::SetArea), &BaseSetArea};
    VTable primary(ctx, cTSWinListBox::kVTable, 63);
    VTable win(ctx, cTSWinListBox::kWinVTable, 173);
    win.Set(49, &FakeGetWidth);
    void *barTable[4] = {nullptr, nullptr, nullptr, reinterpret_cast<void *>(&FakeGetWindow)};
    FakeWin bar{barTable};
    std::vector<void *> barWindowTable(173, nullptr);
    barWindowTable[49] = reinterpret_cast<void *>(&FakeGetWidth);
    barWindowTable[61] = reinterpret_cast<void *>(&FakeSetHeight);
    barWindowTable[66] = reinterpret_cast<void *>(&FakeMoveTo);
    FakeWin barWindows[3] = {{barWindowTable.data()}, {barWindowTable.data()}, {barWindowTable.data()}};
    for (int k = 0; k < 3; ++k) gBarWindows[k] = &barWindows[k];
    std::mt19937 rng(0xb69dd0);
    for (int i = 0; i < 1000; ++i) {
        uint8_t a[kBlock], b[kBlock];
        Randomize(rng, a);
        SetPtr(a, 0, primary.Table());
        SetPtr(a, 4, win.Table());
        SetPtr(a, 0x114, i % 6 == 0 ? nullptr : &bar);
        if (i % 2) {
            for (uint32_t off : {0x128u, 0x130u, 0x15cu}) SetWord(a, off, rng() % 40);
        }
        std::memcpy(b, a, sizeof(a));
        const int32_t l = Coordinate(rng), t = Coordinate(rng), r = Coordinate(rng), bt = Coordinate(rng);
        for (int32_t &w : gWidths) w = Coordinate(rng);
        const int start = static_cast<int>(rng() % 3);

        gTags = {{a + 4, 1}, {&bar, 2}, {&barWindows[0], 10}, {&barWindows[1], 11}, {&barWindows[2], 12}};
        gLog.clear();
        gNextBarWindow = start;
        orig(a + 4, l, t, r, bt);
        const std::vector<Event> la = gLog;

        gTags = {{b + 4, 1}, {&bar, 2}, {&barWindows[0], 10}, {&barWindows[1], 11}, {&barWindows[2], 12}};
        gLog.clear();
        gNextBarWindow = start;
        static_cast<cTSWinListBox *>(reinterpret_cast<cGZWin *>(b + 4))->cTSWinListBox::SetArea(l, t, r, bt);
        const std::vector<Event> lb = gLog;

        ++ctx.cases;
        if (!(la == lb)) ctx.Fail("SetArea(%d, %d, %d, %d) run %d: calls differ (original %zu, ours %zu)", l, t, r, bt, i, la.size(), lb.size());
        if (std::memcmp(a, b, sizeof(a)) != 0) ctx.Fail("SetArea: the list changed");
    }
}
