// Differential tests for the modifier stack on the parts' meshes (src/cas/cTSCASBodyPartSystemModifierStack.cpp, lane 261224s).
//
// The meshes, archetypes, modifiers and masks are the test's own, built twice from one seed. The functions they come from
// (GetOrLoadPartMesh, GetOrLoadArchetype, GetOrLoadPartModifier, GetRegionMask) and what the stack's records lead to
// (LoadPartMesh, ApplyArchetype, ChangeNamedModifierWeight, RecomputeNormals), all verified by their own tests, are stand-ins on both
// sides that log what is asked of them. The table of active regions is real, and erased by the image (0xcdb970) or by our destructor,
// taking turns.
//
// Compared: every field of the mesh and of the active regions, which of the system's own words change, what was asked for and in
// which order, the blocks left allocated; not the allocations on the way: the original also fills a map of the overlays that are on,
// which nothing reads (0xcfbbb0), and a stopwatch (0xce18c0).
#include "cas/cTSBodyPartData.h"
#include "cas_part_shapes.h"
#include "hook/hooks.h"

#include <iterator>
#include <memory>
#include <optional>
#include <string>

using namespace partmesh;

namespace {

// ---- The regions --------------------------------------------------------------------------------------------------------

constexpr const char *kRegions[] = {"nose", "ears;nose", "nose;ears;", "ears", "", ";nose", "nose;;ears", "a region whose name is longer than the short strings;nose"};

float RegionWeight(Rng &rng)
{
    static constexpr float kPlaces[] = {0.0f, 0.0f, 1.0f, 0.5f, 0.75f, 0.2f};
    return rng() % 40 ? PickFloat(rng, kPlaces) : kNaN;
}

void FillMask(Rng &rng, RegionMaskEntry &mask, const char *region, size_t weights)
{
    mask.mRegion.mString = region;
    for (uint32_t *word : {&mask.mKind, &mask.mKey, &mask.mId, &mask.mPartId, &mask.mTotalIndices, &mask.mNonZeroVertexIds, &mask.mMatchedVertexIds})
        *word = rng();
    for (uint8_t *byte : {&mask.mHasVertexIdElement, &mask.mLoadFailed, &mask.mInCatalog, &mask.mCoversPart}) *byte = uint8_t(rng());
    mask.mWeights.resize(weights);
    for (float &weight : mask.mWeights) weight = RegionWeight(rng);
}

void AddMask(Dump &dump, const RegionMaskEntry &mask)
{
    std::vector<uint32_t> &text = dump.Part("region");
    text.assign(mask.mRegion.mString.begin(), mask.mRegion.mString.end());
    dump.Words("the part", &mask.mKind, 0x10);
    dump.Part("flags") = {mask.mHasVertexIdElement, mask.mLoadFailed, mask.mInCatalog, mask.mCoversPart, mask.mTotalIndices,
                          mask.mNonZeroVertexIds, mask.mMatchedVertexIds};
    dump.Words("weights", mask.mWeights.data(), mask.mWeights.size() * 4);
}
void AddRegions(Dump &dump, const ActiveRegionTable &table, const RegionMaskEntry *result)
{
    AddTree(dump, "active regions", table);
    for (const auto &[part, levels] : table) {
        AddTree(dump, "levels", levels);
        for (const auto &[level, mask] : levels) {
            dump.Part("at") = {part, level, &mask == result};
            AddMask(dump, mask);
        }
    }
}

// The masks the parts have, by region: some without weights. The same objects for both sides.
struct RegionMask {
    std::string name;
    RegionMaskEntry mask{};
};
std::vector<std::unique_ptr<RegionMask>> gMasks;
RegionMaskEntry *__fastcall MaskOf(void *, void *, uint32_t kind, uint32_t key, uint32_t id, uint32_t partId, const char *region)
{
    Log({0xcf29b0, kind, key, id, partId, uint32_t(std::strlen(region))});
    for (const auto &each : gMasks)
        if (each->name == region) return &each->mask;
    Log({0xdead});
    return &gMasks.front()->mask;
}
void BuildMasks(uint32_t seed, size_t vertices)
{
    Rng rng(seed);
    gMasks.clear();
    for (const char *name : {"hairneck", "nose", "ears", "a region whose name is longer than the short strings"}) {
        RegionMask &each = *gMasks.emplace_back(std::make_unique<RegionMask>());
        each.name = name;
        FillMask(rng, each.mask, name, rng() % 4 ? vertices : 0);
    }
}

// The system's parts only these functions use.
struct Stack {
    BodyPartEntryVector records;
    ActiveRegionTable regions;
    explicit Stack(System &system)
    {
        system.Get()->mStack = &records;
        system.Get()->mActiveRegions = &regions;
    }
};

uint32_t Bits(float value)
{
    uint32_t bits;
    std::memcpy(&bits, &value, 4);
    return bits;
}
size_t CountVertices(const PartMeshEntry &mesh)
{
    size_t vertices = 0;
    for (const PartMeshGroup &group : mesh.mGroups) vertices += group.size();
    return vertices;
}

// Runs `call` and dumps what it asked for and the change in the blocks alive.
template <class Call> void RunQuietly(System &system, World &world, Dump &dump, Call &&call)
{
    Dump all;
    const size_t before = LoggedAllocator::live.size();
    RunOn(system, world, all, std::forward<Call>(call));
    for (auto &[name, words] : all.parts)
        if (name != "service blocks") dump.Part(name) = words;
    dump.Part("service blocks more") = {uint32_t(LoggedAllocator::live.size() - before)};
}

} // namespace

DIFF_TEST(CASStack_ScaledWeight, 0xcf31d0)
{
    const auto original = ctx.Original<float(__thiscall *)(const PartModifier *, float)>(0xcf31d0);
    Rng rng(0xcf31d0);
    PartModifier modifier{};
    for (int run = 0; run < 2000; ++run) {
        modifier.mPositiveScale = SomeFloat(rng);
        modifier.mNegativeScale = SomeFloat(rng) * 3.0f;
        const float weight = SomeWeight(rng);
        ++ctx.cases;
        const float expected = original(&modifier, weight), actual = modifier.ScaledWeight(weight);
        if (Bits(expected) != Bits(actual)) {
            ctx.Fail("%g: %g, ours %g", weight, expected, actual);
            return;
        }
    }
}

// Runs of requests on one table: the part's kind 7 is kind 3, and its key counts only for id 0.
DIFF_TEST(CASStack_GetActiveRegion, 0xced3b0)
{
    using Get = RegionMaskEntry *(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, uint32_t);
    const Get functions[2] = {ctx.Original<Get>(0xced3b0),
                              reinterpret_cast<Get>(MemberAddress<&cTSCASBodyPartSystem::GetActiveRegion>())};
    LoggedAllocator allocator(ctx);
    Rng rng(0xced3b0);
    World world(1);
    System system(1);
    int found = 0, made = 0;
    for (int run = 0; run < 300; ++run) {
        std::optional<ActiveRegionTable> tables[2] = {ActiveRegionTable(), ActiveRegionTable()};
        for (int step = 0; step < 20; ++step) {
            const uint32_t kind = Pick(rng, {3, 7, uint32_t(rng() % 8)}), key = rng() % 3, id = rng() % 5, level = rng() % 3, fill = rng();
            Dump dumps[2];
            for (int side = 0; side < 2; ++side) {
                system.Get()->mActiveRegions = &*tables[side];
                RegionMaskEntry *result = nullptr;
                RunOn(system, world, dumps[side], [&] { result = functions[side](system.Get(), kind, key, id, level); });
                AddRegions(dumps[side], *tables[side], result);
                if (side == 0) ++(LoggedAllocator::log.empty() ? found : made);
                Rng filled(fill);
                if (fill % 3 == 0) FillMask(filled, *result, kRegions[fill % std::size(kRegions)], fill % 5); // to be found as it is
            }
            if (!Same(ctx, "GetActiveRegion", dumps[0], dumps[1])) return;
        }
        Dump gone[2];
        for (int side = 0; side < 2; ++side) {
            RunOn(system, world, gone[side], [&] {
                if (side == run % 2) ImageErase(ctx, 0xcdb970, *tables[side]);
                else tables[side]->clear();
            });
        }
        if (!Same(ctx, "the active regions erased", gone[0], gone[1])) return;
    }
    if (found < 1000 || made < 1000) ctx.Fail("%d found, %d made", found, made);
}

DIFF_TEST(CASStack_RegionMovesBone, 0xceab00)
{
    using Moves = bool(__thiscall *)(const void *, const RegionMaskEntry *, const BoneAdjust *);
    const Moves functions[2] = {ctx.Original<Moves>(0xceab00),
                                reinterpret_cast<Moves>(MemberAddress<&cTSCASBodyPartSystem::RegionMovesBone>())};
    LoggedAllocator allocator(ctx);
    Rng rng(0xceab00);
    World world(1);
    System system(1);
    auto &surfaces = *new (&system.Get()->mSurfaceMap) SurfaceMap;
    const auto add = [&](const char *bone, const char *region) {
        surfaces.emplace(std::piecewise_construct, std::forward_as_tuple(bone, std::strlen(bone)), std::forward_as_tuple(region, std::strlen(region)));
    };
    add("b_head", "nose");
    add("b_jaw", "NOSE");
    add("a bone whose name is longer than the short strings hold", "a region whose name is longer than the short strings");
    int answers[2] = {};
    for (int run = 0; run < 2000; ++run) {
        system.Get()->mAge = rng() % 4;
        RegionMaskEntry region{};
        region.mRegion.mString = kRegions[rng() % std::size(kRegions)];
        BoneAdjust bone;
        bone.mBoneName.mString = kBones[rng() % std::size(kBones)];
        Dump dumps[2];
        for (int side = 0; side < 2; ++side) {
            bool moves = false;
            RunQuietly(system, world, dumps[side], [&] { moves = functions[side](system.Get(), &region, &bone); });
            dumps[side].Part("moves") = {moves};
            answers[moves] += side == 0;
        }
        if (!Same(ctx, "RegionMovesBone", dumps[0], dumps[1])) break;
    }
    surfaces.~SurfaceMap();
    if (answers[0] < 300 || answers[1] < 300) ctx.Fail("%d not moved, %d moved", answers[0], answers[1]);
}

// ---- ApplyArchetype -----------------------------------------------------------------------------------------------------

namespace {

Archetype *gArchetype;
PartModifier *gModifier;
Archetype *__fastcall ArchetypeNamed(void *, void *, const char *name, uint32_t kind, uint32_t key, uint32_t id, uint32_t partId, bool load,
                                     bool imported)
{
    Log({0xcec500, kind, key, id, partId, load, imported, uint32_t(std::strlen(name))});
    return gArchetype;
}
PartModifier *__fastcall ModifierNamed(void *, void *, const char *name, uint32_t kind, uint32_t key, uint32_t id, uint32_t partId, bool load)
{
    Log({0xcf07a0, kind, key, id, partId, load, uint32_t(std::strlen(name))});
    return gModifier;
}

} // namespace

DIFF_TEST(CASStack_ApplyArchetype, 0xce18c0)
{
    using Apply = void(__thiscall *)(void *, const BodyPartEntry *, PartMeshEntry *);
    const Apply functions[2] = {ctx.Original<Apply>(0xce18c0),
                                reinterpret_cast<Apply>(MemberAddress<&cTSCASBodyPartSystem::ApplyArchetype>())};
    LoggedAllocator allocator(ctx);
    const shape::StandIn archetypes(0xcec500, &cTSCASBodyPartSystem::GetOrLoadArchetype, &ArchetypeNamed);
    const shape::StandIn modifiers(0xcf07a0, &cTSCASBodyPartSystem::GetOrLoadPartModifier, &ModifierNamed);
    const shape::StandIn masks(0xcf29b0, &cTSCASBodyPartSystem::GetRegionMask, &MaskOf);
    Rng rng(0xce18c0);
    World world(1);
    System system(1);
    auto &surfaces = *new (&system.Get()->mSurfaceMap) SurfaceMap;
    surfaces.emplace(std::piecewise_construct, std::forward_as_tuple("b_head", 6), std::forward_as_tuple("nose", 4));
    surfaces.emplace(std::piecewise_construct, std::forward_as_tuple("b_jaw", 5), std::forward_as_tuple("ears", 4));
    int noGroups = 0, noPoints = 0, moved = 0, bones = 0, withModifier = 0, changedBones = 0;
    for (int run = 0; run < 8000; ++run) {
        const uint32_t meshSeed = rng(), archetypeSeed = rng(), modifierSeed = rng(), regionSeed = rng(), masksSeed = rng(), age = rng() % 4;
        const bool isReset = rng() % 6 == 0;
        const float weight = SomeWeight(rng), fitness = SomeWeight(rng);
        const int fitnessRecords = int(rng() % 3);
        Dump dumps[2];
        for (int side = 0; side < 2; ++side) {
            Stack stack(system);
            system.Get()->mAge = age;
            PartMeshEntry mesh, before;
            const size_t vertices = BuildMeshWithBones(meshSeed, mesh);
            BuildMeshWithBones(meshSeed, before);
            mesh.mKind = meshSeed % 5;
            mesh.mKey = meshSeed % 2;
            mesh.mId = meshSeed % 3;
            BuildMasks(masksSeed, vertices);
            Rng fill(regionSeed);
            if (fill() % 6 != 0) {
                RegionMaskEntry &active = *system.Get()->GetActiveRegion(mesh.mKind, mesh.mKey, mesh.mId, mesh.mPartId);
                FillMask(fill, active, kRegions[fill() % std::size(kRegions)], fill() % 3 ? vertices : fill() % (vertices + 1));
            }
            Archetype archetype;
            {
                Rng points(archetypeSeed);
                archetype.mImported = points() % 5 == 0 ? uint8_t(points()) : 0;
                if (!isReset) archetype.mPoints.resize(2 * vertices);
                for (PartPoint &point : archetype.mPoints)
                    for (float &value : point.mXyz) value = SomeFloat(points);
                BuildBones(points, archetype.mBones);
            }
            gArchetype = &archetype;
            PartModifier modifier{};
            FillModifier(modifierSeed, modifier, vertices);
            gModifier = &modifier;
            for (int i = 0; i < fitnessRecords; ++i) stack.records.push_back(BodyPartEntry("a fitness", 6, i ? fitness : 0.25f));
            const BodyPartEntry record("a face", 1, weight);
            const bool asks = archetype.mImported == 0 && age != 0 && fitnessRecords != 0 && (fitnessRecords == 1 ? 0.25f : fitness) != 0.0f;
            RunQuietly(system, world, dumps[side], [&] { functions[side](system.Get(), &record, &mesh); });
            AddEntry(dumps[side], mesh, nullptr);
            AddRegions(dumps[side], stack.regions, nullptr);
            if (side == 1) continue;
            if (mesh.mGroups.empty()) ++noGroups;
            else if (archetype.mPoints.empty()) ++noPoints;
            else {
                const bool boneMoved = BonesMoved(before, mesh);
                moved += VerticesMoved(before, mesh);
                bones += boneMoved && !asks;
                changedBones += boneMoved && asks;
                withModifier += asks;
            }
        }
        if (!Same(ctx, "ApplyArchetype", dumps[0], dumps[1])) break;
    }
    gMasks.clear();
    surfaces.~SurfaceMap();
    if (noGroups < 300 || noPoints < 300 || moved < 1000 || bones < 300 || changedBones < 300 || withModifier < 1000)
        ctx.Fail("%d without groups, %d without points, %d moved, %d bones, %d with the modifier's; %d with a modifier", noGroups, noPoints,
                 moved, bones, changedBones, withModifier);
}

// ---- ApplyModifierStack -------------------------------------------------------------------------------------------------

namespace {

bool gLoadFindsNothing;
void __fastcall LoadedMesh(void *, void *, PartMeshEntry *mesh)
{
    Log({0xce4590, uint32_t(mesh->mStackIndex)});
    if (gLoadFindsNothing) mesh->mGroups.clear();
}
uint32_t IndexOf(void *self, const BodyPartEntry *record)
{
    return uint32_t(record - static_cast<cTSCASBodyPartSystem *>(self)->mStack->data());
}
void __fastcall AppliedArchetype(void *self, void *, const BodyPartEntry *record, PartMeshEntry *mesh)
{
    Log({0xce18c0, IndexOf(self, record), uint32_t(mesh->mStackIndex)});
}
void __fastcall ChangedWeight(void *self, void *, const BodyPartEntry *record, PartMeshEntry *mesh, float from, float to)
{
    Log({0xce1550, IndexOf(self, record), uint32_t(mesh->mStackIndex), Bits(from), Bits(to)});
}

} // namespace

// Stacks of every kind of record, on meshes built for any of their records or stale. The groups of regions have pieces in common, empty
// ones among them, and masks without weights.
DIFF_TEST(CASStack_ApplyModifierStack, 0xcfbbb0)
{
    using Apply = void(__thiscall *)(void *, PartMeshEntry *);
    const Apply functions[2] = {ctx.Original<Apply>(0xcfbbb0),
                                reinterpret_cast<Apply>(MemberAddress<&cTSCASBodyPartSystem::ApplyModifierStack>())};
    LoggedAllocator allocator(ctx);
    const shape::StandIn load(0xce4590, &cTSCASBodyPartSystem::LoadPartMesh, &LoadedMesh);
    const shape::StandIn archetype(0xce18c0, &cTSCASBodyPartSystem::ApplyArchetype, &AppliedArchetype);
    const shape::StandIn change(0xce1550, &cTSCASBodyPartSystem::ChangeNamedModifierWeight, &ChangedWeight);
    const shape::StandIn masks(0xcf29b0, &cTSCASBodyPartSystem::GetRegionMask, &MaskOf);
    Rng rng(0xcfbbb0);
    World world(1);
    System system(1);
    int loaded = 0, empty = 0, done = 0, kinds[9] = {}, summed = 0;
    for (int run = 0; run < 6000; ++run) {
        const uint32_t meshSeed = rng(), stackSeed = rng(), regionSeed = rng(), masksSeed = rng(), records = rng() % 8;
        const int32_t index = rng() % 3 ? -1 : int32_t(rng() % (records + 2));
        gLoadFindsNothing = rng() % 8 == 0;
        Dump dumps[2];
        for (int side = 0; side < 2; ++side) {
            Stack stack(system);
            Rng fill(stackSeed);
            for (uint32_t i = 0; i < records; ++i) {
                const int32_t kind = fill() % 2 ? 0 : int32_t(fill() % 9);
                const char *const name = kind == 0 ? kRegions[fill() % std::size(kRegions)] : kNames[fill() % std::size(kNames)];
                stack.records.push_back(BodyPartEntry(name, kind, SomeWeight(fill), SomeWeight(fill)));
            }
            PartMeshEntry mesh;
            const size_t vertices = BuildMeshWithBones(meshSeed, mesh);
            mesh.mKind = meshSeed % 5;
            mesh.mKey = meshSeed % 2;
            mesh.mId = meshSeed % 3;
            mesh.mStackIndex = index;
            BuildMasks(masksSeed, vertices);
            Rng region(regionSeed);
            if (region() % 3 != 0) {
                RegionMaskEntry &active = *system.Get()->GetActiveRegion(mesh.mKind, mesh.mKey, mesh.mId, mesh.mPartId);
                FillMask(region, active, kRegions[region() % std::size(kRegions)], vertices);
            }
            cRZString &current = *new (&system.Get()->mRegion) cRZString(regionSeed % 2 ? "" : "the region of another part's mesh");
            RunQuietly(system, world, dumps[side], [&] { functions[side](system.Get(), &mesh); });
            dumps[side].Part("the region").assign(current.mString.begin(), current.mString.end());
            current.~cRZString();
            AddEntry(dumps[side], mesh, nullptr);
            AddRegions(dumps[side], stack.regions, nullptr);
            if (side == 1) continue;
            loaded += index == -1;
            if (mesh.mGroups.empty()) ++empty;
            else if (index >= int32_t(records)) ++done;
            else
                for (size_t i = size_t((std::max)(index, 0)); i < records; ++i) ++kinds[stack.records[i].mKind];
            for (const auto &[part, levels] : stack.regions)
                for (const auto &[level, mask] : levels)
                    summed += std::count(mask.mWeights.begin(), mask.mWeights.end(), 0.7f) != 0; // 0.5 and 0.2
        }
        if (!Same(ctx, "ApplyModifierStack", dumps[0], dumps[1])) break;
    }
    gMasks.clear();
    if (loaded < 1000 || empty < 300 || done < 100 || summed < 50)
        ctx.Fail("%d loaded, %d without groups, %d up to date, %d with weights summed", loaded, empty, done, summed);
    for (const int count : kinds)
        if (count < 300) ctx.Fail("a kind of record came up %d times", count);
}

// ---- ExportPartPoints ---------------------------------------------------------------------------------------------------

namespace {

Fake gPart;
bool gHasPart;
std::vector<uint32_t> gLevels;

Fake *__fastcall SystemPart(void *, void *, uint32_t kind, uint32_t key, uint32_t id)
{
    Log({0x52, kind, key, id});
    return gHasPart ? &gPart : nullptr;
}
uint32_t __fastcall PartLevels(Fake *, void *, nGZSceneGraph::ShapeLodVector *out)
{
    Log({0x56, uint32_t(out->size())});
    out->assign(gLevels.begin(), gLevels.end());
    return 0;
}
void __fastcall TargetSetPoints(Fake *, void *, uint32_t id, const PartPointVector *points)
{
    Log({0x12, id, uint32_t(points->size())});
    for (const PartPoint &point : *points)
        for (const float value : point.mXyz) Log({Bits(value)});
}
uint32_t __fastcall TargetMakeId(Fake *, void *, uint32_t kind, uint8_t key, uint8_t level, uint32_t part, bool youngAdultAsAdult)
{
    Log({0x15, kind, key, level, part, youngAdultAsAdult});
    return kind * 1000 + key * 100 + level * 10 + part;
}
uint32_t MeshNumber(const PartMeshEntry *mesh)
{
    for (size_t i = 0; i < gMeshes.size(); ++i)
        if (gMeshes[i].get() == mesh) return uint32_t(i);
    return 0xffffffff;
}
void __fastcall Applied(void *, void *, PartMeshEntry *mesh) { Log({0xcfbbb0, MeshNumber(mesh)}); }
void __fastcall Recomputed(void *, void *, PartMeshEntry *mesh) { Log({0xce7430, MeshNumber(mesh)}); }

} // namespace

DIFF_TEST(CASStack_ExportPartPoints, 0xce5830)
{
    using Export = bool(__thiscall *)(void *, Fake *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
    const Export functions[2] = {ctx.Original<Export>(0xce5830),
                                 reinterpret_cast<Export>(MemberAddress<&cTSCASBodyPartSystem::ExportPartPoints>())};
    static const Table partTable = MakeTable({{56, Slot(PartLevels)}});
    static const Table targetTable = MakeTable({{12, Slot(TargetSetPoints)}, {15, Slot(TargetMakeId)}});
    static Table faceTable = MakeTable({{52, Slot(SystemPart)}});
    LoggedAllocator allocator(ctx);
    const shape::StandIn meshes(0xcf04b0, &cTSCASBodyPartSystem::GetOrLoadPartMesh, &MeshOf);
    const shape::StandIn apply(0xcfbbb0, &cTSCASBodyPartSystem::ApplyModifierStack, &Applied);
    const shape::StandIn normals(0xce7430, &cTSCASBodyPartSystem::RecomputeNormals, &Recomputed);
    Rng rng(0xce5830);
    World world(1);
    System system(1);
    shape::VTableAt(system.bytes, 0x1c) = const_cast<void **>(faceTable.data());
    gPart.table = partTable.data();
    int exported[2][2] = {}, nothing = 0;
    for (int run = 0; run < 2000; ++run) {
        Fake target;
        target.table = targetTable.data();
        BuildMeshes(rng());
        for (const auto &mesh : gMeshes) {
            FillNormals(rng(), *mesh);
            for (PartMeshGroup &group : mesh->mGroups)
                for (PartMeshVertex &vertex : group)
                    for (float &value : vertex.mPosition) value = SomeFloat(rng);
        }
        gHasPart = rng() % 8 != 0;
        gLevels.assign(rng() % 4, 0);
        for (uint32_t &level : gLevels) level = rng() % 4;
        const bool hasTarget = rng() % 8 != 0;
        const uint32_t kind = rng() % 8, key = rng() % 3, id = rng() % 5, apply = rng() % 2, write = rng() % 2, junk = rng() << 8;
        Dump dumps[2];
        for (int side = 0; side < 2; ++side) {
            bool result = false;
            RunQuietly(system, world, dumps[side], [&] {
                result = functions[side](system.Get(), hasTarget ? &target : nullptr, kind, key, id, junk | apply, junk | write);
            });
            dumps[side].Part("result") = {result};
            if (side == 0) ++(result && !gLevels.empty() ? exported[apply][write] : nothing);
        }
        if (!Same(ctx, "ExportPartPoints", dumps[0], dumps[1])) break;
    }
    gMeshes.clear();
    if (nothing < 300) ctx.Fail("%d without anything", nothing);
    for (const auto &writes : exported)
        for (const int count : writes)
            if (count < 200) ctx.Fail("a combination came up %d times", count);
}
