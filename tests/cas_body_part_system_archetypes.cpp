// Differential tests for the archetypes (src/cas/cTSCASBodyPartSystemArchetypes.cpp, lane 261224s): named shapes of a part, kept in
// the system's table for its age and made from the skin catalog's entries the first time.
//
// The shapes are real cGeometryDataContainers; the archetypes are in an ArchetypeTable, as in the system (+0x54), with something in
// every field from before. GetOrLoadArchetype runs for real down to the shapes' points, the filter, the names and the bone lists'
// reader; the meshes (GetOrLoadPartMesh, verified elsewhere) are the test's, and the skin catalog, the persist system, the catalog's
// entries, their shapes and the bone lists are fakes that log what is asked of them.
//
// Compared: the whole table (its trees too), every service block's size and order, the net count of heap blocks and the references
// left on everything. The tables are erased by the image (0xcdc280) or by our destructor, taking turns.
//
// Narrowing (GetOrLoadArchetype): the first bone of each skeleton has a translation and a rotation. CollectBoneAdjusts (0xcebca0)
// gives a bone without one what was read before it, for the first bone whatever was on the stack.
#include "cas/cTSCASBodyPartSystemResources.h"
#include "cas/cTSCASBodyPartSystemVertexMaps.h"
#include "cas_part_shapes.h"
#include "hook/hooks.h"

#include <iterator>
#include <optional>

using namespace partmesh;

namespace {

// Something in every field from the last time.
void FillArchetype(uint32_t seed, Archetype &archetype)
{
    Rng rng(seed);
    archetype.mName.mString = "an archetype whose name is longer than the short strings hold";
    for (uint32_t *word : {&archetype.mKind, &archetype.mKey, &archetype.mId, &archetype.mPartId}) *word = rng() % 8;
    archetype.mImported = uint8_t(rng());
    archetype.mHasVertexIdElement = uint8_t(rng());
    for (uint32_t *word : {&archetype.mTotalIndices, &archetype.mNonZeroVertexIds, &archetype.mMatchedVertexIds}) *word = rng();
    archetype.mPoints.resize(rng() % 8);
    for (PartPoint &point : archetype.mPoints)
        for (float &value : point.mXyz) value = SomeFloat(rng);
    BuildBones(rng, archetype.mBones);
}

void AddArchetype(Dump &dump, const Archetype &archetype)
{
    dump.Text("name", archetype.mName);
    dump.Words("the part", &archetype.mKind, 0x10);
    dump.Part("flags") = {archetype.mImported, archetype.mHasVertexIdElement};
    dump.Words("counts", &archetype.mTotalIndices, 0xc);
    dump.Part("points") = {uint32_t(archetype.mPoints.size()), uint32_t(archetype.mPoints.capacity())};
    dump.Words("their values", archetype.mPoints.data(), archetype.mPoints.size() * sizeof(PartPoint));
    AddBones(dump, "archetype's bones", archetype.mBones);
}

void AddTable(Dump &dump, const ArchetypeTable &table, const Archetype *result)
{
    AddTree(dump, "names", table);
    for (const auto &[name, parts] : table) {
        dump.Text("a name", name.mText);
        AddTree(dump, "parts", parts);
        for (const auto &[part, levels] : parts) {
            AddTree(dump, "levels", levels);
            for (const auto &[level, archetype] : levels) {
                dump.Part("at") = {part, level, &archetype == result};
                AddArchetype(dump, archetype);
            }
        }
    }
}

// How many of the archetype's points are not the mesh's own.
int PointsMoved(const Archetype &archetype, const PartMeshEntry &mesh)
{
    int moved = 0;
    size_t next = 0;
    for (const PartMeshGroup &group : mesh.mGroups) {
        for (const PartMeshVertex &vertex : group) {
            moved += std::memcmp(archetype.mPoints[next].mXyz, vertex.mPosition, 12) != 0;
            next += 2;
        }
    }
    return moved;
}

template <auto Ours> void CompareLoads(difftest::Context &ctx, uint32_t rva, int runs)
{
    using Load = void(__thiscall *)(void *, Archetype *, const PartMeshEntry *, cIGeometryDataContainer *);
    const Load original = ctx.Original<Load>(rva);
    LoggedAllocator allocator(ctx);
    Rng rng(rva);
    World world(1);
    System system(1);
    const size_t own = LoggedAllocator::live.size(); // the system's
    int empty = 0, moved = 0, still = 0, unmatched = 0;
    for (int run = 0; run < runs; ++run) {
        const uint32_t shapeSeed = rng(), meshSeed = rng(), archetypeSeed = rng();
        Dump dumps[2];
        for (int version = 0; version < 2; ++version) {
            cIGeometryDataContainer *const shape = BuildShape(shapeSeed, true);
            {
                PartMeshEntry mesh;
                BuildMeshWithBones(meshSeed, mesh);
                FillNormals(meshSeed + 1, mesh);
                Archetype archetype;
                FillArchetype(archetypeSeed, archetype);
                Run(world, dumps[version], [&] {
                    if (version == 0) original(system.Get(), &archetype, &mesh, shape);
                    else Ours(&archetype, mesh, shape);
                });
                dumps[version].Part("the shape's references") = {RefsOf(shape)};
                AddArchetype(dumps[version], archetype);
                AddEntry(dumps[version], mesh, nullptr);
                if (version == 0) {
                    const int changed = PointsMoved(archetype, mesh);
                    empty += archetype.mPoints.empty();
                    moved += changed;
                    still += int(archetype.mPoints.size() / 2) - changed;
                    unmatched += archetype.mMatchedVertexIds < archetype.mNonZeroVertexIds;
                }
            }
            shape->Release();
        }
        if (!Same(ctx, "the points", dumps[0], dumps[1])) break;
    }
    if (LoggedAllocator::live.size() != own) ctx.Fail("%zu service blocks, %zu before", LoggedAllocator::live.size(), own);
    if (empty < 100 || moved < 1000 || still < 1000 || (rva == 0xce3f40 && unmatched < 200))
        ctx.Fail("%d without points, %d moved, %d still, %d with ids without a match", empty, moved, still, unmatched);
}

} // namespace

DIFF_TEST(CASArchetype_LoadPointsByUv, 0xce3580) { CompareLoads<&LoadPointsByUv>(ctx, 0xce3580, 6000); }

DIFF_TEST(CASArchetype_LoadPointsByVertexId, 0xce3f40) { CompareLoads<&LoadPointsByVertexId>(ctx, 0xce3f40, 6000); }

// A null level, a level without a container and a mesh without groups leave the archetype alone; else its points are made, by texture
// coordinates at age 0 and by vertex id at the others.
DIFF_TEST(CASArchetype_LoadArchetypeShape, 0xce34b0)
{
    using Load = void(__thiscall *)(void *, Archetype *, ShapeLevel *);
    const Load functions[2] = {ctx.Original<Load>(0xce34b0),
                               reinterpret_cast<Load>(MemberAddress<&cTSCASBodyPartSystem::LoadArchetypeShape>())};
    LoggedAllocator allocator(ctx);
    const shape::StandIn meshes(0xcf04b0, &cTSCASBodyPartSystem::GetOrLoadPartMesh, &MeshOf);
    Rng rng(0xce34b0);
    World world(1);
    System system(1);
    int loaded[2] = {}, noLevel = 0, noContainer = 0, noMesh = 0;
    for (int run = 0; run < 4000; ++run) {
        const uint32_t shapeSeed = rng(), archetypeSeed = rng(), age = rng() % 2 ? 0 : 1 + rng() % 4;
        const bool hasLevel = rng() % 8 != 0, hasContainer = rng() % 6 != 0;
        BuildMeshes(rng());
        for (const auto &mesh : gMeshes) FillNormals(rng(), *mesh);
        system.Get()->mAge = age;
        Dump dumps[2];
        for (int version = 0; version < 2; ++version) {
            cIGeometryDataContainer *const shape = BuildShape(shapeSeed, true);
            ShapeLevel level;
            level.table = LevelTable();
            level.id = 7;
            level.container = hasContainer ? shape : nullptr;
            {
                Archetype archetype;
                FillArchetype(archetypeSeed, archetype);
                RunOn(system, world, dumps[version], [&] { functions[version](system.Get(), &archetype, hasLevel ? &level : nullptr); });
                dumps[version].Part("the shape's references") = {RefsOf(shape), uint32_t(level.refs)};
                AddArchetype(dumps[version], archetype);
                if (version == 0) {
                    const size_t mesh = (archetype.mKind + 3 * archetype.mKey + 5 * archetype.mId + archetype.mPartId) % gMeshes.size();
                    if (!hasLevel) ++noLevel;
                    else if (gMeshes[mesh]->mGroups.empty()) ++noMesh;
                    else if (!hasContainer) ++noContainer;
                    else ++loaded[age != 0];
                }
            }
            shape->Release();
        }
        if (!Same(ctx, "LoadArchetypeShape", dumps[0], dumps[1])) break;
    }
    gMeshes.clear();
    if (loaded[0] < 500 || loaded[1] < 500 || noLevel < 100 || noContainer < 100 || noMesh < 100)
        ctx.Fail("%d and %d loaded, %d without a level, %d without a container, %d without a mesh", loaded[0], loaded[1], noLevel,
                 noContainer, noMesh);
}

namespace {

void __fastcall CatalogFindArchetypes(Fake *, void *, SkinPtrVector *out, void *predicate, bool append, int32_t max)
{
    const auto *const filter = static_cast<const cTSSkinBaseFilter *>(static_cast<cITSSkinBaseFilter *>(predicate));
    Log({0x132, uint32_t(out->capacity()), append, uint32_t(max), filter->mCriteria, filter->mSpecies, filter->mAges,
         filter->mGenders, filter->mParts, filter->mRequiredFlags, filter->mExcludedFlags, uint32_t(filter->mName.mString.size())});
    LogKey(filter->mFamily);
    for (const auto &entry : gEntries) out->push_back(entry.get());
}

} // namespace

// Runs of requests on one system: known ones, ones for another part, level or age of a known name, ones that are not to be loaded and
// ones without a name, which are made anew every time; entries with every part of them missing in turn.
DIFF_TEST(CASArchetype_GetOrLoadArchetype, 0xcec500)
{
    using Get = Archetype *(__thiscall *)(void *, const char *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
    const Get functions[2] = {ctx.Original<Get>(0xcec500),
                              reinterpret_cast<Get>(MemberAddress<&cTSCASBodyPartSystem::GetOrLoadArchetype>())};
    static const Table catalogTable = MakeTable({{32, Slot(CatalogFindArchetypes)}});
    static const Table persistTable = MakeTable({{5, Slot(PersistResource)}});
    LoggedAllocator allocator(ctx);
    const shape::StandIn mesh(0xcf04b0, &cTSCASBodyPartSystem::GetOrLoadPartMesh, &MeshOf);
    const shape::StandIn lists(0xaeb5b0, &nGZSceneGraph::FindDataList, &FindBoneList);
    Rng rng(0xcec500);
    int known = 0, notFound = 0, ownBones = 0, loaded = 0, bones = 0, unnamed = 0, cells[2][2] = {};
    for (int run = 0; run < 1500; ++run) {
        const uint32_t seed = rng(), systemSeed = rng();
        World worlds[2] = {World(seed), World(seed)};
        System systems[2] = {System(systemSeed), System(systemSeed)};
        for (int side = 0; side < 2; ++side) {
            worlds[side].catalog.table = catalogTable.data();
            worlds[side].persist.table = persistTable.data();
            for (ArchetypeTable &table : systems[side].Get()->mArchetypes) new (&table) ArchetypeTable;
        }
        BuildMeshes(rng());
        for (const auto &each : gMeshes) FillNormals(rng(), *each);
        const uint32_t someId = rng() % 5, someAge = rng() % 4;
        for (int step = 0; step < 14; ++step) {
            const char *const name = kNames[rng() % 8 ? rng() % 3 : rng() % std::size(kNames)];
            const uint32_t kind = Pick(rng, {3, 7, 3, 5, uint32_t(rng() % 7)}), key = rng() % 3;
            const uint32_t id = rng() % 3 ? someId : rng() % 5, partId = Pick(rng, {0, 0, 0, 1, 2});
            const uint32_t load = rng() << 8 | (rng() % 12 != 0), imported = rng() << 8 | rng() % 2; // the callers' bytes
            const uint32_t age = rng() % 3 ? someAge : rng() % 4, entries = rng();
            const bool persistCached = rng() % 2, catalogCached = rng() % 2;
            Dump dumps[2];
            for (int side = 0; side < 2; ++side) {
                BuildEntries(entries, true);
                worlds[side].cached = persistCached;
                worlds[side].catalogCached = catalogCached;
                cTSCASBodyPartSystem *const system = systems[side].Get();
                system->mAge = age;
                Archetype *result = nullptr;
                RunOn(systems[side], worlds[side], dumps[side], [&] {
                    result = functions[side](system, name, kind, key, id, partId, load, imported);
                    const difftest::NotCounted quiet;
                    dumps[side].Part("cells") = {*GameAddress<void *>(0x10faf6c) == &worlds[side].persist,
                                                 *GameAddress<void *>(0x10faf74) == &worlds[side].catalog};
                });
                AddEntryRefs(dumps[side]);
                for (const ArchetypeTable &table : system->mArchetypes) AddTable(dumps[side], table, result);
                if (side == 1) continue;
                known += LoggedAllocator::log.empty() && *name != 0;
                unnamed += *name == 0;
                if (gLog.empty()) continue;
                ++cells[persistCached][catalogCached];
                if (gEntries.empty()) {
                    ++notFound;
                    ownBones += !result->mBones.empty();
                } else {
                    loaded += !result->mPoints.empty();
                    bones += !result->mBones.empty();
                }
            }
            if (!Same(ctx, "GetOrLoadArchetype", dumps[0], dumps[1])) {
                run = 1500;
                break;
            }
        }
        Dump gone[2];
        for (int side = 0; side < 2; ++side) {
            Run(worlds[side], gone[side], [&] {
                for (ArchetypeTable &table : systems[side].Get()->mArchetypes) {
                    if (side == run % 2) ImageErase(ctx, 0xcdc280, table);
                    else table.clear();
                }
            });
            for (ArchetypeTable &table : systems[side].Get()->mArchetypes) table.~ArchetypeTable();
        }
        if (!Same(ctx, "the archetypes erased", gone[0], gone[1])) break;
    }
    gEntries.clear();
    gMeshes.clear();
    if (known < 500 || notFound < 300 || ownBones < 100 || loaded < 500 || bones < 100 || unnamed < 100)
        ctx.Fail("%d known, %d not found (%d with bones), %d loaded, %d with bones, %d without a name", known, notFound, ownBones, loaded,
                 bones, unnamed);
    for (const auto &persist : cells)
        for (const int count : persist)
            if (count < 100) ctx.Fail("a state of the service cells came up %d times", count);
    if (!LoggedAllocator::live.empty()) ctx.Fail("%zu service blocks left", LoggedAllocator::live.size());
}

// How the original asks whether an archetype has a skeleton: whether its key is another than the zero key.
DIFF_TEST(CASArchetype_IsSameKey, 0xce0220)
{
    const auto differ = ctx.Original<uint8_t(__thiscall *)(const Key *, const Key *)>(0xce0220);
    for (uint32_t i = 0; i < 64; ++i) {
        const Key a = {i & 1, i >> 1 & 1, 7, i >> 2 & 1}, b = {i >> 3 & 1, i >> 4 & 1, i >> 5 & 1 ? 7u : 8u, 1};
        ++ctx.cases;
        if ((differ(&a, &b) != 0) == parts::IsSameKey(a, b)) ctx.Fail("case %u: the same %d", i, parts::IsSameKey(a, b));
    }
}
