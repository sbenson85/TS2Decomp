// Differential tests for working a locked object out (src/cas/cTSCASLockedObjectBuilder.cpp): Build 0xcff2e0 and its steps, the
// mask's points 0xcfe760, the mesh's own 0xd005e0 and the subsets that count 0xb5b730. The world is
// cas_locked_object_world.h's, built twice from one seed. Compared: every field of the data (positions and normals by their
// bits), what the fakes were asked and in which order, the references left on them, and that no block is left behind.
//
// Not compared: the blocks taken on the way. The original's Build keeps nine containers of the allocator service (six of them
// locals it hands to 0xd005e0 at 0xcff819), ours fewer.
//
// Narrowings:
// - 0xd005e0: the original also fills four containers of its caller's (the points and flags by id 0xd00ef5 and 0xd012cc, the
//   ids in order, the numbers by id 0xd01392). They are given to it, empty as Build's are, and not compared: Build only
//   destroys them, and ours has none.
// - 0xcff2e0: the persist system is in its cell. The original fetches it even when there is nothing to look up (0xcff325),
//   ours only when there is; the getter's own test is tests/cas_body_part_system_part_mesh.cpp's.
#include "cas_locked_object_world.h"

#include "sg/cShape.h"

namespace {

using namespace casdata;
using namespace nTSCASCore;
using lockedfx::EnterLocked;
using lockedfx::LockedWorld;
using nGZSceneGraph::cIShape;

void LogMaskPoints(const MaskPointMap &points)
{
    Ev(uint32_t(points.size()));
    for (const auto &[id, point] : points) {
        Ev(id);
        for (const float value : point.mXyz) Ev(std::bit_cast<uint32_t>(value));
    }
}

// The object of one side, holding something from before when `isUsed`.
struct Data {
    cTSCASLockedObjectData *object;
    Data(difftest::Context &ctx, int side, std::mt19937 &rng, bool isUsed) : object(Make(ctx, side))
    {
        if (isUsed) Fill(object, rng);
        object->mCategory = object->mSubtype = 7;
        object->mRefCount = 1;
        object->mWornBy = lockedfx::SomeKey(rng);
    }
    Data(const Data &) = delete;
    ~Data() { CallSlot<uint32_t>(object, 2); }
};

} // namespace

DIFF_TEST(CASLockedObjectBuild_Build, 0xcff2e0)
{
    using BuildFn = void(__thiscall *)(void *, const PartMeshEntry *, const MeshOverlayVector *);
    const auto original = ctx.Original<BuildFn>(0xcff2e0);
    Heap heap(ctx);
    int anchored = 0, onVertices = 0, onNormals = 0, nearPoints = 0;
    for (uint32_t seed = 0; seed < 6000; ++seed) {
        Compare(ctx, "Build", seed, [&](int side) {
            LockedWorld world(ctx, side, seed);
            std::mt19937 rng(seed);
            Data data(ctx, side, rng, rng() % 3 == 0);
            PartMeshEntry part;
            lockedfx::FillPart(part, rng);
            const MeshOverlayVector worn = world.Worn(rng);
            {
                const EnterLocked enter(world);
                if (side) data.object->Build(part, worn);
                else original(data.object, &part, &worn);
                world.LogAll();
            }
            LogLocked(data.object, side);
            if (side) return;
            anchored += !data.object->mAnchors.empty();
            for (const LockedPointAnchor &anchor : data.object->mAnchors) {
                onVertices += anchor.mKind == kAnchorOnVertex;
                onNormals += anchor.mKind == kAnchorOnVertexNormal;
                nearPoints += anchor.mKind == kAnchorNearPoint;
            }
        });
    }
    if (anchored < 1000 || onVertices < 1000 || onNormals < 100 || nearPoints < 1000)
        ctx.Fail("%d objects with anchors, %d on vertices, %d with their normals, %d near points", anchored, onVertices, onNormals,
                 nearPoints);
}

DIFF_TEST(CASLockedObjectBuild_CollectMaskPoints, 0xcfe760)
{
    using Collect = bool(__thiscall *)(const void *, const cGZPersistResourceKey *, MaskPointMap *);
    const auto original = ctx.Original<Collect>(0xcfe760);
    Heap heap(ctx);
    int found = 0;
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        Compare(ctx, "CollectMaskPoints", seed, [&](int side) {
            LockedWorld world(ctx, side, seed);
            std::mt19937 rng(seed);
            Data data(ctx, side, rng, false);
            MaskPointMap points;
            {
                const EnterLocked enter(world);
                for (const cGZPersistResourceKey &key : {world.overlays[0].mask, world.worn.key}) { // the second adds to the first
                    Ev(side ? data.object->CollectMaskPoints(key, &points) : original(data.object, &key, &points));
                    LogMaskPoints(points);
                }
                world.LogAll();
            }
            if (!side) found += !points.empty();
        });
    }
    if (found < 1500) ctx.Fail("only %d masks had points", found);
}

DIFF_TEST(CASLockedObjectBuild_CollectPoints, 0xd005e0)
{
    using PointMap = MaskPointMap;
    using FlagMap = std::map<uint32_t, bool, std::less<uint32_t>, CasAlloc<std::pair<const uint32_t, bool>>>;
    using NumberMap = std::map<uint32_t, uint32_t, std::less<uint32_t>, CasAlloc<std::pair<const uint32_t, uint32_t>>>;
    using Collect = bool(__thiscall *)(void *, void *shape, const MaskPointMap *, PointMap *, FlagMap *, IdVector *, NumberMap *,
                                       PointFlags *, void *links, PartPointVector *normals);
    const auto original = ctx.Original<Collect>(0xd005e0);
    Heap heap(ctx);
    int found = 0, partly = 0;
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        Compare(ctx, "CollectPoints", seed, [&](int side) {
            LockedWorld world(ctx, side, seed);
            std::mt19937 rng(seed);
            Data data(ctx, side, rng, false);
            MaskPointMap mask;
            for (uint32_t n = rng() % 3 == 0 ? 0 : 1 + rng() % 24; n > 0; --n) mask[rng()] = lockedfx::SomePoint(rng);
            PointFlags follows;
            PartPointVector normals;
            const bool wantsNormals = rng() % 4 != 0;
            {
                const EnterLocked enter(world);
                if (side) {
                    auto *const shape = reinterpret_cast<cIShape *>(&world.worn);
                    Ev(data.object->CollectPoints(shape, mask, &follows, wantsNormals ? &normals : nullptr));
                } else {
                    PointMap points;
                    FlagMap flags;
                    IdVector order;
                    NumberMap numbers;
                    Ev(original(data.object, &world.worn, &mask, &points, &flags, &order, &numbers, &follows, &data.object->mLinks,
                                wantsNormals ? &normals : nullptr));
                }
                world.LogAll();
            }
            Ev(uint32_t(follows.size()));
            for (const bool point : follows) Ev(point);
            LogPoints(normals);
            LogLocked(data.object, side);
            if (side) return;
            found += !follows.empty();
            partly += std::find(follows.begin(), follows.end(), true) != follows.end() &&
                      std::find(follows.begin(), follows.end(), false) != follows.end();
        });
    }
    if (found < 2000 || partly < 600) ctx.Fail("%d shapes had points, %d some that follow and some that don't", found, partly);
}

DIFF_TEST(CASLockedObjectBuild_IsAnchorSubset, 0xb5b730)
{
    const auto original = ctx.Original<bool(__cdecl *)(uint32_t, uint32_t, const cRZString *)>(0xb5b730);
    static constexpr const char *kNames[] = {"teeth", "tongue", "teethtongue", "eyel",  "eyer", "leye", "reye",   "face", "",
                                             "Teeth", "TONGUE", "TeethTongue", "eyeL",  "EyeR", "lEYE", "Reye",   "eye",  "teet",
                                             "teeth ", "eyels", "tonguetie",   "ateeth", "eyex", "lteeth"};
    for (const uint32_t species : {1u, 2u, 4u, 8u, 0u, 0x80000001u}) {
        for (const uint32_t parts : {2u, 1u, 0u, 3u, 8u, 0x80000002u}) {
            for (const char *const name : kNames) {
                const cRZString subset(name);
                ++ctx.cases;
                const bool a = original(species, parts, &subset), b = IsAnchorSubset(species, parts, &subset);
                if (a != b) ctx.Fail("species %x, parts %x, '%s': %d, ours %d", species, parts, name, a, b);
            }
        }
    }
}

DIFF_TEST(CASLockedObjectBuild_Clear, 0xcfebf0)
{
    const auto original = ctx.Original<void(__thiscall *)(void *)>(0xcfebf0);
    Heap heap(ctx);
    for (uint32_t seed = 0; seed < 200; ++seed) {
        Compare(ctx, "Clear", seed, [&](int side) {
            std::mt19937 rng(seed);
            Data data(ctx, side, rng, true);
            for (int i = 0; i < 2; ++i) { // the second time there is nothing left
                if (side) data.object->Clear();
                else original(data.object);
                LogLocked(data.object, side);
            }
        });
    }
}
