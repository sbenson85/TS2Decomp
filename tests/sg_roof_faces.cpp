// Differential tests for the gable roofs' open callees (lane 261116i, scenegraph row LT3e2; src/sg/RoofFaces.cpp,
// src/sg/RoofFaces.size.cpp, src/sg/RoofFaces.h).
//
// The pure helpers (0x7a7bd0, 0x7a7bf0, 0x7a7c10, 0x7a7c30, 0x3f0240, 0x3ec470, 0x7e17e0) run on both sides over every
// pair of a float table (NaNs of several payloads and both signs, infinities, signed zeros, denormals, the thresholds
// +-0.1f and their neighbours) and over random words; the cached getters (0x20defb, 0x20df51) over every state of
// their cells, the framework service and the scene graph system, with an ordered call log of logging fakes.
#include "difftest.h"
#include "sg/RoofFaces.h"
#include "sg_roof_faces_fixture.h"

#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <set>
#include <vector>

namespace sgfaces {
namespace {

float F(uint32_t bits)
{
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

uint32_t B(float f)
{
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}

// The float table: the thresholds and their neighbours, zeros, infinities, NaNs and ordinary values.
std::vector<float> FloatTable()
{
    const uint32_t bits[] = {
        0x3dcccccd, 0x3dcccccc, 0x3dccccce, 0xbdcccccd, 0xbdcccccc, 0xbdccccce, // +-0.1f and neighbours
        0x00000000, 0x80000000, 0x00000001, 0x80000001, 0x007fffff, 0x807fffff,  // zeros, denormals
        0x7f800000, 0xff800000, 0x7fc00000, 0xffc00000, 0x7fc00001, 0x7fa00000,  // infinities, NaNs
        0xff812345, 0x3f800000, 0xbf800000, 0x3e4ccccd, 0xbe4ccccd, 0x3c23d70a,  // +-1, +-0.2, 0.01
        0x7f7fffff, 0xff7fffff, 0x3f000000, 0xbf000000,
    };
    std::vector<float> out;
    for (uint32_t b : bits) out.push_back(F(b));
    return out;
}

// One predicate (or the side) over every pair of the table and random words.
template <typename Ours>
void CheckNormalFn(difftest::Context &ctx, uint32_t rva, Ours ours, const char *name)
{
    using Fn = uint8_t(__cdecl *)(const float *);
    auto orig = ctx.Original<Fn>(rva);
    const std::vector<float> table = FloatTable();
    std::mt19937 rng(rva);
    auto one = [&](float x, float y) {
        alignas(8) float a[2] = {x, y};
        alignas(8) float b[2] = {x, y};
        const uint8_t ra = orig(a);
        const uint8_t rb = static_cast<uint8_t>(ours(b));
        ++ctx.cases;
        if (ra != rb || std::memcmp(a, b, sizeof a) != 0)
            ctx.Fail("%s(%08x, %08x): original %u, ours %u", name, B(x), B(y), ra, rb);
    };
    for (float x : table)
        for (float y : table) one(x, y);
    for (int i = 0; i < 2000; ++i) one(F(rng()), F(rng()));
    std::uniform_real_distribution<float> around(-0.3f, 0.3f); // (not `near`: windows.h defines it away)
    for (int i = 0; i < 2000; ++i) one(around(rng), around(rng));
}

} // namespace
} // namespace sgfaces

DIFF_TEST(RoofFaces_NormalLeansNegX, 0x7a7bd0)
{
    sgfaces::CheckNormalFn(ctx, 0x7a7bd0, nTSSG::NormalLeansNegX, "NormalLeansNegX");
}

DIFF_TEST(RoofFaces_NormalLeansNegY, 0x7a7bf0)
{
    sgfaces::CheckNormalFn(ctx, 0x7a7bf0, nTSSG::NormalLeansNegY, "NormalLeansNegY");
}

DIFF_TEST(RoofFaces_NormalLeansPosX, 0x7a7c10)
{
    sgfaces::CheckNormalFn(ctx, 0x7a7c10, nTSSG::NormalLeansPosX, "NormalLeansPosX");
}

DIFF_TEST(RoofFaces_NormalLeansPosY, 0x7a7c30)
{
    sgfaces::CheckNormalFn(ctx, 0x7a7c30, nTSSG::NormalLeansPosY, "NormalLeansPosY");
}

// 0x3f0240: every side value (2, 8, 1, 4, 0) and every order between two leans that hold at once.
DIFF_TEST(RoofFaces_NormalSide, 0x3f0240)
{
    sgfaces::CheckNormalFn(ctx, 0x3f0240, nTSSG::RoofNormalSide, "RoofNormalSide");
    // Path counters: each side reached by the table pass alone.
    const std::vector<float> table = sgfaces::FloatTable();
    unsigned hits[9] = {};
    for (float x : table)
        for (float y : table) {
            const float n[2] = {x, y};
            ++hits[nTSSG::RoofNormalSide(n)];
        }
    for (unsigned side : {0u, 1u, 2u, 4u, 8u})
        if (hits[side] < 40) ctx.Fail("side %u reached %u times (under 40)", side, hits[side]);
}

// 0x3ec470: the three records' flags words over all eight bit-2 patterns, every other bit and the halves random.
DIFF_TEST(RoofFaces_CountMarkedEdges, 0x3ec470)
{
    using Fn = uint32_t(__cdecl *)(const nTSSG::RoofEdgeRecord *);
    auto orig = ctx.Original<Fn>(0x3ec470);
    std::mt19937 rng(0x3ec470);
    unsigned hits[4] = {};
    for (int i = 0; i < 4000; ++i) {
        nTSSG::RoofEdgeRecord a[4], b[4];
        for (auto &r : a) {
            r.flags = rng();
            r.half = static_cast<uint16_t>(rng());
            r.rest = static_cast<uint16_t>(rng());
        }
        const unsigned pattern = static_cast<unsigned>(i) & 7;
        for (unsigned k = 0; k < 3; ++k)
            a[k].flags = (a[k].flags & ~4u) | (((pattern >> k) & 1) << 2);
        if (i % 5 == 0)
            for (unsigned k = 0; k < 3; ++k) a[k].flags &= 4u; // only bit 2 (or nothing)
        if (i % 7 == 0)
            for (unsigned k = 0; k < 3; ++k) a[k].flags |= ~4u; // every other bit
        std::memcpy(b, a, sizeof a);
        const uint32_t ra = orig(a);
        const uint32_t rb = nTSSG::RoofCountMarkedEdges(b);
        ++ctx.cases;
        if (ra < 4) ++hits[ra];
        if (ra != rb || std::memcmp(a, b, sizeof a) != 0)
            ctx.Fail("CountMarkedEdges %08x %08x %08x: original %u, ours %u", a[0].flags, a[1].flags, a[2].flags, ra, rb);
    }
    for (unsigned n = 0; n < 4; ++n)
        if (hits[n] < 40) ctx.Fail("count %u reached %u times (under 40)", n, hits[n]);
}

// 0x7e17e0: every kind around the table (0..40), top-bit values and random words.
DIFF_TEST(RoofFaces_KindIsDiagonal, 0x7e17e0)
{
    using Fn = uint8_t(__cdecl *)(uint32_t);
    auto orig = ctx.Original<Fn>(0x7e17e0);
    std::vector<uint32_t> kinds;
    for (uint32_t k = 0; k <= 40; ++k) kinds.push_back(k);
    for (uint32_t k : {0x80000000u, 0x8000000au, 0x80000013u, 0xffffffffu, 0xfffffff6u, 0x1000000au,0x7fffffffu,
                       0x0000010au, 0x00010013u, 0xfffffffeu})
        kinds.push_back(k);
    std::mt19937 rng(0x7e17e0);
    for (int i = 0; i < 500; ++i) kinds.push_back(rng());
    unsigned yes = 0;
    for (uint32_t k : kinds) {
        const uint8_t ra = orig(k);
        const uint8_t rb = nTSSG::RoofKindIsDiagonal(k) ? 1 : 0;
        ++ctx.cases;
        yes += ra;
        if (ra != rb) ctx.Fail("RoofKindIsDiagonal(%08x): original %u, ours %u", k, ra, rb);
    }
    if (yes != 8) ctx.Fail("diagonal kinds found %u (expected 8)", yes);
}

DIFF_TEST(RoofFaces_KindIsGreenhouse, 0x7e1d90)
{
    auto orig = ctx.Original<bool(__cdecl *)(int32_t)>(0x7e1d90);
    std::vector<int32_t> kinds;
    for (int32_t k = -3; k <= 40; ++k) kinds.push_back(k);
    for (int32_t k : {int32_t(0x8000000f), 0x0000010f, 0x0001000f, 0x7fffffff, int32_t(0x80000000), -1, 0x4000000f}) kinds.push_back(k);
    unsigned yes = 0;
    for (int32_t k : kinds) {
        const bool ra = orig(k), rb = nTSSG::RoofKindIsGreenhouse(k);
        ++ctx.cases;
        yes += ra;
        if (ra != rb) ctx.Fail("RoofKindIsGreenhouse(%08x): original %d, ours %d", static_cast<uint32_t>(k), ra, rb);
    }
    if (yes != 1) ctx.Fail("greenhouse kinds found %u (expected 1)", yes);
}

// ---- the cached getters ----

namespace sgfaces {
namespace {

constexpr uint32_t kServiceCell = 0x10c9378;      // RZFramework's cell (the framework service)
constexpr uint32_t kSgSystemCell = 0x10cc29c;     // 0x20defb's cache
constexpr uint32_t kLevelServiceCell = 0x10cc2b4; // 0x20df51's cache

struct Cells {
    void *service, *system, *level;
};

Cells Read(difftest::Context &ctx)
{
    return {*ctx.image.At<void *>(kServiceCell), *ctx.image.At<void *>(kSgSystemCell),
            *ctx.image.At<void *>(kLevelServiceCell)};
}

void Write(difftest::Context &ctx, const Cells &c)
{
    *ctx.image.At<void *>(kServiceCell) = c.service;
    *ctx.image.At<void *>(kSgSystemCell) = c.system;
    *ctx.image.At<void *>(kLevelServiceCell) = c.level;
}

struct Event {
    uint32_t what;   // 5 query, 2 release, 33 level service
    const void *self;
    uint32_t a, b;
    const void *out; // the query's out pointer
    void *systemCell, *levelCell; // the cells at the moment of the call
};

std::vector<Event> gEvents;
difftest::Context *gCtx = nullptr;
void *gQueryResult = nullptr; // what the framework's slot 5 writes (nullptr or the system)
void *gLevelResult = nullptr; // what the system's slot 33 answers

Event Logged(uint32_t what, const void *self, uint32_t a, uint32_t b, const void *out)
{
    const Cells c = Read(*gCtx);
    return {what, self, a, b, out, c.system, c.level};
}

uint32_t __fastcall Query(void *self, void *, uint32_t a, uint32_t b, void **out)
{
    gEvents.push_back(Logged(5, self, a, b, out));
    *out = gQueryResult;
    return gQueryResult != nullptr;
}

uint32_t __fastcall Release(void *self, void *)
{
    gEvents.push_back(Logged(2, self, 0, 0, nullptr));
    return 7;
}

void *__fastcall LevelService(void *self, void *)
{
    gEvents.push_back(Logged(33, self, 0, 0, nullptr));
    return gLevelResult;
}

void *gVtService[8];
void *gVtSystem[40];
void *gService[1] = {gVtService};
void *gSystem[1] = {gVtSystem};
void *gOtherSystem[1] = {gVtSystem};
int gLevelA, gLevelB; // level service stand-ins (only their addresses are used)

void SetupFakes(difftest::Context &ctx)
{
    gCtx = &ctx;
    gVtService[5] = reinterpret_cast<void *>(&Query);
    gVtService[2] = reinterpret_cast<void *>(&Release);
    gVtSystem[2] = reinterpret_cast<void *>(&Release);
    gVtSystem[33] = reinterpret_cast<void *>(&LevelService);
    gEvents.reserve(64);
}

bool SameEvents(const std::vector<Event> &a, const std::vector<Event> &b)
{
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (a[i].what != b[i].what || a[i].self != b[i].self || a[i].a != b[i].a || a[i].b != b[i].b ||
            a[i].systemCell != b[i].systemCell || a[i].levelCell != b[i].levelCell)
            return false;
    return true;
}

// Runs one getter on both sides from the same cells and fakes; compares the result, the cells and the call log.
template <typename Ours>
void CheckGetter(difftest::Context &ctx, uint32_t rva, Ours ours, const Cells &in, void *queryResult, void *levelResult)
{
    auto orig = ctx.Original<void *(__cdecl *)()>(rva);
    const Cells saved = Read(ctx);
    gQueryResult = queryResult;
    gLevelResult = levelResult;

    Write(ctx, in);
    gEvents.clear();
    void *ra = orig();
    const std::vector<Event> eventsA = gEvents;
    const Cells afterA = Read(ctx);

    Write(ctx, in);
    gEvents.clear();
    void *rb = ours();
    const Cells afterB = Read(ctx);
    Write(ctx, saved);

    ++ctx.cases;
    if (ra != rb || std::memcmp(&afterA, &afterB, sizeof afterA) != 0 || !SameEvents(eventsA, gEvents))
        ctx.Fail("getter %08x cells (%p %p %p) query %p level %p: original %p (%zu events, cells %p %p), ours %p (%zu "
                 "events, cells %p %p)",
                 rva, in.service, in.system, in.level, queryResult, levelResult, ra, eventsA.size(), afterA.system,
                 afterA.level, rb, gEvents.size(), afterB.system, afterB.level);
}

} // namespace
} // namespace sgfaces

// 0x20defb: the cell full (no call), or empty with no service, a service that answers nothing, or the system.
DIFF_TEST(RoofFaces_CachedSgSystem, 0x20defb)
{
    using namespace sgfaces;
    SetupFakes(ctx);
    for (void *system : {static_cast<void *>(nullptr), static_cast<void *>(gOtherSystem)})
        for (void *service : {static_cast<void *>(nullptr), static_cast<void *>(gService)})
            for (void *query : {static_cast<void *>(nullptr), static_cast<void *>(gSystem)})
                CheckGetter(ctx, 0x20defb, nTSSG::GetCachedSgSystem, Cells{service, system, &gLevelB}, query, nullptr);
}

// 0x20df51: the level cell full (no call), or empty: the system cached or acquired, its slot 33 answering a service
// (or null, kept null).
DIFF_TEST(RoofFaces_CachedLevelService, 0x20df51)
{
    using namespace sgfaces;
    SetupFakes(ctx);
    for (void *level : {static_cast<void *>(nullptr), static_cast<void *>(&gLevelB)})
        for (void *system : {static_cast<void *>(nullptr), static_cast<void *>(gOtherSystem)})
            for (void *answer : {static_cast<void *>(nullptr), static_cast<void *>(&gLevelA)})
                CheckGetter(ctx, 0x20df51, nTSSG::GetCachedLevelService, Cells{gService, system, level}, gSystem,
                            answer);
}

// ---- 0x3f14f0's cluster: the corner records and the roof manager (tests/sg_roof_faces_fixture.h) ----
//
// The leaves (0x3ec4a0, 0x3ec3a0, 0x3f2ed0, 0x3f2d80) run on drawn corner records (flags, ids, entries with bit words and
// side bytes; in half the cases every corner marked and some ids on all three); compared: the answer and the records
// after (entries the lookups made). The record's constructor and destructor (0x3d29e0, 0x3d40e0) on raw bytes: what the
// constructor writes (pad bytes included), the empty trees' heads, the records filled afterwards; the destructor's
// deletes in order (size, and each node's key and nil byte). 0x3f1f00, 0x3f0380 and 0x3f14f0 run on the roof manager's
// fakes: compared the call log (every slot with its arguments' bits, AddRef / Release, IsRoofEdgeCovered's own calls),
// the answer, the edge records (all eight bytes, drawn beforehand), the records and the set (0x3f0380), the caller's
// points (rewritten by the id list slot now and then) and the cover fixture's world capture.
namespace sgfacesrec {
namespace {

using namespace sgfacesfx;

// The answer a case's paths are counted by: the original's, at most 3.
template <class Call>
void RunLeaf(difftest::Context &ctx, const char *what, uint32_t salt, uint32_t cases, uint32_t answers, Call &&call)
{
    HeapStandIns heap;
    uint32_t seen[4] = {};
    for (uint32_t seed = 0; seed < cases; ++seed) {
        Blob blobs[2];
        uint32_t result = 0;
        for (int side = 0; side < 2; ++side) {
            std::mt19937 gen(seed * 2654435761u + salt);
            const uint32_t own = kIdBase + gen() % kRecords;
            const IdPool pool = DrawPool(gen, own);
            RoofVertexRecord records[3];
            DrawRecords(gen, records, pool, gen() % 2 == 0);
            const uint32_t id = gen() % 8 ? pool.ids[gen() % 5] : uint32_t(gen());
            const uint32_t bit = gen() % 3;
            ctx.Mark(side ? "ours" : "original");
            const uint32_t r = call(side, records, id, bit);
            Blob &b = blobs[side];
            b.push_back(r);
            CaptureRecords(b, records);
            if (side == 0) result = r;
        }
        if (!svcfx::Same(ctx, blobs[0], blobs[1], what, seed)) continue;
        ++seen[result < 3 ? result : 3];
    }
    for (uint32_t a = 0; a < answers; ++a)
        if (seen[a] < 40) ctx.Fail("%s: answer %u seen %u times (under 40)", what, a, seen[a]);
}

// A case of the roof manager functions: the world, the own roof and its level.
struct WorldCase {
    uint32_t own;
    int32_t level;
};
WorldCase DrawWorldCase(std::mt19937 &gen)
{
    WorldCase w;
    w.own = kIdBase + gen() % kRecords;
    w.level = gen() % 6 ? int32_t(gen() % 4) : int32_t(gen());
    DrawFacesWorld(gen, w.own, w.level);
    return w;
}

// The side word as pushed: the side byte with noise above it now and then (only the byte is read).
uint32_t SideWord(std::mt19937 &gen, uint8_t side) { return gen() % 4 ? side : (uint32_t(gen()) & 0xffffff00u) | side; }

} // namespace
} // namespace sgfacesrec

// 0x3ec4a0: every flags pattern the draws give (bit 2 counted over three records).
DIFF_TEST(RoofFaces_CountMarkedVertices, 0x3ec4a0)
{
    using namespace sgfacesrec;
    using Fn = uint32_t(__cdecl *)(const RoofVertexRecord *);
    auto orig = ctx.Original<Fn>(0x3ec4a0);
    RunLeaf(ctx, "count marked vertices", 0x3ec4a0u, 3000, 4, [&](int side, RoofVertexRecord *r, uint32_t, uint32_t) {
        return side ? nTSSG::RoofCountMarkedVertices(r) : orig(r);
    });
}

// 0x3ec3a0: pool ids and random ids against the records' sets.
DIFF_TEST(RoofFaces_CountRecordsWithId, 0x3ec3a0)
{
    using namespace sgfacesrec;
    using Fn = uint32_t(__cdecl *)(const RoofVertexRecord *, uint32_t);
    auto orig = ctx.Original<Fn>(0x3ec3a0);
    RunLeaf(ctx, "count records with id", 0x3ec3a0u, 3000, 4, [&](int side, RoofVertexRecord *r, uint32_t id, uint32_t) {
        return side ? nTSSG::RoofCountRecordsWithId(r, id) : orig(r, id);
    });
}

// 0x3f2ed0: entries present or made by the lookup, bit words 0..7 (which record answers first, the entries made after it).
DIFF_TEST(RoofFaces_AnyNeighbourEdge, 0x3f2ed0)
{
    using namespace sgfacesrec;
    using Fn = uint32_t(__cdecl *)(RoofVertexRecord *, uint32_t);
    auto orig = ctx.Original<Fn>(0x3f2ed0);
    RunLeaf(ctx, "any neighbour edge", 0x3f2ed0u, 3000, 2, [&](int side, RoofVertexRecord *r, uint32_t id, uint32_t) {
        return (side ? uint32_t(nTSSG::RoofAnyNeighbourEdge(r, id)) : orig(r, id)) & 0xff;
    });
}

// 0x3f2d80: bits 0..2 (past 2 both throw out_of_range: not drawn) over listed and unlisted ids.
DIFF_TEST(RoofFaces_CountNeighbourEdgeBit, 0x3f2d80)
{
    using namespace sgfacesrec;
    using Fn = uint32_t(__cdecl *)(RoofVertexRecord *, uint32_t, uint32_t);
    auto orig = ctx.Original<Fn>(0x3f2d80);
    RunLeaf(ctx, "count neighbour edge bit", 0x3f2d80u, 4000, 4, [&](int side, RoofVertexRecord *r, uint32_t id, uint32_t bit) {
        return side ? nTSSG::RoofCountNeighbourEdgeBit(r, id, bit) : orig(r, id, bit);
    });
}

// 0x3d29e0: the constructor over bytes filled with a pattern; the record is then filled through our containers (the trees
// the constructor made must work) and destroyed by our destructor on both sides.
DIFF_TEST(RoofFaces_VertexRecordConstruct, 0x3d29e0)
{
    using namespace sgfacesrec;
    using Fn = RoofVertexRecord *(__fastcall *)(void *, void *);
    auto orig = ctx.Original<Fn>(0x3d29e0);
    HeapStandIns heap;
    for (uint32_t seed = 0; seed < 200; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 gen(seed * 2654435761u + 0x3d29e0u);
            alignas(8) uint8_t raw[3 * sizeof(RoofVertexRecord)]; // the tested record first, two of ours after it
            for (auto &byte : raw) byte = uint8_t(gen());
            new (raw + sizeof(RoofVertexRecord)) RoofVertexRecord;
            new (raw + 2 * sizeof(RoofVertexRecord)) RoofVertexRecord;
            ctx.Mark(side ? "ours" : "original");
            RoofVertexRecord *made = side ? new (raw) RoofVertexRecord : orig(raw, nullptr);
            Blob &b = blobs[side];
            b.push_back(made == reinterpret_cast<RoofVertexRecord *>(raw));
            uint32_t w[6];
            std::memcpy(w, raw, sizeof w);
            b.push_back(w[0]), b.push_back(w[1]), b.push_back(w[3]), b.push_back(w[5]); // flags, extra + pad, sizes
            for (const uint32_t head : {w[2], w[4]}) {                                  // each head: links, colour, nil
                const uint32_t *h = reinterpret_cast<const uint32_t *>(uintptr_t(head));
                b.push_back(h[0] == head), b.push_back(h[1] == head), b.push_back(h[2] == head);
                b.push_back(h[3] & 0xffff);
            }
            const IdPool pool = DrawPool(gen, kIdBase + gen() % kRecords);
            DrawRecords(gen, made, pool, gen() % 2 == 0);
            CaptureRecords(b, made);
            for (int i = 0; i < 3; ++i) made[i].~RoofVertexRecord();
        }
        svcfx::Same(ctx, blobs[0], blobs[1], "vertex record construct", seed);
    }
}

// 0x3d40e0: the destructor of a filled record (drawn through our containers); the deletes it makes are recorded in order
// (shape::DeleteRecorder keeps the blocks, so each node's nil byte and key can be read): the map's nodes and head, then
// the set's.
DIFF_TEST(RoofFaces_VertexRecordDestruct, 0x3d40e0)
{
    using namespace sgfacesrec;
    using Fn = void(__fastcall *)(void *, void *);
    auto orig = ctx.Original<Fn>(0x3d40e0);
    shape::CodePatch news(0x824632u, reinterpret_cast<const void *>(&ImageNew));
    for (uint32_t seed = 0; seed < 300; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 gen(seed * 2654435761u + 0x3d40e0u);
            RoofVertexRecord made[3]; // DrawRecords fills three; the first is destroyed by the tested function
            const IdPool pool = DrawPool(gen, kIdBase + gen() % kRecords);
            DrawRecords(gen, made, pool, gen() % 2 == 0);
            void *raw = &made[0];
            Blob &b = blobs[side];
            {
                shape::DeleteRecorder deletes;
                ctx.Mark(side ? "ours" : "original");
                deletes.Begin();
                if (side) made[0].~RoofVertexRecord();
                else orig(raw, nullptr);
                deletes.End();
                b.push_back(uint32_t(deletes.Count())), b.push_back(deletes.Overflowed());
                for (int i = 0; i < deletes.Count(); ++i) {
                    const auto &call = deletes.At(i);
                    const uint8_t *block = static_cast<const uint8_t *>(call.block);
                    b.push_back(call.size), b.push_back(block[0xd]);
                    uint32_t key;
                    std::memcpy(&key, block + 0x10, 4);
                    b.push_back(block[0xd] ? 0u : key);
                }
            }
            new (&made[0]) RoofVertexRecord; // an empty one again for the array's own destructor
        }
        svcfx::Same(ctx, blobs[0], blobs[1], "vertex record destruct", seed);
    }
}

// 0x3f1f00: a triangle, a set drawn from the pool (the own id in it now and then), the edge records drawn beforehand.
// Paths: some corner marked (bit 2) / none, and some corner with the own roof's slot bits / none.
DIFF_TEST(RoofFaces_RecheckEdges, 0x3f1f00)
{
    using namespace sgfacesrec;
    using Fn = void(__cdecl *)(uint32_t, int32_t, const float *, const float *, const float *, RoofEdgeRecord *,
                               const std::set<uint32_t> *, uint32_t);
    auto orig = ctx.Original<Fn>(0x3f1f00);
    auto ours = reinterpret_cast<Fn>(&nTSSG::RoofRecheckEdges);
    svcfx::AllocatorScope allocator;
    sgroof::Cells cells;
    HeapStandIns heap;
    uint32_t paths[4] = {};
    for (uint32_t seed = 0; seed < 6000; ++seed) {
        Blob blobs[2];
        uint32_t flagsOr = 0;
        for (int side = 0; side < 2; ++side) {
            std::mt19937 gen(seed * 2654435761u + 0x3f1f00u);
            const WorldCase w = DrawWorldCase(gen);
            const IdPool pool = DrawPool(gen, w.own);
            std::set<uint32_t> touching;
            for (int k = gen() % 4 == 0 ? 0 : 1; k < 5; ++k)
                if (gen() % 3) touching.insert(pool.ids[k]);
            float p[3][2];
            DrawTriangle(gen, p);
            RoofEdgeRecord edges[3];
            DrawEdges(gen, edges);
            const uint32_t side_ = SideWord(gen, DrawSide(gen));
            BeginFacesSide();
            ctx.Mark(side ? "ours" : "original");
            (side ? ours : orig)(w.own, w.level, p[0], p[1], p[2], edges, &touching, side_);
            Blob &b = blobs[side];
            b = svcfx::gEv;
            CaptureEdges(b, edges);
            b.push_back(uint32_t(touching.size()));
            for (const uint32_t id : touching) b.push_back(id);
            for (const auto &c : p) b.push_back(Bits(c[0])), b.push_back(Bits(c[1]));
            CaptureWorld(b);
            if (side == 0) flagsOr = edges[0].flags | edges[1].flags | edges[2].flags;
        }
        if (!svcfx::Same(ctx, blobs[0], blobs[1], "recheck edges", seed)) continue;
        ++paths[flagsOr & 4 ? 1 : 0];
        ++paths[flagsOr & 3 ? 3 : 2];
    }
    static const char *const kNames[4] = {"no corner marked", "a corner marked", "no own slot bits", "own slot bits"};
    for (int i = 0; i < 4; ++i)
        if (paths[i] < 40) ctx.Fail("recheck edges: path %s hit %u times (under 40)", kNames[i], paths[i]);
}

// 0x3f0380: drawn records (in half the cases every corner marked with ids on all three), a non-empty set from the pool,
// the edge records, a centroid (IsRoofEdgeCovered's point: rewritten by its slot 32 now and then). Paths (the original's):
// every corner marked or not, a neighbour dropped or none, the answer.
DIFF_TEST(RoofFaces_TriangleSharedEdges, 0x3f0380)
{
    using namespace sgfacesrec;
    using Fn = uint32_t(__cdecl *)(uint32_t, std::set<uint32_t> *, RoofVertexRecord *, RoofEdgeRecord *, uint32_t,
                                   const float *, int32_t);
    auto orig = ctx.Original<Fn>(0x3f0380);
    auto ours = reinterpret_cast<Fn>(&nTSSG::RoofTriangleSharedEdges);
    svcfx::AllocatorScope allocator;
    sgroof::Cells cells;
    HeapStandIns heap;
    uint32_t paths[8] = {};
    for (uint32_t seed = 0; seed < 12000; ++seed) {
        Blob blobs[2];
        uint32_t marked3 = 0, dropped = 0, result = 0;
        for (int side = 0; side < 2; ++side) {
            std::mt19937 gen(seed * 2654435761u + 0x3f0380u);
            const WorldCase w = DrawWorldCase(gen);
            const IdPool pool = DrawPool(gen, w.own);
            RoofVertexRecord records[3];
            DrawRecords(gen, records, pool, gen() % 2 == 0);
            std::set<uint32_t> touching;
            for (int k = gen() % 6 == 0 ? 0 : 1; k < 5; ++k)
                if (gen() % 4) touching.insert(pool.ids[k]);
            if (touching.empty()) touching.insert(pool.ids[1 + gen() % 4]); // an empty set reads its head (never from 0x3f14f0)
            RoofEdgeRecord edges[3];
            DrawEdges(gen, edges);
            const uint32_t side_ = SideWord(gen, DrawSide(gen));
            float centroid[3] = {DrawCoord(gen), DrawCoord(gen), Fl(0x5e5e5e5eu)};
            if (gen() % 3 == 0) std::memcpy(&centroid[0], gRecords[(w.own - kIdBase) % kRecords] + 8 + 4 * (gen() % 2), 4);
            const size_t before = touching.size();
            const bool allMarked = (records[0].flags & records[1].flags & records[2].flags & 4) != 0;
            BeginFacesSide();
            gPoint = centroid;
            ctx.Mark(side ? "ours" : "original");
            const uint32_t r = (side ? ours : orig)(w.own, &touching, records, edges, side_, centroid, w.level) & 0xff;
            gPoint = nullptr;
            Blob &b = blobs[side];
            b = svcfx::gEv;
            b.push_back(0xdddd), b.push_back(r);
            CaptureRecords(b, records);
            CaptureEdges(b, edges);
            b.push_back(uint32_t(touching.size()));
            for (const uint32_t id : touching) b.push_back(id);
            for (float f : centroid) b.push_back(Bits(f));
            CaptureWorld(b);
            if (side == 0) marked3 = allMarked, dropped = touching.size() != before, result = r != 0;
        }
        if (!svcfx::Same(ctx, blobs[0], blobs[1], "triangle shared edges", seed)) continue;
        ++paths[marked3 * 4 + dropped * 2 + result];
    }
    static const char *const kNames[8] = {"some unmarked, none dropped, false", "some unmarked, none dropped, true",
                                          "some unmarked, dropped, false",      "some unmarked, dropped, true",
                                          "all marked, none dropped, false",    "all marked, none dropped, true",
                                          "all marked, dropped, false",         "all marked, dropped, true"};
    // With a corner unmarked, or nothing dropped (no neighbour on all three corners), nothing sets the answer.
    for (int i = 0; i < 8; ++i) {
        if (i == 1 || i == 3 || i == 5) continue;
        if (paths[i] < 40) ctx.Fail("triangle shared edges: path %s hit %u times (under 40)", kNames[i], paths[i]);
    }
    if (paths[1] || paths[3] || paths[5])
        ctx.Fail("triangle shared edges: true with a corner unmarked or none dropped (%u, %u, %u)", paths[1], paths[3],
                 paths[5]);
}

// 0x3f14f0: a triangle (block corners, drawn points, two corners the same now and then), the edge records drawn
// beforehand, the side; the caller's first corner rewritten by the id list slot now and then. Paths (the original's): left
// out, kept with a corner marked, kept with none.
DIFF_TEST(RoofFaces_TriangleOpen, 0x3f14f0)
{
    using namespace sgfacesrec;
    using Fn = uint32_t(__cdecl *)(uint32_t, int32_t, const float *, const float *, const float *, RoofEdgeRecord *,
                                   uint32_t);
    auto orig = ctx.Original<Fn>(0x3f14f0);
    auto ours = reinterpret_cast<Fn>(&nTSSG::RoofTriangleOpen);
    svcfx::AllocatorScope allocator;
    sgroof::Cells cells;
    HeapStandIns heap;
    uint32_t paths[3] = {};
    for (uint32_t seed = 0; seed < 12000; ++seed) {
        Blob blobs[2];
        uint32_t path = 0;
        for (int side = 0; side < 2; ++side) {
            std::mt19937 gen(seed * 2654435761u + 0x3f14f0u);
            const WorldCase w = DrawWorldCase(gen);
            float p[3][2];
            DrawTriangle(gen, p);
            RoofEdgeRecord edges[3];
            DrawEdges(gen, edges);
            const uint32_t side_ = SideWord(gen, DrawSide(gen));
            BeginFacesSide();
            gPoint = p[0];
            ctx.Mark(side ? "ours" : "original");
            const uint32_t r = (side ? ours : orig)(w.own, w.level, p[0], p[1], p[2], edges, side_) & 0xff;
            gPoint = nullptr;
            Blob &b = blobs[side];
            b = svcfx::gEv;
            b.push_back(0xdddd), b.push_back(r);
            CaptureEdges(b, edges);
            for (const auto &c : p) b.push_back(Bits(c[0])), b.push_back(Bits(c[1]));
            CaptureWorld(b);
            if (side == 0) path = !r ? 0 : ((edges[0].flags | edges[1].flags | edges[2].flags) & 4) ? 1 : 2;
        }
        if (!svcfx::Same(ctx, blobs[0], blobs[1], "triangle open", seed)) continue;
        ++paths[path];
    }
    static const char *const kNames[3] = {"left out", "kept, a corner marked", "kept, none marked"};
    for (int i = 0; i < 3; ++i)
        if (paths[i] < 40) ctx.Fail("triangle open: path %s hit %u times (under 40)", kNames[i], paths[i]);
}

// 0x400fb0: greenhouse preview material name for every kind (0x17..0x19, boundaries, and random ints).
DIFF_TEST(RoofFaces_GreenhousePreviewMaterialName, 0x400fb0)
{
    using Fn = const char *(__cdecl *)(int32_t);
    const Fn orig = ctx.Original<Fn>(0x400fb0);
    static const int32_t kFixed[] = {0, 1, -1, 0x16, 0x17, 0x18, 0x19, 0x1a, 0x7fffffff, int32_t(0x80000000u)};
    std::mt19937 gen(0x400fb0u);
    for (int32_t i = 0; i < 200; ++i) {
        const int32_t kind = i < int32_t(std::size(kFixed)) ? kFixed[i] : int32_t(gen());
        ++ctx.cases;
        const char *const a = orig(kind);
        const char *const b = nTSSG::GreenhousePreviewMaterialName(kind);
        if (!a || !b || std::strcmp(a, b) != 0) {
            ctx.Fail("kind %d: orig='%s' ours='%s'", kind, a ? a : "<null>", b ? b : "<null>");
            return;
        }
    }
}
