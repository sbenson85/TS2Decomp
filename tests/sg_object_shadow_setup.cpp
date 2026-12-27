// Differential tests of nTSSG::cObject's shadow and layer setup (primary slot 5), its room-level questions (slots 11 and
// 12) and their helpers (lane 261126s; src/sg/cObjectShadowSetup.h): each body called at its RVA and against ours, on an
// object both sides build alike.
//
// The object is 0x180 bytes of seeded words with the members the bodies read planted: the vbtable (+4, its third word
// aimed at the face fake), the owner (+0x88, ifaces::cTSObject) and the model name (+0xa0, a std::string: short in its
// buffer or long through its pointer). Fakes: the owner and its linked object (cTSObject), the object info
// (TokenObjectInfo), the multi-tile tracker and its hosts (ObjectTracker, ObjectTrackerHost), the wall partitions
// (cPartitionManager), the world DB (cIWorldDB), a tree of scene nodes (the face and its children: one interface with
// the composition-tree, shape-reference and cIObject slots the bodies call), the scene-graph system (cell 0x10cc458) and
// its lighting manager, the node iterators and the model reference (its cIGZUnknown a virtual base). Stand-ins (both
// sides, tests/code_patch.h): GetWallPartitions 0x20de97, GetWorldDB 0x212e61, HasFlag4bKind93 0x25d8d0, SkySampleKey
// 0x3a97d0, GetNodeTag 0xae7900, SetLayersByFlag 0xaeb0e0, GrowByShapeBounds 0xae7d00, NextSkinExtension 0xaea060 and
// ApplyDesignModeMaterials 0x3abf70; the game's new and delete (0x824632, 0x824624, 0x82540f) to ours, for the
// strings the light-tag walk builds. The helpers under test (SubtreeHasShapes, FindHostLevel, QueryInterfaceRef,
// IsNoCeilingDataId), PositionToFloats, PositionToTile, cRZStringHelpers::EndsWith and the filter's constructor and
// destructor are the image's code on the original side and ours on the other. Each case notes the result (the bytes
// every caller reads), the fakes' counts and every word of the object after the call.
//
// Arities (the image's callers and producers): cTSObject 9 FindModelInterface (3), 13 GetAttribute (1), 39
// SetCastsShadow (1), 42 GetDefinitionKey (1), 50 GetLightingOverride (1), 173 SetVerticalExtent (2), the others 0;
// TokenObjectInfo 28 GetDataId (0); ObjectTracker 6 GetHost (0); ObjectTrackerHost 7 GetNextHost (0), 9
// GetAltTilePosition (3); cPartitionManager 80 GetLevelAt (3); cIWorldDB 39 GetPartitions (0), 51 HasAnyFloor (3); the
// node 0 QueryInterface (2), 38 GetNextSibling (0), 42 GetChildren (1, the range's out), 44 MakeIterator44 (3), 48
// TestFlag (1), 83 (0), 98 ShapeCount (0), 111 UpdateRoom (0), 120 GetOwner (0); cITSSGSystem 49 GetLightingManager
// (0); cILightingManager 11 PrepareObjectLighting (1), 15 UpdateObjectStrength (4); cISceneNodeIterator 4 IsEqual (1),
// 5 Get (0), 6 Next (0).
//
// Narrowings (demands beyond what the original handles or determines):
//   FindHostLevel: an object that forwards primitives has the multi-tile face and its tracker a first host (both are
//   used unchecked: ORIGINAL-BUG in the source). SetupShadowAndLayers: an object that casts a shadow has an owner and
//   the owner an object info (likewise). HasAnyFloor's tile: its x, y and level are compared, not its fourth word
//   (PositionToTile does not write it). The tree is a tree (no node under itself).
#include "code_patch.h"
#include "difftest.h"
#include "sgfx.h"

#include "rz/StaticGetters.h"
#include "sg/DesignMode.h"
#include "sg/SGUtilities.h"
#include "sg/cLightingManager.h"
#include "sg/cObjectBones.h"
#include "sg/cObjectShadowSetup.h"
#include "sg/cSkinExtension.h"
#include "world/WorldService.h"

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <new>
#include <random>
#include <string>

namespace {

using drawfx::Fake;
using drawfx::P;
using drawfx::Ret;
using drawfx::Slot;
using S = nTSSG::cObjectShadowSetupBodies;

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
constexpr Slot kQuery{2, Ret::Int, true, "QueryInterface", "ua"};
constexpr Slot kAddRef{0, Ret::Int, true, "AddRef", ""};
constexpr Slot kRelease{0, Ret::Int, true, "Release", ""};

// ifaces::cTSObject (the owner, its linked object).
constexpr At kOwnerAt[] = {
    {0, kQuery},
    {1, kAddRef},
    {2, kRelease},
    {9, {3, Ret::Int, true, "FindModelInterface", "uua"}},
    {13, {1, Ret::Int, true, "GetAttribute", "u"}},
    {39, {1, Ret::Int, true, "SetCastsShadow", "b"}},
    {42, {1, Ret::Int, true, "GetDefinitionKey", "a"}},
    {50, {1, Ret::Int, true, "GetLightingOverride", "a"}},
    {61, {0, Ret::Int, true, "GetObjectInfo", ""}},
    {71, {0, Ret::Int, true, "GetLinkedObject", ""}},
    {72, {0, Ret::Int, true, "HasLinkedObject", ""}},
    {98, {0, Ret::Int, true, "ObjectKind", ""}},
    {104, {0, Ret::Int, true, "ForwardsPrimitives", ""}},
    {173, {2, Ret::Int, true, "SetVerticalExtent", "ff"}},
};
constexpr auto kOwnerSlots = Plain<190>(kOwnerAt);
constexpr drawfx::Iface kOwner{"cTSObject", 190, kOwnerSlots.data(), false, kDeclared};
// TokenObjectInfo: 28 GetDataId.
constexpr At kInfoAt[] = {{28, {0, Ret::Int, true, "GetDataId", ""}}};
constexpr auto kInfoSlots = Plain<30>(kInfoAt);
constexpr drawfx::Iface kInfo{"TokenObjectInfo", 30, kInfoSlots.data(), false, kDeclared};
// ObjectTracker: 6 GetHost.
constexpr At kTrackerAt[] = {{1, kAddRef}, {2, kRelease}, {6, {0, Ret::Int, true, "GetHost", ""}}};
constexpr auto kTrackerSlots = Plain<8>(kTrackerAt);
constexpr drawfx::Iface kTracker{"ObjectTracker", 8, kTrackerSlots.data(), false, kDeclared};
// ObjectTrackerHost: 7 GetNextHost, 9 GetAltTilePosition (y, x, level outs).
constexpr At kHostAt[] = {{1, kAddRef},
                          {2, kRelease},
                          {7, {0, Ret::Int, true, "GetNextHost", ""}},
                          {9, {3, Ret::Int, true, "GetAltTilePosition", "aaa"}}};
constexpr auto kHostSlots = Plain<10>(kHostAt);
constexpr drawfx::Iface kHost{"ObjectTrackerHost", 10, kHostSlots.data(), false, kDeclared};
// The wall partitions: 80 GetLevelAt (position, two words).
constexpr At kPartitionsAt[] = {{80, {3, Ret::Int, true, "GetLevelAt", "F3uu"}}};
constexpr auto kPartitionsSlots = Plain<88>(kPartitionsAt);
constexpr drawfx::Iface kPartitions{"cPartitionManager", 88, kPartitionsSlots.data(), false, kDeclared};
// nTSWorld::cIWorldDB: 39 GetPartitions, 51 HasAnyFloor (tile, mask, check visible).
constexpr At kWorldAt[] = {{39, {0, Ret::Int, true, "GetPartitions", ""}},
                           {51, {3, Ret::Int, true, "HasAnyFloor", "W3bb"}}};
constexpr auto kWorldSlots = Plain<56>(kWorldAt);
constexpr drawfx::Iface kWorld{"cIWorldDB", 56, kWorldSlots.data(), false, kDeclared};
// A scene node: the composition-tree slots (38, 42, 48), the shape reference's (98) and the object face's (44, 83, 111,
// 120).
constexpr At kNodeAt[] = {
    {0, kQuery},
    {1, kAddRef},
    {2, kRelease},
    {38, {0, Ret::Int, true, "GetNextSibling", ""}},
    {42, {1, Ret::Int, true, "GetChildren", "a"}},
    {44, {3, Ret::Int, true, "MakeIterator44", "aua"}},
    {48, {1, Ret::Int, true, "TestFlag", "u"}},
    {83, {0, Ret::Int, true, "UpdateLayerTags", ""}},
    {98, {0, Ret::Int, true, "ShapeCount", ""}},
    {111, {0, Ret::Int, true, "UpdateRoom", ""}},
    {120, {0, Ret::Int, true, "GetOwner", ""}},
};
constexpr auto kNodeSlots = Plain<124>(kNodeAt);
constexpr drawfx::Iface kNode{"cSceneNode", 124, kNodeSlots.data(), false, kDeclared};
// cITSSGSystem: 49 GetLightingManager.
constexpr At kSystemAt[] = {{49, {0, Ret::Int, true, "GetLightingManager", ""}}};
constexpr auto kSystemSlots = Plain<60>(kSystemAt);
constexpr drawfx::Iface kSystem{"cITSSGSystem", 60, kSystemSlots.data(), false, kDeclared};
// cILightingManager: 11 PrepareObjectLighting, 15 UpdateObjectStrength (object, name, strength, unused).
constexpr At kLightingAt[] = {{11, {1, Ret::Int, true, "PrepareObjectLighting", "a"}},
                              {15, {4, Ret::Int, true, "UpdateObjectStrength", "aafu"}}};
constexpr auto kLightingSlots = Plain<20>(kLightingAt);
constexpr drawfx::Iface kLighting{"cILightingManager", 20, kLightingSlots.data(), false, kDeclared};
// cISceneNodeIterator: 4 IsEqual, 5 Get, 6 Next.
constexpr At kIteratorAt[] = {{1, kAddRef},
                              {2, kRelease},
                              {4, {1, Ret::Int, true, "IsEqual", "a"}},
                              {5, {0, Ret::Int, true, "Get", ""}},
                              {6, {0, Ret::Int, true, "Next", ""}}};
constexpr auto kIteratorSlots = Plain<8>(kIteratorAt);
constexpr drawfx::Iface kIterator{"cISceneNodeIterator", 8, kIteratorSlots.data(), false, kDeclared};
// cIGZUnknown (the model reference's virtual base, the skin extensions, the graph owner).
constexpr At kUnknownAt[] = {{0, kQuery}, {1, kAddRef}, {2, kRelease}};
constexpr auto kUnknownSlots = Plain<3>(kUnknownAt);
constexpr drawfx::Iface kUnknown{"cIGZUnknown", 3, kUnknownSlots.data(), false, kDeclared};

// ---- the world ----
constexpr uint32_t kObjectSize = 0x180;
constexpr uint32_t kVbptr = 4, kCastsShadow = 0x7d, kOwnerAt88 = 0x88, kName = 0xa0;
constexpr uint32_t kSystemCell = 0x10cc458;
constexpr uint32_t kMultiTileIid = 0x5a6216f6, kShapeRefIid = 0x53d200a;
constexpr unsigned kNodes = 7, kHosts = 3, kItems = 4, kExtensions = 3, kAnswers = 4;

struct alignas(16) Object {
    uint8_t bytes[kObjectSize];
};

// The model reference FindModelInterface hands out: a word, then its vbptr (vbtable[1] the offset of its cIGZUnknown).
struct Model {
    uint32_t word;
    const int32_t *vbptr;
    uint32_t pad[2];
};

struct World {
    Object object;
    int32_t vbtable[3];
    Model model;
    int32_t modelVbtable[2];
    char longName[40];
    float altPosition[4];
    float box[6];
    Fake owner, linked, info, tracker, hosts[kHosts], partitions, world, nodes[kNodes], endNode, system, lighting;
    Fake iterators[3], items[kItems], shapeRefs[kItems], extensions[kExtensions], graphOwner, modelBase, queried;
    uint32_t endMarker;
    uint32_t kinds[6];
    unsigned kindCalls, levelCalls, iteratorAt, iteratorEnd;
    uint32_t levelAnswers[kAnswers];
    uint32_t flag4b;
    unsigned extensionCount;
};
World gw;

template <class T> T &At32(Object &o, uint32_t offset) { return *reinterpret_cast<T *>(o.bytes + offset); }
uint32_t Word(std::mt19937 &rng) { return uint32_t(rng()); }
// A byte answer with other bits set above it (the callers read al).
uint32_t ByteWord(std::mt19937 &rng, uint32_t low) { return (Word(rng) & 0xffffff00u) | (low & 0xff); }
uint32_t AnyBool(std::mt19937 &rng) { return rng() % 3 == 0 ? 0u : rng() % 2 ? 1u : uint32_t(rng() % 255 + 1); }
// A 16-bit answer with other bits set above it (GetLevelAt's and GetAttribute's callers read ax).
uint32_t ShortWord(std::mt19937 &rng, uint32_t low) { return (Word(rng) & 0xffff0000u) | (low & 0xffff); }
float Finite(std::mt19937 &rng)
{
    switch (rng() % 5) {
    case 0: return 0.0f;
    case 1: return -0.0f;
    case 2: return float(int(rng() % 2001) - 1000) * 0.125f;
    default: return (float(rng() % 2000001) - 1000000.0f) / 999.983f;
    }
}
uint32_t Pick(std::mt19937 &rng, const uint32_t *list, size_t n) { return list[rng() % n]; }
// A level as the 16-bit answers come: none (0), unknown (0xffff), a few levels, anything.
uint32_t LevelWord(std::mt19937 &rng)
{
    static const uint32_t kLevels[] = {0, 0, 0xffff, 1, 2, 3, 0xfffe, 0x8000};
    return ShortWord(rng, rng() % 6 ? Pick(rng, kLevels, std::size(kLevels)) : Word(rng));
}

// ---- fake handlers ----
uint32_t KindInTurn(Fake &, const uint32_t *)
{
    const unsigned at = gw.kindCalls < 6 ? gw.kindCalls : 5;
    ++gw.kindCalls;
    return gw.kinds[at];
}
// GetAttribute: value[4] for 0x3b, value[5] for 0x62, value[6] otherwise.
uint32_t Attribute(Fake &self, const uint32_t *args)
{
    return args[0] == 0x3b ? self.value[4] : args[0] == 0x62 ? self.value[5] : self.value[6];
}
// GetDefinitionKey (out): the position (value[0..2]) written to the out; the out answered, or, while value[3] is set,
// another buffer holding another position (the bodies use the out).
uint32_t Position(Fake &self, const uint32_t *args)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(args[0])), self.value, 12);
    return self.value[3] ? P(gw.altPosition) : args[0];
}
// FindModelInterface: value[0] the reference written (0 none, 1 the model, 2 left as it was), value[1] the answer.
uint32_t ModelInterface(Fake &self, const uint32_t *args)
{
    auto *const out = reinterpret_cast<void **>(uintptr_t(args[2]));
    drawfx::Note("model out before", P(*out));
    if (self.value[0] == 0) *out = nullptr;
    else if (self.value[0] == 1) *out = &gw.model;
    return self.value[1];
}
uint32_t LevelAt(Fake &, const uint32_t *)
{
    const unsigned at = gw.levelCalls < kAnswers ? gw.levelCalls : kAnswers - 1;
    ++gw.levelCalls;
    return gw.levelAnswers[at];
}
uint32_t AltTilePosition(Fake &self, const uint32_t *args)
{
    for (unsigned i = 0; i < 3; ++i) *reinterpret_cast<int32_t *>(uintptr_t(args[i])) = int32_t(self.value[i]);
    return 0;
}
// The node's flags: value[2] for flag 4, value[3] for 0xf, value[4] for any other.
uint32_t TestFlag(Fake &self, const uint32_t *args)
{
    return args[0] == 4 ? self.value[2] : args[0] == 0xf ? self.value[3] : self.value[4];
}
// GetChildren (the range's out): {first child, first child, end marker}; value[0] the first child (or the marker).
uint32_t Children(Fake &self, const uint32_t *args)
{
    auto *const out = reinterpret_cast<uint32_t *>(uintptr_t(args[0]));
    out[0] = out[1] = self.value[0];
    out[2] = gw.endMarker;
    return args[0];
}
// MakeIterator44 (range out, word, filter): the cursor, begin and end iterators; the filter's words noted.
uint32_t MakeIterator(Fake &, const uint32_t *args)
{
    const auto *const filter = reinterpret_cast<const uint32_t *>(uintptr_t(args[2]));
    drawfx::Note("filter", {filter[0], filter[1], filter[2]});
    auto *const out = reinterpret_cast<uint32_t *>(uintptr_t(args[0]));
    for (unsigned i = 0; i < 3; ++i) out[i] = P(&gw.iterators[i]);
    return args[0];
}
uint32_t IteratorEqual(Fake &self, const uint32_t *)
{
    return (self.value[0] & 0xffffff00u) | (gw.iteratorAt >= gw.iteratorEnd ? 1u : 0u);
}
uint32_t IteratorGet(Fake &, const uint32_t *) { return P(&gw.items[gw.iteratorAt % kItems]); }
uint32_t IteratorNext(Fake &, const uint32_t *)
{
    ++gw.iteratorAt;
    return 0;
}
// UpdateObjectStrength: the name's vtable word and text (a cRZString: its std::string at +4).
uint32_t ObjectStrength(Fake &, const uint32_t *args)
{
    const auto *const name = reinterpret_cast<const uint8_t *>(uintptr_t(args[1]));
    const auto *const text = reinterpret_cast<const std::string *>(name + 4);
    drawfx::Call c;
    c.note = "strength name";
    c.words = {*reinterpret_cast<const uint32_t *>(name), uint32_t(text->size()),
               *reinterpret_cast<const uint32_t *>(name + 0x1c)};
    c.text = *text + '\x1f';
    drawfx::gLog.push_back(std::move(c));
    return 0;
}

// ---- stand-ins (both sides) ----
void *__cdecl StandPartitions()
{
    drawfx::Note("partitions", 0);
    return &gw.partitions;
}
void *__cdecl StandWorldDB()
{
    drawfx::Note("world", 0);
    return &gw.world;
}
uint32_t __cdecl StandFlag4b(void *object)
{
    drawfx::Note("HasFlag4bKind93", P(object));
    return gw.flag4b;
}
int32_t __cdecl StandSkySampleKey(int32_t sample)
{
    drawfx::Note("SkySampleKey", uint32_t(sample));
    return sample * 7 + 0x1234;
}
const char *const kTags[] = {nullptr,          "lamp_designmodelight", "LAMP_DesignModeLight", "_designmodelight",
                             "designmodelight", "x_designmodelightx",   "",                     "a_designmodelight2",
                             "b_designmodelighT"};
const char *__cdecl StandNodeTag(void *node)
{
    drawfx::Note("GetNodeTag", P(node));
    if (!node) return nullptr;
    return kTags[static_cast<Fake *>(node)->value[0] % std::size(kTags)];
}
void __cdecl StandSetLayers(void *node, uint32_t bit, const char *add, const char *remove, int32_t skip)
{
    drawfx::Call c;
    c.note = "SetLayersByFlag";
    c.words = {P(node), bit, P(remove), uint32_t(skip)};
    c.text = std::string(add ? add : "(null)") + '\x1f';
    drawfx::gLog.push_back(std::move(c));
}
void __cdecl StandGrow(float *box, int32_t skip, void *frame, void *node)
{
    uint32_t w[6];
    std::memcpy(w, box, sizeof w);
    drawfx::Note("GrowByShapeBounds", {w[0], w[1], w[2], w[3], w[4], w[5], uint32_t(skip), P(frame), P(node)});
    std::memcpy(box, gw.box, sizeof gw.box);
}
void *__cdecl StandNextSkin(void *node, void *previous)
{
    drawfx::Note("NextSkinExtension", {P(node), P(previous)});
    if (!previous) return gw.extensionCount ? &gw.extensions[0] : nullptr;
    for (unsigned i = 0; i + 1 < gw.extensionCount; ++i)
        if (previous == &gw.extensions[i]) return &gw.extensions[i + 1];
    return nullptr;
}
void __cdecl StandDesignMaterials(void *container, void *object)
{
    drawfx::Note("ApplyDesignModeMaterials", {P(container), P(object)});
}
void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

void Build(uint32_t, drawfx::Cells &cells)
{
    World &w = gw;
    std::memset(&w.object, 0, sizeof(w.object));
    w.owner.Reset<kOwner>(100);
    w.linked.Reset<kOwner>(101);
    w.info.Reset<kInfo>(102);
    w.tracker.Reset<kTracker>(103);
    for (unsigned i = 0; i < kHosts; ++i) w.hosts[i].Reset<kHost>(110 + i);
    w.partitions.Reset<kPartitions>(104);
    w.world.Reset<kWorld>(105);
    for (unsigned i = 0; i < kNodes; ++i) w.nodes[i].Reset<kNode>(120 + i);
    w.endNode.Reset<kNode>(130);
    w.system.Reset<kSystem>(106);
    w.lighting.Reset<kLighting>(107);
    for (unsigned i = 0; i < 3; ++i) w.iterators[i].Reset<kIterator>(140 + i);
    for (unsigned i = 0; i < kItems; ++i) w.items[i].Reset<kNode>(150 + i);
    for (unsigned i = 0; i < kItems; ++i) w.shapeRefs[i].Reset<kNode>(160 + i);
    for (unsigned i = 0; i < kExtensions; ++i) w.extensions[i].Reset<kUnknown>(170 + i);
    w.graphOwner.Reset<kUnknown>(108);
    w.modelBase.Reset<kUnknown>(109);
    w.queried.Reset<kNode>(180);
    cells.Set(kSystemCell, P(&w.system));
}

// The tree under nodes[0]: each other node a child of an earlier one, in index order; the end marker null or a node of
// its own; flags, shape counts and siblings seeded.
void BuildTree(std::mt19937 &rng)
{
    World &w = gw;
    w.endMarker = rng() % 2 ? 0u : P(&w.endNode);
    const unsigned count = 1 + rng() % kNodes;
    int last[kNodes];
    for (unsigned i = 0; i < kNodes; ++i) {
        Fake &n = w.nodes[i];
        n.value[0] = w.endMarker;
        n.Returns(38, w.endMarker);
        n.On(42, Children);
        n.On(48, TestFlag);
        n.value[2] = ByteWord(rng, rng() % 2 ? AnyBool(rng) : 0u);
        n.value[3] = ByteWord(rng, rng() % 3 ? 0u : AnyBool(rng));
        n.value[4] = Word(rng);
        static const uint32_t kCounts[] = {0, 0, 1, 2, 0xffffffffu, 0x80000000u, 0x7fffffffu};
        n.Returns(98, rng() % 6 ? Pick(rng, kCounts, std::size(kCounts)) : Word(rng));
        last[i] = -1;
    }
    for (unsigned i = 1; i < count; ++i) {
        const unsigned parent = rng() % i;
        if (last[parent] < 0) w.nodes[parent].value[0] = P(&w.nodes[i]);
        else w.nodes[last[parent]].Returns(38, P(&w.nodes[i]));
        last[parent] = int(i);
    }
}

// The tracker and its hosts: 1..3 hosts (narrowing: at least one), each with a tile position.
void BuildHosts(std::mt19937 &rng)
{
    World &w = gw;
    const unsigned count = 1 + rng() % kHosts;
    w.tracker.Returns(6, P(&w.hosts[0]));
    for (unsigned i = 0; i < kHosts; ++i) {
        Fake &h = w.hosts[i];
        h.Returns(7, i + 1 < count ? P(&w.hosts[i + 1]) : 0u);
        h.On(9, AltTilePosition);
        for (unsigned k = 0; k < 2; ++k) h.value[k] = rng() % 4 ? uint32_t(int(rng() % 129) - 64) : Word(rng) & 0x7fff;
        h.value[2] = rng() % 4 ? rng() % 6 : Word(rng) % 0x40;
    }
}

void PlantLevels(std::mt19937 &rng, uint32_t base)
{
    World &w = gw;
    w.levelCalls = 0;
    w.partitions.On(80, LevelAt);
    for (uint32_t &a : w.levelAnswers) a = rng() % 3 ? LevelWord(rng) : ShortWord(rng, base);
}

void PlantPosition(std::mt19937 &rng, Fake &owner)
{
    owner.On(42, Position);
    owner.value[0] = std::bit_cast<uint32_t>(Finite(rng));
    owner.value[1] = std::bit_cast<uint32_t>(Finite(rng));
    static const uint32_t kLevels[] = {0, 1, 2, 3, 5, 0xffffffffu, 0x7fffffffu, 0x80000000u};
    owner.value[2] = rng() % 5 ? Pick(rng, kLevels, std::size(kLevels)) : Word(rng);
    owner.value[3] = rng() % 3 == 0;
    for (float &f : gw.altPosition) f = Finite(rng);
}

// The multi-tile object FindHostLevel walks (the linked object, or the object under test).
void PlantMultiTile(std::mt19937 &rng, Fake &object)
{
    object.Returns(104, ByteWord(rng, rng() % 3 ? AnyBool(rng) : 0u));
    object.AddFace(kMultiTileIid, gw.tracker);
    BuildHosts(rng);
}

void FillObject(std::mt19937 &rng)
{
    World &w = gw;
    Object &o = w.object;
    for (uint32_t at = 0; at < kObjectSize; at += 4) At32<uint32_t>(o, at) = Word(rng);
    // The vbtable: its third word aims the face at nodes[0].
    w.vbtable[0] = -4;
    w.vbtable[1] = int32_t(Word(rng));
    w.vbtable[2] = int32_t(P(&w.nodes[0]) - P(o.bytes + kVbptr));
    At32<const int32_t *>(o, kVbptr) = w.vbtable;
    At32<void *>(o, kOwnerAt88) = rng() % 8 ? static_cast<void *>(&w.owner) : nullptr;
}

const char *const kNames[] = {"nullModel", "NULLMODEL", "nullmodel", "nullModel2", "nullMode", "", "chair",
                              "nullModel_with_a_long_name", "a_long_model_name_for_the_pointer"};
// The model name: a std::string as MSVC lays it out (the text in its 16-byte buffer below 16 characters, else through
// its pointer; then size and capacity).
void PlantName(std::mt19937 &rng)
{
    World &w = gw;
    const char *const name = kNames[rng() % std::size(kNames)];
    const size_t n = std::strlen(name);
    uint8_t *const s = w.object.bytes + kName;
    if (n < 16) {
        std::memset(s, 0, 16);
        std::memcpy(s, name, n + 1);
        *reinterpret_cast<uint32_t *>(s + 0x14) = 15;
    } else {
        std::memcpy(w.longName, name, n + 1);
        *reinterpret_cast<char **>(s) = w.longName;
        *reinterpret_cast<uint32_t *>(s + 0x14) = uint32_t(n + rng() % 3);
    }
    *reinterpret_cast<uint32_t *>(s + 0x10) = uint32_t(n);
}

void NoteObject(const char *label, Object &o)
{
    drawfx::Call c;
    c.note = label;
    for (uint32_t at = 0; at < kObjectSize; at += 4) c.words.push_back(At32<uint32_t>(o, at));
    drawfx::gLog.push_back(std::move(c));
}

void NoteRefs()
{
    World &w = gw;
    drawfx::Note("refs", {uint32_t(w.owner.refs), uint32_t(w.linked.refs), uint32_t(w.tracker.refs),
                          uint32_t(w.hosts[0].refs), uint32_t(w.hosts[1].refs), uint32_t(w.hosts[2].refs),
                          uint32_t(w.modelBase.refs), uint32_t(w.queried.refs)});
    drawfx::Call c;
    c.note = "node refs";
    for (const Fake &f : w.iterators) c.words.push_back(uint32_t(f.refs));
    for (const Fake &f : w.items) c.words.push_back(uint32_t(f.refs));
    for (const Fake &f : w.shapeRefs) c.words.push_back(uint32_t(f.refs));
    for (const Fake &f : w.nodes) c.words.push_back(uint32_t(f.refs));
    drawfx::gLog.push_back(std::move(c));
}

constexpr uint32_t kDataIds[] = {0xf37e5ae0, 0xecbbdc6f, 0xf37e5ae1, 0xf37e5adf, 0xecbbdc6e, 0xecbbdc70,
                                 0x50779140, 0x50779141, 0x0cbbe10e, 0x0cbbe10f, 0x109d91a1, 0x109d91a0, 0};
constexpr uint32_t kSetupKinds[] = {2, 8, 9, 10, 11, 12, 7, 13, 1, 0, 0x102, 0xffffffffu};

using C1 = uint32_t(__cdecl *)(uint32_t);
using CQuery = void **(__cdecl *)(void **, void *, uint32_t, uint32_t);
using CNode = uint32_t(__cdecl *)(void *);
using CHost = uint32_t(__cdecl *)(void *, uint32_t, const float *);
using T1 = uint32_t(__fastcall *)(void *, void *, uint32_t);
using T2 = uint32_t(__fastcall *)(void *, void *, uint32_t, int32_t);

difftest::Context *gCtx;
template <class F, class G> F Body(bool original, uint32_t rva, G ours)
{
    return original ? gCtx->Original<F>(rva) : reinterpret_cast<F>(ours);
}

void RunIsNoCeiling(bool original, std::mt19937 &rng)
{
    const uint32_t id = rng() % 4 ? Pick(rng, kDataIds, std::size(kDataIds)) : Word(rng);
    drawfx::Note("result", Body<C1>(original, 0x25dcf0, &nTSSG::IsNoCeilingDataId)(id) & 0xff);
}

void RunQueryRef(bool original, std::mt19937 &rng)
{
    World &w = gw;
    if (rng() % 3) w.queried.AddFace(kShapeRefIid, w.items[0]);
    w.queried.Returns(0, Word(rng));
    void *out = reinterpret_cast<void *>(uintptr_t(Word(rng)));
    const uint32_t iid = rng() % 4 ? kShapeRefIid : Word(rng);
    void **const result = Body<CQuery>(original, 0x1d4ab0, &nTSSG::QueryInterfaceRef)(&out, &w.queried, iid, Word(rng));
    drawfx::Note("result", {uint32_t(result == &out), P(out), uint32_t(w.items[0].refs)});
}

void RunSubtree(bool original, std::mt19937 &rng)
{
    BuildTree(rng);
    drawfx::Note("result", Body<CNode>(original, 0x259b00, &nTSSG::SubtreeHasShapes)(&gw.nodes[0]) & 0xff);
}

void RunHostLevel(bool original, std::mt19937 &rng)
{
    World &w = gw;
    PlantMultiTile(rng, w.linked);
    const uint32_t base = rng() % 2 ? LevelWord(rng) : Word(rng);
    PlantLevels(rng, base);
    float position[3] = {Finite(rng), Finite(rng), std::bit_cast<float>(uint32_t(rng() % 6))};
    if (rng() % 4 == 0) position[2] = Finite(rng);
    const uint32_t result = Body<CHost>(original, 0x25b560, &nTSSG::FindHostLevel)(&w.linked, base, position);
    drawfx::Note("result", result & 0xffff);
}

void RunSkySample(bool original, std::mt19937 &rng)
{
    World &w = gw;
    FillObject(rng);
    Fake &owner = w.owner;
    static const uint32_t kKinds[] = {2, 2, 2, 1, 3, 0x102, 0};
    owner.Returns(98, Pick(rng, kKinds, std::size(kKinds)));
    owner.Returns(72, ByteWord(rng, rng() % 4 ? AnyBool(rng) : 0u));
    owner.Returns(71, P(&w.linked));
    w.flag4b = ByteWord(rng, rng() % 4 ? AnyBool(rng) : 0u);
    w.linked.On(9, ModelInterface);
    w.linked.value[0] = rng() % 5 ? 1u : rng() % 3;
    w.linked.value[1] = ByteWord(rng, rng() % 4 ? AnyBool(rng) : 0u);
    w.model.word = Word(rng);
    w.model.vbptr = w.modelVbtable;
    w.modelVbtable[0] = 0;
    w.modelVbtable[1] = int32_t(P(&w.modelBase) - P(&w.model.vbptr));
    PlantMultiTile(rng, w.linked);
    PlantPosition(rng, owner);
    PlantLevels(rng, 0);
    // Often the case the random answers rarely give: no room at the object, and its host's level unknown.
    if (rng() % 3 == 0) {
        w.levelAnswers[0] = ShortWord(rng, 0);
        w.levelAnswers[1] = ShortWord(rng, 0xffff);
    }
    int32_t out = int32_t(Word(rng));
    const uint32_t result = Body<T1>(original, 0x264690, &S::GetSkySampleKey)(w.object.bytes, nullptr,
                                                                             reinterpret_cast<uint32_t>(&out));
    drawfx::Note("result", {result & 0xff, uint32_t(out)});
    NoteObject("object", w.object);
}

void RunCeiling(bool original, std::mt19937 &rng)
{
    World &w = gw;
    FillObject(rng);
    Fake &owner = w.owner;
    // The kinds: mostly one kind for all six questions, sometimes a different answer each time.
    w.kindCalls = 0;
    const uint32_t kind = rng() % 3 ? Pick(rng, kSetupKinds + 6, std::size(kSetupKinds) - 6)
                                    : Pick(rng, kSetupKinds, std::size(kSetupKinds));
    for (uint32_t &k : w.kinds) k = rng() % 6 ? kind : Pick(rng, kSetupKinds, std::size(kSetupKinds));
    owner.On(98, KindInTurn);
    owner.On(13, Attribute);
    owner.value[4] = ShortWord(rng, rng() % 4 ? Word(rng) % 10 : 8);
    owner.value[5] = ShortWord(rng, rng() % 2 ? Word(rng) & ~3u : Word(rng));
    owner.value[6] = Word(rng);
    owner.Returns(61, rng() % 5 ? P(&w.info) : 0u);
    w.info.Returns(28, rng() % 3 ? Pick(rng, kDataIds, std::size(kDataIds)) : Word(rng));
    w.world.Returns(39, P(&w.partitions));
    w.world.Returns(51, ByteWord(rng, rng() % 2 ? AnyBool(rng) : 0u));
    PlantPosition(rng, owner);
    PlantLevels(rng, 0);
    const int32_t level = int32_t(owner.value[2]);
    int32_t limit;
    switch (rng() % 5) {
    case 0: limit = level; break;
    case 1: limit = level + 1; break;
    case 2: limit = level - 1; break;
    case 3: limit = level + 2 + int32_t(rng() % 4); break;
    default: limit = int32_t(Word(rng)); break;
    }
    const uint32_t enable = ByteWord(rng, rng() % 5 ? AnyBool(rng) | 1u : 0u);
    const uint32_t result = Body<T2>(original, 0x266cd0, &S::HasCeilingAbove)(w.object.bytes, nullptr, enable, limit);
    drawfx::Note("result", result & 0xff);
    NoteObject("object", w.object);
}

void RunSetup(bool original, std::mt19937 &rng)
{
    World &w = gw;
    FillObject(rng);
    BuildTree(rng);
    PlantName(rng);
    // Narrowing: an object that casts a shadow has an owner (and the owner an object info).
    At32<void *>(w.object, kOwnerAt88) = &w.owner;
    Fake &owner = w.owner;
    owner.Returns(98, Pick(rng, kSetupKinds, std::size(kSetupKinds)));
    owner.Returns(61, P(&w.info));
    w.info.Returns(28, rng() % 4 ? Pick(rng, kDataIds, std::size(kDataIds)) : Word(rng));
    owner.Returns(50, ByteWord(rng, rng() % 2 ? AnyBool(rng) : 0u));
    w.system.Returns(49, P(&w.lighting));
    w.lighting.On(15, ObjectStrength);
    Fake &face = w.nodes[0];
    face.On(44, MakeIterator);
    face.Returns(120, P(&w.graphOwner));
    // The walk: 0..4 shape references, each with the shape-reference face or not, tagged or not.
    w.iteratorAt = 0;
    w.iteratorEnd = rng() % (kItems + 1);
    w.iterators[0].On(4, IteratorEqual);
    w.iterators[0].value[0] = Word(rng);
    w.iterators[0].On(5, IteratorGet);
    w.iterators[0].On(6, IteratorNext);
    for (unsigned i = 0; i < kItems; ++i) {
        if (rng() % 5) w.items[i].AddFace(kShapeRefIid, w.shapeRefs[i]);
        w.shapeRefs[i].value[0] = rng() % std::size(kTags);
    }
    w.extensionCount = rng() % (kExtensions + 1);
    for (float &f : w.box) f = Finite(rng);
    // Most cases cast a shadow: shapes at the face.
    if (rng() % 3) {
        face.value[2] = ByteWord(rng, 1);
        face.Returns(98, 1 + rng() % 3);
    }
    const uint32_t wasUnloaded = ByteWord(rng, rng() % 2 ? AnyBool(rng) : 0u);
    Body<T1>(original, 0x263100, &S::SetupShadowAndLayers)(w.object.bytes, nullptr, wasUnloaded);
    NoteObject("object", w.object);
}

constexpr unsigned kCases = 7;
void RunCase(unsigned which, bool original, std::mt19937 &rng)
{
    switch (which) {
    case 0: RunIsNoCeiling(original, rng); break;
    case 1: RunQueryRef(original, rng); break;
    case 2: RunSubtree(original, rng); break;
    case 3: RunHostLevel(original, rng); break;
    case 4: RunSkySample(original, rng); break;
    case 5: RunCeiling(original, rng); break;
    case 6: RunSetup(original, rng); break;
    }
    NoteRefs();
}

} // namespace

// Verifies (lane 261126s): IsNoCeilingDataId 0x25dcf0, QueryInterfaceRef 0x1d4ab0, SubtreeHasShapes 0x259b00,
// FindHostLevel 0x25b560, cObject::GetSkySampleKey 0x264690, HasCeilingAbove 0x266cd0, SetupShadowAndLayers 0x263100.
DIFF_TEST(SG_ObjectShadowSetup, 0x263100)
{
    gCtx = &ctx;
    // The bodies are the image's cObject primary vtable's (0xdb0424) slots 5, 11 and 12.
    void *const *const primary = GameAddress<void *const>(0xdb0424);
    if (primary[5] != GameAddress<void>(0x263100) || primary[11] != GameAddress<void>(0x266cd0) ||
        primary[12] != GameAddress<void>(0x264690))
        ctx.Fail("the original's primary vtable does not hold the slots this test names");
    shape::StandIn partitions{0x20de97u, &GetWallPartitions, &StandPartitions};
    shape::StandIn worldDb{0x212e61u, &worldsvc::GetWorldDB, &StandWorldDB};
    shape::StandIn flag4b{0x25d8d0u, &nTSSG::HasFlag4bKind93, &StandFlag4b};
    shape::StandIn sky{0x3a97d0u, &nTSSG::SkySampleKey, &StandSkySampleKey};
    shape::StandIn tag{0xae7900u, &nGZSceneGraph::GetNodeTag, &StandNodeTag};
    shape::StandIn layers{0xaeb0e0u, &nGZSceneGraph::SetLayersByFlag, &StandSetLayers};
    shape::StandIn grow{0xae7d00u, &nGZSceneGraph::GrowByShapeBounds, &StandGrow};
    shape::StandIn skin{0xaea060u, &nGZSceneGraph::NextSkinExtension, &StandNextSkin};
    shape::StandIn materials{0x3abf70u, &DesignMode::ApplyDesignModeMaterials, &StandDesignMaterials};
    shape::CodePatch gameNew{GameAddress<void>(0x824632), shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{GameAddress<void>(0x824624), shape::CodeOf(&GameDelete)};
    shape::CodePatch gameDeleteUnsized{GameAddress<void>(0x82540f), shape::CodeOf(&GameDelete)};
    unsigned reached[kCases] = {};
    sgfx::CheckSides(ctx, "cObject shadow setup", kCases * 500,
                     [&](uint32_t seed, drawfx::Cells &cells) { Build(seed, cells); },
                     [&](bool original, std::mt19937 &rng) {
                         const unsigned which = unsigned(rng() % kCases);
                         if (!original) ++reached[which];
                         RunCase(which, original, rng);
                         ++ctx.cases;
                     });
    for (unsigned i = 0; i < kCases; ++i)
        if (!reached[i]) ctx.Fail("a case was never run");
}
