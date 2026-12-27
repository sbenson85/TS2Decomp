// Differential tests for cGZWinListBox, its subobject at +0xf8, and its QueryInterface. Each case builds the same
// random object bytes twice, runs the original on one copy and ours on the other, and compares the result, the log of
// virtual calls (slot, object, arguments), and the object bytes.
//
// Each object is a 0x400-byte block: the primary object at +0, the subobject (its own vtable) at +0xf8. The vtables
// are copies of the original's with the slots the functions call replaced by recording fakes. The fakes take
// __fastcall parameters, so they pop their stack arguments the way a thiscall callee does. Objects are tagged by
// address (primary = 1, subobject = 2) so the logs compare equal across the two copies.
#include "difftest.h"
#include "code_patch.h"
#include "gz/cGZWin.h"
#include "ui/cGZWinListBox.h"

#include <cstring>
#include <random>
#include <vector>

namespace {

struct Event {
    int slot;
    int tag;
    uint32_t a, b;
    bool operator==(const Event &o) const { return slot == o.slot && tag == o.tag && a == o.a && b == o.b; }
};

struct TagEntry {
    const void *object;
    int tag;
};

std::vector<Event> gLog;
std::vector<TagEntry> gTags;

int TagOf(const void *self)
{
    for (const TagEntry &t : gTags)
        if (t.object == self) return t.tag;
    return -1;
}

void Record(int slot, const void *self, uint32_t a = 0, uint32_t b = 0)
{
    gLog.push_back({slot, TagOf(self), a, b});
}

constexpr uint32_t kSub = 0xf8; // the subobject's offset in the object
constexpr size_t kBlock = 0x400;

// Results the fakes return for the next run (set identically before the original and before ours).
uint32_t gRet105 = 0;
uint32_t gRet65 = 0;
uint32_t gRet143 = 0;
bool gRet16 = false;
uint32_t gRet16Out = 0;

uint32_t __fastcall FakeAddRef(void *self, void *)
{
    Record(1, self);
    return 2;
}
uint32_t __fastcall FakeSlot105(void *self, void *)
{
    Record(105, self);
    return gRet105;
}
uint32_t __fastcall FakeSub65(void *self, void *, uint32_t index, uint32_t value)
{
    Record(65, self, index, value);
    return gRet65;
}
uint32_t __fastcall FakeSlot143(void *self, void *, uint32_t value)
{
    Record(143, self, value);
    return gRet143;
}
// Sometimes the fake leaves *out alone (gRet16Write false), so the caller's initial value of the local is what the
// slot-143 call receives: the original's starting value must match ours.
bool gRet16Write = true;
bool __fastcall FakeSub16(void *self, void *, uint32_t value, uint32_t *out)
{
    Record(16, self, value);
    if (gRet16Write) *out = gRet16Out;
    return gRet16;
}
void __fastcall FakeSub83(void *self, void *, uint32_t value)
{
    Record(83, self, value);
}

// cGZWinListBox: primary slot 1 (AddRef) and 105; subobject slot 65.
struct ListVt {
    void *primary[190];
    void *sub[72];
    explicit ListVt(const difftest::Context &ctx)
    {
        std::memcpy(primary, ctx.image.At(cGZWinListBox::kVTable), sizeof(primary));
        std::memcpy(sub, ctx.image.At(cGZWinListBox::kListBoxVTable), sizeof(sub));
        primary[1] = reinterpret_cast<void *>(&FakeAddRef);
        primary[105] = reinterpret_cast<void *>(&FakeSlot105);
        sub[65] = reinterpret_cast<void *>(&FakeSub65);
    }
};

// Fills a block with random bytes and installs the two vtable pointers (primary at +0, subobject at +0xf8).
void Randomize(std::mt19937 &rng, uint8_t *mem, void *const *primVt, void *const *subVt)
{
    for (size_t k = 0; k < kBlock; ++k) mem[k] = static_cast<uint8_t>(rng());
    std::memcpy(mem, &primVt, sizeof(primVt));
    std::memcpy(mem + kSub, &subVt, sizeof(subVt));
}

void Set32(uint8_t *mem, uint32_t offset, uint32_t value)
{
    std::memcpy(mem + offset, &value, sizeof(value));
}

// Interesting values for field checks: the edges plus random bits.
uint32_t Edge(std::mt19937 &rng, int i)
{
    static const uint32_t kEdges[] = {0u, 1u, 0xffffffffu, 0x7fffffffu, 0x80000000u, 0x0000ffffu, 0xff000000u, 0x4000u};
    if (i < static_cast<int>(sizeof(kEdges) / sizeof(kEdges[0])) && i % 2 == 0) return kEdges[i];
    return static_cast<uint32_t>(rng());
}

// The result of a QueryInterface's *ppv as an offset from the object (0xffffffff for null).
uint32_t RelPtr(const void *ptr, const uint8_t *object)
{
    if (!ptr) return 0xffffffffu;
    return static_cast<uint32_t>(static_cast<const uint8_t *>(ptr) - object);
}

// The riids the base cGZWin::QueryInterface stores `this` for (src/rz/QueryInterfaces.h). A null ppv with one of
// these writes through null in the base, so the null-ppv cases avoid them.
bool IsBaseId(uint32_t riid)
{
    return riid == 1 || riid == 0x22ba0121 || riid == 0xe98b2f57;
}

} // namespace

// ---------------------------------------------------------------------------------------------------------
// cGZWinListBox::QueryInterface, 0x9555e8. riid 0x4132242b stores this + 0xf8 (or null) and AddRefs; a null ppv
// fails with no write. Any other riid goes to the base (0x9325d8).

DIFF_TEST(cGZWinListBox_QueryInterface, 0x9555e8)
{
    auto orig = ctx.Original<uint8_t(__thiscall *)(void *, uint32_t, void **)>(0x9555e8);
    ListVt vt(ctx);
    std::mt19937 rng(9401);
    static const uint32_t kRiids[] = {0x4132242bu, 0x4132242bu, 1u, 0x22ba0121u, 0xe98b2f57u, 0x12345678u};
    for (int i = 0; i < 500; ++i) {
        uint8_t a[kBlock], b[kBlock];
        Randomize(rng, a, vt.primary, vt.sub);
        std::memcpy(b, a, sizeof(a));
        uint32_t riid = (i % 3 == 0) ? kRiids[rng() % 6] : kRiids[rng() % 2];
        if (i % 7 == 0) riid = static_cast<uint32_t>(rng());
        bool nullPtr = (rng() % 5) == 0 && !IsBaseId(riid);

        void *outA = nullptr, *outB = nullptr;
        gTags = {{a, 1}, {a + kSub, 2}};
        gLog.clear();
        uint8_t ra = orig(a, riid, nullPtr ? nullptr : &outA);
        std::vector<Event> la = gLog;

        gTags = {{b, 1}, {b + kSub, 2}};
        gLog.clear();
        bool rb = reinterpret_cast<cGZWinListBox *>(b)->cGZWinListBox::QueryInterface(riid, nullPtr ? nullptr : &outB);
        std::vector<Event> lb = gLog;

        ++ctx.cases;
        if ((ra & 0xff) != (rb ? 1 : 0)) ctx.Fail("QueryInterface: al original %u, ours %d", ra, rb ? 1 : 0);
        if (RelPtr(outA, a) != RelPtr(outB, b)) ctx.Fail("QueryInterface: stored pointer differs");
        if (!(la == lb)) ctx.Fail("QueryInterface: calls differ (original %zu, ours %zu)", la.size(), lb.size());
        if (std::memcmp(a, b, sizeof(a)) != 0) ctx.Fail("QueryInterface: object changed");
    }
}

// ---------------------------------------------------------------------------------------------------------
// cGZWinListBoxAt248::vf248_36, 0x95428e: +0x60 = arg1, +0x61 = arg2 (bytes); al = 1.

DIFF_TEST(cGZWinListBox_vf248_36, 0x95428e)
{
    auto orig = ctx.Original<uint8_t(__thiscall *)(void *, uint8_t, uint8_t)>(0x95428e);
    ListVt vt(ctx);
    std::mt19937 rng(9402);
    for (int i = 0; i < 400; ++i) {
        uint8_t a[kBlock], b[kBlock];
        Randomize(rng, a, vt.primary, vt.sub);
        std::memcpy(b, a, sizeof(a));
        uint8_t x = static_cast<uint8_t>(rng() & 1), y = static_cast<uint8_t>(rng() & 1);
        gTags = {{a, 1}, {a + kSub, 2}};
        gLog.clear();
        uint8_t ra = orig(a + kSub, x, y);
        std::vector<Event> la = gLog;

        gTags = {{b, 1}, {b + kSub, 2}};
        gLog.clear();
        bool rb = reinterpret_cast<cGZWinListBox *>(b)->cGZWinListBox::SetScrollbars(x != 0, y != 0);
        std::vector<Event> lb = gLog;

        ++ctx.cases;
        if ((ra & 0xff) != (rb ? 1 : 0)) ctx.Fail("Vf36: al original %u, ours %d", ra, rb ? 1 : 0);
        if (!(la == lb)) ctx.Fail("Vf36: calls differ");
        if (std::memcmp(a, b, sizeof(a)) != 0) ctx.Fail("Vf36: object changed");
    }
}

// ---------------------------------------------------------------------------------------------------------
// cGZWinListBoxAt248::vf248_37, 0x9541ca: *arg1 = +0x60, *arg2 = +0x61 (one byte each); al = 1.

DIFF_TEST(cGZWinListBox_vf248_37, 0x9541ca)
{
    auto orig = ctx.Original<uint8_t(__thiscall *)(void *, uint8_t *, uint8_t *)>(0x9541ca);
    ListVt vt(ctx);
    std::mt19937 rng(9403);
    for (int i = 0; i < 400; ++i) {
        uint8_t a[kBlock], b[kBlock];
        Randomize(rng, a, vt.primary, vt.sub);
        std::memcpy(b, a, sizeof(a));
        int8_t oa[2], ob[2];
        for (int k = 0; k < 2; ++k) oa[k] = ob[k] = static_cast<int8_t>(rng());
        a[0x158] &= 1;
        a[0x159] &= 1;
        b[0x158] = a[0x158];
        b[0x159] = a[0x159];

        gTags = {{a, 1}, {a + kSub, 2}};
        gLog.clear();
        uint8_t ra = orig(a + kSub, reinterpret_cast<uint8_t *>(&oa[0]), reinterpret_cast<uint8_t *>(&oa[1]));
        std::vector<Event> la = gLog;

        gTags = {{b, 1}, {b + kSub, 2}};
        gLog.clear();
        bool rb = reinterpret_cast<cGZWinListBox *>(b)->cGZWinListBox::GetScrollbars(&ob[0], &ob[1]);
        std::vector<Event> lb = gLog;

        ++ctx.cases;
        if ((ra & 0xff) != (rb ? 1 : 0)) ctx.Fail("Vf37: al original %u, ours %d", ra, rb ? 1 : 0);
        if (oa[0] != ob[0] || oa[1] != ob[1]) ctx.Fail("Vf37: outputs differ");
        if (!(la == lb)) ctx.Fail("Vf37: calls differ");
        if (std::memcmp(a, b, sizeof(a)) != 0) ctx.Fail("Vf37: object changed");
    }
}

// ---------------------------------------------------------------------------------------------------------
// cGZWinListBox::ResetColor (slot 44, 0x954276): returns SetColorRGB(index, 0xdeadbeef).

DIFF_TEST(cGZWinListBox_vf248_44, 0x954276)
{
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *, uint32_t)>(0x954276);
    ListVt vt(ctx);
    std::mt19937 rng(9404);
    for (int i = 0; i < 400; ++i) {
        uint8_t a[kBlock], b[kBlock];
        Randomize(rng, a, vt.primary, vt.sub);
        std::memcpy(b, a, sizeof(a));
        uint32_t index = Edge(rng, i);
        gRet65 = static_cast<uint32_t>(rng() & 1);

        gTags = {{a, 1}, {a + kSub, 2}};
        gLog.clear();
        uint32_t ra = orig(a + kSub, index);
        std::vector<Event> la = gLog;

        gTags = {{b, 1}, {b + kSub, 2}};
        gLog.clear();
        bool rb = reinterpret_cast<cGZWinListBox *>(b)->cGZWinListBox::ResetColor(index);
        std::vector<Event> lb = gLog;

        ++ctx.cases;
        if ((ra & 0xff) != (rb ? 1u : 0u)) ctx.Fail("Vf44: al original %x, ours %x", ra & 0xff, rb ? 1u : 0u);
        if (!(la == lb)) ctx.Fail("Vf44: calls differ (original %zu, ours %zu)", la.size(), lb.size());
        if (std::memcmp(a, b, sizeof(a)) != 0) ctx.Fail("Vf44: object changed");
    }
}

// ---------------------------------------------------------------------------------------------------------
// cGZWinListBox::SetOutline (slot 52, 0x955ed0) and SetSunken (slot 54, 0x955c39): one byte stored at
// +0x45 / +0x46, the other byte cleared, then calls primary void cGZWin::Invalidate() (slot 105).
// eax-ignored: original tail-calls void Invalidate(), leaving scratch eax ignored by all callers.

DIFF_TEST(cGZWinListBox_vf248_52, 0x955ed0)
{
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *, uint8_t)>(0x955ed0);
    ListVt vt(ctx);
    std::mt19937 rng(9405);
    for (int i = 0; i < 400; ++i) {
        uint8_t a[kBlock], b[kBlock];
        Randomize(rng, a, vt.primary, vt.sub);
        std::memcpy(b, a, sizeof(a));
        uint8_t value = static_cast<uint8_t>(rng() & 1);
        gRet105 = static_cast<uint32_t>(rng());

        gTags = {{a, 1}, {a + kSub, 2}};
        gLog.clear();
        (void)orig(a + kSub, value);
        std::vector<Event> la = gLog;

        gTags = {{b, 1}, {b + kSub, 2}};
        gLog.clear();
        reinterpret_cast<cGZWinListBox *>(b)->cGZWinListBox::SetOutline(value != 0);
        std::vector<Event> lb = gLog;

        ++ctx.cases;
        if (!(la == lb)) ctx.Fail("Vf52: calls differ (original %zu, ours %zu)", la.size(), lb.size());
        if (std::memcmp(a, b, sizeof(a)) != 0) ctx.Fail("Vf52: object changed");
    }
}

DIFF_TEST(cGZWinListBox_vf248_54, 0x955c39)
{
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *, uint8_t)>(0x955c39);
    ListVt vt(ctx);
    std::mt19937 rng(9406);
    for (int i = 0; i < 400; ++i) {
        uint8_t a[kBlock], b[kBlock];
        Randomize(rng, a, vt.primary, vt.sub);
        std::memcpy(b, a, sizeof(a));
        uint8_t value = static_cast<uint8_t>(rng() & 1);
        gRet105 = static_cast<uint32_t>(rng());

        gTags = {{a, 1}, {a + kSub, 2}};
        gLog.clear();
        (void)orig(a + kSub, value);
        std::vector<Event> la = gLog;

        gTags = {{b, 1}, {b + kSub, 2}};
        gLog.clear();
        reinterpret_cast<cGZWinListBox *>(b)->cGZWinListBox::SetSunken(value != 0);
        std::vector<Event> lb = gLog;

        ++ctx.cases;
        if (!(la == lb)) ctx.Fail("Vf54: calls differ (original %zu, ours %zu)", la.size(), lb.size());
        if (std::memcmp(a, b, sizeof(a)) != 0) ctx.Fail("Vf54: object changed");
    }
}
