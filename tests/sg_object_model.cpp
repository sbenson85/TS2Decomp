// nTSSG::cObject's model and look bodies (lane 261126q; src/sg/cObjectModel.h) against the original: the cIObject slots
// LoadModel (78) 0x258e10, SetColor (93) 0x265a30 and SetDrawMode (94) 0x265ff0 (`this` = the object + 0x144), and the
// tree walks FindEffectsExtension 0x267560, ReplaceLayerBitsInTree 0x267400 and SetColourInTree 0x267490.
//
// The world (cleared at each side's start, filled from the seed's rng alike on both sides):
//   The object    0x180 bytes laid out as cObject (sg/cObject.h cObjectMembers): the primary fake at +0 (slot 5 logged),
//                 its vbptr at +4 ({-4, aggregate, face}), the cIObject face fake at +0x144; +0x7c (mHasName) 0 or 1,
//                 +0x83 a byte, the owner at +0x88 one of two owner fakes or null, the shadow at +0x8c a fake or null,
//                 the model name at +0x9c a real cRZString (the image's table, a text of at most 15 characters or none),
//                 the colour +0xe4 (sometimes the colour the case sets), the draw mode +0xe8 (0-13, sometimes the case's),
//                 +0x134 0, 1 or another byte; the other words random.
//   The tree      the face and six node fakes (cIRenderableNode): each node's parent the face or an earlier node; each
//                 parent's GetChildren (42) writes {first, first, end} to its hidden out, the end null or a stop fake
//                 (the last child's GetNextSibling, 38, answers that end); TestFlag (48) answers flags 4 and 0xf from a
//                 mask (a byte with bits above it), any other flag logged and answered from a third bit. SetAttribute (7)
//                 notes the event (its table, its four floats); AddLayerBits (78) and RemoveLayerBits (80) log.
//   The face      also FindExtension (24: the effects extension or nothing, its answer a word), HasChildren (52: a
//                 count of children, a byte with bits above it), RemoveChild (46: one fewer), SetOption (96) logged with the draw mode it sees,
//                 GetOwner (120: the first owner).
//   Effects       laid out as FindExtension hands it (face, vbptr to {-4, 4}, the cIExtension base, counted); slot 12
//                 notes the float its second argument points at, 14 and 15 log.
//   Owners        ifaces::cTSObject: 39 logged, GetObjectInfo (61) an info fake (76: a key word), GetName (92) a text,
//                 ObjectKind (98) 0x13 or another.
//   Services      the state service at cell 0x10cc458 (23: notes the name, the key, the owner's name, and hands the
//                 resource fake counted or nothing; 78: writes a planted colour to its out and answers the out or a
//                 planted table), the scene manager at cell 0x10cc460 (11 logged; a quarter of the seeds it clears +0x7c, as an unload would). The resource: 64 a word, 2 counted.
// Stand-ins (both sides; each ours): ModelName 0x25a3d0 (notes its arguments, may write a text into the name, answers a
// planted bool), UndoAllSkins 0xaea5c0, AddSkinExtension 0xae9da0, ResetShapesInTree 0xae7e60 (each noted),
// RenderGroupRegistry 0xaeb370 (a registry fake whose BitOfName, 3, answers each group name a planted bit, 32 and above
// included); 0x259b00 SubtreeHasShapes (lane 261126s's, ours) is stood in on both sides (noted; a byte answer with bits above it). Each
// case notes the result, every fake's count, and the object's words, its name as text.
//
// Narrowings (each beyond what the game ensures; see docs/subsystems/scenegraph.md, lane 261126q):
//   - LoadModel: the face's owner (GetOwner) is never null and has an object info: the original calls both unchecked.
//   - SetDrawMode, modes 10-12: the object's owner (+0x88) is never null: the original calls its ObjectKind unchecked.
//   - The model name's bytes past its terminator are not compared (its text, size and capacity are); names stay within
//     the small buffer (a longer one leaves it, and the image's string frees through the image's heap).
//   - +0x7c is a bool (0 or 1), as every writer stores it.
//   - Primary slot 5's argument is compared by its low byte: the original pushes it with stale bits above (an output
//     the original does not determine: `sete byte [ebp-0x28]` at 0x258e43, `push dword [ebp-0x28]` at 0x25930d).
#include "code_patch.h"
#include "difftest.h"
#include "sgfx.h"

#include "rz/cRZString.h"
#include "sg/SGUtilities.h"
#include "sg/cObjectModel.h"
#include "sg/cObjectPlacement.h"
#include "sg/cObjectShadowSetup.h"
#include "sg/cRenderGroupNameIterator.h"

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
constexpr Slot kAddRef{0, Ret::Int, true, "AddRef", ""};
constexpr Slot kRelease{0, Ret::Int, true, "Release", ""};

// The tree's slots (cIRenderableNode and cIObject alike).
constexpr Slot kSetAttribute{3, Ret::Int, true, "SetAttribute", "uua"};
constexpr Slot kNextSibling{0, Ret::Int, true, "GetNextSibling", ""};
constexpr Slot kGetChildren{1, Ret::Int, true, "GetChildren", "a"};
constexpr Slot kTestFlag{1, Ret::Int, true, "TestFlag", "u"};
constexpr Slot kAddLayers{1, Ret::Int, true, "AddLayerBits", "u"};
constexpr Slot kRemoveLayers{1, Ret::Int, true, "RemoveLayerBits", "u"};
// cIObject (135 slots).
constexpr At kFaceAt[] = {
    {7, kSetAttribute},
    {24, {3, Ret::Int, true, "FindExtension", "uaa"}},
    {38, kNextSibling},
    {42, kGetChildren},
    {46, {1, Ret::Int, true, "RemoveChild", "a"}},
    {48, kTestFlag},
    {52, {0, Ret::Int, true, "HasChildren", ""}},
    {78, kAddLayers},
    {80, kRemoveLayers},
    {96, {2, Ret::Int, true, "SetOption", "uu"}},
    {120, {0, Ret::Int, true, "GetOwner", ""}},
};
constexpr auto kFaceSlots = Plain<135>(kFaceAt);
constexpr drawfx::Iface kFace{"cIObject", 135, kFaceSlots.data(), false, kDeclared};
// cIRenderableNode (81 slots).
constexpr At kNodeAt[] = {{7, kSetAttribute}, {38, kNextSibling}, {42, kGetChildren},
                          {48, kTestFlag},    {78, kAddLayers},   {80, kRemoveLayers}};
constexpr auto kNodeSlots = Plain<81>(kNodeAt);
constexpr drawfx::Iface kNode{"cIRenderableNode", 81, kNodeSlots.data(), false, kDeclared};
// cObject's own primary table (13 slots).
// Slot 5's argument is a byte (the original pushes it with stale bits above it): its low byte is compared.
constexpr At kPrimaryAt[] = {{5, {1, Ret::Int, true, "PrimarySlot5", "b"}}};
constexpr auto kPrimarySlots = Plain<13>(kPrimaryAt);
constexpr drawfx::Iface kPrimary{"cObjectOwnVirtuals", 13, kPrimarySlots.data(), false, kDeclared};
// cITSEffectsExtension (23 slots) and its cIExtension base.
constexpr At kEffectsAt[] = {{12, {3, Ret::Int, true, "Slot12", "uau"}},
                             {14, {0, Ret::Int, true, "Slot14", ""}},
                             {15, {0, Ret::Int, true, "Slot15", ""}}};
constexpr auto kEffectsSlots = Plain<23>(kEffectsAt);
constexpr drawfx::Iface kEffects{"cITSEffectsExtension", 23, kEffectsSlots.data(), false, kDeclared};
constexpr At kExtensionAt[] = {{1, kAddRef}, {2, kRelease}};
constexpr auto kExtensionSlots = Plain<27>(kExtensionAt);
constexpr drawfx::Iface kExtension{"cIExtension", 27, kExtensionSlots.data(), false, kDeclared};
// ifaces::cTSObject (190 slots) and its object info.
// Slot 39 is SetCastsShadow(uint8_t casts) (0x5455e0): only the low byte is read; upper 24 bits on x86 stack are ABI padding.
constexpr At kOwnerAt[] = {{39, {1, Ret::Int, true, "SetCastsShadow", "b"}},
                           {61, {0, Ret::Int, true, "GetObjectInfo", ""}},
                           {92, {0, Ret::Int, true, "GetName", ""}},
                           {98, {0, Ret::Int, true, "ObjectKind", ""}}};
constexpr auto kOwnerSlots = Plain<190>(kOwnerAt);
constexpr drawfx::Iface kOwner{"cTSObject", 190, kOwnerSlots.data(), false, kDeclared};
constexpr At kInfoAt[] = {{76, {0, Ret::Int, true, "Slot76", ""}}};
constexpr auto kInfoSlots = Plain<77>(kInfoAt);
constexpr drawfx::Iface kInfo{"TokenObjectInfo", 77, kInfoSlots.data(), false, kDeclared};
// cIShadow (22 slots).
constexpr At kShadowAt[] = {{8, {0, Ret::Int, true, "Slot8", ""}}, {9, {0, Ret::Int, true, "Slot9", ""}}};
constexpr auto kShadowSlots = Plain<22>(kShadowAt);
constexpr drawfx::Iface kShadow{"cIShadow", 22, kShadowSlots.data(), false, kDeclared};
// The state service (79 slots): 23 the resource of a kind under a name, 78 a colour by index.
constexpr At kStateAt[] = {{23, {6, Ret::Int, true, "FindResource", "sauuas"}},
                           {78, {2, Ret::Int, true, "Colour", "au"}}};
constexpr auto kStateSlots = Plain<79>(kStateAt);
constexpr drawfx::Iface kState{"StateService", 79, kStateSlots.data(), false, kDeclared};
// The scene manager (12 slots): 11 the resource's tree attached under a node.
constexpr At kSceneAt[] = {{11, {2, Ret::Int, true, "Attach", "aa"}}};
constexpr auto kSceneSlots = Plain<12>(kSceneAt);
constexpr drawfx::Iface kScene{"SceneManager", 12, kSceneSlots.data(), false, kDeclared};
// The resource (cIResourceNode, 65 slots).
constexpr At kResourceAt[] = {{1, kAddRef}, {2, kRelease}, {64, {0, Ret::Int, true, "Slot64", ""}}};
constexpr auto kResourceSlots = Plain<65>(kResourceAt);
constexpr drawfx::Iface kResource{"cIResourceNode", 65, kResourceSlots.data(), false, kDeclared};
// cIRenderGroupRegistry (6 slots): 3 BitOfName.
constexpr At kRegistryAt[] = {{3, {1, Ret::Int, true, "BitOfName", "s"}}};
constexpr auto kRegistrySlots = Plain<6>(kRegistryAt);
constexpr drawfx::Iface kRegistry{"cIRenderGroupRegistry", 6, kRegistrySlots.data(), false, kDeclared};

// ---- the world ----
constexpr uint32_t kObjectSize = 0x180;
constexpr uint32_t kFaceAtObject = 0x144, kAggregateFace = 0x13c, kNameAt = 0x9c;
constexpr unsigned kNodes = 6, kFaceIndex = kNodes;
constexpr uint32_t kStateCell = 0x10cc458, kSceneCell = 0x10cc460;
constexpr uint32_t kEffectsIid = 0x0bb263d5;

constexpr const char *kGroups[] = {"WireframeStyle", "Additive", "ShapeColor", "WhiteAmbient",
                                   "Hover",          "MaskFade", "WeatherLight"};
// Model names (at most 15 characters): plain, with the suffix ("_cres" matched case-sensitively), the null model.
constexpr const char *kNames[] = {"chair",     "chair_cres", "nullModel", "NULLMODEL",    "nullModel_cres",
                                  "lamp_CRES", "_cres",      "",          "x_cres_cres"};
constexpr const char *kOwnerNames[] = {"Dining Chair", "", "Lamp"};

struct alignas(16) Object {
    uint8_t bytes[kObjectSize];
    int32_t vbtable[3];
};
// The effects extension as FindExtension hands it: its face, its vbptr (to {-4, 4}), its cIExtension base.
struct EffectsBuffer {
    void *face;
    const int32_t *vbptr;
    void *base;
    int32_t vbtable[2];
};

struct World {
    Object object;
    EffectsBuffer effectsBuffer;
    Fake primary, face, effects, extension, owner, otherOwner, info, otherInfo, shadow, state, scene, resource,
        registry, stop;
    Fake nodes[kNodes];
    // the tree: each node's parent (kFaceIndex: the face), each parent's first child (-1 none), each node's next sibling
    // (-1 none), whether a parent's range ends at the stop fake
    unsigned parent[kNodes];
    int first[kNodes + 1];
    int next[kNodes];
    bool stopEnd[kNodes + 1];
    unsigned faceChildren; // HasChildren's count
    bool effectsFound;
    // the state service
    bool resourceFound, resourceWritesNull;
    bool attachUnloads; // the scene manager's Attach clears +0x7c
    float stateColours[8][4];
    float stateTable[8][4];
    bool stateAnswersTable;
    // stand-ins
    const char *modelText; // ModelName's text (null: writes none)
    uint32_t modelAnswer;
    uint32_t castsWord;
    uint32_t groupBits[std::size(kGroups)];
    float colour[4]; // SetColourInTree's
};
World gw;

template <class T> T &At32(Object &o, uint32_t offset) { return *reinterpret_cast<T *>(o.bytes + offset); }
uint32_t Word(std::mt19937 &rng) { return uint32_t(rng()); }
uint32_t ByteWord(std::mt19937 &rng, uint32_t low) { return (Word(rng) & 0xffffff00u) | (low & 0xff); }
uint32_t AnyBool(std::mt19937 &rng) { return rng() % 3 == 0 ? 0u : rng() % 2 ? 1u : uint32_t(rng() % 255 + 1); }
float Unit(std::mt19937 &rng) { return float(rng() % 256) / 255.0f + (rng() % 4 ? 0.0f : 0.125f); }
cRZString *NameOf(Object &o) { return reinterpret_cast<cRZString *>(o.bytes + kNameAt); }

// A tree fake's index (kFaceIndex for the face).
unsigned IndexOf(const Fake &f) { return &f == &gw.face ? kFaceIndex : unsigned(&f - gw.nodes); }
uint32_t EndOf(unsigned p) { return gw.stopEnd[p] ? drawfx::P(&gw.stop) : 0u; }
Fake *NodeAt(int i) { return i < 0 ? nullptr : &gw.nodes[i]; }

// ---- handlers ----
uint32_t Children(Fake &self, const uint32_t *args)
{
    const unsigned p = IndexOf(self);
    uint32_t *out = reinterpret_cast<uint32_t *>(uintptr_t(args[0]));
    const uint32_t firstChild = gw.first[p] >= 0 ? drawfx::P(NodeAt(gw.first[p])) : EndOf(p);
    out[0] = firstChild;
    out[1] = firstChild;
    out[2] = EndOf(p);
    return args[0];
}
uint32_t NextSibling(Fake &self, const uint32_t *)
{
    const unsigned i = IndexOf(self);
    if (i == kFaceIndex) return 0;
    return gw.next[i] >= 0 ? drawfx::P(NodeAt(gw.next[i])) : EndOf(gw.parent[i]);
}
// value[0]: bit 0 flag 4, bit 1 flag 0xf, bit 2 any other; value[1] the bits above the byte.
uint32_t TestFlag(Fake &self, const uint32_t *args)
{
    const uint32_t bit = args[0] == 4 ? self.value[0] & 1 : args[0] == 0xf ? self.value[0] >> 1 & 1 : self.value[0] >> 2 & 1;
    return (self.value[1] & ~0xffu) | bit;
}
uint32_t SetAttribute(Fake &, const uint32_t *args)
{
    const uint32_t *event = reinterpret_cast<const uint32_t *>(uintptr_t(args[2]));
    drawfx::Note("event", {drawfx::Norm(event[0]), event[1], event[2], event[3], event[4]});
    return 0;
}
uint32_t FindExtension(Fake &self, const uint32_t *args)
{
    if (args[0] == kEffectsIid && gw.effectsFound) {
        *reinterpret_cast<void **>(uintptr_t(args[1])) = &gw.effectsBuffer.face;
        ++gw.extension.refs;
    }
    return self.value[2];
}
uint32_t HasChildren(Fake &self, const uint32_t *) { return (self.value[3] & ~0xffu) | (gw.faceChildren != 0); }
uint32_t RemoveChild(Fake &, const uint32_t *)
{
    if (gw.faceChildren) --gw.faceChildren;
    return 0;
}
// The object's draw mode as SetOption sees it (a SetOption reading it would see the store or not).
uint32_t SetOption(Fake &, const uint32_t *)
{
    drawfx::Note("mode at option", At32<uint32_t>(gw.object, 0xe8));
    return 0;
}
// The scene manager's Attach may take the model apart again (+0x7c cleared), as a re-entrant unload would, so
// LoadModel's recheck of +0x7c is reached.
uint32_t Attach(Fake &, const uint32_t *)
{
    if (gw.attachUnloads) At32<uint8_t>(gw.object, 0x7c) = 0;
    return 0;
}
uint32_t EffectsSlot12(Fake &, const uint32_t *args)
{
    drawfx::Note("effects value", *reinterpret_cast<const uint32_t *>(uintptr_t(args[1])));
    return 0;
}
uint32_t FindResource(Fake &, const uint32_t *args)
{
    drawfx::Note("key", *reinterpret_cast<const uint32_t *>(uintptr_t(args[1])));
    void **out = reinterpret_cast<void **>(uintptr_t(args[4]));
    if (gw.resourceFound) {
        *out = &gw.resource;
        ++gw.resource.refs;
    } else if (gw.resourceWritesNull) {
        *out = nullptr;
    }
    return 0;
}
uint32_t StateColour(Fake &, const uint32_t *args)
{
    const unsigned index = args[1] & 7;
    std::memcpy(reinterpret_cast<void *>(uintptr_t(args[0])), gw.stateColours[index], 16);
    return gw.stateAnswersTable ? drawfx::P(gw.stateTable[index]) : args[0];
}
uint32_t BitOfName(Fake &, const uint32_t *args)
{
    const char *name = reinterpret_cast<const char *>(uintptr_t(args[0]));
    for (size_t k = 0; k < std::size(kGroups); ++k)
        if (std::strcmp(name, kGroups[k]) == 0) return gw.groupBits[k];
    drawfx::gErrors.emplace_back("BitOfName asked for a group the test does not know");
    return 0;
}

// ---- stand-ins (both sides) ----
bool __cdecl StandModelName(cRZString *out, ifaces::cTSObject *object)
{
    drawfx::Note("model name", {drawfx::P(out), drawfx::P(object)});
    if (gw.modelText) out->mString.assign(gw.modelText);
    return gw.modelAnswer & 1;
}
void __cdecl StandUndo(nGZSceneGraph::cIObjectGraphNode *node) { drawfx::Note("undo skins", drawfx::P(node)); }
nGZSceneGraph::cISkinExtension *__cdecl StandAddSkin(nGZSceneGraph::cICompositionTreeNode *node, const char *name,
                                                     uint32_t word, int32_t filter)
{
    drawfx::Note("add skin", {drawfx::P(node), word, uint32_t(filter)});
    sgfx::NoteText("add skin name", name);
    return nullptr;
}
void __cdecl StandResetShapes(nGZSceneGraph::cICompositionTreeNode *node) { drawfx::Note("reset shapes", drawfx::P(node)); }
uint32_t __cdecl StandCasts(void *node)
{
    drawfx::Note("casts shadow", drawfx::P(node));
    return gw.castsWord;
}
nGZSceneGraph::cIRenderGroupRegistry *StandRegistry()
{
    return reinterpret_cast<nGZSceneGraph::cIRenderGroupRegistry *>(&gw.registry);
}

void Build(uint32_t, drawfx::Cells &cells)
{
    World &w = gw;
    std::memset(&w.object, 0, sizeof(w.object));
    std::memset(&w.effectsBuffer, 0, sizeof(w.effectsBuffer));
    w.primary.Reset<kPrimary>(100);
    w.face.Reset<kFace>(101);
    w.effects.Reset<kEffects>(102);
    w.extension.Reset<kExtension>(103);
    w.owner.Reset<kOwner>(104);
    w.otherOwner.Reset<kOwner>(105);
    w.info.Reset<kInfo>(106);
    w.otherInfo.Reset<kInfo>(107);
    w.shadow.Reset<kShadow>(108);
    w.state.Reset<kState>(109);
    w.scene.Reset<kScene>(110);
    w.resource.Reset<kResource>(111);
    w.registry.Reset<kRegistry>(112);
    w.stop.Reset<kNode>(113);
    for (unsigned i = 0; i < kNodes; ++i) w.nodes[i].Reset<kNode>(120 + i);
    cells.Set(kStateCell, drawfx::P(&w.state));
    cells.Set(kSceneCell, drawfx::P(&w.scene));
}

void FillTreeFake(std::mt19937 &rng, Fake &f)
{
    f.value[0] = rng() % 8;
    f.value[1] = Word(rng);
    f.On(7, SetAttribute);
    f.On(38, NextSibling);
    f.On(42, Children);
    f.On(48, TestFlag);
}

void FillOwner(std::mt19937 &rng, Fake &o, Fake &info)
{
    o.Returns(61, drawfx::P(&info));
    o.Returns(92, drawfx::P(kOwnerNames[rng() % std::size(kOwnerNames)]));
    o.Returns(98, rng() % 2 ? 0x13u : rng() % 2 ? 2u : 0x113u);
    info.Returns(76, Word(rng));
}

// Fills the world; `argb` and `mode` are the case's colour and draw mode (the stored ones sometimes equal them).
void Fill(std::mt19937 &rng, uint32_t argb, int32_t mode)
{
    World &w = gw;
    Object &o = w.object;
    for (uint32_t at = 8; at < kObjectSize; at += 4) At32<uint32_t>(o, at) = Word(rng);
    o.vbtable[0] = -4;
    o.vbtable[1] = int32_t(kAggregateFace) - 4;
    o.vbtable[2] = int32_t(kFaceAtObject) - 4;
    w.primary.Embed(o.bytes);
    At32<const int32_t *>(o, 4) = o.vbtable;
    w.face.Embed(o.bytes + kFaceAtObject);
    At32<uint8_t>(o, 0x7c) = rng() % 2;
    At32<uint8_t>(o, 0x83) = uint8_t(AnyBool(rng));
    const unsigned ownerPick = rng() % 4;
    At32<void *>(o, 0x88) = ownerPick == 0 ? nullptr : ownerPick == 1 ? &w.otherOwner : &w.owner;
    At32<void *>(o, 0x8c) = rng() % 3 ? static_cast<void *>(&w.shadow) : nullptr;
    // the model name, a real cRZString
    cRZString *name = NameOf(o);
    name->mVTable = cRZString::VTable();
    std::construct_at(&name->mString);
    name->mRefCount = Word(rng);
    if (rng() % 2) name->mString.assign(kNames[rng() % std::size(kNames)]);
    // the colour and draw mode
    switch (rng() % 4) {
    case 0: At32<uint32_t>(o, 0xe4) = argb; break;
    case 1: At32<uint32_t>(o, 0xe4) = argb ^ (1u << (rng() % 32)); break;
    default: break;
    }
    At32<int32_t>(o, 0xe8) = rng() % 4 == 0 ? mode : int32_t(rng() % 14);
    static const uint8_t kWeather[] = {0, 1, 0x40};
    At32<uint8_t>(o, 0x134) = kWeather[rng() % 3];

    // the tree
    for (unsigned p = 0; p <= kNodes; ++p) {
        w.first[p] = -1;
        w.stopEnd[p] = rng() % 3 == 0;
    }
    int last[kNodes + 1];
    for (int &l : last) l = -1;
    for (unsigned i = 0; i < kNodes; ++i) {
        const unsigned p = rng() % 3 == 0 || i == 0 ? kFaceIndex : rng() % i;
        w.parent[i] = p;
        w.next[i] = -1;
        if (last[p] < 0) w.first[p] = int(i);
        else w.next[last[p]] = int(i);
        last[p] = int(i);
    }
    FillTreeFake(rng, w.face);
    for (Fake &n : w.nodes) FillTreeFake(rng, n);
    w.stop.value[0] = rng() % 8;
    w.stop.value[1] = Word(rng);
    w.stop.On(48, TestFlag);

    // the face's own
    w.face.value[2] = Word(rng);
    w.face.value[3] = Word(rng);
    w.face.On(24, FindExtension);
    w.face.On(46, RemoveChild);
    w.face.On(52, HasChildren);
    w.face.On(96, SetOption);
    w.scene.On(11, Attach);
    w.attachUnloads = rng() % 4 == 0;
    w.face.Returns(120, drawfx::P(&w.owner));
    w.faceChildren = rng() % 4;
    w.effectsFound = rng() % 3 != 0;

    // the effects extension
    EffectsBuffer &e = w.effectsBuffer;
    e.vbtable[0] = -4;
    e.vbtable[1] = 4;
    e.vbptr = e.vbtable;
    w.effects.Embed(&e.face);
    w.extension.Embed(&e.base);
    w.effects.On(12, EffectsSlot12);

    // owners, services
    FillOwner(rng, w.owner, w.info);
    FillOwner(rng, w.otherOwner, w.otherInfo);
    w.state.On(23, FindResource);
    w.state.On(78, StateColour);
    w.resourceFound = rng() % 3 != 0;
    w.resourceWritesNull = rng() % 2;
    for (unsigned k = 0; k < 8; ++k)
        for (unsigned c = 0; c < 4; ++c) {
            w.stateColours[k][c] = Unit(rng);
            w.stateTable[k][c] = Unit(rng);
        }
    w.stateAnswersTable = rng() % 2;
    w.resource.Returns(64, Word(rng));
    w.registry.On(3, BitOfName);

    // stand-ins
    w.modelText = rng() % 4 ? kNames[rng() % std::size(kNames)] : nullptr;
    w.modelAnswer = ByteWord(rng, rng() % 4 ? 1u : 0u);
    w.castsWord = ByteWord(rng, AnyBool(rng));
    for (uint32_t &b : w.groupBits) b = rng() % 40;
    for (float &c : w.colour) c = Unit(rng);
}

void NoteWorld()
{
    World &w = gw;
    drawfx::Call c;
    c.note = "counts";
    for (const Fake *f : {&w.primary, &w.face, &w.effects, &w.extension, &w.owner, &w.otherOwner, &w.shadow, &w.resource,
                          &w.stop})
        c.words.push_back(uint32_t(f->refs));
    for (const Fake &f : w.nodes) c.words.push_back(uint32_t(f.refs));
    c.words.push_back(w.faceChildren);
    drawfx::gLog.push_back(std::move(c));
    drawfx::Call o;
    o.note = "object";
    // the name's buffer (+0xa0..+0xaf) is compared as its text below
    for (uint32_t at = 0; at < kObjectSize; at += 4)
        if (at < 0xa0 || at >= 0xb0) o.words.push_back(At32<uint32_t>(w.object, at));
    drawfx::gLog.push_back(std::move(o));
    sgfx::NoteText("name", NameOf(w.object)->mString.c_str());
}

using FindFn = void *(__cdecl *)(void *);
using LayersFn = void(__cdecl *)(void *, uint32_t, uint32_t);
using ColourFn = void(__cdecl *)(void *, uint32_t, const float *);
using LoadFn = uint8_t(__fastcall *)(void *, void *, const char *, uint8_t);
using WordFn = void(__fastcall *)(void *, void *, uint32_t);
using ModeFn = void(__fastcall *)(void *, void *, int32_t);

difftest::Context *gCtx;
template <class F, class G> F Body(bool original, uint32_t rva, G ours)
{
    return original ? gCtx->Original<F>(rva) : reinterpret_cast<F>(ours);
}

void *TreeStart(std::mt19937 &rng) { return rng() % 2 ? static_cast<void *>(&gw.face) : &gw.nodes[rng() % kNodes]; }

constexpr unsigned kCases = 6;
void RunCase(unsigned which, bool original, std::mt19937 &rng)
{
    World &w = gw;
    static const uint32_t kColours[] = {0xff808080u, 0x00000000u, 0x7f102030u, 0xffffffffu, 0x01fe00ffu};
    const uint32_t argb = rng() % 3 ? Word(rng) : kColours[rng() % std::size(kColours)];
    const int32_t mode = rng() % 8 ? int32_t(rng() % 14) : int32_t(Word(rng) % 40) - 10;
    Fill(rng, argb, mode);
    void *const face = w.object.bytes + kFaceAtObject;
    switch (which) {
    case 0:
        drawfx::Note("result", drawfx::P(Body<FindFn>(original, 0x267560, &nTSSG::FindEffectsExtension)(&w.face)));
        break;
    case 1: {
        const uint32_t add = Word(rng), remove = Word(rng);
        Body<LayersFn>(original, 0x267400, &nTSSG::ReplaceLayerBitsInTree)(TreeStart(rng), add, remove);
        break;
    }
    case 2: {
        const uint32_t index = rng() % 4;
        Body<ColourFn>(original, 0x267490, &nTSSG::SetColourInTree)(TreeStart(rng), index, w.colour);
        break;
    }
    case 3: Body<WordFn>(original, 0x265a30, &B::SetColor)(face, nullptr, argb); break;
    case 4:
        // the narrowing: modes 10-12 read the owner's kind unchecked
        if (mode >= 10 && mode <= 12 && !At32<void *>(w.object, 0x88)) At32<void *>(w.object, 0x88) = &w.owner;
        Body<ModeFn>(original, 0x265ff0, &B::SetDrawMode)(face, nullptr, mode);
        break;
    case 5: {
        const char *const name = rng() % 3 ? nullptr : kNames[rng() % std::size(kNames)];
        const uint8_t reload = rng() % 2 ? uint8_t(AnyBool(rng)) : 0;
        drawfx::Note("result", Body<LoadFn>(original, 0x258e10, &B::LoadModel)(face, nullptr, name, reload));
        break;
    }
    }
    NoteWorld();
    std::destroy_at(&NameOf(w.object)->mString);
}

} // namespace

// Verifies (lane 261126q): FindEffectsExtension 0x267560, ReplaceLayerBitsInTree 0x267400, SetColourInTree 0x267490,
// cObject's LoadModel 0x258e10, SetColor 0x265a30, SetDrawMode 0x265ff0.
DIFF_TEST(SG_ObjectModelLook, 0x258e10)
{
    gCtx = &ctx;
    shape::StandIn modelName{0x25a3d0, &nTSSG::ModelName, &StandModelName};
    shape::StandIn undo{0xaea5c0, &nGZSceneGraph::UndoAllSkins, &StandUndo};
    shape::StandIn addSkin{0xae9da0, &nGZSceneGraph::AddSkinExtension, &StandAddSkin};
    shape::StandIn reset{0xae7e60, &nGZSceneGraph::ResetShapesInTree, &StandResetShapes};
    shape::StandIn registry{0xaeb370u, &nGZSceneGraph::RenderGroupRegistry, &StandRegistry};
    shape::StandIn casts{0x259b00u, &nTSSG::SubtreeHasShapes, &StandCasts};
    unsigned reached[kCases] = {};
    sgfx::CheckSides(ctx, "cObject model and look", kCases * 400,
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
