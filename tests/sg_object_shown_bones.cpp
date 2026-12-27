// Differential tests of nTSSG::cObject's UpdateShownBones (0x26a700) and the cinematic camera's ObjectFade (0x25a4b0)
// (lane 261126g; src/sg/cObjectBones.h): each body called at its RVA and against ours, on an object both sides build
// alike.
//
// The object is laid out as in tests/sg_object_bones.cpp: primary vfptr +0 (a fake: slot 11, the option-8 question),
// vbptr +4, data +8 on; the cIObject face at +0x144 or, on odd seeds, at +0x170 with a decoy fake of the same interface
// at +0x144. The owner (+0x88, ifaces::cTSObject), the owner the face's GetOwner answers (a second cTSObject fake), the
// scene-graph system (cTSSGSystem's face), its scene manager and viewer, the detail object, the singleton B, the level
// service, the shape-ref nodes the face's slot 44 iterates (three counted cISceneNodeIterator fakes) and the effects
// extension (an object whose cITSEffectsExtension face is at 0, its vbptr at +4 placing its cIExtension at +0x10) are
// fakes.
//
// Stand-ins (both sides, tests/code_patch.h): the cached getters GetDetailObject 0xaead80, GetCachedSgSystem 0x20defb,
// GetCachedLevelService 0x20df51 and GetCachedSingletonB 0x20de51; the shape-bounds walk GrowByShapeBounds 0xae7d00
// (the box handed in noted, a planted box written) and SetBoundFlagInTree 0xaeb210 (noted); for UpdateShownBones, its
// steps ObjectFade 0x25a4b0, OtherObjectScale 0x262880, IsOutdoorsInSnow 0x25dad0, ApplyShownToFloor 0x265780,
// SendRouteMessage 0x266620 (the image's 0x266b20 jumps to it), SyncKind8Footprint 0x265680 and SyncKind13Hidden
// 0x266700 (each noted, answering a planted value). The image's own code runs on the original side for Dot87 0x1a7c10,
// RigidTransform3::InverseTransformPoint 0x19c6d0, GetNodeTag, the filter's constructor and destructor and
// cRZString::operator= 0x1ad827; ours on our side.
//
// Arities (the callers' code): cIObject 24 FindExtension (ret 0xc), 26 GetTag, 34 GetParent, 44 (ret 0xc), 54
// GetWorldTransform and 72 GetBoundBox (ret 4, the hidden out), 66 SetBoundFlag (ret 4), 93 / 94 (ret 4), 96 SetOption
// (ret 8), 120 GetOwner; primary 11 (ret 8); cTSObject 13 GetAttribute (ret 4), 42 GetDefinitionKey (ret 4);
// cTSSGSystem 33, 80, 81, 82, 86 (ret 0), 79 (ret 4); scene manager 17, 18 (ret 0); viewer 140 (ret 8); detail object
// 43; singleton B 23, 26, 28, 64; level service 22 (ret 4); iterators 2 Release, 4 IsEqual (ret 4), 5 Get, 6 Next;
// nodes 29 SetFlag (ret 8); effects 10 (ret 4), its cIExtension 2 Release.
//
// Narrowings (demands beyond what the original handles or determines):
//   The original pushes byte arguments as whole dwords whose upper bytes are stale (a register's earlier value): the
//   second argument of SetOption (indices 0, 2, 7), slot 11's first argument, SetFlag's value, SetBoundFlagInTree's
//   value, and the byte arguments of ApplyShownToFloor, SendRouteMessage, SyncKind8Footprint and SyncKind13Hidden are
//   compared as the low byte every callee reads (cIObject SetOption 0x25b500 and the node's SetFlag test `al`; the four
//   steps are ours and take uint8_t). The node tag ObjectFade copies is at most 15 characters, or none (a longer one
//   makes the image's std::string allocate through the CRT heap, a trapped import; the copy is never read).
#include "code_patch.h"
#include "difftest.h"
#include "sgfx.h"

#include "rz/StaticGetters2.h"
#include "sg/DetailObject.h"
#include "sg/RoofFaces.h"
#include "sg/SGUtilities.h"
#include "sg/cObjectBones.h"

#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <random>

namespace {

using drawfx::Fake;
using drawfx::Ret;
using drawfx::Slot;
using B = nTSSG::cObjectBonesBodies;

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
constexpr Slot kRelease{0, Ret::Int, true, "Release", ""};

// cIObject (135 slots; also the composition node GetNodeTag asks).
constexpr At kFaceAt[] = {
    {24, {3, Ret::Int, true, "FindExtension", "uaa"}},
    {26, {0, Ret::Int, true, "GetTag", ""}},
    {34, {0, Ret::Int, true, "GetParent", ""}},
    {44, {3, Ret::Int, true, "MakeIterator44", "auF3"}},
    {54, {1, Ret::Int, true, "GetWorldTransform", "a"}},
    {66, {1, Ret::Int, true, "SetBoundFlag", "b"}},
    {72, {1, Ret::Int, true, "GetBoundBox", "a"}},
    {93, {1, Ret::Int, true, "SetColour", "u"}},
    {94, {1, Ret::Int, true, "SetDrawMode", "u"}},
    {96, {2, Ret::Int, true, "SetOption", "ub"}},
    {120, {0, Ret::Int, true, "GetOwner", ""}},
};
constexpr auto kFaceSlots = Plain<135>(kFaceAt);
constexpr drawfx::Iface kFace{"cIObject", 135, kFaceSlots.data(), false, kDeclared};
// The primary table (13 slots): 11 (the level shown, the shown level).
constexpr At kPrimaryAt[] = {{11, {2, Ret::Int, true, "KeepsOption8", "bu"}}};
constexpr auto kPrimarySlots = Plain<13>(kPrimaryAt);
constexpr drawfx::Iface kPrimary{"cObjectPrimary", 13, kPrimarySlots.data(), false, kDeclared};
// ifaces::cTSObject.
constexpr At kOwnerAt[] = {
    {13, {1, Ret::Int, true, "GetAttribute", "u"}},
    {42, {1, Ret::Int, true, "GetDefinitionKey", "a"}},
};
constexpr auto kOwnerSlots = Plain<190>(kOwnerAt);
constexpr drawfx::Iface kOwner{"cTSObject", 190, kOwnerSlots.data(), false, kDeclared};
// cTSSGSystem's face.
constexpr At kSystemAt[] = {
    {33, {0, Ret::Int, true, "SceneManager", ""}},
    {79, {1, Ret::Int, true, "GetObjectFade", "a"}},
    {80, {0, Ret::Int, true, "CameraPosition", ""}},
    {81, {0, Ret::Int, true, "CameraDirection", ""}},
    {82, {0, Ret::Int, true, "ActorBounds", ""}},
    {86, {0, Ret::Int, true, "Field3A4", ""}},
};
constexpr auto kSystemSlots = Plain<100>(kSystemAt);
constexpr drawfx::Iface kSystem{"cTSSGSystem", 100, kSystemSlots.data(), false, kDeclared};
constexpr At kManagerAt[] = {{17, {0, Ret::Int, true, "FrameNode", ""}}, {18, {0, Ret::Int, true, "Viewer", ""}}};
constexpr auto kManagerSlots = Plain<40>(kManagerAt);
constexpr drawfx::Iface kManager{"cISceneManager", 40, kManagerSlots.data(), false, kDeclared};
constexpr At kViewerAt[] = {{140, {2, Ret::Int, true, "ViewerTransform", "au"}}};
constexpr auto kViewerSlots = Plain<150>(kViewerAt);
constexpr drawfx::Iface kViewer{"cIViewer", 150, kViewerSlots.data(), false, kDeclared};
constexpr At kDetailAt[] = {{43, {0, Ret::Int, true, "Frame", ""}}};
constexpr auto kDetailSlots = Plain<50>(kDetailAt);
constexpr drawfx::Iface kDetail{"cIDetailObject", 50, kDetailSlots.data(), false, kDeclared};
constexpr At kSingletonAt[] = {{23, {0, Ret::Int, true, "ViewMode", ""}},
                               {26, {0, Ret::Int, true, "ShownLevel", ""}},
                               {28, {0, Ret::Int, true, "WallMode", ""}},
                               {64, {0, Ret::Int, true, "SeasonView", ""}}};
constexpr auto kSingletonSlots = Plain<70>(kSingletonAt);
constexpr drawfx::Iface kSingleton{"cISingletonB", 70, kSingletonSlots.data(), false, kDeclared};
constexpr At kLevelAt[] = {{22, {1, Ret::Int, true, "LevelShown", "u"}}};
constexpr auto kLevelSlots = Plain<30>(kLevelAt);
constexpr drawfx::Iface kLevel{"cILevelService", 30, kLevelSlots.data(), false, kDeclared};
constexpr At kIteratorAt[] = {{2, kRelease},
                              {4, {1, Ret::Int, true, "IsEqual", "a"}},
                              {5, {0, Ret::Int, true, "Get", ""}},
                              {6, {0, Ret::Int, true, "Next", ""}}};
constexpr auto kIteratorSlots = Plain<8>(kIteratorAt);
constexpr drawfx::Iface kIterator{"cISceneNodeIterator", 8, kIteratorSlots.data(), false, kDeclared};
constexpr At kNodeAt[] = {{29, {2, Ret::Int, true, "SetFlag", "ub"}}};
constexpr auto kNodeSlots = Plain<50>(kNodeAt);
constexpr drawfx::Iface kNode{"cICompositionTreeNode", 50, kNodeSlots.data(), false, kDeclared};
constexpr At kEffectsAt[] = {{10, {1, Ret::Int, true, "vf10", "u"}}};
constexpr auto kEffectsSlots = Plain<23>(kEffectsAt);
constexpr drawfx::Iface kEffects{"cITSEffectsExtension", 23, kEffectsSlots.data(), false, kDeclared};
constexpr At kExtensionAt[] = {{2, kRelease}};
constexpr auto kExtensionSlots = Plain<30>(kExtensionAt);
constexpr drawfx::Iface kExtension{"cIExtension", 30, kExtensionSlots.data(), false, kDeclared};

// ---- the world ----
constexpr uint32_t kObjectSize = 0x180;
constexpr uint32_t kThisFace = 0x144, kMovedFace = 0x170, kAggregateFace = 0x13c;
constexpr uint32_t kExtensionBase = 0x10;
constexpr unsigned kNodes = 3;
constexpr unsigned kAttributes = 0x80;

struct alignas(16) Object {
    uint8_t bytes[kObjectSize];
    int32_t vbtable[3];
};
struct alignas(16) ExtensionObject {
    uint8_t bytes[0x20];
    int32_t vbtable[2];
};

struct World {
    Object object;
    ExtensionObject extension;
    uint32_t faceAt;
    Fake primary, face, decoy, owner, faceOwner, system, manager, viewer, detail, singleton, level, frame;
    Fake cursor, begin, end, nodes[kNodes], effects, extensionBase;
    uint16_t attributes[kAttributes], faceAttributes[kAttributes];
    uint32_t attributeJunk;
    unsigned nodeCount, at;
    unsigned boxCalls;
    float bounds[2][6];      // the face's slot 72 answers, in turn
    float world[7];          // slot 54's transform
    float camera[3], direction[3], actors[6];
    float shapeBox[6];       // GrowByShapeBounds's box
    uint32_t fade[5];        // slot 79's copy
    float viewTransform[7];  // the viewer's transform (slot 140)
    bool viewInScratch;
    char tag[16];
    bool hasTag;
    bool hasExtension;
    float fadeResult, otherScale;
    uint32_t snowed;
};
World gw;

template <class T> T &At32(Object &o, uint32_t offset) { return *reinterpret_cast<T *>(o.bytes + offset); }
uint32_t Word(std::mt19937 &rng) { return uint32_t(rng()); }
uint32_t ByteWord(std::mt19937 &rng, uint32_t low) { return (Word(rng) & 0xffffff00u) | (low & 0xff); }
uint32_t AnyBool(std::mt19937 &rng) { return rng() % 3 == 0 ? 0u : rng() % 2 ? 1u : uint32_t(rng() % 255 + 1); }
float Small(std::mt19937 &rng, float range) { return (float(rng() % 20001) / 10000.0f - 1.0f) * range; }
float Unit(std::mt19937 &rng) { return float(rng() % 10001) / 10000.0f; }

// A pointer as a small record: the fakes and the object by name (an embedded face is not a fake's own address).
uint32_t Which(const void *p)
{
    const World &w = gw;
    if (!p) return 0;
    if (p == w.object.bytes + w.faceAt) return 1;
    if (p == w.object.bytes + kThisFace) return 2;
    if (p == w.object.bytes) return 3;
    if (p == &w.frame) return 4;
    if (p == &w.system) return 5;
    for (unsigned i = 0; i < kNodes; ++i)
        if (p == &w.nodes[i]) return 10 + i;
    return 0xbad;
}

// ---- fake handlers ----
uint32_t Attribute(Fake &self, const uint32_t *args)
{
    const uint16_t *const table = &self == &gw.faceOwner ? gw.faceAttributes : gw.attributes;
    const uint32_t id = args[0];
    const uint16_t value = id < kAttributes ? table[id] : 0;
    return (gw.attributeJunk & 0xffff0000u) | value;
}
uint32_t DefinitionKey(Fake &self, const uint32_t *args)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(args[0])), self.value, 12);
    return args[0];
}
uint32_t WorldTransform(Fake &, const uint32_t *args)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(args[0])), gw.world, sizeof(gw.world));
    return args[0];
}
uint32_t BoundBox(Fake &, const uint32_t *args)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(args[0])), gw.bounds[gw.boxCalls++ & 1], 24);
    return args[0];
}
// SetColour: the object's stored colour (+0xec) as the call sees it (the store comes first).
uint32_t Colour(Fake &self, const uint32_t *)
{
    drawfx::Note("colour at set", *reinterpret_cast<const uint32_t *>(gw.object.bytes + 0xec));
    return self.ret[93];
}
uint32_t Tag(Fake &, const uint32_t *) { return gw.hasTag ? drawfx::P(gw.tag) : 0u; }
uint32_t FindExtension(Fake &self, const uint32_t *args)
{
    if (gw.hasExtension) {
        *reinterpret_cast<void **>(uintptr_t(args[1])) = gw.extension.bytes;
        ++gw.extensionBase.refs;
    }
    return self.ret[24];
}
uint32_t MakeIterator(Fake &, const uint32_t *args)
{
    void **const out = reinterpret_cast<void **>(uintptr_t(args[0]));
    out[0] = &gw.cursor;
    out[1] = &gw.begin;
    out[2] = &gw.end;
    gw.at = 0;
    return args[0];
}
uint32_t IteratorEqual(Fake &self, const uint32_t *) { return (self.ret[4] & 0xffffff00u) | (gw.at >= gw.nodeCount); }
uint32_t IteratorGet(Fake &, const uint32_t *) { return gw.at < kNodes ? drawfx::P(&gw.nodes[gw.at]) : 0u; }
uint32_t IteratorNext(Fake &, const uint32_t *)
{
    ++gw.at;
    return 0;
}
uint32_t FadeCopy(Fake &self, const uint32_t *args)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(args[0])), gw.fade, sizeof(gw.fade));
    return self.ret[79];
}
uint32_t ViewTransform(Fake &, const uint32_t *args)
{
    if (!gw.viewInScratch) return drawfx::P(gw.viewTransform);
    std::memcpy(reinterpret_cast<void *>(uintptr_t(args[0])), gw.viewTransform, sizeof(gw.viewTransform));
    return args[0];
}

// ---- stand-ins (both sides) ----
void *__cdecl StandDetail() { return &gw.detail; }
void *__cdecl StandSystem() { return &gw.system; }
void *__cdecl StandLevel() { return &gw.level; }
void *__cdecl StandSingleton() { return &gw.singleton; }
void __cdecl StandGrow(float *box, int32_t skip, void *frame, void *node)
{
    drawfx::Call c;
    c.note = "grow";
    c.words = {uint32_t(skip), Which(frame), Which(node)};
    for (int i = 0; i < 6; ++i) c.words.push_back(std::bit_cast<uint32_t>(box[i]));
    drawfx::gLog.push_back(std::move(c));
    std::memcpy(box, gw.shapeBox, sizeof(gw.shapeBox));
}
void __cdecl StandBoundFlag(void *node, uint32_t value, uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    drawfx::Note("bound flag in tree", {Which(node), value & 0xff, a, b, c, d});
}
float __fastcall StandFade(void *object, void *, void *system, const uint32_t *fade)
{
    drawfx::Note("fade", {Which(object), Which(system), fade[0], fade[1], fade[2] & 0xffff, fade[3], fade[4]});
    return gw.fadeResult;
}
float __fastcall StandOther(void *object, void *)
{
    drawfx::Note("other scale", Which(object));
    return gw.otherScale;
}
uint32_t __fastcall StandSnow(void *object, void *)
{
    drawfx::Note("snow", Which(object));
    return gw.snowed;
}
void __fastcall StandFloor(void *object, void *, uint32_t shown) { drawfx::Note("floor", {Which(object), shown & 0xff}); }
void __fastcall StandRoute(void *object, void *, uint32_t done) { drawfx::Note("route", {Which(object), done & 0xff}); }
void __fastcall StandFootprint(void *object, void *, uint32_t place)
{
    drawfx::Note("footprint", {Which(object), place & 0xff});
}
void __fastcall StandKind13(void *object, void *, uint32_t inUse) { drawfx::Note("kind13", {Which(object), inUse & 0xff}); }

void Lay(Object &o, Fake &face, Fake &decoy, uint32_t faceAt, std::mt19937 &rng)
{
    std::memset(o.bytes, 0, sizeof(o.bytes));
    for (uint32_t at = 8; at < kObjectSize; at += 4) At32<uint32_t>(o, at) = Word(rng);
    o.vbtable[0] = -4;
    o.vbtable[1] = int32_t(kAggregateFace) - 4;
    o.vbtable[2] = int32_t(faceAt) - 4;
    At32<const int32_t *>(o, 4) = o.vbtable;
    face.Embed(o.bytes + faceAt);
    if (faceAt != kThisFace) decoy.Embed(o.bytes + kThisFace);
}

void Build(uint32_t seed, drawfx::Cells &)
{
    World &w = gw;
    std::memset(&w.object, 0, sizeof(w.object));
    w.faceAt = (seed & 1) ? kMovedFace : kThisFace;
    w.primary.Reset<kPrimary>(100);
    w.face.Reset<kFace>(101);
    w.decoy.Reset<kFace>(102);
    w.owner.Reset<kOwner>(103);
    w.faceOwner.Reset<kOwner>(104);
    w.system.Reset<kSystem>(105);
    w.manager.Reset<kManager>(106);
    w.viewer.Reset<kViewer>(107);
    w.detail.Reset<kDetail>(108);
    w.singleton.Reset<kSingleton>(109);
    w.level.Reset<kLevel>(110);
    w.frame.Reset<kNode>(111);
    w.cursor.Reset<kIterator>(112);
    w.begin.Reset<kIterator>(113);
    w.end.Reset<kIterator>(114);
    for (unsigned i = 0; i < kNodes; ++i) w.nodes[i].Reset<kNode>(120 + i);
    w.effects.Reset<kEffects>(130);
    w.extensionBase.Reset<kExtension>(131);
}

// The fakes' wiring and the members every case shares.
void Wire(std::mt19937 &rng)
{
    World &w = gw;
    Object &o = w.object;
    Lay(o, w.face, w.decoy, w.faceAt, rng);
    w.primary.Embed(o.bytes);
    At32<void *>(o, 0x88) = &w.owner;
    for (Fake *f : {&w.face, &w.decoy}) {
        f->Returns(120, drawfx::P(&w.faceOwner));
        f->On(54, WorldTransform);
        f->On(72, BoundBox);
        f->On(93, Colour);
        f->On(26, Tag);
        f->On(24, FindExtension);
        f->On(44, MakeIterator);
    }
    for (Fake *f : {&w.owner, &w.faceOwner}) {
        f->On(13, Attribute);
        f->On(42, DefinitionKey);
    }
    w.system.Returns(33, drawfx::P(&w.manager));
    w.system.Returns(80, drawfx::P(w.camera));
    w.system.Returns(81, drawfx::P(w.direction));
    w.system.Returns(82, drawfx::P(w.actors));
    w.system.On(79, FadeCopy);
    w.manager.Returns(17, drawfx::P(&w.frame));
    w.manager.Returns(18, drawfx::P(&w.viewer));
    w.viewer.On(140, ViewTransform);
    for (Fake *f : {&w.cursor, &w.begin, &w.end}) {
        f->refs = 1;
        f->On(4, IteratorEqual);
        f->On(5, IteratorGet);
        f->On(6, IteratorNext);
        f->Returns(4, Word(rng));
    }
    // The effects extension: its face at 0, its vbptr at +4 placing the cIExtension at +0x10.
    std::memset(&w.extension, 0, sizeof(w.extension));
    w.extension.vbtable[0] = -4;
    w.extension.vbtable[1] = int32_t(kExtensionBase) - 4;
    *reinterpret_cast<const int32_t **>(w.extension.bytes + 4) = w.extension.vbtable;
    w.effects.Embed(w.extension.bytes);
    w.extensionBase.Embed(w.extension.bytes + kExtensionBase);
    w.boxCalls = 0;
    w.attributeJunk = Word(rng);

    // The node tag: none, empty, or up to 15 characters.
    w.hasTag = rng() % 4 != 0;
    const unsigned length = rng() % 16;
    for (unsigned i = 0; i < length; ++i) w.tag[i] = char('a' + rng() % 26);
    w.tag[length] = 0;
}

void NoteObject(const char *label, Object &o)
{
    drawfx::Call c;
    c.note = label;
    for (uint32_t at = 0; at < kObjectSize; at += 4) c.words.push_back(At32<uint32_t>(o, at));
    drawfx::gLog.push_back(std::move(c));
}

difftest::Context *gCtx;
template <class F, class G> F Body(bool original, uint32_t rva, G ours)
{
    return original ? gCtx->Original<F>(rva) : reinterpret_cast<F>(ours);
}

// ---- ObjectFade ----
// The geometry: a camera, a unit direction, an object centre near the ray (in front, behind, past the camera
// distance), a box about it (empty on some seeds), the actors' bounds about the far end.
void FillFade(std::mt19937 &rng)
{
    World &w = gw;
    Wire(rng);
    Object &o = w.object;
    At32<uint32_t>(o, 0x110) = Word(rng) & (rng() % 2 ? ~2u : ~0u);
    for (float &c : w.camera) c = Small(rng, 50.0f);
    float d[3] = {Small(rng, 1.0f), Small(rng, 1.0f), Small(rng, 1.0f)};
    const float length = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    for (int i = 0; i < 3; ++i) w.direction[i] = length > 0.01f ? d[i] / length : (i == 0 ? 1.0f : 0.0f);
    if (rng() % 6 == 0) w.direction[rng() % 3] = 0.0f;
    const float cameraDistance = rng() % 8 == 0 ? 0.0f : Unit(rng) * 20.0f;
    const float ratio = Unit(rng);
    const float along = Small(rng, 2.0f) + Unit(rng) * (cameraDistance + 4.0f);
    float centre[3];
    const float off = rng() % 3 == 0 ? Small(rng, 0.2f) : Small(rng, 3.0f);
    for (int i = 0; i < 3; ++i) centre[i] = w.camera[i] + w.direction[i] * along + (i == int(rng() % 3) ? off : 0.0f);
    float half[3];
    for (float &h : half) h = rng() % 5 == 0 ? 0.0f : Unit(rng) * 2.0f;
    for (int i = 0; i < 3; ++i) {
        w.shapeBox[i] = centre[i] - half[i];
        w.shapeBox[i + 3] = centre[i] + half[i];
    }
    if (rng() % 8 == 0) std::swap(w.shapeBox[rng() % 3], w.shapeBox[3 + rng() % 3]);
    if (rng() % 12 == 0)
        for (int i = 0; i < 3; ++i) {
            w.shapeBox[i] = FLT_MAX;
            w.shapeBox[i + 3] = -FLT_MAX;
        }
    // The transform's translation: at the centre, or anywhere.
    for (int i = 0; i < 3; ++i) w.world[i] = rng() % 5 ? centre[i] + Small(rng, 1.0f) : Small(rng, 80.0f);
    for (int i = 3; i < 7; ++i) w.world[i] = Small(rng, 1.0f);
    // The actors' bounds about the camera's far point, sometimes past the box.
    for (int i = 0; i < 3; ++i) {
        const float c = w.camera[i] + w.direction[i] * cameraDistance;
        w.actors[i] = c - Unit(rng) * 2.0f + (rng() % 4 == 0 ? Small(rng, 3.0f) : 0.0f);
        w.actors[i + 3] = c + Unit(rng) * 2.0f + (rng() % 4 == 0 ? Small(rng, 3.0f) : 0.0f);
    }
    const float distance = Unit(rng) * 30.0f;
    const float falloff = Unit(rng) * 3.0f;
    w.fade[0] = std::bit_cast<uint32_t>(distance);
    w.fade[1] = std::bit_cast<uint32_t>(falloff);
    w.fade[2] = Word(rng);
    w.fade[3] = std::bit_cast<uint32_t>(cameraDistance);
    w.fade[4] = std::bit_cast<uint32_t>(ratio);

    // Two float-exact layouts on some seeds (camera at 0 looking down x, actors' bounds wide): the box centre along
    // the ray exactly at a camera distance under 1 (the near scale against the beyond scale), and the box's radius
    // plus the threshold exactly at the centre's distance from the ray.
    // Three more: the translation exactly at the reach (3, 4, 0 against 1 + 4); a box whose two orders of summing
    // its half extents' squares round its radius either side of 2.5 (radius + 0.5 against a distance of exactly 3);
    // a NaN camera ratio (the threshold NaN, so the radius test fails) on a box that passes it otherwise.
    const uint32_t exact = rng() % 13;
    if (exact < 5) {
        for (int i = 0; i < 3; ++i) {
            w.camera[i] = 0.0f;
            w.direction[i] = i == 0 ? 1.0f : 0.0f;
            w.world[i] = 0.0f;
            w.actors[i] = -10.0f;
            w.actors[i + 3] = 10.0f;
        }
        At32<uint32_t>(o, 0x110) &= ~2u;
        const float along0[6] = {0.25f, 1.0f, -0.125f, 0.75f, 1.25f, 0.125f};
        const float along1[6] = {0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f};
        std::memcpy(w.shapeBox, exact == 0 ? along0 : along1, sizeof(along0));
        w.fade[3] = std::bit_cast<uint32_t>(exact == 0 ? 0.5f : 10.0f);
        w.fade[4] = std::bit_cast<uint32_t>(exact == 0 ? 4.0f : 0.5f);
        if (exact == 2) {
            w.world[0] = 3.0f;
            w.world[1] = 4.0f;
            w.fade[3] = std::bit_cast<uint32_t>(1.0f);
        } else if (exact == 3) {
            const float h0 = 2.5f - 30.0f / 4194304.0f, h1 = 35.0f / 8192.0f;
            const float box[6] = {5.0f - h1, 3.0f - h1, -h0, 5.0f + h1, 3.0f + h1, h0};
            std::memcpy(w.shapeBox, box, sizeof(box));
            w.fade[3] = std::bit_cast<uint32_t>(10.0f);
            w.fade[4] = std::bit_cast<uint32_t>(0.0f);
        } else if (exact == 4) {
            const float box[6] = {4.0f, -1.0f, -1.0f, 6.0f, 1.0f, 1.0f};
            std::memcpy(w.shapeBox, box, sizeof(box));
            w.fade[3] = std::bit_cast<uint32_t>(10.0f);
            w.fade[4] = std::bit_cast<uint32_t>(std::numeric_limits<float>::quiet_NaN());
        }
    }
}

using Fade = float(__fastcall *)(void *, void *, void *, const void *);

void RunFade(bool original, std::mt19937 &rng)
{
    World &w = gw;
    FillFade(rng);
    const float result = Body<Fade>(original, 0x25a4b0, &B::ObjectFade)(w.object.bytes, nullptr, &w.system, w.fade);
    drawfx::Note("result", std::bit_cast<uint32_t>(result));
    NoteObject("object", w.object);
}

// ---- UpdateShownBones ----
const uint16_t kModes[] = {0, 1, 3, 4, 4, 5, 0xa, 0xb, 0xc, 0xd, 0xe, 0xf, 0xffff, 0x8004, 0x104};
const uint16_t kSnowKinds[] = {0, 0, 1, 2, 3, 4, 0x100, 0xffff};
const uint32_t kViewModes[] = {3, 4, 2, 5, 0, 0x103};
const uint32_t kSeasonViews[] = {1, 2, 0, 3, 0x101};

void FillShown(std::mt19937 &rng)
{
    World &w = gw;
    Wire(rng);
    Object &o = w.object;

    // The detail frame: the object's mLastDetailFrame the same on some seeds.
    const uint32_t frame = Word(rng);
    w.detail.Returns(43, frame);
    if (rng() % 8 == 0) At32<uint32_t>(o, 0xfc) = frame;

    // The fade: set or not, its flags, distance and falloff; the cinematic fade's and the other object's scales.
    w.system.Returns(79, ByteWord(rng, rng() % 5 ? 1 : 0));
    const float distance = rng() % 8 == 0 ? 0.0f : Unit(rng) * 30.0f;
    w.fade[0] = std::bit_cast<uint32_t>(distance);
    w.fade[1] = std::bit_cast<uint32_t>(rng() % 5 == 0 ? 1.0f : Unit(rng) * 3.0f);
    w.fade[2] = (Word(rng) & 0xffff0000u) | (rng() % 3 ? 0u : AnyBool(rng)) | (rng() % 2 ? 0u : AnyBool(rng)) << 8;
    w.fade[3] = Word(rng);
    w.fade[4] = Word(rng);
    static const float kScales[] = {0.0f, 1.0f, 0.75f, 0.7499999f, 0.75000006f, 0.99999994f, 1.0000001f, 0.5f, 2.0f};
    w.fadeResult = rng() % 2 ? kScales[rng() % std::size(kScales)] : Unit(rng) * 1.2f;
    w.otherScale = rng() % 2 ? kScales[rng() % std::size(kScales)] : Unit(rng) * 1.5f;
    At32<uint32_t>(o, 0x110) = Word(rng) & (rng() % 2 ? 0x1fu : ~0u);

    // The bounds (two answers) and the viewer's transform: identity rotation mostly, the point in front of it.
    for (auto &b : w.bounds)
        for (int i = 0; i < 3; ++i) {
            b[i] = Small(rng, 10.0f);
            b[i + 3] = b[i] + Unit(rng) * 4.0f;
        }
    for (int i = 0; i < 3; ++i) w.viewTransform[i] = Small(rng, 10.0f);
    if (rng() % 3) {
        // Between 0 and the distance in front (y) on most seeds.
        const float cy = (w.bounds[0][4] - w.bounds[0][1]) * 0.5f + w.bounds[0][1];
        w.viewTransform[1] = cy - (rng() % 6 == 0 ? Small(rng, 2.0f) : Unit(rng) * (distance + 1.0f));
    }
    if (rng() % 3) {
        w.viewTransform[3] = w.viewTransform[4] = w.viewTransform[5] = 0.0f;
        w.viewTransform[6] = 1.0f;
    } else {
        float q[4], n = 0.0f;
        for (float &v : q) n += (v = Small(rng, 1.0f)) * v;
        n = std::sqrt(n);
        for (int i = 0; i < 4; ++i) w.viewTransform[3 + i] = n > 0.01f ? q[i] / n : (i == 3 ? 1.0f : 0.0f);
    }
    w.viewInScratch = rng() % 2 != 0;

    // The owner's attributes: random, then the ones read planted at their boundaries.
    for (auto *table : {w.attributes, w.faceAttributes})
        for (unsigned i = 0; i < kAttributes; ++i) table[i] = uint16_t(Word(rng));
    w.attributes[0x28] = uint16_t(Word(rng) & (rng() % 2 ? ~8u : ~0u));
    w.attributes[0x47] = kModes[rng() % std::size(kModes)];
    w.attributes[0x6a] = kSnowKinds[rng() % std::size(kSnowKinds)];
    w.attributes[0x22] = uint16_t(Word(rng) & (rng() % 3 ? 0x25u : 0xffffu));
    w.attributes[0x1d] = rng() % 3 ? 0xffffu : uint16_t(Word(rng));
    w.attributes[0x52] = uint16_t(Word(rng) & (rng() % 2 ? ~4u : ~0u));
    w.faceAttributes[0x62] = uint16_t(Word(rng) & (rng() % 2 ? ~0x40u : ~0u));
    const uint16_t kAlphas[] = {0, 1, 0xff, 0x80, 0x100, 0x1ff, 0x7fff, 0x8000, 0xffff};
    w.attributes[0x39] = rng() % 2 ? kAlphas[rng() % std::size(kAlphas)] : uint16_t(Word(rng) & 0x1ff);
    w.attributes[0x48] = rng() % 2 ? kAlphas[rng() % std::size(kAlphas)] : uint16_t(Word(rng) & 0x1ff);
    for (uint32_t id : {0x49u, 0x4au, 0x4bu}) w.attributes[id] = uint16_t(Word(rng) & (rng() % 2 ? 0xffu : 0xffffu));

    // The members: the draw mode about the owner's, the snow byte and mode state, the colour often the one asked for,
    // the shown word often the one asked for, the options often all set, flag +0x82.
    const uint16_t mode = w.attributes[0x47];
    switch (rng() % 4) {
    case 0: At32<int32_t>(o, 0xf0) = int16_t(mode); break;
    case 1: At32<int32_t>(o, 0xf0) = 4; break;
    case 2: At32<int32_t>(o, 0xf0) = int32_t(rng() % 16); break;
    default: break;
    }
    At32<uint8_t>(o, 0x134) = uint8_t(rng() % 2);
    if (rng() % 3 == 0) At32<uint32_t>(o, 0xe8) = 0xd;
    if (rng() % 2) {
        const uint16_t lim = int16_t(w.attributes[0x39]) < int16_t(w.attributes[0x48]) ? w.attributes[0x39]
                                                                                       : w.attributes[0x48];
        uint8_t bytes[4] = {uint8_t(w.attributes[0x4b]), uint8_t(w.attributes[0x4a]), uint8_t(w.attributes[0x49]),
                            uint8_t(lim)};
        if (rng() % 3 == 0) bytes[rng() % 4] ^= uint8_t(1 + rng() % 2);
        std::memcpy(o.bytes + 0xec, bytes, 4);
    }
    if (rng() % 2) At32<uint16_t>(o, 0xf4) = uint16_t(w.attributes[0x22] & 0x25);
    static const uint32_t kOptions[] = {0x1ff, 0x1fb, 0x0fb, 0x0ff, 0x1df, 0x1de, 0x1fe, 0x1dd, 0x3ff, 0};
    At32<uint32_t>(o, 0x10c) = rng() % 3 ? kOptions[rng() % std::size(kOptions)] : Word(rng) & 0x1ff;
    if (rng() % 2) At32<uint8_t>(o, 0x82) = uint8_t(rng() % 2);

    // The singleton B, the level service, the owner's level, the system's slot 86, the primary's slot 11.
    w.singleton.Returns(23, kViewModes[rng() % std::size(kViewModes)]);
    w.singleton.Returns(64, kSeasonViews[rng() % std::size(kSeasonViews)]);
    const uint32_t shownLevel = rng() % 4;
    w.singleton.Returns(26, shownLevel);
    w.singleton.Returns(28, rng() % 2 ? 3u : uint32_t(rng() % 5));
    w.owner.value[0] = Word(rng);
    w.owner.value[1] = Word(rng);
    w.owner.value[2] = rng() % 2 ? shownLevel : uint32_t(rng() % 4);
    w.level.Returns(22, ByteWord(rng, AnyBool(rng)));
    w.system.Returns(86, rng() % 2 ? 0u : Word(rng) | 1u);
    w.primary.Returns(11, ByteWord(rng, AnyBool(rng)));
    w.snowed = ByteWord(rng, rng() % 2);

    // The shape-ref nodes (0 to 3), the parent, the effects extension.
    w.nodeCount = rng() % (kNodes + 1);
    for (Fake *f : {&w.face, &w.decoy}) {
        f->Returns(34, rng() % 4 ? drawfx::P(&w.frame) : 0u);
        f->Returns(24, ByteWord(rng, AnyBool(rng)));
    }
    w.hasExtension = rng() % 4 != 0;

    // Exact edges on some seeds: the fade point exactly at the viewer (y 0, identity rotation), and the
    // cinematic hysteresis at exactly 1 / 0.75 (the other object's scale above it).
    if (rng() % 8 == 0) {
        const float cy = (w.bounds[0][4] - w.bounds[0][1]) * 0.5f + w.bounds[0][1];
        w.viewTransform[1] = cy;
        w.viewTransform[3] = w.viewTransform[4] = w.viewTransform[5] = 0.0f;
        w.viewTransform[6] = 1.0f;
    }
    if (rng() % 8 == 0) {
        static const float kEdges[] = {1.0f, 0.75f, 0.99999994f, 0.75000006f};
        w.fadeResult = kEdges[rng() % std::size(kEdges)];
        w.otherScale = 2.0f;
        w.system.Returns(79, 1);
        w.fade[2] = (w.fade[2] & ~0xffffu) | 0x100u;
        At32<uint32_t>(o, 0x110) = (At32<uint32_t>(o, 0x110) & ~5u) | 8u | (rng() % 2 ? 0x10u : 0u);
    }
}

using Shown = void(__fastcall *)(void *, void *);

void RunShown(bool original, std::mt19937 &rng)
{
    World &w = gw;
    FillShown(rng);
    Body<Shown>(original, 0x26a700, &B::UpdateShownBones)(w.object.bytes, nullptr);
    drawfx::Note("refs", {uint32_t(w.cursor.refs), uint32_t(w.begin.refs), uint32_t(w.end.refs),
                          uint32_t(w.extensionBase.refs), w.boxCalls});
    NoteObject("object", w.object);
}

// The getters and tree helpers both tests stand in.
struct Getters {
    shape::StandIn detail{0xaead80, &nGZSceneGraph::GetDetailObject, &StandDetail};
    shape::StandIn system{0x20defb, &nTSSG::GetCachedSgSystem, &StandSystem};
    shape::StandIn level{0x20df51, &nTSSG::GetCachedLevelService, &StandLevel};
    shape::StandIn singleton{0x20de51, &GetCachedSingletonB, &StandSingleton};
    shape::StandIn grow{0xae7d00, &nGZSceneGraph::GrowByShapeBounds, &StandGrow};
    shape::StandIn bound{0xaeb210, &nGZSceneGraph::SetBoundFlagInTree, &StandBoundFlag};
};

} // namespace

// Verifies (lane 261126g): ObjectFade 0x25a4b0.
DIFF_TEST(SG_ObjectFade, 0x25a4b0)
{
    gCtx = &ctx;
    Getters getters;
    sgfx::CheckSides(ctx, "cObject fade", 3000, [&](uint32_t seed, drawfx::Cells &cells) { Build(seed, cells); },
                     [&](bool original, std::mt19937 &rng) {
                         RunFade(original, rng);
                         ++ctx.cases;
                     });
}

// Verifies (lane 261126g): UpdateShownBones 0x26a700.
DIFF_TEST(SG_ObjectShownBones, 0x26a700)
{
    gCtx = &ctx;
    Getters getters;
    shape::StandIn fade{0x25a4b0, &B::ObjectFade, &StandFade};
    shape::StandIn other{0x262880, &B::OtherObjectScale, &StandOther};
    shape::StandIn snow{0x25dad0, &B::IsOutdoorsInSnow, &StandSnow};
    shape::StandIn floor{0x265780, &B::ApplyShownToFloor, &StandFloor};
    shape::StandIn route{0x266620, &B::SendRouteMessage, &StandRoute};
    shape::StandIn footprint{0x265680, &B::SyncKind8Footprint, &StandFootprint};
    shape::StandIn kind13{0x266700, &B::SyncKind13Hidden, &StandKind13};
    sgfx::CheckSides(ctx, "cObject shown bones", 4000, [&](uint32_t seed, drawfx::Cells &cells) { Build(seed, cells); },
                     [&](bool original, std::mt19937 &rng) {
                         RunShown(original, rng);
                         ++ctx.cases;
                     });
}
