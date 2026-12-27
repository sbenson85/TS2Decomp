// nTSSG::cRoofManager (lane 261208x, WL-R1) against the original, through the lotfx fixture (tests/lotfx.h).
//
// RoofManager_Operations: per seed, a manager from the original factory 0x313030 and one from ours, then the same random
// operations through their vtables (both faces): Init, Shutdown, Clear, Load, SetLevels, ResetLevels, GetLevelNode,
// FindRoofId, GetNoise, AddRoof (every type), RemoveRoof, RebuildRoof, QueryInterface, DoMessage
// (the five roof messages, the weather messages, others, null, not standard) and the final Release. After each
// operation: the whole manager and the call log (world, roof layer, scene, nodes, roofs, noise, catalogue, materials,
// toolbar, weather). Allocations of the last Release are compared by size.
// RoofManager_Helpers: the helpers with no slot, called directly on the original at their RVAs and on ours.
// Stood in on both sides: every roof class constructor (each tested on its own; the stand-in records which one ran, its
// arguments and the block it was given, and makes a recording roof there), SetFlagInTree and ResetShapesInTree.
//
// Narrowing (docs/verification.md): what the game keeps true and neither side checks.
//  - Levels: the scene has a frame node for every world level before Load (0x312ae0 indexes the frame nodes by level),
//    and SetLevels runs only while frame nodes and shape ref nodes are the same count, extending downwards by no more
//    levels than there are (0x313720). The world's level range is the one given to SetLevels.
//  - Shutdown is followed by Clear (it leaves the shape ref nodes, 0x313c10).
//  - The weather, refresh and snow paths run after Load, which sets the roof layer (0x313130; 0x312ce0 reads it).
//  - The added, removed, changed and visibility messages carry their data (0x312ce0 does not check it).
//  - GetLevelNode is asked for a level the manager has.
//  - A roof's type is 1..22: for any other, AddRoof (0x3118c0) calls through a null roof (0x311d74). AddSnowRoof
//    (0x311f40) skips such a type, and is given them.
#include "lotfx.h"
#include "hook/SGRoofCode.h"

#include "free_recorder.h"
#include "misc/ClassesRound3.h"
#include "numerics/PerlinNoise.h"
#include "rz/cRZMessage2Standard.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/SquareSnowRoofTypes.h"
#include "sg/cDiagonalGableRoof.h"
#include "sg/cRoofManager.h"
#include "sg/cShapeRefNode.h"
#include "vt_pairs.h"
#include "world/WorldMessageData.h"
#include "world/cWorldRoof.h"

#include <cstdio>
#include <cstring>
#include <random>

namespace {

using lotfx::F;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::Obj;
using svcfx::P;
using Manager = nTSSG::cRoofManager;
using nTSWorld::cWorldRoof;
using nTSWorld::tRoofCorner;

// The fakes: lotfx's world helpers and lot objects are free here (no planted world).
enum : unsigned {
    kNode = lotfx::kSettings, // ..kNode + 3: the frame nodes
    kShapeRef = lotfx::kPartitions, // ..kShapeRef + 2
    kWorld = lotfx::kHolder, kWorldRoof = lotfx::kLotLink, kWeather = lotfx::kLot, kToolbar = lotfx::kCatalogEntry,
    kMaterials = lotfx::kObjectTable, kMaterial = lotfx::kLighting,
    kClone = lotfx::kFirstFree, kPattern, kBounded,
};
static_assert(unsigned(kNode) + 3 < unsigned(kShapeRef), "the nodes do not run into the shape refs");
static_assert(unsigned(kShapeRef) + 2 < unsigned(kMaterial), "the shape refs do not run into the material");
static_assert(unsigned(kBounded) < svcfx::kFakes, "fits");

constexpr uint32_t kManagerTag = 0x6d000000;
constexpr uint32_t kNoiseTag = 0x6e000000;
constexpr uint32_t kToolbarCell = 0x10cc28c;
constexpr uint32_t kMaterialManagerCell = 0x10f8fcc;
constexpr uint32_t kWorldServiceId = 0x4a037ee3;
constexpr uint32_t evText = 0x70, evWords = 0x71, evStep = 0x72, evStand = 0x73, evRoof = 0x74, evNoise = 0x75;

std::mt19937 gRng; // the fakes' answers within a side (reseeded per side)
unsigned gNodes, gShapeRefs, gRoofs;

void LogText(const char *text)
{
    Ev(evText);
    if (!text) return Ev(0xffffffff);
    const size_t n = std::strlen(text);
    Ev(uint32_t(n));
    for (size_t i = 0; i < n; i += 4) {
        uint32_t w = 0;
        std::memcpy(&w, text + i, n - i < 4 ? n - i : 4);
        Ev(w);
    }
}
template <class T> T *At(uint32_t a) { return reinterpret_cast<T *>(uintptr_t(a)); }
uint32_t Refuse(uint32_t out) { return *At<void *>(out) = nullptr, 0; }

// ---- the roofs ----

struct Roof {
    void **vt;
    int32_t refs;
    uint32_t serial;
};
uint32_t __fastcall RoofQuery(Roof *, void *, uint32_t, void **out) { return *out = nullptr, 0; }
uint32_t __fastcall RoofAddRef(Roof *self, void *) { return uint32_t(++self->refs); }
uint32_t __fastcall RoofRelease(Roof *self, void *)
{
    const int32_t left = --self->refs;
    Ev(evRoof), Ev(self->serial), Ev(2), Ev(uint32_t(left));
    if (left == 0) ::operator delete(self);
    return uint32_t(left);
}
void __fastcall RoofRebuild(Roof *self, void *) { Ev(evRoof), Ev(self->serial), Ev(19), Ev(uint32_t(self->refs)); }
void __fastcall RoofDetach(Roof *self, void *) { Ev(evRoof), Ev(self->serial), Ev(21); }
uint32_t GeometryToken(uint32_t serial) { return 0x1000 + serial % 7 * 4; }
uint32_t __fastcall RoofGeometry(Roof *self, void *) { return GeometryToken(self->serial); }
void *gRoofTable[25];

Roof *MakeFakeRoof(void *memory, uint32_t rva, uint32_t id, const void *corner0, const void *corner1, uint32_t eaves)
{
    Ev(evStand), Ev(rva), Ev(id), Ev(eaves & 0xff);
    for (const void *corner : {corner0, corner1})
        for (int i = 0; i < 3; ++i) Ev(static_cast<const uint32_t *>(corner)[i]);
    Roof *const roof = static_cast<Roof *>(memory);
    roof->vt = gRoofTable;
    roof->refs = 0;
    roof->serial = ++gRoofs;
    Ev(roof->serial);
    return roof;
}

template <uint32_t Rva>
Roof *__fastcall Plain(void *self, void *, uint32_t id, const void *c0, const void *c1, uint32_t eaves)
{
    return MakeFakeRoof(self, Rva, id, c0, c1, eaves);
}
template <uint32_t Rva>
Roof *__fastcall Typed(void *self, void *, uint32_t id, const void *c0, const void *c1, uint32_t eaves, int32_t type)
{
    Roof *const roof = MakeFakeRoof(self, Rva, id, c0, c1, eaves);
    Ev(uint32_t(type));
    return roof;
}

#define PLAIN(rva) shape::CodePatch plain_##rva{rva##u, shape::CodeOf(&Plain<rva>)};
#define MEMBER(rva, type, stand) shape::StandIn ctor_##rva{rva##u, sgcode_##type##Ctor, &stand<rva>};

struct RoofClasses {
    MEMBER(0x3d1cb0, cGlassGableRoof, Plain)

    MEMBER(0x3d0d30, cConicalRoof, Plain)
    MEMBER(0x3d1910, cDomeRoof, Plain)
    MEMBER(0x3d24e0, cOctogonalRoof, Typed)

    MEMBER(0x3d1ad0, cGableRoof, Typed)
    MEMBER(0x3d1df0, cHalfGableRoof, Typed)
    MEMBER(0x3d2820, cTallGableRoof, Plain)
    MEMBER(0x3d26a0, cPagodaGableRoof, Plain)
    MEMBER(0x3d2720, cPagodaHalfGableRoof, Plain)
    MEMBER(0x3d1fd0, cHalfHippedRoof, Plain)
    MEMBER(0x3d2190, cHippedRoof, Typed)
    MEMBER(0x3d2370, cMansardRoof, Plain)
    MEMBER(0x3d27a0, cPagodaHippedRoof, Plain)
    MEMBER(0x3d0ef0, cDiagonalGableRoof, Typed)
    MEMBER(0x3d0fe0, cDiagonalGableRoofSnow, Typed)
    MEMBER(0x3d10d0, cDiagonalHalfGableRoof, Typed)
    MEMBER(0x3d11c0, cDiagonalHalfGableRoofSnow, Typed)
    MEMBER(0x3d12b0, cDiagonalHalfHippedRoof, Plain)
    MEMBER(0x3d1390, cDiagonalHalfHippedRoofSnow, Plain)
    MEMBER(0x3d1470, cDiagonalHippedRoof, Typed)
    MEMBER(0x3d1560, cDiagonalHippedRoofSnow, Typed)
    MEMBER(0x3d1650, cDiagonalPagodaGableRoof, Plain)
    MEMBER(0x3d1690, cDiagonalPagodaHalfGableRoof, Plain)
    MEMBER(0x3d16d0, cDiagonalPagodaHippedRoof, Plain)
    MEMBER(0x3d1710, cDiagonalPagodaHippedRoofSnow, Plain)
    MEMBER(0x3d1750, cDiagonalTallGableRoof, Plain)
    MEMBER(0x3d1830, cDiagonalTallGableRoofSnow, Plain)

    MEMBER(0x3d0e10, cConicalRoofSnow, Plain)
    MEMBER(0x3d19f0, cDomeRoofSnow, Plain)
    MEMBER(0x3d1bc0, cGableRoofSnow, Typed)
    MEMBER(0x3d1ee0, cHalfGableRoofSnow, Typed)
    MEMBER(0x3d20b0, cHalfHippedRoofSnow, Plain)
    MEMBER(0x3d2280, cHippedRoofSnow, Typed)
    MEMBER(0x3d2400, cMansardRoofSnow, Plain)
    MEMBER(0x3d25c0, cOctogonalRoofSnow, Typed)
    MEMBER(0x3d2900, cTallGableRoofSnow, Plain)
    MEMBER(0x3d26e0, cPagodaGableRoofSnow, Plain)
    MEMBER(0x3d2760, cPagodaHalfGableRoofSnow, Plain)
    MEMBER(0x3d27e0, cPagodaHippedRoofSnow, Plain)
};
#undef PLAIN
#undef MEMBER

// ---- the noise ----

struct Noise final : nGZNumerics::cIPerlinNoise {
    int32_t refs = 1000;
    bool QueryInterface(uint32_t, void **out) override { return *out = nullptr, false; }
    uint32_t AddRef() override { return uint32_t(++refs); }
    uint32_t Release() override { return uint32_t(--refs); }
    void Init(uint32_t dimensions, uint32_t seed) override { Ev(evNoise), Ev(dimensions), Ev(seed); }
    bool IsValidDimension(uint32_t) override { return false; }
    float Noise1Cell(uint32_t, float) override { return 0; }
    float Noise1(float) override { return 0; }
    float Noise2Cell(uint32_t, float, int32_t, float) override { return 0; }
    float Noise2(float, float) override { return 0; }
    float Noise3Cell(uint32_t, float, int32_t, float, int32_t, float) override { return 0; }
    float Noise3(float, float, float) override { return 0; }
    float Fractal1Cell(int32_t, float, float, float, int32_t) override { return 0; }
    float Fractal1(float, float, float, int32_t) override { return 0; }
    float Fractal2Cell(int32_t, float, int32_t, float, float, float, int32_t) override { return 0; }
    float Fractal2(float, float, float, float, int32_t) override { return 0; }
    float Fractal3Cell(int32_t, float, int32_t, float, int32_t, float, float, float, int32_t) override { return 0; }
    float Fractal3(float, float, float, float, float, int32_t) override { return 0; }
    int32_t OctaveCount(float, float, float, float, float) override { return 0; }
};
Noise gNoise;

// The framework's slot 3: nodes and shape ref nodes in turn, so which one goes where shows; the noise.
uint32_t ClassObject(Obj *self, uint32_t *a)
{
    if (a[0] == 0xfc700d40) return lotfx::HandOut(a[2], F(kNode + gNodes++ % 4));
    if (a[0] == 0x65245517) return lotfx::HandOut(a[2], F(kShapeRef + gShapeRefs++ % 3));
    if (a[0] == 0x9d332114) {
        Ev(evNoise), Ev(a[1]);
        gNoise.AddRef();
        *At<nGZNumerics::cIPerlinNoise *>(a[2]) = &gNoise;
        return 1;
    }
    return lotfx::ClassObject(self, a);
}

// ---- the scene ----

uint32_t NodeQuery(Obj *, uint32_t *a)
{
    Ev(a[0]);
    if (a[0] == nGZSceneGraph::cIBoundedNode::kIid && gRng() % 3) return lotfx::HandOut(a[1], F(kBounded));
    return Refuse(a[1]);
}
uint32_t gChildren; // how many children the node being emptied has left
uint32_t HasChildren(Obj *, uint32_t *)
{
    if (!gChildren) gChildren = gRng() % 3 + 1;
    return --gChildren != 0;
}
uint32_t Children(Obj *, uint32_t *a)
{
    uint32_t *const range = At<uint32_t>(a[0]);
    range[0] = 0x2000 + gRng() % 16 * 4;
    range[1] = 0x3000;
    range[2] = 0x4000;
    return a[0];
}
uint32_t RemoveChild(Obj *, uint32_t *a) { return Ev(a[0]), 0; }
uint32_t LowByte(Obj *, uint32_t *a) { return Ev(a[0] & 0xff), 0; }
uint32_t OneText(Obj *, uint32_t *a) { return LogText(At<char>(a[0])), 1; }

// ---- the world ----

constexpr int32_t kWorldIds = 6;
alignas(4) unsigned char gRecords[kWorldIds][0x40];
std::vector<int32_t> gIds;
int32_t gMin, gMax;

void SetWorld(int32_t low, int32_t high)
{
    gMin = low;
    gMax = high;
    F(kWorld).Set(88, 0, uint32_t(low));
    F(kWorld).Set(89, 0, uint32_t(high));
    F(kWorld).Set(90, 0, uint32_t(high - low + 1));
}
void FillWorldRoofs()
{
    gIds.clear();
    for (int32_t id = 0; id < kWorldIds; ++id) {
        std::memset(gRecords[id], 0, sizeof gRecords[id]);
        auto *const record = reinterpret_cast<nTSWorld::tRoofObject *>(gRecords[id]);
        record->mRoofId = uint32_t(id);
        record->mX0 = float(gRng() % 64) / 2;
        record->mY0 = float(gRng() % 64) / 2;
        record->mLevel = gRng() % 4;
        record->mX1 = float(gRng() % 64) / 2;
        record->mY1 = float(gRng() % 64) / 2;
        record->mLevel1 = gRng() % 4;
        record->mType = int32_t(gRng() % 22) + 1;
        if (gRng() % 3) gIds.push_back(id);
    }
}
uint32_t RoofRecord(Obj *, uint32_t *a) { return P(gRecords[a[0] % kWorldIds]); }
uint32_t AllIds(Obj *, uint32_t *a)
{
    auto *const out = At<nTSWorld::RoofIds>(a[0]);
    Ev(uint32_t(out->size()));
    for (int32_t id : gIds) out->push_back(id);
    return 0;
}

// ---- the catalogue and the materials ----

uint32_t FindPattern(Obj *, uint32_t *a)
{
    Ev(a[0]), Ev(a[1] & 0xff);
    return gRng() % 4 ? P(&F(kPattern)) : 0;
}
uint32_t Texture(unsigned slot)
{
    static const char *const kNames[] = {"top", "normal", "", "under", "edges", "trim", "a_long_roof_texture_name_here"};
    Ev(evText), Ev(slot);
    return P(kNames[gRng() % 7]);
}
template <unsigned Slot> uint32_t TextureSlot(Obj *, uint32_t *) { return Texture(Slot); }
uint32_t NormalTexture(Obj *, uint32_t *) { return gRng() % 3 ? Texture(9) : 0; }
uint32_t NormalEnabled(Obj *, uint32_t *) { return Ev(evText), Ev(10), gRng() % 2; }
uint32_t FindOrLoad(Obj *, uint32_t *a)
{
    LogText(At<char>(a[0]));
    return 0x500 + gRng() % 8;
}
uint32_t MaterialInfoOf(Obj *, uint32_t *a)
{
    Ev(a[1]);
    uint32_t *const info = At<uint32_t>(a[0]);
    info[0] = 0;
    info[1] = P(&F(kMaterial));
    info[2] = info[3] = info[4] = 0;
    return a[0];
}
uint32_t Property(Obj *, uint32_t *a) { return LogText(At<char>(a[0])), LogText(At<char>(a[1])), 1; }

void BuildSide(uint32_t seed)
{
    gRng.seed(seed * 2654435761u + 17);
    gNodes = gShapeRefs = gRoofs = gChildren = 0;
    gNoise.refs = 1000;
    lotfx::Build();
    F(lotfx::kFramework).Set(3, "ddp", 0, &ClassObject);
    lotfx::ProvideService(kWorldServiceId, kWorld);
    for (unsigned k = kNode; k < kNode + 4; ++k) {
        F(k).Set(0, "dx", 0, &NodeQuery);
        F(k).Set(42, "x", 0, &Children);
        F(k).Set(45, "p", 1);
        F(k).Set(46, "x", 0, &RemoveChild);
        F(k).Set(52, 0, 0, &HasChildren);
    }
    for (unsigned k = kShapeRef; k < kShapeRef + 3; ++k) {
        F(k).Set(0, "dx", 0, &NodeQuery);
        F(k).Set(77, "x", 0, &OneText);
    }
    F(kBounded).Set(66, "x", 0, &LowByte);
    F(lotfx::kSceneManager).Set(11, "pp", 1);
    F(kWorld).Set(36, 0, &F(kWorldRoof));
    F(kWorldRoof).Set(20, 0, 1);
    F(kWorldRoof).Set(25, "d", 0, &RoofRecord);
    F(kWorldRoof).Set(28, "x", 0, &AllIds);
    F(kWorldRoof).Set(38, 0, 0x77u);
    F(lotfx::kCatalog).Set(67, "xx", 0, &FindPattern);
    F(kPattern).Set(8, 0, 0, &TextureSlot<8>);
    F(kPattern).Set(9, 0, 0, &NormalTexture);
    F(kPattern).Set(10, 0, 0, &NormalEnabled);
    F(kPattern).Set(11, 0, 0, &TextureSlot<11>);
    F(kPattern).Set(12, 0, 0, &TextureSlot<12>);
    F(kPattern).Set(13, 0, 0, &TextureSlot<13>);
    F(kMaterials).Set(19, "x", 0, &FindOrLoad);
    F(kMaterials).Set(23, "pd", 1);
    F(kMaterials).Set(33, "xx", 0, &MaterialInfoOf);
    F(kMaterial).Set(7, 0, &F(kClone));
    F(kClone).Set(13, "xx", 0, &Property);
    F(kToolbar).Set(23, 0, 2);
    F(lotfx::kApp).Set(33, 0, &F(kWeather));
    F(kWeather).Set(29, 0, 0u);
    F(kWeather).Set(31, 0, 0u);
    *GameAddress<void *>(kToolbarCell) = &F(kToolbar);
    *GameAddress<void *>(kMaterialManagerCell) = &F(kMaterials);
    svcfx::AddRange(&gNoise, sizeof gNoise, kNoiseTag);
    FillWorldRoofs();
}

void RandomWeather(std::mt19937 &rng)
{
    F(kToolbar).Set(23, 0, rng() % 4 ? 2u : rng() % 4);
    F(lotfx::kApp).Set(33, 0, rng() % 6 ? &F(kWeather) : nullptr);
    F(kWeather).Set(31, 0, rng() % 4 ? 1u : rng() % 3); // the kind
    F(kWeather).Set(29, 0, rng() % 4 ? 2u : rng() % 3); // the intensity
}

template <class R, class... A> R Slot(void *face, unsigned slot, A... a)
{
    auto fn = reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(face))[slot]);
    return fn(face, a...);
}

void DumpManager(Blob &b, const Manager *m)
{
    b.push_back(m->mRefCount);
    b.push_back(uint32_t(m->mMessageIds.size()));
    for (uint32_t id : m->mMessageIds) b.push_back(id);
    b.push_back(uint32_t(m->mRoofs.size()));
    for (const auto &entry : m->mRoofs) {
        const Roof *const roof = reinterpret_cast<const Roof *>(entry.second.Get());
        b.push_back(uint32_t(entry.first));
        b.push_back(roof->serial);
        b.push_back(uint32_t(roof->refs));
    }
    b.push_back(uint32_t(m->mShapeRefs.size()));
    for (const auto &node : m->mShapeRefs) b.push_back(svcfx::Norm(P(node.Get())));
    b.push_back(uint32_t(m->mFrameNodes.size()));
    for (const auto &node : m->mFrameNodes) b.push_back(svcfx::Norm(P(node.Get())));
    b.push_back(svcfx::Norm(P(m->mNoise.Get())));
    b.push_back(uint32_t(gNoise.refs));
    b.push_back(svcfx::Norm(P(m->mWorldRoof)));
    b.push_back(uint32_t(m->mMinLevel));
    b.push_back(m->mRoofsChanged);
}

struct Counts {
    unsigned added = 0, snow = 0, unsnowed = 0, found = 0, removed = 0, rebuilt = 0, loaded = 0, extended = 0,
             shrunk = 0, replaced = 0, patterned = 0, freed = 0;
};

unsigned SnowCount(const Manager *m)
{
    unsigned n = 0;
    for (const auto &entry : m->mRoofs) n += entry.first >= Manager::kSnowRoofIdBase;
    return n;
}

// The scene's frames for the world's levels, sometimes with more.
void SetFrames(std::mt19937 &rng)
{
    const int32_t first = int32_t(rng() % 3) - 1;
    lotfx::SetFirstFrame(first);
    const int32_t extra = rng() % 4 == 0 ? int32_t(rng() % 3) : 0;
    F(lotfx::kSceneManager).Set(20, 0, uint32_t(first + (gMax - gMin) + extra));
}

bool CanLoad(const Manager *m)
{
    const size_t levels = size_t(gMax - gMin + 1);
    return m->mFrameNodes.size() >= levels && m->mShapeRefs.size() >= levels;
}

uint32_t Send(void *face4, uint32_t type, cIGZUnknown *data)
{
    auto *message = new cRZMessage2Standard;
    message->AddRef();
    message->SetType(type);
    if (data) message->SetIGZUnknown(data);
    const bool r = Slot<bool>(face4, 3, static_cast<void *>(message));
    message->Release();
    return uint32_t(uint8_t(r));
}

void FinalRelease(Blob &b, Manager *m, bool original, Counts &counts)
{
    svcfx::gEv.reserve(svcfx::gEv.size() + 8192); // the log's own growth is not a free of the code under test
    difftest::FreeRecorder freed;
    b.push_back(Slot<uint32_t>(m, 2)); // the last count: the deleting destructor
    freed.Stop();
    const bool gone = freed.Freed(m);
    b.push_back(gone);
    if (!original && gone) ++counts.freed;
    size_t sizes[256];
    const size_t n = freed.SortedSizes(sizes, 256);
    b.push_back(uint32_t(n));
    for (size_t i = 0; i < n; ++i) b.push_back(uint32_t(sizes[i]));
    b.push_back(uint32_t(gNoise.refs));
}

Blob RunSide(difftest::Context &ctx, uint32_t seed, bool original, Counts &counts)
{
    std::mt19937 rng(seed * 7 + 3);
    BuildSide(seed);
    SetWorld(rng() % 3 ? 0 : -int32_t(rng() % 3), int32_t(rng() % 4));
    Blob b;
    Manager *m = original ? ctx.Original<Manager *(__cdecl *)()>(0x313030)() : Manager::Create();
    b.push_back(m != nullptr);
    svcfx::AddRange(m, Manager::kSize, kManagerTag);
    void *const face0 = m;
    void *const face4 = reinterpret_cast<uint8_t *>(m) + 4;
    b.push_back(Slot<uint32_t>(face0, 1));
    const bool extra = seed % 2 != 0;
    if (extra) b.push_back(Slot<uint32_t>(face4, 1));
    DumpManager(b, m);
    if (rng() % 8) b.push_back(uint8_t(Slot<bool>(face0, 3))); // Init

    auto load = [&] {
        if (!CanLoad(m)) {
            SetFrames(rng);
            Slot<void>(face0, 8, int32_t(rng() % 64), int32_t(rng() % 64));
        }
        lotfx::SetScene(rng() % 5 != 0);
        Slot<void>(face0, 6);
        lotfx::SetScene(true);
        if (!original) ++counts.loaded;
    };
    if (rng() % 4) load();

    for (unsigned step = 0, steps = 8 + rng() % 30; step < steps; ++step) {
        Ev(evStep), Ev(step);
        uint32_t r = 0;
        switch (rng() % 24) {
        case 0: r = uint8_t(Slot<bool>(face0, 3)); break; // Init
        case 1:                                           // Shutdown, then Clear
            if (rng() % 2) break;
            r = uint8_t(Slot<bool>(face0, 4));
            DumpManager(b, m);
            Slot<void>(face0, 5);
            break;
        case 2: // Clear
            if (rng() % 2) break;
            lotfx::SetFirstFrame(int32_t(rng() % 3) - 1);
            Slot<void>(face0, 5);
            break;
        case 3: load(); break;
        case 4: // ResetLevels
            if (rng() % 2) break;
            SetWorld(rng() % 3 ? 0 : -int32_t(rng() % 3), int32_t(rng() % 4));
            SetFrames(rng);
            Slot<void>(face0, 8, int32_t(rng() % 64), int32_t(rng() % 64));
            break;
        case 5:
        case 6: { // SetLevels
            const int32_t count = int32_t(m->mShapeRefs.size());
            if (m->mFrameNodes.size() != m->mShapeRefs.size()) break;
            const int32_t oldMin = m->mMinLevel;
            int32_t low = oldMin + int32_t(rng() % 5) - 2;
            if (rng() % 6 == 0) low = oldMin + (rng() % 2 ? 9 : -9); // may leave no overlap
            int32_t high = low + int32_t(rng() % 4);
            if (count && rng() % 6 == 0) low = oldMin, high = oldMin + count - 1; // unchanged
            const bool overlaps = count && oldMin <= high && low <= oldMin + count - 1;
            if (overlaps && oldMin - low > count) break;
            SetWorld(low, high);
            if (!original) {
                if (!overlaps) ++counts.replaced;
                else if (low < oldMin || high > oldMin + count - 1) ++counts.extended;
                else if (low != oldMin || high != oldMin + count - 1) ++counts.shrunk;
            }
            Slot<void>(face0, 7, low, high);
            break;
        }
        case 7: // GetLevelNode, GetNoise
            if (!m->mShapeRefs.empty())
                r = svcfx::Norm(P(Slot<void *>(face0, 9, m->mMinLevel + int32_t(rng() % m->mShapeRefs.size()))));
            b.push_back(svcfx::Norm(P(Slot<void *>(face0, 11))));
            break;
        case 8: // FindRoofId
            r = Slot<uint32_t>(face0, 10, GeometryToken(rng() % 9));
            if (!original && r != 0xffffffff) ++counts.found;
            break;
        case 9:
        case 10:
        case 11: { // AddRoof
            const tRoofCorner c0{float(rng() % 50), float(rng() % 50), rng() % 4};
            const tRoofCorner c1{float(rng() % 50), float(rng() % 50), rng() % 4};
            const size_t before = m->mRoofs.size();
            Slot<void>(face0, 13, uint32_t(rng() % kWorldIds), &c0, &c1, int32_t(rng() % 22) + 1);
            if (!original && m->mRoofs.size() > before) ++counts.added;
            break;
        }
        case 12: // RemoveRoof
            r = uint8_t(Slot<bool>(face0, 14,
                                   int32_t(rng() % kWorldIds) + (rng() % 3 ? 0 : Manager::kSnowRoofIdBase)));
            if (!original && r) ++counts.removed;
            break;
        case 13: // RebuildRoof
            r = uint8_t(Slot<bool>(face0, 15, int32_t(rng() % kWorldIds)));
            if (!original && r) ++counts.rebuilt;
            break;
        case 14: { // QueryInterface on either face
            static constexpr uint32_t kIids[] = {1, nTSSG::cIRoofManager::kIid, 0x452294aa, 0};
            void *out = reinterpret_cast<void *>(uintptr_t(0x5a5a5a5a));
            void *const face = rng() % 2 ? face4 : face0;
            const uint32_t iid = kIids[rng() % 4];
            const bool noOut = rng() % 8 == 0;
            r = uint8_t(Slot<bool>(face, 0, iid, noOut ? nullptr : &out));
            b.push_back(r ? svcfx::Norm(P(out)) : P(out));
            if (r) b.push_back(Slot<uint32_t>(out, 2));
            break;
        }
        case 15: // DoMessage: null, not standard
            r = uint8_t(Slot<bool>(face4, 3, static_cast<void *>(nullptr)));
            b.push_back(uint8_t(Slot<bool>(face4, 3, static_cast<void *>(&F(kShapeRef)))));
            break;
        case 16:
        case 17: { // the weather messages (and one that is none)
            static constexpr uint32_t kTypes[] = {Manager::kWeatherMessageA, Manager::kWeatherMessageB,
                                                  Manager::kWeatherMessageC, Manager::kWeatherMessageD, 0x1234};
            if (!m->mWorldRoof) break;
            RandomWeather(rng);
            const unsigned before = SnowCount(m);
            r = Send(face4, kTypes[rng() % 5], nullptr);
            if (!original) {
                if (SnowCount(m) > before) ++counts.snow;
                if (SnowCount(m) < before) ++counts.unsnowed;
            }
            break;
        }
        case 18: { // added
            auto *spec = new nTSWorld::cRoofAddSpec(
                int32_t(rng() % kWorldIds), float(rng() % 50), float(rng() % 50), int32_t(rng() % 4),
                float(rng() % 50), float(rng() % 50), int32_t(rng() % 4), int32_t(rng() % 22) + 1);
            spec->AddRef();
            r = Send(face4, cWorldRoof::kAddedMessage, spec);
            b.push_back(spec->Release());
            break;
        }
        case 19: { // removed
            auto *spec = new nTSWorld::cRoofAddSpec(int32_t(rng() % kWorldIds), 0, 0, 0, 0, 0, 0, 1);
            spec->AddRef();
            r = Send(face4, cWorldRoof::kRemovedMessage, spec);
            b.push_back(spec->Release());
            break;
        }
        case 20: { // changed
            auto *spec = new nTSWorld::cRoofRemoveSpec(int32_t(rng() % kWorldIds));
            spec->AddRef();
            r = Send(face4, cWorldRoof::kChangedMessage, spec);
            b.push_back(spec->Release());
            break;
        }
        case 21: { // visibility
            auto *change = new nTSWorld::cRoofVisibilityChange(rng() % 2 != 0);
            change->AddRef();
            r = Send(face4, cWorldRoof::kVisibilityMessage, change);
            b.push_back(change->Release());
            break;
        }
        case 22: // refresh
            if (!m->mWorldRoof) break;
            FillWorldRoofs();
            r = Send(face4, cWorldRoof::kRefreshMessage, nullptr);
            break;
        default: // the roof layer hidden or shown, for the next level made
            F(kWorldRoof).Set(20, 0, uint32_t(rng() % 2));
            break;
        }
        b.push_back(r);
        DumpManager(b, m);
    }
    if (extra) b.push_back(Slot<uint32_t>(face4, 2));
    FinalRelease(b, m, original, counts);
    svcfx::CaptureFakes(b);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    return b;
}

// The helpers, each called on the original at its RVA or on ours, over a loaded manager with some roofs.
Blob RunHelpers(difftest::Context &ctx, uint32_t seed, bool original, Counts &counts)
{
    std::mt19937 rng(seed * 13 + 5);
    BuildSide(seed);
    SetWorld(rng() % 3 ? 0 : -int32_t(rng() % 3), int32_t(rng() % 4));
    Blob b;
    Manager *m = original ? ctx.Original<Manager *(__cdecl *)()>(0x313030)() : Manager::Create();
    svcfx::AddRange(m, Manager::kSize, kManagerTag);
    Slot<uint32_t>(m, 1);
    Slot<bool>(m, 3);
    lotfx::SetFirstFrame(gMin);
    F(lotfx::kSceneManager).Set(20, 0, uint32_t(gMax));
    Slot<void>(m, 8, 0, 0);
    Slot<void>(m, 6);
    DumpManager(b, m);

    using Self = Manager *;
    for (unsigned step = 0, steps = 6 + rng() % 24; step < steps; ++step) {
        Ev(evStep), Ev(step);
        uint32_t r = 0;
        const int32_t id = int32_t(rng() % kWorldIds);
        const tRoofCorner c0{float(rng() % 50), float(rng() % 50), rng() % 4};
        const tRoofCorner c1{float(rng() % 50), float(rng() % 50), rng() % 4};
        const int32_t type = int32_t(rng() % 25) - 1;
        const bool visible = rng() % 2 != 0;
        F(kWorldRoof).Set(20, 0, uint32_t(visible));
        switch (rng() % 11) {
        case 0: { // AddSnowRoof
            const size_t before = m->mRoofs.size();
            if (original) {
                ctx.Original<void(__thiscall *)(Self, uint32_t, const tRoofCorner *, const tRoofCorner *, int32_t)>(
                    0x311f40)(m, uint32_t(id), &c0, &c1, type);
            } else {
                m->AddSnowRoof(uint32_t(id), &c0, &c1, type);
                if (m->mRoofs.size() > before) ++counts.snow;
            }
            break;
        }
        case 1: // AddWorldRoof
            if (original) ctx.Original<void(__thiscall *)(Self, int32_t)>(0x311f10)(m, id);
            else m->AddWorldRoof(id);
            break;
        case 2: // AddWorldSnowRoof
            if (original) ctx.Original<void(__thiscall *)(Self, int32_t)>(0x312560)(m, id);
            else m->AddWorldSnowRoof(id);
            break;
        case 3: // BuildSnowRoofs
            if (original) ctx.Original<void(__thiscall *)(Self)>(0x312590)(m);
            else m->BuildSnowRoofs();
            break;
        case 4: // HasSnowRoofs, RemoveSnowRoofs
            r = original ? uint8_t(ctx.Original<bool(__thiscall *)(Self)>(0x3130a0)(m)) : uint8_t(m->HasSnowRoofs());
            if (rng() % 2) break;
            if (original) ctx.Original<void(__thiscall *)(Self)>(0x313510)(m);
            else {
                if (SnowCount(m)) ++counts.unsnowed;
                m->RemoveSnowRoofs();
            }
            break;
        case 5: // ClearRoofs
            if (rng() % 2) break;
            if (original) ctx.Original<void(__thiscall *)(Self)>(0x313320)(m);
            else m->ClearRoofs();
            break;
        case 6: // EmptyLevelNodes, RemakeFrameNodes
            if (rng() % 2) {
                if (original) ctx.Original<void(__thiscall *)(Self)>(0x312690)(m);
                else m->EmptyLevelNodes();
            } else {
                lotfx::SetFirstFrame(gMin);
                F(lotfx::kSceneManager).Set(20, 0, uint32_t(gMax - int32_t(rng() % 2)));
                if (original) ctx.Original<void(__thiscall *)(Self)>(0x3128c0)(m);
                else m->RemakeFrameNodes();
            }
            break;
        case 7: { // PopLevel, CreateLevel
            const bool back = rng() % 2 != 0;
            if (m->mFrameNodes.size() != m->mShapeRefs.size()) break;
            const int32_t count = int32_t(m->mShapeRefs.size());
            if (rng() % 2) {
                if (!count) break;
                if (original) ctx.Original<void(__thiscall *)(Self, bool)>(0x313350)(m, back);
                else {
                    m->PopLevel(back);
                    ++counts.shrunk;
                }
            } else {
                // The new level's place among the world's is within the frame nodes.
                const int32_t at = int32_t(rng() % (count + 1));
                m->mShapeRefs.emplace_back();
                if (original) ctx.Original<void(__thiscall *)(Self, bool, int32_t)>(0x312710)(m, back, gMin + at);
                else {
                    m->CreateLevel(back, gMin + at);
                    ++counts.extended;
                }
            }
            break;
        }
        case 8: { // AddLevelShape
            const size_t n = (std::min)(m->mFrameNodes.size(), m->mShapeRefs.size());
            if (!n) break;
            const int32_t level = gMin + int32_t(rng() % n);
            // Without a scene manager: the cached cell emptied too, so the scene graph system is asked again.
            const bool scene = rng() % 3 != 0;
            void **const cell = GameAddress<void *>(lotfx::kSceneManagerCell);
            void *const cached = *cell;
            lotfx::SetScene(scene);
            if (!scene) {
                *cell = nullptr;
                lotfx::ProvideService(0x9a353ce8, lotfx::kStateService);
            }
            if (original) ctx.Original<void(__thiscall *)(Self, int32_t)>(0x312ae0)(m, level);
            else m->AddLevelShape(level);
            lotfx::SetScene(true);
            *cell = cached;
            break;
        }
        case 9: { // ApplyRoofPattern
            const uint32_t key = rng();
            r = original ? uint8_t(ctx.Original<bool(__thiscall *)(Self, uint32_t)>(0x313b10)(m, key))
                         : uint8_t(m->ApplyRoofPattern(key));
            if (!original && r) ++counts.patterned;
            break;
        }
        default: { // UpdateSnow
            RandomWeather(rng);
            if (original) ctx.Original<void(__thiscall *)(Self)>(0x313e00)(m);
            else m->UpdateSnow();
            break;
        }
        }
        b.push_back(r);
        DumpManager(b, m);
    }
    FinalRelease(b, m, original, counts);
    svcfx::CaptureFakes(b);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    return b;
}

struct World {
    lotfx::Scope scope;
    svcfx::Globals cells;
    RoofClasses classes;
    shape::StandIn reset{0xae7e60u, &nGZSceneGraph::ResetShapesInTree, &StandResetShapes};
    shape::StandIn flag{0xaeac50u, &nGZSceneGraph::SetFlagInTree, &StandSetFlag};

    static void StandResetShapes(nGZSceneGraph::cICompositionTreeNode *node)
    {
        Ev(evStand), Ev(0x7e60), Ev(svcfx::Norm(P(node)));
    }
    static void StandSetFlag(nGZSceneGraph::cICompositionTreeNode *node, uint32_t bit, uint32_t value)
    {
        Ev(evStand), Ev(0xac50), Ev(svcfx::Norm(P(node))), Ev(bit), Ev(value & 0xff);
    }
    World()
    {
        cells.SetWord(kToolbarCell, 0);
        cells.SetWord(kMaterialManagerCell, 0);
        for (void *&entry : gRoofTable) entry = nullptr;
        gRoofTable[0] = reinterpret_cast<void *>(&RoofQuery);
        gRoofTable[1] = reinterpret_cast<void *>(&RoofAddRef);
        gRoofTable[2] = reinterpret_cast<void *>(&RoofRelease);
        gRoofTable[19] = reinterpret_cast<void *>(&RoofRebuild);
        gRoofTable[21] = reinterpret_cast<void *>(&RoofDetach);
        gRoofTable[22] = reinterpret_cast<void *>(&RoofGeometry);
    }
};

const void *VtableAt(size_t offset)
{
    alignas(Manager) static unsigned char memory[Manager::kSize];
    static Manager *const probe = ::new (memory) Manager; // never destroyed: only its vtable words are read
    return *reinterpret_cast<const void **>(reinterpret_cast<unsigned char *>(probe) + offset);
}
const void *Vtable0() { return VtableAt(0); }
const void *Vtable4() { return VtableAt(4); }
const vtpair::Entry kPairs[] = {
    {"nTSSG::cRoofManager", 0xdb7cb8, &Vtable0},
    {"nTSSG::cRoofManager +4", 0xdb7cfc, &Vtable4},
};
REGISTER_VT_PAIRS(kPairs);

} // namespace

DIFF_TEST(RoofManager_Operations, 0x313030)
{
    // Also reached: the constructor 0x3115a0, destructors 0x3117f0 / 0x3118a0, QueryInterface 0x3132c0, Init 0x3130d0,
    // Shutdown 0x313c10, Clear 0x313c40, Load 0x313130, SetLevels 0x313720, ResetLevels 0x3139e0, GetLevelNode 0x313be0,
    // FindRoofId 0x313640, AddRoof 0x3118c0, RemoveRoof 0x313490, RebuildRoof 0x313d30, DoMessage 0x312ce0 and the
    // helpers below them.
    World world;
    // The hooked constructor entry (0x3115a0) builds our manager in the caller's memory; the class id (0x313090).
    {
        alignas(Manager) static unsigned char memory[Manager::kSize];
        lotfx::Build();
        Manager *const made = nTSSG::cRoofManagerAdapters::Construct(memory, nullptr);
        if (static_cast<void *>(made) != memory || made->mRefCount != 0 || made->mRoofsChanged ||
            !made->mRoofs.empty() || made->mWorldRoof || made->mMessageIds.size() != 9)
            ctx.Fail("construct: the manager is not built in place");
        made->~cRoofManager();
        if (ctx.Original<uint32_t(__cdecl *)()>(0x313090)() != Manager::ClassId()) ctx.Fail("class id");
    }
    Counts counts;
    constexpr uint32_t kSeeds = 2000;
    for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
        char mark[64];
        std::snprintf(mark, sizeof mark, "seed %u original", seed);
        ctx.Mark(mark);
        const Blob a = RunSide(ctx, seed, true, counts);
        std::snprintf(mark, sizeof mark, "seed %u ours", seed);
        ctx.Mark(mark);
        const Blob c = RunSide(ctx, seed, false, counts);
        if (!svcfx::Same(ctx, a, c, "manager", seed)) return;
    }
    std::printf("  added %u snow %u unsnowed %u found %u removed %u rebuilt %u loaded %u levels %u/%u/%u freed %u\n",
                counts.added, counts.snow, counts.unsnowed, counts.found, counts.removed, counts.rebuilt, counts.loaded,
                counts.extended, counts.shrunk, counts.replaced, counts.freed);
    if (!counts.added || !counts.snow || !counts.unsnowed || !counts.found || !counts.removed || !counts.rebuilt ||
        !counts.loaded || !counts.extended || !counts.shrunk || !counts.replaced || counts.freed != kSeeds)
        ctx.Fail("coverage");
}

DIFF_TEST(RoofManager_Helpers, 0x311f40)
{
    // Also: 0x311f10, 0x312560, 0x312590, 0x3130a0, 0x313510, 0x313320, 0x312690, 0x3128c0, 0x313350, 0x312710,
    // 0x312ae0, 0x313b10, 0x313e00. Through those: DetachRoof 0x313500, SetTreeFlag10 0x313690, SetRoofMaterial 0x313a80 and
    // RebuildRoofObject 0x313de0.
    World world;
    Counts counts;
    constexpr uint32_t kSeeds = 2000;
    for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
        char mark[64];
        std::snprintf(mark, sizeof mark, "seed %u original", seed);
        ctx.Mark(mark);
        const Blob a = RunHelpers(ctx, seed, true, counts);
        std::snprintf(mark, sizeof mark, "seed %u ours", seed);
        ctx.Mark(mark);
        const Blob c = RunHelpers(ctx, seed, false, counts);
        if (!svcfx::Same(ctx, a, c, "helpers", seed)) return;
    }
    if (!counts.snow || !counts.unsnowed || !counts.extended || !counts.shrunk || !counts.patterned)
        ctx.Fail("coverage");
}
