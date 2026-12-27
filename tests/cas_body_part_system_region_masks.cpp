// Differential tests for the region masks of a part's mesh and its normals (src/cas/cTSCASBodyPartSystemRegionMasks.cpp and
// RecomputeNormals in cTSCASBodyPartSystemNormals.cpp, lanes 261222r and 261222y).
//
// The world is the part-mesh tests' (cas_part_mesh_world.h), with a skin catalog, a persist system and mask entries of this
// file's own. The mesh is the test's: GetOrLoadPartMesh (0xcf04b0, verified there) is a stand-in on both sides that logs what
// it is asked for. Everything else a mask needs runs for real on each side: the table and its nodes, the filter, the names,
// and the weights read from a real cGeometryDataContainer. RecomputeNormals gets its mask from a stand-in for GetRegionMask.
//
// Compared: every field, the containers' trees, sizes and capacities, each service block's size and order, what was asked of
// the fakes, the references left, and whether the service cells were filled. The tables are destroyed by the image's erase
// (0xcdb400) on either side's or by our destructor on the image's, taking turns. Padding bytes are left out.
//
// Narrowing (RecomputeNormals): where a normal or a plane distance comes out as a NaN, ours must be a NaN too, but its sign and
// payload are not compared. They are those of whichever operand the compiler put first (0xce7612, 0xce762f and 0xce7640 for the
// cross product, 0xce76d3 for the unit normal, 0xce775f and 0xce7763 for the distance, 0xce7c43 for the sum). Only positions
// that are NaN or infinite, or whose squares overflow, give one. Every other float is compared by its bits.
#include "cas_part_mesh_world.h"

#include "cas/cTSPartRegionMaskEntry.h"
#include "hook/hooks.h"

#include <iterator>
#include <limits>
#include <memory>
#include <optional>

using namespace partmesh;

namespace {

void LogText(const char *text)
{
    Log({uint32_t(std::strlen(text))});
    for (; *text; ++text) Log({uint32_t(uint8_t(*text))});
}

// ---- The mask entries of the catalog -----------------------------------------------------------------------------------

struct MaskSource;
struct MaskPart : Fake {
    MaskSource *owner = nullptr;
    bool present = true; // a level: its container
};
// One entry of the catalog, its skin entry face, and the shape it names.
struct MaskSource : Fake {
    Key key = {};
    uint32_t parts = 0;
    bool hasShape = true, hasLevel[2] = {true, true};
    MaskPart base, shape, levels[2];
};
std::vector<std::unique_ptr<MaskSource>> gSources;

const Key *__fastcall SourceKey(MaskSource *self, void *)
{
    Log({0x104, self->id});
    return &self->key;
}
Fake *__fastcall SourceBase(MaskSource *self, void *) { return &self->base; }
uint32_t __fastcall BaseParts(MaskPart *self, void *)
{
    Log({0x122, self->owner->id});
    return self->owner->parts;
}
uint32_t __fastcall MaskLoadNamedParts(MaskPart *self, void *)
{
    Log({0x143, self->owner->id});
    return 0;
}
Fake *__fastcall MaskLevel(MaskPart *self, void *, uint32_t lod)
{
    Log({0x148, self->owner->id, lod});
    return lod < 2 && self->owner->hasLevel[lod] ? &self->owner->levels[lod] : nullptr;
}
bool __fastcall MaskContainer(MaskPart *self, void *, cIGeometryDataContainer **out)
{
    Log({0x139, self->id, uint32_t(*out != nullptr)});
    if (!self->present) return false;
    *out = gWorld->containers[self->id % 2];
    (*out)->AddRef();
    return true;
}
void __fastcall CatalogFindMasks(Fake *, void *, SkinPtrVector *out, void *predicate, bool append, int32_t max)
{
    const auto *const filter = static_cast<const cTSSkinBaseFilter *>(static_cast<cITSSkinBaseFilter *>(predicate));
    Log({0x130, uint32_t(out->capacity()), append, uint32_t(max), filter->mCriteria, filter->mSpecies, filter->mAges,
         filter->mGenders, filter->mParts, filter->mRequiredFlags, filter->mExcludedFlags});
    LogText(filter->mName.mString.c_str());
    for (const auto &source : gSources) out->push_back(source.get());
}
uint32_t __fastcall PersistResource(Fake *, void *, const Key *key, uint32_t iid, void **out, uint32_t a4, uint32_t a5)
{
    Log({0x105, iid, uint32_t(*out != nullptr), a4, a5});
    LogKey(*key);
    for (const auto &source : gSources) {
        if (std::memcmp(&source->key, key, sizeof(Key)) != 0 || !source->hasShape) continue;
        ++source->shape.refs;
        *out = &source->shape;
        return 1;
    }
    return 0;
}

void BuildSources(uint32_t seed)
{
    static const Table sourceTable = MakeTable({{3, Slot(SourceBase)}, {4, Slot(SourceKey)}});
    static const Table baseTable = MakeTable({{22, Slot(BaseParts)}});
    static const Table shapeTable = MakeTable({{43, Slot(MaskLoadNamedParts)}, {48, Slot(MaskLevel)}});
    static const Table levelTable = MakeTable({{39, Slot(MaskContainer)}});
    Rng rng(seed);
    gSources.clear();
    for (uint32_t n = rng() % 5; n != 0; --n) {
        MaskSource &source = *gSources.emplace_back(std::make_unique<MaskSource>());
        const uint32_t id = 100 * uint32_t(gSources.size());
        source.table = sourceTable.data();
        source.id = id;
        source.key = {uint32_t(rng()), uint32_t(rng()), uint32_t(rng()), id};
        source.parts = Pick(rng, {0xffffffff, 0xffffffff, 0, 0x2, 0x8, 0x80, 0x280, 0x3d40});
        source.hasShape = rng() % 4 != 0;
        source.base.table = baseTable.data();
        source.shape.table = shapeTable.data();
        source.base.owner = source.shape.owner = &source;
        for (uint32_t lod = 0; lod < 2; ++lod) {
            source.levels[lod].table = levelTable.data();
            source.levels[lod].owner = &source;
            source.levels[lod].id = id + lod;
            source.levels[lod].present = rng() % 5 != 0;
            source.hasLevel[lod] = rng() % 5 != 0;
        }
    }
}
void AddSourceRefs(Dump &dump)
{
    std::vector<uint32_t> &words = dump.Part("the masks' references");
    for (const auto &source : gSources)
        for (const Fake *fake : {static_cast<const Fake *>(source.get()), static_cast<const Fake *>(&source->base),
                                 static_cast<const Fake *>(&source->shape), static_cast<const Fake *>(&source->levels[0]),
                                 static_cast<const Fake *>(&source->levels[1])})
            words.push_back(uint32_t(fake->refs));
}

void SetServices(World &world)
{
    static const Table catalogTable = MakeTable({{30, Slot(CatalogFindMasks)}});
    static const Table persistTable = MakeTable({{5, Slot(PersistResource)}});
    world.catalog.table = catalogTable.data();
    world.persist.table = persistTable.data();
}

// ---- The mesh -----------------------------------------------------------------------------------------------------------

PartMeshEntry *gMesh;
PartMeshEntry *__fastcall MeshOf(void *, void *, uint32_t kind, uint32_t key, uint32_t id, uint32_t partId)
{
    Log({0xcf04b0, kind, key, id, partId});
    return gMesh;
}

// Up to three groups of up to five vertices, most with a vertex id and texture coordinates the containers have.
void BuildMesh(uint32_t seed, World &world, PartMeshEntry &mesh)
{
    Rng rng(seed);
    std::vector<uint32_t> ids = {0, 1};
    std::vector<std::array<float, 2>> uvs = {{0.0f, 0.0f}};
    for (cIGeometryDataContainer *container : world.containers) {
        for (uint32_t l = 0; l < container->CountLinkages(); ++l) {
            if (const auto id = FindElement(container, l, kElementVertexId, kBlockFormatWord); FoundElement(id)) {
                ScopedRange<uint32_t> range;
                container->GetElementWords(&range.mRange, id.mIndex);
                for (int i = 0; i < 3; ++i) ids.push_back(range.At(i));
            }
            if (const auto uv = FindElement(container, l, kElementUv, kBlockFormatUv); FoundElement(uv)) {
                ScopedRange<nGZSceneGraph::cGeometryVector<2>> range;
                container->GetElementVectors2(&range.mRange, uv.mIndex);
                for (int i = 0; i < 3; ++i) uvs.push_back({range.At(i).v[0], range.At(i).v[1]});
            }
        }
    }
    mesh.mGroups.resize(rng() % 5 == 0 ? 0 : 1 + rng() % 3);
    for (PartMeshGroup &group : mesh.mGroups) {
        group.resize(rng() % 6);
        for (PartMeshVertex &vertex : group) {
            vertex.mVertexId = ids[rng() % ids.size()];
            const auto &uv = uvs[rng() % uvs.size()];
            std::copy(uv.begin(), uv.end(), vertex.mUv);
        }
    }
}

// ---- The dumps ----------------------------------------------------------------------------------------------------------

void AddMask(Dump &dump, const RegionMaskEntry &mask)
{
    dump.Text("region", mask.mRegion);
    dump.Part("mask") = {mask.mKind,         mask.mKey,
                         mask.mId,           mask.mPartId,
                         mask.mHasVertexIdElement, mask.mTotalIndices,
                         mask.mNonZeroVertexIds,   mask.mMatchedVertexIds,
                         mask.mLoadFailed,   mask.mInCatalog,
                         mask.mCoversPart,   uint32_t(mask.mWeights.size()),
                         uint32_t(mask.mWeights.capacity())};
    dump.Words("weights", mask.mWeights.data(), mask.mWeights.size() * 4);
}
void AddMasks(Dump &dump, const RegionMaskTable &table, const RegionMaskEntry *result)
{
    AddTree(dump, "table", table);
    for (const auto &[part, levels] : table) {
        AddTree(dump, "levels", levels);
        for (const auto &[level, masks] : levels) {
            AddTree(dump, "masks", masks);
            for (const auto &[name, mask] : masks) {
                dump.Part("at") = {uint32_t(part), level, uint32_t(name.size()), uint32_t(name.capacity()), &mask == result};
                AddMask(dump, mask);
            }
        }
    }
}
void AddCells(Dump &dump, World &world)
{
    dump.Part("cells") = {*GameAddress<void *>(0x10faf6c) == &world.persist, *GameAddress<void *>(0x10faf74) == &world.catalog};
}

constexpr const char *kRegions[] = {"normals", "Normals", "tail", "TAIL", "", "a region whose name does not fit in the string"};

} // namespace

// ---- GetRegionMask --------------------------------------------------------------------------------------------------------

// Runs of requests on one table: the parts that fold together (kind 7 as 3, the key without a part id only), names in either
// case, up to four entries in the catalog that fail in every way before one does not, both service cells empty and filled.
DIFF_TEST(CASRegionMask_GetRegionMask, 0xcf29b0)
{
    using Get = RegionMaskEntry *(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, uint32_t, const char *);
    const auto original = ctx.Original<Get>(0xcf29b0);
    LoggedAllocator allocator(ctx);
    shape::StandIn mesh(0xcf04b0, &cTSCASBodyPartSystem::GetOrLoadPartMesh, &MeshOf);
    Rng rng(0xcf29b0);
    int known = 0, notInCatalog = 0, tails[2] = {}, notCovered = 0, failedOnly = 0, failedThenLoaded = 0, loaded = 0;
    int cells[2][2] = {};
    for (int run = 0; run < 400; ++run) {
        const uint32_t seed = rng(), systemSeed = rng(), meshSeed = rng();
        World worlds[2] = {World(seed), World(seed)};
        System systems[2] = {System(systemSeed), System(systemSeed)};
        std::optional<RegionMaskTable> tables[2];
        PartMeshEntry part;
        BuildMesh(meshSeed, worlds[0], part);
        gMesh = &part;
        for (int side = 0; side < 2; ++side) {
            SetServices(worlds[side]);
            tables[side].emplace();
            systems[side].Get()->mRegionMasks = &*tables[side];
        }
        const uint32_t someId = Pick(rng, {0, 1, 2, 3, 4, 0x101, 5});
        for (int step = 0; step < 14; ++step) {
            const uint32_t kind = Pick(rng, {3, 7, 3, rng() % 7}), key = rng() % 3;
            const uint32_t id = rng() % 3 ? someId : Pick(rng, {0, 1, 2, 3, 4, 0x101});
            const uint32_t partId = Pick(rng, {0, 0, 1, 2});
            const char *const region = kRegions[rng() % std::size(kRegions)];
            const uint32_t age = rng() % 5, sources = rng();
            const bool persistCached = rng() % 2, catalogCached = rng() % 2;
            Dump dumps[2];
            for (int side = 0; side < 2; ++side) {
                BuildSources(sources);
                worlds[side].cached = persistCached;
                worlds[side].catalogCached = catalogCached;
                cTSCASBodyPartSystem *const system = systems[side].Get();
                system->mAge = age;
                RegionMaskEntry *result = nullptr;
                Run(worlds[side], dumps[side], [&] {
                    result = side == 0 ? original(system, kind, key, id, partId, region)
                                       : system->GetRegionMask(kind, key, id, partId, region);
                    const difftest::NotCounted quiet;
                    AddCells(dumps[side], worlds[side]);
                });
                AddSourceRefs(dumps[side]);
                AddMasks(dumps[side], *tables[side], result);
                dumps[side].Text("the filter's name", systems[side].filter.mName);
                if (side == 1) continue;
                if (gLog.empty()) {
                    ++known;
                    continue;
                }
                ++cells[persistCached][catalogCached];
                const bool tail = std::strcmp(region, "tail") == 0 && !part.mGroups.empty();
                notInCatalog += !result->mInCatalog && !tail;
                if (!result->mInCatalog && tail) ++tails[id == 4];
                notCovered += result->mInCatalog && !result->mCoversPart;
                loaded += result->mTotalIndices != 0;
                failedOnly += result->mLoadFailed && result->mWeights.empty();
                failedThenLoaded += result->mLoadFailed && !result->mWeights.empty();
            }
            if (!Same(ctx, "GetRegionMask", dumps[0], dumps[1])) return;
        }
        Dump gone[2];
        for (int side = 0; side < 2; ++side) {
            Run(worlds[side], gone[side], [&] {
                if (side == run % 2) ImageErase(ctx, 0xcdb400, *tables[side]);
                else tables[side]->clear();
            });
        }
        if (!Same(ctx, "the masks erased", gone[0], gone[1])) return;
    }
    gSources.clear();
    if (known < 100 || notInCatalog < 100 || tails[0] < 20 || tails[1] < 10 || notCovered < 50 || failedOnly < 100 ||
        failedThenLoaded < 50 || loaded < 100)
        ctx.Fail("%d known, %d not in the catalog, tails %d and %d, %d not covered, %d failed, %d failed then loaded, %d loaded",
                 known, notInCatalog, tails[0], tails[1], notCovered, failedOnly, failedThenLoaded, loaded);
    for (const auto &persist : cells)
        for (const int count : persist)
            if (count < 100) ctx.Fail("a state of the service cells came up %d times", count);
    if (!LoggedAllocator::live.empty()) ctx.Fail("%zu service blocks left", LoggedAllocator::live.size());
}

// ---- LoadRegionMaskWeights ------------------------------------------------------------------------------------------------

namespace {

RegionMaskEntry *gFilled;
bool __stdcall FillFails(RegionMaskEntry *entry, const PartMeshEntry *mesh, cIGeometryDataContainer *)
{
    Log({0xce89b0, entry == gFilled, mesh == gMesh, uint32_t(entry->mWeights.size())});
    return false;
}
bool __stdcall FillByIdFails(RegionMaskEntry *entry, const PartMeshEntry *mesh, cIGeometryDataContainer *)
{
    Log({0xce8d90, entry == gFilled, mesh == gMesh, uint32_t(entry->mWeights.size())});
    return false;
}

struct LoadCounts {
    int loaded = 0, refused = 0;
};
// A mask with some weights already (the new ones go behind them), without a level, a container or a mesh in turn.
LoadCounts CompareLoads(difftest::Context &ctx, uint32_t seedOfAll, int runs)
{
    using Load = bool(__thiscall *)(void *, RegionMaskEntry *, nGZSceneGraph::cIGeometryNode *);
    const auto original = ctx.Original<Load>(0xce8850);
    LoggedAllocator allocator(ctx);
    shape::StandIn mesh(0xcf04b0, &cTSCASBodyPartSystem::GetOrLoadPartMesh, &MeshOf);
    Rng rng(seedOfAll);
    LoadCounts counts;
    for (int run = 0; run < runs; ++run) {
        const uint32_t seed = rng(), systemSeed = rng(), meshSeed = rng(), sources = rng();
        const uint32_t age = rng() % 2 ? 0 : 1 + rng() % 4, already = rng() % 4, lod = rng() % 2;
        const uint32_t part[4] = {uint32_t(rng()), uint32_t(rng()), uint32_t(rng()), uint32_t(rng())};
        const bool noLevel = rng() % 8 == 0;
        Dump dumps[2];
        for (int side = 0; side < 2; ++side) {
            World world(seed);
            System system(systemSeed);
            system.Get()->mAge = age;
            PartMeshEntry entry;
            BuildMesh(meshSeed, world, entry);
            gMesh = &entry;
            uint32_t next = sources;
            do BuildSources(next++);
            while (gSources.empty());
            auto *const level = noLevel ? nullptr : reinterpret_cast<nGZSceneGraph::cIGeometryNode *>(&gSources[0]->levels[lod]);
            {
                RegionMaskEntry mask{};
                mask.mKind = part[0];
                mask.mKey = part[1];
                mask.mId = part[2];
                mask.mPartId = part[3];
                mask.mHasVertexIdElement = 7;
                mask.mTotalIndices = mask.mNonZeroVertexIds = mask.mMatchedVertexIds = 77;
                mask.mWeights.assign(already, 0.25f);
                gFilled = &mask;
                bool result = false;
                Run(world, dumps[side], [&] {
                    result = side == 0 ? original(system.Get(), &mask, level) : system.Get()->LoadRegionMaskWeights(&mask, level);
                });
                dumps[side].Part("result") = {result};
                AddSourceRefs(dumps[side]);
                AddMask(dumps[side], mask);
                ++(result ? counts.loaded : counts.refused);
            }
        }
        if (!Same(ctx, "LoadRegionMaskWeights", dumps[0], dumps[1])) break;
    }
    gSources.clear();
    if (!LoggedAllocator::live.empty()) ctx.Fail("%zu service blocks left", LoggedAllocator::live.size());
    return counts;
}

} // namespace

DIFF_TEST(CASRegionMask_LoadWeights, 0xce8850)
{
    const LoadCounts counts = CompareLoads(ctx, 0xce8850, 1500);
    if (counts.loaded < 400 || counts.refused < 400) ctx.Fail("%d loaded, %d refused", counts.loaded, counts.refused);
}

// The readers of the weights fail only without a container, which this function does not hand them; were they to fail, the
// weights would be dropped (0xce8993).
DIFF_TEST(CASRegionMask_LoadWeightsReaderFails, 0xce8850)
{
    shape::StandIn byUv(0xce89b0, &FillRegionMaskWeightsByUv, &FillFails);
    shape::StandIn byId(0xce8d90, &FillRegionMaskWeightsByVertexId, &FillByIdFails);
    const LoadCounts counts = CompareLoads(ctx, 0xce8993, 400);
    if (counts.loaded != 0) ctx.Fail("%d loaded", counts.loaded);
}

// ---- RecomputeNormals -----------------------------------------------------------------------------------------------------

namespace {

RegionMaskEntry *gKept;
RegionMaskEntry *__fastcall KeptNormals(void *, void *, uint32_t kind, uint32_t key, uint32_t id, uint32_t partId, const char *region)
{
    Log({0xcf29b0, kind, key, id, partId});
    LogText(region);
    return gKept;
}

// Coordinates that make flat faces, faces along an axis and faces with two equal axes likely; `odd` adds NaNs and extremes.
float Coordinate(Rng &rng, bool odd)
{
    if (odd && rng() % 12 == 0) {
        constexpr float kOdd[] = {std::numeric_limits<float>::quiet_NaN(), 1e20f, -1e-25f, std::numeric_limits<float>::infinity()};
        return kOdd[rng() % std::size(kOdd)];
    }
    return rng() % 3 ? float(int(rng() % 5) - 2) : float(int(rng() % 20001) - 10000) / 97.0f;
}

void BuildFaces(uint32_t seed, PartMeshEntry &mesh)
{
    Rng rng(seed);
    const bool odd = rng() % 5 == 0;
    mesh.mKind = rng();
    mesh.mKey = rng();
    mesh.mId = rng();
    mesh.mPartId = rng();
    mesh.mGroups.resize(rng() % 5);
    mesh.mFaceGroups.resize(mesh.mGroups.empty() ? 0 : mesh.mGroups.size() - rng() % 2);
    for (PartMeshGroup &group : mesh.mGroups) {
        group.resize(1 + rng() % 7);
        for (PartMeshVertex &vertex : group) {
            for (float &value : vertex.mPosition) value = Coordinate(rng, odd);
            for (float &value : vertex.mNormal) value = Coordinate(rng, odd);
            vertex.mVertexId = Pick(rng, {0, 0, 0, 1, 2, 0x80000000, 0xffffffff});
            vertex.mNormalIndex = uint16_t(Pick(rng, {0, 1, 2, 0x101, 0xffff}));
            vertex.mNormalComputed = rng() % 3;
        }
    }
    for (size_t g = 0; g < mesh.mFaceGroups.size(); ++g) {
        mesh.mFaceGroups[g].resize(rng() % 7);
        const PartMeshFace *last = nullptr;
        for (PartMeshFace &face : mesh.mFaceGroups[g]) {
            for (uint16_t &corner : face.mCorners) corner = uint16_t(rng() % mesh.mGroups[g].size());
            if (last != nullptr && rng() % 4 == 0) // the back of the last one
                for (int c = 0; c < 3; ++c) face.mCorners[c] = last->mCorners[2 - c];
            face.mMainAxis = 9;
            face.mPlaneDistance = 9.0f;
            last = &face;
        }
    }
}

// The narrowing of the header comment. Returns how many there were.
int UniteNaNs(PartMeshEntry &mesh)
{
    int count = 0;
    const auto unite = [&](float &value) {
        if (value == value) return;
        value = std::numeric_limits<float>::quiet_NaN();
        ++count;
    };
    for (PartMeshGroup &group : mesh.mGroups)
        for (PartMeshVertex &vertex : group)
            for (float &value : vertex.mNormal) unite(value);
    for (PartMeshFaceGroup &faces : mesh.mFaceGroups)
        for (PartMeshFace &face : faces) {
            for (float &value : face.mNormal) unite(value);
            unite(face.mPlaneDistance);
        }
    return count;
}

} // namespace

DIFF_TEST(CASRegionMask_RecomputeNormals, 0xce7430)
{
    const auto original = ctx.Original<void(__thiscall *)(void *, PartMeshEntry *)>(0xce7430);
    LoggedAllocator allocator(ctx);
    shape::StandIn masks(0xcf29b0, &cTSCASBodyPartSystem::GetRegionMask, &KeptNormals);
    Rng rng(0xce7430);
    World world(1);
    System system(1);
    const size_t own = LoggedAllocator::live.size(); // the system's
    int empty = 0, flat = 0, kept = 0, axes[3] = {}, shortMasks = 0, nans = 0;
    for (int run = 0; run < 4000; ++run) {
        const uint32_t seed = rng(), maskSeed = rng();
        Dump dumps[2];
        for (int side = 0; side < 2; ++side) {
            PartMeshEntry mesh;
            BuildFaces(seed, mesh);
            size_t corners = 0;
            for (const PartMeshFaceGroup &faces : mesh.mFaceGroups) corners += 3 * faces.size();
            RegionMaskEntry mask{};
            Rng weights(maskSeed);
            const size_t sizes[] = {0, corners / 2, corners, corners, corners + 5};
            mask.mWeights.resize(sizes[weights() % std::size(sizes)]);
            for (float &weight : mask.mWeights) {
                constexpr float kWeights[] = {0.0f, -0.0f, 1.0f, 0.0001f, 1e-40f, -1.0f, std::numeric_limits<float>::quiet_NaN()};
                weight = kWeights[weights() % std::size(kWeights)];
            }
            gKept = &mask;
            Run(world, dumps[side], [&] { side == 0 ? original(system.Get(), &mesh) : system.Get()->RecomputeNormals(&mesh); });
            nans += UniteNaNs(mesh);
            AddEntry(dumps[side], mesh, nullptr);
            AddMask(dumps[side], mask);
            if (side == 1) continue;
            empty += gLog.empty();
            shortMasks += !mask.mWeights.empty() && mask.mWeights.size() < corners;
            for (const PartMeshGroup &group : mesh.mGroups)
                for (const PartMeshVertex &vertex : group) kept += vertex.mNormalComputed == 0;
            for (const PartMeshFaceGroup &faces : mesh.mFaceGroups)
                for (const PartMeshFace &face : faces) ++(face.mMainAxis < 3 ? axes[face.mMainAxis] : flat);
        }
        if (!Same(ctx, "RecomputeNormals", dumps[0], dumps[1])) return;
    }
    if (empty < 100 || flat < 1000 || kept < 1000 || shortMasks < 100 || axes[0] < 1000 || axes[1] < 1000 || axes[2] < 1000 ||
        nans < 1000)
        ctx.Fail("%d empty, %d flat, %d kept, %d short, axes %d %d %d, %d NaNs", empty, flat, kept, shortMasks, axes[0], axes[1],
                 axes[2], nans);
    if (LoggedAllocator::live.size() != own) ctx.Fail("%zu service blocks, %zu before", LoggedAllocator::live.size(), own);
}

// ---- RaiseRegion ----------------------------------------------------------------------------------------------------------

// Fewer weights than vertices, as many and more; weights just below, at and above the least one, and NaN, which counts.
DIFF_TEST(CASRegionMask_RaiseRegion, 0xce1600)
{
    // `this` is not used: junk.
    using Raise = bool(__thiscall *)(void *, const RegionMaskEntry *, PartMeshEntry *, float);
    const Raise functions[2] = {ctx.Original<Raise>(0xce1600),
                                reinterpret_cast<Raise>(MemberAddress<&cTSCASBodyPartSystem::RaiseRegion>())};
    LoggedAllocator allocator(ctx);
    Rng rng(0xce1600);
    World world(1);
    int none = 0, few = 0, enough = 0;
    for (int run = 0; run < 4000; ++run) {
        const uint32_t seed = rng(), maskSeed = rng();
        const float amount = Coordinate(rng, rng() % 8 == 0);
        Dump dumps[2];
        for (int side = 0; side < 2; ++side) {
            PartMeshEntry mesh;
            Rng values(seed);
            const bool odd = values() % 6 == 0;
            mesh.mGroups.resize(values() % 5);
            size_t vertices = 0;
            for (PartMeshGroup &group : mesh.mGroups) {
                group.resize(values() % 5);
                vertices += group.size();
                for (PartMeshVertex &vertex : group)
                    for (float &value : vertex.mPosition) value = Coordinate(values, odd);
            }
            RegionMaskEntry mask{};
            const size_t sizes[] = {0, vertices / 2, vertices, vertices, vertices + 3};
            mask.mWeights.resize(sizes[values() % std::size(sizes)]);
            for (float &weight : mask.mWeights) {
                constexpr float kWeights[] = {0.0f, 1.0f, 0.0001f, 0.00009999f, 0.00010001f, -1.0f, 0.5f, 0.75f};
                weight = kWeights[values() % std::size(kWeights)];
                if (odd && values() % 8 == 0) weight = std::numeric_limits<float>::quiet_NaN();
            }
            bool result = false;
            Run(world, dumps[side], [&] { result = functions[side](reinterpret_cast<void *>(uintptr_t(maskSeed)), &mask, &mesh, amount); });
            dumps[side].Part("result") = {result};
            AddEntry(dumps[side], mesh, nullptr);
            AddMask(dumps[side], mask);
            if (side == 0) ++(mask.mWeights.empty() ? none : mask.mWeights.size() < vertices ? few : enough);
        }
        if (!Same(ctx, "RaiseRegion", dumps[0], dumps[1])) return;
    }
    if (none < 300 || few < 300 || enough < 300) ctx.Fail("%d without weights, %d with too few, %d with enough", none, few, enough);
}