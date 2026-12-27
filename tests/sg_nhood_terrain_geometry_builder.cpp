// Differential tests of nTSSG::cNHoodTerrainGeometryBuilder as a whole class (lane 261212l, world-lot WL-NTa;
// src/sg/cNHoodTerrainGeometryBuilder.h), on our cGeometryBuilder base. The fixture is tests/sg_geometry_builder_fixture.h
// (the tape, the world, the containers).
//
// Each side's builder is made as cNHoodTerrain makes it (0x29ed20): the original's 0x24 bytes from the image's operator
// new 0x824632 and its constructor 0x3baf20 (mostDerived 1), ours with new. The terrain is a fake laid out as
// cNHoodTerrainGeometry (src/sg/cNHoodTerrainGeometryBuilder.h) with a counting cIGZUnknown at +0, its lists real
// std containers, its subsets real cNHoodTerrainSubset objects; each side builds its own from the same seed.
//
//   sg_nhood_terrain_builder_slots  random calls through the builder's faces: Connect / Disconnect, Notify / Ask,
//                                   OnEvent, OnQuery, the event attribute, SetListener, QueryInterface over the iids
//                                   through either face, the type info (levels 0..5 and large ones: the name's %d),
//                                   Write and Read of a tape the builder wrote (versions changed, short tapes),
//                                   GetName, Build of a small terrain; a null terrain in some seeds (no Build then).
//                                   Bodies: the constructor 0x3baf20, the destructor 0x3bafb0 and the deleting
//                                   destructor 0x3bb020, Read (shared_vf_3b7bd0, 0x3b7bd0, through our persist face),
//                                   GetTypeInfo 0x3bb460, Write 0x3bb4e0, GetName 0x3bb061 + 0x3bb070, and op 0's
//                                   QueryInterface through the +0x20 builder face (the game's adjustor thunk 0x3bb41c,
//                                   ours compiler-made).
//   sg_nhood_terrain_builder_build  Build (0x3bb0c3 + 0x3bb0d0) of random terrains at levels 0..5 into containers of
//                                   ours (some holding groups already): empty and non-empty vertex lists, subsets with
//                                   no triangles, with no indices, repeated in a level's list or in the map (several
//                                   keys naming one subset), names in any case; the container dumped after.
//
// Left out, with the original's reasons (both sides read past a range): subset numbers past the subset list and level
// lists shorter than mLevelSubsetCount (unchecked vector indices).
#include "difftest.h"
#include "sg_geometry_builder_fixture.h"
#include "sgfx.h"
#include "vt_pairs.h"
#include "word_ptr.h"

#include "sg/cGeometryDataContainerClass.h"
#include "sg/cNHoodTerrainGeometryBuilder.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

using namespace nGZSceneGraph;
using namespace sgbfx;
using nTSSG::cNHoodTerrainGeometry;
using nTSSG::cNHoodTerrainGeometryBuilder;
using nTSSG::cNHoodTerrainSubset;

using GameNewFn = void *(__cdecl *)(size_t);
using CtorFn = void *(__thiscall *)(void *, uint32_t, cIGZUnknown *, uint32_t);

constexpr uint32_t kSize = 0x24;
constexpr uint32_t kPersistFace = 0x0c;
constexpr uint32_t kBuilderFace = 0x20;
constexpr uint32_t kTerrainTag = 0x6f000000; // the fake terrain object (builder +0x18 points at its face)

// ---- the terrain fake ----

// The terrain's cIGZUnknown face (+0): counts, answers no interface.
class TerrainUnknown : public cIGZUnknown {
public:
    bool QueryInterface(uint32_t, void **out) override
    {
        if (out) *out = nullptr;
        return false;
    }
    uint32_t AddRef() override { return ++mRefs; }
    uint32_t Release() override { return --mRefs; }
    uint32_t mRefs = 0;
};

struct Terrain {
    cNHoodTerrainGeometry geometry;
    std::vector<cNHoodTerrainSubset *> subsets; // owned (geometry.mSubsets holds the same pointers)

    Terrain()
    {
        std::memset(geometry.mBeforeLevelSubsetCount, 0, sizeof geometry.mBeforeLevelSubsetCount);
        std::memset(geometry.mBeforePositions, 0, sizeof geometry.mBeforePositions);
        std::memset(geometry.mSubsetNameMap, 0, sizeof geometry.mSubsetNameMap);
        geometry.mLevelSubsetCount = 0;
        ::new (geometry.mBeforeLevelSubsetCount) TerrainUnknown;
    }
    ~Terrain()
    {
        for (cNHoodTerrainSubset *s : subsets) delete s;
    }
    TerrainUnknown &Unknown() { return *reinterpret_cast<TerrainUnknown *>(geometry.mBeforeLevelSubsetCount); }
    cIGZUnknown *Face() { return &Unknown(); }
};

const char *const kNames[] = {"lod0_grass", "LOD0_GRASS", "road", "", "water_edge", "x", "Road", "cliff"};
constexpr unsigned kNameCount = sizeof(kNames) / sizeof(kNames[0]);

float SmallValue(std::mt19937 &rng) { return float(int32_t(rng() % 2001) - 1000) / 8.0f; }

// A random terrain: `few` keeps the lists short (the slots test's).
void FillTerrain(Terrain &t, std::mt19937 &rng, bool few)
{
    difftest::NotCounted quiet;
    cNHoodTerrainGeometry &g = t.geometry;
    const uint32_t vertices = rng() % 4 == 0 ? 0 : 1 + rng() % (few ? 4 : 12);
    for (uint32_t i = 0; i < vertices; ++i) {
        cNHoodTerrainGeometry::Vec3 p, n;
        cNHoodTerrainGeometry::Vec2 uv;
        for (float &f : p.v) f = SmallValue(rng);
        for (float &f : n.v) f = SmallValue(rng);
        for (float &f : uv.v) f = SmallValue(rng);
        g.mPositions.push_back(p);
        if (rng() % 6) g.mNormals.push_back(n); // the lists' lengths differ in some
        if (rng() % 6) g.mTexCoords.push_back(uv);
    }
    // Some lists are empty but still hold storage (begin != null), unlike never-filled ones.
    if (g.mNormals.empty() && rng() % 2) {
        g.mNormals.push_back({});
        g.mNormals.clear();
    }
    if (g.mTexCoords.empty() && rng() % 2) {
        g.mTexCoords.push_back({});
        g.mTexCoords.clear();
    }
    const uint32_t subsetCount = 1 + rng() % (few ? 3 : 8);
    for (uint32_t i = 0; i < subsetCount; ++i) {
        cNHoodTerrainSubset *s = new cNHoodTerrainSubset;
        const char *name = kNames[rng() % kNameCount];
        s->mName.value = name;
        s->mMaterialName.value = kNames[rng() % kNameCount];
        if (rng() % 3) {
            for (uint32_t k = 1 + rng() % 4; k > 0; --k) s->mTriangles.push_back(rng());
        }
        if (rng() % 4) {
            for (uint32_t k = rng() % 10; k > 0; --k) s->mIndices.push_back(uint16_t(rng()));
        }
        t.subsets.push_back(s);
        g.mSubsets.push_back(s);
    }
    g.mLevelSubsetCount = rng() % (few ? 4 : 10);
    for (std::vector<uint16_t> &list : g.mLevelSubsets) {
        for (uint32_t i = 0; i < g.mLevelSubsetCount + rng() % 3; ++i) list.push_back(uint16_t(rng() % subsetCount));
    }
    for (uint32_t i = rng() % (few ? 4 : 12); i > 0; --i) {
        const int32_t key = int32_t(rng() % 64) - 16;
        g.mSubsetMap[key] = uint16_t(rng() % subsetCount);
    }
}

// ---- a side's builder ----
cIGeometryBuilder *Face(uint8_t *object) { return reinterpret_cast<cIGeometryBuilder *>(object + kBuilderFace); }
cIGZPersistSerializable2 *Persist(uint8_t *object)
{
    return reinterpret_cast<cIGZPersistSerializable2 *>(object + kPersistFace);
}

// cNHoodTerrain's construction: the image's operator new and the constructor (original), or ours; one reference taken.
uint8_t *Make(uint32_t level, cIGZUnknown *terrain)
{
    uint8_t *object;
    if (gOriginal) {
        void *const memory = gCtx->Original<GameNewFn>(0x824632)(kSize);
        object = static_cast<uint8_t *>(gCtx->Original<CtorFn>(0x3baf20)(memory, level, terrain, 1));
    } else {
        cNHoodTerrainGeometryBuilder *const ours = new cNHoodTerrainGeometryBuilder(level, terrain);
        object = reinterpret_cast<uint8_t *>(ours);
        const uint32_t face = uint32_t(reinterpret_cast<uint8_t *>(static_cast<cIGeometryBuilder *>(ours)) - object);
        const uint32_t persist =
            uint32_t(reinterpret_cast<uint8_t *>(static_cast<cIGZPersistSerializable2 *>(ours)) - object);
        if (face != kBuilderFace || persist != kPersistFace) drawfx::Note("faces moved", {face, persist});
    }
    {
        difftest::NotCounted quiet;
        drawfx::AddRange(object, kSize, kBuilderTag);
    }
    drawfx::Note("first count", Face(object)->AddRef());
    return object;
}

// The object's words that are not vtables: the count, the extra listener, the vbtable's entries, the level, the
// terrain, the vtordisp.
void NoteWords(uint8_t *object)
{
    auto word = [&](uint32_t off) { return *reinterpret_cast<const uint32_t *>(object + off); };
    drawfx::Call c;
    c.note = "words";
    c.words = {word(8), drawfx::Norm(word(0x10))};
    const auto *vbtable = reinterpret_cast<const int32_t *>(word(4));
    c.words.insert(c.words.end(), {uint32_t(vbtable[0]), uint32_t(vbtable[1]), word(0x14), drawfx::Norm(word(0x18)),
                                   word(0x1c)});
    difftest::NotCounted quiet;
    drawfx::gLog.push_back(std::move(c));
}

void BuildWorld(uint32_t seed, drawfx::Cells &cells) { BuildBuilderWorld(seed, cells); }

// ================================ the slots ================================
const uint32_t kIids[] = {0,          1,          cGeometryBuilder::kIidSerializable, cGeometryBuilder::kIidBehavior,
                          0xfb859324, 0xbbb79c90, cNHoodTerrainGeometryBuilder::kClassId, 0x12345678};
constexpr unsigned kIidCount = sizeof(kIids) / sizeof(kIids[0]);

// A tape the builder writes, read back by it (the type-info versions changed and the tape cut short in some seeds).
void WriteRead(uint8_t *object, std::mt19937 &rng)
{
    ClearTape();
    Persist(object)->Write(Writer());
    drawfx::Note("tape", uint32_t(gTape.size()));
    {
        difftest::NotCounted quiet;
        const uint32_t versions[] = {0, 1, 2, 3, 0xffffffffu};
        if (rng() % 3 == 0 && !gTape.empty()) gTape[0].words[1] = versions[rng() % 5];
        if (rng() % 4 == 0 && gTape.size() > 1) gTape[1].words[1] = versions[rng() % 5];
        if (rng() % 6 == 0) gTape.resize(gTape.size() > 0 ? rng() % gTape.size() : 0); // a short tape
    }
    Persist(object)->Read(Reader());
    drawfx::Note("read to", uint32_t(gReader.next));
}

void OperateSlot(uint8_t *object, bool hasTerrain, unsigned op, std::mt19937 &rng)
{
    cIGeometryBuilder *const base = Face(object);
    cIGZPersistSerializable2 *const persist = Persist(object);
    switch (op) {
    case 0: { // QueryInterface through either face, a null out in some
        const uint32_t iid = kIids[rng() % kIidCount];
        void *out = nullptr;
        void **const where = rng() % 8 ? &out : nullptr;
        const bool r = rng() % 2 ? base->QueryInterface(iid, where) : persist->QueryInterface(iid, where);
        drawfx::Note("query", {iid, uint8_t(r), drawfx::Norm(P(out))});
        if (!out || iid == 0xfb859324) break;
        drawfx::Note("query release", static_cast<cIGZUnknown *>(out)->Release());
        break;
    }
    case 1:
        drawfx::Note("addref", persist->AddRef());
        drawfx::Note("release", base->Release());
        break;
    case 2: {
        cPersistTypeInfo info = persist->GetTypeInfo();
        sgfx::NoteTypeInfo("type info", &info);
        if (info.mName) {
            // An extra reference first, so the count GetTypeInfo handed over is visible.
            drawfx::Note("type name addref", info.mName->AddRef());
            drawfx::Note("type name release", info.mName->Release());
            drawfx::Note("type name release", info.mName->Release());
        }
        break;
    }
    case 3:
        ClearTape();
        persist->Write(Writer());
        break;
    case 4: WriteRead(object, rng); break;
    case 5: sgfx::NoteText("name", base->GetName()); break;
    case 6: {
        const unsigned k = rng() % 3;
        nGZEvent::cIAbstractBehaviorType *const listener =
            k < 2 ? reinterpret_cast<nGZEvent::cIAbstractBehaviorType *>(&w.extra[k]) : nullptr;
        drawfx::Note("set listener", drawfx::Norm(P(base->SetListener(listener))));
        break;
    }
    case 7: {
        cIGZUnknown *const listener = reinterpret_cast<cIGZUnknown *>(&w.listener[rng() % 2]);
        if (rng() % 2)
            base->Connect(kEvents[rng() % 4], listener, 0x500 + rng() % 2);
        else
            base->Disconnect(kEvents[rng() % 4], listener, 0x500 + rng() % 2);
        break;
    }
    case 8:
        if (rng() % 2)
            base->NotifyListeners(kEvents[rng() % 4], rng(), nullptr);
        else
            drawfx::Note("asked", uint8_t(base->AskListeners(kEvents[rng() % 4], rng(), nullptr)));
        break;
    case 9:
        base->OnEvent(rng() % 2 ? kConnectionChanged : 0x1234, rng(), nullptr, AsPtr(rng()));
        drawfx::Note("active", {base->IsActive(), base->GetEventCount()});
        break;
    case 10: drawfx::Note("on query", uint8_t(base->OnQuery(kEvents[rng() % 4], rng(), nullptr))); break;
    case 11: {
        const nGZEvent::cEventAttribute a = base->GetEventAttribute(kEvents[rng() % 4]);
        drawfx::Note("event attribute", {a.mId, drawfx::Norm(P(a.mName)), a.mCount, a.mTypeId, a.mKind, a.mDataSize});
        break;
    }
    default: // Build into a new container (the terrain's present)
        if (!hasTerrain) break;
        {
            cIGeometryDataContainer *const box = NewBox();
            base->Build(box);
            Dump(box);
        }
        break;
    }
}

const uint32_t kLevels[] = {0, 1, 2, 3, 4, 5, 0x7fffffff, 0x80000000u, 0xffffffffu, 1234567};

void RunSlots(difftest::Context &ctx)
{
    sgfx::RegistryScope registry(kBuilderRegistry);
    MissingRecordScope missing;
    sgfx::CheckSides(ctx, "nhood terrain builder slots", 48, BuildWorld, [&](bool original, std::mt19937 &rng) {
        SideScope side(ctx, original);
        Terrain *terrain;
        {
            difftest::NotCounted quiet;
            terrain = new Terrain;
            drawfx::AddRange(terrain, sizeof(Terrain), kTerrainTag);
        }
        FillTerrain(*terrain, rng, true);
        const bool hasTerrain = rng() % 6 != 0;
        uint32_t level = kLevels[rng() % 10];
        if (hasTerrain && level > 5) level %= 6; // Build reads the per-level lists only for 0..2
        uint8_t *const object = Make(level, hasTerrain ? terrain->Face() : nullptr);
        drawfx::Note("terrain refs", terrain->Unknown().mRefs);
        NoteWords(object);
        for (int k = 0; k < 40; ++k) {
            const unsigned op = rng() % 14;
            drawfx::Note("op", op);
            char step[32];
            std::snprintf(step, sizeof(step), "step %d, op %u", k, op);
            sgfx::MarkStep(ctx, step);
            OperateSlot(object, hasTerrain, op, rng);
            if (k % 8 == 7) NoteWords(object);
        }
        NoteWords(object);
        ClearTape();
        Persist(object)->Write(Writer());
        Face(object)->SetListener(nullptr);
        drawfx::Note("last release", Face(object)->Release());
        drawfx::Note("terrain refs", terrain->Unknown().mRefs);
        {
            difftest::NotCounted quiet;
            delete terrain;
        }
        side.End();
    });
    w.manager.Drop();
}

// ================================ Build ================================
void RunBuild(difftest::Context &ctx)
{
    sgfx::RegistryScope registry(kBuilderRegistry);
    MissingRecordScope missing;
    sgfx::CheckSides(ctx, "nhood terrain builder build", 96, BuildWorld, [&](bool original, std::mt19937 &rng) {
        SideScope side(ctx, original);
        Terrain *terrain;
        {
            difftest::NotCounted quiet;
            terrain = new Terrain;
            drawfx::AddRange(terrain, sizeof(Terrain), kTerrainTag);
        }
        FillTerrain(*terrain, rng, false);
        for (uint32_t level = 0; level < 6; ++level) {
            char step[32];
            std::snprintf(step, sizeof(step), "level %u", level);
            sgfx::MarkStep(ctx, step);
            uint8_t *const object = Make(level, terrain->Face());
            for (int k = 1 + rng() % 2; k > 0; --k) {
                cIGeometryDataContainer *const box = NewBox();
                for (uint32_t g = rng() % 3; g > 0; --g) box->AddGroup(1 + rng() % 3, kNames[rng() % kNameCount], 0, -1);
                Face(object)->Build(box);
                Dump(box);
            }
            drawfx::Note("terrain refs", terrain->Unknown().mRefs);
            drawfx::Note("last release", Face(object)->Release());
            drawfx::Note("terrain refs", terrain->Unknown().mRefs);
        }
        {
            difftest::NotCounted quiet;
            delete terrain;
        }
        side.End();
    });
    w.manager.Drop();
}

} // namespace

DIFF_TEST(sg_nhood_terrain_builder_slots, 0x3baf20) { RunSlots(ctx); }
DIFF_TEST(sg_nhood_terrain_builder_build, 0x3bb0d0) { RunBuild(ctx); }

// ---- the vtable pairs (tests/vt_pairs.h) ----
extern "C" const uint8_t ts2_cNHoodTerrainGeometryBuilder_vftable;
extern "C" const uint8_t ts2_cNHoodTerrainGeometryBuilder_persist_vftable;
extern "C" const uint8_t ts2_cNHoodTerrainGeometryBuilder_builder_vftable;
#pragma comment(linker, "/alternatename:_ts2_cNHoodTerrainGeometryBuilder_vftable=??_7cNHoodTerrainGeometryBuilder@nTSSG@@6B?$cAbstractBehaviorTypeST@VcGeometryBuilderV@nGZSceneGraph@@UcGeometryBuilderBehaviorTraits@2@@nGZEvent@@@")
#pragma comment(linker, "/alternatename:_ts2_cNHoodTerrainGeometryBuilder_persist_vftable=??_7cNHoodTerrainGeometryBuilder@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cNHoodTerrainGeometryBuilder_builder_vftable=??_7cNHoodTerrainGeometryBuilder@nTSSG@@6B?$cAbstractBehaviorTypeMT@VcGeometryBuilderV@nGZSceneGraph@@UcGeometryBuilderBehaviorTraits@2@@nGZEvent@@@")
namespace {
const vtpair::Entry kNHoodTerrainBuilderPairs[] = {
    {"cNHoodTerrainGeometryBuilder", 0xdbe954,
     [] { return static_cast<const void *>(&ts2_cNHoodTerrainGeometryBuilder_vftable); }},
    {"cNHoodTerrainGeometryBuilder_persist", 0xdbe964,
     [] { return static_cast<const void *>(&ts2_cNHoodTerrainGeometryBuilder_persist_vftable); }},
    {"cNHoodTerrainGeometryBuilder_builder", 0xdbe980,
     [] { return static_cast<const void *>(&ts2_cNHoodTerrainGeometryBuilder_builder_vftable); }},
};
REGISTER_VT_PAIRS(kNHoodTerrainBuilderPairs);
} // namespace
