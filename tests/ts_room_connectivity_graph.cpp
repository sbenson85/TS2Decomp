// Differential tests for the graph of a lot's rooms and what it is built from (lane 261221ak):
//   - 0x425340 / 0x424850 cEdithObjectRoomConnectivityGraph slots 1 Clear / 2 Rebuild, and its deleting destructor
//     0x422890 (src/ts/cEdithObjectRoomConnectivityGraph.cpp); slot 0 is in tests/ts_person_slice10_prereqs.cpp
//   - 0x427e50 cEdithObjectModule slot 32 (src/simantics/cEdithObjectModule.cpp)
//   - 0x548630 cEdithMTObject slot 232 (src/simantics/cEdithMTObject.cpp)
//
// The original's graph carries the game's two vtables, ours the compiler's; both are called through them. The game has
// no constructor to compare with (it is inlined in the module's, 0x421822), so ours builds both sides' objects.
// The world DB, the partitions, the module and the portals are fakes that log each call and answer with junk above the
// width the original reads. Compared: the log, the graph (rooms, stamps, edges, capacities, map), reference counts and
// the blocks allocated and freed. The hook rows' own adapters, which our vtables bypass, run too
// (RoomConnectivityGraph_HookRows, and a third side in the last two tests).
//
// Narrowing (docs/verification.md):
//   - 0x424850 also asks each portal for its kind (slot 98 at 0x424e2a) and drops the answer. The getter (0x530c90) has
//     no side effect, so ours does not call it and the fake does not log it.
//   - 0x424850: non-null world DB, partitions and portals (unchecked in the original; a lot is loaded). An edge's last
//     two bytes are padding and not compared.
//   - 0x422890 with flag 0: the freed containers' own words are dead and not compared.
#include "code_patch.h"
#include "difftest.h"
#include "hooked_table.h"
#include "shape.h"
#include "vt_pairs.h"

#include "ifaces/cTSObject.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/cGZAllocatorService.h"
#include "simantics/cEdithMTObject.h"
#include "simantics/cEdithObjectModule.h"
#include "ts/cEdithObjectRoomConnectivityGraph.h"
#include "world/WorldService.h"

#include <climits>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <new>
#include <random>
#include <vector>

namespace {

using Graph = cEdithObjectRoomConnectivityGraph;
using ObjectGroup = cEdithObjectModule::ObjectGroup;

template <uint32_t Face> const void *GraphTable()
{
    static const Graph probe(nullptr);
    return reinterpret_cast<const void *>(shape::Word(&probe, Face));
}
const vtpair::Entry kGraphPairs[] = {
    {"cEdithObjectRoomConnectivityGraph", Graph::kOriginalVTable, &GraphTable<0>},
    {"cEdithObjectRoomConnectivityGraph+4", Graph::kOriginalCountedVTable, &GraphTable<4>},
};
REGISTER_VT_PAIRS(kGraphPairs);

uint32_t Pick(std::mt19937 &rng, uint32_t n) { return (rng() >> 8) % n; }
bool Chance(std::mt19937 &rng, uint32_t oneIn) { return Pick(rng, oneIn) == 0; }
uint32_t Dirty16(std::mt19937 &rng, int16_t v) { return (rng() & 0xffff0000u) | static_cast<uint16_t>(v); }
uint32_t DirtyBool(std::mt19937 &rng, bool yes) { return (rng() & 0xffffff00u) | (yes ? 1 + Pick(rng, 255) : 0u); }

// ---- the call log ----

using Log = std::vector<uint32_t>;
Log *gLog = nullptr;

template <class... W> void Note(W... words)
{
    difftest::NotCounted nc;
    if (gLog) (gLog->push_back(static_cast<uint32_t>(words)), ...);
}
template <class F> void Slot(void **vtable, unsigned slot, F function)
{
    vtable[slot] = reinterpret_cast<void *>(function);
}

// ---- both allocators over the counted process heap ----

template <typename T> struct ScopedGlobal {
    T &slot;
    T saved;
    explicit ScopedGlobal(T &target) : slot(target), saved(target) {}
    ~ScopedGlobal() { slot = saved; }
    ScopedGlobal(const ScopedGlobal &) = delete;
    ScopedGlobal &operator=(const ScopedGlobal &) = delete;
};

void *__cdecl GameNew(size_t size) { return ::operator new(size); }
void __cdecl GameDeleteSized(void *p, size_t size) { ::operator delete(p, size); }
void *__fastcall ServiceAllocate(void *, void *, uint32_t bytes) { return std::malloc(bytes); }
void __fastcall ServiceFree(void *, void *, void *mem) { std::free(mem); }

class Allocators {
public:
    Allocators() : mService(HelpersCachedAllocatorService()), mGuard(HelpersCachedAllocatorServiceGuard())
    {
        Slot(mVTable, 3, &ServiceAllocate);
        Slot(mVTable, 4, &ServiceFree);
        mService.slot = &mObject;
        mGuard.slot = INT32_MIN;
    }

private:
    void *mVTable[6]{};
    void **mObject = mVTable;
    ScopedGlobal<void *> mService;
    ScopedGlobal<int> mGuard;
    shape::CodePatch mNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch mDelete{0x824624, shape::CodeOf(&GameDeleteSized)};
};

struct Heap {
    size_t allocations = 0;
    long long blocks = 0;
    long long bytes = 0;
    bool operator==(const Heap &) const = default;
};
template <class F> Heap Counting(F &&call)
{
    difftest::AllocationCounter counter;
    call();
    counter.Stop();
    return {counter.Allocations(), counter.Blocks(), counter.Bytes()};
}

// ---- the fakes ----

struct FakePortal { // a cTSObject
    void **vt;
    uint32_t id;
    int32_t refs;
    uint32_t ownerId;
    uint32_t slotFlag;
    std::vector<TSRoomPortalLink> links;
    FakePortal *leaves; // taken out of the module's group when this portal is asked for its links
};

struct Lot {
    void **dbVt;
    void **partitionsVt;
    void **moduleVt;
    void **frameworkVt;
    std::vector<int16_t> rooms;
    std::map<int16_t, nTSWorld::RoomIdSet> neighbors;
    ObjectGroup *portals;
};
Lot *gLot = nullptr;

uint32_t __fastcall Framework_GetService(void *, void *, uint32_t service, uint32_t iid, void **out)
{
    Note(0x105, service, iid);
    *out = &gLot->dbVt;
    return 1;
}
uint32_t __fastcall Db_Release(void *, void *)
{
    Note(0x202);
    return 1;
}
void *__fastcall Db_GetPartitions(void *, void *)
{
    Note(0x227);
    return &gLot->partitionsVt;
}
void __fastcall Partitions_GetRooms(void *, void *, int32_t kind, nTSWorld::RoomIdSet *out)
{
    Note(0x351, kind, out->size());
    for (const int16_t room : gLot->rooms) out->insert(room);
}
const nTSWorld::RoomIdSet *__fastcall Partitions_Adjacent(void *, void *, uint32_t room)
{
    Note(0x355, room & 0xffff);
    return &gLot->neighbors.at(static_cast<int16_t>(room));
}
ObjectGroup *__fastcall Module_Group(void *, void *, uint32_t group)
{
    Note(0x420, group);
    return gLot->portals;
}
uint32_t __fastcall Portal_AddRef(FakePortal *self, void *)
{
    Note(0x501, self->id, ++self->refs);
    return self->refs;
}
uint32_t __fastcall Portal_Release(FakePortal *self, void *)
{
    Note(0x502, self->id, --self->refs);
    return self->refs;
}
int32_t __fastcall Portal_Kind(FakePortal *, void *) { return 0x7ffffff0; }
uint32_t __fastcall Portal_OwnerId(FakePortal *self, void *)
{
    Note(0x583, self->id);
    return self->ownerId;
}
uint32_t __fastcall Portal_Flag1A(FakePortal *self, void *)
{
    Note(0x57b, self->id);
    return self->slotFlag;
}
uint32_t __fastcall Portal_AppendLinks(FakePortal *self, void *, std::vector<TSRoomPortalLink> *links)
{
    Note(0x5e8, self->id, links->size());
    links->insert(links->end(), self->links.begin(), self->links.end());
    if (self->leaves) {
        const cRZAutoRefCount<ifaces::cTSObject> leaving(reinterpret_cast<ifaces::cTSObject *>(self->leaves));
        gLot->portals->erase(leaving);
    }
    return 0xccccccccu;
}

struct Tables {
    void *framework[6]{}, *db[40]{}, *partitions[86]{}, *module[33]{}, *portal[233]{};
    Tables()
    {
        Slot(framework, 5, &Framework_GetService);
        Slot(db, 2, &Db_Release);
        Slot(db, 39, &Db_GetPartitions);
        Slot(partitions, 81, &Partitions_GetRooms);
        Slot(partitions, 85, &Partitions_Adjacent);
        Slot(module, 32, &Module_Group);
        Slot(portal, 1, &Portal_AddRef);
        Slot(portal, 2, &Portal_Release);
        Slot(portal, 98, &Portal_Kind);
        Slot(portal, 123, &Portal_Flag1A);
        Slot(portal, 131, &Portal_OwnerId);
        Slot(portal, 232, &Portal_AppendLinks);
    }
};

// ---- the graph on either side ----

// Both sides' graphs come from our constructor; the original's then gets the vtables the game's constructor stores.
Graph *NewGraph(bool original, void *module)
{
    auto *const graph = new Graph(static_cast<ifaces::ObjectModule *>(module));
    if (original) {
        shape::VTableAt(graph, 0) = shape::GameVTable(Graph::kOriginalVTable);
        shape::VTableAt(graph, 4) = shape::GameVTable(Graph::kOriginalCountedVTable);
    }
    return graph;
}
void CallSlot(Graph *graph, unsigned slot)
{
    reinterpret_cast<void(__thiscall *)(Graph *)>(shape::VTableAt(graph, 0)[slot])(graph);
}
// Through the counted face, as Release does.
void *Destroy(Graph *graph, uint32_t flags)
{
    void *const face = static_cast<cRZUnknown *>(graph);
    return reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(shape::VTableAt(graph, 4)[3])(face, flags);
}

constexpr size_t kEdgeBytes = 0x1e; // then padding

Graph::RoomEdge RandomEdge(std::mt19937 &rng)
{
    Graph::RoomEdge edge{};
    for (size_t w = 0; w < sizeof(edge) / 2; ++w) reinterpret_cast<uint16_t *>(&edge)[w] = static_cast<uint16_t>(rng());
    return edge;
}

// What an earlier lot left in the graph.
void Fill(Graph &graph, uint32_t seed)
{
    std::mt19937 rng(seed);
    const uint32_t nodes = Chance(rng, 3) ? 0 : Pick(rng, 14);
    graph.mNodes.resize(nodes);
    for (uint32_t n = 0; n < nodes; ++n) {
        graph.mNodes[n].mRoomId = static_cast<int16_t>(rng());
        graph.mNodes[n].mVisitedStamp = rng();
        graph.mNodes[n].mQueuedStamp = rng();
        for (uint32_t e = Pick(rng, 4); e != 0; --e) graph.mNodes[n].mEdges.push_back(RandomEdge(rng));
        graph.mNodeOfRoom[static_cast<int16_t>(Pick(rng, 40))] = static_cast<int32_t>(rng());
    }
    // Buffers past 4 KB carry the CRT's alignment header.
    if (nodes > 1 && Chance(rng, 3)) graph.mNodes[1].mEdges.reserve(200);
    if (Chance(rng, 8)) graph.mNodes.reserve(300);
    graph.mWalkStamp = rng();
    graph.mRefCount = rng();
}

Log Words(const Graph &graph)
{
    Log words{static_cast<uint32_t>(graph.mNodes.size()), static_cast<uint32_t>(graph.mNodes.capacity()),
              static_cast<uint32_t>(graph.mNodeOfRoom.size()), graph.mWalkStamp, graph.mRefCount};
    for (const Graph::RoomNode &node : graph.mNodes) {
        words.insert(words.end(), {static_cast<uint32_t>(node.mRoomId), node.mVisitedStamp, node.mQueuedStamp,
                                   static_cast<uint32_t>(node.mEdges.size()),
                                   static_cast<uint32_t>(node.mEdges.capacity())});
        for (const Graph::RoomEdge &edge : node.mEdges) {
            uint32_t raw[sizeof(edge) / 4]{};
            std::memcpy(raw, &edge, kEdgeBytes);
            words.insert(words.end(), std::begin(raw), std::end(raw));
        }
    }
    for (const auto &[room, node] : graph.mNodeOfRoom)
        words.insert(words.end(), {static_cast<uint32_t>(room), static_cast<uint32_t>(node)});
    return words;
}

// A lot drawn from `seed`, with its portals in the module's group.
struct World {
    Lot lot{};
    std::vector<std::unique_ptr<FakePortal>> portals;
    ObjectGroup group;

    World(Tables &tables, uint32_t seed)
    {
        static constexpr int16_t kRooms[] = {-1, 0, 1, 2, 3, 4, 5, 9, 500, 32767, -32768, -7};
        std::mt19937 rng(seed ^ 0x424850u);
        const auto room = [&] { return kRooms[Pick(rng, std::size(kRooms))]; };

        lot.dbVt = tables.db;
        lot.partitionsVt = tables.partitions;
        lot.moduleVt = tables.module;
        lot.frameworkVt = tables.framework;
        for (uint32_t i = Pick(rng, 10); i != 0; --i) lot.rooms.push_back(room());
        for (const int16_t r : kRooms)
            for (uint32_t i = Pick(rng, 5); i != 0; --i) lot.neighbors[r].insert(room());
        for (const int16_t r : kRooms) lot.neighbors[r]; // every room answers

        const uint32_t count = Pick(rng, 6);
        for (uint32_t i = 0; i < count; ++i) {
            auto portal = std::make_unique<FakePortal>();
            portal->vt = tables.portal;
            portal->id = i + 1;
            portal->refs = 1;
            portal->ownerId = Dirty16(rng, Chance(rng, 5) ? int16_t(-1) : room());
            portal->slotFlag = DirtyBool(rng, Chance(rng, 5));
            for (uint32_t l = Pick(rng, 5); l != 0; --l) {
                TSRoomPortalLink link{};
                for (size_t w = 0; w < sizeof(link) / 2; ++w)
                    reinterpret_cast<uint16_t *>(&link)[w] = static_cast<uint16_t>(rng());
                link.mFromRoom = static_cast<int32_t>(Dirty16(rng, room()));
                link.mToRoom = static_cast<int32_t>(Dirty16(rng, room()));
                portal->links.push_back(link);
            }
            portals.push_back(std::move(portal));
        }
        for (const auto &portal : portals)
            if (Chance(rng, 4)) portal->leaves = portals[Pick(rng, count)].get();
        lot.portals = &group;
    }
    // The addresses decide the buckets, so both sides use the same portals, put back in the same order.
    void Reset()
    {
        ObjectGroup().swap(group);
        for (const auto &portal : portals) {
            portal->refs = 1;
            group.emplace(reinterpret_cast<ifaces::cTSObject *>(portal.get()));
        }
    }
};

// ============================================================================
// cEdithObjectRoomConnectivityGraph
// ============================================================================

DIFF_TEST(RoomConnectivityGraph_Clear, 0x425340)
{
    Allocators allocators;
    if (shape::VTableAt(std::unique_ptr<Graph>(NewGraph(false, nullptr)).get(), 0)[1] == ctx.Original<void *>(0x425340))
        ctx.Fail("our vtable holds the original");
    for (uint32_t seed = 0; seed < 400; ++seed) {
        Log words[2];
        Heap heap[2];
        for (int side = 0; side < 2; ++side) {
            Graph *const graph = NewGraph(side == 0, &words);
            Fill(*graph, seed);
            heap[side] = Counting([&] { CallSlot(graph, 1); });
            words[side] = Words(*graph);
            if (graph->mObjects != static_cast<void *>(&words)) ctx.Fail("seed %u side %d: module changed", seed, side);
            // The emptied map must still take rooms.
            graph->mNodeOfRoom[7] = 1;
            if (graph->mNodeOfRoom.size() != 1) ctx.Fail("seed %u side %d: map broken", seed, side);
            Destroy(graph, 1);
        }
        ++ctx.cases;
        if (words[0] != words[1]) ctx.Fail("seed %u: graphs differ", seed);
        if (heap[0] != heap[1])
            ctx.Fail("seed %u: heap use differs (%lld vs %lld blocks)", seed, heap[0].blocks, heap[1].blocks);
    }
}

DIFF_TEST(RoomConnectivityGraph_Rebuild, 0x424850)
{
    Allocators allocators;
    Tables tables;
    ScopedGlobal<void *> db(ts2_rva_10cc45c);
    ScopedGlobal<void *> framework(GlobalFrameworkFace());
    size_t edges = 0, portalEdges = 0;

    for (uint32_t seed = 0; seed < 3000; ++seed) {
        World world(tables, seed);
        gLot = &world.lot;
        framework.slot = &world.lot.frameworkVt;

        Log logs[2], words[2];
        Heap heap[2];
        for (int side = 0; side < 2; ++side) {
            world.Reset();
            db.slot = seed % 4 == 0 ? nullptr : &world.lot.dbVt; // null: fetched on first use
            Graph *const graph = NewGraph(side == 0, &world.lot.moduleVt);
            Fill(*graph, seed);

            gLog = &logs[side];
            heap[side] = Counting([&] { CallSlot(graph, 2); });
            gLog = nullptr;

            words[side] = Words(*graph);
            for (const auto &portal : world.portals)
                logs[side].push_back(static_cast<uint32_t>(portal->refs));
            if (db.slot != &world.lot.dbVt) ctx.Fail("seed %u side %d: world DB not kept", seed, side);
            if (graph->mObjects != static_cast<void *>(&world.lot.moduleVt)) ctx.Fail("seed %u side %d: module changed", seed, side);
            if (side == 0) {
                for (const Graph::RoomNode &node : graph->mNodes) {
                    edges += node.mEdges.size();
                    for (const Graph::RoomEdge &edge : node.mEdges) portalEdges += edge.mPortalObjectId != 0;
                }
            }
            Destroy(graph, 1);
        }
        ++ctx.cases;
        if (logs[0] != logs[1]) ctx.Fail("seed %u: calls differ (%zu vs %zu words)", seed, logs[0].size(), logs[1].size());
        if (words[0] != words[1]) ctx.Fail("seed %u: graphs differ (%zu vs %zu words)", seed, words[0].size(), words[1].size());
        if (heap[0] != heap[1])
            ctx.Fail("seed %u: heap use differs (%lld vs %lld blocks)", seed, heap[0].blocks, heap[1].blocks);
    }
    gLot = nullptr;
    if (edges - portalEdges < 3000 || portalEdges < 3000)
        ctx.Fail("only %zu edges, %zu of them portals: the fixture no longer builds graphs", edges, portalEdges);
}

DIFF_TEST(RoomConnectivityGraph_DeletingDestructor, 0x422890)
{
    Allocators allocators;
    for (uint32_t seed = 0; seed < 400; ++seed) {
        const uint32_t flags = seed % 4 | (seed << 8 & 0xff00); // only bit 0 frees
        Heap heap[2];
        uint32_t tables[2][2]{};
        for (int side = 0; side < 2; ++side) {
            Graph *const graph = NewGraph(side == 0, nullptr);
            Fill(*graph, seed);
            void *result = nullptr;
            heap[side] = Counting([&] { result = Destroy(graph, flags); });
            if (result != graph) ctx.Fail("seed %u side %d: answers another object", seed, side);
            if ((flags & 1) == 0) {
                tables[side][0] = shape::Word(graph, 0);
                tables[side][1] = shape::Word(graph, 4);
                ::operator delete(graph, sizeof(Graph));
            }
        }
        ++ctx.cases;
        if (heap[0] != heap[1])
            ctx.Fail("seed %u: heap use differs (%lld vs %lld blocks)", seed, heap[0].blocks, heap[1].blocks);
        for (int face = 0; face < 2; ++face)
            if (!vtpair::Same(tables[0][face], tables[1][face])) ctx.Fail("seed %u: face %d left another table", seed, face);
    }
}

// A graph rebuilt by either side, then dropped by either side: through Release as its owner does, or by its destructor.
DIFF_TEST(RoomConnectivityGraph_Lifetime, 0x422890)
{
    Allocators allocators;
    Tables tables;
    ScopedGlobal<void *> db(ts2_rva_10cc45c);
    for (uint32_t seed = 0; seed < 100; ++seed) {
        World world(tables, seed);
        gLot = &world.lot;
        db.slot = &world.lot.dbVt;
        for (int route = 0; route < 8; ++route) {
            const bool originalBuilds = (route & 1) != 0, originalDrops = (route & 2) != 0, releases = (route & 4) != 0;
            world.Reset();
            const Heap heap = Counting([&] {
                // The portals that leave the group free its nodes: count a group of this life's own.
                ObjectGroup own(world.group);
                world.lot.portals = &own;
                Graph *const graph = NewGraph(originalBuilds, &world.lot.moduleVt);
                CallSlot(graph, 2);
                CallSlot(graph, 2);

                Graph *const probe = NewGraph(originalDrops, nullptr); // the dropping side's tables
                std::memcpy(static_cast<void *>(graph), probe, 8);     // both vtables; the counts follow at +8
                Destroy(probe, 1);
                auto *const counted = static_cast<cRZUnknown *>(graph);
                if (releases) {
                    counted->AddRef();
                    counted->AddRef();
                    if (counted->Release() != 1) ctx.Fail("seed %u route %d: dropped early", seed, route);
                    if (counted->Release() != 0) ctx.Fail("seed %u route %d: not dropped", seed, route);
                } else {
                    Destroy(graph, 1);
                }
                world.lot.portals = &world.group;
            });
            ++ctx.cases;
            if (heap.blocks != 0 || heap.bytes != 0)
                ctx.Fail("seed %u route %d: %lld blocks, %lld bytes left", seed, route, heap.blocks, heap.bytes);
            for (const auto &portal : world.portals)
                if (portal->refs != 2) ctx.Fail("seed %u route %d: portal %u has %d references", seed, route, portal->id, portal->refs);
        }
    }
    gLot = nullptr;
}

// What the hook rows install, as the game's own graphs reach it: the game's table with our replacements in it.
DIFF_TEST(RoomConnectivityGraph_HookRows, 0x422890)
{
    using Deleting = void *(__thiscall *)(void *, uint32_t);
    Allocators allocators;
    Tables tables;
    ScopedGlobal<void *> db(ts2_rva_10cc45c);
    hookedtable::HookedTable hooked(Graph::kOriginalVTable, 3);
    const HookSpec *const row = hookedtable::HookAt(0x422890);
    if (hooked.hooked != 3 || !row) return ctx.Fail("%zu of 3 slots hooked, destructor %d", hooked.hooked, row != nullptr);
    const Deleting deleting[2] = {ctx.Original<Deleting>(0x422890), reinterpret_cast<Deleting>(row->replacement)};

    for (uint32_t seed = 0; seed < 400; ++seed) {
        World world(tables, seed);
        gLot = &world.lot;
        db.slot = &world.lot.dbVt;
        const uint32_t flags = seed % 4 | (seed << 8 & 0xff00); // only bit 0 frees
        Log rebuilt[2], cleared[2];
        Heap clearing[2], dropping[2];
        for (int side = 0; side < 2; ++side) {
            world.Reset();
            Graph *const graph = NewGraph(true, &world.lot.moduleVt);
            if (side == 1) shape::VTableAt(graph, 0) = hooked.slots.data();
            CallSlot(graph, 2);
            rebuilt[side] = Words(*graph);
            clearing[side] = Counting([&] { CallSlot(graph, 1); });
            cleared[side] = Words(*graph);
            CallSlot(graph, 2);

            void *result = nullptr;
            dropping[side] = Counting([&] { result = deleting[side](graph, flags); });
            if (result != graph) ctx.Fail("seed %u side %d: answers another object", seed, side);
            if ((flags & 1) == 0) ::operator delete(graph, sizeof(Graph));
        }
        ++ctx.cases;
        if (rebuilt[0] != rebuilt[1]) ctx.Fail("seed %u: rebuilt graphs differ", seed);
        if (cleared[0] != cleared[1]) ctx.Fail("seed %u: cleared graphs differ", seed);
        if (clearing[0] != clearing[1]) ctx.Fail("seed %u: heap use of Clear differs", seed);
        if (dropping[0] != dropping[1])
            ctx.Fail("seed %u: heap use of the destructor differs (%lld vs %lld blocks)", seed, dropping[0].blocks,
                     dropping[1].blocks);
    }
    gLot = nullptr;
}

// ============================================================================
// cEdithObjectModule slot 32 and cEdithMTObject slot 232
// ============================================================================

DIFF_TEST(EdithObjectModule_GetObjectGroup, 0x427e50)
{
    using GetGroup = void *(__thiscall *)(void *, uint32_t);
    const auto orig = ctx.Original<GetGroup>(0x427e50);
    const HookSpec *const row = hookedtable::HookAt(0x427e50);
    if (!row) return ctx.Fail("not hooked");
    std::vector<uint32_t> words(sizeof(cEdithObjectModule) / 4);
    for (uint32_t i = 0; i < words.size(); ++i) words[i] = 0x51000000u + i * 0x1000; // every word its own value
    auto *const module = reinterpret_cast<cEdithObjectModule *>(words.data());
    for (uint32_t group = 0; group < 57; ++group) {
        ++ctx.cases;
        if (orig(module, group) != module->cEdithObjectModule::GetObjectGroup(group)) ctx.Fail("group %u: another set", group);
        if (orig(module, group) != reinterpret_cast<GetGroup>(row->replacement)(module, group))
            ctx.Fail("group %u: the hook row gives another set", group);
    }
}

struct Part {
    alignas(cEdithMTObject) uint8_t memory[sizeof(cEdithMTObject)]{};
    uint32_t objectId = 0;
    cEdithMTObject *Object() { return reinterpret_cast<cEdithMTObject *>(memory); }
};
constexpr size_t kFaceOffset = 0x2f0; // the cIEdithMTObject face in a part
Part *gParts = nullptr; // three
uint32_t PartIndex(const void *object)
{
    return static_cast<uint32_t>((static_cast<const uint8_t *>(object) - gParts[0].memory) / sizeof(Part));
}
uint32_t __fastcall Part_ObjectId(void *self, void *)
{
    Note(0x62f, PartIndex(self));
    return gParts[PartIndex(self)].objectId;
}
uint32_t __fastcall Part_AppendLinks(void *self, void *, uint32_t links, uint32_t ownerId)
{
    Note(0x75d, PartIndex(self), links, ownerId);
    return links ^ 0x5a5a1234u;
}
void *__fastcall Face_Object(void *self, void *)
{
    Note(0x80c, PartIndex(self));
    return static_cast<cEdithMTObject *>(static_cast<cIEdithMTObject *>(self));
}

DIFF_TEST(EdithMTObject_AppendRoomPortalLinks, 0x548630)
{
    using AppendLinks = uint32_t(__thiscall *)(void *, uint32_t);
    const auto orig = ctx.Original<AppendLinks>(0x548630);
    const HookSpec *const row = hookedtable::HookAt(0x548630);
    if (!row) return ctx.Fail("not hooked");
    const auto hooked = reinterpret_cast<AppendLinks>(row->replacement);
    void *objectVt[350]{}, *faceVt[13]{};
    Slot(objectVt, 47, &Part_ObjectId);
    Slot(objectVt, 349, &Part_AppendLinks);
    Slot(faceVt, 6, ctx.Original<void *(__thiscall *)(void *)>(0x547520)); // the lead part's face
    Slot(faceVt, 12, &Face_Object);

    const auto parts = std::make_unique<Part[]>(3);
    gParts = parts.get();
    for (int i = 0; i < 3; ++i) {
        shape::VTableAt(parts[i].memory, 0) = objectVt;
        shape::VTableAt(parts[i].memory, kFaceOffset) = faceVt;
    }
    std::mt19937 rng(0x548630u);
    for (uint32_t seed = 0; seed < 200; ++seed) {
        for (int i = 0; i < 3; ++i) parts[i].objectId = rng();
        const uint32_t self = Pick(rng, 3), lead = Pick(rng, 4); // 3: none, this is the lead part
        parts[self].Object()->mHost = lead < 3 ? static_cast<cIEdithMTObject *>(parts[lead].Object()) : nullptr;
        const uint32_t links = rng();

        Log logs[3]; // the original, ours, and what the hook row installs
        uint32_t results[3]{};
        for (int side = 0; side < 3; ++side) {
            gLog = &logs[side];
            cEdithMTObject *const object = parts[self].Object();
            results[side] = side == 0   ? orig(object, links)
                            : side == 1 ? object->cEdithMTObject::UnidentifiedSlot232(links)
                                        : hooked(object, links);
            gLog = nullptr;
        }
        ++ctx.cases;
        for (int side = 1; side < 3; ++side) {
            if (logs[0] != logs[side]) ctx.Fail("seed %u side %d: calls differ", seed, side);
            if (results[0] != results[side])
                ctx.Fail("seed %u side %d: %08x vs %08x", seed, side, results[0], results[side]);
        }
    }
    gParts = nullptr;
}

} // namespace
