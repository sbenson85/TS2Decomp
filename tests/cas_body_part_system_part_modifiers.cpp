// Differential tests for the part modifiers (src/cas/cTSCASBodyPartSystemPartModifiers.cpp and
// src/cas/cTSCASBodyPartSystemModifierLookup.cpp, lanes 261222v and 261222y).
//
// The shapes are real cGeometryDataContainers of this file's own, read by both sides through their slots; the meshes and the
// modifiers are built twice from one seed. The modifiers live in a PartModifierTable, as in the system (+0x74), and have
// offsets, counts and bones of both sides from before, so that a write to the wrong side shows.
//
// Compared: every field of the modifier and of the mesh, each vector's size and capacity, each service block's size and order,
// the net count of heap blocks (the iterators) and the references left on the shape. The offsets one side allocated are freed
// by the image's erase of the table (0xcdc300) on either side's or by our destructor on the image's, taking turns.
//
// ChangeModifierWeight is run with a stand-in for ApplyModifier on both sides (what it is asked for) and with the real one.
//
// GetOrLoadPartModifier runs for real down to the two loaders, the filter, the names and the bone lists' reader; the meshes
// (GetOrLoadPartMesh, verified elsewhere) are the test's, and the skin catalog, the persist system, the catalog's entries,
// their shapes and the bone lists are fakes. What was asked of them, and in which order, is compared; how often an entry was
// asked for its range is not. The tables are erased by the image or by our destructor, taking turns.
//
// Narrowing (ChangeModifierWeight, and ChangeNamedModifierWeight, which calls it): the weights are never NaN. The original's
// comparisons put a NaN on side 1 for either value of the flag (0xce119b, 0xce11b0, 0xce120b, 0xce1220), ours on side 0. The
// weights are a slider's or a saved face's times the catalog entry's scale (0xce1550).
//
// Narrowing (GetOrLoadPartModifier): the first bone of each skeleton has a translation and a rotation. CollectBoneAdjusts (0xcebca0)
// gives a bone without one what was read before it, for the first bone whatever was on the stack.
#include "cas_part_shapes.h"
#include "hook/hooks.h"

#include <iterator>
#include <optional>

using namespace partmesh;

namespace {

// ---- The modifiers ------------------------------------------------------------------------------------------------------

// The table of one modifier, and its place there.
struct Modifiers {
    PartModifierTable table;
    PartModifier &only = table[SurfaceName("a name", 6)][7][1];
};

} // namespace

// ---- The offsets from a shape -------------------------------------------------------------------------------------------

namespace {

struct LoadCounts {
    int emptyMeshes = 0, noOffsets = 0, moved = 0, still = 0, slight = 0, nans = 0, sides[2] = {};
};

template <auto Ours> LoadCounts CompareLoads(difftest::Context &ctx, uint32_t rva, int runs)
{
    using Load = void(__thiscall *)(void *, PartModifier *, const PartMeshEntry *, const PartMeshEntry *, cIGeometryDataContainer *, uint32_t);
    const Load functions[2] = {ctx.Original<Load>(rva), reinterpret_cast<Load>(MemberAddress<Ours>())};
    LoggedAllocator allocator(ctx);
    Rng rng(rva);
    World world(1);
    System system(1);
    const size_t own = LoggedAllocator::live.size(); // the system's
    LoadCounts counts;
    for (int run = 0; run < runs; ++run) {
        const uint32_t shapeSeed = rng(), shapeMeshSeed = rng(), modifierSeed = rng(), side = rng() % 2;
        const uint32_t meshSeed = rng() % 3 ? shapeMeshSeed : rng(); // mostly the same part
        Dump dumps[2], gone[2];
        for (int version = 0; version < 2; ++version) {
            cIGeometryDataContainer *const shape = BuildShape(shapeSeed);
            {
                PartMeshEntry shapeMesh, mesh;
                BuildMesh(shapeMeshSeed, shapeMesh);
                BuildMesh(meshSeed, mesh);
                std::optional<Modifiers> modifiers(std::in_place);
                PartModifier &modifier = modifiers->only;
                FillModifier(modifierSeed, modifier, std::nullopt);
                Run(world, dumps[version], [&] { functions[version](system.Get(), &modifier, &shapeMesh, &mesh, shape, side); });
                dumps[version].Part("the shape's references") = {RefsOf(shape)};
                AddModifier(dumps[version], modifier);
                AddEntry(dumps[version], shapeMesh, nullptr);
                AddEntry(dumps[version], mesh, nullptr);
                if (version == 0) {
                    ++counts.sides[side];
                    counts.emptyMeshes += mesh.mGroups.empty();
                    counts.noOffsets += modifier.mOffsets[side].empty();
                    for (const PartPoint &offset : modifier.mOffsets[side]) {
                        float longest = 0.0f;
                        for (const float value : offset.mXyz) {
                            counts.nans += value != value;
                            longest = (std::max)(longest, std::fabs(value));
                        }
                        ++(longest == 0.0f ? counts.still : longest < 0.00015f ? counts.slight : counts.moved);
                    }
                }
                Run(world, gone[version], [&] {
                    if (version == run % 2) ImageErase(ctx, 0xcdc300, modifiers->table);
                    else modifiers->table.clear();
                });
            }
            shape->Release();
        }
        if (!Same(ctx, "the offsets", dumps[0], dumps[1]) || !Same(ctx, "the modifiers erased", gone[0], gone[1])) break;
    }
    if (LoggedAllocator::live.size() != own) ctx.Fail("%zu service blocks, %zu before", LoggedAllocator::live.size(), own);
    if (counts.emptyMeshes < 100 || counts.noOffsets < 100 || counts.moved < 1000 || counts.still < 1000 || counts.slight < 100 ||
        counts.nans < 20 || counts.sides[0] < 1000 || counts.sides[1] < 1000)
        ctx.Fail("%d empty meshes, %d without offsets, %d moved, %d still, %d just moved, %d NaNs, sides %d and %d",
                 counts.emptyMeshes, counts.noOffsets, counts.moved, counts.still, counts.slight, counts.nans, counts.sides[0],
                 counts.sides[1]);
    return counts;
}

} // namespace

DIFF_TEST(CASMorph_LoadModifierOffsetsByVertexId, 0xce6ba0)
{
    CompareLoads<&cTSCASBodyPartSystem::LoadModifierOffsetsByVertexId>(ctx, 0xce6ba0, 6000);
}

DIFF_TEST(CASMorph_LoadModifierOffsetsByUv, 0xce5cf0)
{
    CompareLoads<&cTSCASBodyPartSystem::LoadModifierOffsetsByUv>(ctx, 0xce5cf0, 10000);
}

// ---- Applying them ------------------------------------------------------------------------------------------------------

namespace {

// Runs `call(version, system, modifier, mesh)` on both sides and compares what it leaves; `seen` looks at the original's.
template <class Call, class Seen>
bool CompareOnMesh(difftest::Context &ctx, const char *what, World &world, System &system, uint32_t meshSeed, uint32_t modifierSeed,
                   Call &&call, Seen &&seen)
{
    Dump dumps[2];
    for (int version = 0; version < 2; ++version) {
        PartMeshEntry mesh, before;
        const size_t vertices = BuildMeshWithBones(meshSeed, mesh);
        BuildMeshWithBones(meshSeed, before);
        PartModifier modifier{};
        // A mesh without vertices gets a modifier with offsets all the same: its bones stay, for want of groups.
        FillModifier(modifierSeed, modifier, vertices != 0 ? std::optional(vertices) : std::nullopt);
        Run(world, dumps[version], [&] { call(version, system.Get(), modifier, mesh); });
        AddModifier(dumps[version], modifier);
        AddEntry(dumps[version], mesh, nullptr);
        if (version == 0) seen(modifier, before, mesh);
    }
    return Same(ctx, what, dumps[0], dumps[1]);
}

} // namespace

DIFF_TEST(CASMorph_ApplyModifier, 0xce1280)
{
    using Apply = void(__thiscall *)(void *, const PartModifier *, float, uint32_t, PartMeshEntry *);
    const Apply functions[2] = {ctx.Original<Apply>(0xce1280),
                                reinterpret_cast<Apply>(MemberAddress<&cTSCASBodyPartSystem::ApplyModifier>())};
    LoggedAllocator allocator(ctx);
    Rng rng(0xce1280);
    World world(1);
    System system(1);
    int moved = 0, bones = 0, nothing = 0, sides[2] = {};
    for (int run = 0; run < 6000; ++run) {
        const uint32_t meshSeed = rng(), modifierSeed = rng(), side = rng() % 2;
        const float weight = SomeWeight(rng);
        const bool same = CompareOnMesh(
            ctx, "ApplyModifier", world, system, meshSeed, modifierSeed,
            [&](int version, cTSCASBodyPartSystem *self, const PartModifier &modifier, PartMeshEntry &mesh) {
                functions[version](self, &modifier, weight, side, &mesh);
            },
            [&](const PartModifier &, const PartMeshEntry &before, const PartMeshEntry &after) {
                const bool vertices = VerticesMoved(before, after), any = BonesMoved(before, after);
                moved += vertices;
                bones += any;
                nothing += !vertices && !any;
                sides[side] += vertices;
            });
        if (!same) return;
    }
    if (moved < 1000 || bones < 500 || nothing < 500 || sides[0] < 500 || sides[1] < 500)
        ctx.Fail("%d moved (sides %d and %d), %d with bones, %d as they were", moved, sides[0], sides[1], bones, nothing);
}

namespace {

void __fastcall LoggedApply(void *self, void *, const PartModifier *modifier, float weight, uint32_t side, PartMeshEntry *mesh)
{
    uint32_t bits;
    std::memcpy(&bits, &weight, 4);
    // Which objects: what they hold, since the two versions have their own.
    Log({0xce1280, uint32_t(reinterpret_cast<uintptr_t>(self)), modifier->mId, mesh->mPartId, uint32_t(mesh->mGroups.size()), bits, side});
}

// Every combination of the two weights' signs, for modifiers of one and two sides and both values of the flag, which has junk
// above its byte.
void CompareChanges(difftest::Context &ctx, const char *what, uint32_t seed, int runs)
{
    using Change = void(__thiscall *)(void *, PartMeshEntry *, const PartModifier *, float, float, uint32_t);
    const Change functions[2] = {ctx.Original<Change>(0xce1150),
                                 reinterpret_cast<Change>(MemberAddress<&cTSCASBodyPartSystem::ChangeModifierWeight>())};
    LoggedAllocator allocator(ctx);
    Rng rng(seed);
    World world(1);
    System system(1);
    int seen[2][2][3][3] = {}; // two sides, the flag, the signs
    for (int run = 0; run < runs; ++run) {
        const uint32_t meshSeed = rng(), modifierSeed = rng(), flag = uint32_t(rng()) << 8 | rng() % 2;
        const float from = SomeWeight(rng), to = SomeWeight(rng);
        const auto sign = [](float weight) { return weight < 0.0f ? 0 : weight == 0.0f ? 1 : 2; };
        const bool same = CompareOnMesh(
            ctx, what, world, system, meshSeed, modifierSeed,
            [&](int version, cTSCASBodyPartSystem *self, const PartModifier &modifier, PartMeshEntry &mesh) {
                functions[version](self, &mesh, &modifier, from, to, flag);
            },
            [&](const PartModifier &modifier, const PartMeshEntry &, const PartMeshEntry &) {
                ++seen[modifier.mTwoSided != 0][flag & 1][sign(from)][sign(to)];
            });
        if (!same) return;
    }
    for (const auto &flags : seen)
        for (const auto &froms : flags)
            for (const auto &tos : froms)
                for (const int count : tos)
                    if (count < 20) ctx.Fail("%s: a combination came up %d times", what, count);
}

} // namespace

DIFF_TEST(CASMorph_ChangeModifierWeightCalls, 0xce1150)
{
    shape::StandIn apply(0xce1280, &cTSCASBodyPartSystem::ApplyModifier, &LoggedApply);
    CompareChanges(ctx, "ChangeModifierWeight's calls", 0xce1150, 8000);
}

DIFF_TEST(CASMorph_ChangeModifierWeight, 0xce1150)
{
    CompareChanges(ctx, "ChangeModifierWeight", 0xce1151, 8000);
}

// ---- LoadModifierOffsets ------------------------------------------------------------------------------------------------

DIFF_TEST(CASMorph_LoadModifierOffsets, 0xce5bf0)
{
    using Load = void(__thiscall *)(void *, PartModifier *, ShapeLevel *, uint32_t);
    const Load functions[2] = {ctx.Original<Load>(0xce5bf0),
                               reinterpret_cast<Load>(MemberAddress<&cTSCASBodyPartSystem::LoadModifierOffsets>())};
    LoggedAllocator allocator(ctx);
    shape::StandIn mesh(0xcf04b0, &cTSCASBodyPartSystem::GetOrLoadPartMesh, &MeshOf);
    Rng rng(0xce5bf0);
    World world(1);
    System system(1);
    int loaded[2][2] = {}, noShapeMesh = 0, noMesh = 0, noContainer = 0;
    for (int run = 0; run < 4000; ++run) {
        const uint32_t shapeSeed = rng(), modifierSeed = rng(), side = rng() % 2, age = rng() % 2 ? 0 : 1 + rng() % 4;
        const bool hasContainer = rng() % 6 != 0;
        uint32_t part[6];
        for (uint32_t &word : part) word = rng() % 8;
        BuildMeshes(rng());
        system.Get()->mAge = age;
        Dump dumps[2];
        for (int version = 0; version < 2; ++version) {
            cIGeometryDataContainer *const shape = BuildShape(shapeSeed);
            ShapeLevel level;
            level.table = LevelTable();
            level.id = 7;
            level.container = hasContainer ? shape : nullptr;
            {
                Modifiers modifiers;
                PartModifier &modifier = modifiers.only;
                FillModifier(modifierSeed, modifier, std::nullopt);
                std::memcpy(&modifier.mShapeKind, part, sizeof(part));
                Run(world, dumps[version], [&] { functions[version](system.Get(), &modifier, &level, side); });
                dumps[version].Part("the shape's references") = {RefsOf(shape), uint32_t(level.refs)};
                AddModifier(dumps[version], modifier);
                if (version == 0) {
                    const auto meshOf = [&](uint32_t kind, uint32_t key) { return gMeshes[(kind + 3 * key + 5 * part[4] + part[5]) % 7].get(); };
                    if (meshOf(part[0], part[2])->mGroups.empty()) ++noShapeMesh;
                    else if (meshOf(part[1], part[3])->mGroups.empty()) ++noMesh;
                    else if (!hasContainer) ++noContainer;
                    else ++loaded[age != 0][side];
                }
            }
            shape->Release();
        }
        if (!Same(ctx, "LoadModifierOffsets", dumps[0], dumps[1])) break;
    }
    gMeshes.clear();
    if (loaded[0][0] < 300 || loaded[0][1] < 300 || loaded[1][0] < 300 || loaded[1][1] < 300 || noShapeMesh < 100 || noMesh < 100 ||
        noContainer < 100)
        ctx.Fail("%d %d %d %d loaded, %d without the shape's mesh, %d without a mesh, %d without a container", loaded[0][0],
                 loaded[0][1], loaded[1][0], loaded[1][1], noShapeMesh, noMesh, noContainer);
}

// ---- GetOrLoadPartModifier ----------------------------------------------------------------------------------------------

namespace {

void __fastcall CatalogFindModifiers(Fake *, void *, SkinPtrVector *out, void *predicate, bool append, int32_t max)
{
    const auto *const filter = static_cast<const cTSSkinBaseFilter *>(static_cast<cITSSkinBaseFilter *>(predicate));
    Log({0x134, uint32_t(out->capacity()), append, uint32_t(max), filter->mCriteria, filter->mSpecies, filter->mAges,
         filter->mGenders, filter->mParts, filter->mRequiredFlags, filter->mExcludedFlags, uint32_t(filter->mName.mString.size())});
    LogKey(filter->mFamily);
    for (const auto &entry : gEntries) out->push_back(entry.get());
}
void AddTable(Dump &dump, const PartModifierTable &table, const PartModifier *result)
{
    AddTree(dump, "names", table);
    for (const auto &[name, parts] : table) {
        dump.Text("a name", name.mText);
        AddTree(dump, "parts", parts);
        for (const auto &[part, levels] : parts) {
            AddTree(dump, "levels", levels);
            for (const auto &[level, modifier] : levels) {
                dump.Part("at") = {part, level, &modifier == result};
                AddModifier(dump, modifier);
            }
        }
    }
}

} // namespace

// Runs of requests on one table: known ones, ones for another part or level of a known name, ones that are not to be loaded; up
// to four entries in every order of ranges, with every part of them missing in turn; both service cells empty and filled.
DIFF_TEST(CASMorph_GetOrLoadPartModifier, 0xcf07a0)
{
    using Get = PartModifier *(__thiscall *)(void *, const char *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
    const Get functions[2] = {ctx.Original<Get>(0xcf07a0),
                              reinterpret_cast<Get>(MemberAddress<&cTSCASBodyPartSystem::GetOrLoadPartModifier>())};
    static const Table catalogTable = MakeTable({{34, Slot(CatalogFindModifiers)}});
    static const Table persistTable = MakeTable({{5, Slot(PersistResource)}});
    LoggedAllocator allocator(ctx);
    const shape::StandIn mesh(0xcf04b0, &cTSCASBodyPartSystem::GetOrLoadPartMesh, &MeshOf);
    const shape::StandIn lists(0xaeb5b0, &nGZSceneGraph::FindDataList, &FindBoneList);
    Rng rng(0xcf07a0);
    int known = 0, notFound = 0, twoSided = 0, sideOne = 0, oneSided = 0, bones[2] = {}, babies = 0, cells[2][2] = {};
    for (int run = 0; run < 1500; ++run) {
        const uint32_t seed = rng(), systemSeed = rng();
        World worlds[2] = {World(seed), World(seed)};
        System systems[2] = {System(systemSeed), System(systemSeed)};
        for (int side = 0; side < 2; ++side) {
            worlds[side].catalog.table = catalogTable.data();
            worlds[side].persist.table = persistTable.data();
            new (&systems[side].Get()->mModifiers) PartModifierTable;
        }
        const auto tableOf = [&](int side) -> PartModifierTable & {
            return systems[side].Get()->mModifiers;
        };
        BuildMeshes(rng());
        const uint32_t someId = rng() % 5;
        for (int step = 0; step < 14; ++step) {
            const char *const name = kNames[rng() % 8 ? rng() % 3 : rng() % std::size(kNames)];
            const uint32_t kind = Pick(rng, {3, 7, 3, 5, uint32_t(rng() % 7)}), key = rng() % 3;
            const uint32_t id = rng() % 3 ? someId : rng() % 5, partId = Pick(rng, {0, 0, 0, 1, 2});
            const uint32_t load = rng() << 8 | (rng() % 12 != 0); // the caller's byte
            const uint32_t age = rng() % 5, entries = rng();
            const bool persistCached = rng() % 2, catalogCached = rng() % 2;
            Dump dumps[2];
            for (int side = 0; side < 2; ++side) {
                BuildEntries(entries);
                worlds[side].cached = persistCached;
                worlds[side].catalogCached = catalogCached;
                cTSCASBodyPartSystem *const system = systems[side].Get();
                system->mAge = age;
                PartModifier *result = nullptr;
                Run(worlds[side], dumps[side], [&] {
                    result = functions[side](system, name, kind, key, id, partId, load);
                    const difftest::NotCounted quiet;
                    dumps[side].Part("cells") = {*GameAddress<void *>(0x10faf6c) == &worlds[side].persist,
                                                 *GameAddress<void *>(0x10faf74) == &worlds[side].catalog};
                });
                AddEntryRefs(dumps[side]);
                AddTable(dumps[side], tableOf(side), result);
                if (side == 1) continue;
                known += LoggedAllocator::log.empty();
                if (gLog.empty()) continue;
                ++cells[persistCached][catalogCached];
                notFound += gEntries.empty();
                babies += kind == 5 && !gEntries.empty();
                twoSided += result->mTwoSided;
                sideOne += result->mOffsets[0].empty() && !result->mOffsets[1].empty();
                oneSided += !result->mOffsets[0].empty() && result->mOffsets[1].empty();
                for (int s = 0; s < 2; ++s) bones[s] += !result->mBones[s].empty();
            }
            if (!Same(ctx, "GetOrLoadPartModifier", dumps[0], dumps[1])) {
                run = 1500;
                break;
            }
        }
        Dump gone[2];
        for (int side = 0; side < 2; ++side) {
            Run(worlds[side], gone[side], [&] {
                if (side == run % 2) ImageErase(ctx, 0xcdc300, tableOf(side));
                else tableOf(side).clear();
            });
            tableOf(side).~PartModifierTable();
        }
        if (!Same(ctx, "the modifiers erased", gone[0], gone[1])) break;
    }
    gEntries.clear();
    gMeshes.clear();
    if (known < 500 || notFound < 300 || twoSided < 100 || sideOne < 20 || oneSided < 300 || bones[0] < 200 || bones[1] < 50 ||
        babies < 100)
        ctx.Fail("%d known, %d not found, %d with two sides, %d with side 1 alone, %d with side 0 alone, %d and %d with bones, %d of babies",
                 known, notFound, twoSided, sideOne, oneSided, bones[0], bones[1], babies);
    for (const auto &persist : cells)
        for (const int count : persist)
            if (count < 100) ctx.Fail("a state of the service cells came up %d times", count);
    if (!LoggedAllocator::live.empty()) ctx.Fail("%zu service blocks left", LoggedAllocator::live.size());
}

// ---- ChangeNamedModifierWeight ------------------------------------------------------------------------------------------

namespace {

PartModifier *gModifier;
PartModifier *__fastcall ModifierNamed(void *self, void *, const char *name, uint32_t kind, uint32_t key, uint32_t id, uint32_t partId,
                                       bool load)
{
    Log({0xcf07a0, uint32_t(reinterpret_cast<uintptr_t>(self)), kind, key, id, partId, load, uint32_t(std::strlen(name))});
    for (; *name; ++name) Log({uint32_t(uint8_t(*name))});
    return gModifier;
}

} // namespace

DIFF_TEST(CASMorph_ChangeNamedModifierWeight, 0xce1550)
{
    using Change = void(__thiscall *)(void *, const BodyPartEntry *, PartMeshEntry *, float, float);
    const Change functions[2] = {ctx.Original<Change>(0xce1550),
                                 reinterpret_cast<Change>(MemberAddress<&cTSCASBodyPartSystem::ChangeNamedModifierWeight>())};
    LoggedAllocator allocator(ctx);
    const shape::StandIn lookup(0xcf07a0, &cTSCASBodyPartSystem::GetOrLoadPartModifier, &ModifierNamed);
    Rng rng(0xce1550);
    World world(1);
    System system(1);
    int seen[2][3][3] = {}, same = 0, empty = 0, moved = 0; // the record's kind, the signs
    for (int run = 0; run < 8000; ++run) {
        const uint32_t meshSeed = rng(), modifierSeed = rng();
        const float from = SomeWeight(rng), to = rng() % 8 ? SomeWeight(rng) : from;
        const uint32_t part[3] = {uint32_t(rng()), uint32_t(rng()), uint32_t(rng())};
        const std::string name = kNames[rng() % std::size(kNames)];
        BodyPartEntry record;
        record.mKind = int32_t(Pick(rng, {2, 7, 2, 7, 0x102}));
        record.mName.mString = name;
        const auto sign = [](float weight) { return weight < 0.0f ? 0 : weight == 0.0f ? 1 : 2; };
        const bool equal = CompareOnMesh(
            ctx, "ChangeNamedModifierWeight", world, system, meshSeed, modifierSeed,
            [&](int version, cTSCASBodyPartSystem *self, PartModifier &modifier, PartMeshEntry &mesh) {
                mesh.mKind = part[0];
                mesh.mKey = part[1];
                mesh.mId = part[2];
                gModifier = &modifier;
                functions[version](self, &record, &mesh, from, to);
            },
            [&](const PartModifier &, const PartMeshEntry &before, const PartMeshEntry &after) {
                same += from == to;
                empty += from != to && after.mGroups.empty();
                moved += VerticesMoved(before, after);
                if (from != to && !after.mGroups.empty()) ++seen[record.mKind == 2][sign(from)][sign(to)];
            });
        if (!equal) return;
    }
    if (same < 500 || empty < 500 || moved < 1000) ctx.Fail("%d the same weight, %d without groups, %d moved", same, empty, moved);
    for (const auto &froms : seen)
        for (int i = 0; i < 9; ++i)
            if (i != 4 && froms[i / 3][i % 3] < 20) ctx.Fail("signs %d to %d came up %d times", i / 3, i % 3, froms[i / 3][i % 3]);
}