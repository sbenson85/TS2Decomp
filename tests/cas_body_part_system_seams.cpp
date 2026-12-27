// Differential tests for what nTSCASCore::cTSCASBodyPartSystem does with all its meshes at once (lane 261224c): collecting
// them, bringing their seams and those of the locked objects on them together, a region's centre and its fit to an outfit, and
// the two small questions it asks the skin catalog's entries.
//
// The world is the part-mesh tests' (cas_part_mesh_world.h): real meshes in the system's real table, built twice from one seed.
// The locked objects and their data are real ones of ours; no function here builds or destroys one. Compared: every field of every mesh and object by its bits, the blocks of the service
// still held, and the counts.
//
// Narrowing (0xcfa2d0, 0xcfa6e0): the blocks each side takes on the way are not compared, only what is left. The original
// keeps a tree of its own per body (0xcec240, 0xcec040; averaged by 0xcfa980, 0xcfa540), and ours uses std::map; no caller
// sees either.
#include "cas_part_mesh_world.h"

#include "cas/cTSCASLockedObjectData.h"
#include "cas/cTSHairToneEntry.h"
#include "cas/cTSMeshOverlayEntry.h"
#include "cas/cTSSkinBase.h"
#include "cas/cTSTextureOverlayEntry.h"

#include <limits>
#include <memory>
#include <new>

using namespace partmesh;

namespace {

float SmallFloat(Rng &rng) { return static_cast<float>(static_cast<int>(rng() % 4001) - 2000) / 96.0f; }
template <size_t N> void Fill(float (&values)[N], Rng &rng)
{
    for (float &value : values) value = SmallFloat(rng);
}

// ---- Locked objects ----

struct Locked {
    cTSCASLockedObjectData data; // before the object, which lets go of it
    cTSCASLockedObject object;
    bool hasData;

    explicit Locked(Rng &rng) : hasData(rng() % 6 != 0)
    {
        data.mRefCount = object.mRefCount = 1; // ours: neither is deleted by the last of the others
        object.mPositions.resize(rng() % 7);
        object.mNormals.resize(rng() % 3 == 0 ? rng() % 7 : object.mPositions.size());
        for (PartPoint &point : object.mPositions) Fill(point.mXyz, rng);
        for (PartPoint &point : object.mNormals) Fill(point.mXyz, rng);
        if (hasData) object.mData = &data;
        data.mCategory = rng();
        data.mSubtype = rng();
        data.mWornBy.mPart = {uint32_t(rng()), uint32_t(rng()), uint32_t(rng()), uint32_t(rng())};
        data.mLinks.resize(rng() % 6);
        for (LockedPointLink &link : data.mLinks) link = {uint32_t(rng() % 8), uint32_t(1 + rng() % 3)}; // some past the points
    }
    Locked(const Locked &) = delete;
    void AddTo(Dump &dump)
    {
        dump.Words("positions", object.mPositions.data(), object.mPositions.size() * sizeof(PartPoint));
        dump.Words("normals", object.mNormals.data(), object.mNormals.size() * sizeof(PartPoint));
        dump.Part("its count") = {object.mRefCount};
    }
};

// ---- Meshes ----

// A system with some meshes of every kind, their vertices on a few seams, and locked objects on them.
struct Bodies {
    std::vector<std::unique_ptr<Locked>> objects; // before the system, whose meshes let go of them
    System system;

    explicit Bodies(uint32_t seed) : system(seed)
    {
        Rng rng(seed);
        system.Get()->mAge = rng() % 2 == 0 ? 0 : 1 + rng() % 3;
        for (uint32_t n = rng() % 9; n > 0; --n) {
            const PartIdentity part(2 + rng() % 6, rng() % 2, rng() % 3 == 0 ? rng() % 5 : 0);
            const uint32_t level = rng() % 6 == 0 ? 0x8000 << rng() % 2 : rng() % 2; // a body's key has 16 bits of it
            PartMeshEntry &mesh = system.meshes[part.TableKey()][level];
            if (!mesh.mGroups.empty()) continue;
            mesh.mKind = part.mKind;
            mesh.mKey = part.mKey;
            mesh.mId = part.mId;
            mesh.mPartId = level;
            mesh.mGroups.resize(1 + rng() % 3);
            for (PartMeshGroup &group : mesh.mGroups) {
                group.resize(rng() % 6);
                for (PartMeshVertex &vertex : group) {
                    Fill(vertex.mPosition, rng);
                    Fill(vertex.mNormal, rng);
                    vertex.mSeamVertexId = rng() % 6;
                }
            }
            for (uint32_t links = rng() % 4; links > 0; --links) {
                if (rng() % 5 == 0) {
                    mesh.mLinks.emplace_back();
                    continue;
                }
                objects.push_back(std::make_unique<Locked>(rng));
                mesh.mLinks.push_back(cRZAutoRefCount<cTSCASLockedObject>(&objects.back()->object));
            }
        }
    }
    void AddTo(Dump &dump)
    {
        for (const auto &[part, levels] : system.meshes)
            for (const auto &[level, mesh] : levels) AddEntry(dump, mesh, nullptr);
        for (const auto &object : objects) object->AddTo(dump);
    }
};

// `run(bodies, original)` on `runs` systems a side; how often it moved something.
template <class Run> int CheckBodies(difftest::Context &ctx, const char *name, int runs, Run run)
{
    LoggedAllocator allocator(ctx);
    Rng rng(uint32_t(std::strlen(name)) * 977);
    int moved = 0;
    for (int i = 0; i < runs; ++i) {
        const uint32_t seed = rng(), arguments = rng();
        Dump before, dumps[2];
        for (int side = 0; side < 2; ++side) {
            Bodies bodies(seed);
            if (side == 0) bodies.AddTo(before);
            const size_t live = LoggedAllocator::live.size();
            Rng own(arguments);
            const long long blocks = BlocksOf([&] { run(bodies, side == 0, own); });
            dumps[side].Part("blocks") = {uint32_t(blocks), uint32_t(LoggedAllocator::live.size() - live)};
            bodies.AddTo(dumps[side]);
        }
        if (!Same(ctx, name, dumps[0], dumps[1])) break;
        moved += !std::equal(before.parts.begin(), before.parts.end(), dumps[0].parts.begin() + 1, dumps[0].parts.end());
    }
    if (!LoggedAllocator::live.empty()) ctx.Fail("%s: %zu service blocks left", name, LoggedAllocator::live.size());
    return moved;
}

using AverageSeams = void(__thiscall *)(void *, uint32_t kind, uint32_t key, bool allKinds, bool allKeys);

} // namespace

DIFF_TEST(CASSeams_CollectMeshes, 0xcf06e0)
{
    const auto collect = ctx.Original<void(__thiscall *)(void *, PartMeshPointers *)>(0xcf06e0);
    LoggedAllocator allocator(ctx);
    Rng rng(0xcf06e0);
    for (int i = 0; i < 1500; ++i) {
        Bodies bodies(rng());
        const uint32_t held = rng() % 12;
        Dump dumps[2];
        for (int side = 0; side < 2; ++side) {
            PartMeshPointers found(held); // what was there goes, its block stays
            LoggedAllocator::log.clear();
            if (side == 0) collect(bodies.system.bytes, &found);
            else bodies.system.Get()->CollectMeshes(&found);
            std::vector<uint32_t> &blocks = dumps[side].Part("service blocks");
            for (const int64_t entry : LoggedAllocator::log) blocks.push_back(uint32_t(entry));
            dumps[side].Part("capacity") = {uint32_t(found.capacity())};
            dumps[side].Words("meshes", found.data(), found.size() * sizeof(found[0]));
        }
        if (!Same(ctx, "CollectMeshes", dumps[0], dumps[1])) return;
    }
}

DIFF_TEST(CASSeams_AverageMeshSeams, 0xcfa2d0)
{
    const auto average = ctx.Original<AverageSeams>(0xcfa2d0);
    const int moved = CheckBodies(ctx, "AverageMeshSeams", 3000, [&](Bodies &bodies, bool original, Rng &rng) {
        const uint32_t kind = 2 + rng() % 6, key = rng() % 3;
        const bool allKinds = rng() % 2 != 0, allKeys = rng() % 2 != 0;
        if (original) average(bodies.system.bytes, kind, key, allKinds, allKeys);
        else bodies.system.Get()->AverageMeshSeams(kind, key, allKinds, allKeys);
    });
    if (moved < 1000) ctx.Fail("only %d runs moved a vertex", moved);
}

DIFF_TEST(CASSeams_AverageLockedObjectSeams, 0xcfa6e0)
{
    const auto average = ctx.Original<AverageSeams>(0xcfa6e0);
    const int moved = CheckBodies(ctx, "AverageLockedObjectSeams", 4000, [&](Bodies &bodies, bool original, Rng &rng) {
        const uint32_t kind = 2 + rng() % 6, key = rng() % 3;
        const bool allKinds = rng() % 2 != 0, allKeys = rng() % 2 != 0;
        if (original) average(bodies.system.bytes, kind, key, allKinds, allKeys);
        else bodies.system.Get()->AverageLockedObjectSeams(kind, key, allKinds, allKeys);
    });
    if (moved < 500) ctx.Fail("only %d runs moved a point", moved);
}

// ---- What a locked object answers --------------------------------------------------------------------------------------

DIFF_TEST(CASSeams_LockedObject, 0xcff1c0)
{
    const auto category = ctx.Original<uint32_t(__thiscall *)(const void *)>(0xcfeba0);
    const auto subtype = ctx.Original<uint32_t(__thiscall *)(const void *)>(0xd025f0);
    const auto family = ctx.Original<const Key *(__thiscall *)(const void *)>(0xcff0c0);
    const auto append = ctx.Original<void(__thiscall *)(const void *, LockedSeamPointVector *)>(0xcff1c0);
    const auto set = ctx.Original<void(__thiscall *)(void *, const LockedSeamPoint *)>(0xd04380);
    LoggedAllocator allocator(ctx);
    Rng rng(0xcff1c0);
    for (int i = 0; i < 4000; ++i) {
        const uint32_t seed = rng();
        Dump dumps[2];
        for (int side = 0; side < 2; ++side) {
            Rng own(seed);
            Locked locked(own);
            cTSCASLockedObject *const object = &locked.object;
            Dump &dump = dumps[side];
            dump.Part("category, subtype") = side == 0 ? std::vector<uint32_t>{category(object), subtype(object)}
                                                       : std::vector<uint32_t>{object->Category(), object->Subtype()};
            const Key *const key = side == 0 ? family(object) : &object->Family();
            dump.Part("family from") = {uint32_t(key == &locked.data.mWornBy.mPart), uint32_t(key == GetZeroResourceKey())};
            LockedSeamPointVector points(own() % 3);
            std::memset(points.data(), 0, points.size() * sizeof(LockedSeamPoint));
            LoggedAllocator::log.clear();
            if (side == 0) append(object, &points);
            else object->AppendSeamPoints(&points);
            std::vector<uint32_t> &blocks = dump.Part("service blocks");
            for (const int64_t entry : LoggedAllocator::log) blocks.push_back(uint32_t(entry));
            dump.Words("seam points", points.data(), points.size() * sizeof(LockedSeamPoint));
            for (int n = 0; n < 3; ++n) {
                LockedSeamPoint point = {uint32_t(own()), uint32_t(own() % 9), {}, {}};
                Fill(point.mPosition.mXyz, own);
                Fill(point.mNormal.mXyz, own);
                if (side == 0) set(object, &point);
                else object->SetSeamPoint(point);
            }
            locked.AddTo(dump);
        }
        if (!Same(ctx, "cTSCASLockedObject", dumps[0], dumps[1])) return;
    }
}

// ---- Regions -----------------------------------------------------------------------------------------------------------

namespace {

// A mesh and a mask with fewer, as many or more weights than it has vertices.
struct Region {
    PartMeshEntry mesh;
    RegionMaskEntry mask;
    size_t vertices = 0;

    explicit Region(Rng &rng)
    {
        mesh.mKind = rng() % 8;
        mesh.mKey = rng() % 2;
        mesh.mId = rng() % 5;
        mesh.mPartId = rng() % 3;
        mesh.mGroups.resize(rng() % 4);
        for (PartMeshGroup &group : mesh.mGroups) {
            group.resize(rng() % 6);
            vertices += group.size();
            for (PartMeshVertex &vertex : group) Fill(vertex.mPosition, rng);
        }
        static constexpr float kWeights[] = {0.0f, 1.0f, 0.5f, 0.0001f, 0.000099f, 0.001f, 0.000999f, 0.01f, 0.25f, -0.5f,
                                              std::numeric_limits<float>::quiet_NaN()}; // no less than any least weight
        const size_t weights = rng() % 4 == 0 ? rng() % 20 : vertices;
        for (size_t n = 0; n < weights; ++n)
            mask.mWeights.push_back(rng() % 3 == 0 ? float(rng() % 1000) / 999.0f : kWeights[rng() % std::size(kWeights)]);
    }
};

struct Outfit : Fake {
    PartPointVector points;
    bool hasPoints = true;
};
// The original's MakeId reads the key, the level and the flag as bytes (0xce5bd4, 0xce5bca, 0xce5bb0): what is above them is not
// compared.
uint32_t __fastcall OutfitShape(Outfit *, void *, uint32_t kind, uint8_t key, uint8_t level, uint32_t id, uint8_t last)
{
    Log({15, kind, key, level, id, last});
    return kind * 1000 + id;
}
const PartPointVector *__fastcall OutfitPoints(Outfit *self, void *, uint32_t shape)
{
    Log({13, shape});
    return self->hasPoints ? &self->points : nullptr;
}

} // namespace

DIFF_TEST(CASSeams_RegionCentre, 0xce9710)
{
    using Centre = bool(__thiscall *)(void *, const RegionMaskEntry *, float, const PartMeshEntry *, float *);
    const auto centreOf = ctx.Original<Centre>(0xce9710);
    LoggedAllocator allocator(ctx);
    Rng rng(0xce9710);
    int found = 0;
    for (int i = 0; i < 6000; ++i) {
        const Region region(rng);
        const float least = rng() % 2 ? 0.5f : float(rng() % 100) / 99.0f;
        float centres[2][3] = {{7, 8, 9}, {7, 8, 9}};
        const bool a = centreOf(nullptr, &region.mask, least, &region.mesh, centres[0]);
        const bool b = RegionCentre(region.mask, least, region.mesh, centres[1]);
        ++ctx.cases;
        found += a;
        if (a != b || std::memcmp(centres[0], centres[1], sizeof(centres[0])) != 0) {
            ctx.Fail("RegionCentre: %d (%g %g %g), ours %d (%g %g %g)", a, centres[0][0], centres[0][1], centres[0][2], b, centres[1][0],
                     centres[1][1], centres[1][2]);
            return;
        }
    }
    if (found < 2000) ctx.Fail("only %d regions had a centre", found);
}

DIFF_TEST(CASSeams_FitRegionToOutfit, 0xce3010)
{
    const auto fit = ctx.Original<bool(__thiscall *)(void *, const RegionMaskEntry *, PartMeshEntry *, void *)>(0xce3010);
    LoggedAllocator allocator(ctx);
    const Table table = MakeTable({{13, Slot(OutfitPoints)}, {15, Slot(OutfitShape)}});
    Rng rng(0xce3010);
    for (int i = 0; i < 6000; ++i) {
        const uint32_t seed = rng();
        Dump dumps[2];
        for (int side = 0; side < 2; ++side) {
            Rng own(seed);
            Region region(own);
            Outfit outfit;
            outfit.table = table.data();
            outfit.hasPoints = own() % 8 != 0;
            outfit.points.resize(region.vertices * 2);
            for (PartPoint &point : outfit.points) Fill(point.mXyz, own);
            gLog.clear();
            const bool ok = side == 0 ? fit(nullptr, &region.mask, &region.mesh, &outfit) : FitRegionToOutfit(region.mask, &region.mesh, reinterpret_cast<nTSCASCore::cITSBodyPartData *>(&outfit));
            dumps[side].Part("result") = {ok};
            dumps[side].Part("calls") = gLog;
            AddEntry(dumps[side], region.mesh, nullptr);
        }
        if (!Same(ctx, "FitRegionToOutfit", dumps[0], dumps[1])) return;
    }
}

// ---- What it asks the skin catalog -------------------------------------------------------------------------------------

namespace {

void __fastcall CatalogFindType3(Fake *, void *, SkinPtrVector *out, void *predicate, uint32_t append, uint32_t max)
{
    const auto *const filter = static_cast<const cTSSkinBaseFilter *>(static_cast<cITSSkinBaseFilter *>(predicate));
    Log({0x48, uint32_t(out->size()), append & 0xff, max, filter->mCriteria, filter->mSpecies, filter->mAges, filter->mGenders,
         filter->mParts});
    LogKey(filter->mFamily);
    for (int i = 0; i < gWorld->entriesFound; ++i) out->push_back(&gWorld->entries[i]);
}

} // namespace

DIFF_TEST(CASSeams_FindHairTone, 0xceefb0)
{
    const auto find = ctx.Original<cITSHairToneEntry *(__thiscall *)(void *)>(0xceefb0);
    LoggedAllocator allocator(ctx);
    const Table table = MakeTable({{18, Slot(CatalogFindType3)}});
    Rng rng(0xceefb0);
    for (int i = 0; i < 1000; ++i) {
        const uint32_t seed = rng();
        Dump dumps[2];
        for (int side = 0; side < 2; ++side) {
            World world(seed);
            world.catalog.table = table.data();
            world.entriesFound = int(seed % 3);
            System system(seed);
            Rng own(seed);
            for (auto &guid : system.Get()->mGuids)
                for (uint32_t offset = 0; offset < sizeof(guid); offset += 4) {
                    const uint32_t word = own();
                    std::memcpy(reinterpret_cast<uint8_t *>(&guid) + offset, &word, 4);
                }
            void *entry = nullptr;
            Run(world, dumps[side], [&] { entry = side == 0 ? find(system.bytes) : system.Get()->FindHairTone(); });
            dumps[side].Part("result") = {entry == nullptr ? 0u : entry == &world.entries[0] ? 1u : 2u};
        }
        if (!Same(ctx, "FindHairTone", dumps[0], dumps[1])) return;
    }
}

namespace {

// An entry of the catalog and its overlay face, which answers its bin in another slot for each type.
struct Overlay : Fake {
    Fake face;
    uint32_t type = 0, iid = 0, bin = 0, subtype = 0, priority = 0;
};
Overlay *gOverlay = nullptr;

bool __fastcall OverlayQuery(Overlay *self, void *, uint32_t iid, void **out)
{
    Log({0, iid});
    if (iid != self->iid) return false;
    ++self->face.refs;
    *out = &self->face;
    return true;
}
uint32_t __fastcall OverlayType(Overlay *self, void *) { return self->type; }
uint32_t __fastcall OverlayPriority(Overlay *self, void *) { return self->priority; }
Fake *__fastcall FaceEntry(Fake *, void *) { return gOverlay; }
uint32_t __fastcall FaceSubtype(Fake *, void *) { return gOverlay->subtype; }
uint32_t __fastcall FaceBin(Fake *, void *) { return gOverlay->bin; }

} // namespace

DIFF_TEST(CASSeams_GetOverlayPlacement, 0xcf1c20)
{
    using Placement = bool(__cdecl *)(void *, uint32_t *, uint32_t *, uint16_t *);
    const auto original = ctx.Original<Placement>(0xcf1c20);
    const Table entryTable = MakeTable({{0, Slot(OverlayQuery)}, {12, Slot(OverlayType)}, {26, Slot(OverlayPriority)}});
    const Table meshFace = MakeTable({{3, Slot(FaceEntry)}, {4, Slot(FaceSubtype)}, {6, Slot(FaceBin)}});
    const Table textureFace = MakeTable({{3, Slot(FaceEntry)}, {4, Slot(FaceSubtype)}, {7, Slot(FaceBin)}});
    Rng rng(0xcf1c20);
    for (int i = 0; i < 4000; ++i) {
        Overlay overlay;
        overlay.table = entryTable.data();
        overlay.type = rng() % 4 == 0 ? rng() % 16 : 4 + rng() % 2;
        const bool isMesh = overlay.type == cTSMeshOverlayEntry::kSkinTypeMeshOverlay;
        overlay.face.table = (isMesh ? meshFace : textureFace).data();
        overlay.iid = rng() % 6 == 0 ? 0 : isMesh ? cITSMeshOverlayEntry::kInterfaceId : cITSTextureOverlayEntry::kInterfaceId;
        overlay.bin = rng();
        overlay.subtype = rng();
        overlay.priority = rng();
        gOverlay = &overlay;
        void *const entry = i % 50 == 0 ? nullptr : &overlay;
        Dump dumps[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            uint32_t bin = 0xb1b1, subtype = 0x5757;
            uint16_t priority = 0xf0f0;
            const bool ok = side == 0 ? original(entry, &bin, &subtype, &priority)
                                      : GetOverlayPlacement(static_cast<cITSSkinEntryBase *>(entry), &bin, &subtype, &priority);
            dumps[side].Part("result") = {ok, bin, subtype, priority};
            dumps[side].Part("calls") = gLog;
            dumps[side].Part("references") = {uint32_t(overlay.refs), uint32_t(overlay.face.refs)};
            if (overlay.face.refs != 0) ctx.Fail("GetOverlayPlacement: side %d left %d references", side, overlay.face.refs);
        }
        if (!Same(ctx, "GetOverlayPlacement", dumps[0], dumps[1])) return;
    }
}
