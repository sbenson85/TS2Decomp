// Differential tests for nGZSceneDBAnim::cSharedChannel (lane 261116l): the constructor, destructor, deleting
// destructor and SetFlag, and the cISharedChannel face bodies (src/sg/cSharedChannel.cpp). No floating point: the x87
// precision does not apply.
//
// Each trial builds the same object twice in a buffer with canaries (side A for the original, side B for ours): the
// primary vtable and the face vtable are shared copies whose slots are recording fakes, the vbtable is shared and its
// word 1 is varied (0x84 for cSharedChannel itself, larger for a derived class whose face sits further on, so `this` =
// object + 0x88 and the face the bodies call through differ). Every other object the bodies touch (the stream, the
// target, the held object, the owner, its list, groups and items) is a shared fake that records its calls with pointers
// into a side mapped to offsets. Compared: the return value, the recorded calls, the buffer bytes outside the strings,
// and each cRZString member by its vtable word, reference count, size, capacity and text (bytes when short).
#include "difftest.h"
#include "vt_pairs.h"
#include "code_patch.h"
#include "free_recorder.h"
#include "rz/cRZString.h"
#include "sg/cSharedChannel.h"
#include "anim_keys_shared_channel_tables.h"

#include <windows.h>

#include <cstring>
#include <memory>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

using nGZSceneDBAnim::cSharedChannel;
using nGZSceneDBAnim::SharedChannelTypeName;

using Adapters = nGZSceneDBAnim::cSharedChannelAdapters;

template <typename F> void *Addr(F fn) { return reinterpret_cast<void *>(fn); }
void *Addr(const uint8_t *code) { return const_cast<uint8_t *>(code); }

using shared_channel_tables::MapTables;

constexpr uint32_t kBuf = 0x140;
constexpr uint32_t kObj = 0x20; // the object's offset in the buffer
constexpr uint32_t kStringOffsets[3] = {0x0c, 0x2c, 0x60};

// ---- Recording ------------------------------------------------------------------------------------------------------

struct Ev {
    uint32_t k, a, b, c;
    bool operator==(const Ev &o) const { return k == o.k && a == o.a && b == o.b && c == o.c; }
};
std::vector<Ev> gEv;
uintptr_t gBase = 0; // the current side's buffer

// A pointer into the current side becomes a side-independent tag; anything else (the shared fakes) stays as it is.
uint32_t M(const void *p)
{
    const uintptr_t u = reinterpret_cast<uintptr_t>(p);
    if (gBase && u >= gBase && u < gBase + kBuf) return 0xb0000000u + static_cast<uint32_t>(u - gBase);
    return static_cast<uint32_t>(u);
}

void Rec(uint32_t k, uint32_t a = 0, uint32_t b = 0, uint32_t c = 0)
{
    difftest::NotCounted nc;
    gEv.push_back({k, a, b, c});
}

uint32_t Hash(const char *s)
{
    uint32_t h = 2166136261u;
    for (; *s; ++s) h = (h ^ static_cast<uint8_t>(*s)) * 16777619u;
    return h;
}

std::string *StringOf(void *rz) { return reinterpret_cast<std::string *>(static_cast<uint8_t *>(rz) + 4); }

// ---- Fakes ----------------------------------------------------------------------------------------------------------

// An object with a virtual base (the target, the owner's list): vbptr at +4, vbtable {-4, 8}, interface at +12.
const int32_t kVObjVbt[2] = {-4, 8};
struct VObj {
    const void *vt;
    const int32_t *vbptr;
    uint32_t pad;
    const void *ivt;
    uint32_t refs;
};
VObj *VObjOfInterface(void *iface) { return reinterpret_cast<VObj *>(static_cast<uint8_t *>(iface) - 12); }

// Per-side state of the fakes, reset to the trial's values before each side runs.
struct FakeState {
    // face slots
    void *owner = nullptr;   // slot 6
    void *target15 = nullptr; // slot 15
    uint32_t w16 = 0, w21 = 0, w22 = 0, w28 = 0;
    // primary slot 1
    void *p1 = nullptr;
    uint32_t six = 0; // slot 6 of what primary slot 1 returns
    // Read's stream
    void *held = nullptr;
    void *readTarget = nullptr;
    uint32_t words[4] = {};
    const char *strings[2] = {};
    // Write's stream
    uint32_t ret = 0;
    // re-entry: the first target Release writes `reenterValue` at `reenter`
    uint32_t *reenter = nullptr;
    uint32_t reenterValue = 0;
    // the list
    uint32_t groups = 0;
    uint32_t items[4] = {};
    const char *names[4][5] = {};
};
FakeState gF;
uint32_t gWordAt = 0, gStringAt = 0;

uint32_t __fastcall FkBad(void *self, void *) { Rec(0xbad, M(self)); return 0; }

// primary
void *__fastcall FkP0(void *self, void *, uint32_t flags) { Rec(0x100, M(self), flags); return self; }
void *__fastcall FkP1(void *self, void *) { Rec(0x101, M(self)); return gF.p1; }
uint32_t __fastcall FkSix(void *self, void *) { Rec(0x106, M(self)); return gF.six; }

// face
uint32_t __fastcall FkF1(void *self, void *) { Rec(0x201, M(self)); return 0x2001; }
void *__fastcall FkF6(void *self, void *) { Rec(0x206, M(self)); return gF.owner; }
uint32_t __fastcall FkF7(void *self, void *, void *target, uint32_t word) { Rec(0x207, M(self), M(target), word); return 0x2007; }
void *__fastcall FkF15(void *self, void *) { Rec(0x20f, M(self)); return gF.target15; }
uint32_t __fastcall FkF16(void *self, void *) { Rec(0x210, M(self)); return gF.w16; }
uint32_t __fastcall FkF21(void *self, void *) { Rec(0x215, M(self)); return gF.w21; }
uint32_t __fastcall FkF22(void *self, void *) { Rec(0x216, M(self)); return gF.w22; }
uint32_t __fastcall FkF28(void *self, void *) { Rec(0x21c, M(self)); return gF.w28; }

// targets and the list's interface
uint32_t __fastcall FkVAddRef(void *self, void *) { Rec(0x301, M(VObjOfInterface(self))); return ++VObjOfInterface(self)->refs; }
uint32_t __fastcall FkVRelease(void *self, void *)
{
    Rec(0x302, M(VObjOfInterface(self)));
    if (gF.reenter) {
        *gF.reenter = gF.reenterValue;
        gF.reenter = nullptr;
    }
    return 0x7000 + --VObjOfInterface(self)->refs;
}
uint32_t __fastcall FkHeldRelease(void *self, void *) { Rec(0x402, M(self)); return 0x4e1d; }

// Read's stream
uint32_t __fastcall FkR10(void *self, void *) { Rec(0x50a, M(self)); return gF.words[gWordAt++ & 3]; }
uint32_t __fastcall FkR22(void *self, void *, void *string)
{
    Rec(0x516, M(self), M(string));
    difftest::NotCounted nc;
    StringOf(string)->assign(gF.strings[gStringAt++ & 1]);
    return 0x5016;
}
uint32_t __fastcall FkR24(void *self, void *, uint32_t iid, void **out)
{
    Rec(0x518, M(self), iid);
    *out = gF.readTarget;
    if (gF.readTarget) ++static_cast<VObj *>(gF.readTarget)->refs;
    return 0x5018;
}
uint32_t __fastcall FkR26(void *self, void *, void **out) { Rec(0x51a, M(self)); *out = gF.held; return 0x501a; }

// Write's stream
uint32_t __fastcall FkW10(void *self, void *, uint32_t word) { Rec(0x60a, M(self), word); return ++gF.ret; }
uint32_t __fastcall FkW24(void *self, void *, void *string)
{
    Rec(0x618, M(self), M(string), Hash(StringOf(string)->c_str()));
    return ++gF.ret;
}
uint32_t __fastcall FkW25(void *self, void *, void *object) { Rec(0x619, M(self), M(object)); return ++gF.ret; }
uint32_t __fastcall FkW28(void *self, void *, SharedChannelTypeName *record)
{
    const uint8_t *s = static_cast<const uint8_t *>(record->name);
    uint32_t refs = 0;
    std::memcpy(&refs, s + 0x1c, 4);
    Rec(0x61c, M(self), Hash(reinterpret_cast<const char *>(s + 4)) ^ refs, record->typeId * 31 + record->count);
    return ++gF.ret;
}

// the owner, list, groups, items
struct Group {
    const void *vt;
    uint32_t index;
};
struct Item {
    const void *vt;
    uint32_t g, i;
};
VObj gList;
Group gGroups[4];
Item gItems[4][5];
bool __fastcall FkOwnerQI(void *self, void *, uint32_t iid, void **out)
{
    Rec(0x700, M(self), iid);
    *out = &gList;
    return true;
}
uint32_t __fastcall FkList51(void *self, void *) { Rec(0x733, M(self)); return gF.groups; }
void *__fastcall FkList21(void *self, void *, uint32_t g) { Rec(0x715, M(self), g); return &gGroups[g]; }
uint32_t __fastcall FkGroup36(void *self, void *) { Rec(0x824, static_cast<Group *>(self)->index); return gF.items[static_cast<Group *>(self)->index]; }
void *__fastcall FkGroup20(void *self, void *, uint32_t i)
{
    const uint32_t g = static_cast<Group *>(self)->index;
    Rec(0x814, g, i);
    return &gItems[g][i];
}
const char *__fastcall FkItem26(void *self, void *)
{
    const Item *item = static_cast<Item *>(self);
    Rec(0x91a, item->g, item->i);
    return gF.names[item->g][item->i];
}
uint32_t __fastcall FkString16(void *self, void *, void *from)
{
    Rec(0xa10, M(self), M(from), Hash(StringOf(from)->c_str()));
    return 0xa010;
}

// The vtables. Every slot not listed is FkBad.
const void *gPrimVt[3];
const void *gFaceVt[29];
const void *gTargetIVt[3];
const void *gHeldVt[3];
const void *gSixVt[7];
const void *gReadVt[27];
const void *gWriteVt[29];
const void *gOwnerVt[1];
const void *gListVt[52];
const void *gGroupVt[37];
const void *gItemVt[27];
const void *gStringFakeVt[17];
VObj gTargets[3];
struct Plain {
    const void *vt;
} gHeld, gSix, gReadStream, gWriteStream, gOwner, gStringFake;

template <size_t N> void Fill(const void *(&vt)[N])
{
    for (auto &slot : vt) slot = reinterpret_cast<const void *>(&FkBad);
}

template <typename F> const void *P(F f) { return reinterpret_cast<const void *>(f); }

// A stack word for vtfaces::CallSlot (the slots test's arguments).
uint32_t W(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }

int32_t gVbt[2] = {-4, 0x84};

void InitFakes()
{
    Fill(gPrimVt);
    gPrimVt[0] = P(&FkP0);
    gPrimVt[1] = P(&FkP1);
    Fill(gFaceVt);
    gFaceVt[1] = P(&FkF1);
    gFaceVt[6] = P(&FkF6);
    gFaceVt[7] = P(&FkF7);
    gFaceVt[15] = P(&FkF15);
    gFaceVt[16] = P(&FkF16);
    gFaceVt[21] = P(&FkF21);
    gFaceVt[22] = P(&FkF22);
    gFaceVt[28] = P(&FkF28);
    Fill(gTargetIVt);
    gTargetIVt[1] = P(&FkVAddRef);
    gTargetIVt[2] = P(&FkVRelease);
    Fill(gHeldVt);
    gHeldVt[2] = P(&FkHeldRelease);
    Fill(gSixVt);
    gSixVt[6] = P(&FkSix);
    Fill(gReadVt);
    gReadVt[10] = P(&FkR10);
    gReadVt[22] = P(&FkR22);
    gReadVt[24] = P(&FkR24);
    gReadVt[26] = P(&FkR26);
    Fill(gWriteVt);
    gWriteVt[10] = P(&FkW10);
    gWriteVt[24] = P(&FkW24);
    gWriteVt[25] = P(&FkW25);
    gWriteVt[28] = P(&FkW28);
    gOwnerVt[0] = P(&FkOwnerQI);
    Fill(gListVt);
    gListVt[21] = P(&FkList21);
    gListVt[51] = P(&FkList51);
    Fill(gGroupVt);
    gGroupVt[20] = P(&FkGroup20);
    gGroupVt[36] = P(&FkGroup36);
    Fill(gItemVt);
    gItemVt[26] = P(&FkItem26);
    Fill(gStringFakeVt);
    gStringFakeVt[16] = P(&FkString16);
    for (VObj &t : gTargets) t = {gHeldVt, kVObjVbt, 0, gTargetIVt, 0};
    gList = {gListVt, kVObjVbt, 0, gTargetIVt, 0};
    gHeld.vt = gHeldVt;
    gSix.vt = gSixVt;
    gReadStream.vt = gReadVt;
    gWriteStream.vt = gWriteVt;
    gOwner.vt = gOwnerVt;
    gStringFake.vt = gStringFakeVt;
    for (uint32_t g = 0; g < 4; ++g) {
        gGroups[g] = {gGroupVt, g};
        for (uint32_t i = 0; i < 5; ++i) gItems[g][i] = {gItemVt, g, i};
    }
}

// ---- Sides ----------------------------------------------------------------------------------------------------------

const char *const kNames[] = {"", "a", "l", "l_", "r_", "l_hand", "r_foot", "L_hand", "R_thigh", "spine1",
                              "l_upperarm_twist_bone_extra", "r_forearm_roll_long_name", "root_trans", "joint_l",
                              "lr_", "r_l_", "x_l_y", "l_r_", "Hand", "HAND", "hand", "hAnD", "auskel_root_bone_name"};
constexpr int kNameCount = sizeof(kNames) / sizeof(kNames[0]);

struct Shape {
    uint32_t vbt1 = 0x84;
    uint32_t seed = 0;
    std::string strings[3];
    uint32_t refs[3] = {};
    void *target = nullptr;
    uint32_t refCount = 0;
};

struct Side {
    alignas(16) uint8_t buf[kBuf];
    uint8_t *Obj() { return buf + kObj; }
    cSharedChannel *Channel() { return reinterpret_cast<cSharedChannel *>(Obj()); }
    uint8_t *Face() { return Obj() + 0x88; }
    void *String(int k) { return Obj() + kStringOffsets[k]; }
};

void Build(Side &s, const Shape &shape)
{
    std::mt19937 fill(shape.seed);
    for (uint8_t &b : s.buf) b = static_cast<uint8_t>(fill());
    uint8_t *o = s.Obj();
    *reinterpret_cast<const void **>(o) = gPrimVt;
    *reinterpret_cast<const int32_t **>(o + 4) = gVbt;
    std::memcpy(o + 8, &shape.refCount, 4);
    for (int k = 0; k < 3; ++k) {
        uint8_t *p = o + kStringOffsets[k];
        *reinterpret_cast<const void **>(p) = GameAddress<void>(cRZString::kVTable); // the game's table on both sides
        new (p + 4) std::string(shape.strings[k]);
        std::memcpy(p + 0x1c, &shape.refs[k], 4);
    }
    *reinterpret_cast<void **>(o + 0x54) = shape.target;
    *reinterpret_cast<int32_t *>(o + shape.vbt1) = static_cast<int32_t>(shape.vbt1) - 0x84;
    *reinterpret_cast<const void **>(o + 4 + shape.vbt1) = gFaceVt;
}

void Teardown(Side &s)
{
    for (int k = 0; k < 3; ++k) std::destroy_at(StringOf(s.String(k)));
}

// Compares two sides. `destroyed`: the strings were destroyed; then a string that was long before compares only its
// first character (the rest of its buffer keeps the freed pointer's bytes).
void Compare(difftest::Context &ctx, const char *what, Side &a, Side &b, bool destroyed = false,
             const bool *wasLong = nullptr)
{
    uint32_t i = 0;
    while (i < kBuf) {
        bool inString = false;
        for (uint32_t off : kStringOffsets)
            if (i >= kObj + off && i < kObj + off + 0x20) inString = true;
        if (!inString && a.buf[i] != b.buf[i]) {
            ctx.Fail("%s: object byte +0x%x differs (%02x, ours %02x)", what, i - kObj, a.buf[i], b.buf[i]);
            return;
        }
        ++i;
    }
    for (int k = 0; k < 3; ++k) {
        const uint8_t *pa = static_cast<uint8_t *>(a.String(k)), *pb = static_cast<uint8_t *>(b.String(k));
        if (!vtpair::SameBytes(pa, pb, 4) || !vtpair::SameBytes(pa + 0x14, pb + 0x14, 12)) {
            ctx.Fail("%s: string +0x%x header differs", what, kStringOffsets[k]);
            continue;
        }
        uint32_t cap;
        std::memcpy(&cap, pa + 0x18, 4);
        if (destroyed && wasLong && wasLong[k]) {
            if (pa[4] != pb[4]) ctx.Fail("%s: string +0x%x first character", what, kStringOffsets[k]);
        } else if (cap <= 15) {
            if (std::memcmp(pa + 4, pb + 4, 16) != 0) ctx.Fail("%s: string +0x%x buffer differs", what, kStringOffsets[k]);
        } else {
            const std::string *sa = StringOf(a.String(k)), *sb = StringOf(b.String(k));
            if (std::memcmp(sa->c_str(), sb->c_str(), sa->size() + 1) != 0)
                ctx.Fail("%s: string +0x%x text differs", what, kStringOffsets[k]);
        }
    }
}

void CompareEvents(difftest::Context &ctx, const char *what, const std::vector<Ev> &a, const std::vector<Ev> &b)
{
    if (a.size() != b.size()) {
        ctx.Fail("%s: %u calls, ours %u", what, unsigned(a.size()), unsigned(b.size()));
    }
    const size_t n = a.size() < b.size() ? a.size() : b.size();
    for (size_t i = 0; i < n; ++i)
        if (!(a[i] == b[i])) {
            ctx.Fail("%s: call %u differs (%x %x %x %x, ours %x %x %x %x)", what, unsigned(i), a[i].k, a[i].a, a[i].b,
                     a[i].c, b[i].k, b[i].a, b[i].b, b[i].c);
            return;
        }
}

// Runs `call` on side s with the fakes reset to `fakes` and the targets' counts zeroed; returns its events.
template <typename F> std::vector<Ev> RunSide(Side &s, const FakeState &fakes, F call)
{
    gF = fakes;
    gWordAt = gStringAt = 0;
    for (VObj &t : gTargets) t.refs = 0;
    gList.refs = 0;
    gEv.clear();
    gBase = reinterpret_cast<uintptr_t>(s.buf);
    if (gF.reenter) gF.reenter = reinterpret_cast<uint32_t *>(s.Obj() + 0x54);
    call();
    gBase = 0;
    return gEv;
}

const char *Pick(std::mt19937 &rng) { return kNames[rng() % kNameCount]; }

std::string RandomText(std::mt19937 &rng)
{
    switch (rng() % 6) {
    case 0: return std::string(Pick(rng)) + Pick(rng) + Pick(rng);
    case 1: return std::string(16 + rng() % 40, static_cast<char>('a' + rng() % 26));
    case 2: return std::string(0x1000 + rng() % 64, 'z'); // the big-block allocation
    default: return Pick(rng);
    }
}

void *PickTarget(std::mt19937 &rng) { return rng() % 3 == 0 ? nullptr : &gTargets[rng() % 3]; }

Shape RandomShape(std::mt19937 &rng)
{
    static const uint32_t kVbt1[] = {0x84, 0x84, 0x94, 0xb4};
    Shape shape;
    shape.vbt1 = kVbt1[rng() % 4];
    shape.seed = rng();
    for (int k = 0; k < 3; ++k) {
        shape.strings[k] = RandomText(rng);
        shape.refs[k] = rng() % 3;
    }
    shape.target = PickTarget(rng);
    shape.refCount = rng() % 3 == 0 ? 1 : rng() % 50;
    return shape;
}

struct Trial {
    Side a, b;
    Shape shape;
    // clearSwapped: half the time the swapped name starts empty (as after construction; Read and SetName append to it).
    void Setup(std::mt19937 &rng, bool clearSwapped = false)
    {
        shape = RandomShape(rng);
        if (clearSwapped && rng() % 2) shape.strings[1].clear();
        gVbt[1] = static_cast<int32_t>(shape.vbt1);
        Build(a, shape);
        Build(b, shape);
    }
};

void Init()
{
    static bool done = false;
    if (!done) {
        InitFakes();
        gEv.reserve(4096);
        done = true;
    }
}

} // namespace

// ---- Tests ------------------------------------------------------------------------------------------------------------

DIFF_TEST(AnimKeys_SharedChannel_Construct, 0x9d8fc0)
{
    Init();
    std::mt19937 rng(0x5c01);
    auto orig = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x9d8fc0);
    auto ours = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(Addr(&nGZSceneDBAnim::AN_cSharedChannel_Constructor));
    for (int t = 0; t < 400; ++t) {
        static const uint32_t kVbt1[] = {0x84, 0x94, 0xb4, 0xc4};
        Side a, b;
        const uint32_t seed = rng();
        std::mt19937 fa(seed), fb(seed);
        for (uint8_t &x : a.buf) x = static_cast<uint8_t>(fa());
        for (uint8_t &x : b.buf) x = static_cast<uint8_t>(fb());
        gVbt[1] = static_cast<int32_t>(kVbt1[rng() % 4]);
        *reinterpret_cast<const int32_t **>(a.Obj() + 4) = gVbt;
        *reinterpret_cast<const int32_t **>(b.Obj() + 4) = gVbt;
        const uint32_t flag = rng() % 4 == 0 ? rng() : rng() % 2;
        void *ra = orig(a.Obj(), flag);
        void *rb = ours(b.Obj(), flag);
        MapTables(b.Obj());
        ++ctx.cases;
        if (M(ra) - M(a.Obj()) != 0 || rb != b.Obj()) ctx.Fail("Construct: return value");
        if (!vtpair::SameBytes(a.buf, b.buf, kBuf)) ctx.Fail("Construct: buffer differs (vbt1 0x%x)", gVbt[1]);
        if (*reinterpret_cast<void **>(b.Obj()) != ctx.image.At(cSharedChannel::kVTable)) ctx.Fail("Construct: vtable");
        if (*reinterpret_cast<void **>(b.Obj() + 4 + gVbt[1]) != ctx.image.At(cSharedChannel::kFaceVTable))
            ctx.Fail("Construct: face vtable");
        if (!vtpair::IsTableOf(vtpair::WordAt(b.Obj(), 0x0c), vtpair::Side::Ours, 0xd9b470)) ctx.Fail("Construct: string vtable");
    }
}

DIFF_TEST(AnimKeys_SharedChannel_Destruct, 0x9d90c0)
{
    Init();
    std::mt19937 rng(0x5c02);
    auto orig = ctx.Original<void(__thiscall *)(void *)>(0x9d90c0);
    auto ours = reinterpret_cast<void(__thiscall *)(void *)>(Addr(&Adapters::Destruct));
    for (int t = 0; t < 600; ++t) {
        Trial tr;
        tr.Setup(rng);
        bool wasLong[3];
        for (int k = 0; k < 3; ++k) wasLong[k] = tr.shape.strings[k].size() > 15;
        FakeState fakes;
        if (rng() % 3 == 0) {
            fakes.reenter = reinterpret_cast<uint32_t *>(1); // set per side by RunSide
            fakes.reenterValue = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(PickTarget(rng)));
        }
        long long blocksA, blocksB;
        std::vector<Ev> ea = RunSide(tr.a, fakes, [&] {
            difftest::AllocationCounter count;
            orig(tr.a.Obj());
            blocksA = count.Blocks();
        });
        std::vector<Ev> eb = RunSide(tr.b, fakes, [&] {
            difftest::AllocationCounter count;
            ours(tr.b.Obj());
            blocksB = count.Blocks();
        });
        MapTables(tr.b.Obj());
        ++ctx.cases;
        CompareEvents(ctx, "Destruct", ea, eb);
        Compare(ctx, "Destruct", tr.a, tr.b, true, wasLong);
        if (blocksA != blocksB) ctx.Fail("Destruct: blocks freed %lld, ours %lld", -blocksA, -blocksB);
        if (*reinterpret_cast<void **>(tr.b.Obj()) != ctx.image.At(cSharedChannel::kVTable)) ctx.Fail("Destruct: vtable");
        // destroyed: nothing left to free
    }
}

// The order the destructor frees its three strings' long buffers in: the text (+0x60), then the swapped name (+0x2c), then
// the name (+0x0c). Every string is long, so each frees a distinct block; both sides' deletes are recorded and compared
// with the order the original makes them in.
DIFF_TEST(AnimKeys_SharedChannel_DestructFreeOrder, 0x9d90c0)
{
    Init();
    std::mt19937 rng(0x5c0a);
    auto orig = ctx.Original<void(__thiscall *)(void *)>(0x9d90c0);
    auto ours = reinterpret_cast<void(__thiscall *)(void *)>(Addr(&Adapters::Destruct));
    shape::DeleteRecorder deletes;
    for (int t = 0; t < 40; ++t) {
        Trial tr;
        tr.Setup(rng);
        for (int k = 0; k < 3; ++k) tr.shape.strings[k] = std::string(20 + rng() % 40, static_cast<char>('a' + k));
        Build(tr.a, tr.shape);
        Build(tr.b, tr.shape);
        FakeState fakes;
        void *blocks[2][3];
        Side *sides[2] = {&tr.a, &tr.b};
        for (int s = 0; s < 2; ++s)
            for (int k = 0; k < 3; ++k) blocks[s][k] = *reinterpret_cast<void **>(static_cast<uint8_t *>(sides[s]->String(k)) + 4);
        int order[2][3];
        for (int s = 0; s < 2; ++s) {
            RunSide(*sides[s], fakes, [&] {
                deletes.Begin();
                if (s == 0) orig(sides[s]->Obj());
                else ours(sides[s]->Obj());
                deletes.End();
            });
            int n = 0;
            for (int i = 0; i < deletes.Count() && n < 3; ++i)
                for (int k = 0; k < 3; ++k)
                    if (deletes.At(i).block == blocks[s][k]) order[s][n++] = k;
            if (n != 3) ctx.Fail("DestructFreeOrder: side %d freed %d of the 3 long buffers", s, n);
            else if (s == 1 && std::memcmp(order[0], order[1], sizeof order[0]) != 0)
                ctx.Fail("DestructFreeOrder: freed %d,%d,%d, original %d,%d,%d", order[1][0], order[1][1], order[1][2], order[0][0],
                         order[0][1], order[0][2]);
            deletes.Release();
        }
        ++ctx.cases;
    }
}

DIFF_TEST(AnimKeys_SharedChannel_DeletingDestructor, 0x9d9240)
{
    Init();
    std::mt19937 rng(0x5c03);
    auto orig = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x9d9240);
    auto ours = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(Addr(&Adapters::DeletingDestructor));
    for (int t = 0; t < 300; ++t) {
        Shape shape = RandomShape(rng);
        shape.vbt1 = 0x84;
        gVbt[1] = 0x84;
        const uint32_t flags = rng() % 2 ? 1u : (rng() % 2 ? 0u : (rng() & ~1u));
        // The object is a heap block of its own here: flag 1 frees it.
        uint8_t *oa = static_cast<uint8_t *>(::operator new(cSharedChannel::kSize));
        uint8_t *ob = static_cast<uint8_t *>(::operator new(cSharedChannel::kSize));
        for (uint8_t *o : {oa, ob}) {
            std::mt19937 fill(shape.seed);
            for (uint32_t i = 0; i < cSharedChannel::kSize; ++i) o[i] = static_cast<uint8_t>(fill());
            *reinterpret_cast<const void **>(o) = gPrimVt;
            *reinterpret_cast<const int32_t **>(o + 4) = gVbt;
            for (int k = 0; k < 3; ++k) {
                uint8_t *p = o + kStringOffsets[k];
                *reinterpret_cast<const void **>(p) = GameAddress<void>(cRZString::kVTable); // the game's table on both sides
                new (p + 4) std::string(shape.strings[k]);
            }
            *reinterpret_cast<void **>(o + 0x54) = shape.target;
            *reinterpret_cast<int32_t *>(o + 0x84) = 0;
            *reinterpret_cast<const void **>(o + 0x88) = gFaceVt;
        }
        FakeState fakes;
        long long blocksA = 0, blocksB = 0;
        bool freedA = false, freedB = false;
        void *ra = nullptr, *rb = nullptr;
        gEv.clear();
        for (VObj &x : gTargets) x.refs = 0;
        gF = fakes;
        gBase = reinterpret_cast<uintptr_t>(oa) - kObj; // M maps the block like a side's object
        {
            difftest::FreeRecorder freed;
            difftest::AllocationCounter count;
            ra = orig(oa, flags);
            blocksA = count.Blocks();
            freedA = freed.Freed(oa);
        }
        std::vector<Ev> ea = gEv;
        gEv.clear();
        for (VObj &x : gTargets) x.refs = 0;
        gF = fakes;
        gBase = reinterpret_cast<uintptr_t>(ob) - kObj;
        {
            difftest::FreeRecorder freed;
            difftest::AllocationCounter count;
            rb = ours(ob, flags);
            blocksB = count.Blocks();
            freedB = freed.Freed(ob);
        }
        gBase = 0;
        ++ctx.cases;
        CompareEvents(ctx, "DeletingDestructor", ea, gEv);
        if (ra != oa || rb != ob) ctx.Fail("DeletingDestructor: return value");
        if (freedA != freedB || freedA != ((flags & 1) != 0)) ctx.Fail("DeletingDestructor: object freed %d, ours %d", freedA, freedB);
        if (blocksA != blocksB) ctx.Fail("DeletingDestructor: blocks %lld, ours %lld", blocksA, blocksB);
        if (!(flags & 1)) {
            MapTables(ob);
            if (std::memcmp(oa, ob, 0x0c) != 0 || std::memcmp(oa + 0x4c, ob + 0x4c, 0x14) != 0 ||
                std::memcmp(oa + 0x80, ob + 0x80, 0x0c) != 0)
                ctx.Fail("DeletingDestructor: object differs");
            ::operator delete(oa);
            ::operator delete(ob);
        }
    }
}

DIFF_TEST(AnimKeys_SharedChannel_SetFlag, 0x9d9800)
{
    Init();
    std::mt19937 rng(0x5c04);
    auto orig = ctx.Original<void(__thiscall *)(void *, uint32_t)>(0x9d9800);
    auto ours = reinterpret_cast<void(__thiscall *)(void *, uint32_t)>(Addr(&Adapters::SetFlag));
    for (int t = 0; t < 200; ++t) {
        Trial tr;
        tr.Setup(rng);
        const uint32_t value = rng() % 3 == 0 ? rng() : rng() % 2;
        orig(tr.a.Obj(), value);
        ours(tr.b.Obj(), value);
        ++ctx.cases;
        Compare(ctx, "SetFlag", tr.a, tr.b);
        Teardown(tr.a);
        Teardown(tr.b);
    }
}

DIFF_TEST(AnimKeys_SharedChannel_QueryInterface, 0x9d95d0)
{
    Init();
    std::mt19937 rng(0x5c05);
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *, uint32_t, void **)>(0x9d95d0);
    auto ours = reinterpret_cast<uint32_t(__thiscall *)(void *, uint32_t, void **)>(Addr(&Adapters::QueryInterface));
    static const uint32_t kIids[] = {1, 0x5b0aaa74, 0xbb11a53e, 0xfb01a840, 0, 2, 0x5b0aaa73, 0x5b0aaa75, 0xbb11a53d,
                                     0xbb11a53f, 0xfb01a83f, 0xfb01a841, 0xffffffff, 0x7b007916};
    for (int t = 0; t < 1000; ++t) {
        Trial tr;
        tr.Setup(rng);
        const uint32_t iid = rng() % 4 == 0 ? rng() : kIids[rng() % 14];
        const bool nullOut = rng() % 8 == 0;
        void *outA = reinterpret_cast<void *>(0x1234), *outB = outA;
        uint32_t ra = 0, rb = 0;
        FakeState fakes;
        std::vector<Ev> ea = RunSide(tr.a, fakes, [&] { ra = orig(tr.a.Face(), iid, nullOut ? nullptr : &outA); });
        std::vector<Ev> eb = RunSide(tr.b, fakes, [&] { rb = ours(tr.b.Face(), iid, nullOut ? nullptr : &outB); });
        ++ctx.cases;
        if ((ra & 0xff) != (rb & 0xff)) ctx.Fail("QueryInterface: al %x, ours %x (iid %x)", ra & 0xff, rb & 0xff, iid);
        gBase = reinterpret_cast<uintptr_t>(tr.a.buf);
        const uint32_t ma = M(outA);
        gBase = reinterpret_cast<uintptr_t>(tr.b.buf);
        const uint32_t mb = M(outB);
        gBase = 0;
        if (ma != mb) ctx.Fail("QueryInterface: *ppv %x, ours %x", ma, mb);
        CompareEvents(ctx, "QueryInterface", ea, eb);
        Compare(ctx, "QueryInterface", tr.a, tr.b);
        Teardown(tr.a);
        Teardown(tr.b);
    }
}

DIFF_TEST(AnimKeys_SharedChannel_AddRefRelease, 0x9d9760)
{
    Init();
    std::mt19937 rng(0x5c06);
    using Fn = uint32_t(__thiscall *)(void *);
    const Fn origs[2] = {ctx.Original<Fn>(0x9d9270), ctx.Original<Fn>(0x9d9760)};
    const Fn ourss[2] = {reinterpret_cast<Fn>(Addr(&Adapters::AddRef)),
                         reinterpret_cast<Fn>(Addr(&Adapters::Release))};
    for (int t = 0; t < 1000; ++t) {
        Trial tr;
        tr.Setup(rng);
        const int which = t & 1;
        uint32_t ra = 0, rb = 0;
        FakeState fakes;
        std::vector<Ev> ea = RunSide(tr.a, fakes, [&] { ra = origs[which](tr.a.Face()); });
        std::vector<Ev> eb = RunSide(tr.b, fakes, [&] { rb = ourss[which](tr.b.Face()); });
        ++ctx.cases;
        if (ra != rb) ctx.Fail("%s: returned %u, ours %u", which ? "Release" : "AddRef", ra, rb);
        CompareEvents(ctx, which ? "Release" : "AddRef", ea, eb);
        Compare(ctx, which ? "Release" : "AddRef", tr.a, tr.b);
        Teardown(tr.a);
        Teardown(tr.b);
    }
}

DIFF_TEST(AnimKeys_SharedChannel_Read, 0x9d9640)
{
    Init();
    std::mt19937 rng(0x5c07);
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *, void *)>(0x9d9640);
    auto ours = reinterpret_cast<uint32_t(__thiscall *)(void *, void *)>(Addr(&Adapters::Read));
    std::vector<std::string> texts;
    for (int t = 0; t < 1500; ++t) {
        Trial tr;
        tr.Setup(rng, true);
        texts = {RandomText(rng), RandomText(rng)};
        FakeState fakes;
        fakes.held = rng() % 2 ? &gHeld : nullptr;
        fakes.readTarget = PickTarget(rng);
        for (uint32_t &w : fakes.words) w = rng() % 3 == 0 ? rng() % 2 : rng();
        fakes.strings[0] = texts[0].c_str();
        fakes.strings[1] = texts[1].c_str();
        uint32_t ra = 0, rb = 0;
        std::vector<Ev> ea = RunSide(tr.a, fakes, [&] { ra = orig(tr.a.Face(), &gReadStream); });
        std::vector<Ev> eb = RunSide(tr.b, fakes, [&] { rb = ours(tr.b.Face(), &gReadStream); });
        ++ctx.cases;
        if (ra != rb) ctx.Fail("Read: returned %x, ours %x", ra, rb);
        CompareEvents(ctx, "Read", ea, eb);
        Compare(ctx, "Read", tr.a, tr.b);
        Teardown(tr.a);
        Teardown(tr.b);
    }
}

DIFF_TEST(AnimKeys_SharedChannel_GetTypeName, 0x9d9880)
{
    Init();
    HANDLE heap = GetProcessHeap();
    std::mt19937 rng(0x5c08);
    auto orig = ctx.Original<SharedChannelTypeName *(__thiscall *)(void *, SharedChannelTypeName *)>(0x9d9880);
    auto ours = reinterpret_cast<SharedChannelTypeName *(__thiscall *)(void *, SharedChannelTypeName *)>(
        Addr(&Adapters::GetTypeName));
    for (int t = 0; t < 100; ++t) {
        Trial tr;
        tr.Setup(rng);
        SharedChannelTypeName a = {reinterpret_cast<void *>(0x11111111), 0x22222222, 0x33333333}, b = a;
        long long blocksA, blocksB;
        SharedChannelTypeName *ra, *rb;
        {
            difftest::AllocationCounter count;
            ra = orig(tr.a.Face(), &a);
            blocksA = count.Blocks();
        }
        {
            difftest::AllocationCounter count;
            rb = ours(tr.b.Face(), &b);
            blocksB = count.Blocks();
        }
        ++ctx.cases;
        if (ra != &a || rb != &b) ctx.Fail("GetTypeName: return value");
        if (a.typeId != b.typeId || a.count != b.count) ctx.Fail("GetTypeName: id or count differ");
        if (blocksA != blocksB) ctx.Fail("GetTypeName: blocks %lld, ours %lld", blocksA, blocksB);
        const uint8_t *sa = static_cast<const uint8_t *>(a.name), *sb = static_cast<const uint8_t *>(b.name);
        if (!sa || !sb || !HeapValidate(heap, 0, sa) || !HeapValidate(heap, 0, sb)) {
            ctx.Fail("GetTypeName: string block missing");
        } else {
            if (!vtpair::SameBytes(sa, sb, 0x20)) ctx.Fail("GetTypeName: string object differs");
            if (HeapSize(heap, 0, sa) != HeapSize(heap, 0, sb)) ctx.Fail("GetTypeName: block sizes differ");
            if (!vtpair::IsTableOf(vtpair::WordAt(sb), vtpair::Side::Ours, 0xd9b470)) ctx.Fail("GetTypeName: string vtable");
            if (std::strcmp(reinterpret_cast<const char *>(sb + 4), "cSharedChannel") != 0) ctx.Fail("GetTypeName: text");
        }
        Compare(ctx, "GetTypeName", tr.a, tr.b);
        ::operator delete(a.name);
        ::operator delete(b.name);
        Teardown(tr.a);
        Teardown(tr.b);
    }
}

DIFF_TEST(AnimKeys_SharedChannel_Write, 0x9d9940)
{
    Init();
    std::mt19937 rng(0x5c09);
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *, void *)>(0x9d9940);
    auto ours = reinterpret_cast<uint32_t(__thiscall *)(void *, void *)>(Addr(&Adapters::Write));
    for (int t = 0; t < 1000; ++t) {
        Trial tr;
        tr.Setup(rng);
        FakeState fakes;
        fakes.target15 = PickTarget(rng);
        fakes.w16 = rng();
        fakes.w21 = rng();
        fakes.w22 = rng();
        fakes.w28 = rng() % 3 == 0 ? rng() % 2 : rng();
        fakes.ret = rng();
        uint32_t ra = 0, rb = 0;
        long long blocksA = 0, blocksB = 0;
        std::vector<Ev> ea = RunSide(tr.a, fakes, [&] {
            difftest::AllocationCounter count;
            ra = orig(tr.a.Face(), &gWriteStream);
            blocksA = count.Blocks();
        });
        std::vector<Ev> eb = RunSide(tr.b, fakes, [&] {
            difftest::AllocationCounter count;
            rb = ours(tr.b.Face(), &gWriteStream);
            blocksB = count.Blocks();
        });
        ++ctx.cases;
        if (ra != rb) ctx.Fail("Write: returned %x, ours %x", ra, rb);
        if (blocksA != 0 || blocksB != 0) ctx.Fail("Write: blocks left %lld, ours %lld", blocksA, blocksB);
        CompareEvents(ctx, "Write", ea, eb);
        Compare(ctx, "Write", tr.a, tr.b);
        Teardown(tr.a);
        Teardown(tr.b);
    }
}

DIFF_TEST(AnimKeys_SharedChannel_TargetSlot6, 0x9d9790)
{
    Init();
    std::mt19937 rng(0x5c0a);
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *)>(0x9d9790);
    auto ours = reinterpret_cast<uint32_t(__thiscall *)(void *)>(Addr(&Adapters::GetOwnerInfo));
    for (int t = 0; t < 300; ++t) {
        Trial tr;
        tr.Setup(rng);
        FakeState fakes;
        fakes.p1 = rng() % 3 == 0 ? nullptr : &gSix;
        fakes.six = rng();
        uint32_t ra = 0, rb = 0;
        std::vector<Ev> ea = RunSide(tr.a, fakes, [&] { ra = orig(tr.a.Face()); });
        std::vector<Ev> eb = RunSide(tr.b, fakes, [&] { rb = ours(tr.b.Face()); });
        ++ctx.cases;
        if (ra != rb) ctx.Fail("TargetSlot6: returned %x, ours %x", ra, rb);
        CompareEvents(ctx, "TargetSlot6", ea, eb);
        Compare(ctx, "TargetSlot6", tr.a, tr.b);
        Teardown(tr.a);
        Teardown(tr.b);
    }
}

DIFF_TEST(AnimKeys_SharedChannel_SetTarget, 0x9d9520)
{
    Init();
    std::mt19937 rng(0x5c0b);
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *, void *, uint32_t)>(0x9d9520);
    auto ours = reinterpret_cast<uint32_t(__thiscall *)(void *, void *, uint32_t)>(Addr(&Adapters::SetTarget));
    for (int t = 0; t < 1000; ++t) {
        Trial tr;
        tr.Setup(rng);
        void *target = PickTarget(rng);
        const uint32_t word = rng();
        uint32_t ra = 0, rb = 0;
        FakeState fakes;
        std::vector<Ev> ea = RunSide(tr.a, fakes, [&] { ra = orig(tr.a.Face(), target, word); });
        std::vector<Ev> eb = RunSide(tr.b, fakes, [&] { rb = ours(tr.b.Face(), target, word); });
        ++ctx.cases;
        if (ra != rb) ctx.Fail("SetTarget: returned %x, ours %x", ra, rb);
        CompareEvents(ctx, "SetTarget", ea, eb);
        Compare(ctx, "SetTarget", tr.a, tr.b);
        Teardown(tr.a);
        Teardown(tr.b);
    }
}

DIFF_TEST(AnimKeys_SharedChannel_Strings, 0x9d9820)
{
    Init();
    std::mt19937 rng(0x5c0c);
    using FnSet = uint32_t(__thiscall *)(void *, const char *);
    using FnGet = uint32_t(__thiscall *)(void *);
    using FnCopy = uint32_t(__thiscall *)(void *, void *);
    const FnSet origSet[2] = {ctx.Original<FnSet>(0x9d9820), ctx.Original<FnSet>(0x9d97f0)};
    const FnSet oursSet[2] = {reinterpret_cast<FnSet>(Addr(&Adapters::SetName)),
                              reinterpret_cast<FnSet>(Addr(&Adapters::SetText))};
    const FnGet origGet[2] = {ctx.Original<FnGet>(0x9d9590), ctx.Original<FnGet>(0x9d9500)};
    const FnGet oursGet[2] = {reinterpret_cast<FnGet>(Addr(&Adapters::GetName)),
                              reinterpret_cast<FnGet>(Addr(&Adapters::GetText))};
    const FnCopy origCopy = ctx.Original<FnCopy>(0x9d95b0);
    const FnCopy oursCopy = reinterpret_cast<FnCopy>(Addr(&Adapters::CopySwappedNameTo));
    static const char *const kWhat[] = {"SetName", "SetText", "GetName", "GetText", "CopySwappedNameTo"};
    for (int t = 0; t < 2000; ++t) {
        Trial tr;
        tr.Setup(rng, true);
        const int which = static_cast<int>(rng() % 5);
        const std::string text = RandomText(rng);
        uint32_t ra = 0, rb = 0;
        FakeState fakes;
        long long blocksA = 0, blocksB = 0;
        std::vector<Ev> ea = RunSide(tr.a, fakes, [&] {
            difftest::AllocationCounter count;
            if (which < 2) ra = origSet[which](tr.a.Face(), text.c_str());
            else if (which < 4) ra = origGet[which - 2](tr.a.Face());
            else ra = origCopy(tr.a.Face(), &gStringFake);
            blocksA = count.Blocks();
            ra = M(reinterpret_cast<void *>(ra));
        });
        std::vector<Ev> eb = RunSide(tr.b, fakes, [&] {
            difftest::AllocationCounter count;
            if (which < 2) rb = oursSet[which](tr.b.Face(), text.c_str());
            else if (which < 4) rb = oursGet[which - 2](tr.b.Face());
            else rb = oursCopy(tr.b.Face(), &gStringFake);
            blocksB = count.Blocks();
            rb = M(reinterpret_cast<void *>(rb));
        });
        ++ctx.cases;
        const bool pointer = which >= 1 && which <= 3;
        if (pointer && ra >= 0xb0000000u && rb >= 0xb0000000u) {
            if (ra != rb) ctx.Fail("%s: returned +%x, ours +%x", kWhat[which], ra, rb);
        } else if (pointer && which != 1 && (ra >= 0xb0000000u) == (rb >= 0xb0000000u)) {
            // the text of a long string: compare the characters
            if (std::strcmp(reinterpret_cast<const char *>(static_cast<uintptr_t>(ra)),
                            reinterpret_cast<const char *>(static_cast<uintptr_t>(rb))) != 0)
                ctx.Fail("%s: returned text differs", kWhat[which]);
        } else if (ra != rb) {
            ctx.Fail("%s: returned %x, ours %x", kWhat[which], ra, rb);
        }
        if (blocksA != blocksB) ctx.Fail("%s: blocks %lld, ours %lld", kWhat[which], blocksA, blocksB);
        CompareEvents(ctx, kWhat[which], ea, eb);
        Compare(ctx, kWhat[which], tr.a, tr.b);
        Teardown(tr.a);
        Teardown(tr.b);
    }
}

DIFF_TEST(AnimKeys_SharedChannel_FindText, 0x9d93c0)
{
    Init();
    std::mt19937 rng(0x5c0d);
    using Fn = uint32_t(__thiscall *)(void *);
    const Fn origs[2] = {ctx.Original<Fn>(0x9d93c0), ctx.Original<Fn>(0x9d9290)};
    const Fn ourss[2] = {reinterpret_cast<Fn>(Addr(&Adapters::FindTextIndex)),
                         reinterpret_cast<Fn>(Addr(&Adapters::FindTextItem))};
    for (int t = 0; t < 3000; ++t) {
        Trial tr;
        tr.shape = RandomShape(rng);
        tr.shape.strings[2] = rng() % 8 == 0 ? std::string() : (rng() % 6 == 0 ? RandomText(rng) : Pick(rng));
        gVbt[1] = static_cast<int32_t>(tr.shape.vbt1);
        Build(tr.a, tr.shape);
        Build(tr.b, tr.shape);
        const int which = t & 1;
        FakeState fakes;
        fakes.owner = rng() % 6 == 0 ? nullptr : &gOwner;
        fakes.groups = rng() % 5;
        for (uint32_t g = 0; g < 4; ++g) {
            fakes.items[g] = rng() % 6;
            if (fakes.items[g] > 5) fakes.items[g] = 5;
            for (uint32_t i = 0; i < 5; ++i) fakes.names[g][i] = Pick(rng);
        }
        uint32_t ra = 0, rb = 0;
        std::vector<Ev> ea = RunSide(tr.a, fakes, [&] { ra = origs[which](tr.a.Face()); });
        std::vector<Ev> eb = RunSide(tr.b, fakes, [&] { rb = ourss[which](tr.b.Face()); });
        ++ctx.cases;
        if (ra != rb) ctx.Fail("%s: returned %x, ours %x", which ? "FindTextItem" : "FindTextIndex", ra, rb);
        CompareEvents(ctx, which ? "FindTextItem" : "FindTextIndex", ea, eb);
        Compare(ctx, which ? "FindTextItem" : "FindTextIndex", tr.a, tr.b);
        Teardown(tr.a);
        Teardown(tr.b);
    }
}

// The vtable route (lane 261122l: real C++ inheritance): every slot of cSharedChannel's two vtables that has a body,
// called through the tables the object carries: the image's (0xe623e4 primary, 0xe623f4 the cISharedChannel face, as the
// image's constructor stores them) on the original side, ours (the compiler's, as our constructor stores them:
// AnimKeys_SharedChannel_Construct) on our side, `this` the face the slot belongs to, the face at cSharedChannel's own
// place or moved as in a derived class (vbtable word 1 0x84-0xb4, the vtordisp to match). Unlike the tests above, the
// bodies' calls through the object's own tables (face slots 6, 7, 15, 16, 21, 22, 28, primary slot 1) reach the real
// bodies on each side; the owner (+0x58) is a fake whose slot 6 answers. A slot-order mistake, a dropped override or a
// wrong thunk calls the wrong body here; it also covers the compiler's scalar deleting destructor in primary slot 0
// (flags 0: the object is in the buffer). Left out: the pure slots 12, 13, 14, 17, 18, 26, 27 (the derived classes'),
// and Release reaching zero (the object would be freed; AnimKeys_SharedChannel_AddRefRelease covers the adapter).
DIFF_TEST(AnimKeys_SharedChannel_Slots, 0x9d9240)
{
    Init();
    using vtfaces::SlotCase;
    // 's': a string's text (a long string's buffer is the side's own block)
    static constexpr SlotCase kCases[] = {
        {0, 0, 1, 'p'},  {0, 1, 0, 'p'},  {0, 2, 1, 'v'},  {1, 0, 2, 'b'},  {1, 1, 0, 'd'},  {1, 2, 0, 'd'},
        {1, 3, 1, 'v'},  {1, 4, 1, 'd'},  {1, 5, 1, 'v'},  {1, 6, 0, 'd'},  {1, 7, 2, 'd'},  {1, 8, 1, 'v'},
        {1, 9, 1, 'd'},  {1, 10, 1, 'p'}, {1, 11, 1, 'v'}, {1, 15, 0, 'p'}, {1, 16, 0, 'd'}, {1, 19, 0, 's'},
        {1, 20, 1, 'd'}, {1, 21, 0, 'd'}, {1, 22, 0, 'd'}, {1, 23, 0, 's'}, {1, 24, 0, 'd'}, {1, 25, 0, 'p'},
        {1, 28, 0, 'b'},
    };
    constexpr unsigned kCount = sizeof(kCases) / sizeof(kCases[0]);
    unsigned hits[kCount] = {};
    static const uint32_t kIids[] = {1, 0x5b0aaa74, 0xbb11a53e, 0xfb01a840, 0, 0xfb01a841, 0xffffffff};
    const void *const tables[2][2] = {
        {ctx.image.At(cSharedChannel::kVTable), ctx.image.At(cSharedChannel::kFaceVTable)},
        {&shared_channel_tables::VTF_ChannelVt, &shared_channel_tables::VTF_ChannelFaceVt}};
    std::mt19937 rng(0x5c0e);
    for (int t = 0; t < 4000; ++t) {
        const unsigned c = t % kCount;
        const SlotCase &k = kCases[c];
        const bool destroys = k.face == 0 && k.slot == 0;
        Trial tr;
        tr.Setup(rng, true);
        bool wasLong[3];
        for (int s = 0; s < 3; ++s) wasLong[s] = tr.shape.strings[s].size() > 15;
        const uint32_t refs = 2 + rng() % 5;
        const uint32_t owner = rng() % 4 == 0 ? 0 : W(&gSix);
        const uint32_t flag = rng() % 3 == 0 ? rng() : rng() % 2;
        Side *sides[2] = {&tr.a, &tr.b};
        for (int s = 0; s < 2; ++s) {
            uint8_t *o = sides[s]->Obj();
            *reinterpret_cast<const void **>(o) = tables[s][0];
            *reinterpret_cast<const void **>(o + 4 + tr.shape.vbt1) = tables[s][1];
            std::memcpy(o + 8, &refs, 4);
            std::memcpy(o + 0x58, &owner, 4);
            std::memcpy(o + 0x80, &flag, 4);
        }
        // the arguments (the same on both sides but for the out-parameters, each side's own)
        const std::string text = RandomText(rng);
        uint32_t a[2] = {rng() % 2 ? rng() % 4 : rng(), rng()};
        if (destroys) a[0] = 0; // flags: no free
        if (k.face == 1 && k.slot == 0) a[0] = rng() % 3 ? kIids[a[0] % 7] : a[0];
        if (k.face == 1 && k.slot == 3) a[0] = W(&gReadStream);
        if (k.face == 1 && k.slot == 5) a[0] = W(&gWriteStream);
        if (k.face == 1 && k.slot == 7) a[0] = W(PickTarget(rng));
        if (k.face == 1 && k.slot == 8) a[0] = a[0] % 2 ? W(&gSix) : 0;
        if (k.face == 1 && (k.slot == 9 || k.slot == 10)) a[0] = W(text.c_str());
        if (k.face == 1 && k.slot == 20) a[0] = W(&gStringFake);
        SharedChannelTypeName record[2] = {};
        void *out[2] = {reinterpret_cast<void *>(0x1234), reinterpret_cast<void *>(0x1234)};
        FakeState fakes;
        fakes.six = rng() % 4 == 0 ? 0 : W(&gOwner); // GetOwnerInfo's answer: the owner FindText* reads
        fakes.groups = rng() % 5;
        for (uint32_t g = 0; g < 4; ++g) {
            fakes.items[g] = rng() % 6;
            for (uint32_t i = 0; i < 5; ++i) fakes.names[g][i] = Pick(rng);
        }
        const std::string texts[2] = {RandomText(rng), RandomText(rng)};
        fakes.held = rng() % 2 ? &gHeld : nullptr;
        fakes.readTarget = PickTarget(rng);
        for (uint32_t &w : fakes.words) w = rng() % 3 == 0 ? rng() % 2 : rng();
        fakes.strings[0] = texts[0].c_str();
        fakes.strings[1] = texts[1].c_str();
        fakes.ret = rng();
        uint32_t r[2] = {};
        std::vector<Ev> ev[2];
        long long blocks[2] = {};
        for (int s = 0; s < 2; ++s) {
            uint8_t *o = sides[s]->Obj();
            uint32_t args[2] = {a[0], a[1]};
            if (k.face == 1 && k.slot == 0) args[1] = W(&out[s]);
            if (k.face == 1 && k.slot == 4) args[0] = W(&record[s]);
            void *self = k.face == 0 ? static_cast<void *>(o) : static_cast<void *>(o + 4 + tr.shape.vbt1);
            ev[s] = RunSide(*sides[s], fakes, [&] {
                difftest::AllocationCounter count;
                r[s] = vtfaces::CallSlot(self, k.slot, k.args, args);
                if (k.face == 1 && k.slot == 4) r[s] = r[s] == args[0] ? 1u : 0u; // the side's own record
                blocks[s] = count.Blocks();
                if (k.ret == 'p' || k.ret == 's') r[s] = M(reinterpret_cast<void *>(uintptr_t(r[s])));
                if (k.face == 1 && k.slot == 0) r[s] = (r[s] & 0xff) | (M(out[s]) & ~0xffu);
            });
            if (s == 1) MapTables(o);
        }
        ++ctx.cases;
        ++hits[c];
        char what[40];
        std::snprintf(what, sizeof(what), "Slots: face %u slot %u", k.face, k.slot);
        if (k.ret == 'b' && (r[0] & 0xff) != (r[1] & 0xff)) ctx.Fail("%s: returned %x, ours %x", what, r[0] & 0xff, r[1] & 0xff);
        if (k.face == 1 && k.slot == 0 && r[0] != r[1]) ctx.Fail("%s: *ppv %x, ours %x", what, r[0], r[1]);
        if ((k.ret == 'd' || k.ret == 'p') && r[0] != r[1]) ctx.Fail("%s: returned %x, ours %x", what, r[0], r[1]);
        if (k.ret == 's' && r[0] != r[1] &&
            (r[0] >= 0xb0000000u || r[1] >= 0xb0000000u ||
             std::strcmp(reinterpret_cast<const char *>(uintptr_t(r[0])), reinterpret_cast<const char *>(uintptr_t(r[1]))) != 0))
            ctx.Fail("%s: returned %x, ours %x", what, r[0], r[1]);
        if (blocks[0] != blocks[1]) ctx.Fail("%s: blocks %lld, ours %lld", what, blocks[0], blocks[1]);
        CompareEvents(ctx, what, ev[0], ev[1]);
        Compare(ctx, what, tr.a, tr.b, destroys, wasLong);
        if (k.face == 1 && k.slot == 4) {
            const uint8_t *sa = static_cast<const uint8_t *>(record[0].name), *sb = static_cast<const uint8_t *>(record[1].name);
            if (record[0].typeId != record[1].typeId || record[0].count != record[1].count || !sa || !sb ||
                !vtpair::SameBytes(sa, sb, 4) || std::memcmp(sa + 0x1c, sb + 0x1c, 4) != 0 ||
                std::strcmp(reinterpret_cast<const char *>(sa + 4), reinterpret_cast<const char *>(sb + 4)) != 0)
                ctx.Fail("%s: the type record differs", what);
            ::operator delete(record[0].name);
            ::operator delete(record[1].name);
        }
        if (!destroys) {
            Teardown(tr.a);
            Teardown(tr.b);
        }
    }
    for (unsigned c = 0; c < kCount; ++c)
        if (!hits[c]) ctx.Fail("Slots: face %u slot %u never ran", kCases[c].face, kCases[c].slot);
}
