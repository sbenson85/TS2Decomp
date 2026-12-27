// The world of the part-mesh tests: see cas_part_mesh_world.h.
#include "cas_part_mesh_world.h"

#include <new>

namespace partmesh {

World *gWorld;
std::vector<uint32_t> gLog;

namespace {

uint32_t __fastcall AddRef(Fake *self, void *) { return uint32_t(++self->refs); }
uint32_t __fastcall Release(Fake *self, void *) { return uint32_t(--self->refs); }
void __fastcall Unexpected(Fake *self, void *) // its arguments are not known, so there is no going on
{
    std::fprintf(stderr, "partmesh: a slot without a fake called on object %u\n", self->id);
    std::abort();
}

// ---- The shape, its levels and its bindings ----

bool __fastcall IteratorIsEqual(BindingIterator *self, void *, const BindingIterator *other) { return self->at == other->at; }
void *__fastcall IteratorGet(BindingIterator *self, void *, nGZSceneGraph::cSubsetBinding *out)
{
    const Binding &binding = gWorld->bindings.at(self->at);
    *out = {binding.subset.c_str(), binding.material, 0xbad1, 0xbad2};
    return out;
}
void __fastcall IteratorNext(BindingIterator *self, void *) { ++self->at; }
BindingIterator *NewIterator(size_t at)
{
    static const Table table = MakeTable({{4, Slot(IteratorIsEqual)}, {5, Slot(IteratorGet)}, {6, Slot(IteratorNext)}});
    const difftest::NotCounted quiet;
    BindingIterator &it = gWorld->iterators.emplace_back();
    it.table = table.data();
    it.refs = 1;
    it.at = at;
    return &it;
}

uint32_t __fastcall ShapeLoadNamedParts(Fake *self, void *)
{
    Log({0x43, self->id});
    return 0;
}
Fake *__fastcall ShapeLevel(Fake *self, void *, uint32_t lod)
{
    Log({0x48, self->id, lod});
    return lod < 2 && gWorld->hasLevel[lod] ? &gWorld->levels[lod] : nullptr;
}
void *__fastcall ShapeBindings(Fake *self, void *, BindingIterator **out, const char *subset)
{
    Log({0x54, self->id, uint32_t(subset != nullptr)});
    out[0] = NewIterator(0);
    out[1] = NewIterator(0);
    out[2] = NewIterator(gWorld->bindings.size());
    return out;
}
bool __fastcall LevelContainer(Fake *self, void *, cIGeometryDataContainer **out)
{
    const auto lod = self - gWorld->levels;
    if (!gWorld->hasContainer[lod]) return false;
    *out = gWorld->containers[lod];
    (*out)->AddRef();
    return true;
}

// ---- The services ----

uint8_t __fastcall ManagerPrivateResource(Fake *, void *, const Key &key, uint32_t iid, void **out, uint32_t flags, uint32_t arg)
{
    Log({0x05, iid, uint32_t(*out != nullptr), flags, arg});
    LogKey(key);
    if (iid == cIShape::kIid) {
        if (!gWorld->hasShape) return 0;
        ++gWorld->shape.refs;
        *out = &gWorld->shape;
        return 1;
    }
    for (int lod = 0; lod < 2; ++lod) {
        Key own;
        gWorld->containers[lod]->GetResource()->CopyKeyTo(&own);
        if (std::memcmp(&own, &key, sizeof(Key)) != 0 || !gWorld->hasResource[lod]) continue;
        gWorld->containers[lod]->AddRef();
        *out = gWorld->containers[lod];
        return 1;
    }
    return 0;
}
void *__fastcall PersistManager(Fake *, void *) { return &gWorld->manager; }
// Services not cached yet. Each is handed out counted, and the getters let it go again.
uint8_t __fastcall SystemService(Fake *, void *, uint32_t service, uint32_t iid, void **out)
{
    Log({0x500, service, iid, uint32_t(*out != nullptr)});
    Fake *const answer = service == 0x056b906e && iid == 0x9af5e924   ? &gWorld->persist
                         : service == 0xe5074b6b && iid == 0x25074b4d ? &gWorld->sceneGraph
                         : service == 0x4bcf1bb0 && iid == 0x0bcf1b58 ? &gWorld->catalog
                                                                      : nullptr;
    if (answer == nullptr) return 0;
    ++answer->refs;
    *out = answer;
    return 1;
}
void *__fastcall SceneGraphMaterialManager(Fake *, void *) { return &gWorld->materialManager; }
void *__fastcall MaterialInfoOf(Fake *, void *, nGZSceneGraph::MaterialInfo *out, int32_t index)
{
    Log({0x33, uint32_t(index)});
    NamedMaterial &material = gWorld->materials.at(size_t(index));
    *out = {"not this name", material.name ? &material : nullptr, nullptr, 7, 8};
    return out;
}
const char *__fastcall MaterialName(NamedMaterial *self, void *) { return self->name; }
void __fastcall CatalogFind(Fake *, void *, SkinPtrVector *out, void *predicate, bool append, int32_t max)
{
    const auto *const filter = static_cast<const cTSSkinBaseFilter *>(static_cast<cITSSkinBaseFilter *>(predicate));
    Log({0x28, uint32_t(out->size()), append, uint32_t(max), filter->mCriteria, filter->mSpecies, filter->mAges,
         filter->mGenders, filter->mParts});
    for (int i = 0; i < gWorld->entriesFound; ++i) out->push_back(&gWorld->entries[i]);
}
const Key *__fastcall EntryShapeKey(NeutralEntry *self, void *) { return &self->key; }

// ---- The bone lists ----

bool __fastcall ListString(BoneList *self, void *, const char *name, cIGZString *out)
{
    if (std::strcmp(name, "bone_adjust_bone_tag") != 0 || !self->hasTag) return false;
    out->FromChar(self->tag.c_str());
    return true;
}
bool __fastcall ListVector3(BoneList *self, void *, const char *name, float *out)
{
    Log({0x17, self->id});
    if (std::strcmp(name, "bone_adjust_translation") != 0) return false;
    if (!self->hasTranslation && gWorld->translationRead) return false;
    gWorld->translationRead = true;
    std::memcpy(out, self->translation, sizeof(self->translation));
    return true;
}
bool __fastcall ListQuaternion(BoneList *self, void *, const char *name, float *out)
{
    Log({0x19, self->id});
    if (std::strcmp(name, "bone_adjust_rotation") != 0) return false;
    if (!self->hasRotation && gWorld->rotationRead) return false;
    gWorld->rotationRead = true;
    std::memcpy(out, self->rotation, sizeof(self->rotation));
    return true;
}

// ---- Building a world ----

float SomeFloat(Rng &rng)
{
    if (rng() % 16 != 0) return float(int(rng() % 20001) - 10000) / 97.0f;
    const uint32_t nan = 0x7fc00000u | (rng() & 0x3fffff);
    float value;
    std::memcpy(&value, &nan, 4);
    return value;
}

// A container with near misses among the elements the loader looks up, one to three linkages with or without each of them
// (and with or without alias lists), and up to four groups.
cIGeometryDataContainer *BuildContainer(Rng &rng, uint32_t type, std::vector<uint8_t> &uvKnown)
{
    void *face = nullptr;
    cGeometryDataContainer::Create()->QueryInterface(cIGeometryDataContainer::kIid, &face);
    auto *const container = static_cast<cIGeometryDataContainer *>(face);
    const Key key = {type, uint32_t(rng() % 2), uint32_t(rng()), uint32_t(rng())};
    container->GetResource()->GetPersistResource()->SetKey(key);

    struct Linkage {
        uint32_t vertices;
        bool loads, uv;
    };
    std::vector<Linkage> linkages;
    const auto addElement = [&](uint32_t identity, uint32_t repetition, uint32_t format, uint32_t entries) {
        const uint32_t index = container->AddElement(identity, repetition, format, rng() % 3);
        const uint32_t width = format == kBlockFormatUv ? 2 : format == kBlockFormatPoint ? 3 : 1;
        std::vector<float> data(entries * width);
        for (float &value : data) value = SomeFloat(rng);
        container->SetElementData(index, entries, data.data(), uint32_t(data.size() * 4), nullptr, 0);
        return uint16_t(index);
    };
    const uint32_t linkageCount = 1 + rng() % 3;
    for (uint32_t l = 0; l < linkageCount; ++l) {
        const uint32_t vertices = 3 + rng() % 7, entries = vertices + rng() % 3;
        const bool position = rng() % 12 != 0, normal = rng() % 12 != 0, uv = rng() % 3 != 0;
        std::vector<uint16_t> elements;
        // Near misses: another repetition, another format, another identity.
        if (rng() % 2) elements.push_back(addElement(kElementPosition, 1, kBlockFormatPoint, entries));
        if (rng() % 2) elements.push_back(addElement(kElementNormal, 0, kBlockFormatUv, entries));
        if (rng() % 2) elements.push_back(addElement(kElementUv, 0, kBlockFormatPoint, entries));
        if (rng() % 2) elements.push_back(addElement(kElementMask, 0, kBlockFormatWord, entries));
        if (position) elements.push_back(addElement(kElementPosition, 0, kBlockFormatPoint, entries));
        if (normal) elements.push_back(addElement(kElementNormal, 0, kBlockFormatPoint, entries));
        if (uv) elements.push_back(addElement(kElementUv, 0, kBlockFormatUv, entries));
        if (rng() % 2) elements.push_back(addElement(kElementVertexId, 0, kBlockFormatWord, entries));
        if (rng() % 2) elements.push_back(addElement(kElementSeamVertexId, 0, kBlockFormatWord, entries));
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
        linkages.push_back({vertices, position && normal, uv});
    }
    const uint32_t groups = rng() % 8 == 0 ? 0 : 1 + rng() % 4;
    bool known = false;
    for (uint32_t g = 0; g < groups; ++g) {
        const uint32_t l = rng() % linkageCount;
        container->AddGroup(2, kSubsets[rng() % std::size(kSubsets)], l, 0);
        std::vector<uint16_t> corners(rng() % 6 == 0 ? 0 : 3 * (1 + rng() % 5));
        for (uint16_t &corner : corners) corner = uint16_t(rng() % linkages[l].vertices);
        if (!corners.empty()) container->SetGroupVertexIndices(g, corners.data(), uint32_t(corners.size()));
        known = known || (!corners.empty() && linkages[l].loads && linkages[l].uv);
        uvKnown.push_back(known);
    }
    return container;
}

// ---- The system's own slots ----

Fake *__fastcall SystemPartResource(void *, void *, uint32_t kind, uint32_t key, uint32_t id)
{
    Log({0x14, kind, key, id});
    return gWorld->hasNode ? &gWorld->node : nullptr;
}
// Humans' and pets' subsets are told apart by the mask.
uint32_t __fastcall SystemAgeMask(void *, void *) { return gWorld->bindings.size() % 2 ? 1 : 2; }

} // namespace

Table MakeTable(std::initializer_list<std::pair<int, const void *>> slots)
{
    Table table;
    table.fill(Slot(Unexpected));
    table[1] = Slot(AddRef);
    table[2] = Slot(Release);
    for (const auto &[slot, function] : slots) table[slot] = function;
    return table;
}

World::World(uint32_t seed)
{
    static const Table plainTable = MakeTable({});
    static const Table shapeTable =
        MakeTable({{43, Slot(ShapeLoadNamedParts)}, {48, Slot(ShapeLevel)}, {54, Slot(ShapeBindings)}});
    static const Table levelTable = MakeTable({{39, Slot(LevelContainer)}});
    static const Table managerTable = MakeTable({{5, Slot(ManagerPrivateResource)}});
    static const Table persistTable = MakeTable({{3, Slot(PersistManager)}});
    static const Table materialManagerTable = MakeTable({{33, Slot(MaterialInfoOf)}});
    static const Table frameworkTable = MakeTable({{5, Slot(SystemService)}});
    static const Table sceneGraphTable = MakeTable({{5, Slot(SceneGraphMaterialManager)}});
    static const Table materialTable = MakeTable({{19, Slot(MaterialName)}});
    static const Table catalogTable = MakeTable({{28, Slot(CatalogFind)}});
    static const Table entryTable = MakeTable({{4, Slot(EntryShapeKey)}});
    static const Table listTable = MakeTable({{17, Slot(ListVector3)}, {18, Slot(ListString)}, {19, Slot(ListQuaternion)}});
    Rng rng(seed);
    uint32_t id = 1;
    const auto set = [&id](Fake &fake, const Table &table) {
        fake.table = table.data();
        fake.id = id++;
    };
    set(shape, shapeTable);
    set(levels[0], levelTable);
    set(levels[1], levelTable);
    set(manager, managerTable);
    set(persist, persistTable);
    set(materialManager, materialManagerTable);
    set(catalog, catalogTable);
    set(node, plainTable);
    set(framework, frameworkTable);
    set(sceneGraph, sceneGraphTable);

    hasShape = rng() % 10 != 0;
    hasNode = rng() % 6 != 0;
    const uint32_t firstType = rng();
    for (uint32_t lod = 0; lod < 2; ++lod) {
        hasLevel[lod] = rng() % 10 != 0;
        hasContainer[lod] = rng() % 10 != 0;
        hasResource[lod] = rng() % 10 != 0;
        containers[lod] = BuildContainer(rng, firstType + lod, uvKnown[lod]);
    }
    for (const char *name : {static_cast<const char *>(nullptr), "", "a", "a material whose name is longer than the short strings"}) {
        NamedMaterial &material = materials.emplace_back();
        set(material, materialTable);
        material.name = name;
    }
    bindings.resize(rng() % 8);
    for (Binding &binding : bindings) binding = {kSubsets[rng() % std::size(kSubsets)], uint32_t(rng() % materials.size())};
    entriesFound = rng() % 8 == 0 ? 0 : 1 + rng() % 2;
    for (NeutralEntry &entry : entries) {
        set(entry, entryTable);
        entry.key = {uint32_t(rng()), uint32_t(rng()), uint32_t(rng()), uint32_t(rng())};
    }
    bones.resize(rng() % 6);
    for (BoneList &bone : bones) {
        set(bone, listTable);
        bone.hasTag = rng() % 6 != 0;
        bone.tag = kBones[rng() % std::size(kBones)];
        for (float &value : bone.translation) value = SomeFloat(rng);
        for (float &value : bone.rotation) value = SomeFloat(rng);
        bone.hasTranslation = rng() % 4 != 0;
        bone.hasRotation = rng() % 4 != 0;
    }
}

World::~World()
{
    for (cIGeometryDataContainer *container : containers) container->Release();
}

void World::AddRefs(Dump &dump) const
{
    std::vector<uint32_t> &words = dump.Part("references");
    for (const Fake *fake : {&shape, &levels[0], &levels[1], &manager, &persist, &materialManager, &catalog, &node, &framework, &sceneGraph})
        words.push_back(uint32_t(fake->refs));
    for (const BindingIterator &it : iterators) words.push_back(uint32_t(it.refs));
    for (cIGeometryDataContainer *container : containers) {
        container->AddRef();
        words.push_back(container->Release());
    }
}

bool World::IteratorsReleased() const
{
    return std::all_of(iterators.begin(), iterators.end(), [](const BindingIterator &it) { return it.refs == 0; });
}

void *__cdecl FindBoneList(Fake *node, const char *name, BoneList *after)
{
    Log({0xaeb5b0, node->id, uint32_t(std::strcmp(name, "bone_adjust") == 0), after ? after->id : 0});
    const size_t next = after == nullptr ? 0 : size_t(after - gWorld->bones.data()) + 1;
    return next < gWorld->bones.size() ? &gWorld->bones[next] : nullptr;
}

Enter::Enter(World &world)
{
    gWorld = &world;
    world.translationRead = world.rotationRead = false;
    gLog.clear();
    LoggedAllocator::log.clear();
    // Not cached: the framework answers for the persist system, the scene graph system and the skin catalog the first time each is asked for.
    Set(0x10c9378, &world.framework);
    Set(0x10faf6c, world.cached ? &world.persist : nullptr); // CachedService<cITSPersistSystem>
    Set(0x10faf74, world.catalogCached ? &world.catalog : nullptr); // CachedService<cITSSkinCatalog>
    Set(0x10f8fcc, world.cached ? &world.materialManager : nullptr); // GetCachedQueriedObject
}
Enter::~Enter()
{
    for (const auto &[cell, value] : mSaved) *cell = value;
}
void Enter::Set(uint32_t rva, void *value)
{
    void **const cell = GameAddress<void *>(rva);
    mSaved.emplace_back(cell, *cell);
    *cell = value;
}

void FillEntry(Rng &rng, PartMeshEntry &entry, std::vector<Fake> &links)
{
    entry.mGroups.resize(rng() % 4);
    for (PartMeshGroup &group : entry.mGroups) group.resize(rng() % 5);
    entry.mFaceGroups.resize(rng() % 4);
    for (PartMeshFaceGroup &group : entry.mFaceGroups) group.resize(rng() % 5);
    for (BoneAdjustVector *bones : {&entry.mBones, &entry.mBaseBones}) {
        bones->resize(rng() % 4);
        for (BoneAdjust &bone : *bones) bone.mBoneName.mString = kBones[rng() % std::size(kBones)];
    }
    for (uint32_t n = rng() % 5; n != 0; --n) entry.mUnused30.emplace(cRZString(kSubsets[rng() % std::size(kSubsets)]), n);
    entry.mUnused38.resize(rng() % 4);
    entry.mGroupNames.resize(rng() % 5);
    for (cRZString &name : entry.mGroupNames) name.mString = kSubsets[rng() % std::size(kSubsets)];
    for (Fake &link : links)
        if (rng() % 2) entry.mLinks.push_back(cRZAutoRefCount<cTSCASLockedObject>(reinterpret_cast<cTSCASLockedObject *>(&link)));
}

// ---- The dumps --------------------------------------------------------------------------------------------------------

void AddMaterials(Dump &dump, const SubsetMaterialVector &materials)
{
    dump.Part("materials") = {uint32_t(materials.size()), uint32_t(materials.capacity())};
    for (const SubsetMaterial &bound : materials) {
        dump.Text("subset", *bound.mSubset.Get());
        dump.Text("material", *bound.mMaterial.Get());
    }
}

void AddShapes(Dump &dump, const PartShapeMap &shapes)
{
    AddTree(dump, "shape tree", shapes);
    for (const auto &[part, shape] : shapes) {
        dump.Part("part") = {uint32_t(part), uint32_t(shape.mShape.Get() != nullptr)};
        AddMaterials(dump, shape.mMaterials);
    }
}

void AddPartMaterials(Dump &dump, const PartMaterialTable &table)
{
    AddTree(dump, "material table", table);
    for (const auto &[part, materials] : table) {
        AddTree(dump, "part materials", materials);
        for (const auto &[layer, material] : materials) {
            dump.Part("material") = {uint32_t(part), uint32_t(layer), material.mRebuildable, uint32_t(material.mLayer),
                                     material.mTableSize};
            dump.Text("its name", material.mName);
            dump.Text("its text", material.mShapeMaterial);
            AddTree(dump, "its users", material.mUsers);
            for (const PartMaterialUser &user : material.mUsers) {
                dump.Part("user") = {user.mKind, user.mKey, user.mId};
                dump.Text("user's subset", user.mSubset);
                dump.Words("user's guid", &user.mGuid, sizeof(user.mGuid));
            }
        }
    }
}

void AddBones(Dump &dump, const char *name, const BoneAdjustVector &bones)
{
    dump.Part(name) = {uint32_t(bones.size()), uint32_t(bones.capacity())};
    for (const BoneAdjust &bone : bones) {
        dump.Text("bone", bone.mBoneName);
        dump.Words("translation", bone.mTranslation, sizeof(bone.mTranslation));
        dump.Words("rotation", bone.mRotation, sizeof(bone.mRotation));
    }
}

void AddEntry(Dump &dump, const PartMeshEntry &entry, const std::vector<uint8_t> *uvKnown)
{
    dump.Part("groups") = {uint32_t(entry.mGroups.size()),        uint32_t(entry.mGroups.capacity()),
                           uint32_t(entry.mFaceGroups.size()),    uint32_t(entry.mFaceGroups.capacity()),
                           uint32_t(entry.mGroupNames.size()),    uint32_t(entry.mGroupNames.capacity())};
    for (size_t g = 0; g < entry.mGroups.size(); ++g) {
        std::vector<uint32_t> &words = dump.Part("vertices of group " + std::to_string(g));
        words = {uint32_t(entry.mGroups[g].size()), uint32_t(entry.mGroups[g].capacity())};
        for (const PartMeshVertex &loaded : entry.mGroups[g]) {
            uint32_t vertex[sizeof(PartMeshVertex) / 4];
            std::memcpy(vertex, &loaded, sizeof(vertex));
            auto &fields = *reinterpret_cast<PartMeshVertex *>(vertex);
            std::memset(fields.mUnused0C, 0, sizeof(fields.mUnused0C));
            std::memset(fields.mUnused1C, 0, sizeof(fields.mUnused1C));
            std::memset(fields.mUnused2C, 0, sizeof(fields.mUnused2C));
            std::memset(fields.mUnused3C, 0, sizeof(fields.mUnused3C));
            for (const size_t padding : {0x49, 0x4d}) reinterpret_cast<uint8_t *>(vertex)[padding] = 0;
            if (uvKnown != nullptr && !uvKnown->at(g)) std::memset(fields.mUv, 0, sizeof(fields.mUv));
            words.insert(words.end(), std::begin(vertex), std::end(vertex));
        }
    }
    for (size_t g = 0; g < entry.mFaceGroups.size(); ++g) {
        std::vector<uint32_t> &words = dump.Part("faces of group " + std::to_string(g));
        words = {uint32_t(entry.mFaceGroups[g].size()), uint32_t(entry.mFaceGroups[g].capacity())};
        for (const PartMeshFace &loaded : entry.mFaceGroups[g]) {
            uint32_t face[sizeof(PartMeshFace) / 4];
            std::memcpy(face, &loaded, sizeof(face));
            auto &fields = *reinterpret_cast<PartMeshFace *>(face);
            std::memset(&fields.mMainAxis + 1, 0, 3); // padding
            words.insert(words.end(), std::begin(face), std::end(face));
        }
    }
    for (const cRZString &name : entry.mGroupNames) dump.Text("group name", name);
    AddBones(dump, "bones", entry.mBones);
    AddBones(dump, "base bones", entry.mBaseBones);
    AddTree(dump, "map +0x30", entry.mUnused30);
    for (const auto &[text, value] : entry.mUnused30) {
        dump.Text("its text", text);
        dump.Part("its value") = {value};
    }
    dump.Part("words +0x38").assign(entry.mUnused38.begin(), entry.mUnused38.end());
    dump.Part("the entry's own") = {uint32_t(entry.mStackIndex), entry.mEnabled, entry.mKind, entry.mKey,
                                    entry.mId,                   entry.mPartId,  uint32_t(entry.mLinks.size())};
}

// ---- A system ---------------------------------------------------------------------------------------------------------

System::System(uint32_t seed)
{
    static Table own = MakeTable({{14, Slot(SystemPartResource)}}), face = MakeTable({{72, Slot(SystemAgeMask)}});
    Rng rng(seed);
    shape::VTableAt(bytes, 0) = const_cast<void **>(own.data());
    shape::VTableAt(bytes, 0x1c) = const_cast<void **>(face.data());
    cTSCASBodyPartSystem *const system = Get();
    system->mShapes = &shapes;
    system->mMeshes = &meshes;
    system->mMaterials = &materials;
    system->mSkinBaseFilter = &filter;
    system->mAge = rng() % 5;
    system->mCategoryMask = rng() % 3 == 0 ? rng() : 0x3f;
    filter.SetName("left from the last search");
    filter.SetExcludedFlags(4);
    new (&system->mSurfaceSets) SurfaceSetVector(5);
    for (int id = 1; id < 4; ++id) // none for 0 and 4
        for (const char *bone : kBones)
            if (rng() % 3 != 0) system->mSurfaceSets[id].emplace(bone, std::strlen(bone));
}
System::~System() { Get()->mSurfaceSets.~SurfaceSetVector(); }

void System::AddTo(Dump &dump)
{
    AddShapes(dump, shapes);
    AddPartMaterials(dump, materials);
    if (Geometry().mContainers == nullptr) return;
    AddTree(dump, "geometry cache", *Geometry().mContainers);
    for (const auto &[key, container] : *Geometry().mContainers) {
        dump.Words("geometry key", &key, sizeof(key));
        container.Get()->AddRef();
        const uint32_t refs = container.Get()->Release();
        const bool isResource = container.Get() == gWorld->containers[0] || container.Get() == gWorld->containers[1];
        dump.Part("geometry") = {refs, isResource, container.Get()->CountElements(), container.Get()->CountGroups()};
    }
}

void System::Destroy(difftest::Context &ctx)
{
    ImageErase(ctx, 0xcdb4a0, meshes);
    ImageErase(ctx, 0xcdb5e0, shapes);
    ImageErase(ctx, 0xcdb540, materials);
    if (Geometry().mContainers == nullptr) return;
    ImageErase(ctx, 0xd0a8e0, *Geometry().mContainers);
    delete Geometry().mContainers;
    Geometry().mContainers = nullptr;
}

} // namespace partmesh
