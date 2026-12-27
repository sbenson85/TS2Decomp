// The world a locked object is worked out in: see cas_locked_object_world.h.
#include "cas_locked_object_world.h"

#include "app/AppInit.h"
#include "cas/cTSCASBodyPartSystemRanges.h"
#include "rz/StaticGetters.h"
#include "sg/cShape.h"

#include <cmath>

namespace lockedfx {

using namespace nTSCASCore;
using nGZSceneGraph::cGeometryDataContainer;
using nGZSceneGraph::cIShape;
using partmesh::Log;
using partmesh::LogKey;
using partmesh::MakeTable;
using partmesh::Slot;
using partmesh::Table;

namespace {

LockedWorld *gLocked;

// A bool answer is the low byte.
uint32_t Answer(bool value) { return 0xabcdef00u | uint32_t(value); }

// ---- The shapes ----

uint32_t __fastcall LoadNamedParts(MeshShape *self, void *)
{
    Log({0x43, self->id});
    return 0;
}
MeshLevel *__fastcall LevelAt(MeshShape *self, void *, uint32_t lod)
{
    Log({0x48, self->id, lod});
    return lod < 2 && self->hasLevel[lod] ? &self->levels[lod] : nullptr;
}
void *__fastcall RenderInfo(MeshShape *self, void *, nGZSceneGraph::cShapeLodInfo *out)
{
    Log({0x52, self->id});
    std::memset(out, 0xa5, sizeof(*out));
    out->mPartCount = self->partCount;
    return out;
}
uint32_t __fastcall ContainerOf(MeshLevel *self, void *, cIGeometryDataContainer **out)
{
    Log({0x39, self->id});
    if (self->container == nullptr) return Answer(false);
    self->container->AddRef();
    *out = self->container;
    return Answer(true);
}
void __fastcall SetContainerOf(MeshLevel *self, void *, const cIGeometryDataContainer *container)
{
    Log({0x38, self->id, uint32_t(container == self->container)});
}
uint32_t __fastcall PrivateResource(Fake *, void *, const Key &key, uint32_t iid, void **out, uint32_t flags, uint32_t arg)
{
    Log({0x05, iid, uint32_t(*out != nullptr), flags, arg});
    LogKey(key);
    for (MeshShape *const shape : {&gLocked->worn, &gLocked->mask}) {
        if (iid == cIShape::kIid && std::memcmp(&shape->key, &key, sizeof(Key)) == 0) {
            ++shape->refs;
            *out = shape;
            return Answer(true);
        }
        for (const MeshLevel &level : shape->levels) {
            if (iid != cIGeometryDataContainer::kIid || level.container == nullptr || level.byKey == nullptr) continue;
            Key own;
            level.container->GetResource()->CopyKeyTo(&own);
            if (std::memcmp(&own, &key, sizeof(Key)) != 0) continue;
            level.byKey->AddRef();
            *out = level.byKey;
            return Answer(true);
        }
    }
    return Answer(false);
}

// ---- The overlay entries ----

uint32_t __fastcall OverlaySubtype(Overlay *self, void *)
{
    Log({4, self->id});
    return self->subtype;
}
const Key *__fastcall OverlayFamily(Overlay *self, void *)
{
    Log({5, self->id});
    return &self->family;
}
uint32_t __fastcall OverlayCoatColor(Overlay *self, void *)
{
    Log({9, self->id});
    return self->coatColor;
}
uint32_t __fastcall OverlayCategory(Overlay *self, void *)
{
    Log({10, self->id});
    return self->category;
}
Key *__fastcall OverlayShapeKey(Overlay *self, void *, Key *out)
{
    Log({12, self->id});
    *out = self->shape;
    return out;
}
Key *__fastcall OverlayMaskShapeKey(Overlay *self, void *, Key *out)
{
    Log({14, self->id});
    *out = self->mask;
    return out;
}
void __fastcall OverlayOverrides(Overlay *self, void *, MaterialOverrideList *out)
{
    Log({15, self->id, uint32_t(out->size())});
    for (cTSSkinMaterialOverride &replaced : self->overrides) out->push_back(&replaced);
}

// ---- The packages ----

// Every key is saved in the package that has it already (as its hash falls), in the accessory cache, or not yet.
uint32_t __fastcall GetResource(Fake *, void *, const Key *key, uint32_t iid, void **out, uint32_t a, uint32_t b)
{
    Log({0x105, iid, uint32_t(*out != nullptr), a, b});
    LogKey(*key);
    const uint32_t where = key->instance % 4;
    if (where != 0 && !(where == 1 && gLocked->isCacheOpen)) return Answer(false);
    cTSCASLockedObjectData *const data = casdata::Make(gLocked->ctx, gLocked->side);
    Rng rng(key->instance);
    casdata::Fill(data, rng);
    gLocked->made.push_back(data);
    *out = data;
    return Answer(true);
}
uint32_t __fastcall SaveResource(Fake *, void *, const void *resource, const Fake *segment)
{
    Log({0x116, gLocked->NumberOf(resource), segment->id});
    return Answer(true);
}
uint32_t __fastcall OpenSegmentFromValues(Fake *, void *, uint32_t iid, void **out, uint32_t mode, const char *folder,
                                          const char *fileName, uint32_t a, uint32_t b)
{
    Log({0x121, iid, uint32_t(*out != nullptr), mode, a, b});
    for (const char *text : {folder, fileName}) {
        for (; *text != 0; ++text) Log({uint32_t(uint8_t(*text))});
        Log({0});
    }
    if (!gLocked->opensCache) return Answer(false);
    gLocked->isCacheOpen = true;
    ++gLocked->cache.refs;
    *out = &gLocked->cache;
    return Answer(true);
}
void __fastcall ReopenSegment(Fake *, void *, const Fake *segment) { Log({0x126, segment->id}); }
uint32_t __fastcall FindSegment(Fake *, void *, const Key *key, uint32_t iid, void **out)
{
    Log({0x134, iid, uint32_t(*out != nullptr)});
    LogKey(*key);
    if (!gLocked->findsPackage) return Answer(false);
    ++gLocked->saved.refs;
    *out = &gLocked->saved;
    return Answer(true);
}
void *__fastcall ResourceManagerOf(Fake *, void *) { return &gLocked->manager; }

Fake *__fastcall PackageSegment(Package *self, void *) { return &self->segment; }
void __fastcall SetSegmentGroup(Package *self, void *, uint32_t group) { Log({0x205, self->id, group}); }
uint32_t __fastcall SetKeyStatus(Package *self, void *, uint32_t type, uint32_t status)
{
    Log({0x212, self->id, type, status});
    return Answer(true);
}
uint32_t __fastcall SegmentIsWritable(Fake *self, void *)
{
    Log({0x308, self->id});
    return Answer((self == &gLocked->saved.segment ? gLocked->saved : gLocked->cache).isWritable);
}
uint32_t __fastcall SegmentFlush(Fake *self, void *)
{
    Log({0x310, self->id});
    return Answer(true);
}

// ---- The other services ----

uint32_t __fastcall GetClassObject(Fake *, void *, uint32_t classId, uint32_t iid, void **out)
{
    Log({0x403, classId, iid, uint32_t(*out != nullptr)});
    cTSCASLockedObjectData *const data = casdata::Make(gLocked->ctx, gLocked->side);
    data->AddRef();
    data->mCategory = data->mSubtype = 0; // DEVIATION(init) of the constructor
    gLocked->made.push_back(data);
    *out = data;
    return Answer(true);
}
cIGZCOM *__cdecl StandGZCOM() { return reinterpret_cast<cIGZCOM *>(&gLocked->com); }
bool __cdecl StandOptionText(uint32_t id, cIGZString *out, uint32_t a, uint32_t b, int32_t mask)
{
    Log({0x500, id, a, b, uint32_t(mask)});
    out->FromChar(gLocked->cachePath);
    return true;
}

// ---- Geometry ----

float Jitter(Rng &rng)
{
    static constexpr float kOff[] = {0.00005f, 0.000099f, 0.0001f, 0.000101f, 0.0005f, 0.000999f, 0.001f, 0.001001f, 0.02f};
    return (rng() % 2 ? 1.0f : -1.0f) * kOff[rng() % std::size(kOff)];
}
// Straight up, turned from it by about 30 degrees and by others, or sideways.
PartPoint SomeNormal(Rng &rng)
{
    static const float kTurned = std::cos(0.5235988f);
    static const float kUp[] = {1.0f, kTurned, std::nextafter(kTurned, 0.0f), std::nextafter(kTurned, 1.0f), 0.9f, 0.8f, 0.0f, -1.0f};
    const float up = kUp[rng() % std::size(kUp)];
    if (rng() % 3 != 0) return {{std::sqrt(1.0f - up * up), 0.0f, up}};
    return {{0.0f, 1.0f, 0.0f}};
}
uint32_t SomeMaskWord(Rng &rng)
{
    static constexpr uint32_t kAlpha[] = {0, 0x7e, 0x7f, 0x80, 0x81, 0xff};
    return kAlpha[rng() % std::size(kAlpha)] << 24 | (rng() & 0xffffff);
}
uint32_t SomeSeamVertexId(Rng &rng) { return rng() % 2 ? 0 : 1 + rng() % 5; }

// One to three linkages with or without each element, near misses of them, and alias lists; up to four groups.
cIGeometryDataContainer *BuildGeometry(Rng &rng, const Key &key)
{
    void *face = nullptr;
    cGeometryDataContainer::Create()->QueryInterface(cIGeometryDataContainer::kIid, &face);
    auto *const container = static_cast<cIGeometryDataContainer *>(face);
    container->GetResource()->GetPersistResource()->SetKey(key);

    const auto add = [&](uint32_t identity, uint32_t repetition, uint32_t format, uint32_t entries, auto &&value) {
        const uint32_t index = container->AddElement(identity, repetition, format, rng() % 3);
        std::vector<decltype(value(rng))> data;
        for (uint32_t i = 0; i < entries; ++i) data.push_back(value(rng));
        container->SetElementData(index, entries, reinterpret_cast<const float *>(data.data()),
                                  uint32_t(entries * sizeof(data[0])), nullptr, 0);
        return uint16_t(index);
    };
    std::vector<uint32_t> vertexCounts;
    const uint32_t linkages = 1 + rng() % 3;
    for (uint32_t l = 0; l < linkages; ++l) {
        const uint32_t vertices = 3 + rng() % 8, entries = vertices + rng() % 3;
        vertexCounts.push_back(vertices);
        std::vector<uint16_t> elements;
        if (rng() % 3 == 0) elements.push_back(add(kElementPosition, 1, kBlockFormatPoint, entries, SomePoint));
        if (rng() % 3 == 0) elements.push_back(add(kElementNormal, 1, kBlockFormatPoint, entries, SomeNormal));
        if (rng() % 3 == 0) elements.push_back(add(kElementVertexId, 0, kBlockFormatWord, entries, SomeSeamVertexId));
        if (rng() % 12 != 0) elements.push_back(add(kElementPosition, 0, kBlockFormatPoint, entries, SomePoint));
        if (rng() % 10 != 0) elements.push_back(add(kElementNormal, 0, kBlockFormatPoint, entries, SomeNormal));
        if (rng() % 8 != 0) elements.push_back(add(kElementMask, 0, kBlockFormatWord, entries, SomeMaskWord));
        if (rng() % 3 != 0) elements.push_back(add(kElementSeamVertexId, 0, kBlockFormatWord, entries, SomeSeamVertexId));
        std::shuffle(elements.begin(), elements.end(), rng);
        container->AddLinkage();
        for (const uint16_t element : elements) container->AddLinkageElement(l, element);
        container->SetLinkageReferencedSize(l, vertices);
        for (uint32_t which = 0; which < 3; ++which) {
            if (rng() % 3 == 0) continue; // no list: the vertex's own number
            std::vector<uint16_t> aliases(vertices);
            for (uint16_t &alias : aliases) alias = uint16_t(rng() % entries);
            container->SetLinkageAliases(l, which, aliases.data(), vertices);
        }
    }
    const uint32_t groups = rng() % 16 == 0 ? 0 : 1 + rng() % 4;
    for (uint32_t g = 0; g < groups; ++g) {
        const uint32_t l = rng() % linkages;
        container->AddGroup(2, partmesh::kSubsets[rng() % std::size(partmesh::kSubsets)], l, 0);
        std::vector<uint16_t> corners(rng() % 6 == 0 ? 0 : 3 * (1 + rng() % 5));
        for (uint16_t &corner : corners) corner = uint16_t(rng() % vertexCounts[l]);
        if (!corners.empty()) container->SetGroupVertexIndices(g, corners.data(), uint32_t(corners.size()));
    }
    return container;
}

} // namespace

PartPoint SomePoint(Rng &rng)
{
    PartPoint point;
    for (float &value : point.mXyz) value = float(rng() % 3) * 0.5f;
    if (rng() % 2) point.mXyz[rng() % 3] += Jitter(rng);
    return point;
}

void FillPart(PartMeshEntry &part, Rng &rng)
{
    static constexpr const char *kNames[] = {"face", "Face", "teeth", "TONGUE", "teethtongue", "eyel", "EyeR", "leye", "reye", "eyes"};
    part.mId = rng() % 6;
    part.mGroups.resize(rng() % 8 == 0 ? 0 : 1 + rng() % 3);
    for (PartMeshGroup &group : part.mGroups) {
        group.resize(rng() % 9);
        for (PartMeshVertex &vertex : group) {
            const PartPoint moved = SomePoint(rng), loaded = SomePoint(rng), base = SomePoint(rng);
            const PartPoint normal = SomeNormal(rng), loadedNormal = SomeNormal(rng);
            std::memcpy(vertex.mPosition, moved.mXyz, sizeof(vertex.mPosition));
            std::memcpy(vertex.mOrigin, loaded.mXyz, sizeof(vertex.mOrigin));
            std::memcpy(vertex.mBase, base.mXyz, sizeof(vertex.mBase));
            std::memcpy(vertex.mNormal, normal.mXyz, sizeof(vertex.mNormal));
            std::memcpy(vertex.mLoadedNormal, loadedNormal.mXyz, sizeof(vertex.mLoadedNormal));
            vertex.mPositionElement = uint8_t(rng() % 3);
            vertex.mPositionIndex = uint16_t(rng() % 9);
            vertex.mNormalElement = uint8_t(rng());
            vertex.mNormalIndex = uint16_t(rng());
        }
    }
    part.mGroupNames.resize(part.mGroups.size());
    for (cRZString &name : part.mGroupNames) name.mString = kNames[rng() % std::size(kNames)];
}

LockedObjectKey SomeKey(Rng &rng)
{
    static constexpr uint32_t kSpecies[] = {1, 1, 2, 4, 8};
    LockedObjectKey key;
    casdata::FillKey(key, rng);
    key.mSpecies = kSpecies[rng() % std::size(kSpecies)];
    key.mLevelOfDetail = rng() % 12 == 0 ? 2 : rng() % 2;
    return key;
}

LockedWorld::LockedWorld(difftest::Context &context, int which, uint32_t seed) : World(seed), ctx(context), side(which)
{
    static const Table shapeTable = [] {
        Table table = MakeTable({{43, Slot(LoadNamedParts)}, {48, Slot(LevelAt)}, {52, Slot(RenderInfo)}});
        table[54] = World(0).shape.table[54]; // the bindings
        return table;
    }();
    static const Table levelTable = MakeTable({{38, Slot(SetContainerOf)}, {39, Slot(ContainerOf)}});
    static const Table managerTable = MakeTable({{5, Slot(PrivateResource)}});
    static const Table persistTable = MakeTable({{3, Slot(ResourceManagerOf)},
                                                 {5, Slot(GetResource)},
                                                 {16, Slot(SaveResource)},
                                                 {21, Slot(OpenSegmentFromValues)},
                                                 {26, Slot(ReopenSegment)},
                                                 {34, Slot(FindSegment)}});
    static const Table packageTable =
        MakeTable({{3, Slot(PackageSegment)}, {5, Slot(SetSegmentGroup)}, {12, Slot(SetKeyStatus)}});
    static const Table segmentTable = MakeTable({{8, Slot(SegmentIsWritable)}, {10, Slot(SegmentFlush)}});
    static const Table comTable = MakeTable({{3, Slot(GetClassObject)}});
    static const Table overlayTable = MakeTable({{4, Slot(OverlaySubtype)},
                                                 {5, Slot(OverlayFamily)},
                                                 {9, Slot(OverlayCoatColor)},
                                                 {10, Slot(OverlayCategory)},
                                                 {12, Slot(OverlayShapeKey)},
                                                 {14, Slot(OverlayMaskShapeKey)},
                                                 {15, Slot(OverlayOverrides)}});
    static constexpr const char *kPaths[] = {"C:\\Sims\\Accessory.cache", "C:\\Sims\\A folder with a long name\\Accessory.cache",
                                             "Accessory.cache", ""};
    uint32_t nextId = 0x1000;
    const auto set = [&nextId](Fake &fake, const Table &table) {
        fake.table = table.data();
        fake.id = nextId++;
    };
    Rng rng(seed * 7 + 3);
    manager.table = managerTable.data();
    persist.table = persistTable.data();
    uint32_t type = rng();
    for (MeshShape *const shape : {&worn, &mask}) {
        set(*shape, shapeTable);
        shape->key = casdata::RandomKey(rng);
        shape->partCount = rng() % 12 == 0 ? 0 : 1 + rng() % 3;
        for (uint32_t lod = 0; lod < 2; ++lod) {
            MeshLevel &level = shape->levels[lod];
            set(level, levelTable);
            shape->hasLevel[lod] = rng() % 16 != 0;
            const Key key = {type++, uint32_t(rng()), uint32_t(rng()), uint32_t(rng())};
            if (rng() % 16 != 0) level.container = BuildGeometry(rng, key);
            if (rng() % 16 != 0) level.byKey = BuildGeometry(rng, key);
        }
    }
    static constexpr uint32_t kSubtypes[] = {0, 0xb, 1, 5, 0xa, 0xc};
    overlays.resize(3);
    for (Overlay &overlay : overlays) {
        set(overlay, overlayTable);
        overlay.subtype = kSubtypes[rng() % 3 != 0 ? rng() % 2 : rng() % std::size(kSubtypes)];
        overlay.coatColor = rng() % 3 - 1;
        overlay.category = rng();
        overlay.family = casdata::RandomKey(rng);
        overlay.shape = rng() % 12 == 0 ? Key{} : rng() % 16 == 0 ? casdata::RandomKey(rng) : worn.key;
        overlay.mask = rng() % 3 == 0 ? Key{} : rng() % 12 == 0 ? casdata::RandomKey(rng) : mask.key;
        for (uint32_t n = rng() % 4; n > 0; --n) {
            cTSSkinMaterialOverride &replaced = overlay.overrides.emplace_back();
            replaced.SetShape(rng());
            replaced.SetSubset(casdata::RandomText(rng));
            replaced.SetResourceKey(casdata::RandomKey(rng));
        }
    }
    set(com, comTable);
    for (Package *const package : {&saved, &cache}) {
        set(*package, packageTable);
        set(package->segment, segmentTable);
        package->isWritable = rng() % 2 != 0;
    }
    findsPackage = rng() % 2 != 0;
    opensCache = rng() % 4 != 0;
    cachePath = kPaths[rng() % std::size(kPaths)];
}

LockedWorld::~LockedWorld()
{
    {
        const difftest::NotCounted quiet; // as they were made
        std::deque<partmesh::BindingIterator>().swap(iterators);
    }
    for (MeshShape *const shape : {&worn, &mask}) {
        for (MeshLevel &level : shape->levels) {
            for (cIGeometryDataContainer *const container : {level.container, level.byKey})
                if (container != nullptr) container->Release();
        }
    }
}

MeshOverlayVector LockedWorld::Worn(Rng &rng)
{
    MeshOverlayVector chosen;
    for (uint32_t n = rng() % 10 == 0 ? 0 : 1 + rng() % 4; n > 0; --n) {
        const bool isNull = rng() % (chosen.empty() ? 20 : 5) == 0;
        chosen.push_back(isNull ? nullptr : reinterpret_cast<cITSMeshOverlayEntry *>(&overlays[rng() % overlays.size()]));
    }
    return chosen;
}

uint32_t LockedWorld::NumberOf(const void *data) const
{
    if (data == nullptr) return 0;
    for (size_t i = made.size(); i > 0; --i) // the newest first: an old one's block may be used again
        if (made[i - 1] == data) return uint32_t(i);
    return ~0u;
}

void LockedWorld::LogAll() const
{
    for (const uint32_t word : partmesh::gLog) svcfx::Ev(word);
    partmesh::Dump dump;
    AddRefs(dump);
    for (const uint32_t refs : dump.parts[0].second) svcfx::Ev(refs);
    for (const MeshShape *const shape : {&worn, &mask}) {
        svcfx::Ev(uint32_t(shape->refs));
        for (const MeshLevel &level : shape->levels) {
            svcfx::Ev(uint32_t(level.refs));
            for (cIGeometryDataContainer *const container : {level.container, level.byKey}) {
                if (container == nullptr) continue;
                container->AddRef();
                svcfx::Ev(container->Release());
            }
        }
    }
    for (const Overlay &overlay : overlays) {
        svcfx::Ev(uint32_t(overlay.refs));
        for (const cTSSkinMaterialOverride &replaced : overlay.overrides) svcfx::Ev(replaced.mRefCount);
    }
    for (const Package *const package : {&saved, &cache}) {
        svcfx::Ev(uint32_t(package->refs));
        svcfx::Ev(uint32_t(package->segment.refs));
    }
}

EnterLocked::EnterLocked(LockedWorld &world) : mEnter(world), mPrevious(gLocked) { gLocked = &world; }
EnterLocked::~EnterLocked() { gLocked = mPrevious; }

Services::Services()
    : mCom(0x1ae18d, &GZCOM, &StandGZCOM), mOptionText(0x1d0c00, &appinit::GetAppOptionText, &StandOptionText)
{
}

} // namespace lockedfx
