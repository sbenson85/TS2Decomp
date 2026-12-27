// Differential tests for the meshes worn on a Sim's parts (src/cas/cTSCASBodyPartSystemLockedObjects.cpp): which there are by the
// modifier stack 0xcf8960, the part materials they have on 0xcfc1f0, the coat colour they get 0xced350, and that they follow their
// part 0xcfb180.
//
// The system's tables and the stack are real, and so are the objects (our class on both sides). Fakes that log: the skin catalog,
// its overlays, the persist system, the parts and the shapes. Stand-ins on both sides: the parts' meshes (0xcf04b0), the making of an
// object (0xcfeee0, tests/cas_locked_object_manager.cpp) and, for 0xcfb180, its following (0xd02610, tests/cas_locked_object_follow.cpp).
//
// Narrowings:
// - 0xcf8960: the skin catalog and the persist system are always in their cells: 0xcf8985 asks for the catalog, and 0xd02303 for
//   the persist system, even with nothing to look for; ours when there is. How often an overlay is asked for its parts is not
//   compared (up to four times from 0xcf8c03 on, ours once).
#include "cas_data_fixture.h"
#include "cas_part_textures.h"
#include "fuzz_helpers.h"

#include "cas/cTSMeshOverlayEntry.h"

#include <map>
#include <tuple>

namespace {

using namespace casdata;
using namespace nTSCASCore;
using partmesh::Fake;
using partmesh::Log;
using partmesh::MakeTable;
using partmesh::Pick;
using partmesh::Slot;
using partmesh::Table;
using Key = cGZPersistResourceKey;
using Rng = std::mt19937;
using Object = cRZAutoRefCount<cTSCASLockedObject>;

constexpr const char *kFamilies[] = {"4d7b1f8e-0d23-4f13-b5d3-343f2dc9f1ee", "{815e9f4a-2c5f-42eb-950d-5060cbd2567d}", "00000003-0000-0000-0000-000000000000"};
constexpr const char *kSubsets[] = {"face", "body", "bodyfurcards5", "facefurcards", "BodyFurCards", "tailfurcards", "glasses"};

struct MeshOverlay : Fake {
    partmesh::textures::Entry entry;
};
struct Part : Fake {
    std::vector<int32_t> levels;
};

// What the functions reach outside the system.
struct WornWorld : partmesh::textures::TextureWorld {
    MeshOverlay overlays[8];
    std::vector<std::vector<uint32_t>> finds; // the catalog's answers by family; 8 is a null
    Part parts[5];
    std::map<std::tuple<uint32_t, int32_t>, PartMeshEntry> meshes; // by part id and level
    Fake shapes[3];
    Rng objects; // what the objects made are like

    explicit WornWorld(Rng &rng);
    ~WornWorld()
    {
        partmesh::textures::ForgetTextures();
        const difftest::NotCounted quiet; // as they were made
        std::deque<partmesh::BindingIterator>().swap(iterators);
    }
    uint32_t ShapeNumber(const void *shape) const { return shape == nullptr ? 0 : uint32_t(static_cast<const Fake *>(shape) - shapes) + 1; }
};
WornWorld *gWorn;

Key ShapeKey(uint32_t shape) { return {0xace, shape, 0, 0}; }

Fake *__fastcall EntryOf(MeshOverlay *self, void *) { return &self->entry; }
void __fastcall FindMeshOverlays(Fake *, void *, SkinPtrVector *out, uint8_t ages, uint8_t genders, uint8_t species, const SkinKey *skinTone,
                                 const SkinKey *hairTone, const SkinKey *family, uint16_t parts, uint16_t category)
{
    Log({0x122, uint32_t(out->size()), ages, genders, species, parts, category});
    for (const SkinKey *key : {skinTone, hairTone, family}) partmesh::LogKey(*reinterpret_cast<const Key *>(key));
    for (const uint32_t which : gWorn->finds[family->type % gWorn->finds.size()])
        out->push_back(which < 8 ? static_cast<cITSMeshOverlayEntry *>(static_cast<void *>(&gWorn->overlays[which])) : nullptr);
}
uint32_t __fastcall GetShapeOrMaterial(Fake *self, void *, const Key *key, uint32_t iid, void **out, uint32_t a, uint32_t b)
{
    if (iid != nGZSceneGraph::cIShape::kIid) return partmesh::textures::GetMaterial(self, nullptr, key, iid, out, a, b);
    Log({0x105, uint32_t(*out != nullptr), a, b});
    partmesh::LogKey(*key);
    if (key->type != 0xace || key->group >= 3) return fuzz::DirtyBool(false);
    ++gWorn->shapes[key->group].refs;
    *out = &gWorn->shapes[key->group];
    return fuzz::DirtyBool(true);
}
uint32_t __fastcall BindMaterial(Fake *self, void *, const char *material, const char *subset)
{
    Log({0x134, self->id});
    partmesh::textures::LogText(material);
    partmesh::textures::LogText(subset);
    return 0;
}
uint32_t __fastcall PartLevels(Part *self, void *, nGZSceneGraph::ShapeLodVector *out)
{
    Log({0x156, self->id});
    out->assign(self->levels.begin(), self->levels.end());
    return 0;
}
Part *__fastcall SystemPart(void *, void *, uint32_t kind, uint32_t key, uint32_t id)
{
    Log({0x152, kind, key, id});
    return id < 5 && gWorn->parts[id].table != nullptr ? &gWorn->parts[id] : nullptr;
}

PartMeshEntry *__fastcall StandMesh(void *, void *, uint32_t kind, uint32_t key, uint32_t id, uint32_t level)
{
    Log({0xcf04b0, kind, key, id, level});
    PartMeshEntry &mesh = gWorn->meshes[{id, int32_t(level)}];
    const PartIdentity part(kind, key, id);
    mesh.mKind = part.mKind;
    mesh.mKey = part.mKey;
    mesh.mId = id;
    mesh.mPartId = level;
    return &mesh;
}

// What a worn mesh is: often one with the part's materials on, its own by coat colour, and one of three shapes.
Object NewObject(Rng &rng, const LockedObjectKey &wornBy)
{
    Object object(new cTSCASLockedObject);
    if (rng() % 12 == 0) return object;
    cTSCASLockedObjectData *const data = new cTSCASLockedObjectData;
    object->mData = data;
    data->mWornBy = wornBy;
    data->mSubtype = Pick(rng, {0xb, 0xb, 5});
    if (rng() % 12 != 0) data->mShapeKey = ShapeKey(rng() % 4);
    for (const char *const subset : kSubsets) {
        if (rng() % 2) continue;
        SubsetMaterial &bound = data->mMaterials.emplace_back();
        bound.mSubset = new cRZString(subset);
        if (rng() % 4) bound.mMaterial = new cRZString("a material of the shape's own");
    }
    for (int32_t color = -1; color < 5; ++color) {
        if (rng() % 2) continue;
        LockedMaterial &material = data->mMaterialsByCoatColor[color].emplace_back();
        material.mSubset = kSubsets[rng() % std::size(kSubsets)];
        material.mMaterial = partmesh::textures::SomeKey(rng);
    }
    return object;
}

uint32_t __fastcall StandCreate(cTSCASLockedObjectManager *self, void *, const PartMeshEntry *mesh, const LockedObjectKey *key,
                                const MeshOverlayVector *worn, cTSCASLockedObject **out)
{
    Log({0xcfeee0, self != nullptr, mesh->mId, mesh->mPartId, *out != nullptr});
    for (size_t i = 0; i < sizeof(*key) / 4; ++i) Log({reinterpret_cast<const uint32_t *>(key)[i]});
    for (const cITSMeshOverlayEntry *const overlay : *worn) Log({reinterpret_cast<const MeshOverlay *>(overlay)->id});
    if (gWorn->objects() % 10 == 0) return fuzz::DirtyBool(false);
    const Object object = NewObject(gWorn->objects, *key);
    object->AddRef();
    object->mEnabled = 1;
    *out = object.Get();
    return fuzz::DirtyBool(true);
}

WornWorld::WornWorld(Rng &rng)
{
    static const Table persistTable = MakeTable({{5, Slot(GetShapeOrMaterial)}});
    static const Table catalogTable = MakeTable({{22, Slot(FindMeshOverlays)}, {25, Slot(partmesh::textures::FindOverlays)}});
    static const Table overlayTable = MakeTable({{3, Slot(EntryOf)}});
    static const Table partTable = MakeTable({{56, Slot(PartLevels)}});
    static const Table shapeTable = [] {
        Table table = MakeTable({{34, Slot(BindMaterial)}});
        table[54] = partmesh::World(0).shape.table[54]; // the bindings
        return table;
    }();
    Build(rng);
    cached = catalogCached = true;
    persist.table = persistTable.data();
    catalog.table = catalogTable.data();
    bindings.resize(rng() % 6);
    for (partmesh::Binding &binding : bindings) binding = {kSubsets[rng() % std::size(kSubsets)], 0};
    // A family is for the part (its categories, or those with the ears'), an accessory, or for others.
    for (uint32_t i = 0; i < 8; ++i) {
        overlays[i].table = overlayTable.data();
        overlays[i].id = 300 + i;
        partmesh::textures::FillEntry(rng, overlays[i].entry, 400 + i);
        overlays[i].entry.parts = Pick(rng, {2, 2, 8, 0x20, 0x280, 0x282, 0x288, 0x3d40, 0x3fc0, 0, 0x200});
    }
    finds.resize(1 + rng() % 3);
    for (auto &find : finds)
        for (uint32_t n = rng() % 7; n > 0; --n) find.push_back(rng() % 9);
    for (Part &part : parts) {
        part.id = 500 + uint32_t(&part - parts);
        if (rng() % 6 != 0) part.table = partTable.data();
        for (int32_t level = 0; level < 3; ++level)
            if (rng() % 2) part.levels.push_back(level);
    }
    for (Fake &shape : shapes) {
        shape.table = shapeTable.data();
        shape.id = 600 + uint32_t(&shape - shapes);
    }
    objects.seed(rng());
}

// A system with a modifier stack.
struct WornSystem : partmesh::System {
    Table face;
    BodyPartEntryVector stack;
    IdVector ids{0, 1, 2, 3, 4};

    explicit WornSystem(Rng &rng) : System(rng())
    {
        cTSCASBodyPartSystem *const system = Get();
        std::memcpy(face.data(), shape::VTableAt(bytes, 0x1c), sizeof(face));
        face[52] = Slot(SystemPart);
        shape::VTableAt(bytes, 0x1c) = const_cast<void **>(face.data());
        system->mStack = &stack;
        new (&system->mListC) IdVector(ids);
        system->mCategoryMask = Pick(rng, {0x3f, 0x3fff, 0x3fff, 0x3fea, 0x22, uint32_t(rng())});
        Colour(rng);
        for (uint32_t i = 0; i < 2; ++i) {
            const Key tone = RandomKey(rng);
            std::memcpy(system->mGuids[i], &tone, sizeof(tone));
        }
    }
    ~WornSystem() { Get()->mListC.~IdVector(); }

    void Colour(Rng &rng)
    {
        Get()->mCoatFlags = partmesh::textures::SomeCoats(rng);
        Get()->mUsesPlainCoat = rng() % 4 == 0 ? 0x80 : 0;
    }
    // Overlays on, off and at the edge between them, genes, and others.
    void Stack(Rng &rng)
    {
        static constexpr float kWeights[] = {1.0f, 1.0f, 0.75f, 0.5f, 0.500001f, 0.0f};
        stack.clear();
        for (uint32_t n = rng() % 6; n > 0; --n) {
            BodyPartEntry &record = stack.emplace_back(kFamilies[rng() % std::size(kFamilies)], int32_t(Pick(rng, {3, 3, 3, 3, 2, 5})),
                                                       kWeights[rng() % std::size(kWeights)]);
            if (record.mKind != 5) continue;
            for (uint32_t genes = rng() % 3; genes > 0; --genes) record.mItems.emplace_back().mFirst.mString = kFamilies[rng() % std::size(kFamilies)];
        }
    }
};

void LogDump(const partmesh::Dump &dump)
{
    for (const auto &[name, words] : dump.parts)
        for (const uint32_t word : words) Ev(word);
}
// The calls, what was let go of, and the system's materials.
void LogAll(const WornWorld &world, const WornSystem &system)
{
    for (const uint32_t word : partmesh::gLog) Ev(word);
    partmesh::Dump dump;
    world.AddRefs(dump);
    AddPartMaterials(dump, system.materials);
    LogDump(dump);
    for (const Fake &shape : world.shapes) Ev(uint32_t(shape.refs));
    for (const MeshOverlay &overlay : world.overlays) Ev(uint32_t(overlay.refs));
    for (const Part &part : world.parts) Ev(uint32_t(part.refs));
    for (const auto &material : partmesh::textures::gMaterials) Ev(uint32_t(material->refs));
}
void LogObjects(const WornWorld &world)
{
    for (const auto &[where, mesh] : world.meshes) {
        Ev(std::get<0>(where));
        Ev(uint32_t(mesh.mLinks.size()));
        for (const Object &object : mesh.mLinks) {
            Ev(bool(object));
            if (!object) continue;
            Ev(object->mRefCount);
            Ev(object->mEnabled);
            Ev(world.ShapeNumber(object->mShape.Get()));
            Ev(uint32_t(object->mCoatColor));
            Ev(object->mHasMaterials);
        }
    }
}
uint32_t Users(const PartMaterialTable &table)
{
    uint32_t users = 0;
    for (const auto &[part, materials] : table)
        for (const auto &[layer, material] : materials) users += uint32_t(material.mUsers.size());
    return users;
}

} // namespace

DIFF_TEST(CASLockedObjects_GetCoatColor, 0xced350)
{
    const auto original = ctx.Original<int32_t(__thiscall *)(cTSCASBodyPartSystem *)>(0xced350);
    partmesh::textures::ForgetTextures(); // another test's
    Heap heap(ctx);
    uint32_t fixed = 0, colored = 0, none = 0;
    for (const uint32_t seed : fuzz::Seeds(4000)) {
        Compare(ctx, "GetCoatColor", seed, [&](int side) {
            Rng rng(seed);
            WornWorld world(rng);
            gWorn = &world;
            WornSystem system(rng);
            system.Stack(rng);
            partmesh::textures::gQueries = 0;
            const partmesh::Enter enter(world);
            const int32_t color = side ? system.Get()->GetCoatColor() : original(system.Get());
            Ev(uint32_t(color));
            LogAll(world, system);
            ++(system.Get()->mUsesPlainCoat != 0 ? fixed : color != 0 ? colored : none);
        });
    }
    fuzz::RequireOccurred(ctx, "the last gene's colour", fixed, 400);
    fuzz::RequireOccurred(ctx, "a gene's colour", colored, 200);
    fuzz::RequireOccurred(ctx, "no colour", none, 400);
}

DIFF_TEST(CASLockedObjects_UpdateMaterialUsers, 0xcfc1f0)
{
    using Update = void(__thiscall *)(cTSCASBodyPartSystem *, const PartMeshEntry *, const cTSCASLockedObject *, uint32_t);
    const auto original = ctx.Original<Update>(0xcfc1f0);
    partmesh::textures::ForgetTextures(); // another test's
    Heap heap(ctx);
    uint32_t added = 0, removed = 0, without = 0;
    for (const uint32_t seed : fuzz::Seeds(3000)) {
        Compare(ctx, "UpdateMaterialUsers", seed, [&](int side) {
            Rng rng(seed);
            WornWorld world(rng);
            gWorn = &world;
            WornSystem system(rng);
            PartMeshEntry meshes[2];
            std::vector<Object> objects;
            for (PartMeshEntry &mesh : meshes) {
                mesh.mKind = rng() % 3;
                mesh.mKey = rng() % 2;
                mesh.mId = rng() % 5;
            }
            for (uint32_t i = 0; i < 3; ++i) {
                LockedObjectKey key;
                key.mPart = RandomKey(rng);
                const Object &object = objects.emplace_back(NewObject(rng, key));
                if (rng() % 8 != 0) object->mShape = reinterpret_cast<nGZSceneGraph::cIShape *>(&world.shapes[i]);
            }
            world.cached = rng() % 4 != 0; // else the first call asks the framework for the material manager
            const partmesh::Enter enter(world);
            for (uint32_t n = 1 + rng() % 8; n > 0; --n) {
                const PartMeshEntry &mesh = meshes[rng() % 2];
                const cTSCASLockedObject &object = *objects[rng() % 3].Get();
                const uint32_t wears = fuzz::DirtyBool(rng() % 3 != 0, seed);
                const uint32_t before = Users(system.materials);
                if (side) system.Get()->UpdateMaterialUsers(mesh, object, (wears & 1) != 0);
                else original(system.Get(), &mesh, &object, wears);
                const uint32_t after = Users(system.materials);
                Ev(after);
                ++(after > before ? added : after < before ? removed : without);
            }
            for (const Object &object : objects) object->mShape = nullptr;
            LogAll(world, system);
        });
    }
    fuzz::RequireOccurred(ctx, "users added", added, 500);
    fuzz::RequireOccurred(ctx, "users removed", removed, 200);
    fuzz::RequireOccurred(ctx, "nothing changed", without, 500);
}

namespace {

void __fastcall StandFollow(const cTSCASLockedObject *self, void *, const PartMeshEntry *mesh, uint32_t move, uint32_t refresh)
{
    Log({0xd02610, uint32_t(self->mCoatColor), mesh->mId, move & 0xff, refresh & 0xff});
}

} // namespace

DIFF_TEST(CASLockedObjects_MoveLockedObjects, 0xcfb180)
{
    using Move = void(__thiscall *)(cTSCASBodyPartSystem *, const PartMeshEntry *, uint32_t, uint32_t);
    const auto original = ctx.Original<Move>(0xcfb180);
    partmesh::textures::ForgetTextures(); // another test's
    Heap heap(ctx);
    const shape::StandIn follow(0xd02610, &cTSCASLockedObject::FollowPart, &StandFollow);
    static const Table shapeTable = MakeTable({});
    uint32_t moved = 0, left = 0;
    for (const uint32_t seed : fuzz::Seeds(1000)) {
        Compare(ctx, "MoveLockedObjects", seed, [&](int side) {
            Rng rng(seed);
            partmesh::System system(seed);
            Fake shape;
            shape.table = shapeTable.data();
            PartMeshEntry mesh;
            mesh.mId = seed;
            for (uint32_t i = rng() % 6; i > 0; --i) {
                const Object &object = mesh.mLinks.emplace_back(rng() % 6 != 0 ? new cTSCASLockedObject : nullptr);
                if (!object) continue;
                object->mCoatColor = int32_t(i); // tells them apart
                object->mEnabled = uint8_t(Pick(rng, {0, 1, 1, 0x80}));
                if (rng() % 4 != 0) object->mShape = reinterpret_cast<nGZSceneGraph::cIShape *>(&shape);
            }
            const bool move = rng() % 2 != 0, refresh = rng() % 2 != 0;
            partmesh::gLog.clear();
            if (side) system.Get()->MoveLockedObjects(&mesh, move, refresh);
            else original(system.Get(), &mesh, move, refresh);
            for (const uint32_t word : partmesh::gLog) Ev(word);
            moved += uint32_t(partmesh::gLog.size() / 5);
            left += uint32_t(mesh.mLinks.size() - partmesh::gLog.size() / 5);
            mesh.mLinks.clear();
            Ev(uint32_t(shape.refs));
        });
    }
    fuzz::RequireOccurred(ctx, "an object that follows", moved, 1000);
    fuzz::RequireOccurred(ctx, "one that does not", left, 1000);
}

DIFF_TEST(CASLockedObjects_UpdateLockedObjects, 0xcf8960)
{
    using Update = void(__thiscall *)(cTSCASBodyPartSystem *, uint32_t, uint32_t);
    const auto original = ctx.Original<Update>(0xcf8960);
    partmesh::textures::ForgetTextures(); // another test's
    Heap heap(ctx);
    const shape::StandIn meshes(0xcf04b0, &cTSCASBodyPartSystem::GetOrLoadPartMesh, &StandMesh);
    const shape::StandIn create(0xcfeee0, &cTSCASLockedObjectManager::CreateLockedObject, &StandCreate);
    uint32_t worn = 0, takenOff = 0, wornAgain = 0, withEars = 0, users = 0;
    for (const uint32_t seed : fuzz::Seeds(6000)) {
        Compare(ctx, "UpdateLockedObjects", seed, [&](int side) {
            Rng rng(seed);
            WornWorld world(rng);
            gWorn = &world;
            WornSystem system(rng);
            const uint32_t kind = Pick(rng, {0, 1, 2, 3, 4, 5, 7}), key = 1 + rng() % 2;
            partmesh::textures::gQueries = 0;
            for (uint32_t id = 0; id < 5; ++id)
                if (rng() % 4 == 0) world.meshes[{id, 0}].mLinks.emplace_back(); // a null among them
            const partmesh::Enter enter(world);
            // The stack changes between the calls: things are put on, taken off and put on again.
            std::map<const cTSCASLockedObject *, bool> seen;
            for (uint32_t n = 1 + rng() % 5; n > 0; --n) {
                system.Stack(rng);
                if (rng() % 3 == 0) system.Colour(rng);
                if (side) system.Get()->UpdateLockedObjects(kind, key);
                else original(system.Get(), kind, key);
                LogObjects(world);
                if (side == 0) continue;
                for (const auto &[where, mesh] : world.meshes) {
                    for (const Object &object : mesh.mLinks) {
                        if (!object) continue;
                        const auto before = seen.find(object.Get());
                        const bool isWorn = object->mEnabled != 0 && object->mShape;
                        if (before == seen.end()) {
                            worn += isWorn;
                            withEars += (object->WornBy().mParts & 0x280) == 0x280;
                        } else {
                            takenOff += before->second && !isWorn;
                            wornAgain += !before->second && isWorn;
                        }
                        seen[object.Get()] = isWorn;
                    }
                }
                users += Users(system.materials);
            }
            world.meshes.clear(); // what the objects let go of is compared too
            LogAll(world, system);
        });
    }
    fuzz::RequireOccurred(ctx, "an object put on", worn, 1000);
    fuzz::RequireOccurred(ctx, "one taken off", takenOff, 500);
    fuzz::RequireOccurred(ctx, "one put on again", wornAgain, 100);
    fuzz::RequireOccurred(ctx, "one for the ears too", withEars, 300);
    fuzz::RequireOccurred(ctx, "one with the part's materials on", users, 500);
}
