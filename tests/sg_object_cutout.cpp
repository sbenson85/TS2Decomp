// nTSSG::cObject's cutout, post-transform and slot-node bodies (lane 261126m; src/sg/cObjectPlacement.h) against the
// original: DataListFirstItemName 0x25b810, CutoutSubsetName 0x25f210, ApplyCutout 0x259dc0, IsTreeBoundObject 0x25dd20,
// and the helpers CutoutName 0x25f230, AttachCutout 0x258250, DetachCutout 0x264330, PlacePostTransform 0x263bb0,
// MovePostTransform 0x263c70, HangUnderSlotNode 0x262580.
//
// The world (cleared at each side's start, filled from the seed's rng alike on both sides):
//   The object    0x180 bytes laid out as cObject (sg/cObject.h cObjectMembers): its vbptr at +4, the cIObject face fake
//                 embedded at +0x144, or at +0x170 with a decoy face at +0x144 (odd seeds), so a body that took the face
//                 at a fixed offset calls the decoy; the byte at +0x82 0, 1, 2 or 0x80; the owner at +0x88 a fake or null;
//                 the other words random. The face's HasChildren (52) a byte with bits above it; GetChildrenConst (41)
//                 its hidden out as the real producer gives it ({first, first, null}), or the begin moved; GetOwner (120)
//                 the owner fake or null.
//   Children      three objects laid out alike (their face at +0x144, its vbptr to the aggregate at +0x13c, counted):
//                 the containers HangUnderSlotNode is handed and the cIObject NearestOfKind answers. Their GetOwner
//                 answers the container's owner or null; MakeIterator44 (44) writes three counted iterator fakes
//                 (cursor, begin, end) and returns its out; ApplySubsetCutout (106) is logged.
//   Nodes         eight node fakes (cITransformNode): their extension list (20) starts at one of the data lists or none;
//                 the parent (34) is a later node or none (no cycles); TestFlag (48) answers flags 1 and 0xb from a
//                 mask, a byte with bits above it; GetLocalTransform (53) writes seven planted floats; each answers
//                 cIShapeRefNode (0xa516cd10) with its shape ref, counted.
//   Data lists    four extensions laid out as a cDataListExtension (the face, its vbptr to {-4, 4}, the cIExtension base)
//                 chained in a planted order (GetNext, 20; no extension its own next, no cycle). The base's QueryInterface
//                 answers the face (the base counted) for the data-list iid when it is a list, else a word with al clear
//                 and nothing written. The face's GetListName (12) is one of "cutoutSubset", "objectCutout",
//                 "cutoutsubset", "other", "", its GetItemName (22) one of null, "", "glass", "0".
//   Iterators     the cursor's IsEqual (4) answers whether it has passed the planted count (a byte with bits above it),
//                 Get (5) the planted node there, Next (6) moves it.
//   Shape refs    GetShapes (93) a hidden out {first, current, end} over 0-3 of six shape fakes (current sometimes past
//                 first); a shape's MaterialNameOf (53) answers null, "", or a name.
//   Owners        the object's owner and the container's owner (ifaces::cTSObject): GetAttribute (13) the move type
//                 (0x3b: 8, 0x10008, 9, 0x9c, 0xffff0008) and the scene flags (0x62: 0x40, 0x4000, 0xbf, 0x140, 0);
//                 GetDefinitionKey (42) writes {x, y, level}; GetObjectInfo (61) an info fake (GetDataId 28: 0xf06cfe3c
//                 or another) or null; ObjectKind (98) 2 or another; slot 124 a byte with bits above it.
//   Services      cells 0x10cc45c (the world DB: IsInWorldPoint 69 from a mask on the point's level), 0x10cc2b4 (the
//                 level service: 22 from a mask on the level, 11 logged), 0x10cc458 (the state service: 86 0, 1 or
//                 0x100), 0x10cc28c (the singleton B: 23 1, 0, 2 or 0x101).
// Stand-ins (both sides; each ours too): FindNodeByName 0xae7490 (one of the nodes or none), GroundHeightAt 0x7e4680
// (a planted double that is not a float), NodeInterfaceRef::AssignNearestOfKind 0x256d10 (a child's face counted, or
// none), SetBoundFlagInTree 0xaeb210 and HasFlag4bKind93 0x25d8d0 (a word whose low byte is the answer: the original
// tests al). Each case notes the result, every fake's count, the iterator position and the object's words.
//
// Narrowings (each beyond what the game ensures; see docs/subsystems/scenegraph.md, lane 261126m):
//   - HangUnderSlotNode's container is null only when the object's byte +0x82 or owner is clear: with both set the
//     original calls the container unchecked (PutInContainerSlot, its only caller, never passes null).
//   - ApplyCutout's iterator yields only nodes that answer cIShapeRefNode: the original's QueryInterface answer is not
//     read nor its interface null-checked; the branch filter it hands the iterator guarantees it.
//   - No extension chain has an extension its own next or a cycle: the original loops for ever on one.
//   - MovePostTransform with a null object: FindNodeByName (handed a null node) answers none.
#include "code_patch.h"
#include "difftest.h"
#include "sgfx.h"

#include "sg/SGUtilities.h"
#include "sg/cDataListExtension.h"
#include "sg/cObjectBones.h"
#include "sg/cObjectPlacement.h"
#include "world/WorldHeights.h"

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <random>

namespace {

using drawfx::Fake;
using drawfx::Ret;
using drawfx::Slot;
using B = nTSSG::cObjectPlacementBodies;

struct At {
    unsigned slot;
    Slot s;
};
template <size_t N, size_t K> constexpr std::array<Slot, N> Plain(const At (&at)[K])
{
    std::array<Slot, N> t{};
    for (Slot &s : t) s = {0, Ret::Int, false, "", ""};
    for (const At &a : at) t[a.slot] = a.s;
    return t;
}
constexpr const char *kDeclared = drawfx::kTestTable;
constexpr Slot kAddRef{0, Ret::Int, true, "AddRef", ""};
constexpr Slot kRelease{0, Ret::Int, true, "Release", ""};
constexpr Slot kQuery{2, Ret::Int, true, "QueryInterface", "ua"};

// cIObject (135 slots): the ones the bodies call.
constexpr At kFaceAt[] = {
    {41, {1, Ret::Int, true, "GetChildrenConst", "a"}},
    {44, {3, Ret::Int, true, "MakeIterator44", "auW3"}},
    {52, {0, Ret::Int, true, "HasChildren", ""}},
    {106, {3, Ret::Int, true, "ApplySubsetCutout", "sss"}},
    {120, {0, Ret::Int, true, "GetOwner", ""}},
};
constexpr auto kFaceSlots = Plain<135>(kFaceAt);
constexpr drawfx::Iface kFace{"cIObject", 135, kFaceSlots.data(), false, kDeclared};
constexpr At kAggregateAt[] = {{0, kQuery}, {1, kAddRef}, {2, kRelease}};
constexpr auto kAggregateSlots = Plain<3>(kAggregateAt);
constexpr drawfx::Iface kAggregate{"Aggregate", 3, kAggregateSlots.data(), false, kDeclared};
// cITransformNode / cICompositionTreeNode (66 slots).
constexpr At kNodeAt[] = {
    {0, kQuery},
    {1, kAddRef},
    {2, kRelease},
    {20, {0, Ret::Int, true, "GetFirstExtensionConst", ""}},
    {34, {0, Ret::Int, true, "GetParent", ""}},
    {45, {1, Ret::Int, true, "AddChild", "a"}},
    {48, {1, Ret::Int, true, "TestFlag", "u"}},
    {53, {1, Ret::Int, true, "GetLocalTransform", "a"}},
    {64, {1, Ret::Int, true, "SetTranslation", "F3"}},
};
constexpr auto kNodeSlots = Plain<66>(kNodeAt);
constexpr drawfx::Iface kNode{"cITransformNode", 66, kNodeSlots.data(), false, kDeclared};
// cIExtension (the data list's base): 20 GetNext.
constexpr At kExtensionAt[] = {{0, kQuery}, {1, kAddRef}, {2, kRelease}, {20, {0, Ret::Int, true, "GetNext", ""}}};
constexpr auto kExtensionSlots = Plain<27>(kExtensionAt);
constexpr drawfx::Iface kExtension{"cIExtension", 27, kExtensionSlots.data(), false, kDeclared};
// cIDataListExtension's face: 12 GetListName, 22 GetItemName(index).
constexpr At kListAt[] = {{12, {0, Ret::Int, true, "GetListName", ""}}, {22, {1, Ret::Int, true, "GetItemName", "u"}}};
constexpr auto kListSlots = Plain<23>(kListAt);
constexpr drawfx::Iface kList{"cIDataListExtension", 23, kListSlots.data(), false, kDeclared};
// cISceneNodeIterator (7 slots).
constexpr At kIteratorAt[] = {{2, kRelease},
                              {4, {1, Ret::Int, true, "IsEqual", "a"}},
                              {5, {0, Ret::Int, true, "Get", ""}},
                              {6, {0, Ret::Int, true, "Next", ""}}};
constexpr auto kIteratorSlots = Plain<7>(kIteratorAt);
constexpr drawfx::Iface kIterator{"cISceneNodeIterator", 7, kIteratorSlots.data(), false, kDeclared};
// cIShapeRefNode (94 slots): 93 GetShapes (hidden out).
constexpr At kShapeRefAt[] = {{1, kAddRef}, {2, kRelease}, {93, {1, Ret::Int, true, "GetShapes", "a"}}};
constexpr auto kShapeRefSlots = Plain<94>(kShapeRefAt);
constexpr drawfx::Iface kShapeRef{"cIShapeRefNode", 94, kShapeRefSlots.data(), false, kDeclared};
// cIShape (54 slots): 53 MaterialNameOf(subset).
constexpr At kShapeAt[] = {{53, {1, Ret::Int, true, "MaterialNameOf", "s"}}};
constexpr auto kShapeSlots = Plain<54>(kShapeAt);
constexpr drawfx::Iface kShape{"cIShape", 54, kShapeSlots.data(), false, kDeclared};
// ifaces::cTSObject (125 slots).
constexpr At kOwnerAt[] = {
    {13, {1, Ret::Int, true, "GetAttribute", "u"}},
    {42, {1, Ret::Int, true, "GetDefinitionKey", "a"}},
    {61, {0, Ret::Int, true, "GetObjectInfo", ""}},
    {98, {0, Ret::Int, true, "ObjectKind", ""}},
    {124, {0, Ret::Int, true, "Slot124", ""}},
};
constexpr auto kOwnerSlots = Plain<125>(kOwnerAt);
constexpr drawfx::Iface kOwner{"cTSObject", 125, kOwnerSlots.data(), false, kDeclared};
constexpr At kInfoAt[] = {{28, {0, Ret::Int, true, "GetDataId", ""}}};
constexpr auto kInfoSlots = Plain<29>(kInfoAt);
constexpr drawfx::Iface kInfo{"ObjectInfo", 29, kInfoSlots.data(), false, kDeclared};
constexpr At kWorldAt[] = {{69, {1, Ret::Int, true, "IsInWorldPoint", "W3"}}};
constexpr auto kWorldSlots = Plain<70>(kWorldAt);
constexpr drawfx::Iface kWorld{"cIWorldDB", 70, kWorldSlots.data(), false, kDeclared};
constexpr At kLevelsAt[] = {{11, {2, Ret::Int, true, "Hang", "aa"}}, {22, {1, Ret::Int, true, "LevelShown", "u"}}};
constexpr auto kLevelsSlots = Plain<23>(kLevelsAt);
constexpr drawfx::Iface kLevels{"LevelService", 23, kLevelsSlots.data(), false, kDeclared};
constexpr At kStateAt[] = {{86, {0, Ret::Int, true, "Slot86", ""}}};
constexpr auto kStateSlots = Plain<87>(kStateAt);
constexpr drawfx::Iface kState{"StateService", 87, kStateSlots.data(), false, kDeclared};
constexpr At kViewAt[] = {{23, {0, Ret::Int, true, "ViewMode", ""}}};
constexpr auto kViewSlots = Plain<24>(kViewAt);
constexpr drawfx::Iface kView{"SingletonB", 24, kViewSlots.data(), false, kDeclared};

// ---- the world ----
constexpr uint32_t kObjectSize = 0x180;
constexpr uint32_t kThisFace = 0x144, kMovedFace = 0x170, kAggregateFace = 0x13c;
constexpr unsigned kChildren = 3, kNodes = 8, kLists = 4, kShapes = 6, kShapesPerRef = 3;
constexpr uint32_t kDataListIid = 0x6a836d51, kShapeRefIid = 0xa516cd10, kTreeBoundId = 0xf06cfe3c;
static_assert(kDataListIid == nGZSceneGraph::cIDataListExtension::kIid);
constexpr uint32_t kWorldDbCell = 0x10cc45c, kLevelsCell = 0x10cc2b4, kStateCell = 0x10cc458, kViewCell = 0x10cc28c;

constexpr const char *kListNames[] = {"cutoutSubset", "objectCutout", "cutoutsubset", "other", ""};
constexpr const char *kItems[] = {nullptr, "", "glass", "0"};
constexpr const char *kMaterials[] = {nullptr, "", "glassMaterial", "wood"};

struct alignas(16) Object {
    uint8_t bytes[kObjectSize];
    int32_t vbtable[3];
    int32_t faceVbtable[2];
};
// A data-list extension as its node holds it: its face, its vbptr (to {-4, 4}), its cIExtension base.
struct ListBuffer {
    void *face;
    const int32_t *vbptr;
    void *base;
    int32_t vbtable[2];
};

struct World {
    Object object;
    Object children[kChildren];
    ListBuffer lists[kLists];
    Fake face, decoy, owner, containerOwner, ownerInfo, containerInfo, world, levels, state, view;
    Fake childFaces[kChildren], childAggregates[kChildren];
    Fake nodes[kNodes], shapeRefs[kNodes];
    Fake listBases[kLists], listFaces[kLists];
    Fake cursor, begin, end;
    Fake shapes[kShapes];
    uint32_t faceAt;
    // the iterator: the nodes it yields, how many, where the cursor is
    unsigned iterNodes[kNodes], iterCount, iterPos;
    // each shape ref's shapes and how many; whether its range's current is past its first
    void *shapeLists[kNodes][kShapesPerRef + 1];
    unsigned shapeCount[kNodes];
    bool shapeCurrentMoved[kNodes];
    // the object face's first child (-1: none) and whether the range's begin is moved
    int firstChild;
    bool childBeginMoved;
    float local[7];
    // stand-ins
    int found;   // FindNodeByName's node (-1: none)
    int nearest; // NearestOfKind's child (-1: none)
    double ground;
    uint32_t flag4b;
    uint32_t point[3];
};
World gw;

template <class T> T &At32(Object &o, uint32_t offset) { return *reinterpret_cast<T *>(o.bytes + offset); }
uint32_t Word(std::mt19937 &rng) { return uint32_t(rng()); }
// A byte answer with other bits set above it.
uint32_t ByteWord(std::mt19937 &rng, uint32_t low) { return (Word(rng) & 0xffffff00u) | (low & 0xff); }
uint32_t AnyBool(std::mt19937 &rng) { return rng() % 3 == 0 ? 0u : rng() % 2 ? 1u : uint32_t(rng() % 255 + 1); }
float Finite(std::mt19937 &rng)
{
    switch (rng() % 5) {
    case 0: return 0.0f;
    case 1: return -0.0f;
    case 2: return float(int(rng() % 2001) - 1000) * 0.125f;
    default: return (float(rng() % 2000001) - 1000000.0f) / 999983.0f;
    }
}
template <class T, size_t N> unsigned IndexIn(T (&all)[N], const T &one)
{
    return unsigned(&one - all);
}

// ---- handlers ----
// The object face's GetChildrenConst: {first, first, null} as cObject's tree gives it (the begin moved sometimes).
uint32_t ChildrenOf(Fake &, const uint32_t *args)
{
    uint32_t *out = reinterpret_cast<uint32_t *>(uintptr_t(args[0]));
    const uint32_t first = gw.firstChild >= 0 ? drawfx::P(&gw.nodes[gw.firstChild]) : 0u;
    out[0] = first;
    out[1] = gw.childBeginMoved ? drawfx::P(&gw.nodes[kNodes - 1]) : first;
    out[2] = 0;
    return args[0];
}
// A child face's MakeIterator44(out, a, filter): the three iterators, the cursor at the start.
uint32_t MakeIterator(Fake &, const uint32_t *args)
{
    uint32_t *out = reinterpret_cast<uint32_t *>(uintptr_t(args[0]));
    out[0] = drawfx::P(&gw.cursor);
    out[1] = drawfx::P(&gw.begin);
    out[2] = drawfx::P(&gw.end);
    gw.iterPos = 0;
    return args[0];
}
uint32_t IteratorAtEnd(Fake &self, const uint32_t *) { return (self.value[0] & ~0xffu) | (gw.iterPos >= gw.iterCount); }
uint32_t IteratorGet(Fake &, const uint32_t *)
{
    return gw.iterPos < gw.iterCount ? drawfx::P(&gw.nodes[gw.iterNodes[gw.iterPos]]) : 0u;
}
uint32_t IteratorNext(Fake &, const uint32_t *)
{
    ++gw.iterPos;
    return 0;
}
uint32_t ShapesOf(Fake &self, const uint32_t *args)
{
    const unsigned i = IndexIn(gw.shapeRefs, self);
    uint32_t *out = reinterpret_cast<uint32_t *>(uintptr_t(args[0]));
    out[0] = drawfx::P(&gw.shapeLists[i][0]);
    out[1] = drawfx::P(&gw.shapeLists[i][gw.shapeCurrentMoved[i] && gw.shapeCount[i] ? 1 : 0]);
    out[2] = drawfx::P(&gw.shapeLists[i][gw.shapeCount[i]]);
    return args[0];
}
uint32_t MaterialOf(Fake &self, const uint32_t *) { return drawfx::P(kMaterials[self.value[0]]); }
// A node's first extension (value[3]: the list + 1, 0 none), parent (value[6]), flags (value[4] mask, value[5] the
// bits above the byte).
uint32_t FirstExtension(Fake &self, const uint32_t *)
{
    return self.value[3] ? drawfx::P(&gw.lists[self.value[3] - 1].base) : 0u;
}
uint32_t ParentOf(Fake &self, const uint32_t *) { return self.value[6] ? drawfx::P(&gw.nodes[self.value[6] - 1]) : 0u; }
uint32_t TestFlag(Fake &self, const uint32_t *args)
{
    uint32_t bit = 0;
    if (args[0] == 1) bit = self.value[4] & 1;
    else if (args[0] == 0xb) bit = self.value[4] >> 1 & 1;
    return (self.value[5] & ~0xffu) | bit;
}
uint32_t LocalTransform(Fake &, const uint32_t *args)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(args[0])), gw.local, sizeof(gw.local));
    return args[0];
}
// A list base's QueryInterface (value[0]: a list, value[2]: the true answer, value[3]: a false one), GetNext (value[1]).
uint32_t ListQuery(Fake &self, const uint32_t *args)
{
    const unsigned i = IndexIn(gw.listBases, self);
    if (args[0] == kDataListIid && self.value[0]) {
        ++self.refs;
        *reinterpret_cast<uint32_t *>(uintptr_t(args[1])) = drawfx::P(&gw.lists[i].face);
        return self.value[2];
    }
    return self.value[3];
}
uint32_t ListNext(Fake &self, const uint32_t *) { return self.value[1] ? drawfx::P(&gw.lists[self.value[1] - 1].base) : 0u; }
uint32_t ListName(Fake &self, const uint32_t *) { return drawfx::P(kListNames[self.value[0]]); }
uint32_t ItemName(Fake &self, const uint32_t *) { return drawfx::P(kItems[self.value[1]]); }
// An owner's GetAttribute (value[0] 0x3b, value[1] 0x62, value[2] else) and GetDefinitionKey (value[3..5]).
uint32_t Attribute(Fake &self, const uint32_t *args)
{
    return args[0] == 0x3b ? self.value[0] : args[0] == 0x62 ? self.value[1] : self.value[2];
}
uint32_t DefinitionKey(Fake &self, const uint32_t *args)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(args[0])), &self.value[3], 12);
    return args[0];
}
// The world DB's and the level service's answers: bit (level & 3) of value[0], the bits above the byte value[1].
uint32_t ByLevel(Fake &self, uint32_t level) { return (self.value[1] & ~0xffu) | (self.value[0] >> (level & 3) & 1); }
uint32_t InWorld(Fake &self, const uint32_t *args)
{
    return ByLevel(self, reinterpret_cast<const uint32_t *>(uintptr_t(args[0]))[2]);
}
uint32_t LevelShown(Fake &self, const uint32_t *args) { return ByLevel(self, args[0]); }

// ---- stand-ins (both sides) ----
void *__cdecl StandFind(const char *name, void *node, int32_t skip)
{
    sgfx::NoteText("find", name);
    drawfx::Note("find in", {drawfx::P(node), uint32_t(skip)});
    return node && gw.found >= 0 ? &gw.nodes[gw.found] : nullptr;
}
double __cdecl StandGround(const void *point)
{
    const uint32_t *p = static_cast<const uint32_t *>(point);
    drawfx::Note("ground at", {p[0], p[1], p[2]});
    return gw.ground;
}
void *__fastcall StandNearest(void **out, void *, void *node, uint32_t iid)
{
    drawfx::Note("nearest of kind", {drawfx::P(node), iid});
    if (gw.nearest >= 0) {
        *out = gw.children[gw.nearest].bytes + kThisFace;
        ++gw.childAggregates[gw.nearest].refs;
    } else {
        *out = nullptr;
    }
    return out;
}
void __cdecl StandBound(void *node, uint32_t value, uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    drawfx::Note("bound in tree", {drawfx::P(node), value, a, b, c, d});
}
uint32_t __cdecl StandFlag4b(void *owner)
{
    drawfx::Note("flag 4b", drawfx::P(owner));
    return gw.flag4b;
}

void Build(uint32_t seed, drawfx::Cells &cells)
{
    World &w = gw;
    std::memset(&w.object, 0, sizeof(w.object));
    std::memset(w.children, 0, sizeof(w.children));
    std::memset(w.lists, 0, sizeof(w.lists));
    w.faceAt = (seed & 1) ? kMovedFace : kThisFace;
    w.face.Reset<kFace>(100);
    w.decoy.Reset<kFace>(101);
    w.owner.Reset<kOwner>(102);
    w.containerOwner.Reset<kOwner>(103);
    w.ownerInfo.Reset<kInfo>(104);
    w.containerInfo.Reset<kInfo>(105);
    w.world.Reset<kWorld>(106);
    w.levels.Reset<kLevels>(107);
    w.state.Reset<kState>(108);
    w.view.Reset<kView>(109);
    w.cursor.Reset<kIterator>(110);
    w.begin.Reset<kIterator>(111);
    w.end.Reset<kIterator>(112);
    for (unsigned i = 0; i < kChildren; ++i) {
        w.childFaces[i].Reset<kFace>(120 + i);
        w.childAggregates[i].Reset<kAggregate>(130 + i);
    }
    for (unsigned i = 0; i < kNodes; ++i) {
        w.nodes[i].Reset<kNode>(140 + i);
        w.shapeRefs[i].Reset<kShapeRef>(150 + i);
    }
    for (unsigned i = 0; i < kLists; ++i) {
        w.listBases[i].Reset<kExtension>(160 + i);
        w.listFaces[i].Reset<kList>(170 + i);
    }
    for (unsigned i = 0; i < kShapes; ++i) w.shapes[i].Reset<kShape>(180 + i);
    cells.Set(kWorldDbCell, drawfx::P(&w.world));
    cells.Set(kLevelsCell, drawfx::P(&w.levels));
    cells.Set(kStateCell, drawfx::P(&w.state));
    cells.Set(kViewCell, drawfx::P(&w.view));
}

constexpr uint32_t kMoveTypes[] = {8, 0x10008, 9, 0x9c, 0xffff0008u};
constexpr uint32_t kSceneFlags[] = {0x40, 0x4000, 0xbf, 0x140, 0};
constexpr int32_t kLevelWords[] = {0, 1, 2, -1, -2, 4};

void FillOwner(std::mt19937 &rng, Fake &o, Fake &info)
{
    o.value[0] = kMoveTypes[rng() % 5];
    o.value[1] = kSceneFlags[rng() % 5];
    o.value[2] = Word(rng);
    o.value[3] = std::bit_cast<uint32_t>(Finite(rng));
    o.value[4] = std::bit_cast<uint32_t>(Finite(rng));
    o.value[5] = uint32_t(kLevelWords[rng() % 6]);
    o.On(13, Attribute);
    o.On(42, DefinitionKey);
    o.Returns(61, rng() % 4 ? drawfx::P(&info) : 0u);
    o.Returns(98, rng() % 2 ? 2u : rng() % 2 ? 0x102u : 8u);
    o.Returns(124, ByteWord(rng, rng() % 2 ? 0u : AnyBool(rng)));
    info.Returns(28, rng() % 2 ? kTreeBoundId : rng() % 2 ? kTreeBoundId ^ 0x100u : Word(rng));
}

void Fill(std::mt19937 &rng)
{
    World &w = gw;
    Object &o = w.object;
    for (uint32_t at = 8; at < kObjectSize; at += 4) At32<uint32_t>(o, at) = Word(rng);
    o.vbtable[0] = -4;
    o.vbtable[1] = int32_t(kAggregateFace) - 4;
    o.vbtable[2] = int32_t(w.faceAt) - 4;
    At32<const int32_t *>(o, 4) = o.vbtable;
    w.face.Embed(o.bytes + w.faceAt);
    if (w.faceAt != kThisFace) w.decoy.Embed(o.bytes + kThisFace);
    static const uint8_t kFlags[] = {0, 1, 2, 0x80};
    At32<uint8_t>(o, 0x82) = kFlags[rng() % 4];
    At32<void *>(o, 0x88) = rng() % 4 ? static_cast<void *>(&w.owner) : nullptr;

    // the object's face
    w.face.Returns(52, ByteWord(rng, AnyBool(rng)));
    w.face.On(41, ChildrenOf);
    w.face.Returns(120, rng() % 4 ? drawfx::P(&w.owner) : 0u);
    w.decoy.Returns(52, ByteWord(rng, AnyBool(rng)));
    w.firstChild = rng() % 5 ? int(rng() % kNodes) : -1;
    w.childBeginMoved = rng() % 4 == 0;

    // the children
    for (unsigned i = 0; i < kChildren; ++i) {
        Object &c = w.children[i];
        for (uint32_t at = 8; at < kObjectSize; at += 4) At32<uint32_t>(c, at) = Word(rng);
        c.faceVbtable[0] = -4;
        c.faceVbtable[1] = int32_t(kAggregateFace) - int32_t(kThisFace + 4);
        At32<const int32_t *>(c, kThisFace + 4) = c.faceVbtable;
        w.childFaces[i].Embed(c.bytes + kThisFace);
        w.childAggregates[i].Embed(c.bytes + kAggregateFace);
        w.childFaces[i].Returns(120, rng() % 5 ? drawfx::P(&w.containerOwner) : 0u);
        w.childFaces[i].On(44, MakeIterator);
    }

    // the data lists: a chain over a planted order of some of them (no cycle), each a list or not
    unsigned order[kLists] = {0, 1, 2, 3};
    std::shuffle(order, order + kLists, rng);
    const unsigned chained = 1 + rng() % kLists;
    for (unsigned k = 0; k < kLists; ++k) {
        ListBuffer &b = w.lists[k];
        b.vbtable[0] = -4;
        b.vbtable[1] = 4;
        b.vbptr = b.vbtable;
        w.listFaces[k].Embed(&b.face);
        w.listBases[k].Embed(&b.base);
        Fake &base = w.listBases[k];
        base.value[0] = rng() % 4 != 0;
        base.value[1] = 0;
        base.value[2] = ByteWord(rng, rng() % 3 ? 1u : uint32_t(rng() % 255 + 1));
        base.value[3] = Word(rng) & ~0xffu;
        base.On(0, ListQuery);
        base.On(20, ListNext);
        Fake &face = w.listFaces[k];
        face.value[0] = rng() % 3 ? rng() % 2 : rng() % 5; // "cutoutSubset" and "objectCutout" most often
        face.value[1] = rng() % 4;
        face.On(12, ListName);
        face.On(22, ItemName);
    }
    for (unsigned k = 0; k + 1 < chained; ++k) w.listBases[order[k]].value[1] = order[k + 1] + 1;

    // the nodes and their shape refs
    for (unsigned i = 0; i < kNodes; ++i) {
        Fake &n = w.nodes[i];
        n.AddFace(kShapeRefIid, w.shapeRefs[i]);
        n.value[3] = rng() % 4 ? order[rng() % chained] + 1 : 0u;
        n.value[4] = rng() % 4;
        n.value[5] = Word(rng);
        n.value[6] = i + 1 < kNodes && rng() % 3 ? i + 2 + rng() % (kNodes - i - 1) : 0u;
        n.On(20, FirstExtension);
        n.On(34, ParentOf);
        n.On(48, TestFlag);
        n.On(53, LocalTransform);
        w.shapeRefs[i].On(93, ShapesOf);
        w.shapeCount[i] = rng() % (kShapesPerRef + 1);
        w.shapeCurrentMoved[i] = rng() % 3 == 0;
        for (unsigned k = 0; k <= kShapesPerRef; ++k)
            w.shapeLists[i][k] = k < w.shapeCount[i] ? static_cast<void *>(&w.shapes[rng() % kShapes]) : nullptr;
    }
    for (unsigned i = 0; i < kShapes; ++i) {
        w.shapes[i].value[0] = rng() % 4;
        w.shapes[i].On(53, MaterialOf);
    }
    w.iterCount = rng() % 5;
    for (unsigned k = 0; k < kNodes; ++k) w.iterNodes[k] = rng() % kNodes;
    w.cursor.value[0] = Word(rng);
    w.cursor.On(4, IteratorAtEnd);
    w.cursor.On(5, IteratorGet);
    w.cursor.On(6, IteratorNext);
    for (float &f : w.local) f = Finite(rng);

    // owners and services
    FillOwner(rng, w.owner, w.ownerInfo);
    FillOwner(rng, w.containerOwner, w.containerInfo);
    w.world.value[0] = Word(rng);
    w.world.value[1] = Word(rng);
    w.world.On(69, InWorld);
    w.levels.value[0] = Word(rng);
    w.levels.value[1] = Word(rng);
    w.levels.On(22, LevelShown);
    static const uint32_t kStates[] = {0, 1, 0x100};
    w.state.Returns(86, kStates[rng() % 3]);
    static const uint32_t kViews[] = {1, 0, 2, 0x101};
    w.view.Returns(23, kViews[rng() % 4]);

    // stand-ins
    w.found = rng() % 4 ? int(rng() % kNodes) : -1;
    w.nearest = rng() % 5 ? int(rng() % kChildren) : -1;
    w.ground = double(Finite(rng)) + (rng() % 2 ? 1.0 / 3.0 : 0.0);
    w.flag4b = ByteWord(rng, rng() % 2 ? AnyBool(rng) : 0u);
    w.point[0] = std::bit_cast<uint32_t>(Finite(rng));
    w.point[1] = std::bit_cast<uint32_t>(Finite(rng));
    w.point[2] = uint32_t(kLevelWords[rng() % 6]);
}

void NoteWorld()
{
    World &w = gw;
    drawfx::Call c;
    c.note = "counts";
    for (const Fake *f : {&w.face, &w.decoy, &w.owner, &w.containerOwner, &w.cursor, &w.begin, &w.end})
        c.words.push_back(uint32_t(f->refs));
    for (const Fake &f : w.childAggregates) c.words.push_back(uint32_t(f.refs));
    for (const Fake &f : w.nodes) c.words.push_back(uint32_t(f.refs));
    for (const Fake &f : w.shapeRefs) c.words.push_back(uint32_t(f.refs));
    for (const Fake &f : w.listBases) c.words.push_back(uint32_t(f.refs));
    for (const Fake &f : w.listFaces) c.words.push_back(uint32_t(f.refs));
    c.words.push_back(w.iterPos);
    drawfx::gLog.push_back(std::move(c));
    drawfx::Call o;
    o.note = "object";
    for (uint32_t at = 0; at < kObjectSize; at += 4) o.words.push_back(At32<uint32_t>(w.object, at));
    drawfx::gLog.push_back(std::move(o));
}
void NoteName(const char *name)
{
    drawfx::Note("result", drawfx::P(name));
    sgfx::NoteText("result text", name);
}

using ListFn = const char *(__cdecl *)(void *, const char *);
using SubsetFn = const char *(__stdcall *)(void *);
using ApplyFn = void(__stdcall *)(void *, const char *);
using BoundFn = uint8_t(__cdecl *)(void *);
using NameFn = const char *(__fastcall *)(void *, void *);
using CutoutFn = void(__fastcall *)(void *, void *, void *);
using PlaceFn = void(__fastcall *)(void *, void *, void *, const float *, float);
using MoveFn = void(__fastcall *)(void *, void *, const float *, float);
using HangFn = void(__fastcall *)(void *, void *, void *, void *);

difftest::Context *gCtx;
template <class F, class G> F Body(bool original, uint32_t rva, G ours)
{
    return original ? gCtx->Original<F>(rva) : reinterpret_cast<F>(ours);
}

constexpr unsigned kCases = 10;
void RunCase(unsigned which, bool original, std::mt19937 &rng)
{
    World &w = gw;
    Fill(rng);
    void *const object = w.object.bytes;
    void *const node = &w.nodes[rng() % kNodes];
    const float *const point = reinterpret_cast<const float *>(w.point);
    const float height = Finite(rng);
    switch (which) {
    case 0: {
        const char *const name = kListNames[rng() % 5];
        NoteName(Body<ListFn>(original, 0x25b810, &nTSSG::DataListFirstItemName)(node, name));
        break;
    }
    case 1: NoteName(Body<SubsetFn>(original, 0x25f210, &nTSSG::CutoutSubsetName)(node)); break;
    case 2: {
        static const char *const kCutouts[] = {"0", "windowCutout", ""};
        Body<ApplyFn>(original, 0x259dc0, &nTSSG::ApplyCutout)(node, kCutouts[rng() % 3]);
        break;
    }
    case 3: {
        void *const owner = rng() % 4 ? static_cast<void *>(&w.owner) : nullptr;
        drawfx::Note("result", Body<BoundFn>(original, 0x25dd20, &nTSSG::IsTreeBoundObject)(owner));
        break;
    }
    case 4: NoteName(Body<NameFn>(original, 0x25f230, &B::CutoutName)(object, nullptr)); break;
    case 5: Body<CutoutFn>(original, 0x258250, &B::AttachCutout)(object, nullptr, node); break;
    case 6: Body<CutoutFn>(original, 0x264330, &B::DetachCutout)(object, nullptr, node); break;
    case 7: Body<PlaceFn>(original, 0x263bb0, &B::PlacePostTransform)(object, nullptr, node, point, height); break;
    case 8: {
        void *const self = rng() % 6 ? object : nullptr;
        Body<MoveFn>(original, 0x263c70, &B::MovePostTransform)(self, nullptr, point, height);
        break;
    }
    case 9: {
        const bool needsContainer = At32<uint8_t>(w.object, 0x82) && At32<void *>(w.object, 0x88);
        void *const container =
            needsContainer || rng() % 4 ? static_cast<void *>(w.children[rng() % kChildren].bytes + kThisFace) : nullptr;
        Body<HangFn>(original, 0x262580, &B::HangUnderSlotNode)(object, nullptr, node, container);
        break;
    }
    }
    NoteWorld();
}

} // namespace

// Verifies (lane 261126m): DataListFirstItemName 0x25b810, CutoutSubsetName 0x25f210, ApplyCutout 0x259dc0,
// IsTreeBoundObject 0x25dd20, cObject's CutoutName 0x25f230, AttachCutout 0x258250, DetachCutout 0x264330,
// PlacePostTransform 0x263bb0, MovePostTransform 0x263c70, HangUnderSlotNode 0x262580.
DIFF_TEST(SG_ObjectCutout, 0x262580)
{
    gCtx = &ctx;
    shape::StandIn find{0xae7490, &nGZSceneGraph::FindNodeByName, &StandFind};
    shape::StandIn ground{0x7e4680, &worldheights::GroundHeightAt, &StandGround};
    shape::StandIn nearest{0x256d10u, &nGZSceneGraph::NodeInterfaceRef::AssignNearestOfKind, &StandNearest};
    shape::StandIn bound{0xaeb210u, &nGZSceneGraph::SetBoundFlagInTree, &StandBound};
    shape::StandIn flag4b{0x25d8d0u, &nTSSG::HasFlag4bKind93, &StandFlag4b};
    unsigned reached[kCases] = {};
    sgfx::CheckSides(ctx, "cObject cutout", kCases * 300, [&](uint32_t seed, drawfx::Cells &cells) { Build(seed, cells); },
                     [&](bool original, std::mt19937 &rng) {
                         const unsigned which = unsigned(rng() % kCases);
                         if (!original) ++reached[which];
                         RunCase(which, original, rng);
                         ++ctx.cases;
                     });
    for (unsigned i = 0; i < kCases; ++i)
        if (!reached[i]) ctx.Fail("a case was never run");
}
