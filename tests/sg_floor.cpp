// nTSSG::cFloor (lane 261208w, WL-FL2a) against the original, over recording fakes.
//
// RVAs: ctor 0x291380, dtor 0x291540, deleting dtor 0x291960, factory 0x2919f0, class id 0x291a50, QueryInterface
// 0x292850, Init 0x291a60, Shutdown 0x293e30, SetTileSide 0x293c70, SetTile 0x293650, SetFloor 0x293e10, SetCeiling
// 0x293df0, RemoveTile 0x2928b0, SetCornerHeight 0x292aa0, SetThickness 0x292be0, ShowCeiling 0x292b80,
// ShowWaterCanvas 0x292e10, SetWaterCanvasMaterial 0x2929f0, SetWaterCanvasScale 0x292db0, SetWaterCanvasOffset
// 0x292ca0, Update 0x292610, ShowReflection 0x292dc0, MarkTilesChanged 0x2922f0, ApplyTileGroups 0x292e60, surface
// material 0x2923b0, pattern material 0x2925e0, group order 0x291810.
//
// Floor_Lifetime: the factory, class id, constructor, both destructor forms, QueryInterface (null out too), AddRef /
//   Release and every getter through each side's own vtable.
// Floor_Ops: per seed, a floor from each side's factory, calls before Init, Init at a level of -1..2, then random calls
//   of slots 5..19 (Update runs ApplyTileGroups) with op 20, a direct ApplyTileGroups call, now and then before the
//   last Update; then Shutdown and the last Release. After each call the members, both group sets, every fake's count
//   and the call log must match. The final releases also compare the number and sizes of the frees.
// Floor_SurfaceMaterial, Floor_PatternMaterial, Floor_GroupLess: the free functions and the group order on their own.
//
// The scene graph, world database, light maps, catalogue, material manager and overlay objects are fakes. SetFlagInTree
// 0xaeac50, IndexOfNamedPair 0xaea840, the overlay node's constructor 0x3ae470, the overlay geometry's SetHelper
// 0x3afe20 and BuildMasks 0x3b1a40 are stood in on both sides, and the reflection camera's attach / detach 0x3adb80 /
// 0x3ade70 (ours: sg/FloorReflection.cpp, tested in their own file) are recorders.
//
// Narrowings (the test asks less than the original allows):
// - Init is handed every object it asks for, except the overlay manager (the one failure it checks).
// - In Floor_Ops the catalogue always has the pattern: with it missing, slots 5, 7 and 8 hand SetTile a null
//   material, which the original measures (a null read at 0x293b36). Floor_PatternMaterial covers the miss.
// - A bool handed to a geometry node (Initialize, SetThickness) is compared in its low byte, all its callee reads.
// - Slots 10, 11 and 17 (with work pending) are only called after Init and before Shutdown: they use the geometry
//   nodes and shape nodes unchecked (0x292ada, 0x292c31, 0x2927da).
// - ShowWaterCanvas (slot 13) is only called after Init: it uses the canvas node unchecked (0x292e16).
// - A tile's quadrant mask is one of 1, 2, 4, 8, and its padding bytes are zero.
// - The constructor leaves mWidth and mHeight unset: Floor_Lifetime builds over a filled buffer and compares them
//   right after construction, as the fill.
// - mUnidentified84, which no cFloor function writes, is set by the test to reach ShowReflection's two calls.
// - The overlay geometry made by Init is only checked for its level and helper, and is never destroyed (the fake
//   overlay node does not own it).
#include "sg/FloorReflection.h"
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "lotfx.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "gz/cGZEventReflector.h"
#include "sg/SGLightingReceivers.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cFloor.h"
#include "sg/cFloorGeometryNode.h"
#include "sg/cFloorThicknessGeometryNode.h"
#include "sg/cLightMapManager.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cOverlayNode.h"
#include "sg/cSceneManager.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cTerrainOverlayGeometry.h"
#include "ts/cITSCatalogProduct.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSOverlayManager.h"
#include "world/cPartitionManager.h"
#include "world/cWorldCurvedPool.h"
#include "world/cWorldDB.h"

#include <cstdint>
#include <cstring>
#include <iterator>
#include <new>
#include <random>
#include <vector>

extern "C" const uint8_t ts2_cFloor_vftable;
#pragma comment(linker, "/alternatename:_ts2_cFloor_vftable=??_7cFloor@nTSSG@@6B@")

namespace nTSSG {
// The test's view of the private members (the same layout on both sides).
struct cFloorPeek {
    static void DropCeiling(cFloor *f) { f->mCeilingGeometry = nullptr; }
    static void Dump(svcfx::Blob &b, cFloor *f, bool sized);
    static void Reflect(cFloor *f, uint32_t value) { f->mUnidentified84 = value; }
};
} // namespace nTSSG

namespace {

using namespace nGZSceneGraph;
using nTSSG::cFloor;
using nTSSG::cIFloor;
using nTSSG::FloorTileGroup;
using nTSWorld::WorldTile;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::Obj;
using svcfx::P;

const vtpair::Entry kPairs[] = {{"cFloor", 0xdb2ab0, [] { return static_cast<const void *>(&ts2_cFloor_vftable); }}};
REGISTER_VT_PAIRS(kPairs);

enum : unsigned {
    kRoot, kFloorNode, kThickNode, kWaterNode, kCeilNode, kCanvasMade, kFloorShape, kThickShape, kCeilShape,
    kFloorGeom, kThickGeom, kCeilGeom, kFloorFace, kCeilFace, kThickFace, kLightMaps, kCamera, kOverlayMgr,
    kOverlayNode, kGraphNode, kParent, kMaterials, kDefinition, kClone, kPattern, kCanvas, kDb, kPartitions, kCurved,
    kStateSvc, kLevelScene, kTerrainData, kFakeCount,
};
Obj gF[kFakeCount];
Obj &X(unsigned i) { return gF[i]; }
constexpr uint32_t kFakeTag = 0x4f000000, kFloorTag = 0x4e000000, kTileTag = 0x4d000000;
enum : uint32_t { evText = 0x70, evTile = 0x71, evStand = 0x72, evStep = 0x73 };

// What the fakes answer, redrawn before each call from the side's generator state.
struct Plan {
    uint32_t seed;
    bool parent, overlayAvailable, floorAbove, pool, loaded, hasPattern, queryOk;
    uint32_t deck, room, attributeCount, partCount, light, found, nameChoice, indexOfPair;
} gPlan;

const char *const kNames[] = {"Floor_Wood", "floor_wood", "Empty", "tileshaderempty", "Underlay", "Default", "Marble"};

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
template <class T> const T *As(uint32_t a) { return reinterpret_cast<const T *>(uintptr_t(a)); }
template <class T> T *Out(uint32_t a) { return reinterpret_cast<T *>(uintptr_t(a)); }

template <class M> unsigned SlotNo(M member)
{
    uint32_t offset = 0;
    if (!shape::VcallThunkOffset(shape::MemberCodeWord(member), &offset)) std::abort();
    return offset / 4;
}

// ---- handlers ----

uint32_t Flag(Obj *, uint32_t *a) { return Ev(a[0] & 0xff), 0; } // a bool argument
uint32_t Text0(Obj *self, uint32_t *a) { return LogText(As<char>(a[0])), self->value[7]; }
uint32_t Text1(Obj *, uint32_t *a) { return LogText(As<char>(a[1])), 0; }
uint32_t Text01(Obj *, uint32_t *a) { return LogText(As<char>(a[0])), LogText(As<char>(a[1])), 0; }
// QueryInterface of a geometry node: value[0] the face's index, handed out when the plan allows.
uint32_t Face(Obj *self, uint32_t *a)
{
    Ev(a[0]);
    if (!gPlan.queryOk) return 0;
    Obj &face = X(self->value[0]);
    ++face.refs;
    *Out<void *>(a[1]) = &face;
    return 1;
}
void LogWords(const void *p, size_t words)
{
    uint32_t w[8];
    std::memcpy(w, p, words * 4);
    for (size_t i = 0; i < words; ++i) Ev(w[i]);
}
uint32_t Mask0(Obj *, uint32_t *a) { return LogWords(As<void>(a[0]), 4), 0; }
uint32_t MaskText(Obj *, uint32_t *a) { return LogWords(As<void>(a[0]), 4), LogText(As<char>(a[1])), 0; }
uint32_t Corner(Obj *, uint32_t *a) { return LogWords(As<void>(a[0]), 3), 0; }
uint32_t Tiles(Obj *, uint32_t *a)
{
    const auto *tiles = As<std::vector<nTSSG::FloorTileMask>>(a[0]);
    Ev(tiles ? uint32_t(tiles->size()) + 1 : 0);
    return 0;
}
uint32_t Use(Obj *, uint32_t *a)
{
    const auto *use = As<nTSSG::FloorUse>(a[0]);
    LogWords(use, 3);
    Ev(use->flags);
    return gPlan.light + uint32_t(use->key.level);
}
uint32_t Parent(Obj *, uint32_t *) { return gPlan.parent ? P(&X(kParent)) : 0; }
cIShape *gCanvasList[1];
uint32_t Shapes(Obj *, uint32_t *a)
{
    gCanvasList[0] = reinterpret_cast<cIShape *>(&X(kCanvas));
    auto *range = Out<cShapeRange>(a[0]);
    *range = {gCanvasList, gCanvasList, gCanvasList + 1};
    return a[0];
}
uint32_t EventAttribute(Obj *, uint32_t *a)
{
    Ev(a[1]);
    auto *out = Out<nGZEvent::cEventAttribute>(a[0]);
    *out = {a[1], "", gPlan.attributeCount, 0, 0, 4};
    return a[0];
}
uint32_t SetAttribute(Obj *, uint32_t *a)
{
    const auto *event = As<uint32_t>(a[2]);
    Ev(event[1]);
    if (a[0] == 0x09f5fdb6) Ev(event[2]);
    return 0;
}
uint32_t RenderInfo(Obj *, uint32_t *a)
{
    Out<cShapeLodInfo>(a[0])->mPartCount = gPlan.partCount;
    return a[0];
}
uint32_t Info(Obj *, uint32_t *a)
{
    Ev(a[1]);
    *Out<MaterialInfo>(a[0]) = {kNames[(a[1] + gPlan.nameChoice) % std::size(kNames)], &X(kDefinition), nullptr, 1, 0};
    return a[0];
}
uint32_t Material(Obj *, uint32_t *a) { return LogText(As<char>(a[0])), gPlan.found; }
uint32_t Loaded(Obj *, uint32_t *a) { return LogText(As<char>(a[0])), uint32_t(gPlan.loaded); }
uint32_t Pattern(Obj *, uint32_t *a)
{
    LogText(As<char>(a[1]));
    return gPlan.hasPattern ? P(&X(kPattern)) : 0;
}
uint32_t NameOf(uint32_t out, uint32_t choice)
{
    *Out<const char *>(out) = kNames[choice % std::size(kNames)];
    return out;
}
uint32_t EmptyName(Obj *, uint32_t *a) { return NameOf(a[0], 2); }
uint32_t DefaultName(Obj *, uint32_t *a) { return NameOf(a[0], 5); }
uint32_t UnderlayName(Obj *, uint32_t *a) { return NameOf(a[0], 4); }
void LogTile(uint32_t p)
{
    Ev(evTile);
    LogWords(As<void>(p), 4);
}
uint32_t FloorName(Obj *, uint32_t *a) { return LogTile(a[1]), NameOf(a[0], gPlan.nameChoice); }
uint32_t CeilingName(Obj *, uint32_t *a) { return LogTile(a[1]), NameOf(a[0], gPlan.nameChoice + 3); }
uint32_t Rotation(Obj *, uint32_t *a) { return LogTile(a[0]), gPlan.nameChoice * 0x10001; }
uint32_t Deck(Obj *, uint32_t *a) { return LogTile(a[0]), gPlan.deck; }
uint32_t Above(Obj *, uint32_t *a) { return LogTile(a[0]), Ev(a[1] & 0xff), Ev(a[2] & 0xff), uint32_t(gPlan.floorAbove); }
uint32_t Room(Obj *, uint32_t *a)
{
    LogWords(As<void>(a[0]), 3);
    Ev(a[2] & 0xff);
    return gPlan.room + uint32_t(As<float>(a[0])[2] != 0.0f);
}
uint32_t FindPool(Obj *, uint32_t *a) { return Ev(a[0]), Ev(a[1]), uint32_t(gPlan.pool); }
float __fastcall TileSize(Obj *, void *) { return 1.5f; }

// GetClassObject: each class's objects in the order Init asks for them.
unsigned gShapeNodes, gShapes, gFloorGeometries;
uint32_t ClassObject(Obj *, uint32_t *a)
{
    unsigned which;
    switch (a[0]) {
    case 0xfc700d40: which = kRoot; break;
    case 0x65245517: which = kFloorNode + gShapeNodes++; break;
    case 0xfc6eb1f7: which = kCanvasMade + gShapes++; break;
    case 0x8bcf8334: which = gFloorGeometries++ ? kCeilGeom : kFloorGeom; break;
    case 0x6c4c96b3: which = kThickGeom; break;
    case 0x0c152b8e: which = kCamera; break;
    case 0xac22fa8d:
        if (!gPlan.overlayAvailable) return 0;
        which = kOverlayMgr;
        break;
    default: std::abort();
    }
    ++X(which).refs;
    *Out<void *>(a[2]) = &X(which);
    return 1;
}

// ---- stand-ins ----

void __cdecl StandFlag(cICompositionTreeNode *node, uint32_t bit, uint32_t value)
{
    Ev(evStand), Ev(0xaeac50), Ev(svcfx::Norm(P(node))), Ev(bit), Ev(value & 0xff);
}
int32_t __cdecl StandIndexOfNamedPair(cIGZUnknown *owner, uint32_t key, const char *first, const char *second)
{
    Ev(evStand), Ev(0xaea840), Ev(svcfx::Norm(P(owner))), Ev(key), LogText(first), LogText(second);
    return int32_t(gPlan.indexOfPair + (key & 1));
}
constexpr size_t kNodeFace = 0x7c; // cOverlayNode's cIOverlayNode face
nTSSG::cOverlayNode *__fastcall StandNode(void *memory, void *)
{
    Ev(evStand), Ev(0x3ae470);
    ::operator delete(memory);
    return reinterpret_cast<nTSSG::cOverlayNode *>(reinterpret_cast<uint8_t *>(&X(kOverlayNode)) - kNodeFace);
}
nTSSG::cTerrainOverlayGeometry *gGeometry;
void __fastcall StandHelper(nTSSG::cTerrainOverlayGeometry *self, void *, void *helper)
{
    gGeometry = self;
    Ev(evStand), Ev(0x3afe20), Ev(uint32_t(self->mLevel)), Ev(svcfx::Norm(P(helper)));
}
void __fastcall StandMasks(nTSSG::cTerrainOverlayGeometry *self, void *)
{
    Ev(evStand), Ev(0x3b1a40), Ev(uint32_t(self == gGeometry));
}
uint32_t Geometry(Obj *, uint32_t *a) { return Ev(uint32_t(Out<void>(a[0]) != nullptr)), 0; }
void __cdecl StandAttach(cIFloor *floor) { Ev(evStand), Ev(0x3adb80), Ev(svcfx::Norm(P(floor))); }
void __cdecl StandDetach(cIFloor *floor) { Ev(evStand), Ev(0x3ade70), Ev(svcfx::Norm(P(floor))); }

// ---- the wiring ----

void Wire()
{
    using Node = cICompositionTreeNode;
    using Ref = cIShapeRefNode;
    using Shape = cIShape;
    for (unsigned i = 0; i < kFakeCount; ++i) {
        X(i).Reset(0x300 + i);
        svcfx::AddRange(&X(i), sizeof(Obj), kFakeTag | i << 16);
    }
    gShapeNodes = gShapes = gFloorGeometries = 0;
    gGeometry = nullptr;
    lotfx::F(lotfx::kFramework).Set(3, "ddx", 0, &ClassObject);

    for (unsigned i : {kRoot, kFloorNode, kThickNode, kWaterNode, kCeilNode, kCamera, kGraphNode, kParent}) {
        X(i).Set(SlotNo(&Node::AddChild), "p", 1);
        X(i).Set(SlotNo(&Node::RemoveChild), "p", 1);
        X(i).Set(SlotNo(&Node::GetParent), 0, 0, &Parent);
        X(i).Set(SlotNo(&Node::SetTag), "x", 0, &Text0);
    }
    for (unsigned i : {kFloorNode, kThickNode, kWaterNode, kCeilNode}) {
        X(i).Set(SlotNo(&Ref::AddShape), "p");
        X(i).Set(SlotNo(&Ref::SetShapeFlags), "d");
        X(i).Set(SlotNo(&Ref::RemoveLayerBits), "d");
        X(i).Set(SlotNo(&Ref::AddLayer), "x", 0, &Text0);
        X(i).Set(SlotNo(&Ref::GetShapes), "x", 0, &Shapes);
        X(i).Set(SlotNo(&Ref::GetEventAttribute), "xx", 0, &EventAttribute);
        X(i).Set(SlotNo(&Ref::SetAttribute), "ddx", 0, &SetAttribute);
    }
    for (unsigned i : {kCanvasMade, kFloorShape, kThickShape, kCeilShape, kCanvas}) {
        X(i).Set(SlotNo(&Shape::AddPart), "pd");
        X(i).Set(SlotNo(&Shape::BindMaterial), "xx", 0, &Text01);
        X(i).Set(SlotNo(&Shape::SetSubsetWord), "dx", 0, &Text1);
        X(i).Set(SlotNo(&Shape::ClearRenderGroupMask), "dx", 0, &Text1);
        X(i).Set(SlotNo(&Shape::AddRenderGroup), "xx", 0, &Text01);
        X(i).Set(SlotNo(&Shape::GetRenderInfo), "x", 0, &RenderInfo);
    }
    X(kFloorGeom).value[0] = kFloorFace;
    X(kCeilGeom).value[0] = kCeilFace;
    X(kThickGeom).value[0] = kThickFace;
    for (unsigned i : {kFloorGeom, kCeilGeom, kThickGeom}) X(i).Set(0, "xx", 0, &Face);

    using Floor = nTSSG::cIFloorGeometryNode;
    for (unsigned i : {kFloorFace, kCeilFace}) {
        X(i).Set(SlotNo(&Floor::Initialize), "x", 0, &Flag);
        X(i).Set(SlotNo(&Floor::SetGrid), "ddd");
        X(i).Set(SlotNo(&Floor::SetThickness), "x", 0, &Flag);
        X(i).Set(SlotNo(&Floor::AddTiles), "xxd", 0, &MaskText);
        X(i).Set(SlotNo(&Floor::RemoveTiles), "x", 0, &Mask0);
        X(i).Set(SlotNo(&Floor::SetTileHeight), "xd", 0, &Corner);
        X(i).Set(SlotNo(&Floor::Update), 0);
        X(i).Set(SlotNo(&Floor::GetTerrainData), 0, &X(kTerrainData));
        X(i).Set(SlotNo(&Floor::MarkTilesChanged), "x", 0, &Tiles);
        X(i).Set(SlotNo(&Floor::ClearChanged), 0);
    }
    using Thick = nTSSG::cIFloorThicknessGeometryNode;
    X(kThickFace).Set(SlotNo(&Thick::Initialize), 0);
    X(kThickFace).Set(SlotNo(&Thick::SetLevel), "d");
    X(kThickFace).Set(SlotNo(&Thick::AddTiles), "xx", 0, &MaskText);
    X(kThickFace).Set(SlotNo(&Thick::RemoveTiles), "x", 0, &Mask0);
    X(kThickFace).Set(SlotNo(&Thick::Update), 0);

    X(kStateSvc).Set(SlotNo(&nTSSG::cITSSGSystemLightMapSlot::GetLightMapManager), 0, &X(kLightMaps));
    X(kLightMaps).Set(SlotNo(&nTSSG::cILightMapManager::AcquireFloor), "x", 0, &Use);
    X(kLightMaps).Set(SlotNo(&nTSSG::cILightMapManager::ReleaseFloor), "x", 0, &Use);

    X(kOverlayMgr).Set(SlotNo(&cITSOverlayManager::Init), 0, 1);
    X(kOverlayMgr).Set(SlotNo(&cITSOverlayManager::Shutdown), 0, 1);
    X(kOverlayMgr).Set(SlotNo(&cITSOverlayManager::SetGridSize), "ddd");
    using Overlay = nTSSG::cIOverlayNode;
    X(kOverlayNode).Set(SlotNo(&Overlay::Init), 0, 1);
    X(kOverlayNode).Set(SlotNo(&Overlay::Shutdown), 0, 1);
    X(kOverlayNode).Set(SlotNo(&Overlay::SetMaterial), "dx", 0, &Text1);
    X(kOverlayNode).Set(SlotNo(&Overlay::UnidentifiedSlot7), "d");
    X(kOverlayNode).Set(SlotNo(&Overlay::SetGeometry), "x", 0, &Geometry);
    X(kOverlayNode).Set(SlotNo(&Overlay::SetGenerator), "p");
    X(kOverlayNode).Set(SlotNo(&Overlay::GetNode), 0, &X(kGraphNode));
    X(kLevelScene).Set(SlotNo(&nTSSG::cISceneManager::AddNodeToFrame), "pd");
    lotfx::F(lotfx::kSceneManager).Set(SlotNo(&nTSSG::cISceneManager::AddChildNode), "pp");

    X(kMaterials).Set(SlotNo(&cIMaterialManager::FindOrLoad), "x", 0, &Material);
    X(kMaterials).Set(20, "d");
    X(kMaterials).Set(21, "d");
    X(kMaterials).Set(SlotNo(&cIMaterialManager::IsLoaded), "x", 0, &Loaded);
    X(kMaterials).Set(SlotNo(&cIMaterialManager::GetInfo), "xx", 0, &Info);
    X(kMaterials).Set(SlotNo(&cIMaterialManager::AddMaterial), "pd", 77);
    X(kDefinition).Set(SlotNo(&cIMaterialDefinition::Clone), 0, &X(kClone));
    X(kClone).Set(SlotNo(&cIMaterialDefinition::SetMaterialName), "x", 0, &Text0);
    X(kClone).Set(SlotNo(&cIMaterialDefinition::SetProperty), "xx", 0, &Text01);

    lotfx::F(lotfx::kCatalog).Set(SlotNo(&cITSCatalog::FindPattern), "dxd", 0, &Pattern);
    X(kPattern).Set(SlotNo(&cIPatternProduct::MaterialName), 0, kNames[6]);

    using Db = nTSWorld::cIWorldDB;
    X(kDb).Set(SlotNo(&Db::GetCurvedPools), 0, &X(kCurved));
    X(kDb).Set(SlotNo(&Db::GetPartitions), 0, &X(kPartitions));
    X(kDb).Set(SlotNo(&Db::GetEmptyPatternName), "x", 0, &EmptyName);
    X(kDb).Set(SlotNo(&Db::GetDefaultPatternName), "x", 0, &DefaultName);
    X(kDb).Set(SlotNo(&Db::GetUnderlayPatternName), "x", 0, &UnderlayName);
    X(kDb).Set(SlotNo(&Db::GetFloorPatternName), "xx", 0, &FloorName);
    X(kDb).Set(SlotNo(&Db::GetFloorPatternNameB), "xx", 0, &CeilingName);
    X(kDb).Set(SlotNo(&Db::GetFloorRotation), "x", 0, &Rotation);
    X(kDb).Set(SlotNo(&Db::GetFloorRotationB), "x", 0, &Rotation);
    X(kDb).Set(SlotNo(&Db::HasAnyFloorAbove), "xxx", 0, &Above);
    X(kDb).Set(SlotNo(&Db::GetDeckFoundation), "x", 0, &Deck);
    X(kDb).Set(SlotNo(&Db::GetTileSize), 0);
    X(kDb).table[SlotNo(&Db::GetTileSize)] = reinterpret_cast<void *>(&TileSize);
    X(kPartitions).Set(SlotNo(&nTSWorld::cIPartitionManager::GetRoomAtPosition), "xdx", 0, &Room);
    X(kCurved).Set(SlotNo(&nTSWorld::cIWorldCurvedPool::FindPoolAt), "ddp", 0, &FindPool);
}

struct Fixture {
    lotfx::Scope scope;
    shape::StandIn flag{0xaeac50, &SetFlagInTree, &StandFlag};
    shape::StandIn pair{0xaea840, &IndexOfNamedPair, &StandIndexOfNamedPair};
    shape::StandIn node{0x3ae470, &nTSSG::cOverlayNodeAdapters::Construct, &StandNode};
    shape::StandIn helper{0x3afe20, &nTSSG::cTerrainOverlayGeometry::SetHelper, &StandHelper};
    shape::StandIn masks{0x3b1a40, &nTSSG::cTerrainOverlayGeometry::BuildMasks, &StandMasks};
    shape::StandIn attach{0x3adb80u, &nTSSG::AttachReflectionCamera, &StandAttach};
    shape::StandIn detach{0x3ade70u, &nTSSG::DetachReflectionCamera, &StandDetach};
    Fixture()
    {
        scope.globals.Set(worldsvc::kWorldDbCell, &X(kDb));
        scope.globals.Set(0x10cc298, &X(kDb));
        scope.globals.Set(0x10cc2b4, &X(kLevelScene));
        scope.globals.Set(0x10f8fcc, &X(kMaterials));
        scope.globals.Set(lotfx::kStateServiceCell, &X(kStateSvc));
    }
    void Side()
    {
        lotfx::Build();
        Wire();
    }
};

void Draw(std::mt19937 &rng)
{
    gPlan.parent = rng() % 2;
    gPlan.floorAbove = rng() % 2;
    gPlan.pool = rng() % 2;
    gPlan.loaded = rng() % 2;
    gPlan.hasPattern = rng() % 5 != 0;
    gPlan.queryOk = true;
    gPlan.deck = 3 + rng() % 3;
    gPlan.room = rng() % 3 ? rng() % 3 : 0xffff;
    gPlan.attributeCount = rng() % 4;
    gPlan.partCount = rng() % 2;
    gPlan.light = rng() % 3 - 1;
    gPlan.found = rng() % 4 - 1;
    gPlan.nameChoice = rng() % 7;
    gPlan.indexOfPair = rng() % 4 - 1;
}

void Counts(Blob &b)
{
    for (unsigned i = 0; i < kFakeCount; ++i) b.push_back(uint32_t(X(i).refs));
}

// How many blocks a recorded window freed, and their sizes (sorted: the addresses differ between sides).
void Frees(Blob &b, const difftest::FreeRecorder &freed)
{
    size_t sizes[256] = {};
    const size_t n = freed.SortedSizes(sizes, std::size(sizes));
    b.push_back(uint32_t(freed.Count()));
    b.push_back(freed.Overflowed());
    for (size_t i = 0; i < n; ++i) b.push_back(uint32_t(sizes[i]));
}

WorldTile DrawTile(std::mt19937 &rng)
{
    WorldTile t = {};
    t.x = int32_t(rng() % 3) * 7;
    t.y = int32_t(rng() % 3) * 7;
    t.level = int32_t(rng() % 3) - 1;
    t.segments = int8_t(1 << rng() % 4);
    return t;
}

// One side's floor, from that side's factory.
cFloor *Make(difftest::Context &ctx, bool original)
{
    cFloor *const floor = original ? ctx.Original<cFloor *(__cdecl *)()>(0x2919f0)() : nTSSG::CreateFloor();
    svcfx::AddRange(floor, sizeof(cFloor), kFloorTag);
    return floor;
}

struct Reached {
    unsigned tiles, groups, poolGroups, overlays, noOverlay, marked, deferred, reflect;
};

Blob OpsSide(difftest::Context &ctx, Fixture &fixture, uint32_t seed, bool original, Reached &reached)
{
    std::mt19937 rng(seed * 31 + 7);
    fixture.Side();
    Draw(rng);
    gPlan.overlayAvailable = rng() % 4 != 0;
    Blob b;
    cFloor *const floor = Make(ctx, original);
    cIFloor *const face = floor;
    face->AddRef();
    bool initialised = false;
    std::vector<nTSSG::FloorTileMask> marks(rng() % 3);

    auto step = [&](unsigned op) {
        Ev(evStep), Ev(op);
        Draw(rng);
        gPlan.hasPattern = true;
        const WorldTile tile = DrawTile(rng);
        const char *const name = kNames[rng() % std::size(kNames)];
        const char *const other = kNames[rng() % std::size(kNames)];
        const uint16_t rotation = uint16_t(rng()), second = uint16_t(rng());
        const bool flagA = rng() % 2, flagB = rng() % 2;
        const float x = float(int(rng() % 64) - 32), y = float(rng() % 64) / 4.0f;
        switch (op) {
        case 5: face->SetTileSide(flagA, name, &tile, rotation, flagB); break;
        case 6: face->SetTile(name, other, rotation, second, &tile, flagB); break;
        case 7: face->SetFloor(name, &tile, rotation, flagB); break;
        case 8: face->SetCeiling(name, &tile, rotation, flagB); break;
        case 9: face->RemoveTile(&tile); break;
        case 10: face->SetCornerHeight(int32_t(x), int32_t(y), y); break;
        case 11:
            reached.deferred += !original && flagB;
            face->SetThickness(flagA, flagB);
            break;
        case 12: face->ShowCeiling(flagA); break;
        case 13: face->ShowWaterCanvas(flagA); break;
        case 14: face->SetWaterCanvasMaterial(rng() % 4 == 0 ? nullptr : rng() % 3 == 0 ? "" : name); break;
        case 15: face->SetWaterCanvasScale(float(1 + rng() % 16)); break;
        case 16: face->SetWaterCanvasOffset(x, y); break;
        case 17: face->Update(); break;
        case 18: {
            const uint32_t gate = initialised ? rng() % 2 : 0;
            nTSSG::cFloorPeek::Reflect(floor, gate);
            reached.reflect += !original && gate;
            face->ShowReflection(flagA);
            break;
        }
        case 20: // the helper Update calls, through the hook's adapter
            if (original) ctx.Original<void(__thiscall *)(void *)>(0x292e60)(floor);
            else nTSSG::cFloorAdapters::ApplyTileGroups(floor, nullptr);
            break;
        case 19:
            gPlan.queryOk = rng() % 4 != 0;
            reached.marked += !original;
            face->MarkTilesChanged(rng() % 4 ? &marks : nullptr);
            break;
        }
        nTSSG::cFloorPeek::Dump(b, floor, initialised);
        Counts(b);
    };

    // Before Init: no nodes or geometry.
    for (unsigned op : {9u, 6u, 15u, 16u, 18u, 19u, 12u, 14u})
        if (rng() % 2) step(op);
    if (seed % 7 == 0) step(17);

    const int32_t level = int32_t(rng() % 4) - 1;
    const int32_t width = 1 + int32_t(rng() % 8), height = 1 + int32_t(rng() % 8);
    gPlan.queryOk = true; // Init uses the nodes it queries unchecked
    face->Init(width, height, level);
    initialised = true;
    if (!original && level != 0) ++(gPlan.overlayAvailable ? reached.overlays : reached.noOverlay);
    nTSSG::cFloorPeek::Dump(b, floor, true);
    Counts(b);

    // Now and then without a ceiling geometry, so groups are made that have no ceiling (slots 10 and 11 need one).
    const bool bare = seed % 11 == 3;
    if (bare) nTSSG::cFloorPeek::DropCeiling(floor);
    for (unsigned i = 0, n = 4 + rng() % 24; i < n; ++i) {
        const unsigned pick = rng() % 20;
        const unsigned op = pick < 15 ? 5 + pick : pick < 17 ? 6 : 17;
        step(bare && (op == 10 || op == 11) ? 6 : op);
    }
    if (rng() % 2) step(20);
    step(17);

    Ev(evStep), Ev(4);
    gPlan.parent = rng() % 2;
    face->Shutdown();
    nTSSG::cFloorPeek::Dump(b, floor, true);
    Counts(b);
    {
        svcfx::gEv.reserve(svcfx::gEv.size() + 4096);
        b.reserve(b.size() + 4096); // our own growth must not be counted
        difftest::FreeRecorder freed;
        b.push_back(face->Release());
        freed.Stop();
        b.push_back(freed.Freed(floor));
        Frees(b, freed);
    }
    Counts(b);
    svcfx::CaptureFakes(b);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    return b;
}

Blob LifetimeSide(difftest::Context &ctx, Fixture &fixture, uint32_t seed, bool original)
{
    fixture.Side();
    Blob b;
    // The constructor over a filled buffer, then the non-deleting destructor.
    alignas(4) uint8_t memory[sizeof(cFloor)];
    std::memset(memory, 0xcd, sizeof memory);
    svcfx::AddRange(memory, sizeof memory, kTileTag);
    cFloor *const built = original ? ctx.Original<cFloor *(__thiscall *)(void *)>(0x291380)(memory)
                                   : nTSSG::cFloorAdapters::Construct(reinterpret_cast<cFloor *>(memory), nullptr);
    b.push_back(svcfx::Norm(P(built)));
    nTSSG::cFloorPeek::Dump(b, built, true); // width and height keep the fill
    if (original) ctx.Original<void(__thiscall *)(void *)>(0x291540)(built);
    else nTSSG::cFloorAdapters::Destruct(built, nullptr);

    b.push_back(original ? ctx.Original<uint32_t(__cdecl *)()>(0x291a50)() : nTSSG::FloorClassId());
    cIFloor *const face = Make(ctx, original);
    for (uint32_t iid : {1u, uint32_t(cIFloor::kIid), 0u, 2u, 0x1aa2b684u, seed * 2654435761u}) {
        void *out = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
        b.push_back(face->QueryInterface(iid, &out));
        b.push_back(svcfx::NormOut(P(out)));
        b.push_back(face->QueryInterface(iid, nullptr));
    }
    b.push_back(face->AddRef());
    b.push_back(face->Release());
    b.push_back(face->Release());
    b.push_back(uint32_t(face->GetLevel()));
    b.push_back(svcfx::Norm(P(face->GetNode())));
    b.push_back(svcfx::Norm(P(face->GetReflectionCamera())));
    b.push_back(svcfx::Norm(P(face->GetOverlayManager())));
    gPlan.overlayAvailable = true;
    gPlan.queryOk = true;
    face->Init(3 + int32_t(seed), 5 + int32_t(seed), int32_t(seed % 3) - 1);
    b.push_back(uint32_t(face->GetLevel()));
    b.push_back(uint32_t(face->GetWidth()));
    b.push_back(uint32_t(face->GetHeight()));
    b.push_back(svcfx::Norm(P(face->GetNode())));
    b.push_back(svcfx::Norm(P(face->GetReflectionCamera())));
    b.push_back(svcfx::Norm(P(face->GetOverlayManager())));
    // The deleting destructor with every member still held.
    face->AddRef();
    face->AddRef();
    b.push_back(face->Release());
    b.push_back(face->Release()); // 1 left from QueryInterface's two answers
    uint32_t left;
    {
        svcfx::gEv.reserve(svcfx::gEv.size() + 4096);
        b.reserve(b.size() + 4096); // our own growth must not be counted
        difftest::FreeRecorder freed;
        do b.push_back(left = face->Release());
        while (left);
        freed.Stop();
        b.push_back(freed.Freed(face));
        Frees(b, freed);
    }
    Counts(b);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    return b;
}

template <class Run> void Compare(difftest::Context &ctx, uint32_t seeds, const char *what, Run run)
{
    for (uint32_t seed = 1; seed <= seeds; ++seed) {
        char mark[64];
        std::snprintf(mark, sizeof mark, "%s seed %u original", what, seed);
        ctx.Mark(mark);
        const Blob a = run(seed, true);
        std::snprintf(mark, sizeof mark, "%s seed %u ours", what, seed);
        ctx.Mark(mark);
        const Blob b = run(seed, false);
        if (!svcfx::Same(ctx, a, b, what, seed)) break;
    }
}

DIFF_TEST(Floor_Lifetime, 0x2919f0)
{
    Fixture fixture;
    Compare(ctx, 12, "lifetime", [&](uint32_t seed, bool original) { return LifetimeSide(ctx, fixture, seed, original); });
}

DIFF_TEST(Floor_Ops, 0x293650)
{
    Fixture fixture;
    Reached reached = {};
    Compare(ctx, 2500, "ops",
            [&](uint32_t seed, bool original) { return OpsSide(ctx, fixture, seed, original, reached); });
    if (!reached.overlays || !reached.noOverlay || !reached.marked || !reached.deferred || !reached.reflect)
        ctx.Fail("coverage: overlays %u none %u marked %u deferred %u reflect %u", reached.overlays, reached.noOverlay,
                 reached.marked, reached.deferred, reached.reflect);
}

DIFF_TEST(Floor_SurfaceMaterial, 0x2923b0)
{
    Fixture fixture;
    using Fn = int32_t(__cdecl *)(const char *, int32_t, bool, bool);
    Compare(ctx, 400, "surface", [&](uint32_t seed, bool original) {
        std::mt19937 rng(seed);
        fixture.Side();
        Draw(rng);
        const Fn fn = original ? ctx.Original<Fn>(0x2923b0) : &nTSSG::FloorSurfaceMaterial;
        const char *const name = seed % 9 == 0 ? nullptr : seed % 9 == 1 ? "" : kNames[rng() % std::size(kNames)];
        const int32_t page = int32_t(rng() % 5) - 2;
        const bool below = rng() % 2, cutout = rng() % 2;
        Blob b;
        b.push_back(uint32_t(fn(name, page, below, cutout)));
        Counts(b);
        b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
        return b;
    });
}

DIFF_TEST(Floor_PatternMaterial, 0x2925e0)
{
    Fixture fixture;
    using Fn = const char *(__cdecl *)(const char *const *);
    Compare(ctx, 20, "pattern", [&](uint32_t seed, bool original) {
        std::mt19937 rng(seed);
        fixture.Side();
        Draw(rng);
        gPlan.hasPattern = seed % 2;
        const Fn fn = original ? ctx.Original<Fn>(0x2925e0) : &nTSSG::FloorPatternMaterial;
        const char *const name = kNames[rng() % std::size(kNames)];
        const char *const found = fn(&name);
        Blob b{uint32_t(found != nullptr)};
        if (found) b.push_back(uint32_t(found == kNames[6]));
        b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
        return b;
    });
}

DIFF_TEST(Floor_GroupLess, 0x291810)
{
    svcfx::AllocatorScope allocator;
    using Fn = bool(__thiscall *)(const void *, const FloorTileGroup &, const FloorTileGroup &);
    const Fn original = ctx.Original<Fn>(0x291810);
    std::mt19937 rng(0x291810);
    const char *const texts[] = {"", "a", "A", "ab", "b", "\x80"};
    // Fields differ only now and then, so the later keys decide often.
    auto draw = [&](FloorTileGroup &g, const FloorTileGroup *like) {
        auto fresh = [&] { return !like || rng() % 8 == 0; };
        g.floorMaterial = fresh() ? texts[rng() % std::size(texts)] : like->floorMaterial.ToChar();
        g.ceilingMaterial = fresh() ? texts[rng() % std::size(texts)] : like->ceilingMaterial.ToChar();
        g.floorRoom = fresh() ? rng() % 2 * 0x80000000u : like->floorRoom;
        g.ceilingRoom = fresh() ? rng() % 2 * 0x80000000u : like->ceilingRoom;
        g.sectorX = fresh() ? rng() % 2 * 0x80000000u : like->sectorX;
        g.sectorY = fresh() ? rng() % 2 * 0x80000000u : like->sectorY;
        g.floorLight = fresh() ? int32_t(rng() % 3) - 1 : like->floorLight;
        g.ceilingLight = fresh() ? int32_t(rng() % 3) - 1 : like->ceilingLight;
        g.pool = fresh() ? rng() % 2 : like->pool;
        g.stage = fresh() ? rng() % 2 : like->stage;
        g.cutout = fresh() ? rng() % 2 : like->cutout;
        g.noCeiling = fresh() ? rng() % 2 : like->noCeiling;
    };
    const nTSSG::FloorTileGroupLess less;
    for (unsigned i = 0; i < 20000; ++i) {
        FloorTileGroup a, b;
        draw(a, nullptr);
        draw(b, &a);
        const bool forward = original(&less, a, b), back = original(&less, b, a);
        if (forward != nTSSG::cFloorAdapters::Less(&less, nullptr, a, b) ||
            back != nTSSG::cFloorAdapters::Less(&less, nullptr, b, a)) {
            ctx.Fail("group order, case %u", i);
            break;
        }
    }
}

} // namespace

namespace nTSSG {

void cFloorPeek::Dump(svcfx::Blob &b, cFloor *f, bool sized)
{
    b.push_back(f->mRefCount);
    b.push_back(uint32_t(f->mLevel));
    if (sized) b.push_back(uint32_t(f->mWidth)), b.push_back(uint32_t(f->mHeight));
    const void *const held[] = {f->mRootNode.Get(),        f->mFloorNode.Get(),         f->mThicknessNode.Get(),
                                f->mWaterCanvasNode.Get(), f->mCeilingNode.Get(),       f->mFloorShape.Get(),
                                f->mThicknessShape.Get(),  f->mCeilingShape.Get(),      f->mFloorGeometry.Get(),
                                f->mThicknessGeometry.Get(), f->mCeilingGeometry.Get(), f->mLightMaps.Get(),
                                f->mReflectionCamera.Get(), f->mOverlayManager.Get(),   f->mOverlayNode.Get()};
    for (const void *p : held) b.push_back(svcfx::Norm(svcfx::P(p)));
    for (const auto *groups : {&f->mTileGroups, &f->mPendingGroups}) {
        b.push_back(uint32_t(groups->size()));
        for (const FloorTileGroup &g : *groups) {
            for (const cRZString *text : {&g.floorMaterial, &g.ceilingMaterial}) {
                for (const char *c = text->ToChar(); *c; ++c) b.push_back(uint8_t(*c));
                b.push_back(0);
            }
            for (uint32_t word : {g.floorRoom, g.ceilingRoom, g.sectorX, g.sectorY, uint32_t(g.floorLight),
                                  uint32_t(g.ceilingLight), uint32_t(g.pool), uint32_t(g.stage), uint32_t(g.cutout),
                                  uint32_t(g.noCeiling)})
                b.push_back(word);
        }
    }
    for (const char *c = f->mWaterCanvasMaterial.ToChar(); *c; ++c) b.push_back(uint8_t(*c));
    b.push_back(f->mDirty);
    b.push_back(f->mTilesMarked);
    b.push_back(f->mThicknessPending);
    b.push_back(uint32_t(f->mAlphaScaleIndex));
    b.push_back(uint32_t(f->mAlphaOffsetIndex));
    b.push_back(std::bit_cast<uint32_t>(f->mWaterCanvasScale));
    b.push_back(f->mUnidentified84);
}

} // namespace nTSSG
