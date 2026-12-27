// Differential tests for the placement validator's findings, SnapErrorReport and SnapState (lane 261213zn,
// src/world/SnapState.cpp): the original at its RVA against ours.
//
// Fakes: the allocator service the helpers cache (cell 0x10c95d4, its guard 0x10c95d8 set to "initialised"), whose
// slot 3 hands out fresh blocks (filled with 0xcd) and slot 4 takes them back, logging "alloc <size>" and "free #<n>"
// (n the block's allocation number on that side); objects with a cTSObject-shaped vtable whose slots 1 / 2 count and log
// references and slot 47 answers a 16-bit id (two objects share an id, one has the top bit set); the ground height
// (0x7dddc0, worldmath::WithGroundHeight) stood in on both sides, logging its input and answering (x, y, x / 2 - y + 1/4).
//
// Compared: results, the bytes each side wrote (a report's 0x18 bytes, a position), the event log (allocations, frees,
// references, ground reads, in order) and, for SnapState, each of the four trees' shape walked from the root (every
// node's colour and value: the report's code, position bits, object and kind; the map's key), their sizes, and every
// object's count after the state is destroyed. The original side builds and destroys its state with the image's
// constructor and destructor (0x7f02f0 / 0x7f04e0); ours with SnapState's. Positions repeat and differ by a few ulps
// (equal, and not, under NearlyEqual), and include a NaN.
//
// Narrowing (docs/lane/test.md): the allocator service is always cached already (the first use that asks the framework,
// GetAllocatorService, is the shared helper's path, 0x1bf795, and the node allocators' tests by lanes 261112k and later
// cover it; the game fills the cache at start-up). The trees never hit their size limits.
#include "code_patch.h"
#include "difftest.h"

#include "world/SnapState.h"
#include "world/cWorldDB.h"
#include "world/WorldTileMath.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <map>
#include <memory>
#include <new>
#include <string>
#include <vector>

using ObjectPlacement::SnapErrorReport;
using ObjectPlacement::SnapState;
using nGZCompGeom::BoundBox;
using nGZCompGeom::Vec3;

namespace snapstate_test {

std::vector<std::string> gEvents;
std::map<void *, int> gBlocks; // live block -> allocation number on this side
int gAllocations = 0;
alignas(16) uint8_t gHugeBlock[64]; // what slot 3 answers for sizes the test cannot allocate

void Event(const char *fmt, uint32_t a = 0, uint32_t b = 0, uint32_t c = 0)
{
    char buf[96];
    std::snprintf(buf, sizeof(buf), fmt, a, b, c);
    gEvents.emplace_back(buf);
}

uint32_t Bits(float f)
{
    uint32_t bits;
    std::memcpy(&bits, &f, 4);
    return bits;
}

float FromBits(uint32_t bits)
{
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

// ---- the allocator service ----
struct FakeServiceAdapters {
    static uint32_t __fastcall Noop(void *, void *) { return 0; }
    static void *__fastcall Allocate(void *, void *, uint32_t size)
    {
        Event("alloc %#x", size);
        if (size > 0x10000) return gHugeBlock;
        void *block = std::malloc(size ? size : 1);
        std::memset(block, 0xcd, size);
        gBlocks[block] = gAllocations++;
        return block;
    }
    static void __fastcall Free(void *, void *, void *block)
    {
        auto it = gBlocks.find(block);
        if (it == gBlocks.end()) {
            Event("free unknown");
            return;
        }
        Event("free #%d", uint32_t(it->second));
        std::free(block);
        gBlocks.erase(it);
    }
};
const void *const kServiceVTable[] = {reinterpret_cast<const void *>(&FakeServiceAdapters::Noop),
                                      reinterpret_cast<const void *>(&FakeServiceAdapters::Noop),
                                      reinterpret_cast<const void *>(&FakeServiceAdapters::Noop),
                                      reinterpret_cast<const void *>(&FakeServiceAdapters::Allocate),
                                      reinterpret_cast<const void *>(&FakeServiceAdapters::Free)};
struct {
    const void *const *vtable = kServiceVTable;
} gService;

class ServiceScope {
public:
    explicit ServiceScope(difftest::Context &ctx)
        : mCache(ctx.image.At<void *>(0x10c95d4)), mGuard(ctx.image.At<int32_t>(0x10c95d8)), mSavedCache(*mCache),
          mSavedGuard(*mGuard)
    {
        *mCache = &gService;
        *mGuard = INT32_MIN;
    }
    ~ServiceScope()
    {
        *mCache = mSavedCache;
        *mGuard = mSavedGuard;
    }
    ServiceScope(const ServiceScope &) = delete;
    ServiceScope &operator=(const ServiceScope &) = delete;

private:
    void **mCache;
    int32_t *mGuard;
    void *mSavedCache;
    int32_t mSavedGuard;
};

// A side begins with no events and no blocks; blocks left over are freed (and counted as leaks by the caller).
void BeginSide()
{
    gEvents.clear();
    gAllocations = 0;
}
size_t EndSide()
{
    const size_t leaked = gBlocks.size();
    for (auto &entry : gBlocks) std::free(entry.first);
    gBlocks.clear();
    return leaked;
}

// ---- objects ----
struct FakeObject {
    const void *const *vtable;
    int32_t refs;
    uint16_t id;
    int index;
};
struct FakeObjectAdapters {
    static uint32_t __fastcall AddRef(FakeObject *object, void *)
    {
        Event("addref obj%d", uint32_t(object->index));
        return uint32_t(++object->refs);
    }
    static uint32_t __fastcall Release(FakeObject *object, void *)
    {
        Event("release obj%d", uint32_t(object->index));
        return uint32_t(--object->refs);
    }
    static uint16_t __fastcall Id(FakeObject *object, void *)
    {
        Event("id obj%d", uint32_t(object->index));
        return object->id;
    }
};
struct ObjectVTable {
    const void *slots[48] = {};
    ObjectVTable()
    {
        slots[1] = reinterpret_cast<const void *>(&FakeObjectAdapters::AddRef);
        slots[2] = reinterpret_cast<const void *>(&FakeObjectAdapters::Release);
        slots[47] = reinterpret_cast<const void *>(&FakeObjectAdapters::Id); // +0xbc GetObjectId
    }
};
const ObjectVTable kObjectVTable;

constexpr int kObjectCount = 4;
constexpr uint16_t kIds[kObjectCount] = {7, 0x8001, 7, 3}; // objects 0 and 2 share an id; 1 is negative as int16
struct Objects {
    FakeObject objects[kObjectCount];
    Objects()
    {
        for (int i = 0; i < kObjectCount; ++i) objects[i] = {kObjectVTable.slots, 1, kIds[i], i};
    }
    ifaces::cTSObject *Get(int i) { return i < 0 ? nullptr : reinterpret_cast<ifaces::cTSObject *>(&objects[i]); }
    std::string Name(const void *p) const
    {
        if (!p) return "null";
        for (int i = 0; i < kObjectCount; ++i)
            if (p == &objects[i]) return "obj" + std::to_string(i);
        return "?";
    }
    std::string Counts() const
    {
        std::string out;
        for (const FakeObject &o : objects) out += std::to_string(o.refs) + " ";
        return out;
    }
};

// ---- the ground ----
float *__cdecl StandGround(float *out, const float *in)
{
    Event("ground %08x %08x %08x", Bits(in[0]), Bits(in[1]), Bits(in[2]));
    const float answer[3] = {in[0], in[1], in[0] * 0.5f - in[1] + 0.25f};
    std::memcpy(out, answer, 12);
    return out;
}

// ---- reports as bytes ----
// What a report holds, as the test writes it into an input (the object is not counted: inputs are only read).
struct RawReport {
    int32_t code;
    float position[3];
    void *object;
    uint32_t kind;
};
static_assert(sizeof(RawReport) == 0x18);

std::string DescribeReport(const void *at, const Objects &objects)
{
    RawReport r;
    std::memcpy(&r, at, sizeof r);
    char buf[96];
    std::snprintf(buf, sizeof(buf), "[%d %08x %08x %08x %s %u]", r.code, Bits(r.position[0]), Bits(r.position[1]),
                  Bits(r.position[2]), objects.Name(r.object).c_str(), r.kind);
    return buf;
}

std::string Joined(const std::vector<std::string> &events)
{
    std::string out;
    for (const std::string &e : events) out += e + "; ";
    return out;
}

std::string FirstDifference(const std::vector<std::string> &a, const std::vector<std::string> &b)
{
    size_t i = 0;
    while (i < a.size() && i < b.size() && a[i] == b[i]) ++i;
    char buf[48];
    std::snprintf(buf, sizeof(buf), "at event %zu: ", i);
    return buf + (i < a.size() ? a[i] : std::string("(end)")) + " vs " + (i < b.size() ? b[i] : std::string("(end)"));
}

// ---- SnapState trees, walked as the bytes they are ----
struct RawNode {
    RawNode *left, *parent, *right;
    char colour, isNil;
};

enum class TreeKind { Reports, ByCode, ByPosition, ByObject };

std::string DescribeNodeValue(const RawNode *node, TreeKind kind, const Objects &objects)
{
    const uint8_t *value = reinterpret_cast<const uint8_t *>(node) + 0x10;
    char key[64] = "";
    size_t reportOffset = 0;
    switch (kind) {
    case TreeKind::Reports: break;
    case TreeKind::ByCode: {
        int32_t code;
        std::memcpy(&code, value, 4);
        std::snprintf(key, sizeof(key), "%d=", code);
        reportOffset = 4;
        break;
    }
    case TreeKind::ByPosition: {
        uint32_t bits[3];
        std::memcpy(bits, value, 12);
        std::snprintf(key, sizeof(key), "%08x,%08x,%08x=", bits[0], bits[1], bits[2]);
        reportOffset = 12;
        break;
    }
    case TreeKind::ByObject: {
        void *object;
        std::memcpy(&object, value, 4);
        std::snprintf(key, sizeof(key), "%s=", objects.Name(object).c_str());
        reportOffset = 4;
        break;
    }
    }
    return key + DescribeReport(value + reportOffset, objects);
}

std::string DescribeSubtree(const RawNode *node, TreeKind kind, const Objects &objects, int depth)
{
    if (node->isNil) return ".";
    if (depth > 64) return "!deep";
    return "(" + DescribeSubtree(node->left, kind, objects, depth + 1) + (node->colour ? " B " : " R ") +
           DescribeNodeValue(node, kind, objects) + " " + DescribeSubtree(node->right, kind, objects, depth + 1) + ")";
}

std::string DescribeState(const void *state, const Objects &objects)
{
    std::string out;
    static const TreeKind kKinds[] = {TreeKind::Reports, TreeKind::ByCode, TreeKind::ByPosition, TreeKind::ByObject};
    for (int i = 0; i < 4; ++i) {
        const uint8_t *tree = static_cast<const uint8_t *>(state) + 8 * i;
        RawNode *head;
        uint32_t size;
        std::memcpy(&head, tree, 4);
        std::memcpy(&size, tree + 4, 4);
        out += "size " + std::to_string(size) + " ";
        if (!head || !head->isNil) {
            out += "bad head | ";
            continue;
        }
        out += DescribeSubtree(head->parent, kKinds[i], objects, 0) + " | ";
    }
    return out;
}

// ---- inputs ----
struct Rng {
    uint32_t state;
    uint32_t Next()
    {
        state = state * 1664525u + 1013904223u;
        return state >> 8;
    }
    uint32_t Below(uint32_t n) { return Next() % n; }
};

const float kNaN = std::numeric_limits<float>::quiet_NaN();
const Vec3 kPositions[] = {
    {0, 0, 0},
    {1, 2, 3},
    {FromBits(0x3f800001), 2, 3},             // x one ulp up: equal under NearlyEqual
    {1, 2, FromBits(0x40400001)},             // z one ulp up
    {1, 2, FromBits(0x40400028)},             // z forty ulps up: not equal
    {FromBits(0x3f800028), 2, 3},             // x forty ulps up
    {-0.0f, 0, 0},
    {5, -1, 3},
    {1, 2.5f, 3},
    {1, FromBits(0x40200001), 3},             // y one ulp above 2.5: y compares exactly
    {kNaN, 0, 1},
    {2, 2, -3},
};
constexpr int kPositionCount = sizeof(kPositions) / sizeof(kPositions[0]);
const int32_t kCodes[] = {0, 1, 2, 3, 5, 9, 12, -4};
const uint32_t kKinds[] = {0, 0, 0, 1, 2, 3};

RawReport MakeReport(Rng &rng, Objects &objects)
{
    RawReport r;
    r.code = kCodes[rng.Below(8)];
    std::memcpy(r.position, &kPositions[rng.Below(kPositionCount)], 12);
    const int object = int(rng.Below(kObjectCount + 2)) - 2; // null a third of the time
    r.object = objects.Get(object < 0 ? -1 : object);
    r.kind = kKinds[rng.Below(6)];
    return r;
}

using StateCtor = void *(__thiscall *)(void *);
using StateDtor = void(__thiscall *)(void *);
using AddFn = void(__thiscall *)(void *, const void *);
using ResetFn = void(__thiscall *)(void *);
using FindFn = bool(__thiscall *)(const void *, int32_t, Vec3 *);

// One side of a SnapState scenario: build, add the reports (and between the two batches, a Reset when `resetAt` is not
// negative), query, destroy. `log` gathers the states and query answers; the events are in gEvents.
struct SideCalls {
    StateCtor construct;
    StateDtor destroy;
    AddFn add;
    ResetFn reset;
    FindFn find;
};

void RunScenario(const SideCalls &calls, const std::vector<RawReport> &first, const std::vector<RawReport> &second,
                 bool resetBetween, bool queries, Objects &objects, std::vector<std::string> &log)
{
    alignas(8) uint8_t state[0x20];
    std::memset(state, 0xab, sizeof state);
    calls.construct(state);
    for (const RawReport &r : first) calls.add(state, &r);
    log.push_back(DescribeState(state, objects));
    if (queries) {
        for (int32_t code : {-4, 0, 1, 2, 3, 5, 9, 12, 7}) {
            Vec3 out{FromBits(0xdeadbeef), FromBits(0xdeadbeef), FromBits(0xdeadbeef)};
            const bool found = calls.find(state, code, &out);
            const bool foundNoOut = calls.find(state, code, nullptr);
            char buf[96];
            std::snprintf(buf, sizeof(buf), "find %d: %d %d %08x %08x %08x", code, found, foundNoOut, Bits(out.x),
                          Bits(out.y), Bits(out.z));
            log.push_back(buf);
        }
    }
    if (resetBetween) {
        calls.reset(state);
        log.push_back("after reset: " + DescribeState(state, objects));
    }
    for (const RawReport &r : second) calls.add(state, &r);
    log.push_back(DescribeState(state, objects));
    calls.destroy(state);
    log.push_back("counts " + objects.Counts());
}

void CompareScenarios(difftest::Context &ctx, const SideCalls &original, const SideCalls &ours, bool resetBetween,
                      bool queries, uint32_t trials)
{
    ServiceScope service(ctx);
    shape::StandIn ground{0x7dddc0, &worldmath::WithGroundHeight, &StandGround};
    for (uint32_t trial = 0; trial < trials; ++trial) {
        std::vector<std::string> logs[2], events[2];
        size_t leaked[2];
        for (int side = 0; side < 2; ++side) {
            Objects objects;
            Rng rng{trial * 7919u + 13u};
            std::vector<RawReport> first, second;
            const uint32_t firstCount = trial % 23 == 0 ? 0 : 1 + rng.Below(14);
            for (uint32_t i = 0; i < firstCount; ++i) first.push_back(MakeReport(rng, objects));
            const uint32_t secondCount = rng.Below(4);
            for (uint32_t i = 0; i < secondCount; ++i) second.push_back(MakeReport(rng, objects));
            ctx.Mark(side ? "ours" : "original");
            BeginSide();
            RunScenario(side ? ours : original, first, second, resetBetween, queries, objects, logs[side]);
            events[side] = gEvents;
            leaked[side] = EndSide();
        }
        ++ctx.cases;
        if (logs[0] != logs[1]) {
            size_t i = 0;
            while (i < logs[0].size() && i < logs[1].size() && logs[0][i] == logs[1][i]) ++i;
            ctx.Fail("trial %u: state %zu differs:\n  original %s\n  ours     %s", trial, i,
                     i < logs[0].size() ? logs[0][i].c_str() : "(none)", i < logs[1].size() ? logs[1][i].c_str() : "(none)");
        }
        if (events[0] != events[1])
            ctx.Fail("trial %u: events differ %s", trial, FirstDifference(events[0], events[1]).c_str());
        if (leaked[0] != leaked[1] || leaked[1] != 0)
            ctx.Fail("trial %u: blocks left %zu / %zu", trial, leaked[0], leaked[1]);
    }
}

// Our SnapState behind the original's __thiscall signatures, so one scenario driver runs both sides.
struct OurSideAdapters {
    static void *__fastcall Construct(void *memory, void *) { return new (memory) SnapState; }
    static void __fastcall Destroy(SnapState *state, void *) { state->~SnapState(); }
    static void __fastcall Add(SnapState *state, void *, const SnapErrorReport *report) { state->Add(*report); }
    static void __fastcall Reset(SnapState *state, void *) { state->Reset(); }
    static bool __fastcall Find(const SnapState *state, void *, int32_t code, Vec3 *out)
    {
        return state->FindPosition(code, out);
    }
};

SideCalls OriginalCalls(difftest::Context &ctx)
{
    return {ctx.Original<StateCtor>(0x7f02f0), ctx.Original<StateDtor>(0x7f04e0), ctx.Original<AddFn>(0x7f0720),
            ctx.Original<ResetFn>(0x7f0ad0), ctx.Original<FindFn>(0x7f0b60)};
}
SideCalls OurCalls()
{
    using S = OurSideAdapters;
    return {reinterpret_cast<StateCtor>(&S::Construct), reinterpret_cast<StateDtor>(&S::Destroy),
            reinterpret_cast<AddFn>(&S::Add), reinterpret_cast<ResetFn>(&S::Reset), reinterpret_cast<FindFn>(&S::Find)};
}

// ---- report constructors ----
// Runs one construction on each side into a buffer of 0xab bytes; compares the bytes, the result, the events and the
// counts.
template <class Original, class Ours>
void CompareConstruction(difftest::Context &ctx, const char *what, Original original, Ours ours)
{
    uint8_t bytes[2][0x18];
    std::vector<std::string> events[2];
    std::string counts[2];
    bool returnedSelf[2];
    for (int side = 0; side < 2; ++side) {
        Objects objects;
        alignas(8) uint8_t report[0x18];
        std::memset(report, 0xab, sizeof report);
        BeginSide();
        ctx.Mark(side ? "ours" : "original");
        void *result = side ? ours(report, objects) : original(report, objects);
        returnedSelf[side] = result == report;
        std::memcpy(bytes[side], report, sizeof report);
        // The object pointer, if any, is the side's own fake: compare it by name.
        void *object;
        std::memcpy(&object, report + 0x10, 4);
        const std::string name = objects.Name(object);
        if (name != "null" && name != "?") std::memset(bytes[side] + 0x10, 0, 4);
        events[side] = gEvents;
        events[side].push_back("object " + (std::memcmp(report + 0x10, "\xab\xab\xab\xab", 4) ? name : std::string("untouched")));
        counts[side] = objects.Counts();
        EndSide();
    }
    ++ctx.cases;
    if (std::memcmp(bytes[0], bytes[1], 0x18) != 0)
        ctx.Fail("%s: bytes differ: original %s, ours %s", what, DescribeReport(bytes[0], Objects()).c_str(),
                 DescribeReport(bytes[1], Objects()).c_str());
    if (!returnedSelf[0] || !returnedSelf[1]) ctx.Fail("%s: did not return the report", what);
    if (events[0] != events[1]) ctx.Fail("%s: events differ %s", what, FirstDifference(events[0], events[1]).c_str());
    if (counts[0] != counts[1]) ctx.Fail("%s: counts %s vs %s", what, counts[0].c_str(), counts[1].c_str());
}

const float kCoordinates[] = {0.0f, -0.0f, 1.5f, -2.25f, 1e30f, FromBits(0x00000001), kNaN, 3.0f};

} // namespace snapstate_test

using namespace snapstate_test;

DIFF_TEST(WorldSnapState_ConstructDefault, 0x7f02d0)
{
    using Fn = void *(__thiscall *)(void *);
    const auto original = ctx.Original<Fn>(0x7f02d0);
    CompareConstruction(
        ctx, "default", [&](void *r, Objects &) { return original(r); },
        [](void *r, Objects &) -> void * { return ObjectPlacement::SnapErrorReportAdapters::Construct(r, nullptr); });
}

DIFF_TEST(WorldSnapState_ConstructCode, 0x7efe60)
{
    using Fn = void *(__thiscall *)(void *, int32_t);
    const auto original = ctx.Original<Fn>(0x7efe60);
    for (int32_t code : {0, 1, -1, 5, 9, 0x7fffffff, int32_t(0x80000000)}) {
        CompareConstruction(
            ctx, "code", [&](void *r, Objects &) { return original(r, code); },
            [&](void *r, Objects &) -> void * {
                return ObjectPlacement::SnapErrorReportAdapters::ConstructCode(r, nullptr, code);
            });
    }
}

DIFF_TEST(WorldSnapState_ConstructAt, 0x7efe80)
{
    using Fn = void *(__thiscall *)(void *, int32_t, const Vec3 *);
    const auto original = ctx.Original<Fn>(0x7efe80);
    ServiceScope service(ctx);
    shape::StandIn ground{0x7dddc0, &worldmath::WithGroundHeight, &StandGround};
    for (int32_t code : {0, 3, -7}) {
        for (const Vec3 &p : kPositions) {
            CompareConstruction(
                ctx, "at", [&](void *r, Objects &) { return original(r, code, &p); },
                [&](void *r, Objects &) -> void * {
                    return ObjectPlacement::SnapErrorReportAdapters::ConstructAt(r, nullptr, code, &p);
                });
        }
    }
}

DIFF_TEST(WorldSnapState_ConstructOnGround, 0x7eff40)
{
    using Fn = void *(__thiscall *)(void *, int32_t, const Vec3 *);
    const auto original = ctx.Original<Fn>(0x7eff40);
    shape::StandIn ground{0x7dddc0, &worldmath::WithGroundHeight, &StandGround};
    for (int32_t code : {0, 4, -2}) {
        for (float x : kCoordinates) {
            for (float y : {0.0f, 2.5f, -1.0f}) {
                const Vec3 p{x, y, 17.0f};
                CompareConstruction(
                    ctx, "on ground", [&](void *r, Objects &) { return original(r, code, &p); },
                    [&](void *r, Objects &) -> void * {
                        return ObjectPlacement::SnapErrorReportAdapters::ConstructOnGround(r, nullptr, code, &p);
                    });
            }
        }
    }
}

DIFF_TEST(WorldSnapState_ConstructOnGroundAbout, 0x7effb0)
{
    using Fn = void *(__thiscall *)(void *, int32_t, const Vec3 *, void *, uint32_t);
    const auto original = ctx.Original<Fn>(0x7effb0);
    shape::StandIn ground{0x7dddc0, &worldmath::WithGroundHeight, &StandGround};
    for (int32_t code : {0, 6, -9}) {
        for (int object = -1; object < kObjectCount; ++object) {
            for (uint32_t kind : {0u, 1u, 2u, 0xffffffffu}) {
                for (float x : {0.0f, 1.5f, kNaN}) {
                    const Vec3 p{x, -3.0f, 9.0f};
                    CompareConstruction(
                        ctx, "on ground about",
                        [&](void *r, Objects &o) { return original(r, code, &p, o.Get(object), kind); },
                        [&](void *r, Objects &o) -> void * {
                            return ObjectPlacement::SnapErrorReportAdapters::ConstructOnGroundAbout(r, nullptr, code, &p,
                                                                                                    o.Get(object), kind);
                        });
                }
            }
        }
    }
}

// Lane 261214zj: the tile's centre (worldmath::TileCentre: x + 0.5, y + 0.5, the level word as it is) on the ground.
DIFF_TEST(WorldSnapState_ConstructOnGroundOfTile, 0x7f0070)
{
    using Fn = void *(__thiscall *)(void *, int32_t, const nTSWorld::WorldTile *);
    const auto original = ctx.Original<Fn>(0x7f0070);
    shape::StandIn ground{0x7dddc0, &worldmath::WithGroundHeight, &StandGround};
    for (int32_t code : {0, 0x2d, -3}) {
        for (int32_t x : {0, -1, 7, 64, INT32_MIN}) {
            for (int32_t y : {0, 3, -20}) {
                for (int32_t level : {0, 1, -1, 0x3f800000}) {
                    const nTSWorld::WorldTile tile{x, y, level, int8_t(0x5a), {1, 2, 3}};
                    CompareConstruction(
                        ctx, "of tile", [&](void *r, Objects &) { return original(r, code, &tile); },
                        [&](void *r, Objects &) -> void * {
                            return ObjectPlacement::SnapErrorReportAdapters::ConstructOnGroundOfTile(r, nullptr, code,
                                                                                                     &tile);
                        });
                }
            }
        }
    }
}

// The same for one quadrant of a tile (worldmath::QuadrantCentre).
DIFF_TEST(WorldSnapState_ConstructOnGroundOfQuadrant, 0x7efec0)
{
    using Fn = void *(__thiscall *)(void *, int32_t, const worldmath::TileQuadrant *);
    const auto original = ctx.Original<Fn>(0x7efec0);
    shape::StandIn ground{0x7dddc0, &worldmath::WithGroundHeight, &StandGround};
    for (int32_t code : {0, 0x56, -3}) {
        for (int32_t x : {0, -1, 7, 64}) {
            for (int32_t y : {0, 3, -20}) {
                for (int32_t level : {0, 2, -1}) {
                    for (int quadrant : {1, 2, 4, 8}) {
                        const worldmath::TileQuadrant tile{x, y, level, uint8_t(quadrant)};
                        CompareConstruction(
                            ctx, "of quadrant", [&](void *r, Objects &) { return original(r, code, &tile); },
                            [&](void *r, Objects &) -> void * {
                                return ObjectPlacement::SnapErrorReportAdapters::ConstructOnGroundOfQuadrant(r, nullptr,
                                                                                                             code, &tile);
                            });
                    }
                }
            }
        }
    }
}

DIFF_TEST(WorldSnapState_ConstructOnGroundOfBox, 0x7f0170)
{
    using Fn = void *(__thiscall *)(void *, int32_t, const BoundBox *);
    const auto original = ctx.Original<Fn>(0x7f0170);
    shape::StandIn ground{0x7dddc0, &worldmath::WithGroundHeight, &StandGround};
    for (int32_t code : {0, 8}) {
        for (float a : kCoordinates) {
            for (float b : {1.0f, -3.5f, 1e30f}) {
                const BoundBox box{{a, b, 2.0f}, {b, a + 1.0f, -5.0f}};
                CompareConstruction(
                    ctx, "of box", [&](void *r, Objects &) { return original(r, code, &box); },
                    [&](void *r, Objects &) -> void * {
                        return ObjectPlacement::SnapErrorReportAdapters::ConstructOnGroundOfBox(r, nullptr, code, &box);
                    });
            }
        }
    }
}

DIFF_TEST(WorldSnapState_Assign, 0x7f05a0)
{
    using Fn = void *(__thiscall *)(void *, const void *);
    const auto original = ctx.Original<Fn>(0x7f05a0);
    for (int from = -1; from < kObjectCount; ++from) {
        for (int to = -1; to < kObjectCount; ++to) {
            for (int self = 0; self < 2; ++self) {
                if (self && from != to) continue;
                uint8_t bytes[2][0x18];
                std::vector<std::string> events[2];
                std::string counts[2];
                bool returned[2];
                for (int side = 0; side < 2; ++side) {
                    Objects objects;
                    // Both reports hold a counted reference to their object (as a report the game built would).
                    RawReport source{11, {1.5f, kNaN, -2.0f}, objects.Get(from), 2};
                    RawReport target{-3, {9.0f, 8.0f, 7.0f}, objects.Get(to), 0x55};
                    if (from >= 0) ++objects.objects[from].refs;
                    if (to >= 0) ++objects.objects[to].refs;
                    RawReport *dst = &target;
                    const RawReport *src = self ? &target : &source;
                    BeginSide();
                    ctx.Mark(side ? "ours" : "original");
                    void *result = side ? &(*reinterpret_cast<SnapErrorReport *>(dst) =
                                                *reinterpret_cast<const SnapErrorReport *>(src))
                                        : original(dst, src);
                    returned[side] = result == dst;
                    // Object pointers differ per side; compare the object's index in their place.
                    RawReport copy = *dst;
                    const int32_t objectIndex = copy.object ? static_cast<FakeObject *>(copy.object)->index : -1;
                    copy.object = nullptr;
                    std::memcpy(bytes[side], &copy, 0x18);
                    std::memcpy(bytes[side] + offsetof(RawReport, object), &objectIndex, sizeof(objectIndex));
                    events[side] = gEvents;
                    counts[side] = objects.Counts();
                    EndSide();
                }
                ++ctx.cases;
                if (std::memcmp(bytes[0], bytes[1], 0x18) != 0) ctx.Fail("assign %d -> %d self %d: bytes differ", from, to, self);
                if (!returned[0] || !returned[1]) ctx.Fail("assign %d -> %d: did not return this", from, to);
                if (events[0] != events[1])
                    ctx.Fail("assign %d -> %d self %d: events differ %s", from, to, self,
                             FirstDifference(events[0], events[1]).c_str());
                if (counts[0] != counts[1]) ctx.Fail("assign %d -> %d: counts %s vs %s", from, to, counts[0].c_str(), counts[1].c_str());
            }
        }
    }
}

DIFF_TEST(WorldSnapState_EffectiveCode, 0x7f0c70)
{
    using Fn = int32_t(__cdecl *)(const void *);
    const auto original = ctx.Original<Fn>(0x7f0c70);
    for (int32_t code : {0, 1, 5, 9, -1, 0x7fffffff}) {
        for (uint32_t kind : {0u, 1u, 2u, 3u, 0x101u, 0x80000001u, 0xffffffffu}) {
            const RawReport r{code, {0, 0, 0}, nullptr, kind};
            const int32_t want = original(&r);
            const int32_t got = ObjectPlacement::EffectiveCode(*reinterpret_cast<const SnapErrorReport *>(&r));
            ++ctx.cases;
            if (want != got) ctx.Fail("code %d kind %#x: original %d, ours %d", code, kind, want, got);
        }
    }
}

DIFF_TEST(WorldSnapState_PositionLess, 0x78e05a)
{
    using Fn = bool(__thiscall *)(const void *, Vec3, Vec3);
    const auto original = ctx.Original<Fn>(0x78e05a);
    static const float kValues[] = {0.0f, -0.0f, 1.0f, FromBits(0x3f800001), FromBits(0x3f80001f), FromBits(0x3f800020),
                                    FromBits(0x3f800021), -1.0f, kNaN, std::numeric_limits<float>::infinity(),
                                    FromBits(0x00000001), FromBits(0x80000005)};
    const ObjectPlacement::PositionLess ours;
    for (float za : kValues)
        for (float zb : kValues)
            for (float xa : {1.0f, FromBits(0x3f800001), FromBits(0x3f800040), kNaN})
                for (float xb : {1.0f, FromBits(0x3f80003f)})
                    for (float ya : {2.0f, FromBits(0x40000001), kNaN})
                        for (float yb : {2.0f, -2.0f}) {
                            const Vec3 a{xa, ya, za}, b{xb, yb, zb};
                            const bool want = original(nullptr, a, b);
                            const bool got = ours(a, b);
                            ++ctx.cases;
                            if (want != got)
                                ctx.Fail("(%08x %08x %08x) < (%08x %08x %08x): original %d, ours %d", Bits(xa), Bits(ya),
                                         Bits(za), Bits(xb), Bits(yb), Bits(zb), want, got);
                        }
}

DIFF_TEST(WorldSnapState_ReportLess, 0x7f0660)
{
    using Fn = bool(__thiscall *)(const void *, const void *, const void *);
    const auto original = ctx.Original<Fn>(0x7f0660);
    Objects objects;
    std::vector<RawReport> reports;
    for (int32_t code : {3, 5, 9, -1})
        for (uint32_t kind : {0u, 1u, 2u})
            for (int object : {-1, 0, 1})
                for (int p : {1, 2, 4, 10}) {
                    RawReport r{code, {}, objects.Get(object), kind};
                    std::memcpy(r.position, &kPositions[p], 12);
                    reports.push_back(r);
                }
    const ObjectPlacement::ReportLess ours;
    for (const RawReport &a : reports)
        for (const RawReport &b : reports) {
            const bool want = original(nullptr, &a, &b);
            const bool got = ours(*reinterpret_cast<const SnapErrorReport *>(&a), *reinterpret_cast<const SnapErrorReport *>(&b));
            ++ctx.cases;
            if (want != got)
                ctx.Fail("%s < %s: original %d, ours %d", DescribeReport(&a, objects).c_str(),
                         DescribeReport(&b, objects).c_str(), want, got);
        }
}

DIFF_TEST(WorldSnapState_CodeGreater, 0x7f0600)
{
    using Fn = bool(__thiscall *)(const void *, int32_t, int32_t);
    const auto original = ctx.Original<Fn>(0x7f0600);
    static const int32_t kValues[] = {int32_t(0x80000000), -5, -1, 0, 1, 5, 9, 0x7fffffff};
    const ObjectPlacement::CodeGreater ours;
    for (int32_t a : kValues)
        for (int32_t b : kValues) {
            const bool want = original(nullptr, a, b);
            const bool got = ours(a, b);
            ++ctx.cases;
            if (want != got) ctx.Fail("%d > %d: original %d, ours %d", a, b, want, got);
        }
}

DIFF_TEST(WorldSnapState_Add, 0x7f0720)
{
    SideCalls original = OriginalCalls(ctx);
    SideCalls ours = OurCalls();
    CompareScenarios(ctx, original, ours, false, false, 400);
}

DIFF_TEST(WorldSnapState_Reset, 0x7f0ad0)
{
    SideCalls original = OriginalCalls(ctx);
    SideCalls ours = OurCalls();
    CompareScenarios(ctx, original, ours, true, false, 200);
}

DIFF_TEST(WorldSnapState_FindPosition, 0x7f0b60)
{
    SideCalls original = OriginalCalls(ctx);
    SideCalls ours = OurCalls();
    CompareScenarios(ctx, original, ours, false, true, 200);
}

namespace snapstate_test {

using NodeAllocator = void *(__fastcall *)(void *, void *, uint32_t, const void *);

void CompareNodeAllocator(difftest::Context &ctx, uint32_t rva, NodeAllocator ours, uint32_t nodeSize)
{
    using Fn = void *(__thiscall *)(void *, uint32_t, const void *);
    const auto original = ctx.Original<Fn>(rva);
    ServiceScope service(ctx);
    static const uint32_t kCounts[] = {0, 1, 2, 3, 100, 0x05d1745du, 0x06666666u, 0x06666667u, 0x7fffffffu, 0x80000000u,
                                       0xffffffffu};
    for (uint32_t count : kCounts) {
        // The allocator object and the hint are unused: try them null and pointing at a live word.
        uint32_t allocatorWord = 0x5a5a5a5au, hintWord = 0xdeadbeefu;
        for (int pointers = 0; pointers < 2; ++pointers) {
            std::vector<std::string> events[2];
            bool good[2];
            for (int side = 0; side < 2; ++side) {
                BeginSide();
                void *const ecx = pointers ? &allocatorWord : nullptr;
                const void *const hint = pointers ? &hintWord : nullptr;
                void *block = side ? ours(ecx, nullptr, count, hint) : original(ecx, count, hint);
                good[side] = block == gHugeBlock || gBlocks.count(block) == 1;
                events[side] = gEvents;
                EndSide();
            }
            ++ctx.cases;
            char expect[32];
            std::snprintf(expect, sizeof(expect), "alloc %#x", count * nodeSize);
            if (events[0] != events[1])
                ctx.Fail("%#x count %#x: events differ %s", rva, count, FirstDifference(events[0], events[1]).c_str());
            if (events[0].size() != 1 || events[0][0] != expect)
                ctx.Fail("%#x count %#x: expected %s, original %s", rva, count, expect, Joined(events[0]).c_str());
            if (!good[0] || !good[1]) ctx.Fail("%#x count %#x: not the service's block", rva, count);
        }
    }
}

} // namespace snapstate_test

DIFF_TEST(WorldSnapState_AllocateNodes28, 0x2e5870)
{
    CompareNodeAllocator(ctx, 0x2e5870, &ObjectPlacement::SnapNodeAllocatorAdapters::Allocate28, 0x28);
}

DIFF_TEST(WorldSnapState_AllocateNodes2C, 0x7f0da0)
{
    CompareNodeAllocator(ctx, 0x7f0da0, &ObjectPlacement::SnapNodeAllocatorAdapters::Allocate2C, 0x2c);
}

DIFF_TEST(WorldSnapState_AllocateNodes34, 0x7f0d00)
{
    CompareNodeAllocator(ctx, 0x7f0d00, &ObjectPlacement::SnapNodeAllocatorAdapters::Allocate34, 0x34);
}

DIFF_TEST(WorldSnapState_SnapStateConstruct, 0x7f02f0)
{
    ServiceScope service(ctx);
    const auto originalCtor = ctx.Original<StateCtor>(0x7f02f0);
    const auto originalDtor = ctx.Original<StateDtor>(0x7f04e0);
    std::string states[2];
    std::vector<std::string> events[2];
    bool returnedSelf[2] = {};
    size_t leaked[2] = {};
    for (int side = 0; side < 2; ++side) {
        Objects objects;
        alignas(8) uint8_t storage[0x20];
        std::memset(storage, 0xab, sizeof(storage));
        ctx.Mark(side ? "ours" : "original");
        BeginSide();
        void *const result = side ? ObjectPlacement::SnapStateAdapters::Construct(storage, nullptr) : originalCtor(storage);
        returnedSelf[side] = result == storage;
        states[side] = DescribeState(storage, objects);
        if (side) ObjectPlacement::SnapStateAdapters::Destruct(reinterpret_cast<SnapState *>(storage), nullptr);
        else originalDtor(storage);
        events[side] = gEvents;
        leaked[side] = EndSide();
    }
    ++ctx.cases;
    if (!returnedSelf[0] || !returnedSelf[1]) ctx.Fail("construct did not return storage");
    if (states[0] != states[1]) ctx.Fail("states differ: %s vs %s", states[0].c_str(), states[1].c_str());
    if (events[0] != events[1]) ctx.Fail("events differ %s", FirstDifference(events[0], events[1]).c_str());
    if (leaked[0] != 0 || leaked[1] != 0) ctx.Fail("leaked blocks: %zu / %zu", leaked[0], leaked[1]);
}

DIFF_TEST(WorldSnapState_SnapStateDestruct, 0x7f04e0)
{
    ServiceScope service(ctx);
    const auto originalCtor = ctx.Original<StateCtor>(0x7f02f0);
    const auto originalDtor = ctx.Original<StateDtor>(0x7f04e0);
    const auto originalAdd = ctx.Original<AddFn>(0x7f0720);
    for (uint32_t trial = 0; trial < 40; ++trial) {
        std::vector<std::string> events[2];
        std::string counts[2];
        size_t leaked[2] = {};
        for (int side = 0; side < 2; ++side) {
            Objects objects;
            Rng rng{trial * 3571u + 99u};
            const uint32_t count = trial == 0 ? 0 : 1 + rng.Below(10);
            std::vector<RawReport> reports;
            for (uint32_t i = 0; i < count; ++i) reports.push_back(MakeReport(rng, objects));
            alignas(8) uint8_t storage[0x20];
            std::memset(storage, 0xab, sizeof(storage));
            ctx.Mark(side ? "ours" : "original");
            BeginSide();
            if (side) {
                auto *const state = ObjectPlacement::SnapStateAdapters::Construct(storage, nullptr);
                for (const RawReport &r : reports) state->Add(*reinterpret_cast<const SnapErrorReport *>(&r));
                gEvents.clear(); // compare destruction events directly
                ObjectPlacement::SnapStateAdapters::Destruct(state, nullptr);
            } else {
                originalCtor(storage);
                for (const RawReport &r : reports) originalAdd(storage, &r);
                gEvents.clear();
                originalDtor(storage);
            }
            events[side] = gEvents;
            counts[side] = objects.Counts();
            leaked[side] = EndSide();
        }
        ++ctx.cases;
        if (events[0] != events[1])
            ctx.Fail("trial %u: events differ %s", trial, FirstDifference(events[0], events[1]).c_str());
        if (counts[0] != counts[1])
            ctx.Fail("trial %u: counts differ %s vs %s", trial, counts[0].c_str(), counts[1].c_str());
        if (leaked[0] != 0 || leaked[1] != 0)
            ctx.Fail("trial %u: leaked blocks %zu / %zu", trial, leaked[0], leaked[1]);
    }
}
