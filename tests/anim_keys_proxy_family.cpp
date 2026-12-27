// Differential tests for the key proxy family's shared bodies (lane 261117e, row AN-1g2 part 2 of
// docs/subsystems/animation.md; src/sg/cSharedChannelCubicKeysProxyFamily.cpp): slots 0, 17 and 55 of the v3 to v6 key
// proxies and slots 20, 24-27 and 57 of v3 to v5, each called through every referencing class's own 59-slot table.
//
// Each class's table is copied twice from the image: the original's, and the same with our body in the slot under test.
// The slots the body calls on its own element (1, 15, 45, 47-50, 52) are scripted fakes in both copies, so every call it
// makes is logged (object, slot, arguments) and compared in order. The element is 0x40 random bytes (with the fields a
// body reads set per trial); its owner, the owner's record list face (+0x2c), records, items, the slot 15 object, its
// handler and slot 20's sink are fake objects with one shared fake table.
//
// No body allocates, reads a stream or a container, or has an EH frame: block balance is checked (no block on either
// side), the stream, vector and throw cases do not apply. Hermite (slot 55) and Duration (slot 26) run at x87 24 and 53
// bits under the four rounding modes (x87 and MXCSR both set), compare floats bit for bit and the x87 control word and
// MXCSR (with its sticky flags cleared before each call) after it. Every path is counted and must be hit 40 times.
#include "animfx.h"
#include "difftest.h"
#include "free_recorder.h"
#include "sg/cSharedChannelCubicKeysProxyFamily.h"

#include <float.h>
#include <xmmintrin.h>

#include <cstring>
#include <vector>

namespace {

using Family = nGZSceneDBAnim::cSharedChannelCubicKeysProxyFamily;

template <typename T> void *Addr(T pmf)
{
    static_assert(sizeof(T) == sizeof(void *), "single-inheritance member pointers only");
    void *p;
    std::memcpy(&p, &pmf, sizeof(p));
    return p;
}

uint32_t P(const void *p) { return uint32_t(reinterpret_cast<uintptr_t>(p)); }
uint32_t Bits(float f)
{
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}
float FromBits(uint32_t u)
{
    float f;
    std::memcpy(&f, &u, 4);
    return f;
}

constexpr int kSlots = 59;
struct ClassTable {
    const char *name;
    uint32_t rva;
};
// v3 cSharedChannelCubicKeysConstProxy, v4 Proxy2, v5 Proxy3, v6 Proxy4.
constexpr ClassTable kClasses[] = {{"v3", 0xe67fd0}, {"v4", 0xe680e4}, {"v5", 0xe68200}, {"v6", 0xe68324}};

const struct FpMode {
    difftest::X87Pc pc;
    unsigned rc;
} kModes[] = {{difftest::X87Pc::Bits24, _RC_NEAR}, {difftest::X87Pc::Bits24, _RC_UP},
              {difftest::X87Pc::Bits24, _RC_DOWN}, {difftest::X87Pc::Bits24, _RC_CHOP},
              {difftest::X87Pc::Bits53, _RC_NEAR}, {difftest::X87Pc::Bits53, _RC_UP},
              {difftest::X87Pc::Bits53, _RC_DOWN}, {difftest::X87Pc::Bits53, _RC_CHOP}};
// The rounding mode of both the x87 and the SSE unit, for a scope.
struct Rounding {
    unsigned x87 = 0, sse = 0;
    explicit Rounding(unsigned rc)
    {
        __control87_2(0, 0, &x87, &sse);
        unsigned a, b;
        __control87_2(rc, _MCW_RC, &a, &b);
    }
    ~Rounding()
    {
        unsigned a, b;
        __control87_2(x87, _MCW_RC, &a, nullptr);
        __control87_2(sse, _MCW_RC, nullptr, &b);
    }
};

// ---- the call log and the trial's script
std::vector<uint32_t> gLog;
void Log(std::initializer_list<uint32_t> words)
{
    gLog.push_back(0xca11ca11);
    gLog.insert(gLog.end(), words.begin(), words.end());
}

constexpr int kMaxRecords = 6, kMaxItems = 6;
struct Script {
    // search
    uint32_t records = 0;
    uint32_t items[kMaxRecords] = {};
    const char *names[kMaxRecords][kMaxItems] = {};
    // results
    uint32_t ret1 = 0, ret3 = 0, ret5 = 0;
    const uint32_t *watch = nullptr;  // an out word (QI's *ppv, Hermite's *index) the element's slots 1/48/49 log
    // Hermite
    int32_t k = 0;
    uint32_t count = 0;
    uint32_t f47 = 0, f48 = 0, f49 = 0;
    uint32_t keyTime[2] = {}, keyWords[2][3] = {};
    int keyCall = 0;
} gS;

struct FakeObj;
void *gObjTable[64];
struct FakeObj {
    void **vt;
    uint32_t id;
    uint32_t S1()
    {
        Log({id, 1});
        return gS.ret1;
    }
    uint32_t S3(const char *s, uint32_t len)
    {
        Log({id, 3, P(s), len});
        return gS.ret3;
    }
    void *S4();
    uint32_t S5(float time, uint32_t a, uint32_t b, uint32_t c, void *e)
    {
        Log({id, 5, Bits(time), a, b, c, P(e)});
        return gS.ret5;
    }
    uint32_t S51()
    {
        Log({id, 51});
        return gS.records;
    }
    void *S21(uint32_t r);
    uint32_t S36()
    {
        Log({id, 36});
        return gS.items[id - 10];
    }
    void *S20(uint32_t i);
    const char *S26()
    {
        Log({id, 26});
        return gS.names[(id - 100) / kMaxItems][(id - 100) % kMaxItems];
    }
};
FakeObj gTarget{gObjTable, 2}, gHandler{gObjTable, 3}, gSink{gObjTable, 4};
FakeObj gRecs[kMaxRecords];
FakeObj gItems[kMaxRecords][kMaxItems];
void *FakeObj::S4()
{
    Log({id, 4});
    return &gHandler;
}
void *FakeObj::S21(uint32_t r)
{
    Log({id, 21, r});
    return &gRecs[r % kMaxRecords];
}
void *FakeObj::S20(uint32_t i)
{
    Log({id, 20, i});
    return &gItems[id - 10][i % kMaxItems];
}

// The owner: its record list face at +0x2c (a fake object), the record array pointer at +0x48.
alignas(16) uint8_t gOwner[0x60];
FakeObj *Face() { return reinterpret_cast<FakeObj *>(gOwner + 0x2c); }

// The element's own scripted slots (this = the element).
struct FakeElem {
    uint32_t E1()
    {
        Log({900, 1, P(this)});
        if (gS.watch) gLog.push_back(*gS.watch);
        return gS.ret1;
    }
    void *E15()
    {
        Log({900, 15, P(this)});
        return &gTarget;
    }
    int32_t E50(float time, uint32_t hint, uint32_t comp)
    {
        Log({900, 50, P(this), Bits(time), hint, comp});
        return gS.k;
    }
    uint32_t E52(uint32_t comp)
    {
        Log({900, 52, P(this), comp});
        return gS.count;
    }
    float E47(uint32_t i, uint32_t comp)
    {
        Log({900, 47, P(this), i, comp});
        return FromBits(gS.f47);
    }
    float E48(uint32_t i, uint32_t comp)
    {
        Log({900, 48, P(this), i, comp});
        if (gS.watch) gLog.push_back(*gS.watch);
        return FromBits(gS.f48);
    }
    float E49(uint32_t i, uint32_t comp)
    {
        Log({900, 49, P(this), i, comp});
        if (gS.watch) gLog.push_back(*gS.watch);
        return FromBits(gS.f49);
    }
    float E45(uint32_t i, uint32_t comp, float *a, float *b, float *c)
    {
        const int n = gS.keyCall++ & 1;
        // the three outputs are distinct
        Log({900, 45, P(this), i, comp, uint32_t(a != b && b != c && a != c)});
        std::memcpy(a, &gS.keyWords[n][0], 4);
        std::memcpy(b, &gS.keyWords[n][1], 4);
        std::memcpy(c, &gS.keyWords[n][2], 4);
        return FromBits(gS.keyTime[n]);
    }
};

void InitFakes()
{
    static bool done = false;
    gLog.reserve(1 << 16);
    if (done) return;
    done = true;
    gObjTable[1] = Addr(&FakeObj::S1);
    gObjTable[3] = Addr(&FakeObj::S3);
    gObjTable[4] = Addr(&FakeObj::S4);
    gObjTable[5] = Addr(&FakeObj::S5);
    gObjTable[20] = Addr(&FakeObj::S20);
    gObjTable[21] = Addr(&FakeObj::S21);
    gObjTable[26] = Addr(&FakeObj::S26);
    gObjTable[36] = Addr(&FakeObj::S36);
    gObjTable[51] = Addr(&FakeObj::S51);
    for (uint32_t r = 0; r < kMaxRecords; ++r) {
        gRecs[r] = {gObjTable, 10 + r};
        for (uint32_t i = 0; i < kMaxItems; ++i) gItems[r][i] = {gObjTable, 100 + r * kMaxItems + i};
    }
    FakeObj face{gObjTable, 1};
    std::memcpy(gOwner + 0x2c, &face, sizeof(face));
}

// The two tables of one class: the image's, with the element's scripted slots, and the same with our body in `slot`.
struct Tables {
    void *orig[kSlots];
    void *ours[kSlots];
};
void MakeTables(difftest::Context &ctx, const ClassTable &c, int slot, void *body, Tables &t)
{
    std::memcpy(t.orig, ctx.image.At<void *>(c.rva), sizeof(t.orig));
    t.orig[1] = Addr(&FakeElem::E1);
    t.orig[15] = Addr(&FakeElem::E15);
    t.orig[45] = Addr(&FakeElem::E45);
    t.orig[47] = Addr(&FakeElem::E47);
    t.orig[48] = Addr(&FakeElem::E48);
    t.orig[49] = Addr(&FakeElem::E49);
    t.orig[50] = Addr(&FakeElem::E50);
    t.orig[52] = Addr(&FakeElem::E52);
    std::memcpy(t.ours, t.orig, sizeof(t.ours));
    t.ours[slot] = body;
}

// One element: 0x40 random bytes, its table, the owner.
struct Element {
    alignas(16) uint8_t b[0x40];
    void Fill(animfx::Rng &rng)
    {
        for (auto &x : b) x = uint8_t(rng.Next());
        animfx::Put<uint32_t>(b, 4, P(gOwner));
    }
    void SetTable(void **t) { std::memcpy(b, &t, 4); }
    template <typename F> F Slot(int slot)
    {
        void **t;
        std::memcpy(&t, b, 4);
        return reinterpret_cast<F>(t[slot]);
    }
};

// Runs `call` (which appends its results to `out`) under `mode` (< 0: the harness's), with the log reset, and appends the
// log, the floating-point state after the call and the heap balance.
template <class Call> std::vector<uint32_t> Run(int mode, Call &&call)
{
    std::vector<uint32_t> out;
    out.reserve(64);
    gLog.clear();
    gS.keyCall = 0;
    unsigned x87 = 0, sse = 0;
    long long blocks = 0;
    size_t allocations = 0;
    {
        difftest::AllocationCounter count;
        if (mode >= 0) {
            difftest::X87Precision precision(kModes[mode].pc);
            Rounding rounding(kModes[mode].rc);
            _mm_setcsr(_mm_getcsr() & ~0x3fu);
            call(out);
            __control87_2(0, 0, &x87, nullptr);
            sse = _mm_getcsr();
        } else {
            call(out);
        }
        count.Stop();
        blocks = count.Blocks();
        allocations = count.Allocations();
    }
    out.push_back(0xf9f9f9f9);
    out.push_back(x87);
    out.push_back(sse);
    out.push_back(uint32_t(blocks));
    out.push_back(uint32_t(allocations));
    out.push_back(0xe0e0e0e0);
    out.insert(out.end(), gLog.begin(), gLog.end());
    return out;
}

bool Compare(difftest::Context &ctx, const char *what, const char *cls, int trial, const std::vector<uint32_t> &a,
             const std::vector<uint32_t> &b)
{
    if (a == b) return true;
    size_t i = 0;
    while (i < a.size() && i < b.size() && a[i] == b[i]) ++i;
    ctx.Fail("%s via %s (trial %d): word %zu differs: original %08x, ours %08x (sizes %zu, %zu)", what, cls, trial, i,
             i < a.size() ? a[i] : 0u, i < b.size() ? b[i] : 0u, a.size(), b.size());
    return false;
}

template <size_t N> void CheckPaths(difftest::Context &ctx, const char *test, const char *const (&names)[N], const unsigned (&hits)[N])
{
    for (size_t i = 0; i < N; ++i)
        if (hits[i] < 40) ctx.Fail("%s: path '%s' taken %u times (< 40)", test, names[i], hits[i]);
}

// A float with the edges: zeros, infinities, NaNs (both signs, quiet and signalling payloads), denormals, the
// extremes, small integers and random values.
uint32_t RandomFloat(animfx::Rng &rng)
{
    static const uint32_t kEdges[] = {0x00000000, 0x80000000, 0x7f800000, 0xff800000, 0x7fc00000, 0xffc00001,
                                      0x7fa00001, 0x00000001, 0x807fffff, 0x7f7fffff, 0xff7fffff, 0x3f800000,
                                      0xbf800000, 0x40000000, 0x00800000, 0x2aaaaaab};
    const uint32_t r = rng.Below(100);
    if (r < 8) return kEdges[rng.Below(sizeof(kEdges) / 4)];
    if (r < 12) return rng.Next();
    if (r < 30) return Bits(float(int(rng.Below(41)) - 20));
    return Bits(rng.Uniform(-1000.0f, 1000.0f) * (rng.Chance(20) ? 1e-6f : 1.0f));
}

} // namespace

// ---- slot 0, QueryInterface (0xa2a080): the five ids, their neighbours, ids sharing a low byte, random ids, null ppv.
DIFF_TEST(AnimKeys_ProxyFamily_QueryInterface, 0xa2a080)
{
    InitFakes();
    static const uint32_t kIds[] = {1, 0x5b0aaa74, 0x7d35d70a, 0xbb11a53e, 0xfb01a840};
    const char *const kNames[] = {"null ppv", "id 1", "id 5b0aaa74", "id 7d35d70a", "id bb11a53e", "id fb01a840", "other id"};
    unsigned hits[7] = {};
    animfx::Rng rng(0x0a2a);
    for (const ClassTable &c : kClasses) {
        Tables t;
        MakeTables(ctx, c, 0, Addr(&Family::QueryInterface), t);
        for (int trial = 0; trial < 600; ++trial) {
            Element e;
            e.Fill(rng);
            uint32_t riid;
            const uint32_t pick = rng.Below(10);
            if (pick < 4) riid = kIds[rng.Below(5)];
            else if (pick < 6) riid = kIds[rng.Below(5)] + (rng.Chance(50) ? 1 : -1);
            else if (pick < 7) riid = (rng.Next() & ~0xffu) | (kIds[rng.Below(5)] & 0xff);
            else if (pick < 8) riid = kIds[rng.Below(5)] ^ (1u << rng.Below(32));
            else riid = rng.Next();
            const bool nullPpv = rng.Chance(10);
            gS.ret1 = rng.Next();
            const uint32_t seed = rng.Next();
            std::vector<uint32_t> r[2];
            for (int side = 0; side < 2; ++side) {
                e.SetTable(side ? t.ours : t.orig);
                uint32_t slot = seed;
                r[side] = Run(-1, [&](std::vector<uint32_t> &out) {
                    gS.watch = nullPpv ? nullptr : &slot;
                    const bool got = e.Slot<bool(__thiscall *)(void *, uint32_t, void **)>(0)(
                        e.b, riid, nullPpv ? nullptr : reinterpret_cast<void **>(&slot));
                    gS.watch = nullptr;
                    out.push_back(got);
                    out.push_back(slot);
                });
            }
            ++ctx.cases;
            if (nullPpv) ++hits[0];
            else {
                int which = 6;
                for (int i = 0; i < 5; ++i)
                    if (riid == kIds[i]) which = 1 + i;
                ++hits[which];
            }
            if (!Compare(ctx, "QueryInterface", c.name, trial, r[0], r[1])) return;
        }
    }
    CheckPaths(ctx, "QueryInterface", kNames, hits);
}

// ---- slot 17 (0xa299c0): the slot 15 object's handler's slot 5, with random times (edges included) and words.
DIFF_TEST(AnimKeys_ProxyFamily_Slot17, 0xa299c0)
{
    InitFakes();
    const char *const kNames[] = {"handled"};
    unsigned hits[1] = {};
    animfx::Rng rng(0x9c0);
    for (const ClassTable &c : kClasses) {
        Tables t;
        MakeTables(ctx, c, 17, Addr(&Family::ApplyCached), t);
        for (int trial = 0; trial < 300; ++trial) {
            Element e;
            e.Fill(rng);
            const float time = FromBits(RandomFloat(rng));
            const uint32_t a = rng.Next(), b = rng.Next(), w = rng.Next();
            gS.ret5 = rng.Next();
            std::vector<uint32_t> r[2];
            for (int side = 0; side < 2; ++side) {
                e.SetTable(side ? t.ours : t.orig);
                r[side] = Run(-1, [&](std::vector<uint32_t> &out) {
                    out.push_back(e.Slot<uint32_t(__thiscall *)(void *, float, uint32_t, uint32_t, uint32_t)>(17)(
                        e.b, time, a, b, w));
                });
            }
            ++ctx.cases;
            ++hits[0];
            if (!Compare(ctx, "Slot17", c.name, trial, r[0], r[1])) return;
        }
    }
    CheckPaths(ctx, "Slot17", kNames, hits);
}

// ---- slot 20 (0xa2a040): the second name and its length to the sink's slot 3.
DIFF_TEST(AnimKeys_ProxyFamily_Slot20, 0xa2a040)
{
    InitFakes();
    const char *const kNames[] = {"empty name", "named"};
    unsigned hits[2] = {};
    animfx::Rng rng(0xa040);
    for (int ci = 0; ci < 3; ++ci) {
        const ClassTable &c = kClasses[ci];
        Tables t;
        MakeTables(ctx, c, 20, Addr(&Family::CopySwappedNameTo), t);
        for (int trial = 0; trial < 300; ++trial) {
            Element e;
            e.Fill(rng);
            if (rng.Chance(20)) animfx::Put<uint16_t>(e.b, 0xe, 0);
            gS.ret3 = rng.Next();
            std::vector<uint32_t> r[2];
            for (int side = 0; side < 2; ++side) {
                e.SetTable(side ? t.ours : t.orig);
                r[side] = Run(-1, [&](std::vector<uint32_t> &out) {
                    out.push_back(e.Slot<uint32_t(__thiscall *)(void *, void *)>(20)(e.b, &gSink));
                });
            }
            ++ctx.cases;
            ++hits[animfx::Get<uint16_t>(e.b, 0xe) ? 1 : 0];
            if (!Compare(ctx, "Slot20", c.name, trial, r[0], r[1])) return;
        }
    }
    CheckPaths(ctx, "Slot20", kNames, hits);
}

// ---- slots 24 and 25, FindRecordIndex (0xa29e30) and FindRecord (0xa29d80): 0-5 records of 0-5 items, the third name
// equal to an item's name (in another case, or with high-bit characters), a prefix of one, longer, or none.
namespace {

const char *const kPool[] = {"Bone",  "bone",  "BONE",   "Bones", "Bon", "",     "spine_2", "SPINE_2", "Spine_3",
                             "\xc4x", "\xe4x", "\xc4X",  "root",  "ROOT", "r00t", "@[`{",    "`{@[",    "Spine_2 "};
constexpr int kPoolSize = sizeof(kPool) / sizeof(kPool[0]);

enum SearchPath { kNoName, kNoRecords, kEmptyRecords, kFoundFirst, kFoundLater, kNotFound, kSearchPaths };

// Sets up one trial's search; returns its path (the test's own reading).
int ScriptSearch(animfx::Rng &rng, Element &e)
{
    const char *const name3 = kPool[rng.Below(kPoolSize)];
    animfx::Put<uint32_t>(e.b, 0x30, P(name3));
    const bool noName = rng.Chance(10);
    animfx::Put<uint16_t>(e.b, 0x10, noName ? 0 : uint16_t(1 + rng.Below(0xffff)));
    gS.records = rng.Chance(10) ? 0 : 1 + rng.Below(kMaxRecords - 1);
    for (uint32_t r = 0; r < kMaxRecords; ++r) {
        gS.items[r] = rng.Chance(15) ? 0 : 1 + rng.Below(kMaxItems - 1);
        for (int i = 0; i < kMaxItems; ++i) gS.names[r][i] = kPool[rng.Below(kPoolSize)];
    }
    if (noName) return kNoName;
    if (gS.records == 0) return kNoRecords;
    int seen = 0;
    for (uint32_t r = 0; r < gS.records; ++r)
        for (uint32_t i = 0; i < gS.items[r]; ++i, ++seen)
            if (_stricmp(name3, gS.names[r][i]) == 0) return seen == 0 ? kFoundFirst : kFoundLater;
    return seen == 0 ? kEmptyRecords : kNotFound;
}

template <typename R> void SearchTest(difftest::Context &ctx, const char *what, int slot, void *body, uint32_t seed)
{
    InitFakes();
    const char *const kNames[] = {"no third name", "no records", "records without items", "first item", "later item",
                                  "not found"};
    unsigned hits[kSearchPaths] = {};
    animfx::Rng rng(seed);
    for (int ci = 0; ci < 3; ++ci) {
        const ClassTable &c = kClasses[ci];
        Tables t;
        MakeTables(ctx, c, slot, body, t);
        for (int trial = 0; trial < 1000; ++trial) {
            Element e;
            e.Fill(rng);
            const int path = ScriptSearch(rng, e);
            std::vector<uint32_t> r[2];
            for (int side = 0; side < 2; ++side) {
                e.SetTable(side ? t.ours : t.orig);
                r[side] = Run(-1, [&](std::vector<uint32_t> &out) {
                    out.push_back(uint32_t(e.Slot<R(__thiscall *)(void *)>(slot)(e.b)));
                });
            }
            ++ctx.cases;
            ++hits[path];
            if (!Compare(ctx, what, c.name, trial, r[0], r[1])) return;
        }
    }
    CheckPaths(ctx, what, kNames, hits);
}

} // namespace

DIFF_TEST(AnimKeys_ProxyFamily_FindRecordIndex, 0xa29e30)
{
    SearchTest<int32_t>(ctx, "FindRecordIndex", 24, Addr(&Family::FindRecordIndex), 0x9e30);
}

DIFF_TEST(AnimKeys_ProxyFamily_FindRecord, 0xa29d80)
{
    SearchTest<uint32_t>(ctx, "FindRecord", 25, Addr(&Family::FindRecord), 0x9d80);
}

// ---- slot 26, Duration (0xa29a00): every duration word from 0 to 0xffff, in the eight modes.
DIFF_TEST(AnimKeys_ProxyFamily_Duration, 0xa29a00)
{
    InitFakes();
    const char *const kNames[] = {"zero", "below 0x8000", "0x8000 and up"};
    unsigned hits[3] = {};
    animfx::Rng rng(0x9a00);
    for (int ci = 0; ci < 3; ++ci) {
        const ClassTable &c = kClasses[ci];
        Tables t;
        MakeTables(ctx, c, 26, Addr(&Family::Duration), t);
        // Zero 16 times (every mode, twice, over random rest of the element), then the sweep.
        std::vector<uint32_t> words(16, 0);
        for (uint32_t d = 0; d < 0x10000; d += (d < 0x100 || d > 0xff00 || (d > 0x7f00 && d < 0x8100)) ? 1 : 97)
            words.push_back(d);
        for (size_t wi = 0; wi < words.size(); ++wi) {
            const uint32_t d = words[wi];
            Element e;
            e.Fill(rng);
            animfx::Put<uint16_t>(e.b, 0x34, uint16_t(d));
            const int mode = int((d + wi) % 8);
            std::vector<uint32_t> r[2];
            for (int side = 0; side < 2; ++side) {
                e.SetTable(side ? t.ours : t.orig);
                r[side] = Run(mode, [&](std::vector<uint32_t> &out) {
                    out.push_back(Bits(e.Slot<float(__thiscall *)(void *)>(26)(e.b)));
                });
            }
            ++ctx.cases;
            ++hits[d == 0 ? 0 : d < 0x8000 ? 1 : 2];
            if (!Compare(ctx, "Duration", c.name, int(d), r[0], r[1])) return;
        }
    }
    CheckPaths(ctx, "Duration", kNames, hits);
}

// ---- slot 27, Flag (0xa29f70): every flags byte.
DIFF_TEST(AnimKeys_ProxyFamily_Flag, 0xa29f70)
{
    InitFakes();
    const char *const kNames[] = {"clear", "set"};
    unsigned hits[2] = {};
    animfx::Rng rng(0x9f70);
    for (int ci = 0; ci < 3; ++ci) {
        const ClassTable &c = kClasses[ci];
        Tables t;
        MakeTables(ctx, c, 27, Addr(&Family::Flag), t);
        for (int trial = 0; trial < 512; ++trial) {
            Element e;
            e.Fill(rng);
            animfx::Put<uint8_t>(e.b, 0x36, uint8_t(trial));
            std::vector<uint32_t> r[2];
            for (int side = 0; side < 2; ++side) {
                e.SetTable(side ? t.ours : t.orig);
                r[side] = Run(-1, [&](std::vector<uint32_t> &out) {
                    out.push_back(e.Slot<bool(__thiscall *)(void *)>(27)(e.b));
                });
            }
            ++ctx.cases;
            ++hits[trial & 1];
            if (!Compare(ctx, "Flag", c.name, trial, r[0], r[1])) return;
        }
    }
    CheckPaths(ctx, "Flag", kNames, hits);
}

// ---- slot 57, Record (0xa29960): random record arrays and indices, the extremes included.
DIFF_TEST(AnimKeys_ProxyFamily_Record, 0xa29960)
{
    InitFakes();
    const char *const kNames[] = {"index 0", "index 1-0x7fff", "index 0x8000 and up"};
    unsigned hits[3] = {};
    animfx::Rng rng(0x9960);
    for (int ci = 0; ci < 3; ++ci) {
        const ClassTable &c = kClasses[ci];
        Tables t;
        MakeTables(ctx, c, 57, Addr(&Family::Record), t);
        for (int trial = 0; trial < 600; ++trial) {
            Element e;
            e.Fill(rng);
            const uint16_t index = rng.Chance(15) ? 0 : rng.Chance(15) ? 0xffff : uint16_t(rng.Next());
            animfx::Put<uint16_t>(e.b, 0xa, index);
            animfx::Put<uint32_t>(gOwner, 0x48, rng.Chance(10) ? 0xfffffff0u : rng.Next());
            std::vector<uint32_t> r[2];
            for (int side = 0; side < 2; ++side) {
                e.SetTable(side ? t.ours : t.orig);
                r[side] = Run(-1, [&](std::vector<uint32_t> &out) {
                    out.push_back(e.Slot<uint32_t(__thiscall *)(void *)>(57)(e.b));
                });
            }
            ++ctx.cases;
            ++hits[index == 0 ? 0 : index < 0x8000 ? 1 : 2];
            if (!Compare(ctx, "Record", c.name, trial, r[0], r[1])) return;
        }
    }
    CheckPaths(ctx, "Record", kNames, hits);
}

// ---- slot 55, Hermite (0xa29a30): slot 50's key before the first (-1), at or past the last (slot 52's count less one,
// counts 0 to 5 and huge), between (with the next key later, equal, earlier or unordered); scripted key words with the
// float edges; in the eight modes.
DIFF_TEST(AnimKeys_ProxyFamily_Hermite, 0xa29a30)
{
    InitFakes();
    const char *const kNames[] = {"before the first key", "at or past the last", "between, later",
                                  "between, not later", "negative key between"};
    unsigned hits[5] = {};
    unsigned modeHits[8] = {};
    const char *const kAliasNames[] = {"index=slope, before", "index=slope, last", "index=slope, between",
                                       "index=value, before", "index=value, last", "index=value, between",
                                       "value=slope, before", "value=slope, last", "value=slope, between"};
    unsigned aliasHits[9] = {};
    animfx::Rng rng(0x9a30);
    for (const ClassTable &c : kClasses) {
        Tables t;
        MakeTables(ctx, c, 55, Addr(&Family::Hermite), t);
        for (int trial = 0; trial < 2400; ++trial) {
            Element e;
            e.Fill(rng);
            gS.count = rng.Chance(5) ? 0 : rng.Chance(3) ? rng.Next() : rng.Below(6);
            const int32_t last = int32_t(gS.count) - 1;
            const uint32_t pick = rng.Below(10);
            if (pick < 2) gS.k = -1;
            else if (pick < 4) gS.k = last + int32_t(rng.Below(3));
            else if (pick < 5) gS.k = rng.Chance(50) ? -2 - int32_t(rng.Below(5)) : int32_t(rng.Next());
            else gS.k = last > 0 ? int32_t(rng.Below(uint32_t(last))) : int32_t(rng.Below(3)) - 3;
            gS.f47 = RandomFloat(rng), gS.f48 = RandomFloat(rng), gS.f49 = RandomFloat(rng);
            for (int n = 0; n < 2; ++n)
                for (int w = 0; w < 3; ++w) gS.keyWords[n][w] = RandomFloat(rng);
            const uint32_t order = rng.Below(10);
            gS.keyTime[0] = Bits(rng.Uniform(-50.0f, 50.0f));
            if (order < 6) gS.keyTime[1] = Bits(FromBits(gS.keyTime[0]) + rng.Uniform(0.001f, 30.0f));
            else if (order < 7) gS.keyTime[1] = gS.keyTime[0];
            else if (order < 8) gS.keyTime[1] = Bits(FromBits(gS.keyTime[0]) - rng.Uniform(0.001f, 30.0f));
            else if (order < 9) gS.keyTime[rng.Below(2)] = rng.Chance(50) ? 0x7fc00000 : 0xffa00001;
            else gS.keyTime[1] = RandomFloat(rng);
            const float time = rng.Chance(85) ? rng.Uniform(-60.0f, 60.0f) : FromBits(RandomFloat(rng));
            const int32_t hint = rng.Chance(50) ? int32_t(rng.Below(8)) : int32_t(rng.Next());
            const uint32_t component = rng.Chance(70) ? rng.Below(4) : rng.Next();
            const int mode = trial % 8;
            // out words: index, value, slope, each its own word, or two of them aliased (the store order shows in the
            // final word): 1 index over slope, 2 index over value, 3 value over slope.
            const uint32_t alias = rng.Chance(50) ? 0 : 1 + rng.Below(3);
            const int iw = alias == 1 ? 2 : alias == 2 ? 1 : 0, vw = 1, sw = alias == 3 ? 1 : 2;
            std::vector<uint32_t> r[2];
            for (int side = 0; side < 2; ++side) {
                e.SetTable(side ? t.ours : t.orig);
                uint32_t words[3] = {0xdeadbeef, 0xcafef00d, 0xfeedface};
                words[iw] = uint32_t(hint);
                r[side] = Run(mode, [&](std::vector<uint32_t> &out) {
                    gS.watch = &words[iw];
                    const bool got = e.Slot<bool(__thiscall *)(void *, float, int32_t *, uint32_t, float *, float *)>(55)(
                        e.b, time, reinterpret_cast<int32_t *>(&words[iw]), component,
                        reinterpret_cast<float *>(&words[vw]), reinterpret_cast<float *>(&words[sw]));
                    gS.watch = nullptr;
                    out.push_back(got);
                    out.insert(out.end(), words, words + 3);
                });
            }
            ++ctx.cases;
            ++modeHits[mode];
            if (gS.k == -1) ++hits[0];
            else if (gS.k >= last) ++hits[1];
            else if (gS.k < 0) ++hits[4];
            else ++hits[FromBits(gS.keyTime[1]) > FromBits(gS.keyTime[0]) ? 2 : 3];
            if (alias) ++aliasHits[(alias - 1) * 3 + (gS.k == -1 ? 0 : gS.k >= last ? 1 : 2)];
            if (!Compare(ctx, "Hermite", c.name, trial, r[0], r[1])) return;
        }
    }
    CheckPaths(ctx, "Hermite", kNames, hits);
    const char *const kModeNames[] = {"24 near", "24 up", "24 down", "24 chop", "53 near", "53 up", "53 down", "53 chop"};
    CheckPaths(ctx, "Hermite", kModeNames, modeHits);
    CheckPaths(ctx, "Hermite", kAliasNames, aliasHits);
}
