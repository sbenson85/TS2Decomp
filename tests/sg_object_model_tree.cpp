// nTSSG::cObject's model-tree bodies (lane 261126t; src/sg/cObjectModelTree.cpp) against the original: the cIObject
// slots AttachModelResource (79) 0x258cc0, DetachModelResource (80) 0x25b3f0, Unload (81) 0x260d70, Refresh (82)
// 0x25f740 and UpdateLayerTags (83) 0x265d20 (`this` = the object + 0x144), and Refresh's held-object walk 0x25cff0,
// with the reflection filter UpdateLayerTags hands its viewer nodes (exercised through its own vtable, each side's).
//
// The world (cleared at each side's start, filled from the seed's rng alike on both sides):
//   The object    0x180 bytes laid out as cObject (sg/cObject.h cObjectMembers): the primary fake at +0 (slot 12 writes a
//                 planted tag and answers a byte with bits above it), its vbptr at +4 ({-4, aggregate, face}), the
//                 aggregate fake at +0x13c (QueryInterface 0x1a34f3f4: the component, counted, or nothing; sometimes
//                 the answer true without it), the cIObject face fake at +0x144; +0x88 an owner fake (never null: the
//                 narrowing below), +0x8c the shadow fake or null; every other word random.
//   The face      GetParent (34: a parent fake or null), GetChildren (42: {child, child, 0}), MakeIterator44 (44: notes
//                 the filter's three words, writes three counted iterator fakes), RemoveChild (46: one fewer child),
//                 HasChildren (52: the count, a byte with bits above it), GetWorldTransform (54: seven floats per id),
//                 82 / 83 / 111 logged, GetOwner (120: one of three owners or null), slot 125 (the model node: a node
//                 fake counted or nothing, a byte answer).
//   Owners        three ifaces::cTSObject fakes: QueryInterface (0) the tracker for 0x5a6216f6 (counted) or nothing,
//                 GetObjectId (47) a word, GetObjectInfo (61) an info fake (76 a key word), 66 a count (-1 to 4), 69
//                 the child at an index (a holder fake, null, or the owner itself), ObjectKind (98) 2 or another.
//   Holders       four cTSObject fakes whose slot 9 (class, iid, out) writes a held object (counted) or not and answers
//                 a byte; a held object is laid out as the cast reaches it (its cIObject face fake, a vbptr to {-4, 4},
//                 its base fake), its Refresh (82) and UpdateLayerTags (83) logged.
//   Tracker       slot 6 the first host (uncounted); hosts' GetNextHost (7) the next or null, GetMainObject (11) an owner.
//   Component     the aggregate's component face (slot 19: an animation state fake whose 21 answers 0 or a word),
//                 released through its vbptr to its base fake.
//   Services      the state service at cell 0x10cc458: 23 notes the name and key and writes the resource fake counted,
//                 nothing, or null; 42 an object manager fake (7 logged) or null; 49 the lighting manager fake (12 and 13
//                 logged). The scene manager at cell 0x10cc460 (11 logged).
//   The walk      the iterators: IsEqual (4) answers the cursor's position against a planted count (a byte with bits
//                 above it), Get (5) the renderable node at it, Next (6) moves it. Each renderable node: GetWorldTransform
//                 (54), SetLayerTag (81) logged, QueryInterface the viewer face (0x0c152b84, counted) or nothing,
//                 GetLayerState (86: two planted words, the answer pointing elsewhere). A viewer's Slot103 notes the
//                 filter's refcount and mask, asks its QueryInterface for the filter id, for 1 and for another (results,
//                 out offsets, the count after each), its Accept on three bounded node fakes (renderable or not), then
//                 AddRefs it and Releases it until it is freed. The wall partitions fake (80: the level at a ground point,
//                 its three words noted).
// Stand-ins (both sides; each ours): GetWallPartitions 0x20de97 (the partitions fake), WithLevelOfGround 0x7ddd90 (notes
// the point, writes planted ints), SkySampleKey 0x3a97d0 (notes its argument), RenderGroupRegistry 0xaeb370 (its
// BitOfName answers a planted bit, 32 and above included), FindRootBone 0x3ace40 (notes the node, answers a fake or
// null), FindNodeOfKindByName 0xae7820 (notes the text, node, flag and kind; writes the found node counted or not, a
// planted answer). The game's operator new / delete (0x824632 / 0x824624) are patched to ours (the filter and long
// names). Each case notes the result, every fake's count and the object's words.
//
// Narrowings (each beyond what the game ensures; docs/subsystems/scenegraph.md, lane 261126t):
//   - AttachModelResource: an owner (GetOwner) has an object info (the original calls GetObjectInfo unchecked).
//   - Unload: with an object manager the face has an owner (GetObjectId called unchecked); the lighting manager exists.
//   - Refresh: +0x88 is never null (ObjectKind called unchecked); the lighting manager exists; a tracker's first host is
//     never null, and no host answers itself as its next (the original calls GetMainObject unchecked and walks a
//     self-linked host for ever: ORIGINAL-BUG in the source); every host's main object exists.
//   - Every body that asks the face's slot 125 for the model node: a true answer has written the node (read
//     unchecked; lane r's slot, a counted out like a QueryInterface).
//   - RefreshHeldObjects: a holder whose slot 9 answers true has written its object (read unchecked).
//   - UpdateLayerTags: the wall partitions exist (called unchecked when the object has no tag of its own).
#include "code_patch.h"
#include "difftest.h"
#include "sgfx.h"

#include "rz/StaticGetters.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cLightingManager.h"
#include "sg/cObjectModel.h"
#include "sg/cRenderGroupNameIterator.h"
#include "sg/cShadowManager.h"
#include "world/WorldHeights.h"

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <memory>
#include <random>
#include <string>

namespace {

using drawfx::Fake;
using drawfx::Ret;
using drawfx::Slot;
using B = nTSSG::cObjectModelBodies;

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
constexpr Slot kTransform{1, Ret::Int, true, "GetWorldTransform", "a"};

// cIObject (135 slots): the face and the held objects.
constexpr At kFaceAt[] = {
    {34, {0, Ret::Int, true, "GetParent", ""}},
    {42, {1, Ret::Int, true, "GetChildren", "a"}},
    {44, {3, Ret::Int, true, "MakeIterator44", "aua"}},
    {46, {1, Ret::Int, true, "RemoveChild", "a"}},
    {52, {0, Ret::Int, true, "HasChildren", ""}},
    {54, kTransform},
    {82, {0, Ret::Int, true, "Refresh", ""}},
    {83, {0, Ret::Int, true, "UpdateLayerTags", ""}},
    {111, {0, Ret::Int, true, "UpdateRoom", ""}},
    {120, {0, Ret::Int, true, "GetOwner", ""}},
    {125, {1, Ret::Int, true, "ModelNode", "a"}},
};
constexpr auto kFaceSlots = Plain<135>(kFaceAt);
constexpr drawfx::Iface kFace{"cIObject", 135, kFaceSlots.data(), false, kDeclared};
// cObject's own primary table (13 slots).
constexpr At kPrimaryAt[] = {{12, {1, Ret::Int, true, "LayerTag", "a"}}};
constexpr auto kPrimarySlots = Plain<13>(kPrimaryAt);
constexpr drawfx::Iface kPrimary{"cObjectOwnVirtuals", 13, kPrimarySlots.data(), false, kDeclared};
// A plain counted object (the aggregate, held objects' and the component's bases, the filter's bounded nodes).
constexpr At kUnknownAt[] = {{0, kQuery}, {1, kAddRef}, {2, kRelease}};
constexpr auto kUnknownSlots = Plain<3>(kUnknownAt);
constexpr drawfx::Iface kUnknown{"cIGZUnknown", 3, kUnknownSlots.data(), false, kDeclared};
// ifaces::cTSObject (190 slots): owners and holders.
constexpr At kOwnerAt[] = {{0, kQuery},
                           {9, {3, Ret::Int, true, "HeldObject", "uua"}},
                           {47, {0, Ret::Int, true, "GetObjectId", ""}},
                           {61, {0, Ret::Int, true, "GetObjectInfo", ""}},
                           {66, {0, Ret::Int, true, "ChildCount", ""}},
                           {69, {1, Ret::Int, true, "ChildAt", "u"}},
                           {98, {0, Ret::Int, true, "ObjectKind", ""}}};
constexpr auto kOwnerSlots = Plain<190>(kOwnerAt);
constexpr drawfx::Iface kOwner{"cTSObject", 190, kOwnerSlots.data(), false, kDeclared};
constexpr At kInfoAt[] = {{76, {0, Ret::Int, true, "Slot76", ""}}};
constexpr auto kInfoSlots = Plain<77>(kInfoAt);
constexpr drawfx::Iface kInfo{"TokenObjectInfo", 77, kInfoSlots.data(), false, kDeclared};
// ObjectTracker (7 slots) and ObjectTrackerHost (12 slots).
constexpr At kTrackerAt[] = {{1, kAddRef}, {2, kRelease}, {6, {0, Ret::Int, true, "GetHost", ""}}};
constexpr auto kTrackerSlots = Plain<7>(kTrackerAt);
constexpr drawfx::Iface kTracker{"ObjectTracker", 7, kTrackerSlots.data(), false, kDeclared};
constexpr At kHostAt[] = {{1, kAddRef},
                          {2, kRelease},
                          {7, {0, Ret::Int, true, "GetNextHost", ""}},
                          {11, {0, Ret::Int, true, "GetMainObject", ""}}};
constexpr auto kHostSlots = Plain<12>(kHostAt);
constexpr drawfx::Iface kHost{"ObjectTrackerHost", 12, kHostSlots.data(), false, kDeclared};
// The component face (20 slots) and its animation state (22 slots).
constexpr At kComponentAt[] = {{19, {0, Ret::Int, true, "Slot19", ""}}};
constexpr auto kComponentSlots = Plain<20>(kComponentAt);
constexpr drawfx::Iface kComponent{"Component1a34f3f4", 20, kComponentSlots.data(), false, kDeclared};
constexpr At kAnimAt[] = {{21, {0, Ret::Int, true, "Slot21", ""}}};
constexpr auto kAnimSlots = Plain<22>(kAnimAt);
constexpr drawfx::Iface kAnim{"AnimState", 22, kAnimSlots.data(), false, kDeclared};
// cIShadow (22 slots).
constexpr At kShadowAt[] = {{13, {0, Ret::Int, true, "Refresh", ""}}};
constexpr auto kShadowSlots = Plain<22>(kShadowAt);
constexpr drawfx::Iface kShadow{"cIShadow", 22, kShadowSlots.data(), false, kDeclared};
// The state service (50 slots), its object manager (8 slots), the lighting manager (14 slots), the scene manager.
constexpr At kStateAt[] = {{23, {6, Ret::Int, true, "FindResource", "sauuaa"}},
                           {42, {0, Ret::Int, true, "ObjectManager", ""}},
                           {49, {0, Ret::Int, true, "GetLightingManager", ""}}};
constexpr auto kStateSlots = Plain<50>(kStateAt);
constexpr drawfx::Iface kState{"StateService", 50, kStateSlots.data(), false, kDeclared};
constexpr At kObjectsAt[] = {{7, {1, Ret::Int, true, "Slot7", "u"}}};
constexpr auto kObjectsSlots = Plain<8>(kObjectsAt);
constexpr drawfx::Iface kObjects{"ObjectManager", 8, kObjectsSlots.data(), false, kDeclared};
constexpr At kLightingAt[] = {{12, {1, Ret::Int, true, "ResetObjectLighting", "a"}},
                              {13, {2, Ret::Int, true, "ApplyObjectLighting", "aa"}}};
constexpr auto kLightingSlots = Plain<14>(kLightingAt);
constexpr drawfx::Iface kLighting{"cILightingManager", 14, kLightingSlots.data(), false, kDeclared};
constexpr At kSceneAt[] = {{11, {2, Ret::Int, true, "Attach", "aa"}}};
constexpr auto kSceneSlots = Plain<12>(kSceneAt);
constexpr drawfx::Iface kScene{"SceneManager", 12, kSceneSlots.data(), false, kDeclared};
// Tree nodes (cICompositionTreeNode / cIRenderableNode, 87 slots): the model node, found nodes, parents, children, the
// walk's renderable nodes, root bones.
constexpr At kNodeAt[] = {{0, kQuery},
                          {1, kAddRef},
                          {2, kRelease},
                          {46, {1, Ret::Int, true, "RemoveChild", "a"}},
                          {54, kTransform},
                          {81, {1, Ret::Int, true, "SetLayerTag", "u"}},
                          {86, {1, Ret::Int, true, "GetLayerState", "a"}}};
constexpr auto kNodeSlots = Plain<87>(kNodeAt);
constexpr drawfx::Iface kNode{"cIRenderableNode", 87, kNodeSlots.data(), false, kDeclared};
// cISceneNodeIterator (7 slots).
constexpr At kIterAt[] = {{1, kAddRef},
                          {2, kRelease},
                          {4, {1, Ret::Int, true, "IsEqual", "a"}},
                          {5, {0, Ret::Int, true, "Get", ""}},
                          {6, {0, Ret::Int, true, "Next", ""}}};
constexpr auto kIterSlots = Plain<7>(kIterAt);
constexpr drawfx::Iface kIter{"cISceneNodeIterator", 7, kIterSlots.data(), false, kDeclared};
// cIViewerRefNodeRecursive (104 slots).
constexpr At kViewerAt[] = {{1, kAddRef}, {2, kRelease}, {103, {1, Ret::Int, true, "Slot103", "a"}}};
constexpr auto kViewerSlots = Plain<104>(kViewerAt);
constexpr drawfx::Iface kViewer{"cIViewerRefNodeRecursive", 104, kViewerSlots.data(), false, kDeclared};
// cIPartitionManager (81 slots) and cIRenderGroupRegistry (6 slots).
constexpr At kWallsAt[] = {{80, {3, Ret::Int, true, "GetLevelAt", "F3uu"}}};
constexpr auto kWallsSlots = Plain<81>(kWallsAt);
constexpr drawfx::Iface kWalls{"cIPartitionManager", 81, kWallsSlots.data(), false, kDeclared};
constexpr At kRegistryAt[] = {{3, {1, Ret::Int, true, "BitOfName", "s"}}};
constexpr auto kRegistrySlots = Plain<6>(kRegistryAt);
constexpr drawfx::Iface kRegistry{"cIRenderGroupRegistry", 6, kRegistrySlots.data(), false, kDeclared};

// ---- the world ----
constexpr uint32_t kObjectSize = 0x180;
constexpr uint32_t kFaceAtObject = 0x144, kAggregateAtObject = 0x13c;
constexpr uint32_t kStateCell = 0x10cc458, kSceneCell = 0x10cc460;
constexpr uint32_t kTrackerIid = 0x5a6216f6, kComponentIid = 0x1a34f3f4, kViewerIid = 0x0c152b84;
constexpr uint32_t kRenderableIid = 0x1c585e30, kFilterIid = 0x8a67504e;
constexpr unsigned kOwners = 3, kHolders = 4, kHeld = 3, kHosts = 3, kWalk = 4, kBounded = 3, kChildren = 3;

constexpr const char *kNames[] = {"chair",
                                  "chair_cres",
                                  "lamp_CRES",
                                  "_cres",
                                  "",
                                  "x_cres_cres",
                                  "cres",
                                  "a_rather_long_model_resource",
                                  "a_rather_long_model_resource_cres"};

struct alignas(16) Object {
    uint8_t bytes[kObjectSize];
    int32_t vbtable[3];
};
// An object reached through a virtual-base cast: its face, its vbptr (to {-4, 4}), its base.
struct Based {
    void *face;
    const int32_t *vbptr;
    void *base;
    int32_t vbtable[2];
};

struct World {
    Object object;
    Based held[kHeld];
    Based component;
    Fake primary, aggregate, face, info, tracker, componentFace, componentBase, anim, shadow, state, objects, lighting,
        scene, modelNode, found, parent, rootBone, walls, registry;
    Fake owners[kOwners], holders[kHolders], heldFaces[kHeld], heldBases[kHeld], hosts[kHosts];
    Fake children[kChildren], walk[kWalk], viewers[kWalk], bounded[kBounded], iters[3];
    // the face
    unsigned faceChildren;
    // owners: each one's children (an index into holders, -1 null, -2 the owner itself)
    int ownerChild[kOwners][5];
    // holders: the held object written (-1 none), counted
    int holderWrites[kHolders];
    // the state service
    int resourceMode; // 0 none written, 1 null written, 2 the resource (the model node) written
    // the walk
    unsigned walkCount, cursor;
    int32_t ground[3];
    uint32_t bit; // BitOfName's answer
    // stand-ins
    int rootBonePick; // FindRootBone: 0 null, 1 the root bone fake
    int foundMode;    // FindNodeOfKindByName: 0 nothing, 1 the found node written
    uint32_t foundAnswer;
    uint32_t layerAnswer[2];
};
World gw;

template <class T> T &At32(Object &o, uint32_t offset) { return *reinterpret_cast<T *>(o.bytes + offset); }
uint32_t Word(std::mt19937 &rng) { return uint32_t(rng()); }
uint32_t ByteWord(std::mt19937 &rng, uint32_t low) { return (Word(rng) & 0xffffff00u) | (low & 0xff); }
uint32_t AnyBool(std::mt19937 &rng) { return rng() % 3 == 0 ? 0u : rng() % 2 ? 1u : uint32_t(rng() % 255 + 1); }
uint32_t *Out(uint32_t word) { return reinterpret_cast<uint32_t *>(uintptr_t(word)); }

// ---- handlers ----
uint32_t LayerTag(Fake &self, const uint32_t *args)
{
    *Out(args[0]) = self.value[0];
    return self.value[1];
}
uint32_t Children(Fake &, const uint32_t *args)
{
    uint32_t *out = Out(args[0]);
    const uint32_t child = gw.faceChildren ? drawfx::P(&gw.children[gw.faceChildren - 1]) : 0u;
    out[0] = child;
    out[1] = child;
    out[2] = 0;
    return args[0];
}
uint32_t RemoveChild(Fake &, const uint32_t *)
{
    if (gw.faceChildren) --gw.faceChildren;
    return 0;
}
uint32_t HasChildren(Fake &self, const uint32_t *) { return (self.value[3] & ~0xffu) | (gw.faceChildren != 0); }
uint32_t Transform(Fake &self, const uint32_t *args)
{
    float *out = reinterpret_cast<float *>(uintptr_t(args[0]));
    for (unsigned k = 0; k < 7; ++k) out[k] = float(self.id) * 4.0f + float(k) * 0.25f + float(self.value[4] % 8);
    return args[0];
}
uint32_t ModelNode(Fake &self, const uint32_t *args)
{
    if (self.value[5] & 1) {
        *reinterpret_cast<void **>(uintptr_t(args[0])) = &gw.modelNode;
        ++gw.modelNode.refs;
    }
    return self.value[6];
}
uint32_t MakeIterator(Fake &, const uint32_t *args)
{
    const uint32_t *filter = Out(args[2]);
    drawfx::Note("filter", {filter[0], filter[1], filter[2]});
    uint32_t *out = Out(args[0]);
    for (unsigned k = 0; k < 3; ++k) {
        out[k] = drawfx::P(&gw.iters[k]);
        ++gw.iters[k].refs;
    }
    gw.cursor = 0;
    return args[0];
}
uint32_t IterEqual(Fake &self, const uint32_t *args)
{
    if (&self != &gw.iters[0] || args[0] != drawfx::P(&gw.iters[2])) drawfx::gErrors.emplace_back("IsEqual off the range");
    return (self.value[0] & ~0xffu) | (gw.cursor >= gw.walkCount);
}
uint32_t IterGet(Fake &, const uint32_t *) { return drawfx::P(&gw.walk[gw.cursor % kWalk]); }
uint32_t IterNext(Fake &, const uint32_t *)
{
    ++gw.cursor;
    return 0;
}
uint32_t ChildCount(Fake &self, const uint32_t *) { return self.value[0]; }
uint32_t ChildAt(Fake &self, const uint32_t *args)
{
    const unsigned o = unsigned(&self - gw.owners);
    const int c = args[0] < 5 ? gw.ownerChild[o][args[0]] : -1;
    return c == -2 ? drawfx::P(&self) : c < 0 ? 0u : drawfx::P(&gw.holders[c]);
}
uint32_t HeldObject(Fake &self, const uint32_t *args)
{
    const int h = gw.holderWrites[&self - gw.holders];
    if (h >= 0) {
        *reinterpret_cast<void **>(uintptr_t(args[2])) = &gw.held[h].face;
        ++gw.heldBases[h].refs;
    }
    return self.value[0];
}
uint32_t AggregateQuery(Fake &self, const uint32_t *args)
{
    if (args[0] == kComponentIid && (self.value[0] & 1)) {
        *reinterpret_cast<void **>(uintptr_t(args[1])) = &gw.component.face;
        ++gw.componentBase.refs;
    }
    return self.value[1];
}
uint32_t FindResource(Fake &, const uint32_t *args)
{
    void **out = reinterpret_cast<void **>(uintptr_t(args[4]));
    if (gw.resourceMode == 1) *out = nullptr;
    if (gw.resourceMode == 2) {
        *out = &gw.found;
        ++gw.found.refs;
    }
    return 0;
}
uint32_t LayerState(Fake &self, const uint32_t *args)
{
    uint32_t *out = Out(args[0]);
    out[0] = self.value[2];
    out[1] = self.value[3];
    return drawfx::P(gw.layerAnswer);
}
uint32_t Level(Fake &self, const uint32_t *) { return self.value[0]; }
uint32_t BitOfName(Fake &, const uint32_t *args)
{
    if (std::strcmp(reinterpret_cast<const char *>(uintptr_t(args[0])), "InvisInReflections") != 0)
        drawfx::gErrors.emplace_back("BitOfName asked for another group");
    return gw.bit;
}

// The filter's face as Slot103 is handed it: exercised through its own vtable, then freed.
uint32_t Slot103(Fake &, const uint32_t *args)
{
    auto *filter = reinterpret_cast<nGZSceneGraph::cIVisibilityQueryFilter *>(uintptr_t(args[0]));
    if (!filter) {
        drawfx::Note("filter", 0u);
        return 0;
    }
    const uint8_t *const base = reinterpret_cast<const uint8_t *>(filter) - 8;
    auto count = [&] { return *reinterpret_cast<const uint32_t *>(base + 4); };
    drawfx::Note("filter made", {count(), *reinterpret_cast<const uint32_t *>(base + 0xc)});
    static const uint32_t kIids[] = {kFilterIid, 1u, 0x12345678u};
    for (uint32_t iid : kIids) {
        void *out = reinterpret_cast<void *>(uintptr_t(0x0badf00d));
        const bool answer = filter->QueryInterface(iid, &out);
        const uint32_t at = out == reinterpret_cast<void *>(uintptr_t(0x0badf00d))
                                ? 0xffffffffu
                                : uint32_t(reinterpret_cast<const uint8_t *>(out) - base);
        drawfx::Note("filter query", {iid, uint32_t(answer), at, count()});
    }
    for (Fake &b : gw.bounded) {
        const bool drawn = filter->Accept(reinterpret_cast<nGZSceneGraph::cIBoundedNode *>(&b), &gw.state);
        drawfx::Note("accept", {uint32_t(drawn), count()});
    }
    drawfx::Note("addref", filter->AddRef());
    for (unsigned k = 0; k < 8; ++k)
        if (filter->Release() == 0) break;
    return 0;
}

// ---- stand-ins (both sides) ----
void *StandWalls() { return &gw.walls; }
int32_t *__cdecl StandGround(int32_t *out, const float *in)
{
    drawfx::Note("ground of", {std::bit_cast<uint32_t>(in[0]), std::bit_cast<uint32_t>(in[1]), std::bit_cast<uint32_t>(in[2])});
    std::memcpy(out, gw.ground, sizeof(gw.ground));
    return out;
}
int32_t __cdecl StandSky(int32_t sample)
{
    drawfx::Note("sky sample", uint32_t(sample));
    return sample * 7 + 3;
}
nGZSceneGraph::cIRenderGroupRegistry *StandRegistry()
{
    return reinterpret_cast<nGZSceneGraph::cIRenderGroupRegistry *>(&gw.registry);
}
void *__cdecl StandRootBone(cIGZUnknown *node)
{
    drawfx::Note("root bone of", drawfx::P(node));
    return gw.rootBonePick ? &gw.rootBone : nullptr;
}
bool StandFindKind(const char *name, nGZSceneGraph::cICompositionTreeNode *node, int32_t skipFlag, uint32_t iid, void **out)
{
    sgfx::NoteText("find name", name);
    drawfx::Note("find", {drawfx::P(node), uint32_t(skipFlag), iid});
    if (gw.foundMode) {
        *out = &gw.found;
        ++gw.found.refs;
    }
    return (gw.foundAnswer & 0xff) != 0;
}
void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

void Build(uint32_t, drawfx::Cells &cells)
{
    World &w = gw;
    std::memset(&w.object, 0, sizeof(w.object));
    uint32_t id = 100;
    for (Fake *f : {&w.primary}) f->Reset<kPrimary>(id++);
    w.aggregate.Reset<kUnknown>(id++);
    w.face.Reset<kFace>(id++);
    w.info.Reset<kInfo>(id++);
    w.tracker.Reset<kTracker>(id++);
    w.componentFace.Reset<kComponent>(id++);
    w.componentBase.Reset<kUnknown>(id++);
    w.anim.Reset<kAnim>(id++);
    w.shadow.Reset<kShadow>(id++);
    w.state.Reset<kState>(id++);
    w.objects.Reset<kObjects>(id++);
    w.lighting.Reset<kLighting>(id++);
    w.scene.Reset<kScene>(id++);
    for (Fake *f : {&w.modelNode, &w.found, &w.parent, &w.rootBone}) f->Reset<kNode>(id++);
    w.walls.Reset<kWalls>(id++);
    w.registry.Reset<kRegistry>(id++);
    for (Fake &f : w.owners) f.Reset<kOwner>(id++);
    for (Fake &f : w.holders) f.Reset<kOwner>(id++);
    for (Fake &f : w.heldFaces) f.Reset<kFace>(id++);
    for (Fake &f : w.heldBases) f.Reset<kUnknown>(id++);
    for (Fake &f : w.hosts) f.Reset<kHost>(id++);
    for (Fake &f : w.children) f.Reset<kNode>(id++);
    for (Fake &f : w.walk) f.Reset<kNode>(id++);
    for (Fake &f : w.viewers) f.Reset<kViewer>(id++);
    for (Fake &f : w.bounded) f.Reset<kUnknown>(id++);
    for (Fake &f : w.iters) f.Reset<kIter>(id++);
    cells.Set(kStateCell, drawfx::P(&w.state));
    cells.Set(kSceneCell, drawfx::P(&w.scene));
}

void Embed(Based &b, Fake &face, Fake &base)
{
    b.vbtable[0] = -4;
    b.vbtable[1] = 4;
    b.vbptr = b.vbtable;
    face.Embed(&b.face);
    base.Embed(&b.base);
}

void Fill(std::mt19937 &rng)
{
    World &w = gw;
    Object &o = w.object;
    for (uint32_t at = 8; at < kObjectSize; at += 4) At32<uint32_t>(o, at) = Word(rng);
    o.vbtable[0] = -4;
    o.vbtable[1] = int32_t(kAggregateAtObject) - 4;
    o.vbtable[2] = int32_t(kFaceAtObject) - 4;
    w.primary.Embed(o.bytes);
    At32<const int32_t *>(o, 4) = o.vbtable;
    w.aggregate.Embed(o.bytes + kAggregateAtObject);
    w.face.Embed(o.bytes + kFaceAtObject);
    At32<void *>(o, 0x88) = &w.owners[rng() % kOwners];
    At32<void *>(o, 0x8c) = rng() % 3 ? static_cast<void *>(&w.shadow) : nullptr;

    // the primary and the aggregate
    w.primary.value[0] = Word(rng);
    w.primary.value[1] = ByteWord(rng, AnyBool(rng));
    w.primary.On(12, LayerTag);
    w.aggregate.value[0] = rng() % 3 != 0;
    // a QueryInterface that answers true has written its out (read unchecked)
    w.aggregate.value[1] = ByteWord(rng, !w.aggregate.value[0] ? 0u : rng() % 4 ? 1u : AnyBool(rng));
    w.aggregate.On(0, AggregateQuery);
    Embed(w.component, w.componentFace, w.componentBase);
    w.componentFace.Returns(19, drawfx::P(&w.anim));
    // the original tests the whole word, so some nonzero answers have a zero low byte
    w.anim.Returns(21, rng() % 3 == 0 ? 0u : rng() % 3 == 0 ? 1u : rng() % 2 ? (Word(rng) & ~0xffu) | 0x100u : Word(rng));

    // the face
    w.faceChildren = rng() % 4;
    w.face.value[3] = Word(rng);
    w.face.value[4] = Word(rng);
    w.face.value[5] = rng() % 4 != 0;
    // the narrowing: slot 125 answering true has written the node (read unchecked)
    w.face.value[6] = ByteWord(rng, !w.face.value[5] ? 0u : rng() % 4 ? 1u : AnyBool(rng));
    w.face.Returns(34, rng() % 3 ? drawfx::P(&w.parent) : 0u);
    w.face.On(42, Children);
    w.face.On(44, MakeIterator);
    w.face.On(46, RemoveChild);
    w.face.On(52, HasChildren);
    w.face.On(54, Transform);
    const unsigned ownerPick = rng() % (kOwners + 1);
    w.face.Returns(120, ownerPick < kOwners ? drawfx::P(&w.owners[ownerPick]) : 0u);
    w.face.On(125, ModelNode);

    // owners and holders
    w.info.Returns(76, Word(rng));
    for (unsigned i = 0; i < kOwners; ++i) {
        Fake &f = w.owners[i];
        if (rng() % 2) f.AddFace(kTrackerIid, w.tracker);
        f.Returns(47, Word(rng));
        f.Returns(61, drawfx::P(&w.info));
        f.value[0] = rng() % 6 == 0 ? uint32_t(-1) - rng() % 2 : rng() % 5;
        f.On(66, ChildCount);
        for (int &c : w.ownerChild[i]) {
            const unsigned r = rng() % 6;
            c = r == 0 ? -1 : r == 1 ? -2 : int(rng() % kHolders);
        }
        f.On(69, ChildAt);
        f.Returns(98, rng() % 2 ? 2u : rng() % 2 ? 0x13u : 0x102u);
    }
    for (unsigned i = 0; i < kHolders; ++i) {
        w.holderWrites[i] = rng() % 4 == 0 ? -1 : int(rng() % kHeld);
        // the narrowing: a holder that answers true has written its object (the original reads it unchecked)
        w.holders[i].value[0] = ByteWord(rng, w.holderWrites[i] < 0 ? 0u : rng() % 4 ? 1u : AnyBool(rng));
        w.holders[i].On(9, HeldObject);
    }
    for (unsigned i = 0; i < kHeld; ++i) Embed(w.held[i], w.heldFaces[i], w.heldBases[i]);

    // the tracker and its hosts: a chain without self links
    const unsigned chain = 1 + rng() % kHosts;
    w.tracker.Returns(6, drawfx::P(&w.hosts[0]));
    for (unsigned i = 0; i < kHosts; ++i) {
        w.hosts[i].Returns(7, i + 1 < chain ? drawfx::P(&w.hosts[i + 1]) : 0u);
        w.hosts[i].Returns(11, drawfx::P(&w.owners[rng() % kOwners]));
    }
    if (rng() % 2) w.hosts[0].Returns(11, w.face.ret[120] ? w.face.ret[120] : drawfx::P(&w.owners[0]));

    // services
    w.resourceMode = rng() % 3;
    w.state.On(23, FindResource);
    w.state.Returns(42, rng() % 3 ? drawfx::P(&w.objects) : 0u);
    w.state.Returns(49, drawfx::P(&w.lighting));
    w.rootBonePick = rng() % 2;
    w.foundMode = rng() % 3 != 0;
    // as the real search: true only with the node written (its QueryInterface's answer)
    w.foundAnswer = ByteWord(rng, !w.foundMode ? 0u : rng() % 4 ? 1u : AnyBool(rng));
    w.rootBone.On(54, Transform);
    w.rootBone.value[4] = Word(rng);

    // the walk
    w.walkCount = rng() % (kWalk + 1);
    w.iters[0].value[0] = Word(rng);
    w.iters[0].On(4, IterEqual);
    w.iters[0].On(5, IterGet);
    w.iters[0].On(6, IterNext);
    for (unsigned i = 0; i < kWalk; ++i) {
        Fake &n = w.walk[i];
        n.value[2] = Word(rng);
        n.value[3] = Word(rng);
        n.value[4] = Word(rng);
        n.On(54, Transform);
        n.On(86, LayerState);
        if (rng() % 2) n.AddFace(kViewerIid, w.viewers[i]);
        w.viewers[i].On(103, Slot103);
    }
    for (Fake &b : w.bounded)
        if (rng() % 3) b.AddFace(kRenderableIid, w.walk[rng() % kWalk]);
    w.layerAnswer[0] = Word(rng);
    w.layerAnswer[1] = Word(rng);
    for (int32_t &g : w.ground) g = int32_t(rng() % 64) - 8;
    w.walls.value[0] = Word(rng);
    w.walls.On(80, Level);
    w.registry.On(3, BitOfName);
    w.bit = rng() % 40;
}

void NoteWorld()
{
    World &w = gw;
    drawfx::Call c;
    c.note = "counts";
    for (const Fake *f : {&w.aggregate, &w.face, &w.tracker, &w.componentBase, &w.modelNode, &w.found, &w.parent,
                          &w.rootBone})
        c.words.push_back(uint32_t(f->refs));
    for (const Fake *arr : {w.owners, w.hosts, w.children})
        for (unsigned i = 0; i < 3; ++i) c.words.push_back(uint32_t(arr[i].refs));
    for (const Fake &f : w.heldBases) c.words.push_back(uint32_t(f.refs));
    for (const Fake &f : w.walk) c.words.push_back(uint32_t(f.refs));
    for (const Fake &f : w.viewers) c.words.push_back(uint32_t(f.refs));
    for (const Fake &f : w.iters) c.words.push_back(uint32_t(f.refs));
    c.words.push_back(w.faceChildren);
    drawfx::gLog.push_back(std::move(c));
    drawfx::Call o;
    o.note = "object";
    for (uint32_t at = 0; at < kObjectSize; at += 4) o.words.push_back(At32<uint32_t>(w.object, at));
    drawfx::gLog.push_back(std::move(o));
}

using NameFn = uint8_t(__fastcall *)(void *, void *, const char *);
using DetachFn = void(__fastcall *)(void *, void *, const char *);
using V0 = void(__fastcall *)(void *, void *);
using HeldFn = void(__stdcall *)(ifaces::cTSObject *);

difftest::Context *gCtx;
template <class F, class G> F Body(bool original, uint32_t rva, G ours)
{
    return original ? gCtx->Original<F>(rva) : reinterpret_cast<F>(ours);
}

constexpr unsigned kCases = 6;
void RunCase(unsigned which, bool original, std::mt19937 &rng)
{
    World &w = gw;
    Fill(rng);
    void *const face = w.object.bytes + kFaceAtObject;
    const char *const name = kNames[rng() % std::size(kNames)];
    switch (which) {
    case 0: drawfx::Note("result", Body<NameFn>(original, 0x258cc0, &B::AttachModelResource)(face, nullptr, name)); break;
    case 1: Body<DetachFn>(original, 0x25b3f0, &B::DetachModelResource)(face, nullptr, name); break;
    case 2:
        // the narrowing: with an object manager the face's owner is read unchecked
        if (w.state.ret[42] && !w.face.ret[120]) w.face.Returns(120, drawfx::P(&w.owners[0]));
        Body<V0>(original, 0x260d70, &B::Unload)(face, nullptr);
        break;
    case 3:
        Body<HeldFn>(original, 0x25cff0, &nTSSG::RefreshHeldObjects)(
            reinterpret_cast<ifaces::cTSObject *>(&w.owners[rng() % kOwners]));
        break;
    case 4: Body<V0>(original, 0x25f740, &B::Refresh)(face, nullptr); break;
    case 5: Body<V0>(original, 0x265d20, &B::UpdateLayerTags)(face, nullptr); break;
    }
    NoteWorld();
}

} // namespace

// Verifies (lane 261126t): cObject's AttachModelResource 0x258cc0, DetachModelResource 0x25b3f0, Unload 0x260d70,
// Refresh 0x25f740, UpdateLayerTags 0x265d20 and RefreshHeldObjects 0x25cff0.
DIFF_TEST(SG_ObjectModelTree, 0x25f740)
{
    gCtx = &ctx;
    shape::StandIn walls{0x20de97u, &GetWallPartitions, &StandWalls};
    shape::StandIn ground{0x7ddd90u, &worldheights::WithLevelOfGround, &StandGround};
    shape::StandIn sky{0x3a97d0u, &nTSSG::SkySampleKey, &StandSky};
    shape::StandIn registry{0xaeb370u, &nGZSceneGraph::RenderGroupRegistry, &StandRegistry};
    shape::StandIn rootBone{0x3ace40u, &nTSSG::FindRootBone, &StandRootBone};
    shape::StandIn findKind{0xae7820u, &nGZSceneGraph::FindNodeOfKindByName, &StandFindKind};
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    unsigned reached[kCases] = {};
    sgfx::CheckSides(ctx, "cObject model tree", kCases * 400,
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
