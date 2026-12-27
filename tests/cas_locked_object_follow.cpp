// Differential tests for what a worn mesh does once it is made (cTSCASLockedObject, src/cas/cTSCASLockedObject.cpp): whom it was
// worked out for 0xcff060, its materials 0xcff160 and 0xd022d0, and how it follows the part it is worn on 0xd02610; with the key's
// constructor 0xcfde80 and comparison 0xcfe480 (src/cas/cTSCASLockedObjectData.cpp).
//
// The objects and their data are our classes on both sides: the image's functions read their fields and count them. Data for the
// part to be followed is worked out by our cTSCASLockedObjectData::Build in cas_locked_object_world.h's world, and the geometry
// is in real cGeometryDataContainers, written out whole afterwards. The persist system and the shape are fakes that log.
//
// Narrowings:
// - 0xd022d0: the persist system is always in its cell: 0xd02303 asks for it even with nothing to load, ours when it loads.
// - 0xd02610: the data and the geometry fit each other, as Build made the one from the other: the points it anchors to other
//   points, the ids of its points and the elements they name are used unchecked (0xd02add, 0xd0328b on), as ours are.
#include "cas_locked_object_world.h"
#include "cas_part_textures.h"
#include "fuzz_helpers.h"

#include "cas/cTSCASLockedObjectManager.h"

#include <new>

namespace {

using namespace casdata;
using namespace nTSCASCore;
using lockedfx::EnterLocked;
using lockedfx::LockedWorld;
using lockedfx::Services;
using partmesh::Fake;
using partmesh::MakeTable;
using partmesh::Slot;
using partmesh::Table;

using Object = cRZAutoRefCount<cTSCASLockedObject>;

cRZAutoRefCount<cTSCASLockedObjectData> NewData() { return cRZAutoRefCount<cTSCASLockedObjectData>(new cTSCASLockedObjectData); }

void LogCalls(const partmesh::World &world)
{
    for (const uint32_t word : partmesh::gLog) Ev(word);
    partmesh::Dump dump;
    world.AddRefs(dump);
    for (const uint32_t refs : dump.parts[0].second) Ev(refs);
}

} // namespace

// ---- The key ---------------------------------------------------------------------------------------------------------------

DIFF_TEST(CASLockedObject_KeyConstruct, 0xcfde80)
{
    using Key = cGZPersistResourceKey;
    const auto construct = ctx.Original<void *(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, const Key *, const Key *,
                                                             const Key *)>(0xcfde80);
    for (const uint32_t seed : fuzz::Seeds(200)) {
        std::mt19937 rng(seed);
        uint32_t w[5];
        for (uint32_t &word : w) word = rng();
        const Key skin = RandomKey(rng), hair = RandomKey(rng), part = RandomKey(rng);
        alignas(LockedObjectKey) uint8_t blocks[2][sizeof(LockedObjectKey)];
        std::memset(blocks, 0xcd, sizeof(blocks));
        ++ctx.cases;
        if (construct(blocks[0], w[0], w[1], w[2], w[3], w[4], &skin, &hair, &part) != blocks[0]) ctx.Fail("the pointer handed back");
        ::new (blocks[1]) LockedObjectKey(w[0], w[1], w[2], w[3], w[4], skin, hair, part);
        if (std::memcmp(blocks[0], blocks[1], sizeof(blocks[0])) != 0) ctx.Fail("key %u", seed);
    }
}

DIFF_TEST(CASLockedObject_KeyEquals, 0xcfe480)
{
    const auto equals = ctx.Original<uint8_t(__thiscall *)(const LockedObjectKey *, const LockedObjectKey *)>(0xcfe480);
    constexpr uint32_t kWords = sizeof(LockedObjectKey) / 4;
    uint32_t same = 0, apart[kWords] = {};
    for (const uint32_t seed : fuzz::Seeds(20000)) {
        std::mt19937 rng(seed);
        LockedObjectKey a;
        FillKey(a, rng);
        LockedObjectKey b = a;
        const uint32_t changed = rng() % 4 == 0 ? kWords : rng() % kWords;
        if (changed < kWords) reinterpret_cast<uint32_t *>(&b)[changed] ^= 1u << rng() % 32;
        ++ctx.cases;
        const bool original = equals(&a, &b) != 0;
        if (original != (a == b)) return ctx.Fail("pair %u, word %u changed: %d", seed, changed, original);
        if (original) ++same;
        else ++apart[changed];
    }
    fuzz::RequireOccurred(ctx, "equal keys", same, 1000);
    for (const uint32_t times : apart) fuzz::RequireOccurred(ctx, "keys apart in one word", times, 100);
}

// ---- The object's data ---------------------------------------------------------------------------------------------------------

DIFF_TEST(CASLockedObject_WornBy, 0xcff060)
{
    const auto original = ctx.Original<const LockedObjectKey *(__thiscall *)(const cTSCASLockedObject *)>(0xcff060);
    Heap heap(ctx);
    for (const uint32_t seed : fuzz::Seeds(40)) {
        Compare(ctx, "WornBy", seed, [&](int side) {
            std::mt19937 rng(seed);
            const Object object(new cTSCASLockedObject);
            if (seed % 4 != 0) {
                object->mData = NewData();
                FillKey(object->mData->mWornBy, rng);
            }
            const LockedObjectKey *const key = side ? &object->WornBy() : original(object.Get());
            Ev(object->mData && key == &object->mData->mWornBy);
            LogWornBy(*key);
        });
    }
}

DIFF_TEST(CASLockedObject_MaterialOf, 0xcff160)
{
    const auto original = ctx.Original<const char *(__thiscall *)(const cTSCASLockedObject *, const char *)>(0xcff160);
    static constexpr const char *kAsked[] = {"face", "Face", "glasses", "a subset name longer than the string's own sixteen bytes", "b", ""};
    Heap heap(ctx);
    uint32_t found = 0, missing = 0;
    for (const uint32_t seed : fuzz::Seeds(3000)) {
        std::mt19937 rng(seed);
        const Object object(new cTSCASLockedObject);
        if (rng() % 8 != 0) {
            object->mData = NewData();
            Fill(object->mData.Get(), rng);
            object->mData->mRefCount = 1;
        }
        const char *const subset = rng() % 10 == 0 ? nullptr : kAsked[rng() % std::size(kAsked)];
        ++ctx.cases;
        const char *const expected = original(object.Get(), subset), *const actual = object->MaterialOf(subset);
        if (expected != actual) return ctx.Fail("seed %u: %s, ours %s", seed, expected ? expected : "(null)", actual ? actual : "(null)");
        ++(actual ? found : missing);
    }
    fuzz::RequireOccurred(ctx, "a material", found, 300);
    fuzz::RequireOccurred(ctx, "no material", missing, 300);
}

// ---- The materials for a coat colour ----------------------------------------------------------------------------------------------

namespace {

// The persist system has one shape and cas_part_textures.h's materials.
struct ShapeStore {
    Fake shape;
    cGZPersistResourceKey key = {7, 8, 9, 10};
    bool isThere = true;
};
ShapeStore *gStore;

uint32_t __fastcall GetShapeOrMaterial(Fake *self, void *, const cGZPersistResourceKey *key, uint32_t iid, void **out, uint32_t a, uint32_t b)
{
    if (iid != nGZSceneGraph::cIShape::kIid) return partmesh::textures::GetMaterial(self, nullptr, key, iid, out, a, b);
    partmesh::Log({0x105, uint32_t(*out != nullptr), a, b});
    partmesh::LogKey(*key);
    if (!gStore->isThere || std::memcmp(key, &gStore->key, sizeof(*key)) != 0) return fuzz::DirtyBool(false);
    ++gStore->shape.refs;
    *out = &gStore->shape;
    return fuzz::DirtyBool(true);
}
uint32_t __fastcall BindMaterial(Fake *, void *, const char *material, const char *subset)
{
    partmesh::Log({0x134});
    partmesh::textures::LogText(material);
    partmesh::textures::LogText(subset);
    return 0;
}

} // namespace

DIFF_TEST(CASLockedObject_WearCoatColor, 0xd022d0)
{
    using Wear = void(__thiscall *)(cTSCASLockedObject *, const cTSCASLockedObjectManager *, int32_t);
    const auto original = ctx.Original<Wear>(0xd022d0);
    static const Table persistTable = MakeTable({{5, Slot(GetShapeOrMaterial)}});
    static const Table shapeTable = MakeTable({{34, Slot(BindMaterial)}});
    partmesh::textures::ForgetTextures(); // another test's
    Heap heap(ctx);
    const cTSCASLockedObjectManager manager;
    uint32_t loaded = 0, kept = 0, otherColor = 0, rebound = 0, unnamed = 0;
    for (const uint32_t seed : fuzz::Seeds(8000)) {
        Compare(ctx, "WearCoatColor", seed, [&](int side) {
            std::mt19937 rng(seed);
            partmesh::textures::TextureWorld world;
            world.persist.table = persistTable.data();
            partmesh::textures::BuildMaterials(rng());
            ShapeStore store;
            store.shape.table = shapeTable.data();
            store.isThere = rng() % 12 != 0;
            gStore = &store;

            const Object object(new cTSCASLockedObject);
            if (rng() % 16 != 0) {
                cTSCASLockedObjectData &data = *(object->mData = NewData()).Get();
                if (rng() % 8 != 0) data.mShapeKey = rng() % 8 != 0 ? store.key : RandomKey(rng);
                for (uint32_t i = rng() % 4; i > 0; --i) {
                    std::vector<LockedMaterial> &materials = data.mMaterialsByCoatColor[int32_t(rng() % 5) - 2];
                    for (uint32_t n = rng() % 4; n > 0; --n) {
                        LockedMaterial &entry = materials.emplace_back();
                        entry.mSubset = RandomText(rng);
                        entry.mMaterial = partmesh::textures::SomeKey(rng);
                    }
                }
            }
            const bool wasThere = rng() % 2 != 0;
            if (wasThere) object->mShape = reinterpret_cast<nGZSceneGraph::cIShape *>(&store.shape);
            object->mCoatColor = int32_t(rng() % 5) - 2;
            object->mHasMaterials = rng() % 3 ? uint8_t(partmesh::Pick(rng, {1, 0x80})) : 0;
            const int32_t before = object->mCoatColor;
            const cTSCASLockedObjectManager *const with = rng() % 16 != 0 ? &manager : nullptr;
            const partmesh::Enter enter(world);
            // Again with the same and with another colour.
            for (uint32_t n = 1 + rng() % 3; n > 0; --n) {
                const int32_t coatColor = int32_t(rng() % 5) - 2;
                const size_t calls = partmesh::gLog.size();
                if (side) object->WearCoatColor(with, coatColor);
                else original(object.Get(), with, coatColor);
                Ev(bool(object->mShape));
                Ev(uint32_t(object->mCoatColor));
                Ev(object->mHasMaterials);
                if (side == 0) continue;
                loaded += !wasThere && object->mShape;
                kept += object->mShape && object->mHasMaterials && calls == partmesh::gLog.size();
                otherColor += object->mHasMaterials && object->mCoatColor != coatColor && calls != partmesh::gLog.size();
                rebound += wasThere && object->mCoatColor != before;
                for (size_t i = calls; i + 1 < partmesh::gLog.size(); ++i) unnamed += partmesh::gLog[i] == 0x134 && partmesh::gLog[i + 1] == 0;
            }
            object->mShape = nullptr;
            LogCalls(world);
            Ev(uint32_t(store.shape.refs));
            for (const auto &material : partmesh::textures::gMaterials) Ev(uint32_t(material->refs));
            partmesh::textures::ForgetTextures();
        });
    }
    fuzz::RequireOccurred(ctx, "the shape loaded", loaded, 300);
    fuzz::RequireOccurred(ctx, "the materials kept", kept, 300);
    fuzz::RequireOccurred(ctx, "the materials of another colour", otherColor, 300);
    fuzz::RequireOccurred(ctx, "the materials changed", rebound, 300);
    fuzz::RequireOccurred(ctx, "a material that is not there", unnamed, 300);
}

// ---- Following the part --------------------------------------------------------------------------------------------------------

namespace {

using nGZSceneGraph::cGeometryElementHeader;
using nGZSceneGraph::cIGeometryDataContainer;

// Gives some of the container's elements a list of indices, and one of its elements a number that is not that of its points.
void FillIndices(cIGeometryDataContainer *container, std::mt19937 &rng)
{
    for (uint32_t element = 0; element < container->CountElements(); ++element) {
        const int32_t off = rng() % 24 == 0 ? (rng() % 2 ? 1 : -1) : 0; // of the number
        if (rng() % 2 == 0 && off == 0) continue;
        cGeometryElementHeader header;
        container->GetElementHeader(&header, element);
        std::vector<uint32_t> words;
        {
            ScopedRange<uint32_t> range;
            container->GetElementWords(&range.mRange, element);
            for (; !range.AtEnd(); range.Next()) words.push_back(range.Get());
        }
        std::vector<uint16_t> indices(rng() % 6);
        for (uint16_t &index : indices) index = uint16_t(rng());
        container->SetElementData(element, header.mNumber + off, words.data(), uint32_t(words.size() * 4),
                                  indices.empty() ? nullptr : indices.data(), uint32_t(indices.size()));
    }
}

// As Build leaves the data when the part's vertices had other normals, which few in the world have: some of the points on them
// take theirs. Only where the shape's geometry has normals to write them to.
void TakeNormals(cTSCASLockedObjectData &data, const lockedfx::MeshShape &shape, std::mt19937 &rng)
{
    cIGeometryDataContainer *const geometry = data.mWornBy.mLevelOfDetail < 2 ? shape.levels[data.mWornBy.mLevelOfDetail].container : nullptr;
    if (geometry == nullptr || !data.mNormals.empty()) return;
    for (const uint32_t id : data.mPointIds) {
        nGZSceneGraph::cGeometryGroupInfo info;
        geometry->GetGroupInfo(&info, id & 0xffff);
        if (!FoundElement(FindElement(geometry, info.mLinkIndex, nTSCASCore::kElementNormal, nTSCASCore::kBlockFormatPoint))) return;
    }
    for (LockedPointAnchor &anchor : data.mAnchors) {
        if (anchor.mKind != kAnchorOnVertex || rng() % 2) continue;
        anchor.mKind = kAnchorOnVertexNormal;
        data.mNormals = data.mPoints;
    }
    for (PartPoint &normal : data.mNormals) normal = {{float(int(rng() % 2001) - 1000) / 1000.0f, 0.0f, 1.0f}};
}

// A shape with so many groups that their numbers need more than a byte: the same ones again from 256 on, and the points in those.
void UseHighGroups(cTSCASLockedObjectData &data, const lockedfx::MeshShape &shape)
{
    cIGeometryDataContainer *const geometry = data.mWornBy.mLevelOfDetail < 2 ? shape.levels[data.mWornBy.mLevelOfDetail].container : nullptr;
    if (geometry == nullptr) return;
    std::vector<uint32_t> linkages;
    for (uint32_t group = 0; group < geometry->CountGroups(); ++group) {
        nGZSceneGraph::cGeometryGroupInfo info;
        geometry->GetGroupInfo(&info, group);
        linkages.push_back(info.mLinkIndex);
    }
    while (geometry->CountGroups() < 256) geometry->AddGroup(2, "face", 0, 0);
    for (const uint32_t linkage : linkages) geometry->AddGroup(2, "face", linkage, 0);
    for (uint32_t &id : data.mPointIds) id += 256;
}

void LogGeometry(cIGeometryDataContainer *container)
{
    for (uint32_t element = 0; element < container->CountElements(); ++element) {
        cGeometryElementHeader header;
        container->GetElementHeader(&header, element);
        Ev(header.mNumber);
        ScopedRange<uint32_t> words;
        for (container->GetElementWords(&words.mRange, element); !words.AtEnd(); words.Next()) Ev(words.Get());
        ScopedRange<uint16_t> indices;
        for (container->GetElementIndices(&indices.mRange, element); !indices.AtEnd(); indices.Next()) Ev(0x10000u | indices.Get());
    }
}

void MoveVertices(PartMeshEntry &part, std::mt19937 &rng)
{
    for (PartMeshGroup &group : part.mGroups) {
        for (PartMeshVertex &vertex : group) {
            for (float &value : vertex.mPosition) value += float(int(rng() % 2001) - 1000) / 777.0f;
            for (float &value : vertex.mNormal) value = float(int(rng() % 2001) - 1000) / 1000.0f;
        }
    }
}

} // namespace

DIFF_TEST(CASLockedObject_FollowPart, 0xd02610)
{
    using Follow = void(__thiscall *)(cTSCASLockedObject *, const PartMeshEntry *, uint32_t, uint32_t);
    const auto original = ctx.Original<Follow>(0xd02610);
    Heap heap(ctx);
    const Services services;
    uint32_t nearVertex = 0, onVertex = 0, turned = 0, afterOthers = 0, written = 0, writtenNormals = 0, ignored = 0, beyond = 0;
    for (const uint32_t seed : fuzz::Seeds(6000)) {
        Compare(ctx, "FollowPart", seed, [&](int side) {
            LockedWorld world(ctx, side, seed);
            std::mt19937 rng(seed);
            for (lockedfx::MeshLevel &level : world.worn.levels) {
                if (level.container == nullptr) continue;
                FillIndices(level.container, rng);
                if (level.byKey != nullptr) level.byKey->Release();
                level.byKey = level.container;
                level.byKey->AddRef();
            }
            PartMeshEntry part;
            lockedfx::FillPart(part, rng);
            const EnterLocked enter(world);
            const Object object(new cTSCASLockedObject);
            const cRZAutoRefCount<cTSCASLockedObjectData> data = NewData();
            data->mWornBy = lockedfx::SomeKey(rng);
            if (rng() % 2) data->mWornBy.mSpecies = 2; // whose meshes may follow with their normals
            data->Build(part, world.Worn(rng));
            if (rng() % 4 != 0) TakeNormals(*data.Get(), world.worn, rng);
            if (rng() % 32 == 0) UseHighGroups(*data.Get(), world.worn);
            part.mPartId = data->mWornBy.mLevelOfDetail;
            if (rng() % 24 != 0) object->mData = data;
            object->mPositions = data->mPoints;
            object->mNormals = data->mNormals;
            if (rng() % 24 != 0) object->mShape = reinterpret_cast<nGZSceneGraph::cIShape *>(&world.worn);

            // The part as the modifiers left it: with fewer vertices or groups than it was worked out for, now and then.
            MoveVertices(part, rng);
            uint32_t refresh = fuzz::DirtyBool(rng() % 3 != 0, seed);
            if (rng() % 12 == 0 && !part.mGroups.empty()) {
                part.mGroups.resize(rng() % part.mGroups.size());
                // Behind the last group there is another one, which only code that reads too far can find.
                if (!part.mGroups.empty()) std::memcpy(static_cast<void *>(part.mGroups.data() + part.mGroups.size()), part.mGroups.data(), sizeof(PartMeshGroup));
            }
            if (rng() % 12 == 0)
                for (PartMeshGroup &group : part.mGroups) group.resize(group.size() / 2);
            const bool follows = std::none_of(data->mAnchors.begin(), data->mAnchors.end(),
                                              [](const LockedPointAnchor &anchor) { return (anchor.mKind & kAnchorNearPoint) != 0; });
            if (rng() % 8 == 0 && follows && object->mPositions.size() > 1) { // fewer points than anchors, which only the first pass checks
                object->mPositions.resize(1 + rng() % (object->mPositions.size() - 1));
                refresh = fuzz::DirtyBool(false, seed);
                beyond += side;
            }
            if (rng() % 24 == 0) object->mPositions.clear();
            for (lockedfx::MeshLevel &level : world.worn.levels) {
                if (rng() % 16 != 0 || level.container == nullptr) continue;
                level.container->Release(); // no geometry any more
                level.container = nullptr;
            }

            if (rng() % 16 == 0) world.worn.hasLevel[data->mWornBy.mLevelOfDetail & 1] = false; // nor that level

            partmesh::gLog.clear();
            for (uint32_t n = 1 + rng() % 2; n > 0; --n) {
                const uint32_t move = fuzz::DirtyBool(rng() % 4 != 0, seed);
                const PartPointVector before = object->mPositions;
                if (side) object->FollowPart(part, (move & 1) != 0, (refresh & 1) != 0);
                else original(object.Get(), &part, move, refresh);
                LogPoints(object->mPositions);
                LogPoints(object->mNormals);
                MoveVertices(part, rng);
                if (side == 0) continue;
                const bool moved = object->mData && !part.mGroups.empty() && !object->mPositions.empty() && (move & 1) != 0;
                ignored += !moved;
                for (const LockedPointAnchor &anchor : data->mAnchors) {
                    if (!moved || anchor.mPoint >= object->mPositions.size() ||
                        std::memcmp(&before[anchor.mPoint], &object->mPositions[anchor.mPoint], sizeof(PartPoint)) == 0)
                        continue;
                    ++(anchor.mKind == kAnchorNearVertex ? nearVertex : anchor.mKind == kAnchorOnVertex ? onVertex : anchor.mKind == kAnchorNearPoint ? afterOthers : turned);
                }
                const bool stored = std::find(partmesh::gLog.begin(), partmesh::gLog.end(), 0x38u) != partmesh::gLog.end();
                written += stored && !data->mPointIds.empty();
                writtenNormals += stored && !object->mNormals.empty();
            }
            object->mShape = nullptr;
            world.LogAll();
            for (const lockedfx::MeshLevel &level : world.worn.levels)
                if (level.byKey != nullptr) LogGeometry(level.byKey);
        });
    }
    fuzz::RequireOccurred(ctx, "points near vertices moved", nearVertex, 1000);
    fuzz::RequireOccurred(ctx, "points on vertices moved", onVertex, 400);
    fuzz::RequireOccurred(ctx, "points with their vertex's normal moved", turned, 200);
    fuzz::RequireOccurred(ctx, "points moved after others", afterOthers, 1000);
    fuzz::RequireOccurred(ctx, "a call that moves nothing", ignored, 300);
    fuzz::RequireOccurred(ctx, "fewer points than anchors", beyond, 50);
    fuzz::RequireOccurred(ctx, "the shape written", written, 1000);
    fuzz::RequireOccurred(ctx, "its normals too", writtenNormals, 200);
}
