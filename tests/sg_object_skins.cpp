// nTSSG::cObject's skin, cutout and camera bodies (lane 261126r; src/sg/cObjectSkins.h) against the original:
// MakeCutoutMaterial 0x25b150, HasLightRefNamed 0x25d260, the cIObject slots AddSkinTextureKeys 0x2629b0 (102),
// ApplySkinMaterial 0x261c30 (103), SubsetMaterialName 0x25c920 (105), ApplySubsetCutout 0x2588f0 (106),
// FollowWithCamera 0x259c70 (118), SetTreeHidden 0x25d7d0 (119), NearestPart 0x25a2a0 (122), FindResourceNode 0x25c730
// (125), and the bounded-node overrides IsKindOf 0x2673d0 (25), Accept 0x267800 (30), AcceptReadOnly 0x2678d0 (50).
// Clone 0x25a180 (15) has its own test below (SG_ObjectSkinsClone: real nodes).
//
// The world (cleared at each side's start, filled from the seed's rng alike on both sides):
//   The object    0x180 bytes laid out as cObject (sg/cObject.h cObjectMembers): its vbptr at +4, the cIObject face fake
//                 embedded at +0x144, or at +0x170 with a decoy face at +0x144 (odd seeds); the other words random, with
//                 a real std::string name at +0xa0 (its cRZString vtable at +0x9c), a real cutout map at +0x100 (0-3
//                 lowercase subsets to "", "cutA" or "cutB"). The face's MakeIterator43 / 44 write three counted iterator
//                 fakes (cursor, begin, end) over a planted list of node fakes; FindNamedNode (91) answers a node by
//                 the name ("root_trans" or another) or none; GetOwner (120) the owner or none; GetName (124) a text or
//                 null.
//   Nodes         four node fakes: QueryInterface 0x53d200a answers their light ref (counted), SetFlag (29) logged.
//   Light refs    GetTag (26) "<a material the case uses>_designmodelight" with its case flipped at random, or "other".
//   Materials     the manager (cell 0x10f8fcc): FindOrLoad (19) the index of a known name (15 for others), AddRefIndex /
//                 ReleaseIndex logged, GetInfo (33) {the name, a definition fake, ...} of an index (20: the cutout
//                 AddMaterial (23) made, named as SetMaterialName last named it). Definitions' Clone (7) the clone fake.
//   Extensions    three skin extension fakes (NextSkinExtension walks 0-3 of them): GetNameMapCount (18) 0-4,
//                 GetMappedName (16) one of "#tex_a", "plain", "", "#", "#LongTextureNameOverSixteen".
//   Shapes        four shape fakes: MaterialNameOf (53) null, "", or a material name (some with NULL in them).
//   Services      the state service (cell 0x10cc458): 49 the lighting manager (UpdateObjectStrength 15 notes the
//                 light's text), 53 the camera manager (GetActiveController 37: the generic controller, laid out with
//                 its vbptr to its cIGZUnknown base, whose QueryInterface for the Sims 1 controller answers it counted
//                 and true, answers nothing, or writes it counted and answers false).
//   Owners        the owner (ForwardsPrimitives 104 a byte with bits above it; QueryInterface 0x5a6216f6 its tracker,
//                 counted): GetHost (6) a host chain of 0-3, each GetMainObject (11) a part whose GetDefinitionKey (42)
//                 writes three floats (positions repeat, for ties).
//   Traversals    QueryInterface for the visitor iid writes the visitor (counted) and answers true or false, or answers
//                 nothing; slot 6 logged; the visitor's 16 logged.
// Stand-ins (both sides; each ours too): NextSkinExtension 0xaea060, RebindSkin 0xaea1f0, FindListedShapeWithSubset
// 0x3abc40 (a shape by a hash of the extension and the subset, or none), ListedSlaveSubsets 0x3ab1d0 (0-3 slave
// subsets), ParseKey 0xae6e60 (a result from the key's text), FindNodeOfKindByName 0xae7820 (writes a node or not,
// answers a byte), WithGroundHeight 0x7dddc0 (the point moved). cMaterialNameParts and GetNodeTag run real.
// Each case notes the result, every fake's count, the iterator position, the object's words (the name and map words
// apart), the map's entries and the name.
//
// Narrowings (each beyond what the game ensures; see docs/subsystems/scenegraph.md, lane 261126r):
//   - HasLightRefNamed's nodes always answer the light ref interface and their tags are never null: the original reads
//     the QueryInterface answer unchecked and hands the tag to _stricmp (the branch filter 0x53d200a guarantees the
//     interface; a node's tag is a std::string's text).
//   - NearestPart's owner always answers its tracker (the original reads it unchecked; a forwarding owner is a
//     multi-tile object, which has one).
//   - A material definition's Clone and the camera manager's GetActiveController are never null (the original calls
//     both unchecked).
//   - Accept / AcceptReadOnly return nothing the original determines (eax is the last call's), so no result is noted.
#include "code_patch.h"
#include "difftest.h"
#include "sgfx.h"

#include "rz/StringKeyParser.h"
#include "rz/cRZString.h"
#include "sg/DesignMode.h"
#include "sg/SGUtilities.h"
#include "sg/cObjectSkins.h"
#include "sg/cSkinExtension.h"
#include "sg/cTransformNode.h"
#include "world/WorldTileMath.h"

#include <array>
#include <bit>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

using drawfx::Fake;
using drawfx::Ret;
using drawfx::Slot;
using B = nTSSG::cObjectSkinBodies;
using CutoutMap = decltype(nTSSG::cObjectMembers::mCutouts);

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
    {43, {3, Ret::Int, true, "MakeIterator43", "auW3"}},
    {44, {3, Ret::Int, true, "MakeIterator44", "auW3"}},
    {91, {1, Ret::Int, true, "FindNamedNode", "s"}},
    {120, {0, Ret::Int, true, "GetOwner", ""}},
    {124, {0, Ret::Int, true, "GetName", ""}},
};
constexpr auto kFaceSlots = Plain<135>(kFaceAt);
constexpr drawfx::Iface kFace{"cIObject", 135, kFaceSlots.data(), false, kDeclared};
// cISceneNodeIterator (7 slots).
constexpr At kIteratorAt[] = {{2, kRelease},
                              {4, {1, Ret::Int, true, "IsEqual", "a"}},
                              {5, {0, Ret::Int, true, "Get", ""}},
                              {6, {0, Ret::Int, true, "Next", ""}}};
constexpr auto kIteratorSlots = Plain<7>(kIteratorAt);
constexpr drawfx::Iface kIterator{"cISceneNodeIterator", 7, kIteratorSlots.data(), false, kDeclared};
// cICompositionTreeNode (66 slots): 29 SetFlag(flag, on).
constexpr At kNodeAt[] = {{0, kQuery}, {1, kAddRef}, {2, kRelease}, {29, {2, Ret::Int, true, "SetFlag", "uu"}}};
constexpr auto kNodeSlots = Plain<66>(kNodeAt);
constexpr drawfx::Iface kNode{"cICompositionTreeNode", 66, kNodeSlots.data(), false, kDeclared};
// The light ref node's face: 26 GetTag.
constexpr At kLightRefAt[] = {{1, kAddRef}, {2, kRelease}, {26, {0, Ret::Int, true, "GetTag", ""}}};
constexpr auto kLightRefSlots = Plain<66>(kLightRefAt);
constexpr drawfx::Iface kLightRef{"LightRefNode", 66, kLightRefSlots.data(), false, kDeclared};
// cIMaterialManager: 19 FindOrLoad, 20 AddRefIndex, 21 ReleaseIndex, 23 AddMaterial, 33 GetInfo (hidden out).
constexpr At kMaterialsAt[] = {{19, {1, Ret::Int, true, "FindOrLoad", "s"}},
                               {20, {1, Ret::Int, true, "AddRefIndex", "u"}},
                               {21, {1, Ret::Int, true, "ReleaseIndex", "u"}},
                               {23, {2, Ret::Int, true, "AddMaterial", "au"}},
                               {33, {2, Ret::Int, true, "GetInfo", "au"}}};
constexpr auto kMaterialsSlots = Plain<34>(kMaterialsAt);
constexpr drawfx::Iface kMaterials{"MaterialManager", 34, kMaterialsSlots.data(), false, kDeclared};
// cIMaterialDefinition: 7 Clone (uncounted), 10 SetMaterialName, 13 SetProperty.
constexpr At kDefinitionAt[] = {{1, kAddRef},
                                {2, kRelease},
                                {7, {0, Ret::Int, true, "Clone", ""}},
                                {10, {1, Ret::Int, true, "SetMaterialName", "s"}},
                                {13, {2, Ret::Int, true, "SetProperty", "ss"}}};
constexpr auto kDefinitionSlots = Plain<14>(kDefinitionAt);
constexpr drawfx::Iface kDefinition{"MaterialDefinition", 14, kDefinitionSlots.data(), false, kDeclared};
// cISkinExtension: 16 GetMappedName, 18 GetNameMapCount.
constexpr At kSkinAt[] = {{16, {1, Ret::Int, true, "GetMappedName", "u"}}, {18, {0, Ret::Int, true, "GetNameMapCount", ""}}};
constexpr auto kSkinSlots = Plain<20>(kSkinAt);
constexpr drawfx::Iface kSkin{"cISkinExtension", 20, kSkinSlots.data(), false, kDeclared};
// cIShape (54 slots): 53 MaterialNameOf(subset).
constexpr At kShapeAt[] = {{1, kAddRef}, {2, kRelease}, {53, {1, Ret::Int, true, "MaterialNameOf", "s"}}};
constexpr auto kShapeSlots = Plain<54>(kShapeAt);
constexpr drawfx::Iface kShape{"cIShape", 54, kShapeSlots.data(), false, kDeclared};
// The state service: 49 GetLightingManager, 53 the camera controller manager.
constexpr At kStateAt[] = {{49, {0, Ret::Int, true, "GetLightingManager", ""}}, {53, {0, Ret::Int, true, "Cameras", ""}}};
constexpr auto kStateSlots = Plain<54>(kStateAt);
constexpr drawfx::Iface kState{"StateService", 54, kStateSlots.data(), false, kDeclared};
// The lighting manager: 15 UpdateObjectStrength(object, light, strength, 0) (the light's text noted by the handler).
constexpr At kLightingAt[] = {{15, {4, Ret::Int, true, "UpdateObjectStrength", "aW0fu"}}};
constexpr auto kLightingSlots = Plain<16>(kLightingAt);
constexpr drawfx::Iface kLighting{"LightingManager", 16, kLightingSlots.data(), false, kDeclared};
// cITSCameraControllerManager: 37 GetActiveController.
constexpr At kCamerasAt[] = {{37, {0, Ret::Int, true, "GetActiveController", ""}}};
constexpr auto kCamerasSlots = Plain<38>(kCamerasAt);
constexpr drawfx::Iface kCameras{"CameraManager", 38, kCamerasSlots.data(), false, kDeclared};
// A controller's own face (the generic one's slots are not called; the Sims 1 one's 0 SetFollowEnabled, 2
// SetFollowTarget) and its cIGZUnknown base.
constexpr At kGenericAt[] = {{0, {0, Ret::Int, false, "", ""}}};
constexpr auto kGenericSlots = Plain<19>(kGenericAt);
constexpr drawfx::Iface kGeneric{"cITSCameraGenericController", 19, kGenericSlots.data(), false, kDeclared};
constexpr At kSims1At[] = {{0, {1, Ret::Int, true, "SetFollowEnabled", "b"}},
                           {2, {3, Ret::Int, true, "SetFollowTarget", "asu"}}};
constexpr auto kSims1Slots = Plain<31>(kSims1At);
constexpr drawfx::Iface kSims1{"cITSCameraSmoothSims1Controller", 31, kSims1Slots.data(), false, kDeclared};
constexpr At kUnknownAt[] = {{0, kQuery}, {1, kAddRef}, {2, kRelease}};
constexpr auto kUnknownSlots = Plain<3>(kUnknownAt);
constexpr drawfx::Iface kUnknown{"cIGZUnknown", 3, kUnknownSlots.data(), false, kDeclared};
// ifaces::cTSObject (125 slots): 0 QueryInterface, 42 GetDefinitionKey, 104 ForwardsPrimitives.
constexpr At kOwnerAt[] = {{0, kQuery},
                           {42, {1, Ret::Int, true, "GetDefinitionKey", "a"}},
                           {104, {0, Ret::Int, true, "ForwardsPrimitives", ""}}};
constexpr auto kOwnerSlots = Plain<125>(kOwnerAt);
constexpr drawfx::Iface kOwner{"cTSObject", 125, kOwnerSlots.data(), false, kDeclared};
constexpr At kTrackerAt[] = {{2, kRelease}, {6, {0, Ret::Int, true, "GetHost", ""}}};
constexpr auto kTrackerSlots = Plain<7>(kTrackerAt);
constexpr drawfx::Iface kTracker{"ObjectTracker", 7, kTrackerSlots.data(), false, kDeclared};
constexpr At kHostAt[] = {{7, {0, Ret::Int, true, "GetNextHost", ""}}, {11, {0, Ret::Int, true, "GetMainObject", ""}}};
constexpr auto kHostSlots = Plain<12>(kHostAt);
constexpr drawfx::Iface kHost{"ObjectTrackerHost", 12, kHostSlots.data(), false, kDeclared};
// The key sink (slot 0: a key's result, noted by the handler).
constexpr At kSinkAt[] = {{0, {1, Ret::Int, true, "AddKey", "W0"}}};
constexpr auto kSinkSlots = Plain<1>(kSinkAt);
constexpr drawfx::Iface kSink{"KeySink", 1, kSinkSlots.data(), false, kDeclared};
// A traversal (0 QueryInterface, 6 the generic visit) and an object visitor (16 the visit, 2 Release).
constexpr At kTraversalAt[] = {{0, kQuery}, {6, {1, Ret::Int, true, "VisitNode", "a"}}};
constexpr auto kTraversalSlots = Plain<7>(kTraversalAt);
constexpr drawfx::Iface kTraversal{"cICompositionTreeTraversal", 7, kTraversalSlots.data(), false, kDeclared};
constexpr At kVisitorAt[] = {{2, kRelease}, {16, {1, Ret::Int, true, "VisitObject", "a"}}};
constexpr auto kVisitorSlots = Plain<17>(kVisitorAt);
constexpr drawfx::Iface kVisitor{"ObjectVisitor", 17, kVisitorSlots.data(), false, kDeclared};

// ---- the world ----
constexpr uint32_t kObjectSize = 0x180;
constexpr uint32_t kThisFace = 0x144, kMovedFace = 0x170, kAggregateFace = 0x13c;
constexpr uint32_t kNameAt = 0xa0, kNameEnd = 0xb8, kMapAt = 0x100, kMapEnd = 0x108;
constexpr unsigned kNodes = 4, kExtensions = 3, kShapes = 4, kHosts = 3, kDefinitions = 2;
constexpr uint32_t kLightRefIid = 0x53d200a, kTrackerIid = 0x5a6216f6, kSims1Iid = 0xeaf75329;
constexpr uint32_t kVisitorIid = 0x9a2e59ac, kReadOnlyVisitorIid = 0x5a355ad5;
constexpr uint32_t kMaterialsCell = 0x10f8fcc, kStateCell = 0x10cc458;
constexpr int32_t kCutoutIndex = 20, kUnknownIndex = 15;

constexpr const char *kMaterialNames[] = {"chair_wood", "table-cutout-old_glass", "lamp_NULL_x", "NULL", "a_b_c_d",
                                          "Chair_Wood_Long_Material_Name", "Lamp-CutOut-x"};
constexpr unsigned kMaterialCount = sizeof(kMaterialNames) / sizeof(kMaterialNames[0]);
constexpr const char *kShapeMaterials[] = {nullptr, "", "chair_wood", "lamp_NULL_x", "null_lower", "a_b_c_d"};
constexpr const char *kSubsets[] = {nullptr, "", "glass", "Glass", "wood_top", "SubsetLongerThanSixteenChars"};
constexpr const char *kMapKeys[] = {"glass", "wood_top", "subsetlongerthansixteenchars"};
constexpr const char *kMapValues[] = {"", "cutA", "cutB"};
constexpr const char *kCutouts[] = {"cutA", "", "Cut_B_long_name_over_sixteen"};
constexpr const char *kMapped[] = {"#tex_a", "plain", "", "#", "#LongTextureNameOverSixteen"};
constexpr const char *kSlaves[] = {"slaveA", "glass", "SlaveB_long_name_over_16"};
constexpr const char *kObjectNames[] = {"", "chairA", "chairA_cres", "CHAIR_CRES", "a_long_object_name_over_16"};
constexpr const char *kNodeNames[] = {"chairA", "root_trans", "other"};

struct alignas(16) Object {
    uint8_t bytes[kObjectSize];
    int32_t vbtable[3];
};
// A controller as MSVC lays out a face with a virtual cIGZUnknown base: its vptr, its vbptr (to {-4, 4}), the base.
struct ControllerBuffer {
    void *face;
    const int32_t *vbptr;
    void *base;
    int32_t vbtable[3];
};

struct World {
    Object object;
    ControllerBuffer active, sims1;
    Fake face, decoy, cursor, begin, end;
    Fake nodes[kNodes], refs[kNodes];
    Fake materials, definitions[kDefinitions], clone;
    Fake extensions[kExtensions], shapes[kShapes];
    Fake state, lighting, cameras, activeFace, activeBase, sims1Face, sims1Base;
    Fake owner, tracker, hosts[kHosts], parts[kHosts];
    Fake sink, traversal, visitor;
    uint32_t faceAt;
    unsigned iterNodes[8], iterCount, iterPos;
    char tags[kNodes][64];
    std::string cutoutName; // the name SetMaterialName last gave (the cutout AddMaterial made)
    unsigned extensionCount;
    uint32_t mapped[kExtensions][4];
    uint32_t mappedCount[kExtensions];
    uint32_t salt;
    float positions[kHosts][3];
    unsigned hostCount;
    void *found; // FindNodeOfKindByName's out
    uint32_t foundAnswer;
    bool writesFound;
    bool constructed;
};
World gw;

template <class T> T &At32(Object &o, uint32_t offset) { return *reinterpret_cast<T *>(o.bytes + offset); }
uint32_t Word(std::mt19937 &rng) { return uint32_t(rng()); }
uint32_t ByteWord(std::mt19937 &rng, uint32_t low) { return (Word(rng) & 0xffffff00u) | (low & 0xff); }
uint32_t AnyBool(std::mt19937 &rng) { return rng() % 3 == 0 ? 0u : rng() % 2 ? 1u : uint32_t(rng() % 255 + 1); }
float Finite(std::mt19937 &rng)
{
    switch (rng() % 4) {
    case 0: return 0.0f;
    case 1: return float(int(rng() % 2001) - 1000) * 0.125f;
    default: return (float(rng() % 2000001) - 1000000.0f) / 999983.0f;
    }
}
template <class T, size_t N> unsigned IndexIn(T (&all)[N], const T &one) { return unsigned(&one - all); }
uint32_t Hash(const char *s)
{
    uint32_t h = 2166136261u;
    for (; s && *s; ++s) h = (h ^ uint8_t(*s)) * 16777619u;
    return h;
}
const char *Text(const void *p) { return static_cast<const char *>(p); }
const char *Arg(const uint32_t *args, unsigned i) { return reinterpret_cast<const char *>(uintptr_t(args[i])); }
CutoutMap &Map() { return At32<CutoutMap>(gw.object, kMapAt); }
std::string &Name() { return At32<std::string>(gw.object, kNameAt); }

// ---- handlers ----
uint32_t MakeIterator(Fake &, const uint32_t *args)
{
    uint32_t *out = reinterpret_cast<uint32_t *>(uintptr_t(args[0]));
    out[0] = drawfx::P(&gw.cursor);
    out[1] = drawfx::P(&gw.begin);
    out[2] = drawfx::P(&gw.end);
    gw.cursor.refs += 1, gw.begin.refs += 1, gw.end.refs += 1;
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
uint32_t TagOf(Fake &self, const uint32_t *) { return drawfx::P(gw.tags[IndexIn(gw.refs, self)]); }
// The face's FindNamedNode: value[0] the node "root_trans" finds (+1, 0 none), value[1] the node other names find.
uint32_t NamedNode(Fake &self, const uint32_t *args)
{
    const uint32_t which = std::strcmp(Arg(args, 0), "root_trans") == 0 ? self.value[0] : self.value[1];
    return which ? drawfx::P(&gw.nodes[which - 1]) : 0u;
}
uint32_t FindOrLoad(Fake &, const uint32_t *args)
{
    for (unsigned i = 0; i < kMaterialCount; ++i)
        if (std::strcmp(Arg(args, 0), kMaterialNames[i]) == 0) return i;
    return uint32_t(kUnknownIndex);
}
uint32_t GetInfo(Fake &, const uint32_t *args)
{
    uint32_t *out = reinterpret_cast<uint32_t *>(uintptr_t(args[0]));
    const int32_t index = int32_t(args[1]);
    const char *name = "unknown_material";
    const void *material = &gw.definitions[0];
    if (index == kCutoutIndex) name = gw.cutoutName.c_str(), material = &gw.clone;
    else if (index >= 0 && unsigned(index) < kMaterialCount) name = kMaterialNames[index], material = &gw.definitions[index % 2];
    out[0] = drawfx::P(name);
    out[1] = drawfx::P(material);
    out[2] = 1;
    out[3] = 2;
    out[4] = 3;
    return args[0];
}
uint32_t AddMaterial(Fake &, const uint32_t *) { return uint32_t(kCutoutIndex); }
uint32_t SetMaterialName(Fake &, const uint32_t *args)
{
    gw.cutoutName = Arg(args, 0);
    return 0;
}
uint32_t MappedName(Fake &self, const uint32_t *args)
{
    const unsigned e = IndexIn(gw.extensions, self);
    return drawfx::P(kMapped[gw.mapped[e][args[0] & 3]]);
}
uint32_t MaterialOf(Fake &self, const uint32_t *) { return drawfx::P(kShapeMaterials[self.value[0]]); }
uint32_t UpdateStrength(Fake &, const uint32_t *args)
{
    const auto *text = reinterpret_cast<const std::string *>(uintptr_t(args[1]) + 4);
    sgfx::NoteText("light", text->c_str());
    return 0;
}
// The generic controller's base QueryInterface: value[0] 0 nothing (false), 1 the Sims 1 face counted (true), 2 the
// face counted but false; value[1] the bits above the byte.
uint32_t ControllerQuery(Fake &self, const uint32_t *args)
{
    if (args[0] == kSims1Iid && self.value[0]) {
        ++gw.sims1Base.refs;
        *reinterpret_cast<uint32_t *>(uintptr_t(args[1])) = drawfx::P(&gw.sims1.face);
        return (self.value[1] & ~0xffu) | (self.value[0] == 1);
    }
    return self.value[1] & ~0xffu;
}
uint32_t DefinitionKey(Fake &self, const uint32_t *args)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(args[0])), gw.positions[IndexIn(gw.parts, self)], 12);
    return args[0];
}
uint32_t HostOf(Fake &, const uint32_t *) { return gw.hostCount ? drawfx::P(&gw.hosts[0]) : 0u; }
uint32_t NextHost(Fake &self, const uint32_t *)
{
    const unsigned i = IndexIn(gw.hosts, self) + 1;
    return i < gw.hostCount ? drawfx::P(&gw.hosts[i]) : 0u;
}
uint32_t MainObject(Fake &self, const uint32_t *) { return drawfx::P(&gw.parts[IndexIn(gw.hosts, self)]); }
uint32_t SinkKey(Fake &, const uint32_t *args)
{
    const uint32_t *r = reinterpret_cast<const uint32_t *>(uintptr_t(args[0]));
    drawfx::Note("key", {r[0], r[1], r[2], r[3]});
    return 0;
}
// A traversal's QueryInterface: value[0] 0 nothing, 1 the visitor counted (true), 2 the visitor counted (false);
// value[1] the bits above the byte; value[2] the iid it answers.
uint32_t TraversalQuery(Fake &self, const uint32_t *args)
{
    if (args[0] == self.value[2] && self.value[0]) {
        ++gw.visitor.refs;
        *reinterpret_cast<uint32_t *>(uintptr_t(args[1])) = drawfx::P(&gw.visitor);
        return (self.value[1] & ~0xffu) | (self.value[0] == 1);
    }
    return self.value[1] & ~0xffu;
}

// ---- stand-ins (both sides) ----
nGZSceneGraph::cISkinExtension *__cdecl StandNext(nGZSceneGraph::cIObjectGraphNode *node,
                                                  nGZSceneGraph::cISkinExtension *previous)
{
    drawfx::Note("next extension", {drawfx::Ptr(node), previous ? drawfx::Ptr(previous) : 0u});
    const unsigned at = previous ? IndexIn(gw.extensions, *reinterpret_cast<Fake *>(previous)) + 1 : 0;
    return at < gw.extensionCount ? reinterpret_cast<nGZSceneGraph::cISkinExtension *>(&gw.extensions[at]) : nullptr;
}
void StandRebind(nGZSceneGraph::cISkinExtension *skin, const char *material, const char *subset)
{
    drawfx::Note("rebind", drawfx::Ptr(skin));
    sgfx::NoteText("rebind material", material);
    sgfx::NoteText("rebind subset", subset);
}
nGZSceneGraph::cIShape *StandListedShape(cIGZUnknown *shapes, cIGZString *subset)
{
    const char *text = reinterpret_cast<const cRZString *>(subset)->mString.c_str();
    drawfx::Note("listed shape", drawfx::Ptr(shapes));
    sgfx::NoteText("listed shape subset", text);
    const uint32_t h = Hash(text) + IndexIn(gw.extensions, *reinterpret_cast<Fake *>(shapes)) * 7u + gw.salt;
    return h % 5 == 0 ? nullptr : reinterpret_cast<nGZSceneGraph::cIShape *>(&gw.shapes[h / 5 % kShapes]);
}
void StandSlaves(cIGZUnknown *shapes, const char *subset, DesignMode::SubsetList *out)
{
    drawfx::Note("listed slaves", {drawfx::Ptr(shapes), uint32_t(out->size())});
    sgfx::NoteText("listed slaves subset", subset);
    const uint32_t h = Hash(subset) + IndexIn(gw.extensions, *reinterpret_cast<Fake *>(shapes)) * 3u + gw.salt;
    for (uint32_t k = 0; k < h % 4; ++k) {
        cRZString &s = out->emplace_back();
        s.mVTable = cRZString::VTable();
        s.mString = kSlaves[(h / 4 + k) % 3];
        s.mRefCount = 0x40 + k;
    }
}
bool StandParseKey(StringKeyParser::Result *out, const char *key, uint32_t preset, const char *ext)
{
    sgfx::NoteText("parse key", key);
    drawfx::Note("parse key preset", {preset, ext != nullptr});
    out->value = preset;
    out->id = Hash(key);
    out->hash24 = Hash(key) >> 8 | 0xff000000u;
    reinterpret_cast<uint32_t *>(out)[3] = gw.salt;
    return gw.salt & 1;
}
bool StandFindKind(const char *name, nGZSceneGraph::cICompositionTreeNode *node, int32_t skip, uint32_t iid, void **out)
{
    sgfx::NoteText("find kind", name);
    drawfx::Note("find kind in", {drawfx::Ptr(node), uint32_t(skip), iid, drawfx::Ptr(out)});
    if (gw.writesFound) *out = &gw.nodes[gw.salt % kNodes];
    return gw.foundAnswer != 0;
}
float *__cdecl StandGround(float *out, const float *in)
{
    drawfx::Note("ground", {std::bit_cast<uint32_t>(in[0]), std::bit_cast<uint32_t>(in[1]), std::bit_cast<uint32_t>(in[2])});
    out[0] = in[0];
    out[1] = in[1];
    out[2] = in[2] * 0.5f + 1.0f;
    return out;
}

void Build(uint32_t seed, drawfx::Cells &cells)
{
    World &w = gw;
    std::memset(&w.object, 0, sizeof(w.object));
    w.constructed = false;
    w.faceAt = (seed & 1) ? kMovedFace : kThisFace;
    w.face.Reset<kFace>(100);
    w.decoy.Reset<kFace>(101);
    w.cursor.Reset<kIterator>(102);
    w.begin.Reset<kIterator>(103);
    w.end.Reset<kIterator>(104);
    for (unsigned i = 0; i < kNodes; ++i) {
        w.nodes[i].Reset<kNode>(110 + i);
        w.refs[i].Reset<kLightRef>(120 + i);
    }
    w.materials.Reset<kMaterials>(130);
    for (unsigned i = 0; i < kDefinitions; ++i) w.definitions[i].Reset<kDefinition>(131 + i);
    w.clone.Reset<kDefinition>(134);
    for (unsigned i = 0; i < kExtensions; ++i) w.extensions[i].Reset<kSkin>(140 + i);
    for (unsigned i = 0; i < kShapes; ++i) w.shapes[i].Reset<kShape>(150 + i);
    w.state.Reset<kState>(160);
    w.lighting.Reset<kLighting>(161);
    w.cameras.Reset<kCameras>(162);
    w.activeFace.Reset<kGeneric>(163);
    w.activeBase.Reset<kUnknown>(164);
    w.sims1Face.Reset<kSims1>(165);
    w.sims1Base.Reset<kUnknown>(166);
    w.owner.Reset<kOwner>(170);
    w.tracker.Reset<kTracker>(171);
    for (unsigned i = 0; i < kHosts; ++i) {
        w.hosts[i].Reset<kHost>(172 + i);
        w.parts[i].Reset<kOwner>(176 + i);
    }
    w.sink.Reset<kSink>(180);
    w.traversal.Reset<kTraversal>(181);
    w.visitor.Reset<kVisitor>(182);
    cells.Set(kMaterialsCell, drawfx::P(&w.materials));
    cells.Set(kStateCell, drawfx::P(&w.state));
}

// "<material>_designmodelight" with its case flipped at random.
void PlantTag(std::mt19937 &rng, char *tag, const std::string &material)
{
    std::string t = material + "_designmodelight";
    for (char &c : t)
        if (rng() % 4 == 0) c = char(std::isupper(uint8_t(c)) ? std::tolower(uint8_t(c)) : std::toupper(uint8_t(c)));
    std::strncpy(tag, t.c_str(), 63);
    tag[63] = 0;
}

// The cutout variant's name of `material` (what MakeCutoutMaterial names it), for the tags.
std::string CutoutNameOf(const char *material, const char *cutout)
{
    std::string base = material;
    std::string lower = base;
    for (char &c : lower) c = char(std::tolower(uint8_t(c)));
    const size_t at = lower.find("-cutout-");
    if (at != std::string::npos) base.erase(at);
    return base + "-cutout-" + cutout;
}

void Fill(std::mt19937 &rng, const std::vector<std::string> &tagNames)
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
    // the name and the cutout map, real
    At32<const void *>(o, 0x9c) = cRZString::VTable();
    new (o.bytes + kNameAt) std::string(kObjectNames[rng() % 5]);
    At32<uint8_t>(o, 0x7c) = uint8_t(rng() % 3 ? 1 : rng() % 2 ? 0 : 2);
    new (o.bytes + kMapAt) CutoutMap();
    w.constructed = true;
    const unsigned entries = rng() % 4;
    for (unsigned k = 0; k < entries; ++k) {
        nTSWorld::cMapString key, value;
        key.mString = kMapKeys[rng() % 3];
        value.mString = kMapValues[rng() % 3];
        Map()[key].mString = value.mString;
    }

    // the face
    w.face.On(43, MakeIterator);
    w.face.On(44, MakeIterator);
    w.face.value[0] = rng() % 3 ? 1 + rng() % kNodes : 0u;
    w.face.value[1] = rng() % 2 ? 1 + rng() % kNodes : 0u;
    w.face.On(91, NamedNode);
    w.face.Returns(120, rng() % 5 ? drawfx::P(&w.owner) : 0u);
    static const char *const kGetNames[] = {nullptr, "chairA", "other", ""};
    w.face.Returns(124, drawfx::P(kGetNames[rng() % 4]));

    // the iterator and its nodes
    w.iterCount = rng() % 5;
    for (unsigned &n : w.iterNodes) n = rng() % kNodes;
    w.cursor.value[0] = Word(rng);
    w.cursor.On(4, IteratorAtEnd);
    w.cursor.On(5, IteratorGet);
    w.cursor.On(6, IteratorNext);
    for (unsigned i = 0; i < kNodes; ++i) {
        w.nodes[i].AddFace(kLightRefIid, w.refs[i]);
        w.refs[i].On(26, TagOf);
        if (!tagNames.empty() && rng() % 4) PlantTag(rng, w.tags[i], tagNames[rng() % tagNames.size()]);
        else std::strcpy(w.tags[i], rng() % 2 ? "other" : "");
    }

    // materials
    w.materials.On(19, FindOrLoad);
    w.materials.On(23, AddMaterial);
    w.materials.On(33, GetInfo);
    for (Fake &d : w.definitions) d.Returns(7, drawfx::P(&w.clone));
    w.clone.On(10, SetMaterialName);
    w.cutoutName = "never_named";

    // extensions and shapes
    w.extensionCount = rng() % 4;
    for (unsigned e = 0; e < kExtensions; ++e) {
        w.mappedCount[e] = rng() % 5;
        for (uint32_t &m : w.mapped[e]) m = rng() % 5;
        w.extensions[e].Returns(18, w.mappedCount[e]);
        w.extensions[e].On(16, MappedName);
    }
    for (Fake &s : w.shapes) {
        s.value[0] = rng() % 6;
        s.On(53, MaterialOf);
    }
    w.salt = Word(rng);

    // services
    w.state.Returns(49, drawfx::P(&w.lighting));
    w.state.Returns(53, drawfx::P(&w.cameras));
    w.lighting.On(15, UpdateStrength);
    for (ControllerBuffer *b : {&w.active, &w.sims1}) {
        b->vbtable[0] = -4;
        b->vbtable[1] = 4;
        b->vbtable[2] = 4;
        b->vbptr = b->vbtable;
    }
    w.activeFace.Embed(&w.active.face);
    w.activeBase.Embed(&w.active.base);
    w.sims1Face.Embed(&w.sims1.face);
    w.sims1Base.Embed(&w.sims1.base);
    w.cameras.Returns(37, drawfx::P(&w.active.face));
    w.activeBase.value[0] = rng() % 3;
    w.activeBase.value[1] = Word(rng);
    w.activeBase.On(0, ControllerQuery);

    // the owner and its parts
    w.owner.AddFace(kTrackerIid, w.tracker);
    w.owner.Returns(104, ByteWord(rng, rng() % 3 ? AnyBool(rng) : 0u));
    w.tracker.On(6, HostOf);
    w.hostCount = rng() % (kHosts + 1);
    for (unsigned i = 0; i < kHosts; ++i) {
        w.hosts[i].On(7, NextHost);
        w.hosts[i].On(11, MainObject);
        w.parts[i].On(42, DefinitionKey);
        if (i && rng() % 4 == 0) std::memcpy(w.positions[i], w.positions[rng() % i], 12);
        else
            for (float &f : w.positions[i]) f = Finite(rng);
    }

    // the sink, the traversal
    w.sink.On(0, SinkKey);
    w.traversal.value[0] = rng() % 3;
    w.traversal.value[1] = Word(rng);
    w.traversal.On(0, TraversalQuery);
    w.found = nullptr;
    w.writesFound = rng() % 2;
    w.foundAnswer = rng() % 2;
}

void Clear()
{
    if (!gw.constructed) return;
    Map().~CutoutMap();
    using String = std::string;
    Name().~String();
    gw.constructed = false;
}

void NoteWorld()
{
    World &w = gw;
    drawfx::Call c;
    c.note = "counts";
    for (const Fake *f : {&w.face, &w.decoy, &w.cursor, &w.begin, &w.end, &w.definitions[0], &w.definitions[1], &w.clone,
                          &w.activeBase, &w.sims1Base, &w.owner, &w.tracker, &w.visitor})
        c.words.push_back(uint32_t(f->refs));
    for (const Fake &f : w.nodes) c.words.push_back(uint32_t(f.refs));
    for (const Fake &f : w.refs) c.words.push_back(uint32_t(f.refs));
    for (const Fake &f : w.shapes) c.words.push_back(uint32_t(f.refs));
    c.words.push_back(w.iterPos);
    drawfx::gLog.push_back(std::move(c));
    drawfx::Call o;
    o.note = "object";
    for (uint32_t at = 0; at < kObjectSize; at += 4)
        if ((at < kNameAt || at >= kNameEnd) && (at < kMapAt || at >= kMapEnd)) o.words.push_back(At32<uint32_t>(w.object, at));
    drawfx::gLog.push_back(std::move(o));
    sgfx::NoteText("name", Name().c_str());
    drawfx::Note("map size", uint32_t(Map().size()));
    for (const auto &[key, value] : Map()) {
        sgfx::NoteText("map key", key.mString.c_str());
        sgfx::NoteText("map value", value.mString.c_str());
        drawfx::Note("map counts", {key.mRefCount, value.mRefCount});
    }
}

using CutoutFn = uint32_t(__cdecl *)(const char *, const char *);
using HasLightFn = bool(__fastcall *)(void *, void *, const char *);
using KeysFn = void(__fastcall *)(void *, void *, void *);
using ApplyFn = void(__fastcall *)(void *, void *, void *, const char *, const char *, uint32_t);
using SubsetFn = const char *(__fastcall *)(void *, void *, const char *);
using SubsetCutoutFn = void(__fastcall *)(void *, void *, const char *, const char *, const char *);
using FollowFn = void(__fastcall *)(void *, void *);
using HiddenFn = void(__fastcall *)(void *, void *, uint32_t, uint32_t);
using NearestFn = void *(__fastcall *)(void *, void *, const float *);
using ResourceFn = uint8_t(__fastcall *)(void *, void *, void **);
using KindFn = bool(__fastcall *)(void *, void *, uint32_t);
using AcceptFn = void(__fastcall *)(void *, void *, void *);

difftest::Context *gCtx;
template <class F, class G> F Body(bool original, uint32_t rva, G ours)
{
    return original ? gCtx->Original<F>(rva) : reinterpret_cast<F>(ours);
}

constexpr uint32_t kKindIids[] = {0x7d14eb66, 0xe51c10f5, 0x4512dd13, 0x5aef607b, 0x3b253dc7, 0x7d3a2385,
                                  1,          0,          0xfb859324, 2,          0xfa1c39ed, 0x12345678};

constexpr unsigned kCases = 13;
void RunCase(unsigned which, bool original, std::mt19937 &rng)
{
    World &w = gw;
    // the case's inputs first (the tags name the materials it uses)
    const char *const material = kMaterialNames[rng() % kMaterialCount];
    const char *const cutout = kCutouts[rng() % 3];
    const char *const subset = kSubsets[rng() % 6];
    const uint32_t force = ByteWord(rng, rng() % 2 ? AnyBool(rng) : 0u);
    std::vector<std::string> tagNames;
    if (which == 1 || which == 3) {
        tagNames.assign(std::begin(kMaterialNames), std::end(kMaterialNames));
        for (const char *m : kShapeMaterials)
            if (m && *m) tagNames.push_back(m);
        for (const char *v : kMapValues)
            if (*v) tagNames.push_back(CutoutNameOf(material, v));
    }
    Fill(rng, tagNames);
    void *const face = w.object.bytes + kThisFace;
    void *const nullFace = reinterpret_cast<void *>(uintptr_t(kThisFace));
    void *const anyFace = rng() % 6 ? face : nullFace;
    switch (which) {
    case 0: drawfx::Note("result", Body<CutoutFn>(original, 0x25b150, &nTSSG::MakeCutoutMaterial)(material, cutout)); break;
    case 1: {
        const char *const name = rng() % 2 ? w.tags[rng() % kNodes] : kMaterialNames[rng() % kMaterialCount];
        std::string asked = name;
        if (rng() % 2)
            for (char &ch : asked) ch = char(std::tolower(uint8_t(ch)));
        const bool r = Body<HasLightFn>(original, 0x25d260, &B::HasLightRefNamed)(w.object.bytes, nullptr, asked.c_str());
        drawfx::Note("result", uint32_t(r));
        break;
    }
    case 2: Body<KeysFn>(original, 0x2629b0, &B::AddSkinTextureKeys)(anyFace, nullptr, &w.sink); break;
    case 3: {
        void *const extension = &w.extensions[rng() % kExtensions];
        Body<ApplyFn>(original, 0x261c30, &B::ApplySkinMaterial)(face, nullptr, extension, material, subset, force);
        break;
    }
    case 4: {
        const char *const r = Body<SubsetFn>(original, 0x25c920, &B::SubsetMaterialName)(anyFace, nullptr, subset ? subset : "");
        drawfx::Note("result", drawfx::P(r));
        sgfx::NoteText("result text", r);
        break;
    }
    case 5: {
        const char *const s = subset ? subset : "glass";
        Body<SubsetCutoutFn>(original, 0x2588f0, &B::ApplySubsetCutout)(face, nullptr, s, material, cutout);
        break;
    }
    case 6: Body<FollowFn>(original, 0x259c70, &B::FollowWithCamera)(face, nullptr); break;
    // Narrowing (lane 261213zl): SetTreeHidden passes `hidden` as a bool (0/1) to cICompositionTreeNode::SetFlag;
    // the original forwards the raw stack dword from [ebp+8], which only differs for non-boolean values unreachable in C++.
    case 7: Body<HiddenFn>(original, 0x25d7d0, &B::SetTreeHidden)(face, nullptr, uint32_t(rng() % 2), Word(rng)); break;
    case 8: {
        float point[3];
        for (float &f : point) f = Finite(rng);
        drawfx::Note("result", drawfx::Ptr(Body<NearestFn>(original, 0x25a2a0, &B::NearestPart)(face, nullptr, point)));
        break;
    }
    case 9: {
        const uint8_t r = Body<ResourceFn>(original, 0x25c730, &B::FindResourceNode)(face, nullptr, &w.found);
        drawfx::Note("result", {r, drawfx::P(w.found)});
        break;
    }
    case 10: {
        const uint32_t iid = kKindIids[rng() % 12];
        drawfx::Note("result", uint32_t(Body<KindFn>(original, 0x2673d0, &B::IsKindOf)(face, nullptr, iid)));
        break;
    }
    case 11:
    case 12: {
        const bool readOnly = which == 12;
        w.traversal.value[2] = rng() % 4 ? (readOnly ? kReadOnlyVisitorIid : kVisitorIid)
                                         : (readOnly ? kVisitorIid : kReadOnlyVisitorIid);
        if (readOnly) Body<AcceptFn>(original, 0x2678d0, &B::AcceptReadOnly)(anyFace, nullptr, &w.traversal);
        else Body<AcceptFn>(original, 0x267800, &B::Accept)(anyFace, nullptr, &w.traversal);
        break;
    }
    }
    NoteWorld();
    Clear();
}

} // namespace

// Verifies (lane 261126r): MakeCutoutMaterial 0x25b150, cObject's HasLightRefNamed 0x25d260, AddSkinTextureKeys
// 0x2629b0, ApplySkinMaterial 0x261c30, SubsetMaterialName 0x25c920, ApplySubsetCutout 0x2588f0, FollowWithCamera
// 0x259c70, SetTreeHidden 0x25d7d0, NearestPart 0x25a2a0, FindResourceNode 0x25c730, IsKindOf 0x2673d0, Accept 0x267800,
// AcceptReadOnly 0x2678d0.
DIFF_TEST(SG_ObjectSkins, 0x261c30)
{
    gCtx = &ctx;
    shape::StandIn next{0xaea060, &nGZSceneGraph::NextSkinExtension, &StandNext};
    shape::StandIn rebind{0xaea1f0, &nGZSceneGraph::RebindSkin, &StandRebind};
    shape::StandIn listed{0x3abc40, &DesignMode::FindListedShapeWithSubset, &StandListedShape};
    shape::StandIn slaves{0x3ab1d0, &DesignMode::ListedSlaveSubsets, &StandSlaves};
    shape::StandIn parse{0xae6e60, &StringKeyParser::ParseKey, &StandParseKey};
    shape::StandIn kind{0xae7820, &nGZSceneGraph::FindNodeOfKindByName, &StandFindKind};
    shape::StandIn ground{0x7dddc0, &worldmath::WithGroundHeight, &StandGround};
    unsigned reached[kCases] = {};
    sgfx::CheckSides(ctx, "cObject skins", kCases * 300, [&](uint32_t seed, drawfx::Cells &cells) { Build(seed, cells); },
                     [&](bool original, std::mt19937 &rng) {
                         const unsigned which = unsigned(rng() % kCases);
                         if (!original) ++reached[which];
                         RunCase(which, original, rng);
                         ++ctx.cases;
                     });
    Clear();
    for (unsigned i = 0; i < kCases; ++i)
        if (!reached[i]) ctx.Fail("a case was never run");
}
