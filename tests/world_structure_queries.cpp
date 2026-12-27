// Differential tests for the structure queries of nTSWorld's helper module (lane 261126j,
// src/world/WorldStructureQueries.cpp, 0x7e0980-0x7e1d30) and the world DB getter WorldUtils::GetWorldDB 0x212e61
// (src/world/WorldService.cpp). Both sides run against the fakes below: the world DB (its own table: slots 36, 39, 51,
// 62, 71, 73 with their real arities), the partitions (slots 44, 50, 59, 65, one argument each), the roofs (slot 41, one
// argument). The verified callees that call further originals or the catalog are stood in on both sides: AnyStructureAt
// 0x7e5330 and the catalog helpers 0x7ef660 / 0x7ef760. Each side's own inner functions run (the original's call the
// image's, ours call ours), so the outer tests cover the inner ones too.
//
// Every fake call is logged with its arguments and the words its pointer argument points at; a log word inside the
// thread's stack (a pointer to a caller's local) is cleared, since the two sides' locals sit at different addresses.
// Predicate answers carry junk above al (the callers read al only); ids are full words.
#include "difftest.h"
#include "code_patch.h"
#include "worldfx.h"

#include "rz/StaticGetters.h"
#include "world/WorldCatalog.h"
#include "world/WorldIterators.h"
#include "world/WorldHeights.h"
#include "world/WorldService.h"
#include "world/WorldStructureQueries.h"
#include "world/ObjectPlacementChecks.h"
#include "world/SnapState.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldTileMath.h"

#include <windows.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <random>
#include <string>
#include <vector>

using nTSWorld::WorldTile;
using worldfx::Fake;
using worldfx::gLog;
using worldfx::gWorldDb;

namespace {

uint32_t P(const void *p) { return uint32_t(reinterpret_cast<uintptr_t>(p)); }
uint32_t Bits(float f)
{
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}

ULONG_PTR gStackLow, gStackHigh;
void StackRange() { GetCurrentThreadStackLimits(&gStackLow, &gStackHigh); }

struct Result {
    uint32_t ret = 0;
    uint32_t cell = 0;
    std::vector<uint32_t> log;
};

template <class F> Result Go(F &&f)
{
    Result o;
    gLog.clear();
    f(o);
    o.log = gLog;
    for (auto &v : o.log)
        if (v >= gStackLow && v < gStackHigh) v = 0;
    return o;
}

bool Same(const Result &a, const Result &b) { return a.ret == b.ret && a.cell == b.cell && a.log == b.log; }

std::string Describe(const Result &a, const Result &b)
{
    char buf[400];
    if (a.ret != b.ret || a.cell != b.cell) {
        std::snprintf(buf, sizeof(buf), "result %08x cell %08x vs %08x cell %08x", a.ret, a.cell, b.ret, b.cell);
        return buf;
    }
    size_t i = 0;
    while (i < a.log.size() && i < b.log.size() && a.log[i] == b.log[i]) ++i;
    int n = std::snprintf(buf, sizeof(buf), "log sizes %u / %u, first difference at %u:", unsigned(a.log.size()),
                          unsigned(b.log.size()), unsigned(i));
    const size_t from = i > 3 ? i - 3 : 0;
    for (size_t k = from; k < i + 6 && k < a.log.size() && n < 180; ++k)
        n += std::snprintf(buf + n, sizeof(buf) - n, " %x", a.log[k]);
    n += std::snprintf(buf + n, sizeof(buf) - n, " | ");
    for (size_t k = from; k < i + 6 && k < b.log.size() && n < 380; ++k)
        n += std::snprintf(buf + n, sizeof(buf) - n, " %x", b.log[k]);
    return buf;
}

#define EXPECT_SAME(a, b, fmt, ...)                                                                                    \
    do {                                                                                                               \
        ++ctx.cases;                                                                                                   \
        if (!Same(a, b)) ctx.Fail(fmt ": %s", __VA_ARGS__, Describe(a, b).c_str());                                    \
    } while (0)

// ---- answers: a hash of the case seed, the asker and what it was asked about ----
uint32_t gSeed;
uint32_t gPercent = 50; // how often a predicate holds, varied by case

uint32_t Mix(uint32_t h, uint32_t v)
{
    h ^= v + 0x9e3779b9u + (h << 6) + (h >> 2);
    h *= 0x85ebca6bu;
    return h ^ (h >> 13);
}
uint32_t Hash(uint32_t asker, std::initializer_list<uint32_t> words)
{
    uint32_t h = Mix(gSeed, asker);
    for (uint32_t w : words) h = Mix(h, w);
    return h;
}
bool Holds(uint32_t h) { return (h >> 9) % 100 < gPercent; }
// A bool in al with junk above it.
uint32_t Answer(uint32_t h) { return (h & 0xffff0000u) | (Holds(h) ? 1u : 0u) | ((h & 0x7f) << 9); }
void LogWords(std::initializer_list<uint32_t> words)
{
    for (uint32_t w : words) gLog.push_back(w);
}

// ---- stand-ins for the verified callees (logged as #700, then the RVA's low 16 bits) ----
uint32_t __cdecl StandAnyStructureAt(const uint32_t *q, uint32_t arg)
{
    LogWords({700, 0x5330, q[0], q[1], q[2], q[3] & 0xff, arg});
    return Answer(Hash(0x5330, {q[0], q[1], q[2], q[3] & 0xff, arg}));
}
uint32_t __cdecl StandFlag94(const uint32_t *id)
{
    LogWords({700, 0xf660, *id});
    return Answer(Hash(0xf660, {*id}));
}
uint32_t __cdecl StandKind1Or3(const uint32_t *id)
{
    LogWords({700, 0xf760, *id});
    return Answer(Hash(0xf760, {*id}));
}

struct Stands {
    shape::StandIn anyStructure{0x7e5330u, &worldheights::AnyStructureAt, &StandAnyStructureAt};
    shape::StandIn flag94{0x7ef660u, &worldcatalog::DividesRoomKind1, &StandFlag94};
    shape::StandIn kind13{0x7ef760u, &worldcatalog::IsKind1Or3, &StandKind1Or3};
};

// ---- the fakes ----
Fake gPartitions, gRoofs;

// The heights of the four corners of the case's tile (x, y), (x, y + 1), (x + 1, y + 1), (x + 1, y); other corners hash.
int32_t gTileX, gTileY;
float gCorner[4];
const float kHeights[] = {0.0f, -0.0f, 1.0f, 0.5f, std::numeric_limits<float>::quiet_NaN()};

float Elevation(Fake *, const uint32_t *args)
{
    const int32_t *t = reinterpret_cast<const int32_t *>(args[0]);
    LogWords({uint32_t(t[0]), uint32_t(t[1]), uint32_t(t[2])});
    const int32_t dx = t[0] - gTileX, dy = t[1] - gTileY;
    if (dx == 0 && dy == 0) return gCorner[0];
    if (dx == 0 && dy == 1) return gCorner[1];
    if (dx == 1 && dy == 1) return gCorner[2];
    if (dx == 1 && dy == 0) return gCorner[3];
    return kHeights[Hash(62, {uint32_t(t[0]), uint32_t(t[1]), uint32_t(t[2])}) % 5];
}
// A tile argument: x, y, level logged; an answer by slot.
template <unsigned Slot> uint32_t TileAnswer(Fake *, const uint32_t *args)
{
    const uint32_t *t = reinterpret_cast<const uint32_t *>(args[0]);
    LogWords({t[0], t[1], t[2]});
    return Answer(Hash(Slot, {t[0], t[1], t[2]}));
}
uint32_t FloorAnswer(Fake *, const uint32_t *args)
{
    // The mask and the bool are byte arguments: the original pushes the mask's dword from a byte local, so its upper
    // bytes are stack junk (narrowing: the generic log's words for them keep the low byte only).
    if (worldfx::gLogging) {
        gLog[gLog.size() - 2] &= 0xff;
        gLog[gLog.size() - 1] &= 0xff;
    }
    const uint32_t *t = reinterpret_cast<const uint32_t *>(args[0]);
    LogWords({t[0], t[1], t[2]});
    return Answer(Hash(51, {t[0], t[1], t[2], args[1] & 0xff, args[2] & 0xff}));
}
// Partition slots: a segment (6 words) or a vertex (3 words).
template <unsigned Slot, unsigned Words> uint32_t PartitionAnswer(Fake *, const uint32_t *args)
{
    const uint32_t *p = reinterpret_cast<const uint32_t *>(args[0]);
    uint32_t h = Mix(gSeed, Slot);
    for (unsigned i = 0; i < Words; ++i) {
        gLog.push_back(p[i]);
        h = Mix(h, p[i]);
    }
    if (Slot == 50 || Slot == 65) return (h % 7 == 0) ? 0u : h; // an id
    return Answer(h);
}

void Setup(worldfx::Scope &scope)
{
    StackRange();
    gWorldDb.Reset(1);
    gPartitions.Reset(2);
    gRoofs.Reset(3);
    // receiver: nTSWorld::cIWorldDB (0 / 0 / 3 / 1 / 1 / 1 arguments)
    gWorldDb.Set(36, 0, P(&gRoofs));
    gWorldDb.Set(39, 0, P(&gPartitions));
    gWorldDb.Set(51, 3, 0, &FloorAnswer);
    gWorldDb.SetFloatFn(62, 1, &Elevation);
    gWorldDb.Set(71, 1, 0, &TileAnswer<71>);
    gWorldDb.Set(73, 1, 0, &TileAnswer<73>);
    // receiver: ifaces::cIPartitionManager (one argument each, ret 4)
    gPartitions.Set(44, 1, 0, &PartitionAnswer<44, 6>);
    gPartitions.Set(50, 1, 0, &PartitionAnswer<50, 6>);
    gPartitions.Set(59, 1, 0, &PartitionAnswer<59, 3>);
    gPartitions.Set(65, 1, 0, &PartitionAnswer<65, 3>);
    // receiver: ifaces::cIWorldRoof (slot 41, one argument, ret 4)
    gRoofs.Set(41, 1, 0, &TileAnswer<41>);
    scope.Set(worldfx::kWorldDbCell, &gWorldDb);
}

// A tile: small coordinates (negative too), levels 0..4, a random quadrant byte and pad.
WorldTile RandomTile(std::mt19937 &r)
{
    WorldTile t;
    t.x = int32_t(r() % 40) - 4;
    t.y = int32_t(r() % 40) - 4;
    const uint32_t pick = r() % 8;
    t.level = pick < 3 ? 0 : pick < 5 ? 1 : int32_t(r() % 5);
    t.segments = int8_t(r() % 3 == 0 ? 0xf : r());
    t.pad[0] = t.pad[1] = t.pad[2] = uint8_t(r());
    return t;
}

void RandomCase(std::mt19937 &r, const WorldTile &t)
{
    gSeed = r();
    static const uint32_t kPercents[] = {0, 10, 35, 60, 90, 100};
    gPercent = kPercents[r() % 6];
    gTileX = t.x;
    gTileY = t.y;
    // Corners: all equal (the boundary), one differing, or one NaN.
    const float base = kHeights[r() % 4];
    for (float &c : gCorner) c = base;
    const uint32_t mode = r() % 4;
    if (mode == 1) gCorner[r() % 4] = kHeights[r() % 4];
    if (mode == 2) gCorner[r() % 4] = kHeights[4];
    if (mode == 3) gCorner[r() % 4] = base + 1.0f;
}

} // namespace

DIFF_TEST(WorldStructure_IsTileFlat, 0x7e18d0)
{
    worldfx::Scope scope;
    Setup(scope);
    auto orig = ctx.Original<bool(__cdecl *)(const WorldTile *)>(0x7e18d0);
    std::mt19937 r(0x7e18d0);
    for (int i = 0; i < 4000; ++i) {
        const WorldTile t = RandomTile(r);
        RandomCase(r, t);
        const Result a = Go([&](Result &o) { o.ret = orig(&t); });
        const Result b = Go([&](Result &o) { o.ret = worldstructure::IsTileFlat(&t); });
        EXPECT_SAME(a, b, "case %d (%d, %d, %d)", i, t.x, t.y, t.level);
    }
}

DIFF_TEST(WorldStructure_BlockingPartitionAt, 0x7e0c50)
{
    worldfx::Scope scope;
    Setup(scope);
    Stands stands;
    auto orig = ctx.Original<bool(__cdecl *)(const WorldTile *)>(0x7e0c50);
    std::mt19937 r(0x7e0c50);
    for (int i = 0; i < 20000; ++i) {
        WorldTile t = RandomTile(r);
        if (i < 256) t.segments = int8_t(i); // every quadrant byte
        RandomCase(r, t);
        const Result a = Go([&](Result &o) { o.ret = orig(&t); });
        const Result b = Go([&](Result &o) { o.ret = worldstructure::BlockingPartitionAt(&t); });
        EXPECT_SAME(a, b, "case %d (%d, %d, %d mask %02x)", i, t.x, t.y, t.level, uint8_t(t.segments));
    }
}

DIFF_TEST(WorldStructure_StructureOrRoofAt, 0x7e0980)
{
    worldfx::Scope scope;
    Setup(scope);
    Stands stands;
    auto orig = ctx.Original<bool(__cdecl *)(const WorldTile *, uint32_t)>(0x7e0980);
    std::mt19937 r(0x7e0980);
    for (int i = 0; i < 20000; ++i) {
        const WorldTile t = RandomTile(r);
        RandomCase(r, t);
        const uint32_t arg = r() % 2 ? r() : r() % 4;
        const Result a = Go([&](Result &o) { o.ret = orig(&t, arg); });
        // The object is opaque here (AnyStructureAt is stood in): any word will do.
        void *const object = reinterpret_cast<void *>(uintptr_t(arg));
        const Result b = Go([&](Result &o) { o.ret = worldstructure::StructureOrRoofAt(&t, reinterpret_cast<ifaces::cTSObject *>(object)); });
        EXPECT_SAME(a, b, "case %d (%d, %d, %d mask %02x arg %08x)", i, t.x, t.y, t.level, uint8_t(t.segments), arg);
    }
}

namespace {

// The framework's service (cell 0x10c9378) for the acquire path: slot 5 (3 arguments) writes its answer through the
// out pointer; the answered world DB's slot 2 (Release) logs the cell as it is then.
constexpr uint32_t kServiceCell = 0x10c9378;
Fake gService, gAnswerDb;
void *gServiceAnswer;
uint32_t ServiceQuery(Fake *, const uint32_t *args)
{
    *reinterpret_cast<void **>(args[2]) = gServiceAnswer;
    return 0x55;
}
uint32_t AnswerRelease(Fake *, const uint32_t *)
{
    gLog.push_back(P(*GameAddress<void *>(worldfx::kWorldDbCell)));
    return 0x22;
}

} // namespace

DIFF_TEST(WorldStructure_StructureNear, 0x7e1a00)
{
    worldfx::Scope scope;
    Setup(scope);
    scope.Set(kServiceCell, nullptr);
    Stands stands;
    auto orig = ctx.Original<bool(__cdecl *)(const WorldTile *, uint32_t)>(0x7e1a00);
    std::mt19937 r(0x7e1a00);
    for (int i = 0; i < 40000; ++i) {
        const WorldTile t = RandomTile(r);
        RandomCase(r, t);
        const uint32_t arg = r() % 2 ? r() : r() % 4;
        // Now and then no world DB: the cell null and no service (nothing asked) or a service answering null.
        const uint32_t noDb = r() % 32;
        gService.Reset(4);
        gService.Set(5, 3, 0, &ServiceQuery);
        gServiceAnswer = nullptr;
        *GameAddress<void *>(kServiceCell) = noDb == 1 ? &gService : nullptr;
        const auto run = [&](Result &o, bool ours) {
            *GameAddress<void *>(worldfx::kWorldDbCell) = noDb < 2 ? nullptr : &gWorldDb;
            o.ret = ours ? worldstructure::StructureNear(&t, reinterpret_cast<ifaces::cTSObject *>(uintptr_t(arg))) : orig(&t, arg);
            o.cell = P(*GameAddress<void *>(worldfx::kWorldDbCell));
        };
        const Result a = Go([&](Result &o) { run(o, false); });
        const Result b = Go([&](Result &o) { run(o, true); });
        EXPECT_SAME(a, b, "case %d (%d, %d, %d arg %08x, no db %u)", i, t.x, t.y, t.level, arg, noDb);
    }
    *GameAddress<void *>(worldfx::kWorldDbCell) = &gWorldDb;
}

// ---- RoomBehindWall (0x7f2340): the partitions' slot 50 answers the wall id (often 3) and slot 80 a room ----
uint32_t WallIdAnswer(Fake *, const uint32_t *args)
{
    const uint32_t *p = reinterpret_cast<const uint32_t *>(args[0]);
    uint32_t h = Mix(gSeed, 50);
    for (unsigned i = 0; i < 6; ++i) {
        gLog.push_back(p[i]);
        h = Mix(h, p[i]);
    }
    const uint32_t pick = h % 5;
    return pick < 2 ? 3u : pick == 2 ? 0u : pick == 3 ? 1u : h;
}
uint32_t RoomAnswer(Fake *, const uint32_t *args)
{
    const uint32_t *p = reinterpret_cast<const uint32_t *>(args[0]);
    uint32_t h = Mix(gSeed, 80);
    for (unsigned i = 0; i < 3; ++i) {
        gLog.push_back(p[i]);
        h = Mix(h, p[i]);
    }
    h = Mix(h, args[1]);
    // The exact flag is a byte argument pushed from a zero: log its low byte.
    gLog.push_back(args[2] & 0xff);
    return (h % 3 == 0) ? (h & 0xffff0000u) : h; // a room in ax, junk above; 0 in ax a third of the time
}

DIFF_TEST(WorldStructure_RoomBehindWall, 0x7f2340)
{
    worldfx::Scope scope;
    Setup(scope);
    gPartitions.Set(50, 1, 0, &WallIdAnswer);
    gPartitions.Set(80, 3, 0, &RoomAnswer);
    auto orig = ctx.Original<uint16_t(__cdecl *)(const float *, int32_t)>(0x7f2340);
    std::mt19937 r(0x7f2340);
    for (int i = 0; i < 3000; ++i) {
        gSeed = r();
        float segment[6];
        const float x = float(int32_t(r() % 40) - 4) + float(r() % 100) / 100.0f;
        const float y = float(int32_t(r() % 40) - 4) + float(r() % 100) / 100.0f;
        const uint32_t level = r() % 4;
        const uint32_t pick = r() % 4;
        const float dx = pick == 0 ? 1.0f : pick == 1 ? -1.0f : 0.0f, dy = pick == 2 ? 1.0f : pick == 3 ? -1.0f : 0.0f;
        segment[0] = x, segment[1] = y, segment[3] = x + dx, segment[4] = y + dy;
        std::memcpy(&segment[2], &level, 4);
        std::memcpy(&segment[5], &level, 4);
        const int32_t kind = int32_t(r() % 4);
        Result a = Go([&](Result &o) { o.ret = orig(segment, kind) & 0xffff; });
        Result b = Go([&](Result &o) { o.ret = worldstructure::RoomBehindWall(segment, kind) & 0xffff; });
        EXPECT_SAME(a, b, "case %d (%g, %g, %u) kind %d", i, x, y, level, kind);
    }
}

// ---- WallSideObject (0x7e37b0): the object of kind 8, else of kind 9, both asked of the (stood-in) 0x7e3b30 ----
uint32_t __cdecl StandObjectOfKind(const float *segment, int32_t kind)
{
    uint32_t h = Mix(gSeed, 0x3b30);
    uint32_t words[6];
    std::memcpy(words, segment, sizeof words);
    for (unsigned i = 0; i < 6; ++i) {
        gLog.push_back(words[i]);
        h = Mix(h, words[i]);
    }
    gLog.push_back(uint32_t(kind));
    h = Mix(h, uint32_t(kind));
    return (h % 3 == 0) ? 0u : h | 1u; // an object pointer or null
}

DIFF_TEST(WorldStructure_WallSideObject, 0x7e37b0)
{
    shape::StandIn objectOfKind{0x7e3b30u, &worldstructure::ObjectOfKindAtSegment, &StandObjectOfKind};
    StackRange();
    auto orig = ctx.Original<void *(__cdecl *)(const float *)>(0x7e37b0);
    std::mt19937 r(0x7e37b0);
    for (int i = 0; i < 1000; ++i) {
        gSeed = r();
        float segment[6];
        for (float &f : segment) f = float(int32_t(r() % 200) - 50) / 4.0f;
        const Result a = Go([&](Result &o) { o.ret = P(orig(segment)); });
        const Result b = Go([&](Result &o) { o.ret = P(worldstructure::WallSideObject(segment)); });
        EXPECT_SAME(a, b, "case %d", i);
    }
}

namespace {

// ---- IsWallSideKind (0x7e2770) and ObjectOfKindAtSegment (0x7e3b30) ----
// The world DB answers (slots 65, 67, 71) by hash of the tile and the call's arguments, so the first and second quadrant
// of a segment hold different objects, now and then the same. The object table (the app's slot 26; its slot 29) maps an
// id to one of six object fakes, or to none. Each object fake has a kind (slot 98), counts (slots 1, 2) and an answer to
// the multi-tile interface (slot 0): a tracker fake of its own (slot 6 answers the host's word, one of three), or none; now
// and then the answer's bool is false while the out pointer was written (the original reads the bool for the second
// quadrant's objects and the pointer for the first's). Every call is logged by the fakes, so the order of the counting and
// of the releases is compared as well as the result. Narrowing: the original hands the world DB a 16-byte record whose
// fourth word is stack junk; ours has segments 0 (the slots read the tile's three ints: the fakes log those).
constexpr uint32_t kTrackerIid = 0x5a6216f6;
constexpr unsigned kObjects = 6;
Fake gApp, gTable, gObject[kObjects], gTracker[kObjects];
bool gHasTracker[kObjects], gLies[kObjects];
int32_t gObjectKind[kObjects];
uint32_t gHost[kObjects];
uint32_t gHits;

unsigned ObjectOf(const Fake *f) { return f->id - 600; }

uint32_t CountObjectsAnswer(Fake *, const uint32_t *args)
{
    const uint32_t *t = reinterpret_cast<const uint32_t *>(args[0]);
    LogWords({t[0], t[1], t[2]});
    const uint32_t h = Hash(65, {t[0], t[1], t[2]});
    return h % 9 == 0 ? uint32_t(-1) : h % 4; // a negative count too
}
uint32_t GetObjectAtAnswer(Fake *, const uint32_t *args)
{
    const uint32_t *t = reinterpret_cast<const uint32_t *>(args[1]);
    LogWords({t[0], t[1], t[2]});
    return Hash(67, {args[0], t[0], t[1], t[2], args[2]}) % 40 - (args[0] == 99 ? 1 : 0); // ids; the flag is logged
}
uint32_t InsideAnswer(Fake *, const uint32_t *args)
{
    const uint32_t *t = reinterpret_cast<const uint32_t *>(args[0]);
    LogWords({t[0], t[1], t[2]});
    return Answer(Hash(71, {t[0], t[1], t[2]}));
}
uint32_t FindObjectAnswer(Fake *, const uint32_t *args)
{
    const uint32_t h = Hash(29, {args[0]});
    return h % 5 == 0 ? 0u : P(&gObject[h % kObjects]);
}
uint32_t QueryInterfaceAnswer(Fake *self, const uint32_t *args)
{
    const unsigned i = ObjectOf(self);
    if (args[0] != kTrackerIid) return 0;
    if (gHasTracker[i]) *reinterpret_cast<uint32_t *>(args[1]) = P(&gTracker[i]);
    if (gLies[i]) return 0x5a5a5a00u; // al false, the pointer written
    return gHasTracker[i] ? (0xa5a5a500u | 1u) : (0xa5a5a500u); // al only
}
uint32_t KindAnswer(Fake *self, const uint32_t *) { return uint32_t(gObjectKind[ObjectOf(self)]); }
uint32_t HostAnswer(Fake *self, const uint32_t *) { return gHost[self->id - 620]; }

void SetUpObjects(worldfx::Scope &scope)
{
    StackRange();
    gApp.Reset(500);
    gTable.Reset(501);
    gWorldDb.Reset(1);
    gApp.Set(26, 0, P(&gTable)); // receiver: ifaces::cITSGlobals
    gTable.Set(29, 1, 0, &FindObjectAnswer);
    // receiver: nTSWorld::cIWorldDB (1 / 3 / 1 arguments)
    gWorldDb.Set(65, 1, 0, &CountObjectsAnswer);
    gWorldDb.Set(67, 3, 0, &GetObjectAtAnswer);
    gWorldDb.Set(71, 1, 0, &InsideAnswer);
    for (unsigned i = 0; i < kObjects; ++i) {
        gObject[i].Reset(600 + i);
        gTracker[i].Reset(620 + i);
        gObject[i].Set(0, 2, 0, &QueryInterfaceAnswer);
        gObject[i].Set(1, 0, 1);
        gObject[i].Set(2, 0, 1);
        gObject[i].Set(98, 0, 0, &KindAnswer);
        gTracker[i].Set(2, 0, 1);
        gTracker[i].Set(6, 0, 0, &HostAnswer);
    }
    scope.Set(worldfx::kAppCell, &gApp);
    scope.Set(worldfx::kWorldDbCell, &gWorldDb);
}

} // namespace

DIFF_TEST(WorldStructure_IsWallSideKind, 0x7e2770)
{
    auto orig = ctx.Original<uint8_t(__cdecl *)(int32_t)>(0x7e2770);
    for (int32_t kind : {-1, 0, 1, 7, 8, 9, 10, 11, 0x13, 0x108, 0x10008, 0x10009, INT32_MIN, INT32_MAX, 24, 72}) {
        ++ctx.cases;
        if ((orig(kind) != 0) != worldstructure::IsWallSideKind(kind)) ctx.Fail("kind %d", kind);
    }
    for (int32_t kind = -40; kind < 40; ++kind) {
        ++ctx.cases;
        if ((orig(kind) != 0) != worldstructure::IsWallSideKind(kind)) ctx.Fail("kind %d", kind);
    }
}

DIFF_TEST(WorldStructure_ObjectOfKindAtSegment, 0x7e3b30)
{
    worldfx::Scope scope;
    SetUpObjects(scope);
    auto orig = ctx.Original<void *(__cdecl *)(const float *, int32_t)>(0x7e3b30);
    std::mt19937 r(0x7e3b30);
    static const int32_t kKinds[] = {8, 9, 8, 9, 7, 10, 0, -8, 0x10008};
    static const int32_t kObjectKinds[] = {8, 9, 8, 9, 2, 0x13, 7};
    static const uint32_t kPercents[] = {60, 90, 100, 100};
    gHits = 0;
    for (int i = 0; i < 8000; ++i) {
        gSeed = r();
        gPercent = kPercents[r() % 4];
        for (unsigned k = 0; k < kObjects; ++k) {
            gObjectKind[k] = kObjectKinds[r() % 7];
            gHasTracker[k] = r() % 5 != 0;
            gLies[k] = r() % 8 == 0;
            gHost[k] = 0x7000 + r() % 3;
        }
        float segment[6];
        const float x = float(int32_t(r() % 20) - 4), y = float(int32_t(r() % 20) - 4);
        const uint32_t level = r() % 4;
        const uint32_t pick = r() % 4;
        const float dx = pick == 0 ? 1.0f : pick == 1 ? -1.0f : 0.0f, dy = pick == 2 ? 1.0f : pick == 3 ? -1.0f : 0.0f;
        segment[0] = x, segment[1] = y, segment[3] = x + dx, segment[4] = y + dy;
        std::memcpy(&segment[2], &level, 4);
        std::memcpy(&segment[5], &level, 4);
        const int32_t kind = kKinds[r() % 9];
        const Result a = Go([&](Result &o) { o.ret = P(orig(segment, kind)); });
        const Result b = Go([&](Result &o) { o.ret = P(worldstructure::ObjectOfKindAtSegment(segment, kind)); });
        EXPECT_SAME(a, b, "case %d (%g, %g, %u) kind %d", i, x, y, level, kind);
        if (a.ret) ++gHits;
    }
    if (gHits < 100) ctx.Fail("only %u cases found an object: the fakes do not reach the match", gHits);
}

namespace {

// ---- ObjectOfKindAtSide (0x7e37e0) and FirstWallSideObjectAtSide (0x7defd0): the object world of the segment test, asked
// for a tile side {x, y, level, bit}: the tile and the tile across the side (no inside check: slot 71 is never asked).
// Narrowing, as ObjectOfKindAtSegment's: the original's tile records carry stack junk in the fourth word; ours has 0 (the
// slots read three ints, and the fakes log those). A side's bit outside 1, 2, 4, 8 stays on the tile, and is tested too.
worlditer::TileCoordBit RandomSide(std::mt19937 &r)
{
    static const uint32_t kBits[] = {1, 2, 4, 8, 1, 2, 4, 8, 0, 3, 0x10};
    return {int32_t(r() % 20) - 4, int32_t(r() % 20) - 4, int32_t(r() % 4), kBits[r() % 11]};
}

void RandomObjects(std::mt19937 &r)
{
    static const uint32_t kPercents[] = {60, 90, 100, 100};
    static const int32_t kObjectKinds[] = {8, 9, 8, 9, 2, 0x13, 7};
    gSeed = r();
    gPercent = kPercents[r() % 4];
    for (unsigned k = 0; k < kObjects; ++k) {
        gObjectKind[k] = kObjectKinds[r() % 7];
        gHasTracker[k] = r() % 5 != 0;
        gLies[k] = r() % 8 == 0;
        gHost[k] = 0x7000 + r() % 3;
    }
}

} // namespace

DIFF_TEST(WorldStructure_ObjectOfKindAtSide, 0x7e37e0)
{
    worldfx::Scope scope;
    SetUpObjects(scope);
    auto orig = ctx.Original<void *(__cdecl *)(const worlditer::TileCoordBit *, int32_t)>(0x7e37e0);
    std::mt19937 r(0x7e37e0);
    static const int32_t kKinds[] = {8, 9, 8, 9, 7, 10, 0, -8, 0x10008};
    gHits = 0;
    for (int i = 0; i < 8000; ++i) {
        RandomObjects(r);
        const worlditer::TileCoordBit side = RandomSide(r);
        const int32_t kind = kKinds[r() % 9];
        const Result a = Go([&](Result &o) { o.ret = P(orig(&side, kind)); });
        const Result b = Go([&](Result &o) { o.ret = P(worldstructure::ObjectOfKindAtSide(&side, kind)); });
        EXPECT_SAME(a, b, "case %d (%d, %d, %d, bit %u) kind %d", i, side.x, side.y, side.level, side.bit, kind);
        if (a.ret) ++gHits;
    }
    if (gHits < 100) ctx.Fail("only %u cases found an object: the fakes do not reach the match", gHits);
}

DIFF_TEST(WorldStructure_FirstWallSideObjectAtSide, 0x7defd0)
{
    worldfx::Scope scope;
    SetUpObjects(scope);
    auto orig = ctx.Original<void *(__cdecl *)(const worlditer::TileCoordBit *)>(0x7defd0);
    std::mt19937 r(0x7defd0);
    gHits = 0;
    for (int i = 0; i < 6000; ++i) {
        RandomObjects(r);
        const worlditer::TileCoordBit side = RandomSide(r);
        const Result a = Go([&](Result &o) { o.ret = P(orig(&side)); });
        const Result b = Go([&](Result &o) { o.ret = P(worldstructure::FirstWallSideObjectAtSide(&side)); });
        EXPECT_SAME(a, b, "case %d (%d, %d, %d, bit %u)", i, side.x, side.y, side.level, side.bit);
        if (a.ret) ++gHits;
    }
    if (gHits < 100) ctx.Fail("only %u cases found an object: the fakes do not reach the match", gHits);
}

// ---- RoomAtWallSide (0x7f2260): RoomBehindWall for a cell {x, y, level, bit}, the partitions as there ----
DIFF_TEST(WorldStructure_RoomAtWallSide, 0x7f2260)
{
    worldfx::Scope scope;
    Setup(scope);
    gPartitions.Set(50, 1, 0, &WallIdAnswer);
    gPartitions.Set(80, 3, 0, &RoomAnswer);
    auto orig = ctx.Original<uint16_t(__cdecl *)(const uint32_t *, int32_t)>(0x7f2260);
    std::mt19937 r(0x7f2260);
    static const uint32_t kBits[] = {1, 2, 4, 8};
    for (int i = 0; i < 4000; ++i) {
        gSeed = r();
        const uint32_t cell[5] = {r() % 40, r() % 40, r() % 4, kBits[r() % 4], 0};
        const int32_t kind = int32_t(r() % 4);
        Result a = Go([&](Result &o) { o.ret = orig(cell, kind) & 0xffff; });
        Result b = Go([&](Result &o) { o.ret = worldstructure::RoomAtWallSide(cell, kind) & 0xffff; });
        EXPECT_SAME(a, b, "case %d (%u, %u, %u, bit %u) kind %d", i, cell[0], cell[1], cell[2], cell[3], kind);
    }
}

// ---- AnyWallAtPostIs (0x7f1ee0): the post's vertex in the fence graph (kind 11), its edges' segments' wall ids ----
// GetWallPartitions 0x20de97 is stood in on both sides (answers gPartitions, logged). The partitions' slot 40 answers
// the graph (any kind, logged), the graph's slot 10 the post vertex or null; the vertex's slot 7 the first of a ring of
// 1..6 edges (slot 13 the next, slot 36 the destination vertex, whose slot 5 answers its position: x, y and a level
// word). Slot 50 logs the segment's six words and answers the asked id, a neighbour or 3 by hash.
Fake gFenceGraph, gPostVertex;
Fake gRingEdges[6], gRingEnds[6];
float gRingEndPositions[6][3];
uint32_t gAskedId;

void *__cdecl StandWallPartitions()
{
    gLog.push_back(0x20de97u);
    return &gPartitions;
}
uint32_t RingWallId(Fake *, const uint32_t *args)
{
    const uint32_t *p = reinterpret_cast<const uint32_t *>(args[0]);
    uint32_t h = Mix(gSeed, 50);
    for (unsigned i = 0; i < 6; ++i) {
        gLog.push_back(p[i]);
        h = Mix(h, p[i]);
    }
    const uint32_t pick = h % 6;
    return pick == 0 ? gAskedId : pick == 1 ? gAskedId + 1 : pick == 2 ? (gAskedId ^ 0x80000000u) : 3u;
}

DIFF_TEST(WorldStructure_AnyWallAtPostIs, 0x7f1ee0)
{
    worldfx::Scope scope;
    Setup(scope);
    shape::StandIn parts{0x20de97u, &GetWallPartitions, &StandWallPartitions};
    gFenceGraph.Reset(20);
    gPostVertex.Reset(21);
    gPartitions.Set(40, 1, P(&gFenceGraph));
    gPartitions.Set(50, 1, 0, &RingWallId);
    gPostVertex.Set(7, 0, P(&gRingEdges[0]));
    for (unsigned k = 0; k < 6; ++k) {
        gRingEdges[k].Reset(30 + k);
        gRingEnds[k].Reset(40 + k);
        gRingEdges[k].Set(36, 0, P(&gRingEnds[k]));
        gRingEnds[k].Set(5, 0, P(gRingEndPositions[k]));
    }
    auto orig = ctx.Original<uint32_t(__cdecl *)(const nTSWorld::LayerVertex *, uint32_t)>(0x7f1ee0);
    std::mt19937 r(0x7f1ee0);
    unsigned found = 0, missing = 0;
    for (int i = 0; i < 6000; ++i) {
        gSeed = r();
        gAskedId = r() % 3 == 0 ? r() % 8 : r();
        nTSWorld::LayerVertex post;
        post.x = float(int32_t(r() % 40) - 4);
        post.y = float(int32_t(r() % 40) - 4);
        post.level = int32_t(r() % 4);
        const bool none = r() % 8 == 0;
        gFenceGraph.Set(10, 1, none ? 0u : P(&gPostVertex));
        const unsigned ring = 1 + r() % 6;
        for (unsigned k = 0; k < ring; ++k) {
            gRingEdges[k].Set(13, 0, P(&gRingEdges[(k + 1) % ring]));
            gRingEndPositions[k][0] = post.x + float(int32_t(r() % 3) - 1);
            gRingEndPositions[k][1] = post.y + float(int32_t(r() % 3) - 1);
            const uint32_t level = r() % 5 == 0 ? r() : uint32_t(post.level);
            std::memcpy(&gRingEndPositions[k][2], &level, 4);
        }
        // The original returns a bool in al only (xor al,al at 0x7f1f84 / mov al,1 at 0x7f1f8e); eax above is junk.
        Result a = Go([&](Result &o) { o.ret = orig(&post, gAskedId) & 0xff; });
        Result b = Go([&](Result &o) { o.ret = worldstructure::AnyWallAtPostIs(&post, gAskedId) ? 1u : 0u; });
        EXPECT_SAME(a, b, "case %d (%g, %g, %d) id %08x ring %u none %d", i, post.x, post.y, post.level, gAskedId, ring,
                    int(none));
        found += a.ret != 0;
        missing += none;
    }
    // Both answers and the missing vertex must have been seen.
    if (found < 500 || found > 5000 || missing < 300) ctx.Fail("coverage: %u found, %u without a vertex", found, missing);
}

DIFF_TEST(WorldStructure_GetWorldDB, 0x212e61)
{
    worldfx::Scope scope;
    StackRange();
    scope.Set(kServiceCell, nullptr);
    scope.Set(worldfx::kWorldDbCell, nullptr);
    gWorldDb.Reset(1);
    gAnswerDb.Reset(5);
    gAnswerDb.Set(2, 0, 0, &AnswerRelease);
    gService.Reset(4);
    gService.Set(5, 3, 0, &ServiceQuery);
    auto orig = ctx.Original<void *(__cdecl *)()>(0x212e61);
    for (void *cached : {static_cast<void *>(nullptr), static_cast<void *>(&gWorldDb)})
        for (void *service : {static_cast<void *>(nullptr), static_cast<void *>(&gService)})
            for (void *answer : {static_cast<void *>(nullptr), static_cast<void *>(&gAnswerDb)}) {
                const auto run = [&](Result &o, bool ours) {
                    *GameAddress<void *>(kServiceCell) = service;
                    *GameAddress<void *>(worldfx::kWorldDbCell) = cached;
                    gServiceAnswer = answer;
                    o.ret = P(ours ? static_cast<void *>(worldsvc::GetWorldDB()) : orig());
                    o.cell = P(*GameAddress<void *>(worldfx::kWorldDbCell));
                };
                const Result a = Go([&](Result &o) { run(o, false); });
                const Result b = Go([&](Result &o) { run(o, true); });
                EXPECT_SAME(a, b, "cached %p service %p answer %p", cached, service, answer);
            }
}

// ===========================================================================================================================
// Lane 261214zj: the support, deck and wall-side queries of the band (0x7defe0, 0x7e0800, 0x7e09d0, 0x7e17a0, 0x7e2530,
// 0x7de320), on the fixtures above. The null world DB the five world-DB queries do not check (ORIGINAL-BUG in the source)
// would crash both sides, so every case has one. 0x7de320's unchecked GetObjectInfo answer likewise: its objects always
// answer an info.
// ===========================================================================================================================
namespace {

// A segment of six words {x0, y0, level0, x1, y1, level1} (levels as integer bits): unit steps along an axis, now and
// then a diagonal, a zero-length or a half-tile one; the levels 0..3 (and -1), now and then the two ends differ.
void RandomSegment(std::mt19937 &r, uint32_t (&words)[6])
{
    const float x = float(int32_t(r() % 20) - 4) + (r() % 6 == 0 ? 0.5f : 0.0f);
    const float y = float(int32_t(r() % 20) - 4) + (r() % 6 == 0 ? 0.5f : 0.0f);
    static const float kSteps[][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 0}, {0, 1}, {1, 1}, {0, 0}, {0.5f, 0}};
    const auto &step = kSteps[r() % 9];
    const int32_t level = int32_t(r() % 5) - 1;
    const int32_t level1 = r() % 8 == 0 ? int32_t(r() % 4) : level;
    const float x1 = x + step[0], y1 = y + step[1];
    std::memcpy(&words[0], &x, 4);
    std::memcpy(&words[1], &y, 4);
    words[2] = uint32_t(level);
    std::memcpy(&words[3], &x1, 4);
    std::memcpy(&words[4], &y1, 4);
    words[5] = uint32_t(level1);
}

// The wall below's id: the load-bearing ones (1, 3, 5-10, 15, 22, 23) and their neighbours, now and then a hash.
uint32_t BelowWallIdAnswer(Fake *, const uint32_t *args)
{
    static const uint32_t kIds[] = {1, 3, 5, 6, 7, 8, 9, 10, 15, 22, 23, 0, 2, 4, 11, 14, 16, 21, 24, 0x10001};
    const uint32_t *p = reinterpret_cast<const uint32_t *>(args[0]);
    uint32_t h = Mix(gSeed, 0x50);
    for (unsigned i = 0; i < 6; ++i) {
        gLog.push_back(p[i]);
        h = Mix(h, p[i]);
    }
    return h % 9 == 0 ? h : kIds[h % 20];
}

} // namespace

DIFF_TEST(WorldStructure_FirstWallSideObject, 0x7defe0)
{
    worldfx::Scope scope;
    SetUpObjects(scope);
    auto orig = ctx.Original<void *(__cdecl *)(const float *)>(0x7defe0);
    std::mt19937 r(0x7defe0);
    gHits = 0;
    for (int i = 0; i < 6000; ++i) {
        RandomObjects(r);
        uint32_t words[6];
        RandomSegment(r, words);
        const float *segment = reinterpret_cast<const float *>(words);
        const Result a = Go([&](Result &o) { o.ret = P(orig(segment)); });
        const Result b = Go([&](Result &o) { o.ret = P(worldstructure::FirstWallSideObject(segment)); });
        EXPECT_SAME(a, b, "case %d (%g, %g, %d)", i, segment[0], segment[1], int32_t(words[2]));
        if (a.ret) ++gHits;
    }
    if (gHits < 100) ctx.Fail("only %u cases found an object: the fakes do not reach the match", gHits);
}

DIFF_TEST(WorldStructure_IsKindInSupportRange, 0x7e17a0)
{
    auto orig = ctx.Original<uint32_t(__cdecl *)(int32_t)>(0x7e17a0);
    std::vector<int32_t> kinds = {INT32_MIN, INT32_MAX, -1, 0x10012, 0x1001d, 0x112, 0x7fffff16};
    for (int32_t k = -8; k < 0x40; ++k) kinds.push_back(k);
    for (int32_t kind : kinds) {
        ++ctx.cases;
        if (((orig(kind) & 0xff) != 0) != worldstructure::IsKindInSupportRange(kind)) ctx.Fail("kind %d", kind);
    }
}

DIFF_TEST(WorldStructure_AnyTileAtCornerHasDeckFoundation, 0x7e2530)
{
    worldfx::Scope scope;
    Setup(scope);
    // Slot 58: the deck foundation, -1 for none (the only value tested), else an id; 0 and -2 too.
    gWorldDb.Set(58, 1, 0, [](Fake *, const uint32_t *args) -> uint32_t {
        const uint32_t *t = reinterpret_cast<const uint32_t *>(args[0]);
        LogWords({t[0], t[1], t[2], t[3] & 0xff});
        const uint32_t h = Hash(58, {t[0], t[1], t[2], t[3] & 0xff});
        if (!Holds(h)) return 0xffffffffu;
        return h % 4 == 0 ? 0u : h % 4 == 1 ? 0xfffffffeu : h;
    });
    auto orig = ctx.Original<uint32_t(__cdecl *)(const int32_t *)>(0x7e2530);
    std::mt19937 r(0x7e2530);
    unsigned yes = 0;
    for (int i = 0; i < 6000; ++i) {
        const WorldTile t = RandomTile(r);
        RandomCase(r, t);
        const int32_t tile[4] = {t.x, t.y, t.level, int32_t(r())};
        const Result a = Go([&](Result &o) { o.ret = orig(tile) & 0xff; });
        const Result b = Go([&](Result &o) { o.ret = worldstructure::AnyTileAtCornerHasDeckFoundation(tile) ? 1u : 0u; });
        EXPECT_SAME(a, b, "case %d (%d, %d, %d)", i, tile[0], tile[1], tile[2]);
        yes += a.ret != 0;
    }
    if (yes < 500 || yes > 5500) ctx.Fail("coverage: %u of 6000 true", yes);
}

DIFF_TEST(WorldStructure_IsSegmentSupported, 0x7e09d0)
{
    worldfx::Scope scope;
    Setup(scope);
    Stands stands;
    gWorldDb.Set(50, 3, 0, &FloorAnswer); // HasFloor (the floor-answer fixture's hash)
    gPartitions.Set(50, 1, 0, &BelowWallIdAnswer);
    auto orig = ctx.Original<uint32_t(__cdecl *)(const float *)>(0x7e09d0);
    std::mt19937 r(0x7e09d0);
    static const uint32_t kPercents[] = {0, 10, 35, 60, 90, 100};
    unsigned yes = 0, noPartitions = 0;
    for (int i = 0; i < 20000; ++i) {
        gSeed = r();
        gPercent = kPercents[r() % 6];
        const bool none = r() % 10 == 0; // the partitions (checked) missing
        gWorldDb.Set(39, 0, none ? 0u : P(&gPartitions));
        uint32_t words[6];
        RandomSegment(r, words);
        const float *segment = reinterpret_cast<const float *>(words);
        const Result a = Go([&](Result &o) { o.ret = orig(segment) & 0xff; });
        const Result b = Go([&](Result &o) { o.ret = worldstructure::IsSegmentSupported(segment) ? 1u : 0u; });
        EXPECT_SAME(a, b, "case %d (%g, %g, %d) -> (%g, %g, %d) percent %u none %d", i, segment[0], segment[1],
                    int32_t(words[2]), segment[3], segment[4], int32_t(words[5]), gPercent, int(none));
        yes += a.ret != 0;
        noPartitions += none;
    }
    gWorldDb.Set(39, 0, P(&gPartitions));
    if (yes < 2000 || yes > 18000 || noPartitions < 1000) ctx.Fail("coverage: %u true, %u without partitions", yes, noPartitions);
}

namespace {

// ---- IsPositionSupported (0x7e0800): the curved pools (world DB slot 38) answer IsInPool (slot 15, two floats) ----
Fake gPools;

} // namespace

DIFF_TEST(WorldStructure_IsPositionSupported, 0x7e0800)
{
    worldfx::Scope scope;
    Setup(scope);
    scope.Set(kServiceCell, nullptr);
    Stands stands;
    gPools.Reset(6);
    gWorldDb.Set(38, 0, P(&gPools));
    gWorldDb.Set(52, 3, 0, &FloorAnswer); // HasFloorOrGround
    gWorldDb.Set(49, 2, 0, &TileAnswer<49>); // GetFloorVisibility (tile, null)
    gPools.Set(15, 2, 0, [](Fake *, const uint32_t *args) -> uint32_t { return Answer(Hash(15, {args[0], args[1]})); });
    auto orig = ctx.Original<uint32_t(__cdecl *)(const nTSWorld::WorldPoint *, uint32_t, uint32_t, uint32_t)>(0x7e0800);
    std::mt19937 r(0x7e0800);
    static const float kFractions[] = {0.0f, 0.25f, 0.5f, 0.75f, 0.999f, 0.4999f};
    unsigned yes = 0;
    for (int i = 0; i < 20000; ++i) {
        const WorldTile t = RandomTile(r);
        RandomCase(r, t);
        nTSWorld::WorldPoint position{float(t.x) + kFractions[r() % 6], float(t.y) + kFractions[r() % 6], t.level};
        // Bool arguments: the callee reads the low byte; the original's callers push a byte (junk above).
        const uint32_t allowNear = r() % 2, skip = r() % 4 == 0, pools = r() % 3 == 0;
        const Result a = Go([&](Result &o) { o.ret = orig(&position, allowNear, skip, pools) & 0xff; });
        const Result b = Go([&](Result &o) {
            o.ret = worldstructure::IsPositionSupported(&position, allowNear != 0, skip != 0, pools != 0) ? 1u : 0u;
        });
        EXPECT_SAME(a, b, "case %d (%g, %g, %d) allowNear %u skip %u pools %u", i, position.x, position.y, position.level,
                    allowNear, skip, pools);
        yes += a.ret != 0;
    }
    if (yes < 2000 || yes > 18000) ctx.Fail("coverage: %u of 20000 true", yes);
}

namespace {

// ---- IsDeckTileClear (0x7de320) ----
// Stood in on both sides and logged (#700, the RVA's low 16 bits): ObjectPlacement::IsWholeTileDeckFoundation 0x7e0400
// (true four times in five), worldobjects::TileObject 0x7e3690 (one of four objects, or null), the ground height of the
// report constructor 0x7dddc0 and SnapState::Add 0x7f0720 (logs the report's six words). Run for real on each side: the
// tile centre and the report constructor 0x7f0070. The curved pools answer FindPoolAt (slot 14: x, y, null); the world
// DB CountObjects (slot 65, -1..4). Each object answers its kind (slot 98: 2 or not), ForwardsPrimitives (slot 104, al),
// GetObjectInfo (slot 61, never null: ORIGINAL-BUG, the original does not check it); the info its linked info (slot 27,
// or null), the linked info its definition (slot 4, or null), the definition TryGetField (slot 4: writes 0x40 or another
// value, answers al).
constexpr unsigned kDeckObjects = 4;
Fake gDeckObject[kDeckObjects], gDeckInfo[kDeckObjects], gDeckLinked[kDeckObjects], gDeckDefinition[kDeckObjects];
int32_t gDeckKind[kDeckObjects], gDeckField[kDeckObjects];
bool gDeckHasLinked[kDeckObjects], gDeckHasDefinition[kDeckObjects];
uint8_t gDeckState[64]; // the state the stand-in Add is handed (never read)

unsigned DeckIndex(const Fake *f, uint32_t base) { return f->id - base; }

uint32_t __cdecl StandWholeTileDeck(const int32_t *t)
{
    LogWords({700, 0x0400, uint32_t(t[0]), uint32_t(t[1]), uint32_t(t[2])});
    const uint32_t h = Hash(0x0400, {uint32_t(t[0]), uint32_t(t[1]), uint32_t(t[2])});
    return (h & 0xffffff00u) | (h % 5 != 0 ? 1u : 0u);
}
void *__cdecl StandTileObject(int32_t index, const WorldTile *t, int32_t footprints)
{
    LogWords({700, 0x3690, uint32_t(index), uint32_t(t->x), uint32_t(t->y), uint32_t(t->level), uint32_t(footprints)});
    const uint32_t h = Hash(0x3690, {uint32_t(index), uint32_t(t->x), uint32_t(t->y)});
    return h % 5 == 0 ? nullptr : &gDeckObject[h % kDeckObjects];
}
float *__cdecl StandDeckGround(float *out, const float *in)
{
    LogWords({700, 0xdddc, Bits(in[0]), Bits(in[1]), Bits(in[2])});
    out[0] = in[0];
    out[1] = in[1];
    out[2] = in[0] * 0.5f - in[1];
    return out;
}
void __fastcall StandDeckAdd(void *state, void *, const uint32_t *report)
{
    LogWords({700, 0x0720, state == gDeckState ? 1u : 0u, report[0], report[1], report[2], report[3], report[4],
              report[5]});
}

void SetUpDeck(worldfx::Scope &scope)
{
    StackRange();
    gWorldDb.Reset(1);
    gPools.Reset(6);
    gWorldDb.Set(38, 0, P(&gPools));
    gWorldDb.Set(65, 1, 0, [](Fake *, const uint32_t *args) -> uint32_t {
        const uint32_t *t = reinterpret_cast<const uint32_t *>(args[0]);
        LogWords({t[0], t[1], t[2]});
        return Hash(65, {t[0], t[1], t[2]}) % 6 - 1;
    });
    gPools.Set(14, 3, 0, [](Fake *, const uint32_t *args) -> uint32_t { return Answer(Hash(14, {args[0], args[1]})); });
    for (unsigned k = 0; k < kDeckObjects; ++k) {
        gDeckObject[k].Reset(810 + k);
        gDeckInfo[k].Reset(820 + k);
        gDeckLinked[k].Reset(830 + k);
        gDeckDefinition[k].Reset(840 + k);
        gDeckObject[k].Set(98, 0, 0, [](Fake *self, const uint32_t *) -> uint32_t {
            return uint32_t(gDeckKind[DeckIndex(self, 810)]);
        });
        gDeckObject[k].Set(104, 0, 0, [](Fake *self, const uint32_t *) -> uint32_t {
            return Answer(Hash(104, {self->id}));
        });
        gDeckObject[k].Set(61, 0, P(&gDeckInfo[k]));
        gDeckInfo[k].Set(27, 0, 0, [](Fake *self, const uint32_t *) -> uint32_t {
            const unsigned i = DeckIndex(self, 820);
            return gDeckHasLinked[i] ? P(&gDeckLinked[i]) : 0u;
        });
        gDeckLinked[k].Set(4, 0, 0, [](Fake *self, const uint32_t *) -> uint32_t {
            const unsigned i = DeckIndex(self, 830);
            return gDeckHasDefinition[i] ? P(&gDeckDefinition[i]) : 0u;
        });
        gDeckDefinition[k].Set(4, 2, 0, [](Fake *self, const uint32_t *args) -> uint32_t {
            const unsigned i = DeckIndex(self, 840);
            *reinterpret_cast<int32_t *>(args[1]) = gDeckField[i];
            return Answer(Hash(0x4a, {self->id, args[0]}));
        });
    }
    scope.Set(worldfx::kWorldDbCell, &gWorldDb);
}

} // namespace

DIFF_TEST(WorldStructure_IsDeckTileClear, 0x7de320)
{
    worldfx::Scope scope;
    SetUpDeck(scope);
    shape::StandIn whole{0x7e0400u, &ObjectPlacement::IsWholeTileDeckFoundation, &StandWholeTileDeck};
    shape::StandIn object{0x7e3690u, &worldobjects::TileObject, &StandTileObject};
    shape::StandIn ground{0x7dddc0u, &worldmath::WithGroundHeight, &StandDeckGround};
    shape::StandIn add{0x7f0720u, shape::MemberCode(&ObjectPlacement::SnapState::Add), &StandDeckAdd};
    auto orig = ctx.Original<uint32_t(__cdecl *)(const WorldTile *, uint32_t, void *)>(0x7de320);
    std::mt19937 r(0x7de320);
    static const int32_t kKinds[] = {2, 2, 0, 8, 5, -2};
    static const int32_t kFields[] = {0x40, 0x40, 0x41, 0, -1, 0x3f};
    static const uint32_t kPercents[] = {0, 20, 50, 80, 100};
    unsigned yes = 0, reported = 0;
    for (int i = 0; i < 20000; ++i) {
        gSeed = r();
        gPercent = kPercents[r() % 5];
        for (unsigned k = 0; k < kDeckObjects; ++k) {
            gDeckKind[k] = kKinds[r() % 6];
            gDeckField[k] = kFields[r() % 6];
            gDeckHasLinked[k] = r() % 5 != 0;
            gDeckHasDefinition[k] = r() % 5 != 0;
        }
        const WorldTile t = RandomTile(r);
        const uint32_t skipPools = r() % 3 == 0;
        void *const state = r() % 2 ? gDeckState : nullptr;
        const Result a = Go([&](Result &o) { o.ret = orig(&t, skipPools, state) & 0xff; });
        const Result b = Go([&](Result &o) {
            o.ret = worldstructure::IsDeckTileClear(&t, skipPools != 0,
                                                    static_cast<ObjectPlacement::SnapState *>(state))
                        ? 1u
                        : 0u;
        });
        EXPECT_SAME(a, b, "case %d (%d, %d, %d) skip %u state %d", i, t.x, t.y, t.level, skipPools, state != nullptr);
        yes += a.ret != 0;
        for (size_t k = 0; k + 1 < a.log.size(); ++k) reported += a.log[k] == 700 && a.log[k + 1] == 0x0720;
    }
    if (yes < 2000 || yes > 18000 || reported < 1000) ctx.Fail("coverage: %u true, %u reports", yes, reported);
}
