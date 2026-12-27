// Differential test of nGZSceneGraph::cBonePartitioner (lane 261127z, scenegraph; src/sg/cBonePartitioner.h).
//
//   SG_BonePartitioner   per seed one partitioner on each side (the original's constructor 0xa8b690 on a poisoned
//       block, or ours), with a bone limit of 60 (the game's) or a small one (0 to 9, so partitions open often and the
//       limit test `most <= bones + new` meets its boundary). Influences are added (0xa8fc60) for random vertices
//       (up to 130 vertices, up to 200 bones so one group covers more than 60; bones near the vertex's place or
//       anywhere; a bone added twice to a vertex with another weight; weights of any size, some equal), the highest
//       vertex always among them; then triangles (0xa8fc30) of 1 to 5 vertices (mostly 3, some repeating a vertex),
//       now and then one with bones or the placed flag already set (copied as given). Partition (0xa8f440) runs once,
//       sometimes twice (the second time on placed triangles, so the old partitions are cleared). Small bone ranges
//       give ties in the fewest-new-bones choice.
//       Noted after each run: the whole object (the limit; every triangle's vertices, bone weights and flag; every
//       partition's triangles, both bone maps, the vertex map and list; every influence map), no capacities or
//       addresses; then per partition the accessors BoneCount 0xa8f300, GetPartition 0xa8f320 (as a partition number),
//       VertexCount 0xa8f330, LocalBone 0xa8f350 for each bone it has, PartitionVertex 0xa8f3a0, the partition's Vertex
//       0xa90bf0 and VertexInfluences 0xa8f3c0 (as a vertex number) for each local vertex. At the end the object is
//       destroyed (the original's members by the original tidies 0xa8bb80 / 0xa8bc00 / 0xa90e90, which SplitByBones
//       runs inline as its destructor; ours by its destructor) and the heap counted.
//
// Narrowed: LocalBone of a bone the partition lacks reads the map head's unset value in the original (no result the
// original determines), so only bones it has are asked. A vertex past the influence vector, and Partition on no
// triangles, read past the end or through null in the original (ORIGINAL-BUG in the source); SplitByBones never asks
// for either (it adds an influence for every vertex an alias names and a triangle only from the group's indices), so
// neither is run.
#include "difftest.h"
#include "heap_poison.h"

#include "sg/cBonePartitioner.h"

#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <vector>

using nGZSceneGraph::cBonePartitioner;
using Triangle = cBonePartitioner::Triangle;
using BonePartition = cBonePartitioner::BonePartition;

namespace {

using CtorFn = void *(__thiscall *)(void *, uint32_t);
using AddInfluenceFn = void(__thiscall *)(void *, uint32_t, uint32_t, float);
using AddTriangleFn = void(__thiscall *)(void *, const Triangle *);
using PartitionFn = void(__thiscall *)(void *);
using CountFn = uint32_t(__thiscall *)(const void *, uint32_t);
using GetPartitionFn = const BonePartition *(__thiscall *)(const void *, uint32_t);
using LocalBoneFn = uint32_t(__thiscall *)(const void *, uint32_t, uint32_t);
using InfluencesFn = const std::map<uint16_t, float> *(__thiscall *)(const void *, uint32_t, uint32_t);
using VertexFn = uint32_t(__thiscall *)(const void *, uint32_t);
using TidyFn = void(__thiscall *)(void *);

constexpr uint8_t kPoison = 0xc7;

using Log = std::vector<uint32_t>;

bool CompareLogs(difftest::Context &ctx, const char *what, uint32_t seed, const Log &original, const Log &ours)
{
    if (original == ours) return true;
    size_t at = 0;
    while (at < original.size() && at < ours.size() && original[at] == ours[at]) ++at;
    ctx.Fail("%s seed %u: logs differ at word %u of %u / %u: original 0x%08x, ours 0x%08x", what, seed,
             static_cast<unsigned>(at), static_cast<unsigned>(original.size()), static_cast<unsigned>(ours.size()),
             at < original.size() ? original[at] : 0u, at < ours.size() ? ours[at] : 0u);
    return false;
}

uint32_t Bits(float f)
{
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}

void NoteWeights(Log &log, const std::map<uint16_t, float> &weights)
{
    log.push_back(0x3e1u);
    log.push_back(static_cast<uint32_t>(weights.size()));
    for (const auto &w : weights) {
        log.push_back(w.first);
        log.push_back(Bits(w.second));
    }
}

void NoteTriangle(Log &log, const Triangle &t)
{
    log.push_back(0x7a1u);
    log.push_back(static_cast<uint32_t>(t.mVertices.size()));
    for (uint16_t v : t.mVertices) log.push_back(v);
    NoteWeights(log, t.mBones);
    log.push_back(*reinterpret_cast<const uint8_t *>(&t.mPlaced)); // the byte as stored
}

template <class Map> void NoteMap(Log &log, const Map &m)
{
    log.push_back(0x3a9u);
    log.push_back(static_cast<uint32_t>(m.size()));
    for (const auto &e : m) {
        log.push_back(e.first);
        log.push_back(e.second);
    }
}

void NoteObject(Log &log, const cBonePartitioner &p)
{
    log.push_back(0x0b1ec7u);
    log.push_back(p.mMostBones);
    log.push_back(static_cast<uint32_t>(p.mTriangles.size()));
    for (const Triangle &t : p.mTriangles) NoteTriangle(log, t);
    log.push_back(static_cast<uint32_t>(p.mPartitions.size()));
    for (const BonePartition &part : p.mPartitions) {
        log.push_back(0x9a27u);
        log.push_back(static_cast<uint32_t>(part.mTriangles.size()));
        for (const Triangle &t : part.mTriangles) NoteTriangle(log, t);
        NoteMap(log, part.mLocalBones);
        log.push_back(static_cast<uint32_t>(part.mBones.size()));
        for (uint16_t b : part.mBones) log.push_back(b);
        NoteMap(log, part.mLocalVertices);
        log.push_back(static_cast<uint32_t>(part.mVertices.size()));
        for (uint16_t v : part.mVertices) log.push_back(v);
    }
    log.push_back(static_cast<uint32_t>(p.mInfluences.size()));
    for (const auto &m : p.mInfluences) NoteWeights(log, m);
}

void NoteAccessors(difftest::Context &ctx, Log &log, bool original, const cBonePartitioner &p)
{
    const uint32_t count = static_cast<uint32_t>(p.mPartitions.size());
    for (uint32_t i = 0; i < count; ++i) {
        const BonePartition &part = p.mPartitions[i];
        log.push_back(0xacce55u);
        log.push_back(original ? ctx.Original<CountFn>(0xa8f300)(&p, i) : p.BoneCount(i));
        const BonePartition *got = original ? ctx.Original<GetPartitionFn>(0xa8f320)(&p, i) : p.GetPartition(i);
        log.push_back(static_cast<uint32_t>(got - p.mPartitions.data()));
        log.push_back(original ? ctx.Original<CountFn>(0xa8f330)(&p, i) : p.VertexCount(i));
        for (const auto &b : part.mLocalBones) {
            // A u16 result: the low half of eax.
            log.push_back(0xffffu & (original ? ctx.Original<LocalBoneFn>(0xa8f350)(&p, i, b.first)
                                              : p.LocalBone(i, b.first)));
        }
        for (uint32_t local = 0; local < part.mVertices.size(); ++local) {
            log.push_back(0xffffu & (original ? ctx.Original<LocalBoneFn>(0xa8f3a0)(&p, i, local)
                                              : p.PartitionVertex(i, static_cast<uint16_t>(local))));
            log.push_back(0xffffu & (original ? ctx.Original<VertexFn>(0xa90bf0)(&part, local)
                                              : part.Vertex(static_cast<uint16_t>(local))));
            const std::map<uint16_t, float> *inf = original ? ctx.Original<InfluencesFn>(0xa8f3c0)(&p, i, local)
                                                            : p.VertexInfluences(i, static_cast<uint16_t>(local));
            log.push_back(static_cast<uint32_t>(inf - p.mInfluences.data()));
        }
    }
}

float Weight(std::mt19937 &rng)
{
    switch (rng() % 6) {
    case 0: return 0.25f;
    case 1: return 0.5f;
    case 2: return static_cast<float>(rng() % 1000) / 1000.0f;
    case 3: return static_cast<float>(rng() % 7) * 0.1f + 0.05f;
    default: return static_cast<float>(rng() % 100000) / 99991.0f;
    }
}

struct Plan {
    uint32_t most = 60;
    struct Influence { uint16_t vertex, bone; float weight; };
    std::vector<Influence> influences;
    std::vector<Triangle> triangles;
    bool twice = false;
};

Plan MakePlan(uint32_t seed)
{
    std::mt19937 rng(seed);
    Plan plan;
    plan.most = rng() % 3 == 0 ? rng() % 10 : 60;
    const uint32_t vertices = 1 + rng() % 130;
    const uint32_t bones = 1 + (rng() % 4 == 0 ? rng() % 8 : rng() % 200);
    const uint32_t spread = 1 + rng() % 12;
    const bool local = rng() % 4 != 0;
    for (uint32_t v = 0; v < vertices; ++v) {
        if (v + 1 != vertices && rng() % 10 == 0) continue; // a vertex with no influence (the highest always has one)
        const uint32_t n = 1 + rng() % 4;
        for (uint32_t k = 0; k < n; ++k) {
            uint32_t bone = local ? (v * bones / vertices + rng() % spread) % bones : rng() % bones;
            plan.influences.push_back({static_cast<uint16_t>(v), static_cast<uint16_t>(bone), Weight(rng)});
            if (rng() % 8 == 0) // the same bone again, another weight
                plan.influences.push_back({static_cast<uint16_t>(v), static_cast<uint16_t>(bone), Weight(rng)});
        }
    }
    // Shuffle the order the influences arrive in a little (vertices out of order grow the vector in steps).
    for (size_t i = 0; i + 1 < plan.influences.size(); ++i)
        if (rng() % 5 == 0) std::swap(plan.influences[i], plan.influences[i + 1 + rng() % (plan.influences.size() - i - 1)]);
    const uint32_t triangles = 1 + rng() % 90;
    for (uint32_t t = 0; t < triangles; ++t) {
        Triangle tri;
        const uint32_t r = rng() % 10;
        const uint32_t size = r < 7 ? 3 : 1 + rng() % 5;
        const uint32_t base = rng() % vertices;
        for (uint32_t k = 0; k < size; ++k) {
            uint32_t v = rng() % 3 == 0 ? rng() % vertices : (base + rng() % 6) % vertices;
            tri.mVertices.push_back(static_cast<uint16_t>(v));
        }
        if (rng() % 25 == 0) tri.mBones.emplace(static_cast<uint16_t>(rng() % bones), Weight(rng));
        if (rng() % 40 == 0) tri.mPlaced = true;
        plan.triangles.push_back(tri);
    }
    plan.twice = rng() % 12 == 0;
    return plan;
}

void Run(difftest::Context &ctx, bool original, const Plan &plan, Log &log)
{
    difftest::AllocationCounter counter;
    void *block = ::operator new(sizeof(cBonePartitioner));
    std::memset(block, kPoison, sizeof(cBonePartitioner));
    cBonePartitioner *p = original ? static_cast<cBonePartitioner *>(ctx.Original<CtorFn>(0xa8b690)(block, plan.most))
                                   : new (block) cBonePartitioner(plan.most);
    log.push_back(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p) - reinterpret_cast<uintptr_t>(block)));
    NoteObject(log, *p);
    for (const auto &inf : plan.influences) {
        // The vertex and bone words carry junk above their low halves: only the low halves count.
        if (original)
            ctx.Original<AddInfluenceFn>(0xa8fc60)(p, 0xabcd0000u | inf.vertex, 0x12340000u | inf.bone, inf.weight);
        else
            p->AddInfluence(inf.vertex, inf.bone, inf.weight);
    }
    for (const Triangle &t : plan.triangles) {
        if (original)
            ctx.Original<AddTriangleFn>(0xa8fc30)(p, &t);
        else
            p->AddTriangle(t);
    }
    NoteObject(log, *p);
    for (int pass = 0; pass < (plan.twice ? 2 : 1); ++pass) {
        if (original)
            ctx.Original<PartitionFn>(0xa8f440)(p);
        else
            p->Partition();
        NoteObject(log, *p);
        NoteAccessors(ctx, log, original, *p);
    }
    if (original) {
        auto *bytes = static_cast<uint8_t *>(block);
        ctx.Original<TidyFn>(0xa8bb80)(bytes + 0x1c);
        ctx.Original<TidyFn>(0xa8bc00)(bytes + 0x10);
        ctx.Original<TidyFn>(0xa90e90)(bytes + 0x04);
    } else {
        p->~cBonePartitioner();
    }
    ::operator delete(block);
    counter.Stop();
    log.push_back(0x4ea9u);
    log.push_back(static_cast<uint32_t>(counter.Blocks()));
    log.push_back(static_cast<uint32_t>(counter.Bytes()));
}

} // namespace

// Verifies: cBonePartitioner's constructor 0xa8b690, AddInfluence 0xa8fc60, AddTriangle 0xa8fc30, Partition 0xa8f440
// with GatherTriangleBones 0xa8c9d0, BuildPartitions 0xa8cb70, OpenPartition 0xa8f410, PlaceFreeTriangles 0xa8fb90,
// PlaceCheapestTriangle 0xa8f710, PlaceTriangle 0xa8f7a0 and CountNewBones 0xa8fd20, the accessors 0xa8f300, 0xa8f320,
// 0xa8f330, 0xa8f350, 0xa8f3a0, 0xa8f3c0 and BonePartition::Vertex 0xa90bf0.
DIFF_TEST(SG_BonePartitioner, 0xa8f440)
{
    heappoison::Scope poison(ctx, kPoison);
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        const Plan plan = MakePlan(seed);
        Log original, ours;
        Run(ctx, true, plan, original);
        Run(ctx, false, plan, ours);
        ++ctx.cases;
        if (!CompareLogs(ctx, "partitioner", seed, original, ours)) return;
    }
}
