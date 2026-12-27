// nTSWorld::cRoomManager (lane 261207e, WL-2a) against the original, through the lotfx fixture (tests/lotfx.h).
//
// World_RoomManager: per seed, a planted world (our cWorldDB over a random lot), a manager from the original factory
// 0x80b820 and one from ours (a quarter of the seeds: the hooked constructor 0x80a2d0 on memory of our own), then the
// same random operations through their vtables: QueryInterface, AddRef, Read (the persist system's slot 73 filling the
// grid at random, or failing), Write, Reset, SetKind, Init, ShiftLevels, QueueSegment, ApplyChanges, BroadcastDirty,
// SetRoom, GetKind, RoomAt, QuadrantsOf, FirstQuadrant, RoomIds, RoomIdsOnLevel, RandomQuadrant and the final Release.
// After each: the answer, every member (the grid's sizes and ids, the queue, every room's list sorted by id, the changed
// ids) and the call log (persist system, message server). Covered through those: Rebuild 0x80af30, RoomAtUnchecked
// 0x80bf90, MoveQuadrant 0x80c340, FloodNeighbours 0x80b3b0, FloodFill 0x80b410, MarkDirty 0x80bb90.
//
// Stand-in: the CRT's rand (0x83c90a, library code) as ours, so both sides draw the same sequence (srand per side).
//
// Narrowing (docs/verification.md): what the game keeps true and neither side checks.
//  - The grid exists before Reset, ShiftLevels, ApplyChanges with a queue, and SetRoom (they use it unchecked).
//  - The grid has a border of one tile around the world's lot (the partition manager's Init box), and every quarter
//    queued or set lies on a tile of the lot on one of the grid's levels: the flood steps off the tile unchecked before
//    the world's bounds are asked, and the world accepts x and y up to max + 1.
//  - Neither the grid's levels (ShiftLevels) nor its origin (Read, Reset: Rebuild) change while changes are queued.
//  - ShiftLevels moves fewer levels than the grid has.
//  - SetRoom's mask is not empty (ORIGINAL-BUG in cRoomManager.cpp: the original then moves the tile out of an
//    uninitialised id).
//  - QueueSegment's quadrant is never 0 or 15 here because no segment gives one (worldrect::CellBetween), so the
//    ORIGINAL-BUG branch in cRoomManager.cpp is unreachable; nothing is skipped for it.
// Not compared: the three bytes after a TileQuadrant's quadrant (answers and keys; padding the original never writes),
// the queued change's fourth byte (padding), RoomAt's high half (the original leaves a register's upper half).
#include "lotfx.h"

#include "code_patch.h"
#include "free_recorder.h"
#include "world/WorldTileRects.h"
#include "world/cRoomManager.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <utility>
#include <vector>

namespace {

using lotfx::F;
using nTSWorld::cRoomManager;
using nTSWorld::RoomIDGrid;
using nTSWorld::TileQuadrant;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::Obj;
using svcfx::P;
using Manager = cRoomManager;

enum : unsigned { kPersist = lotfx::kFirstFree };
static_assert(uint32_t(kPersist) < uint32_t(svcfx::kFakes), "fits");
constexpr uint32_t kManagerTag = 0x6d000000;
constexpr uint32_t kPersistCell = 0x10faf6c; // the persist system's cached-service cell
constexpr uint32_t evStep = 0x72, evRead = 0x73, evWrite = 0x74;

std::mt19937 gRng;           // the fakes' answers within a side (reseeded per side)
const Manager *gManager = nullptr; // the side's manager, to tell its grid

// Blocks made and freed during one BroadcastDirty (heap watcher callbacks: they must not allocate).
uint32_t gBlocksMade = 0, gBlocksFreed = 0;
void CountMade(void *, size_t) { ++gBlocksMade; }
void CountResized(void *, size_t) {}
void CountFreed(void *) { ++gBlocksFreed; }
const difftest::HeapWatcher kBlockCounter{&CountMade, &CountResized, &CountFreed};

template <class T> T *Ptr(uint32_t a) { return reinterpret_cast<T *>(uintptr_t(a)); }

int __cdecl StandRand() { return std::rand(); }

// ---- the persist system ----
// 73 ReadResourceFromSegment (serializable, fileRef, instance, meta): the grid filled with random ids, 0 on success.
uint32_t ReadSegment(Obj *, uint32_t *a)
{
    Ev(evRead);
    Ev(a[0] == P(static_cast<const void *>(gManager->mGrid.Get())));
    Ev(a[1]);
    Ev(a[2]);
    Ev(a[3]);
    if (gRng() % 4 == 0) return 1 + gRng() % 3;
    // A third of the loads have no room 0 (ShiftLevels by 0 must not make it a list).
    const uint32_t base = gRng() % 3 == 0 ? 1 : 0;
    if (auto *grid = Ptr<RoomIDGrid>(a[0]))
        for (auto &tile : grid->mData)
            for (int16_t &id : tile.segment) id = int16_t(gRng() % 7 == 0 ? -1 : int32_t(base + gRng() % 5));
    return 0;
}
// 72 WriteResourceToFileRef (serializable, fileRef, instance).
uint32_t WriteSegment(Obj *, uint32_t *a)
{
    Ev(evWrite);
    Ev(a[0] == P(static_cast<const void *>(gManager->mGrid.Get())));
    Ev(a[1]);
    Ev(a[2]);
    return gRng() % 2;
}

lotfx::Lot BuildSide(uint32_t seed, svcfx::Globals &cells)
{
    gRng.seed(seed * 2654435761u + 17);
    std::srand(seed);
    lotfx::Build();
    lotfx::World::Wire();
    F(kPersist).Set(72, "xxx", 0, &WriteSegment);
    F(kPersist).Set(73, "xxxx", 0, &ReadSegment);
    cells.Set(kPersistCell, &F(kPersist));
    for (uint32_t id : Manager::kRoomMessage) svcfx::DeclareMessage(id, "d---");
    svcfx::DeclareMessage(0, "d---");
    lotfx::Lot lot;
    lot.minX = int32_t(seed % 2);
    lot.minY = int32_t(seed / 2 % 2);
    lot.maxX = lot.minX + 1 + int32_t(seed / 4 % 3);
    lot.maxY = lot.minY + 1 + int32_t(seed / 12 % 3);
    lot.minLevel = 0;
    lot.maxLevel = int32_t(seed / 36 % 3);
    return lot;
}

void Quadrant(Blob &b, const TileQuadrant &q)
{
    b.push_back(uint32_t(q.x));
    b.push_back(uint32_t(q.y));
    b.push_back(uint32_t(q.level));
    b.push_back(q.quadrant);
}

void DumpManager(Blob &b, const Manager *m)
{
    b.push_back(m->mRefCount);
    b.push_back(uint32_t(m->mKind));
    b.push_back(uint32_t(m->mOriginX));
    b.push_back(uint32_t(m->mOriginY));
    b.push_back(uint32_t(m->mOriginZ));
    const RoomIDGrid *grid = m->mGrid.Get();
    b.push_back(grid != nullptr);
    if (grid) {
        b.push_back(grid->mRefCount);
        b.push_back(uint32_t(grid->mSizeX));
        b.push_back(uint32_t(grid->mSizeY));
        b.push_back(uint32_t(grid->mSizeZ));
        b.push_back(uint32_t(grid->mData.size()));
        for (const auto &tile : grid->mData)
            for (int16_t id : tile.segment) b.push_back(uint16_t(id));
    }
    b.push_back(uint32_t(m->mPending.size()));
    for (const auto &[q, change] : m->mPending) {
        Quadrant(b, q);
        b.push_back(change.id);
        b.push_back(change.merged);
    }
    // The rooms by id: the hash's own order is not part of the behaviour.
    std::vector<std::pair<int16_t, const std::vector<TileQuadrant> *>> rooms;
    for (const auto &[id, tiles] : m->mQuadrants) rooms.emplace_back(id, &tiles);
    std::sort(rooms.begin(), rooms.end(), [](const auto &x, const auto &y) { return x.first < y.first; });
    b.push_back(uint32_t(rooms.size()));
    for (const auto &[id, tiles] : rooms) {
        b.push_back(uint16_t(id));
        b.push_back(uint32_t(tiles->size()));
        for (const TileQuadrant &q : *tiles) Quadrant(b, q);
    }
    b.push_back(uint32_t(m->mDirty.size()));
    for (int16_t id : m->mDirty) b.push_back(uint16_t(id));
}

template <class R, class... A> R Slot(void *face, unsigned slot, A... a)
{
    auto fn = reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(face))[slot]);
    return fn(face, a...);
}

struct Counts {
    unsigned read = 0, readFailed = 0, reset = 0, init = 0, dropped = 0, added = 0, queued = 0, corners = 0,
             applied = 0, broadcast = 0, set = 0, hits = 0, misses = 0, random = 0, freedAll = 0;
};

Blob RunSide(difftest::Context &ctx, uint32_t seed, bool original, Counts &counts)
{
    std::mt19937 rng(seed * 7 + 3);
    svcfx::Globals cells;
    const lotfx::Lot lot = BuildSide(seed, cells);
    lotfx::World world;
    Blob b;
    b.push_back(world.Plant(lot));

    Manager *m;
    if (seed % 4 == 1) {
        void *const memory = ::operator new(Manager::kSize);
        std::memset(memory, 0xcd, Manager::kSize);
        using Construct = Manager *(__fastcall *)(void *, void *);
        const Construct construct =
            original ? ctx.Original<Construct>(0x80a2d0) : &nTSWorld::cRoomManagerAdapters::Construct;
        m = construct(memory, nullptr);
        b.push_back(m == memory);
    } else {
        m = original ? ctx.Original<Manager *(__cdecl *)()>(0x80b820)() : Manager::Create();
    }
    b.push_back(m != nullptr);
    gManager = m;
    svcfx::AddRange(m, Manager::kSize, kManagerTag);
    void *const face = m;
    b.push_back(Slot<uint32_t>(face, 1));
    const bool extra = seed % 2 != 0;
    if (extra) b.push_back(Slot<uint32_t>(face, 1));

    auto init = [&] {
        if (!original) ++counts.init;
        Slot<void>(face, 7, lot.minX - 1, lot.minY - 1, lot.minLevel, lot.maxX + 1, lot.maxY + 1, lot.maxLevel);
    };
    if (rng() % 8) init();

    // A tile of the lot on one of the grid's levels (the narrowing in the file comment).
    auto tile = [&](TileQuadrant &q) {
        q.x = lot.minX + int32_t(rng() % uint32_t(lot.maxX - lot.minX + 1));
        q.y = lot.minY + int32_t(rng() % uint32_t(lot.maxY - lot.minY + 1));
        q.level = m->mOriginZ + int32_t(rng() % uint32_t(m->mGrid->mSizeZ));
    };
    // A room id: a few small ones, sometimes -1.
    auto id = [&] { return uint16_t(rng() % 9 == 0 ? 0xffff : rng() % 6); };
    // A quarter tile some room's list holds (half the time), else any of the lot's.
    auto quarter = [&] {
        TileQuadrant q{};
        if (rng() % 2 && !m->mQuadrants.empty()) {
            const auto room = std::next(m->mQuadrants.begin(), rng() % m->mQuadrants.size());
            if (!room->second.empty()) {
                q = room->second[rng() % room->second.size()];
                q.quadrant = uint8_t(1u << (rng() % 4));
                // A rebuilt list can hold levels the grid has not (the world's): those take the other branch.
                const int32_t z = q.level - m->mOriginZ;
                if (z >= 0 && z < m->mGrid->mSizeZ) return q;
            }
        }
        tile(q);
        q.quadrant = uint8_t(1u << (rng() % 4));
        return q;
    };

    for (unsigned step = 0, steps = 8 + rng() % 48; step < steps; ++step) {
        Ev(evStep);
        Ev(step);
        uint32_t r = 0;
        const bool grid = bool(m->mGrid);
        const bool queued = !m->mPending.empty();
        switch (rng() % 24) {
        case 0: { // QueryInterface
            static constexpr uint32_t kIids[] = {1, nTSWorld::cIRoomManager::kIid, Manager::kClassId, 0};
            const uint32_t iid = kIids[rng() % 4];
            if (rng() % 4 == 0) { // a null out: false whatever the id (the original tests it first)
                r = uint8_t(Slot<bool>(face, 0, iid, static_cast<void **>(nullptr)));
                break;
            }
            void *out = reinterpret_cast<void *>(uintptr_t(0x5a5a5a5a));
            r = uint8_t(Slot<bool>(face, 0, iid, &out));
            b.push_back(r ? svcfx::Norm(P(out)) : P(out));
            if (r) b.push_back(Slot<uint32_t>(out, 2));
            break;
        }
        case 1: { // Read
            if (queued) break;
            const uint32_t fileRef = 0x51500000 | rng() % 16, instance = rng() % 4;
            if (!original) ++(grid ? counts.read : counts.readFailed);
            r = uint8_t(Slot<bool>(face, 3, Ptr<void>(fileRef), instance));
            break;
        }
        case 2: Slot<void>(face, 4, Ptr<void>(0x51510000 | rng() % 16), uint32_t(rng() % 4)); break; // Write
        case 3: // Reset
            if (!grid) break;
            if (!original) ++counts.reset;
            r = uint8_t(Slot<bool>(face, 5));
            break;
        case 4: Slot<void>(face, 6, int32_t(rng() % 6) - 2); break; // SetKind
        case 5: // Init again
            if (queued || rng() % 3) break;
            init();
            break;
        case 6: { // ShiftLevels
            if (!grid || queued) break;
            const int32_t size = m->mGrid->mSizeZ;
            const int32_t delta = int32_t(rng() % uint32_t(size + 2)) - (size - 1);
            if (!original) ++(delta < 0 ? counts.dropped : counts.added);
            Slot<void>(face, 8, delta, rng() % 2 != 0);
            break;
        }
        case 7: // QueueSegment
        case 8:
        case 9:
        case 10: {
            if (!grid) break;
            // A unit (or straight) segment from a corner near the lot, kept when its quarter lies on the lot.
            static constexpr int32_t kDirections[8][2] = {{1, 1}, {1, -1}, {1, 0}, {-1, -1}, {-1, 1}, {-1, 0}, {0, 1}, {0, -1}};
            float segment[6];
            TileQuadrant q{};
            for (;;) {
                TileQuadrant at{};
                tile(at);
                const auto &d = kDirections[rng() % 8];
                const int32_t ax = at.x + int32_t(rng() % 2), ay = at.y + int32_t(rng() % 2);
                segment[0] = float(ax);
                segment[1] = float(ay);
                std::memcpy(&segment[2], &at.level, 4);
                segment[3] = float(ax + d[0]);
                segment[4] = float(ay + d[1]);
                std::memcpy(&segment[5], &at.level, 4);
                worldrect::SegmentToQuadrants(&q, segment);
                if (q.x >= lot.minX && q.x <= lot.maxX && q.y >= lot.minY && q.y <= lot.maxY) break;
            }
            if (!original) {
                ++counts.queued;
                if (worldmath::IsCornerQuadrant(int8_t(q.quadrant))) ++counts.corners;
            }
            Slot<void>(face, 9, static_cast<const float *>(segment), id());
            break;
        }
        case 11: // ApplyChanges
        case 12:
            if (!grid && queued) break;
            if (!original && queued) ++counts.applied;
            Slot<void>(face, 10);
            break;
        case 13: // BroadcastDirty
        { // the message it sends is freed by its last Release: the blocks it leaves show a leak
            if (!original && !m->mDirty.empty()) ++counts.broadcast;
            svcfx::gEv.reserve(svcfx::gEv.size() + 4096); // the log's own growth is not the code under test
            gBlocksMade = gBlocksFreed = 0;
            // The message comes from the game's allocator behind the allocator service, which the heap wrappers (and so
            // a FreeRecorder) never see; the service reports its blocks to a heap watcher.
            difftest::WatchHeap(&kBlockCounter);
            Slot<void>(face, 11);
            difftest::WatchHeap(nullptr);
            b.push_back(gBlocksMade);
            b.push_back(gBlocksMade - gBlocksFreed);
            break;
        }
        case 14: { // SetRoom
            if (!grid) break;
            TileQuadrant q = quarter();
            q.quadrant = uint8_t(1 + rng() % 15);
            if (!original) ++counts.set;
            Slot<void>(face, 12, id(), static_cast<const TileQuadrant *>(&q));
            break;
        }
        case 15: r = uint32_t(Slot<int32_t>(face, 13)); break; // GetKind
        case 16: { // RoomAt, on and off the grid, any mask
            TileQuadrant q = grid && rng() % 4 ? quarter() : TileQuadrant{};
            if (rng() % 4 == 0) {
                q.x = lot.minX - 3 + int32_t(rng() % uint32_t(lot.maxX - lot.minX + 7));
                q.y = lot.minY - 3 + int32_t(rng() % uint32_t(lot.maxY - lot.minY + 7));
                q.level = int32_t(rng() % 6) - 2;
            }
            if (rng() % 6 == 0) q.quadrant = uint8_t(rng() % 16);
            r = uint16_t(Slot<int16_t>(face, 14, static_cast<const TileQuadrant *>(&q), rng() % 2 != 0));
            break;
        }
        case 17: { // QuadrantsOf, into a list that holds something already
            nTSWorld::QuadrantList list(rng() % 3, TileQuadrant{7, 7, 7, 7});
            const int16_t room = int16_t(id());
            if (!original) ++(m->mQuadrants.count(room) ? counts.hits : counts.misses);
            Slot<void>(face, 15, room, &list);
            b.push_back(uint32_t(list.size()));
            for (const TileQuadrant &q : list) Quadrant(b, q);
            break;
        }
        case 18: // FirstQuadrant
        case 19: { // RandomQuadrant
            const bool random = rng() % 2 != 0;
            const int16_t room = int16_t(id());
            if (!original && random) ++counts.random;
            const TileQuadrant q = Slot<TileQuadrant>(face, random ? 19 : 16, room);
            Quadrant(b, q);
            break;
        }
        case 20: // RoomIds
        case 21: { // RoomIdsOnLevel, into a set that holds something already
            nTSWorld::RoomIdSet set;
            if (rng() % 2) set.insert(int16_t(40 + rng() % 3));
            if (rng() % 2) Slot<void>(face, 17, &set);
            else Slot<void>(face, 18, int32_t(rng() % 4) - 1, &set);
            b.push_back(uint32_t(set.size()));
            for (int16_t v : set) b.push_back(uint16_t(v));
            break;
        }
        default: // AddRef and Release, keeping a count
            b.push_back(Slot<uint32_t>(face, 1));
            b.push_back(Slot<uint32_t>(face, 2));
            break;
        }
        b.push_back(r);
        DumpManager(b, m);
    }
    if (extra) b.push_back(Slot<uint32_t>(face, 2));
    {
        svcfx::gEv.reserve(svcfx::gEv.size() + 4096); // the log's own growth is not a free of the code under test
        difftest::FreeRecorder freed;
        b.push_back(Slot<uint32_t>(face, 2)); // the last count: the deleting destructor
        freed.Stop();
        const bool gone = freed.Freed(m);
        b.push_back(gone);
        if (!original && gone) ++counts.freedAll;
        size_t sizes[4096];
        const size_t n = freed.SortedSizes(sizes, 4096);
        b.push_back(uint32_t(n));
        for (size_t i = 0; i < n; ++i) b.push_back(uint32_t(sizes[i]));
    }
    gManager = nullptr;
    world.Drop();
    svcfx::CaptureFakes(b);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    return b;
}

} // namespace

DIFF_TEST(World_RoomManager, 0x80b820)
{
    // Also reached: the constructor 0x80a2d0, the destructors 0x80a550 / 0x80a770, QueryInterface 0x80bbc0, Release
    // 0x80bed0, Read 0x80bb50, Write 0x80c000, Reset 0x80b890, Init 0x80c030, ShiftLevels 0x80a960 (with
    // c3DArray<cRoomIDTile>::ShiftLevels 0x80a790), QueueSegment 0x80ab60, ApplyChanges
    // 0x80bde0, BroadcastDirty 0x80b690, SetRoom 0x80c2a0, RoomAt 0x80bef0, QuadrantsOf 0x80b5a0,
    // FirstQuadrant 0x80b4f0, RoomIds 0x80b980, RoomIdsOnLevel 0x80bac0, RandomQuadrant 0x80bbf0 and the helpers.
    lotfx::Scope scope;
    svcfx::Globals cells;
    cells.SetWord(kPersistCell, 0);
    shape::CodePatch rand{0x83c90au, shape::CodeOf(&StandRand)};
    Counts counts;
    constexpr uint32_t kSeeds = 2000;
    for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
        char mark[64];
        std::snprintf(mark, sizeof mark, "seed %u original", seed);
        ctx.Mark(mark);
        const Blob a = RunSide(ctx, seed, true, counts);
        std::snprintf(mark, sizeof mark, "seed %u ours", seed);
        ctx.Mark(mark);
        const Blob b = RunSide(ctx, seed, false, counts);
        if (!svcfx::Same(ctx, a, b, "room manager", seed)) break;
    }
    if (counts.read < 300 || counts.readFailed < 30 || counts.reset < 300 || counts.init < kSeeds / 2 ||
        counts.dropped < 100 || counts.added < 100 || counts.queued < 3000 || counts.corners < 1000 ||
        counts.applied < 1000 || counts.broadcast < 500 || counts.set < 500 || counts.hits < 300 ||
        counts.misses < 100 || counts.random < 300 || counts.freedAll < kSeeds)
        ctx.Fail("coverage: read %u readFailed %u reset %u init %u dropped %u added %u queued %u corners %u applied %u "
                 "broadcast %u set %u hits %u misses %u random %u freed %u",
                 counts.read, counts.readFailed, counts.reset, counts.init, counts.dropped, counts.added, counts.queued,
                 counts.corners, counts.applied, counts.broadcast, counts.set, counts.hits, counts.misses, counts.random,
                 counts.freedAll);
}
