#pragma once
// The shapes, the part meshes and the skin catalog's entries of the tests that build a part's modifiers and archetypes
// (cas_body_part_system_part_modifiers.cpp, ..._archetypes.cpp and ..._modifier_stack.cpp), over the world of cas_part_mesh_world.h.
//
// The shapes are real cGeometryDataContainers, read by both sides through their slots; the entries, their shapes' levels and their
// skeletons are fakes that log what is asked of them.
#include "cas_part_mesh_world.h"
#include "cas/cTSPartModifierEntry.h"

#include <cmath>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>

namespace partmesh {

inline constexpr float kNaN = std::numeric_limits<float>::quiet_NaN();
inline constexpr float kTolerance = 0.0001f;

template <size_t N> float PickFloat(Rng &rng, const float (&values)[N]) { return values[rng() % N]; }

// ---- What the meshes and the shapes have in common ---------------------------------------------------------------------

inline uint32_t SomeId(Rng &rng) { return Pick(rng, {0, 0, 1, 2, 3, 0x7fffffff, 0x80000000, 0xffffffff}); }

// Few enough places that vertices meet, with differences below, at and just above the tolerance.
inline float Coordinate(Rng &rng, bool odd)
{
    if (odd && rng() % 24 == 0) return kNaN;
    static constexpr float kPlaces[] = {0.0f, 0.0f, 0.5f, -0.25f};
    static constexpr float kSteps[] = {0.0f, 0.0f, 0.0f, 0.00006f, -0.00006f, kTolerance, 0.00012f, 0.0002f};
    return PickFloat(rng, kPlaces) + PickFloat(rng, kSteps);
}
inline float Position(Rng &rng, bool odd)
{
    if (odd && rng() % 24 == 0) return kNaN;
    static constexpr float kPlaces[] = {0.0f, 0.0f, 0.0f, 1.0f, -3.5f};
    static constexpr float kSteps[] = {0.0f, 0.0f, 0.0f, 0.00005f, -0.00005f, kTolerance, -kTolerance, 0.0002f, -0.4f};
    return PickFloat(rng, kPlaces) + PickFloat(rng, kSteps);
}

// ---- The shapes ---------------------------------------------------------------------------------------------------------

// One to three linkages with or without each of the elements (and near misses among them, and with or without alias lists),
// and up to four groups, some empty. Normals only when asked for: modifiers have none.
inline cIGeometryDataContainer *BuildShape(uint32_t seed, bool normals = false)
{
    Rng rng(seed);
    const bool odd = rng() % 6 == 0;
    void *face = nullptr;
    cGeometryDataContainer::Create()->QueryInterface(cIGeometryDataContainer::kIid, &face);
    auto *const shape = static_cast<cIGeometryDataContainer *>(face);
    const auto addElement = [&](uint32_t identity, uint32_t repetition, uint32_t format, const std::vector<uint32_t> &words) {
        const uint32_t index = shape->AddElement(identity, repetition, format, rng() % 3);
        const uint32_t width = format == kBlockFormatUv ? 2 : format == kBlockFormatPoint ? 3 : 1;
        shape->SetElementData(index, uint32_t(words.size()) / width, words.data(), uint32_t(words.size() * 4), nullptr, 0);
        return uint16_t(index);
    };
    const auto draw = [&](uint32_t count, auto &&value) {
        std::vector<uint32_t> words(count);
        for (uint32_t &word : words) {
            const auto drawn = value();
            std::memcpy(&word, &drawn, 4);
        }
        return words;
    };
    std::vector<uint32_t> vertexCounts;
    const uint32_t linkages = 1 + rng() % 3;
    for (uint32_t l = 0; l < linkages; ++l) {
        const uint32_t vertices = 3 + rng() % 8, entries = vertices + rng() % 3;
        const auto points = [&] { return draw(entries * 3, [&] { return Position(rng, odd); }); };
        const auto uvs = [&] { return draw(entries * 2, [&] { return Coordinate(rng, odd); }); };
        const auto ids = [&] { return draw(entries, [&] { return SomeId(rng); }); };
        std::vector<uint16_t> elements;
        if (rng() % 3 == 0) elements.push_back(addElement(kElementPosition, 1, kBlockFormatPoint, points()));
        if (rng() % 3 == 0) elements.push_back(addElement(kElementUv, 1, kBlockFormatUv, uvs()));
        if (rng() % 3 == 0) elements.push_back(addElement(kElementVertexId, 1, kBlockFormatWord, ids()));
        if (rng() % 3 == 0) elements.push_back(addElement(kElementSeamVertexId, 0, kBlockFormatWord, ids()));
        if (rng() % 8 != 0) elements.push_back(addElement(kElementPosition, 0, kBlockFormatPoint, points()));
        if (rng() % 8 != 0) elements.push_back(addElement(kElementUv, 0, kBlockFormatUv, uvs()));
        if (rng() % 8 != 0) elements.push_back(addElement(kElementVertexId, 0, kBlockFormatWord, ids()));
        if (normals && rng() % 3 == 0) elements.push_back(addElement(kElementNormal, 1, kBlockFormatPoint, points()));
        if (normals && rng() % 8 != 0) elements.push_back(addElement(kElementNormal, 0, kBlockFormatPoint, points()));
        std::shuffle(elements.begin(), elements.end(), rng);
        shape->AddLinkage();
        for (const uint16_t element : elements) shape->AddLinkageElement(l, element);
        shape->SetLinkageReferencedSize(l, vertices);
        for (uint32_t which = 0; which < 3; ++which) {
            if (rng() % 3 == 0) continue; // no list: the vertex's own number
            std::vector<uint16_t> aliases(vertices);
            for (uint16_t &alias : aliases) alias = uint16_t(rng() % entries);
            shape->SetLinkageAliases(l, which, aliases.data(), vertices);
        }
        vertexCounts.push_back(vertices);
    }
    for (uint32_t groups = rng() % 5, g = 0; g < groups; ++g) {
        const uint32_t l = rng() % linkages;
        shape->AddGroup(2, "group", l, 0);
        std::vector<uint16_t> corners(rng() % 6 == 0 ? 0 : 3 * (1 + rng() % 5));
        for (uint16_t &corner : corners) corner = uint16_t(rng() % vertexCounts[l]);
        if (!corners.empty()) shape->SetGroupVertexIndices(g, corners.data(), uint32_t(corners.size()));
    }
    return shape;
}

// ---- The meshes ---------------------------------------------------------------------------------------------------------

inline void BuildMesh(uint32_t seed, PartMeshEntry &mesh)
{
    Rng rng(seed);
    const bool odd = rng() % 6 == 0;
    mesh.mGroups.resize(rng() % 5);
    for (PartMeshGroup &group : mesh.mGroups) {
        group.resize(rng() % 7);
        for (PartMeshVertex &vertex : group) {
            for (float &value : vertex.mPosition) value = 9.0f; // not what the offsets are measured to
            for (float &value : vertex.mBase) value = -9.0f;
            for (float &value : vertex.mOrigin) value = Position(rng, odd);
            for (float &value : vertex.mUv) value = Coordinate(rng, odd);
            vertex.mVertexId = SomeId(rng);
            vertex.mSeamVertexId = SomeId(rng);
        }
    }
}

inline float SomeFloat(Rng &rng) { return float(int(rng() % 20001) - 10000) / 10000.0f; }

inline void BuildBones(Rng &rng, BoneAdjustVector &bones)
{
    bones.resize(rng() % 5);
    for (BoneAdjust &bone : bones) {
        bone.mBoneName.mString = kBones[rng() % std::size(kBones)];
        for (float &value : bone.mTranslation) value = SomeFloat(rng);
        for (float &value : bone.mRotation) value = SomeFloat(rng);
        bone.mRotation[3] += 2.0f; // never without a length
    }
}

inline uint32_t RefsOf(cIGeometryDataContainer *container)
{
    container->AddRef();
    return container->Release();
}

inline constexpr float kWeights[] = {0.0f, 0.0f, 0.0f, -0.0f, 1.0f, -1.0f, 0.5f, -0.5f, 0.3f, -0.7f, 2.0f, 1e-40f, -1e-40f};

inline float SomeWeight(Rng &rng) { return rng() % 3 ? PickFloat(rng, kWeights) : SomeFloat(rng); }

// A mesh with bones, at level 0 more often than not.
inline size_t BuildMeshWithBones(uint32_t seed, PartMeshEntry &mesh)
{
    BuildMesh(seed, mesh);
    Rng rng(~seed);
    size_t vertices = 0;
    for (PartMeshGroup &group : mesh.mGroups) {
        vertices += group.size();
        for (PartMeshVertex &vertex : group)
            for (float &value : vertex.mPosition) value = rng() % 8 ? SomeFloat(rng) : -0.0f; // adding 0 to it would show
    }
    mesh.mPartId = Pick(rng, {0, 0, 1, 0x100});
    BuildBones(rng, mesh.mBones);
    BuildBones(rng, mesh.mBaseBones);
    return vertices;
}

// Gives the mesh's vertices normals and loaded normals of their own.
inline void FillNormals(uint32_t seed, PartMeshEntry &mesh)
{
    Rng rng(seed);
    for (PartMeshGroup &group : mesh.mGroups) {
        for (PartMeshVertex &vertex : group) {
            for (float &value : vertex.mNormal) value = SomeFloat(rng);
            for (float &value : vertex.mLoadedNormal) value = SomeFloat(rng);
        }
    }
}

inline bool VerticesMoved(const PartMeshEntry &before, const PartMeshEntry &after)
{
    for (size_t g = 0; g < after.mGroups.size(); ++g)
        for (size_t i = 0; i < after.mGroups[g].size(); ++i)
            if (std::memcmp(before.mGroups[g][i].mPosition, after.mGroups[g][i].mPosition, 12) != 0) return true;
    return false;
}
inline bool BonesMoved(const PartMeshEntry &before, const PartMeshEntry &after)
{
    for (size_t i = 0; i < after.mBones.size(); ++i)
        if (std::memcmp(before.mBones[i].mTranslation, after.mBones[i].mTranslation, 28) != 0) return true;
    return false;
}

// ---- The modifiers ------------------------------------------------------------------------------------------------------

// A modifier with something in every field; `offsets` per side, or any number.
inline void FillModifier(uint32_t seed, PartModifier &modifier, std::optional<size_t> offsets)
{
    Rng rng(seed);
    modifier.mName.mString = "a modifier whose name is longer than the short strings hold";
    for (uint32_t *word : {&modifier.mShapeKind, &modifier.mKind, &modifier.mShapeKey, &modifier.mKey, &modifier.mId, &modifier.mPartId})
        *word = rng();
    modifier.mTwoSided = uint8_t(Pick(rng, {0, 1, 1, 0x80}));
    modifier.mPositiveScale = SomeFloat(rng);
    modifier.mNegativeScale = SomeFloat(rng);
    for (uint32_t side = 0; side < PartModifier::kSides; ++side) {
        modifier.mHasVertexIdElement[side] = uint8_t(rng());
        modifier.mCounts[side] = {uint32_t(rng()), uint32_t(rng()), uint32_t(rng())};
        modifier.mOffsets[side].resize(offsets ? (rng() % 6 ? *offsets : 0) : rng() % 8);
        for (PartPoint &offset : modifier.mOffsets[side])
            for (float &value : offset.mXyz) value = SomeFloat(rng);
        BuildBones(rng, modifier.mBones[side]);
    }
}

inline void AddModifier(Dump &dump, const PartModifier &modifier)
{
    dump.Text("name", modifier.mName);
    dump.Words("the part", &modifier.mShapeKind, 0x18);
    dump.Part("two sided") = {modifier.mTwoSided, modifier.mHasVertexIdElement[0], modifier.mHasVertexIdElement[1]};
    dump.Words("scales", &modifier.mPositiveScale, 8);
    dump.Words("counts", modifier.mCounts, sizeof(modifier.mCounts));
    for (const PartPointVector &offsets : modifier.mOffsets) {
        dump.Part("offsets") = {uint32_t(offsets.size()), uint32_t(offsets.capacity())};
        dump.Words("their values", offsets.data(), offsets.size() * sizeof(PartPoint));
    }
    for (const BoneAdjustVector &bones : modifier.mBones) AddBones(dump, "modifier's bones", bones);
}

// ---- What the part meshes' look-up and the shapes' levels answer ----------------------------------------------------------

// The part meshes both sides are given, one of them without groups and one without vertices: which one goes by what is asked
// for.
inline std::vector<std::unique_ptr<PartMeshEntry>> gMeshes;
inline PartMeshEntry *__fastcall MeshOf(void *, void *, uint32_t kind, uint32_t key, uint32_t id, uint32_t partId)
{
    Log({0xcf04b0, kind, key, id, partId});
    return gMeshes[(kind + 3 * key + 5 * id + partId) % gMeshes.size()].get();
}
inline void BuildMeshes(uint32_t seed)
{
    Rng rng(seed);
    gMeshes.clear();
    for (int i = 0; i < 7; ++i) {
        PartMeshEntry &mesh = *gMeshes.emplace_back(std::make_unique<PartMeshEntry>());
        if (i == 0) continue;
        BuildMesh(rng(), mesh);
        if (i == 1) {
            mesh.mGroups.clear();
            mesh.mGroups.resize(1);
        }
        BuildBones(rng, mesh.mBones);
        BuildBones(rng, mesh.mBaseBones);
    }
}

// A level of a shape: its container, if it has one.
struct ShapeLevel : Fake {
    cIGeometryDataContainer *container = nullptr;
};
inline bool __fastcall LevelContainer(ShapeLevel *self, void *, cIGeometryDataContainer **out)
{
    Log({0x139, self->id, uint32_t(*out != nullptr)});
    if (self->container == nullptr) return false;
    *out = self->container;
    self->container->AddRef();
    return true;
}
inline const void *const *LevelTable()
{
    static const Table table = MakeTable({{39, Slot(LevelContainer)}});
    return table.data();
}

// ---- The catalog's entries and the persist system -------------------------------------------------------------------------

struct EntryShape;
struct EntryPart : Fake {
    EntryShape *owner = nullptr;
};
// One modifier or archetype entry of the catalog, its shape with up to two levels, and its skeleton.
struct EntryShape : Fake {
    Key shapeKey = {}, skeletonKey = {};
    uint32_t age = 0, gender = 0, range = 0;
    float positiveScale = 0.0f, negativeScale = 0.0f;
    bool hasShape = true, hasSkeleton = true, hasLevel[2] = {true, true};
    EntryPart shape, skeleton;
    ShapeLevel levels[2];
    ~EntryShape()
    {
        for (ShapeLevel &level : levels)
            if (level.container != nullptr) level.container->Release();
    }
};
inline std::vector<std::unique_ptr<EntryShape>> gEntries;

inline const Key *__fastcall EntryShapeKey(EntryShape *self, void *)
{
    Log({0x104, self->id});
    return &self->shapeKey;
}
inline const Key *__fastcall EntrySkelKey(EntryShape *self, void *)
{
    Log({0x105, self->id});
    return &self->skeletonKey;
}
// The three words are 16 bits wide: junk above.
inline uint32_t __fastcall EntryAge(EntryShape *self, void *) { return self->age; }
inline uint32_t __fastcall EntryGender(EntryShape *self, void *) { return self->gender; }
inline uint32_t __fastcall EntryRange(EntryShape *self, void *) { return self->range; }
inline float __fastcall EntryPositiveScale(EntryShape *self, void *)
{
    Log({0x113, self->id});
    return self->positiveScale;
}
inline float __fastcall EntryNegativeScale(EntryShape *self, void *)
{
    Log({0x114, self->id});
    return self->negativeScale;
}
inline uint32_t __fastcall EntryLoadNamedParts(EntryPart *self, void *)
{
    Log({0x143, self->owner->id});
    return 0;
}
inline Fake *__fastcall EntryLevel(EntryPart *self, void *, uint32_t lod)
{
    Log({0x148, self->owner->id, lod});
    return lod < 2 && self->owner->hasLevel[lod] ? &self->owner->levels[lod] : nullptr;
}

inline uint32_t __fastcall PersistResource(Fake *, void *, const Key *key, uint32_t iid, void **out, uint32_t a4, uint32_t a5)
{
    Log({0x205, iid, uint32_t(*out != nullptr), a4, a5});
    LogKey(*key);
    for (const auto &entry : gEntries) {
        Fake *answer = nullptr;
        if (iid == cIShape::kIid && entry->hasShape && std::memcmp(&entry->shapeKey, key, sizeof(Key)) == 0) answer = &entry->shape;
        if (iid == nGZSceneGraph::cICompositionTreeNode::kIid && entry->hasSkeleton &&
            std::memcmp(&entry->skeletonKey, key, sizeof(Key)) == 0) {
            answer = &entry->skeleton;
            // A bone without a translation or rotation keeps the one read before it, so each skeleton's first has both.
            gWorld->translationRead = gWorld->rotationRead = false;
        }
        if (answer == nullptr) continue;
        ++answer->refs;
        *out = answer;
        return 1;
    }
    return 0;
}

inline void BuildEntries(uint32_t seed, bool normals = false)
{
    static const Table entryTable =
        MakeTable({{4, Slot(EntryShapeKey)}, {5, Slot(EntrySkelKey)}, {7, Slot(EntryAge)}, {8, Slot(EntryGender)},
                   {9, Slot(EntryRange)}, {13, Slot(EntryPositiveScale)}, {14, Slot(EntryNegativeScale)}});
    static const Table shapeTable = MakeTable({{43, Slot(EntryLoadNamedParts)}, {48, Slot(EntryLevel)}});
    static const Table skeletonTable = MakeTable({});
    Rng rng(seed);
    gEntries.clear();
    const bool sound = rng() % 3 != 0; // nothing missing
    for (uint32_t n = rng() % 5; n != 0; --n) {
        EntryShape &entry = *gEntries.emplace_back(std::make_unique<EntryShape>());
        const uint32_t id = 100 * uint32_t(gEntries.size());
        entry.table = entryTable.data();
        entry.id = id;
        entry.shapeKey = {uint32_t(rng()), uint32_t(rng()), id, uint32_t(rng())};
        if (rng() % 6 != 0) { // a key of one word alone is one too
            entry.skeletonKey = {0, 0, 0, 0};
            reinterpret_cast<uint32_t *>(&entry.skeletonKey)[rng() % 4] = id;
        }
        entry.age = rng() << 16 | Pick(rng, {0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40});
        entry.gender = rng() << 16 | rng() % 4;
        entry.range = rng() << 16 | (rng() & 0xfffc) | Pick(rng, {1, 2, 1, 2, 1, 2, 3, 0});
        entry.positiveScale = SomeFloat(rng);
        entry.negativeScale = SomeFloat(rng);
        entry.hasShape = sound || rng() % 4 != 0;
        entry.hasSkeleton = rng() % 5 != 0;
        entry.shape.table = shapeTable.data();
        entry.skeleton.table = skeletonTable.data();
        entry.skeleton.id = id + 50;
        entry.shape.owner = entry.skeleton.owner = &entry;
        for (uint32_t lod = 0; lod < 2; ++lod) {
            entry.hasLevel[lod] = sound || rng() % 4 != 0;
            entry.levels[lod].table = LevelTable();
            entry.levels[lod].id = id + lod;
            const uint32_t shapeSeed = rng();
            if (rng() % 6 != 0) entry.levels[lod].container = BuildShape(shapeSeed, normals);
        }
    }
}
inline void AddEntryRefs(Dump &dump)
{
    std::vector<uint32_t> &words = dump.Part("the entries' references");
    for (const auto &entry : gEntries) {
        for (const Fake *fake : {static_cast<const Fake *>(entry.get()), static_cast<const Fake *>(&entry->shape),
                                 static_cast<const Fake *>(&entry->skeleton), static_cast<const Fake *>(&entry->levels[0]),
                                 static_cast<const Fake *>(&entry->levels[1])})
            words.push_back(uint32_t(fake->refs));
        for (const ShapeLevel &level : entry->levels)
            if (level.container != nullptr) words.push_back(RefsOf(level.container));
    }
}

inline constexpr const char *kNames[] = {"0C93E3DE-1C0503CD-EC933B3D-0C93E3DA", "{0c93e3de-1c0503cd-ec933b3d-0c93e3da}", "00000001", "",
                                         "not a GUID"};

} // namespace partmesh
