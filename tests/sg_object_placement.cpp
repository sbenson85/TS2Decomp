// Differential tests of nTSSG::cObject's load, show / hide and room bodies (lane 261125n; src/sg/cObjectPlacement.h):
// each body called at its RVA and against ours, on an object both sides build alike.
//
// The object is laid out as in tests/sg_object_slots.cpp (sg/cObject.h, cObjectMembers): primary vfptr +0 (a fake: its
// slot 12 answers UpdateRoom's own room), vbptr +4, data +0x7c on, the aggregate bodies' `this` at +0x13c, the cIObject
// bodies' at +0x144. The vbptr's table places the real cIObject face at +0x144 or, on odd seeds, at +0x170 with a decoy
// fake of the same interface at +0x144, so a body that calls through `this` instead of the vbptr logs the decoy's id. The
// owner (+0x88), the holders its slot 69 hands out, the held objects they answer (children laid out the same way, their
// aggregates at +0x13c), the shadow (+0x8c) and the one the framework makes, the effects extension the face's slot 24
// finds (a buffer: the extension's face +0, its vbptr +4, the cIExtension base +8), the transform nodes, the world DB
// (cell 0x10cc45c), its partitions and outside support are fakes. Each case notes the result and every word of the object
// after the call.
//
// Stand-ins (both sides, tests/code_patch.h): FindNodeByName 0xae7490, NextSkinExtension 0xaea060, FindSubsetMaterial
// 0x3acd30, worldheights::WithLevelOfGround 0x7ddd90 and GZCOM 0x1ae18d, all ours, each noting its
// arguments. Update's three steps (0x26a700, 0x26a350, 0x26a550; thiscall on the object: Update sets ecx to `this` -
// 0x144 before each, 0x261b05 / 0x261b1d / 0x261b44) are stood in for in Update's case on both sides, noting `this` and,
// from the seed, clearing the shown byte or the shadow so a body that kept them across the call differs: all three ours
// (0x26a700 lane 261126g, the other two lane 261125o), stood in for the image's and ours.
//
// Update's steps on their own (lane 261125o): UpdateTransform asks the object's aggregate (+0x13c, a fake) for the
// 0x1a34f3f4 face (laid out as the effects extension, released through its base), reads the world transform of the root
// bone FindRootBone 0x3ace40 finds (stood in: the named node or none) or of the face, against a cache planted about it;
// UpdateShadowMode reads the owner's attributes 0x44 and 0x2a, the face's word 108, ObjectById 0x3abe70 (stood in: a
// holder or none) and the held object's shadow; PlacedShadowMode the byte 0xff81e0 (a cell, from the seed).
//
// SyncPlacement (lane 261125o): the owner's slot 187 writes every out as cTSObject's 0x542b90 does (level, container or
// null, a slot about the container's count, the in-world byte); the container is an owner-like fake whose slot 82 names
// the slot into the caller's cRZString (short names: no heap), slot 12 hands a child's face, slot 78 the slot's position
// (its out or a vector of its own); the face's parent is a state (none, the named node, the scene's level node or
// another) that RemoveChild of the face clears and the scene's slots 8 / 11 set. Stood in on both sides: the scene getter
// 0x211ce1 and the cutout step 0x258250 (thiscall, noted; ours since lane 261126m); QuaternionAngles 0x1a77c0 is each side's own (ours since lane
// 261126e).
//
// Narrowings (demands beyond what the original handles; the original crashes on each):
//   the owner (+0x88) is present for the bodies that read it unchecked: HeldObjectAt, the load step and CreateShadow,
//   ShadowMode, and EnsureLoaded / Activate on an object not loaded yet (the simulator object owns every placed object);
//   the framework always hands a shadow (CreateShadow calls its Init unchecked); the world DB, its partitions and its
//   outside support are present (UpdateRoom calls through them unchecked); HeldObjectAt is asked for an index below the
//   owner's count only (its callers' loops).
//   UpdateShadowMode has a shadow (+0x8c; it calls SetEnabled on it unchecked: in the game the step runs after the load
//   step made one, and Update calls the shadow unchecked as well). Its SetEnabled argument is compared as the byte the
//   callee reads (cShadow::SetEnabled 0x356930 takes a uint8_t): the original passes IsShadowEnabled's whole eax on.
//   The cIObject bodies' null-object branch (`this` = 0x144, FaceOrNull) is not reached: each body reads the object's
//   members as well, which a null object does not have.
//
// ModelName, LoadOrQueueModel and Detach (lane 261126a, SG_ObjectModel): UndoAllSkins 0xaea5c0 (ours) stood in on both
// sides, noting its argument; the string table text through tsfake's resource manager. Their narrowings are listed at
// their section (ModelWorld).
#include "code_patch.h"
#include "difftest.h"
#include "sgfx.h"
#include "ts_string_fake.h"

#include "rz/RZMemory.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "sg/DesignMode.h"
#include "sg/SGUtilities.h"
#include "sg/cObjectBones.h"
#include "sg/cObjectPlacement.h"
#include "sg/cShadow.h"
#include "sg/cShadowManager.h"
#include "sg/cSkinExtension.h"
#include "world/ObjectPlacement.h"
#include "world/WorldHeights.h"
#include "sg/SgSystemService.h"

#include <array>
#include <cmath>
#include <bit>
#include <cstdint>
#include <cstring>
#include <limits>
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

// cIObject (135 slots): only the ones the bodies under test call are settled.
constexpr At kFaceAt[] = {
    {24, {3, Ret::Int, true, "FindExtension", "uau"}},
    {34, {0, Ret::Int, true, "GetParent", ""}},
    {54, {1, Ret::Int, true, "GetWorldTransform", "a"}},
    {62, {2, Ret::Int, true, "SetTransformParts", "F3F4"}},
    {63, {1, Ret::Int, true, "SetTransform", "F7"}},
    {64, {1, Ret::Int, true, "SetTranslation", "F3"}},
    {65, {1, Ret::Int, true, "SetRotation", "F4"}},
    {72, {1, Ret::Int, true, "GetBoundBox", "a"}},
    {82, {0, Ret::Int, true, "Slot82", ""}},
    {84, {1, Ret::Int, true, "SyncPlacement", "u"}},
    {91, {1, Ret::Int, true, "FindNamedNode", "s"}},
    {53, {1, Ret::Int, true, "GetLocalTransform", "a"}},
    {98, {0, Ret::Int, true, "SettleOnGround", ""}},
    // Narrowed (arg 4 "b"): ApplySkinMaterial (cObjectSkins.cpp) only reads the low byte of `force`.
    {103, {4, Ret::Int, true, "Slot103", "uuub"}},
    {108, {0, Ret::Int, true, "GetHolderId", ""}},
    {109, {1, Ret::Int, true, "SetHolderId", "u"}},
    {110, {0, Ret::Int, true, "ClearHolderId", ""}},
    {111, {0, Ret::Int, true, "UpdateRoom", ""}},
    {114, {0, Ret::Int, true, "Show", ""}},
    {115, {0, Ret::Int, true, "Hide", ""}},
    {120, {0, Ret::Int, true, "GetOwner", ""}},
    {130, {0, Ret::Int, true, "IsShadowEnabled", ""}},
    {132, {0, Ret::Int, true, "HasHolderId", ""}},
};
constexpr auto kFaceSlots = Plain<135>(kFaceAt);
constexpr drawfx::Iface kFace{"cIObject", 135, kFaceSlots.data(), false, kDeclared};
// The primary table (13 slots): 1 and 2 apply the owner's translation and rotation attributes; 12 (out) answers the
// object's own room, a byte.
constexpr At kPrimaryAt[] = {{1, {0, Ret::Int, true, "ApplyTranslationAttributes", ""}},
                             {2, {0, Ret::Int, true, "ApplyRotationAttribute", ""}},
                             {9, {4, Ret::Int, true, "PlaceFootprint", "F3W1uu"}},
                             {10, {3, Ret::Int, true, "UnplaceFootprint", "F3W1u"}},
                             {12, {1, Ret::Int, true, "PrimarySlot12", "a"}}};
constexpr auto kPrimarySlots = Plain<13>(kPrimaryAt);
constexpr drawfx::Iface kPrimary{"cObjectPrimary", 13, kPrimarySlots.data(), false, kDeclared};
// cIEdithObjectAggregate: a held object is counted through it; UpdateTransform asks the object's own for 0x1a34f3f4.
constexpr At kAggregateAt[] = {{0, {2, Ret::Int, true, "QueryInterface", "ua"}}, {1, kAddRef}, {2, kRelease}};
constexpr auto kAggregateSlots = Plain<3>(kAggregateAt);
constexpr drawfx::Iface kAggregate{"Aggregate", 3, kAggregateSlots.data(), false, kDeclared};
// The 0x1a34f3f4 face (laid out as the effects extension: face, vbptr, base): its slot 19 hands a state whose slot 21
// is 0 when nothing changed.
constexpr At kComponentAt[] = {{19, {0, Ret::Int, true, "Slot19", ""}}};
constexpr auto kComponentSlots = Plain<20>(kComponentAt);
constexpr drawfx::Iface kComponent{"Component1a34f3f4", 20, kComponentSlots.data(), false, kDeclared};
constexpr At kComponentStateAt[] = {{21, {0, Ret::Int, true, "Slot21", ""}}};
constexpr auto kComponentStateSlots = Plain<22>(kComponentStateAt);
constexpr drawfx::Iface kComponentState{"ComponentState", 22, kComponentStateSlots.data(), false, kDeclared};
// ifaces::cTSObject (the owner).
constexpr At kOwnerAt[] = {
    {0, {2, Ret::Int, true, "QueryInterface", "uu"}},
    {2, kRelease},
    {12, {3, Ret::Int, true, "Slot12", "uua"}},
    {13, {1, Ret::Int, true, "GetAttribute", "u"}},
    {42, {1, Ret::Int, true, "Position", "a"}},
    {43, {0, Ret::Int, true, "GetFacingNotch", ""}},
    {44, {0, Ret::Float, true, "Slot44", ""}},
    {47, {0, Ret::Int, true, "GetObjectId", ""}},
    {66, {0, Ret::Int, true, "Slot66", ""}},
    {68, {1, Ret::Int, true, "Slot68", "u"}},
    {69, {1, Ret::Int, true, "Slot69", "u"}},
    {78, {2, Ret::Int, true, "Slot78", "au"}},
    {82, {4, Ret::Int, true, "Slot82", "uuau"}},
    {92, {0, Ret::Int, true, "GetName", ""}},
    {98, {0, Ret::Int, true, "ObjectKind", ""}},
    {138, {0, Ret::Int, true, "Slot138", ""}},
    {144, {0, Ret::Int, true, "Slot144", ""}},
    {187, {5, Ret::Int, true, "Slot187", "aaaaa"}},
    {188, {0, Ret::Int, true, "IsAvailable", ""}},
    {189, {0, Ret::Int, true, "Slot189", ""}},
};
constexpr auto kOwnerSlots = Plain<190>(kOwnerAt);
constexpr drawfx::Iface kOwner{"cTSObject", 190, kOwnerSlots.data(), false, kDeclared};
// SetEdithObject's argument: its QueryInterface answers the owner.
constexpr At kSourceAt[] = {{0, {2, Ret::Int, true, "QueryInterface", "uu"}}};
constexpr auto kSourceSlots = Plain<3>(kSourceAt);
constexpr drawfx::Iface kSource{"Source", 3, kSourceSlots.data(), false, kDeclared};
// What the owner's slot 69 hands out: its slot 9 answers an object of a class (class id, iid, out).
constexpr At kHolderAt[] = {{9, {3, Ret::Int, true, "Slot9", "uua"}}};
constexpr auto kHolderSlots = Plain<10>(kHolderAt);
constexpr drawfx::Iface kHolder{"Holder", 10, kHolderSlots.data(), false, kDeclared};
// nTSSG::cIShadow.
constexpr At kShadowAt[] = {
    {2, kRelease},
    {3, {0, Ret::Int, true, "Init", ""}},
    {5, {1, Ret::Int, true, "SetObject", "u"}},
    {6, {1, Ret::Int, true, "SetMode", "u"}},
    {7, {1, Ret::Int, true, "SetEnabled", "b"}}, // a byte (cShadow::SetEnabled 0x356930 reads only it)
    {10, {0, Ret::Int, true, "Show", ""}},
    {11, {0, Ret::Int, true, "Hide", ""}},
    {12, {0, Ret::Int, true, "Update", ""}},
    {13, {0, Ret::Int, true, "Refresh", ""}},
    {21, {0, Ret::Int, true, "Mode", ""}},
};
constexpr auto kShadowSlots = Plain<22>(kShadowAt);
constexpr drawfx::Iface kShadow{"cIShadow", 22, kShadowSlots.data(), false, kDeclared};
// cIGZCOM: GetClassObject (class, iid, out).
constexpr At kComAt[] = {{3, {3, Ret::Int, true, "GetClassObject", "uuu"}}};
constexpr auto kComSlots = Plain<4>(kComAt);
constexpr drawfx::Iface kCom{"cIGZCOM", 4, kComSlots.data(), false, kDeclared};
// cITSEffectsExtension: 10 and 11 take a word each; its cIExtension base: Release.
constexpr At kEffectsAt[] = {{10, {1, Ret::Int, true, "Slot10", "u"}}, {11, {1, Ret::Int, true, "Slot11", "u"}}};
constexpr auto kEffectsSlots = Plain<12>(kEffectsAt);
constexpr drawfx::Iface kEffects{"cITSEffectsExtension", 12, kEffectsSlots.data(), false, kDeclared};
constexpr At kExtensionAt[] = {{1, kAddRef}, {2, kRelease}};
constexpr auto kExtensionSlots = Plain<3>(kExtensionAt);
constexpr drawfx::Iface kExtension{"cIExtension", 3, kExtensionSlots.data(), false, kDeclared};
// cITransformNode.
constexpr At kNodeAt[] = {
    {1, kAddRef},
    {2, kRelease},
    {46, {1, Ret::Int, true, "RemoveChild", "a"}},
    {54, {1, Ret::Int, true, "GetWorldTransform", "a"}},
    {64, {1, Ret::Int, true, "SetTranslation", "F3"}},
    {65, {1, Ret::Int, true, "SetRotation", "F4"}},
};
constexpr auto kNodeSlots = Plain<66>(kNodeAt);
constexpr drawfx::Iface kNode{"cITransformNode", 66, kNodeSlots.data(), false, kDeclared};
// A container slot's entry (the container's slot 68): its slot 3 answers the slot's id.
constexpr At kEntryAt[] = {{3, {0, Ret::Int, true, "SlotId", ""}}};
constexpr auto kEntrySlots = Plain<4>(kEntryAt);
constexpr drawfx::Iface kEntry{"SlotEntry", 4, kEntrySlots.data(), false, kDeclared};
// The scene (0x211ce1): 8 (node, level) puts a node at a level, 11 (parent, child) a node under another, 21 (level)
// answers a level's node.
constexpr At kSceneAt[] = {{8, {2, Ret::Int, true, "AddAtLevel", "au"}},
                           {11, {2, Ret::Int, true, "AddUnder", "aa"}},
                           {21, {1, Ret::Int, true, "LevelNode", "u"}}};
constexpr auto kSceneSlots = Plain<22>(kSceneAt);
constexpr drawfx::Iface kScene{"Scene", 22, kSceneSlots.data(), false, kDeclared};
// The world DB (35 GetTerrain, 39 GetPartitions, 100 GetOutsideSupport), the partitions (80 GetLevelAt(tile, 0, 0)), the
// outside support (9 (tile), a byte) and the terrain (11 (x, y): its height there, a float).
constexpr At kDbAt[] = {{35, {0, Ret::Int, true, "GetTerrain", ""}},
                        {39, {0, Ret::Int, true, "GetPartitions", ""}},
                        {100, {0, Ret::Int, true, "GetOutsideSupport", ""}}};
constexpr auto kDbSlots = Plain<101>(kDbAt);
constexpr drawfx::Iface kDb{"cIWorldDB", 101, kDbSlots.data(), false, kDeclared};
constexpr At kPartitionsAt[] = {{80, {3, Ret::Int, true, "GetLevelAt", "W3uu"}}};
constexpr auto kPartitionsSlots = Plain<81>(kPartitionsAt);
constexpr drawfx::Iface kPartitions{"cIPartitionManager", 81, kPartitionsSlots.data(), false, kDeclared};
constexpr At kSupportAt[] = {{9, {1, Ret::Int, true, "Slot9", "W3"}}};
constexpr auto kSupportSlots = Plain<10>(kSupportAt);
constexpr drawfx::Iface kSupport{"OutsideSupport", 10, kSupportSlots.data(), false, kDeclared};
constexpr At kTerrainAt[] = {{11, {2, Ret::Float, true, "HeightAt", "uu"}}};
constexpr auto kTerrainSlots = Plain<12>(kTerrainAt);
constexpr drawfx::Iface kTerrain{"cITerrain", 12, kTerrainSlots.data(), false, kDeclared};

// ---- the world ----
constexpr uint32_t kObjectSize = 0x180;
constexpr uint32_t kThisFace = 0x144, kMovedFace = 0x170, kAggregateFace = 0x13c;
constexpr unsigned kChildren = 3, kHolders = 4, kSkins = 3;
constexpr uint32_t kWorldDbCell = 0x10cc45c;
constexpr uint32_t kQueryIid = 0x1234abcd; // an interface the owner answers
constexpr uint32_t kHeldShadowCell = 0xff81e0; // u8: PlacedShadowMode's held object outside casts shadow 4

struct alignas(16) Object {
    uint8_t bytes[kObjectSize];
    int32_t vbtable[3];
    int32_t faceVbtable[2];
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
    Object children[kChildren];
    EffectsBuffer effectsBuffer;
    uint32_t skins[kSkins];
    uint32_t queryOut;
    Fake primary, face, decoy, owner, source, oldShadow, shadow, com, effects, extension, trans, rot, named, db, partitions,
        support;
    Fake holders[kHolders];
    Fake childFaces[kChildren], childAggregates[kChildren];
    // SyncPlacement's: the container (an ifaces::cTSObject like the owner), its slot's entry, the scene and its level's
    // node, another node.
    Fake container, entry, scene, levelNode, otherNode;
    uint32_t faceAt;
    // SyncPlacement's state, from the rng: the face's parent (null or a node fake; RemoveChild of the face clears it,
    // the scene's slots 8 and 11 set it); what the owner's slot 187 writes (value words in owner.value[2..6]); the
    // container's slot position and whether slot 78 answers its out or a vector of its own; the slot's name.
    Fake *parent;
    float slotVector[3];
    bool slotOwnVector;
    const char *slotName;
    // Stand-in state, from the rng.
    uint32_t findMask;    // bit 0 root_trans found, 1 root_rot, 2 another name
    uint32_t subsetMask;  // the shadow subsets found
    uint32_t skinCount;   // NextSkinExtension's chain
    uint32_t stepMask;    // what Update's steps clear
    uint32_t groundSalt, groundCalls, skinCalls;
    bool effectsFound;
    // Update's steps (lane 261125o): the object's aggregate (+0x13c) and the 0x1a34f3f4 face it answers (laid out as
    // the effects extension), the face's world transform, whether FindRootBone finds a bone (the named node), the
    // holder ObjectById answers (-1: none).
    Fake aggregate, componentFace, componentState, componentBase;
    EffectsBuffer componentBuffer;
    uint32_t faceWorld[7];
    bool rootFound;
    int byId;
    // The cIPlaceable bodies' (lane 261125q): the face at +0x70 (only its slot 6 is called), the message server, the
    // owner's attributes 0x3b and 0x62, the two kinds the owner answers in turn, the stand-ins' answers, the arguments.
    Fake placeable, server;
    uint32_t moveType, sceneFlags;
    uint32_t kinds[2];
    unsigned kindCalls;
    int nearest; // NearestOfKind's child (-1: none)
    uint32_t allowFacing, allowPoint;
    float ownerPosition[3];
    float groundZ;
    uint32_t point[3]; // MoveTo's: x and y (floats), the level
    int32_t facingIn;  // SetFacing's
    // SettleOnGround's and RaiseToTerrain's (lane 261126ab): the terrain, the face's local transform, ObjectHeightAt's
    // and GroundHeightAt's answers.
    Fake terrain;
    uint32_t faceLocal[7];
    float heightAt;
    double groundAt;
};
World gw;

template <class T> T &At32(Object &o, uint32_t offset) { return *reinterpret_cast<T *>(o.bytes + offset); }
void *FaceThis(Object &o) { return o.bytes + kThisFace; }
uint32_t Word(std::mt19937 &rng) { return uint32_t(rng()); }
// A byte answer with other bits set above it.
uint32_t ByteWord(std::mt19937 &rng, uint32_t low) { return (Word(rng) & 0xffffff00u) | (low & 0xff); }
uint32_t AnyBool(std::mt19937 &rng) { return rng() % 3 == 0 ? 0u : rng() % 2 ? 1u : uint32_t(rng() % 255 + 1); }

// ---- fake handlers ----
// The owner's GetAttribute: 0x44 (the shadow type) from value[0]; any other index is a call the bodies never make.
uint32_t Attribute(Fake &self, const uint32_t *args)
{
    if (args[0] == 0x44) return self.value[0];
    if (args[0] == 1) return self.value[1];    // the facing (SyncPlacement)
    if (args[0] == 0x2a) return self.value[7]; // the flags (UpdateShadowMode: bit 13, no shadow; MoveTo: the low byte's sign)
    if (args[0] == 0x3b) return gw.moveType;   // MoveTo: 0x9c announces the move
    if (args[0] == 0x62) return gw.sceneFlags; // MoveTo: bit 6 level 0
    drawfx::gErrors.emplace_back("cTSObject::GetAttribute asked for an index the bodies do not read");
    return 0;
}
// Slot 69 (i): holder i as planted (an index past them is an error).
uint32_t HolderAt(Fake &, const uint32_t *args)
{
    if (args[0] >= kHolders) {
        drawfx::gErrors.emplace_back("cTSObject slot 69 asked for a holder past the count");
        return 0;
    }
    return gw.holders[args[0]].value[7] ? drawfx::P(&gw.holders[args[0]]) : 0;
}
// A holder's slot 9: value[0] the mode (0 no object, 1 the object and true, 2 the object but false), value[1] the
// child, value[2] the eax word's bits above al.
uint32_t HolderAnswer(Fake &self, const uint32_t *args)
{
    void **out = reinterpret_cast<void **>(uintptr_t(args[2]));
    const uint32_t mode = self.value[0];
    if (mode) *out = FaceThis(gw.children[self.value[1]]);
    return (self.value[2] & 0xffffff00u) | (mode == 1 ? 1u : 0u);
}
// The face's slot 24 (FindExtension): the effects extension when found; value[6] the answer word.
uint32_t FindExtension(Fake &self, const uint32_t *args)
{
    if (gw.effectsFound) *reinterpret_cast<void **>(uintptr_t(args[1])) = &gw.effectsBuffer.face;
    return self.value[6];
}
// The face's slot 72: the box in value[0..5] written to the hidden out pointer, which comes back.
uint32_t BoundBox(Fake &self, const uint32_t *args)
{
    auto *out = reinterpret_cast<uint32_t *>(uintptr_t(args[0]));
    for (unsigned i = 0; i < 6; ++i) out[i] = self.value[i];
    return args[0];
}
// ---- SyncPlacement's fakes ----
// The owner's slot 187 (cTSObject's 0x542b90 writes every out): the tile pair, the level, the container, the slot (a
// short) and the in-world byte, from value[2..6].
uint32_t Placement(Fake &self, const uint32_t *args)
{
    auto *tile = reinterpret_cast<uint32_t *>(uintptr_t(args[0]));
    tile[0] = 0xffff0000u;
    tile[1] = 0xffff0000u;
    *reinterpret_cast<uint32_t *>(uintptr_t(args[1])) = self.value[2];
    *reinterpret_cast<uint32_t *>(uintptr_t(args[2])) = self.value[3];
    *reinterpret_cast<uint16_t *>(uintptr_t(args[3])) = uint16_t(self.value[4]);
    *reinterpret_cast<uint8_t *>(uintptr_t(args[4])) = uint8_t(self.value[5]);
    return self.value[6];
}
// The container's slot 68: its entry.
uint32_t EntryAt(Fake &, const uint32_t *) { return drawfx::P(&gw.entry); }
// The container's slot 82 (id, 0, name, 0): the slot's name into the cRZString when value[0] says so (short: no heap);
// value[1] the answer (its low byte).
uint32_t SlotName(Fake &self, const uint32_t *args)
{
    if (self.value[0]) reinterpret_cast<cRZString *>(uintptr_t(args[2]))->mString.assign(gw.slotName);
    return self.value[1];
}
// The container's slot 12 (class, iid, out), a query: child value[2]'s face written when value[3] is set; value[4] the
// answer word, its low byte false when nothing was written (a query that answers true writes its out).
uint32_t ContainerObject(Fake &self, const uint32_t *args)
{
    if (!self.value[3]) return self.value[4] & 0xffffff00u;
    *reinterpret_cast<void **>(uintptr_t(args[2])) = FaceThis(gw.children[self.value[2]]);
    return self.value[4];
}
// The container's slot 78 (out, slot): the slot's position, in its out or a vector of its own.
uint32_t SlotPosition(Fake &, const uint32_t *args)
{
    if (gw.slotOwnVector) return drawfx::P(gw.slotVector);
    std::memcpy(reinterpret_cast<void *>(uintptr_t(args[0])), gw.slotVector, 12);
    return args[0];
}
// A held object's FindNamedNode: the named node when value[0] says so.
uint32_t NamedNode(Fake &self, const uint32_t *) { return self.value[0] ? drawfx::P(&gw.named) : 0u; }
// The face's GetParent and the nodes' RemoveChild (of the face: the parent gone).
uint32_t FaceParent(Fake &, const uint32_t *) { return gw.parent ? drawfx::P(gw.parent) : 0u; }
uint32_t RemoveChild(Fake &self, const uint32_t *args)
{
    if (gw.parent == &self && args[0] == drawfx::P(gw.object.bytes + gw.faceAt)) gw.parent = nullptr;
    return self.ret[46];
}
// A node's GetWorldTransform (hidden out): value[0..6] (translation, then the quaternion), the out answered.
uint32_t WorldTransform(Fake &self, const uint32_t *args)
{
    auto *out = reinterpret_cast<uint32_t *>(uintptr_t(args[0]));
    for (unsigned i = 0; i < 7; ++i) out[i] = self.value[i];
    return args[0];
}
// The face's GetWorldTransform (hidden out): gw.faceWorld (its value words are taken).
uint32_t FaceWorldTransform(Fake &, const uint32_t *args)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(args[0])), gw.faceWorld, 28);
    return args[0];
}
// The object's aggregate's QueryInterface (iid, out): for 0x1a34f3f4, when value[0] says so, the component's face
// written, counted (on its base, as the release goes through it) and true; otherwise nothing written and false.
// value[1] the answer word's bits above al.
uint32_t AggregateQuery(Fake &self, const uint32_t *args)
{
    if (args[0] != 0x1a34f3f4u || !self.value[0]) return self.value[1] & 0xffffff00u;
    *reinterpret_cast<void **>(uintptr_t(args[1])) = &gw.componentBuffer.face;
    ++gw.componentBase.refs;
    return (self.value[1] & 0xffffff00u) | 1u;
}
// The scene: slot 8 (node, level) and 11 (parent, child) hang the face (the parent becomes the level's node or the
// parent); 21 answers the level's node (value[0]: null, the level node or another).
uint32_t SceneAdd(Fake &, const uint32_t *) { gw.parent = &gw.levelNode; return 0; }
uint32_t SceneAddUnder(Fake &, const uint32_t *args)
{
    gw.parent = args[0] == drawfx::P(&gw.named) ? &gw.named : &gw.otherNode;
    return 0;
}
uint32_t SceneLevel(Fake &self, const uint32_t *)
{
    return self.value[0] == 0 ? 0u : self.value[0] == 1 ? drawfx::P(&gw.levelNode) : drawfx::P(&gw.otherNode);
}

// The object's state as a call out of a body sees it: the loaded, shown, +0x84 and dirty bytes and the owner and
// shadow pointers (both into gw, the same on both sides). Noted by the calls a body makes between its stores, so a
// store moved across the call shows.
void NoteObjectState()
{
    Object &o = gw.object;
    drawfx::Note("object state", {At32<uint8_t>(o, 0x7e), At32<uint8_t>(o, 0x7f), At32<uint8_t>(o, 0x84),
                                  At32<uint8_t>(o, 0x87), drawfx::P(At32<void *>(o, 0x88)), drawfx::P(At32<void *>(o, 0x8c))});
}
// Release, noting the state (the old owner and old shadow are released between the bodies' stores).
uint32_t ReleaseNoting(Fake &self, const uint32_t *)
{
    NoteObjectState();
    return uint32_t(--self.refs);
}
// A plain slot that notes the state first (face slot 82; the held objects' SetHolderId and Show; the shadow's Show,
// Hide, SetMode and SetEnabled).
template <unsigned Slot> uint32_t PlainNoting(Fake &self, const uint32_t *)
{
    NoteObjectState();
    return self.ret[Slot];
}
// The face's slot 120 (GetOwner): value[7].
uint32_t FaceOwner(Fake &self, const uint32_t *)
{
    NoteObjectState();
    return self.value[7];
}
// The primary's slot 12 (out): value[0] written, value[1] the answer.
uint32_t PrimaryRoom(Fake &self, const uint32_t *args)
{
    *reinterpret_cast<uint32_t *>(uintptr_t(args[0])) = self.value[0];
    return self.value[1];
}
// The framework's GetClassObject: the new shadow written to the out pointer; value[0] the answer.
uint32_t ClassObject(Fake &self, const uint32_t *args)
{
    *reinterpret_cast<void **>(uintptr_t(args[2])) = &gw.shadow;
    return self.value[0];
}

// ---- stand-ins (both sides) ----
void *__cdecl StandFind(const char *name, void *node, int32_t skip)
{
    sgfx::NoteText("find", name);
    drawfx::Note("find in", {drawfx::P(node), uint32_t(skip)});
    unsigned bit = 2;
    if (name && std::strcmp(name, "root_trans") == 0) bit = 0;
    else if (name && std::strcmp(name, "root_rot") == 0) bit = 1;
    if (!(gw.findMask >> bit & 1)) return nullptr;
    return bit == 0 ? &gw.trans : bit == 1 ? &gw.rot : &gw.named;
}
void *__cdecl StandNextSkin(void *node, void *previous)
{
    drawfx::Note("next skin", {drawfx::P(node), drawfx::P(previous)});
    if (++gw.skinCalls > 8) {
        drawfx::gErrors.emplace_back("NextSkinExtension called past the chain's end");
        return nullptr;
    }
    unsigned next = 0;
    if (previous) {
        next = ~0u;
        for (unsigned i = 0; i < kSkins; ++i)
            if (previous == &gw.skins[i]) next = i + 1;
        if (next == ~0u) {
            drawfx::gErrors.emplace_back("NextSkinExtension handed a previous extension it never gave");
            return nullptr;
        }
    }
    return next < gw.skinCount ? &gw.skins[next] : nullptr;
}
const char *__cdecl StandSubset(cIGZUnknown *node, const char *subset)
{
    static const char *const kNames[] = {"groundshadow",    "wallshadow",     "northwallshadow",
                                         "southwallshadow", "eastwallshadow", "westwallshadow"};
    sgfx::NoteText("subset", subset);
    drawfx::Note("subset of", drawfx::P(node));
    for (unsigned i = 0; i < 6; ++i)
        if (subset && std::strcmp(subset, kNames[i]) == 0) return gw.subsetMask >> i & 1 ? "material" : nullptr;
    drawfx::gErrors.emplace_back("FindSubsetMaterial asked for a subset the bodies do not name");
    return nullptr;
}
int32_t *__cdecl StandGround(int32_t *out, const float *in)
{
    const uint32_t call = gw.groundCalls++;
    std::mt19937 gen(gw.groundSalt + call * 7u);
    const int32_t v[3] = {int32_t(gen() % 64), int32_t(gen() % 64), int32_t(gen() % 5)};
    std::memcpy(out, v, 12);
    uint32_t bits[3];
    std::memcpy(bits, in, 12);
    drawfx::Note("ground", {bits[0], bits[1], bits[2]});
    return out;
}
void *__cdecl StandFramework()
{
    drawfx::Note("framework", 0);
    return &gw.com;
}
// Update's steps: `this` noted; the step's bit in stepMask clears the shown byte (+0x7f) and the one above clears the
// shadow (+0x8c), as a body that cached them would not see.
void Step(void *self, const char *label, unsigned shift)
{
    drawfx::Note(label, drawfx::P(self));
    Object &o = gw.object;
    if (self != o.bytes) {
        drawfx::gErrors.emplace_back("an Update step was handed another object");
        return;
    }
    if (gw.stepMask >> shift & 1) At32<uint8_t>(o, 0x7f) = 0;
    if (gw.stepMask >> (shift + 1) & 1) At32<void *>(o, 0x8c) = nullptr;
}
// SyncPlacement's: the scene getter 0x211ce1 and the cutout step 0x258250 (thiscall on the object, the parent node).
void *__cdecl StandScene()
{
    drawfx::Note("scene", 0);
    return &gw.scene;
}
void __fastcall StandCutout(void *self, void *, nGZSceneGraph::cICompositionTreeNode *parent)
{
    drawfx::Note("cutout", {drawfx::P(self), drawfx::P(parent)});
}
void __fastcall StandShownBones(void *self, void *) { Step(self, "step 0x26a700", 0); }
void __fastcall StandTransform(void *self, void *) { Step(self, "step 0x26a350", 2); }
void __fastcall StandShadowMode(void *self, void *) { Step(self, "step 0x26a550", 4); }
// UpdateTransform's FindRootBone 0x3ace40 and UpdateShadowMode's ObjectById 0x3abe70 (ours): the argument noted; the
// named node or none, a holder or none.
void *__cdecl StandRootBone(cIGZUnknown *node)
{
    drawfx::Note("root bone of", drawfx::P(node));
    return gw.rootFound ? &gw.named : nullptr;
}
void *StandObjectById(int16_t id)
{
    drawfx::Note("object by id", uint32_t(int32_t(id)));
    return gw.byId < 0 ? nullptr : &gw.holders[gw.byId];
}

float Finite(std::mt19937 &rng)
{
    switch (rng() % 5) {
    case 0: return 0.0f;
    case 1: return -0.0f;
    case 2: return float(int(rng() % 2001) - 1000) * 0.125f;
    default: return (float(rng() % 2000001) - 1000000.0f) / 999983.0f;
    }
}

void Build(uint32_t seed, drawfx::Cells &cells)
{
    World &w = gw;
    std::memset(&w.object, 0, sizeof(w.object));
    std::memset(w.children, 0, sizeof(w.children));
    w.faceAt = (seed & 1) ? kMovedFace : kThisFace;
    w.primary.Reset<kPrimary>(100);
    w.face.Reset<kFace>(101);
    w.decoy.Reset<kFace>(102);
    w.owner.Reset<kOwner>(103);
    w.source.Reset<kSource>(104);
    w.oldShadow.Reset<kShadow>(105);
    w.shadow.Reset<kShadow>(106);
    w.com.Reset<kCom>(107);
    w.effects.Reset<kEffects>(108);
    w.extension.Reset<kExtension>(109);
    w.trans.Reset<kNode>(110);
    w.rot.Reset<kNode>(111);
    w.named.Reset<kNode>(112);
    w.db.Reset<kDb>(113);
    w.partitions.Reset<kPartitions>(114);
    w.support.Reset<kSupport>(115);
    for (unsigned i = 0; i < kHolders; ++i) w.holders[i].Reset<kHolder>(120 + i);
    for (unsigned i = 0; i < kChildren; ++i) {
        w.childFaces[i].Reset<kFace>(130 + i);
        w.childAggregates[i].Reset<kAggregate>(140 + i);
    }
    w.container.Reset<kOwner>(150);
    w.entry.Reset<kEntry>(151);
    w.scene.Reset<kScene>(152);
    w.levelNode.Reset<kNode>(153);
    w.otherNode.Reset<kNode>(154);
    w.aggregate.Reset<kAggregate>(155);
    w.componentFace.Reset<kComponent>(156);
    w.componentState.Reset<kComponentState>(157);
    w.componentBase.Reset<kExtension>(158);
    cells.Set(kWorldDbCell, drawfx::P(&w.db));
    // PlacedShadowMode's byte (the word's other bytes kept): 0, 1 or a high bit alone.
    static const uint8_t kHeldFlags[] = {0, 1, 0x80};
    cells.Set(kHeldShadowCell, (*GameAddress<uint32_t>(kHeldShadowCell) & ~0xffu) | kHeldFlags[(seed >> 1) % 3]);
}

// The owner kinds: a person (2), the wall kinds 8-12 and others.
constexpr uint32_t kKinds[] = {2, 8, 9, 10, 11, 12, 7, 13, 0, 1, 3, 0x102};
constexpr int32_t kCounts[] = {0, 1, 2, 3, 4, -1, int32_t(0x80000000)};

void Fill(std::mt19937 &rng, bool needOwner)
{
    World &w = gw;
    Object &o = w.object;
    std::memset(o.bytes, 0, sizeof(o.bytes));
    for (uint32_t at = 8; at < kObjectSize; at += 4) At32<uint32_t>(o, at) = Word(rng);
    o.vbtable[0] = -4;
    o.vbtable[1] = int32_t(kAggregateFace) - 4;
    o.vbtable[2] = int32_t(w.faceAt) - 4;
    At32<const int32_t *>(o, 4) = o.vbtable;
    w.primary.Embed(o.bytes);
    w.face.Embed(o.bytes + w.faceAt);
    if (w.faceAt != kThisFace) w.decoy.Embed(o.bytes + kThisFace);

    // The members the bodies read, boundaries planted: the bytes 0x7d-0x87 are 0, 1, 2 or as filled.
    for (uint32_t at = 0x7d; at <= 0x87; ++at) {
        const uint32_t pick = rng() % 4;
        if (pick < 3) At32<uint8_t>(o, at) = uint8_t(pick == 2 ? 2 : pick);
    }
    static const int16_t kTypes[] = {0, 1, 2, 3, 4, -1};
    if (rng() % 4) At32<int16_t>(o, 0x10a) = kTypes[rng() % 6];
    const bool owned = needOwner || rng() % 5 != 0;
    At32<void *>(o, 0x88) = owned ? static_cast<void *>(&w.owner) : nullptr;
    At32<void *>(o, 0x8c) = rng() % 3 ? static_cast<void *>(&w.oldShadow) : nullptr;

    // The owner.
    static const uint32_t kTypeWords[] = {0, 1, 2, 3, 4, 0xffff0002u, 0x10003u, 0xffffu};
    w.owner.value[0] = rng() % 4 ? kTypeWords[rng() % 8] : Word(rng);
    w.owner.On(13, Attribute);
    w.owner.Returns(47, Word(rng));
    w.owner.Returns(98, kKinds[rng() % (sizeof(kKinds) / 4)]);
    w.owner.Returns(66, uint32_t(kCounts[rng() % 7]));
    w.owner.On(69, HolderAt);
    w.owner.Returns(144, ByteWord(rng, AnyBool(rng)));
    w.owner.Returns(188, ByteWord(rng, AnyBool(rng)));
    w.owner.Returns(189, ByteWord(rng, AnyBool(rng)));
    w.owner.Returns(0, ByteWord(rng, 0));
    w.owner.AddFace(kQueryIid, w.named);
    for (unsigned i = 0; i < kHolders; ++i) {
        Fake &h = w.holders[i];
        h.value[7] = rng() % 4 != 0; // present
        h.value[0] = rng() % 3;
        h.value[1] = rng() % kChildren;
        h.value[2] = Word(rng);
        h.On(9, HolderAnswer);
    }
    // The children: laid out as cObject, the face at +0x144 (its vbptr at +0x148: the aggregate at -0xc from it).
    for (unsigned i = 0; i < kChildren; ++i) {
        Object &c = w.children[i];
        for (uint32_t at = 8; at < kObjectSize; at += 4) At32<uint32_t>(c, at) = Word(rng);
        c.faceVbtable[0] = -4;
        c.faceVbtable[1] = int32_t(kAggregateFace) - int32_t(kThisFace + 4);
        At32<const int32_t *>(c, kThisFace + 4) = c.faceVbtable;
        w.childFaces[i].Embed(c.bytes + kThisFace);
        w.childAggregates[i].Embed(c.bytes + kAggregateFace);
        w.childFaces[i].On(109, PlainNoting<109>);
        w.childFaces[i].On(114, PlainNoting<114>);
    }
    // SetEdithObject's argument answers the owner half the time.
    if (rng() % 2) w.source.AddFace(0x9b25d761u, w.owner);
    w.source.Returns(0, ByteWord(rng, 0));

    // The effects extension.
    EffectsBuffer &e = w.effectsBuffer;
    e.vbtable[0] = -4;
    e.vbtable[1] = 4;
    e.vbptr = e.vbtable;
    w.effects.Embed(&e.face);
    w.extension.Embed(&e.base);
    w.effectsFound = rng() % 3 != 0;

    // The real face (the decoy alike, so a call through it differs only by its id).
    const uint32_t faceOwner = rng() % 4 ? drawfx::P(&w.owner) : 0u;
    for (Fake *f : {&w.face, &w.decoy}) {
        for (unsigned i = 0; i < 6; ++i) f->value[i] = std::bit_cast<uint32_t>(Finite(rng));
        f->value[6] = Word(rng);
        f->value[7] = faceOwner;
        f->On(24, FindExtension);
        f->On(72, BoundBox);
        f->On(120, FaceOwner);
        f->On(82, PlainNoting<82>);
    }
    w.owner.On(2, ReleaseNoting);
    w.oldShadow.On(2, ReleaseNoting);
    for (Fake *s : {&w.oldShadow, &w.shadow}) {
        s->On(10, PlainNoting<10>);
        s->On(11, PlainNoting<11>);
        s->On(6, PlainNoting<6>); // SetMode and SetEnabled: UpdateShadowMode clears +0x87 before or after them
        s->On(7, PlainNoting<7>);
    }
    // The box's halves the other way round sometimes (max below min).
    w.primary.value[0] = rng() % 2 ? Word(rng) & 0xffff0000u : Word(rng) % 4;
    w.primary.value[1] = ByteWord(rng, AnyBool(rng));
    w.primary.On(12, PrimaryRoom);
    w.com.value[0] = Word(rng);
    w.com.On(3, ClassObject);

    // The world: the room's word (its low half the room), the support byte.
    static const uint32_t kRooms[] = {0, 1, 2, 0x10000u, 0xffff0000u, 0xffff0003u, 0x7fff};
    w.db.Returns(39, drawfx::P(&w.partitions));
    w.db.Returns(100, drawfx::P(&w.support));
    w.partitions.Returns(80, rng() % 4 ? kRooms[rng() % 7] : Word(rng));
    w.support.Returns(9, ByteWord(rng, rng() % 2 ? rng() % 3 : AnyBool(rng)));

    // The stand-ins.
    w.findMask = rng() % 8;
    w.subsetMask = rng() % 2 ? 0u : rng() % 3 ? 1u << (rng() % 6) : uint32_t(rng() % 64);
    w.skinCount = rng() % (kSkins + 1);
    // (bit 5 stays clear: the shadow step never drops the shadow, which Update then updates unchecked)
    w.stepMask = rng() % 3 ? 0u : uint32_t(rng() % 32);
    w.groundSalt = Word(rng);
    w.groundCalls = 0;
    w.skinCalls = 0;

    // SyncPlacement's. The facing (attribute 1): the notches, their edges and words with high bits.
    static const uint32_t kFacings[] = {0, 1, 2, 4, 6, 7, 8, 0xffff, 0x10002u, 0xfffe0001u};
    w.owner.value[1] = rng() % 4 ? kFacings[rng() % 10] : Word(rng);
    // Slot 187: the level, the container, the slot (boundaries about the container's count), the in-world byte.
    static const int32_t kLevels[] = {0, 1, 2, 5, -1};
    const int32_t containerCount = kCounts[rng() % 5]; // 0..4
    w.container.Returns(66, uint32_t(containerCount));
    w.owner.value[2] = rng() % 4 ? uint32_t(kLevels[rng() % 5]) : Word(rng);
    w.owner.value[3] = rng() % 4 ? drawfx::P(&w.container) : 0u;
    const int32_t slots[] = {-1, 0, containerCount - 1, containerCount, containerCount + 1, int32_t(0x8000), 0x7fff};
    w.owner.value[4] = (Word(rng) & 0xffff0000u) | (uint32_t(slots[rng() % 7]) & 0xffffu);
    w.owner.value[5] = rng() % 3 ? AnyBool(rng) : 0u;
    w.owner.value[6] = Word(rng);
    w.owner.On(187, Placement);
    // The container's slot: its entry's id, its name, the held object (a child) and its node, its position.
    w.container.On(68, EntryAt);
    w.entry.Returns(3, Word(rng));
    static const char *const kSlotNames[] = {"slot_0", "", "container_slot1"};
    w.slotName = kSlotNames[rng() % 3];
    w.container.value[0] = rng() % 4 != 0;
    w.container.value[1] = ByteWord(rng, AnyBool(rng) * (rng() % 3 != 0));
    w.container.On(82, SlotName);
    w.container.value[2] = rng() % kChildren;
    w.container.value[3] = rng() % 4 != 0;
    w.container.value[4] = ByteWord(rng, AnyBool(rng) * (rng() % 4 != 0));
    w.container.On(12, ContainerObject);
    for (float &f : w.slotVector) f = Finite(rng);
    w.slotOwnVector = rng() % 2;
    w.container.On(78, SlotPosition);
    for (unsigned i = 0; i < kChildren; ++i) {
        w.childFaces[i].value[0] = rng() % 4 != 0;
        w.childFaces[i].On(91, NamedNode);
    }
    // The face's parent: none, the named node, the level's node or another.
    static Fake *const kParents[] = {nullptr, &w.named, &w.levelNode, &w.otherNode};
    w.parent = kParents[rng() % 4];
    for (Fake *f : {&w.face, &w.decoy}) f->On(34, FaceParent);
    for (Fake *n : {&w.named, &w.levelNode, &w.otherNode}) {
        n->On(46, RemoveChild);
        n->On(54, WorldTransform);
        for (unsigned i = 0; i < 3; ++i) n->value[i] = std::bit_cast<uint32_t>(Finite(rng));
        // The rotation: about z mostly (the angles' third), or any.
        const float angle = float(int(rng() % 721) - 360) * 0.0174532925f, half = angle * 0.5f;
        const bool aboutZ = rng() % 3 != 0;
        const float q[4] = {aboutZ ? 0.0f : Finite(rng) * 0.01f, aboutZ ? 0.0f : Finite(rng) * 0.01f, std::sin(half),
                            std::cos(half)};
        for (unsigned i = 0; i < 4; ++i) n->value[3 + i] = std::bit_cast<uint32_t>(q[i]);
    }
    w.scene.On(8, SceneAdd);
    w.scene.On(11, SceneAddUnder);
    w.scene.value[0] = rng() % 3;
    w.scene.On(21, SceneLevel);

    // Update's steps (lane 261125o). The aggregate and the 0x1a34f3f4 component (changed: 0, 1, a bit above the byte,
    // all bits).
    w.aggregate.Embed(o.bytes + kAggregateFace);
    w.aggregate.value[0] = rng() % 3 != 0;
    w.aggregate.value[1] = Word(rng);
    w.aggregate.On(0, AggregateQuery);
    EffectsBuffer &cb = w.componentBuffer;
    cb.vbtable[0] = -4;
    cb.vbtable[1] = 4;
    cb.vbptr = cb.vbtable;
    w.componentFace.Embed(&cb.face);
    w.componentBase.Embed(&cb.base);
    w.componentFace.Returns(19, drawfx::P(&w.componentState));
    static const uint32_t kChanged[] = {0, 1, 0x100, 0xffffffffu};
    w.componentState.Returns(21, kChanged[rng() % 4]);
    // The world transforms: the root bone found (the named node's) or the face's own.
    w.rootFound = rng() % 2;
    for (uint32_t &v : w.faceWorld) v = std::bit_cast<uint32_t>(Finite(rng));
    // The holder's id (GetHolderId; HasHolderId is its being set, as cObject's 0x25dab0 answers), the holder ObjectById
    // answers, the held objects' shadows.
    static const uint32_t kWords108[] = {0, 1, 0xffff, 0x8000, 0x10000};
    const uint32_t word108 = (Word(rng) & 0xffff0000u) | (rng() % 4 ? kWords108[rng() % 5] : Word(rng) & 0xffffu);
    const uint32_t has108 = ByteWord(rng, (word108 & 0xffffu) != 0);
    for (Fake *f : {&w.face, &w.decoy}) {
        f->On(54, FaceWorldTransform);
        f->Returns(108, word108);
        f->Returns(132, has108);
    }
    w.byId = rng() % 4 == 0 ? -1 : int(rng() % kHolders);
    for (unsigned i = 0; i < kChildren; ++i) w.childFaces[i].Returns(130, ByteWord(rng, AnyBool(rng)));
    // The owner's flags (attribute 0x2a: bit 13 and its neighbours), the shadows' modes (3 the subset shadow, a bit
    // above the byte).
    static const uint32_t kFlagWords[] = {0, 0x2000, 0xffffdfffu, 0xffffffffu, 0x1000, 0x4000};
    w.owner.value[7] = rng() % 3 ? kFlagWords[rng() % 6] : Word(rng);
    static const uint32_t kModes[] = {0, 1, 2, 3, 3, 4, 0x103};
    for (Fake *s : {&w.oldShadow, &w.shadow}) s->Returns(21, kModes[rng() % 7]);
}

// Update's steps read a person (2) and the kind that never shows a shadow (0x13): planted often.
void PlantKind(std::mt19937 &rng)
{
    if (rng() % 3) gw.owner.Returns(98, rng() % 2 ? 2u : 0x13u);
}
// UpdateTransform's cache (+0x118, seven floats): the world transform it will read, equal, one word moved by about the
// threshold 0.02 (from 0 sometimes, so the distance is the step exactly), two words moved by 0.015 each (each under the
// threshold, together over it), all zero, or the words Fill left.
void PlantCache(std::mt19937 &rng)
{
    Object &o = gw.object;
    uint32_t *const world = gw.rootFound ? gw.named.value : gw.faceWorld;
    const unsigned how = rng() % 6;
    if (how == 4) return;
    float cache[7];
    for (unsigned i = 0; i < 7; ++i) cache[i] = how == 3 ? 0.0f : std::bit_cast<float>(world[i]);
    const unsigned k = rng() % 7;
    if (how == 5) {
        // Exactly the threshold (the float distance of 0.02f from 0 is 0.02f): `>` does not move.
        world[k] = 0;
        cache[k] = rng() % 2 ? 0.02f : -0.02f;
    } else if (how == 1) {
        static const float kSteps[] = {0.02f, std::nextafter(0.02f, 0.0f), std::nextafter(0.02f, 1.0f), 0.01f, 1.0f};
        if (rng() % 2) world[k] = 0, cache[k] = 0.0f;
        const float d = kSteps[rng() % 5];
        cache[k] = std::bit_cast<float>(world[k]) + (rng() % 2 ? d : -d);
    } else if (how == 2) {
        const unsigned k2 = (k + 1) % 7;
        world[k] = world[k2] = 0;
        cache[k] = 0.015f;
        cache[k2] = -0.015f;
    }
    std::memcpy(o.bytes + 0x118, cache, sizeof(cache));
}

void NoteObject(const char *label, Object &o)
{
    drawfx::Call c;
    c.note = label;
    for (uint32_t at = 0; at < kObjectSize; at += 4) c.words.push_back(At32<uint32_t>(o, at));
    drawfx::gLog.push_back(std::move(c));
}

using V0 = void(__fastcall *)(void *, void *);
using V1 = void(__fastcall *)(void *, void *, uint32_t);
using V3 = void(__fastcall *)(void *, void *, const char *, const char *, uint32_t);
using U0 = uint32_t(__fastcall *)(void *, void *);
using U1 = uint32_t(__fastcall *)(void *, void *, uint32_t);
using B1 = uint8_t(__fastcall *)(void *, void *, uint32_t);
using B2 = uint8_t(__fastcall *)(void *, void *, uint32_t, void *);
using C1 = bool(__cdecl *)(void *);

difftest::Context *gCtx;
template <class F, class G> F Body(bool original, uint32_t rva, G ours)
{
    return original ? gCtx->Original<F>(rva) : reinterpret_cast<F>(ours);
}

// The cases that read the owner unchecked (see the narrowings).
bool NeedsOwner(unsigned which) { return which == 1 || which == 2 || which == 3 || which == 4 || which >= 17; }

constexpr unsigned kCases = 23;
void RunCase(unsigned which, bool original, std::mt19937 &rng)
{
    World &w = gw;
    Fill(rng, NeedsOwner(which));
    Object &o = w.object;
    void *const object = o.bytes;
    void *const face = FaceThis(o);
    void *const aggregate = o.bytes + kAggregateFace;
    const uint32_t a = Word(rng), b = Word(rng), c = Word(rng);
    switch (which) {
    case 0: drawfx::Note("result", Body<U0>(original, 0x25c900, &B::HeldObjectCount)(object, nullptr)); break;
    case 1: {
        const int32_t count = int32_t(w.owner.ret[66]);
        const uint32_t index = count > 0 ? rng() % uint32_t(count) : 0;
        drawfx::Note("result", Body<U1>(original, 0x25c850, &B::HeldObjectAt)(object, nullptr, index));
        break;
    }
    case 2: Body<V0>(original, 0x25f700, &B::LoadOnce)(object, nullptr); break;
    case 3: Body<V0>(original, 0x25b360, &B::CreateShadow)(object, nullptr); break;
    case 4: drawfx::Note("result", Body<U0>(original, 0x25cb50, &B::ShadowMode)(object, nullptr)); break;
    case 5: Body<V0>(original, 0x25d6a0, &B::PassObjectIdToHeld)(object, nullptr); break;
    case 6: {
        void *const node = rng() % 2 ? face : static_cast<void *>(&w.named);
        drawfx::Note("result", Body<C1>(original, 0x3accf0, &nTSSG::HasShadowSubset)(node));
        break;
    }
    case 7: Body<V0>(original, 0x264860, &B::ResetRootTransform)(face, nullptr); break;
    case 8: {
        shape::StandIn transform{0x26a350u, &B::UpdateTransform, &StandTransform};
        shape::StandIn shadowMode{0x26a550u, &B::UpdateShadowMode, &StandShadowMode};
        Body<V0>(original, 0x261af0, &B::Update)(face, nullptr);
        break;
    }
    case 9: {
        static const char *const kNames[] = {nullptr, "root_trans", "hand", ""};
        drawfx::Note("result", Body<U1>(original, 0x267070, &B::FindNamedNode)(face, nullptr, drawfx::P(kNames[rng() % 4])));
        break;
    }
    case 10: // opaque words standing in for the two names; only passed through
        Body<V3>(original, 0x261b80, &B::ForEachSkinExtension)(face, nullptr, reinterpret_cast<const char *>(a),
                                                                reinterpret_cast<const char *>(b), c);
        break;
    case 11: Body<V0>(original, 0x26a0e0, &B::UpdateRoom)(face, nullptr); break;
    case 12: Body<V0>(original, 0x25f290, &B::Show)(face, nullptr); break;
    case 13: Body<V0>(original, 0x25f3e0, &B::Hide)(face, nullptr); break;
    case 14: {
        void *const source = rng() % 4 ? static_cast<void *>(&w.source) : nullptr;
        Body<V1>(original, 0x265730, &B::SetEdithObject)(aggregate, nullptr, drawfx::P(source));
        break;
    }
    case 15: {
        w.queryOut = Word(rng);
        const uint32_t iid = rng() % 2 ? kQueryIid : Word(rng);
        drawfx::Note("result", Body<B2>(original, 0x25cb30, &B::QueryEdithObject)(aggregate, nullptr, iid, &w.queryOut));
        drawfx::Note("out", w.queryOut);
        break;
    }
    case 16: drawfx::Note("result", Body<B1>(original, 0x260f20, &B::PlaceAndApply)(aggregate, nullptr, a)); break;
    case 17: Body<V0>(original, 0x2601b0, &B::EnsureLoaded)(aggregate, nullptr); break;
    case 18: Body<V1>(original, 0x25fef0, &B::Activate)(aggregate, nullptr, a); break;
    case 19: {
        const uint32_t apply = ByteWord(rng, AnyBool(rng) * (rng() % 2));
        Body<V1>(original, 0x25bed0, &B::SyncPlacement)(face, nullptr, apply);
        drawfx::Note("parent", {w.parent ? w.parent->id : 0u, uint32_t(w.named.refs),
                                uint32_t(w.childAggregates[0].refs), uint32_t(w.childAggregates[1].refs),
                                uint32_t(w.childAggregates[2].refs)});
        break;
    }
    case 20:
        PlantKind(rng);
        PlantCache(rng);
        Body<V0>(original, 0x26a350, &B::UpdateTransform)(object, nullptr);
        drawfx::Note("component refs", uint32_t(w.componentBase.refs));
        break;
    case 21:
        PlantKind(rng);
        // the shadow type the owner answers the cached one half the time (bits above the short set)
        if (rng() % 2) w.owner.value[0] = (Word(rng) & 0xffff0000u) | uint16_t(At32<int16_t>(o, 0x10a));
        At32<void *>(o, 0x8c) = &w.oldShadow; // (narrowing: the shadow is called unchecked)
        Body<V0>(original, 0x26a550, &B::UpdateShadowMode)(object, nullptr);
        drawfx::Note("held refs", {uint32_t(w.childAggregates[0].refs), uint32_t(w.childAggregates[1].refs),
                                   uint32_t(w.childAggregates[2].refs)});
        break;
    case 22: drawfx::Note("result", Body<U0>(original, 0x25cab0, &B::PlacedShadowMode)(object, nullptr)); break;
    }
    NoteObject("object", o);
}

// ---- the cIPlaceable bodies (lane 261125q): SetFacing, MoveTo, PutInContainerSlot, Unplace (`this` = object + 0x70) ----
// The same world, with: a cIPlaceable fake at +0x70 (PutInContainerSlot calls its slot 6, Unplace, through it); the
// primary's footprint slots 9 / 10, which note where their pointers point (the placed position +0xd4 and facing +0xe0,
// the caller's point or facing, elsewhere); the owner's position (42), facing notch (43), size (44, a float), name (92),
// slot 138; its kind (98) answered from two planted kinds in turn (the bodies ask twice). Stand-ins (both sides): the
// callees NearestOfKind 0x256d10 (NodeInterfaceRef::AssignNearestOfKind), the placement checks ValidateFacing 0x7e8a30 /
// ValidatePosition 0x7e8c10 (0x256d10 and these two ours since lane 261126e: StandIns, both sides), DetachCutout
// 0x264330, HangUnderSlotNode 0x262580, MovePostTransform 0x263c70 (ours since lane 261126m: StandIns, both sides),
// ObjectPositionAt 0x7e55c0 and SendWorldChangedMessage 0x269ce0 (ours and the image's) and RZMemory::Malloc 0x1be3b0 (a static block, cleared to 0xcd at
// each side's start); the scene and cutout as above. The standard message (MoveTo's) is the image's code on both sides;
// the message server (cell 0x10f519c) is a fake whose post counts the message, so its last Release never frees it. Each
// case notes the object's words, the nodes' and held objects' counts, the parent and the message block after the call.
// SettleOnGround and RaiseToTerrain (cIObject slots 98 / 99, lane 261126ab; `this` = object + 0x144) also call the
// face's GetLocalTransform (53), the world DB's GetTerrain (35) and the terrain's height (11), with ObjectHeightAt
// 0x7e5370 and GroundHeightAt 0x7e4680 stood in for (both sides); the owner's level is 0 mostly, the ground sometimes
// at the terrain's height (the tie) and, for RaiseToTerrain, a NaN on either side sometimes.
// Narrowings (the original crashes on each): SetFacing, MoveTo, SettleOnGround and RaiseToTerrain have an owner (the
// face's GetOwner, called unchecked), MoveTo's +0x88 too (its attribute 0x3b is read unchecked); PutInContainerSlot's container answers
// its object (FindNamedNode is called on it unchecked); Malloc succeeds (MoveTo calls a null message: ORIGINAL-BUG).
constexpr At kPlaceableAt[] = {{6, {0, Ret::Int, true, "Unplace", ""}}};
constexpr auto kPlaceableSlots = Plain<8>(kPlaceableAt);
constexpr drawfx::Iface kPlaceable{"cIPlaceable", 8, kPlaceableSlots.data(), false, kDeclared};
constexpr At kServerAt[] = {{4, {2, Ret::Int, true, "Post", "uu"}}};
constexpr auto kServerSlots = Plain<6>(kServerAt);
constexpr drawfx::Iface kServer{"cIGZMessageServer2", 6, kServerSlots.data(), false, kDeclared};
constexpr uint32_t kMessageServerCell = 0x10f519c;
constexpr uint32_t kMessageWords = 0x2c / 4;
alignas(16) uint32_t gMessageBlock[16];

// Where a pointer the bodies hand on points.
uint32_t Where(uint32_t p)
{
    Object &o = gw.object;
    if (p == drawfx::P(o.bytes + 0xd4)) return 1;
    if (p == drawfx::P(o.bytes + 0xe0)) return 2;
    if (p == drawfx::P(gw.point)) return 3;
    if (p == drawfx::P(&gw.facingIn)) return 4;
    if (p == drawfx::P(o.bytes)) return 5;
    return p ? 6 : 0;
}
// The object's state and its placed position and facing (+0xd4..+0xe0), as a call out sees them.
void NotePlaced()
{
    NoteObjectState();
    Object &o = gw.object;
    drawfx::Note("placed", {At32<uint32_t>(o, 0xd4), At32<uint32_t>(o, 0xd8), At32<uint32_t>(o, 0xdc),
                            At32<uint32_t>(o, 0xe0)});
}
template <unsigned Slot> uint32_t PlacedNoting(Fake &self, const uint32_t *)
{
    NotePlaced();
    return self.ret[Slot];
}
// The primary's footprint slots: where the position and facing pointers point.
template <unsigned Slot> uint32_t Footprint(Fake &self, const uint32_t *args)
{
    drawfx::Note("footprint at", {Where(args[0]), Where(args[1])});
    NotePlaced();
    return self.ret[Slot];
}
uint32_t KindInTurn(Fake &, const uint32_t *) { return gw.kinds[gw.kindCalls++ ? 1 : 0]; }
// The owner's slot 42 (out): its position written, the out answered.
uint32_t OwnerPosition(Fake &, const uint32_t *args)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(args[0])), gw.ownerPosition, 12);
    return args[0];
}
uint32_t NodeRelease(Fake &self, const uint32_t *)
{
    NotePlaced();
    return uint32_t(--self.refs);
}
// The server's post (message, 0): the message's words noted, the message counted through its own AddRef (slot 1).
uint32_t Post(Fake &self, const uint32_t *args)
{
    void *const message = reinterpret_cast<void *>(uintptr_t(args[0]));
    if (message) {
        drawfx::Call c;
        c.note = "posted";
        for (uint32_t i = 0; i < kMessageWords; ++i) c.words.push_back(static_cast<uint32_t *>(message)[i]);
        drawfx::gLog.push_back(std::move(c));
        using AddRefFn = uint32_t(__thiscall *)(void *);
        (*reinterpret_cast<AddRefFn *const *>(message))[1](message);
    }
    return self.ret[4];
}

void *__fastcall StandNearest(void **out, void *, void *node, uint32_t iid)
{
    drawfx::Note("nearest of kind", {drawfx::P(node), iid});
    if (gw.nearest >= 0) {
        *out = FaceThis(gw.children[gw.nearest]);
        ++gw.childAggregates[gw.nearest].refs;
    } else {
        *out = nullptr;
    }
    return out;
}
void __fastcall StandDetach(void *self, void *, nGZSceneGraph::cICompositionTreeNode *parent)
{
    drawfx::Note("detach cutout", {drawfx::P(self), drawfx::P(parent)});
    NotePlaced();
}
void __cdecl StandUnplacedMessage()
{
    drawfx::Note("unplaced message", 0);
    NotePlaced();
}
uint32_t __cdecl StandAllowsFacing(void *owner, const int32_t *facing, float size, uint32_t zero)
{
    drawfx::Note("allows facing", {drawfx::P(owner), Where(drawfx::P(facing)), facing ? uint32_t(*facing) : 0u,
                                   std::bit_cast<uint32_t>(size), zero});
    return gw.allowFacing;
}
uint32_t __cdecl StandAllowsPoint(void *owner, const float *point, float size, uint32_t a, uint32_t b, uint32_t c)
{
    drawfx::Note("allows point", {drawfx::P(owner), Where(drawfx::P(point)), std::bit_cast<uint32_t>(size), a, b, c});
    return gw.allowPoint;
}
void __fastcall StandHang(void *self, void *, nGZSceneGraph::cITransformNode *node, nTSSG::cIObject *container)
{
    drawfx::Note("hang under", {drawfx::P(self), drawfx::P(node), drawfx::P(container)});
    NotePlaced();
}
void __fastcall StandPostTransform(void *self, void *, const float *point, float z)
{
    drawfx::Note("post transform", {drawfx::P(self), Where(drawfx::P(point)), std::bit_cast<uint32_t>(z)});
    if (point) drawfx::Note("post transform point", {std::bit_cast<uint32_t>(point[0]), std::bit_cast<uint32_t>(point[1])});
    NotePlaced();
}
// SettleOnGround's height under the owner (its position and facing noted), RaiseToTerrain's ground height.
float __cdecl StandObjectHeight(void *object, const float *point, const uint32_t *context)
{
    const uint32_t *const words = reinterpret_cast<const uint32_t *>(point);
    drawfx::Note("object height", {drawfx::P(object), words[0], words[1], words[2], context ? *context : 0xdeadu});
    NotePlaced();
    return gw.heightAt;
}
double __cdecl StandGroundHeight(const nTSWorld::WorldPoint *p)
{
    const uint32_t *const words = reinterpret_cast<const uint32_t *>(p);
    drawfx::Note("ground height", {words[0], words[1], words[2]});
    NotePlaced();
    return gw.groundAt;
}
// The face's GetLocalTransform (hidden out): gw.faceLocal, the out answered.
uint32_t FaceLocalTransform(Fake &, const uint32_t *args)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(args[0])), gw.faceLocal, 28);
    return args[0];
}
float *__cdecl StandPositionAt(float *out, void *object, const float *point, const uint32_t *context)
{
    drawfx::Note("position at", {drawfx::P(object), Where(drawfx::P(point)), context ? *context : 0xdeadu});
    out[0] = point[0];
    out[1] = point[1];
    out[2] = gw.groundZ;
    return out;
}
void *__cdecl StandMessageMalloc(uint32_t bytes)
{
    drawfx::Note("malloc", bytes);
    std::memset(gMessageBlock, 0xcd, sizeof(gMessageBlock));
    return gMessageBlock;
}

constexpr uint32_t kPlaceKinds[] = {2, 0x12, 0xd, 0x11, 0x13, 0xc, 0xe, 3, 0x102};
constexpr uint32_t kFacingsIn[] = {0, 1, 2, 6, 7, 8, 9, 10, 0xffffffffu, 0x7fffffffu, 0x80000000u};

void PlaceableFill(std::mt19937 &rng, unsigned which)
{
    World &w = gw;
    Object &o = w.object;
    std::memset(gMessageBlock, 0xcd, sizeof(gMessageBlock));
    w.placeable.Embed(o.bytes + 0x70);
    // SetFacing, MoveTo, SettleOnGround and RaiseToTerrain: the face answers the owner (narrowing).
    if (which == 0 || which == 1 || which == 4 || which == 5)
        for (Fake *f : {&w.face, &w.decoy}) f->value[7] = drawfx::P(&w.owner);
    // The placed position and facing: as filled, the unplaced values, or a notch.
    if (rng() % 3 == 0) {
        At32<float>(o, 0xd4) = -1.0f;
        At32<float>(o, 0xd8) = -1.0f;
        At32<float>(o, 0xdc) = 0.0f;
        At32<int32_t>(o, 0xe0) = rng() % 2 ? 2 : int32_t(rng() % 8);
    }
    // The owner's kinds (asked twice): the footprint's boundaries, the same twice mostly.
    w.kinds[0] = kPlaceKinds[rng() % std::size(kPlaceKinds)];
    w.kinds[1] = rng() % 3 ? w.kinds[0] : kPlaceKinds[rng() % std::size(kPlaceKinds)];
    w.kindCalls = 0;
    w.owner.On(98, KindInTurn);
    w.owner.Returns(43, rng() % 4 ? kFacingsIn[rng() % std::size(kFacingsIn)] : Word(rng));
    w.owner.ReturnsFloat(44, Finite(rng));
    w.owner.On(42, OwnerPosition);
    w.owner.Returns(92, Word(rng));
    w.owner.Returns(138, ByteWord(rng, AnyBool(rng)));
    for (float &f : w.ownerPosition) f = Finite(rng);
    // Attribute 0x2a's low byte (its sign), 0x3b about 0x9c, 0x62 about bit 6.
    static const uint32_t kFlagLows[] = {0, 0x7f, 0x80, 0xff, 0x100, 0xffffff7fu};
    w.owner.value[7] = rng() % 4 ? kFlagLows[rng() % 6] : Word(rng);
    // RaiseToTerrain reads bit 14 of the same attribute.
    static const uint32_t kTerrainFlags[] = {0, 0x4000, 0x4080, 0xbfffu, 0xffffffffu, 0x14000u, 0x10000u};
    if (which == 5) w.owner.value[7] = rng() % 5 ? kTerrainFlags[rng() % std::size(kTerrainFlags)] : Word(rng);
    static const uint32_t kMoveTypes[] = {0x9c, 0x9c, 0x9b, 0x9d, 0xffff009cu, 0x1009cu, 0};
    w.moveType = rng() % 5 ? kMoveTypes[rng() % 7] : Word(rng);
    static const uint32_t kSceneFlags[] = {0, 0x40, 0x3f, 0xffbfu, 0x10040u, 0xffffffffu};
    w.sceneFlags = rng() % 5 ? kSceneFlags[rng() % 6] : Word(rng);
    // The calls out that note the placed state.
    for (Fake *f : {&w.face, &w.decoy}) {
        f->On(114, PlacedNoting<114>);
        f->On(115, PlacedNoting<115>);
        f->On(110, PlacedNoting<110>);
    }
    w.primary.On(1, PlacedNoting<1>); // ApplyTranslationAttributes
    w.primary.On(2, PlacedNoting<2>); // ApplyRotationAttribute
    w.primary.On(9, Footprint<9>);
    w.primary.On(10, Footprint<10>);
    for (Fake *n : {&w.named, &w.levelNode, &w.otherNode}) n->On(2, NodeRelease);
    // The stand-ins' answers.
    w.nearest = rng() % 3 == 0 ? -1 : int(rng() % kChildren);
    w.allowFacing = ByteWord(rng, AnyBool(rng) * (rng() % 3 != 0));
    w.allowPoint = ByteWord(rng, AnyBool(rng) * (rng() % 3 != 0));
    w.groundZ = Finite(rng);
    // SettleOnGround / RaiseToTerrain: the owner on level 0 mostly (RaiseToTerrain goes on only there), the face's
    // local transform, the heights (the ground at the terrain's height sometimes: the tie stays; a NaN on either side
    // for RaiseToTerrain, which compares unordered as a move).
    static const uint32_t kOwnerLevels[] = {0, 0, 1, 0xffffffffu};
    if (which == 4 || which == 5)
        w.ownerPosition[2] = std::bit_cast<float>(rng() % 5 ? kOwnerLevels[rng() % 4] : Word(rng));
    for (uint32_t &v : w.faceLocal) v = std::bit_cast<uint32_t>(Finite(rng));
    for (Fake *f : {&w.face, &w.decoy}) f->On(53, FaceLocalTransform);
    w.heightAt = Finite(rng);
    w.db.Returns(35, drawfx::P(&w.terrain));
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float terrain = which == 5 && rng() % 10 == 0 ? nan : Finite(rng);
    w.terrain.ReturnsFloat(11, terrain);
    const uint32_t tie = rng() % 4;
    w.groundAt = tie == 0 ? double(terrain) : which == 5 && rng() % 10 == 0 ? double(nan) : double(Finite(rng));
    // The arguments: MoveTo's point (its level 0, 1, 5, -1 or any), SetFacing's facing.
    static const uint32_t kPointLevels[] = {0, 1, 5, 0xffffffffu};
    w.point[0] = std::bit_cast<uint32_t>(Finite(rng));
    w.point[1] = std::bit_cast<uint32_t>(Finite(rng));
    w.point[2] = rng() % 4 ? kPointLevels[rng() % 4] : Word(rng);
    w.facingIn = int32_t(rng() % 4 ? kFacingsIn[rng() % std::size(kFacingsIn)] : Word(rng));
    // PutInContainerSlot's container: its count and kind, its id and name; it answers its object (narrowing); the
    // object's word 108.
    static const int32_t kContainerCounts[] = {0, 1, 3, -1, int32_t(0x80000000)};
    w.container.Returns(66, uint32_t(kContainerCounts[rng() % 5]));
    w.container.Returns(98, rng() % 2 ? 2u : kPlaceKinds[rng() % std::size(kPlaceKinds)]);
    w.container.Returns(47, (Word(rng) & 0xffff0000u) | (rng() % 2 ? 0x7fffu : rng() % 2 ? 0x8000u : 0xffffu));
    w.container.Returns(92, Word(rng));
    w.container.value[3] = 1;
    // Slot 78 writes its out: PutInContainerSlot reads the out, not the answer (an answer elsewhere leaves the out
    // unset, which the original does not determine).
    w.slotOwnVector = false;
    static const uint32_t kWords108[] = {0, 1, 0xffff, 0x10000};
    for (unsigned i = 0; i < kChildren; ++i) {
        w.childFaces[i].Returns(108, (Word(rng) & 0xffff0000u) | kWords108[rng() % 4]);
        w.childFaces[i].Returns(132, ByteWord(rng, AnyBool(rng) * (rng() % 2)));
    }
}

using SetFacingFn = void(__fastcall *)(void *, void *, const int32_t *, uint32_t);
using MoveToFn = void(__fastcall *)(void *, void *, const float *, float, uint32_t);
using PutFn = void(__fastcall *)(void *, void *, void *, int32_t, uint32_t);

using B0 = uint8_t(__fastcall *)(void *, void *);

constexpr unsigned kPlaceCases = 6;
void RunPlaceable(unsigned which, bool original, std::mt19937 &rng)
{
    World &w = gw;
    Fill(rng, which == 1);
    PlaceableFill(rng, which);
    Object &o = w.object;
    void *const placeable = o.bytes + 0x70;
    const uint32_t unused = Word(rng);
    switch (which) {
    case 0:
        Body<SetFacingFn>(original, 0x25fa20, &B::SetFacing)(placeable, nullptr, &w.facingIn, unused);
        drawfx::Note("facing", uint32_t(w.facingIn));
        break;
    case 1: {
        const float height = Finite(rng);
        Body<MoveToFn>(original, 0x261070, &B::MoveTo)(placeable, nullptr, reinterpret_cast<const float *>(w.point), height,
                                                        unused);
        break;
    }
    case 2: {
        const int32_t count = int32_t(w.container.ret[66]);
        const int32_t slots[] = {-1, 0, count - 1, count, count + 1, int32_t(0x80000000)};
        const int32_t slot = rng() % 4 ? slots[rng() % 6] : int32_t(Word(rng));
        Body<PutFn>(original, 0x25fc20, &B::PutInContainerSlot)(placeable, nullptr, &w.container, slot, unused);
        break;
    }
    case 3: Body<V0>(original, 0x260bc0, &B::Unplace)(placeable, nullptr); break;
    case 4: Body<V0>(original, 0x263d10, &B::SettleOnGround)(FaceThis(o), nullptr); break;
    case 5: drawfx::Note("result", uint32_t(Body<B0>(original, 0x263e20, &B::RaiseToTerrain)(FaceThis(o), nullptr))); break;
    }
    drawfx::Note("parent", {w.parent ? w.parent->id : 0u, uint32_t(w.named.refs), uint32_t(w.levelNode.refs),
                            uint32_t(w.otherNode.refs), uint32_t(w.owner.refs), uint32_t(w.container.refs)});
    drawfx::Note("held refs", {uint32_t(w.childAggregates[0].refs), uint32_t(w.childAggregates[1].refs),
                               uint32_t(w.childAggregates[2].refs)});
    drawfx::Call c;
    c.note = "message block";
    for (uint32_t i = 0; i < kMessageWords; ++i) c.words.push_back(gMessageBlock[i]);
    drawfx::gLog.push_back(std::move(c));
    NoteObject("object", o);
}

void BuildPlaceable(uint32_t seed, drawfx::Cells &cells)
{
    Build(seed, cells);
    gw.placeable.Reset<kPlaceable>(160);
    gw.server.Reset<kServer>(161);
    gw.server.On(4, Post);
    cells.Set(kMessageServerCell, drawfx::P(&gw.server));
    gw.terrain.Reset<kTerrain>(162);
}

// ---- aggregate slots 5, 18, 19 (lane 261125s): SetOwnerFlags, LoadFromFileRef, SaveToFileRef (`this` = +0x13c) ----
// The same world, its fakes' tables widened by the slots these bodies call: the face's GetTag (26, which GetNodeTag
// 0xae7900, ours, calls), the primary's ReadFromStream / WriteToStream (3 / 4), the owner's GetObjectInfo (61) and
// IsKind8Or9 (99), the shadow's RestoreMaterials / ApplyMaterialsAgain (16 / 17); the object info (its GetDataId, 28,
// the GUID); the persist system (cell 0x10faf6c, cITSPersistSystem: 69 OpenRecordFromFileRef, 70 CreateRecord, 71
// CommitRecordToFileRef) and the record it hands out (cITSPersistDBRecord: 2 Release, 3 GetOStream, 4 GetIStream), the
// file ref and the streams (fakes only handed on). The owner's kind slots note mFlags (+0x110) when called; WriteToStream
// drops the shadow from the seed (SaveToFileRef reads +0x8c again after it). Each case notes the result, the record's
// count and the object's words.
// Narrowings (the original crashes on each): SetOwnerFlags' owner has an object info (used unchecked); LoadFromFileRef
// and SaveToFileRef have an owner (GetOwner's answer used unchecked); CreateRecord writes a record (its answer is
// unchecked, the record called); Open answers true only with a record written (the record is read when it does). The
// record's instance (Open's and Commit's third word) is compared in its low 16 bits: the original stores the object id
// as a short and pushes the word it sits in (LoadFromFileRef: the upper half is the stack's), the type is a uint16.
template <size_t N, size_t K> constexpr std::array<Slot, N> With(std::array<Slot, N> t, const At (&at)[K])
{
    for (const At &a : at) t[a.slot] = a.s;
    return t;
}
constexpr At kFileFaceAt[] = {{26, {0, Ret::Int, true, "GetTag", ""}}};
constexpr auto kFileFaceSlots = With(kFaceSlots, kFileFaceAt);
constexpr drawfx::Iface kFileFace{"cIObject", 135, kFileFaceSlots.data(), false, kDeclared};
constexpr At kFilePrimaryAt[] = {{3, {1, Ret::Int, true, "ReadFromStream", "a"}}, {4, {1, Ret::Int, true, "WriteToStream", "a"}}};
constexpr auto kFilePrimarySlots = With(kPrimarySlots, kFilePrimaryAt);
constexpr drawfx::Iface kFilePrimary{"cObjectPrimary", 13, kFilePrimarySlots.data(), false, kDeclared};
constexpr At kFileOwnerAt[] = {{61, {0, Ret::Int, true, "GetObjectInfo", ""}}, {99, {0, Ret::Int, true, "IsKind8Or9", ""}}};
constexpr auto kFileOwnerSlots = With(kOwnerSlots, kFileOwnerAt);
constexpr drawfx::Iface kFileOwner{"cTSObject", 190, kFileOwnerSlots.data(), false, kDeclared};
constexpr At kFileShadowAt[] = {{16, {0, Ret::Int, true, "RestoreMaterials", ""}},
                                {17, {0, Ret::Int, true, "ApplyMaterialsAgain", ""}}};
constexpr auto kFileShadowSlots = With(kShadowSlots, kFileShadowAt);
constexpr drawfx::Iface kFileShadow{"cIShadow", 22, kFileShadowSlots.data(), false, kDeclared};
constexpr At kInfoAt[] = {{28, {0, Ret::Int, true, "GetDataId", ""}}};
constexpr auto kInfoSlots = Plain<29>(kInfoAt);
constexpr drawfx::Iface kInfo{"TokenObjectInfo", 29, kInfoSlots.data(), false, kDeclared};
// 69 and 71 are the test's own thunks (PersistOpen, PersistCommit: the instance masked); their rows give the arity.
constexpr At kPersistAt[] = {{69, {6, Ret::Int, true, "OpenRecordFromFileRef", "auuuau"}},
                             {70, {2, Ret::Int, true, "CreateRecord", "ua"}},
                             {71, {5, Ret::Int, true, "CommitRecordToFileRef", "aauuu"}}};
constexpr auto kPersistSlots = Plain<72>(kPersistAt);
constexpr drawfx::Iface kPersist{"cITSPersistSystem", 72, kPersistSlots.data(), false, kDeclared};
constexpr At kRecordAt[] = {{2, kRelease}, {3, {0, Ret::Int, true, "GetOStream", ""}}, {4, {0, Ret::Int, true, "GetIStream", ""}}};
constexpr auto kRecordSlots = Plain<5>(kRecordAt);
constexpr drawfx::Iface kRecord{"cITSPersistDBRecord", 5, kRecordSlots.data(), false, kDeclared};
constexpr At kNoSlotsAt[] = {{2, kRelease}};
constexpr auto kOpaqueSlots = Plain<3>(kNoSlotsAt);
constexpr drawfx::Iface kOpaque{"Opaque", 3, kOpaqueSlots.data(), false, kDeclared};
constexpr uint32_t kPersistCell = 0x10faf6c;

struct FileWorld {
    Fake info, persist, record, fileRef, istream, ostream;
    bool recordWritten; // Open writes the record
    bool dropShadow;    // WriteToStream clears +0x8c
};
FileWorld gf;

uint32_t NoteFlags(Fake &self, unsigned slot)
{
    drawfx::Note("flags at", {slot, At32<uint32_t>(gw.object, 0x110)});
    return self.ret[slot];
}
uint32_t KindNotingFlags(Fake &self, const uint32_t *) { return NoteFlags(self, 98); }
uint32_t Kind8Or9NotingFlags(Fake &self, const uint32_t *) { return NoteFlags(self, 99); }
uint32_t InfoNotingFlags(Fake &self, const uint32_t *) { return NoteFlags(self, 61); }
uint32_t WriteStream(Fake &self, const uint32_t *)
{
    NoteObjectState();
    if (gf.dropShadow) At32<void *>(gw.object, 0x8c) = nullptr;
    return self.ret[4];
}
uint32_t CreateRecord(Fake &self, const uint32_t *args)
{
    *reinterpret_cast<void **>(uintptr_t(args[1])) = &gf.record;
    return self.ret[70];
}
// The persist system's 69 and 71 (thiscall, the callee pops): noted with the instance's low half.
uint32_t __fastcall PersistOpen(Fake *self, void *, uint32_t ref, uint32_t type, uint32_t instance, uint32_t iid, uint32_t out,
                                uint32_t status)
{
    drawfx::Note("persist open", {drawfx::Ptr(ref), type, instance & 0xffffu, iid, drawfx::Ptr(out), status});
    if (gf.recordWritten) *reinterpret_cast<void **>(uintptr_t(out)) = &gf.record;
    return self->ret[69];
}
uint32_t __fastcall PersistCommit(Fake *self, void *, uint32_t ref, uint32_t record, uint32_t type, uint32_t instance,
                                  uint32_t name)
{
    drawfx::Note("persist commit", {drawfx::Ptr(ref), drawfx::Ptr(record), type, instance & 0xffffu, name});
    NoteObjectState();
    return self->ret[71];
}

void BuildFile(uint32_t seed, drawfx::Cells &cells)
{
    Build(seed, cells);
    gw.face.Reset<kFileFace>(101);
    gw.decoy.Reset<kFileFace>(102);
    gw.primary.Reset<kFilePrimary>(100);
    gw.owner.Reset<kFileOwner>(103);
    gw.oldShadow.Reset<kFileShadow>(105);
    gf.info.Reset<kInfo>(170);
    gf.persist.Reset<kPersist>(171);
    gf.persist.table[69] = reinterpret_cast<void *>(&PersistOpen);
    gf.persist.table[71] = reinterpret_cast<void *>(&PersistCommit);
    gf.record.Reset<kRecord>(172);
    gf.fileRef.Reset<kOpaque>(173);
    gf.istream.Reset<kOpaque>(174);
    gf.ostream.Reset<kOpaque>(175);
    cells.Set(kPersistCell, drawfx::P(&gf.persist));
}

constexpr uint32_t kGuids[] = {0xf37e5ae0u, 0x0cbbe10eu, 0xf37e5ae1u, 0x0cbbe10fu, 0x0cbbe10eu ^ 0x80000000u, 0, 0xffffffffu};

constexpr unsigned kFileCases = 3;
void RunFile(unsigned which, bool original, std::mt19937 &rng)
{
    World &w = gw;
    Fill(rng, false);
    Object &o = w.object;
    void *const aggregate = o.bytes + kAggregateFace;
    // The owner the face answers (slot 5 without one sometimes), its kind and info.
    const uint32_t faceOwner = which != 0 || rng() % 4 ? drawfx::P(&w.owner) : 0u;
    for (Fake *f : {&w.face, &w.decoy}) {
        f->value[7] = faceOwner;
        f->Returns(26, Word(rng));
    }
    w.owner.Returns(61, drawfx::P(&gf.info));
    w.owner.On(61, InfoNotingFlags);
    w.owner.Returns(99, ByteWord(rng, AnyBool(rng) * (rng() % 2)));
    w.owner.On(99, Kind8Or9NotingFlags);
    w.owner.On(98, KindNotingFlags);
    static const uint32_t kIds[] = {0, 1, 0x7fff, 0x8000, 0xffff};
    w.owner.Returns(47, (Word(rng) & 0xffff0000u) | (rng() % 3 ? kIds[rng() % 5] : Word(rng) & 0xffffu));
    gf.info.Returns(28, rng() % 4 ? kGuids[rng() % std::size(kGuids)] : Word(rng));
    // The flags: as filled, or with the bits the body sets already set or clear.
    static const uint32_t kFlagsIn[] = {0, 0xe, 0xfffffff1u, 0xffffffffu};
    if (rng() % 2) At32<uint32_t>(o, 0x110) = kFlagsIn[rng() % 4];
    // The persist system and the record.
    gf.recordWritten = rng() % 3 != 0;
    w.owner.Returns(98, rng() % 2 ? 2u : kKinds[rng() % (sizeof(kKinds) / 4)]);
    gf.persist.Returns(69, ByteWord(rng, gf.recordWritten ? AnyBool(rng) * (rng() % 3 != 0) : 0u));
    gf.persist.Returns(70, Word(rng));
    gf.persist.On(70, CreateRecord);
    gf.persist.Returns(71, Word(rng));
    gf.record.Returns(3, drawfx::P(&gf.ostream));
    gf.record.Returns(4, drawfx::P(&gf.istream));
    gf.record.refs = 1;
    gf.dropShadow = rng() % 3 == 0;
    w.primary.On(4, WriteStream);
    w.primary.On(3, PlainNoting<3>);
    for (unsigned s : {16u, 17u}) w.oldShadow.On(s, s == 16 ? PlainNoting<16> : PlainNoting<17>);
    switch (which) {
    case 0: Body<V0>(original, 0x25f530, &B::SetOwnerFlags)(aggregate, nullptr); break;
    case 1:
        drawfx::Note("result", Body<B1>(original, 0x25f600, &B::LoadFromFileRef)(aggregate, nullptr, drawfx::P(&gf.fileRef)));
        break;
    case 2:
        drawfx::Note("result", Body<B1>(original, 0x260f50, &B::SaveToFileRef)(aggregate, nullptr, drawfx::P(&gf.fileRef)));
        break;
    }
    drawfx::Note("record refs", uint32_t(gf.record.refs));
    NoteObject("object", o);
}

// ---- ModelName, aggregate slots 11 and 6 (lane 261126a): LoadOrQueueModel, Detach (`this` = +0x13c) ----
// The same world, the face's table widened by LoadModel (78), the owner's by GetObjectInfo (61), GetTreeOwner (89) and
// ForwardsPrimitives (104), the shadow's by Shutdown (4), the effects extension's by its slots 7 (two words) and 8 (one).
// The owner answers the tracker (cIEdithMTObject 0x5a6216f6: 2 Release, 6 GetHost), whose host (11 GetMainObject) hands
// the main object, a cTSObject fake whose GetAttribute answers attribute 0 only, with an object info (34 the entry, 76
// the group) and a tree owner (11 the group). The scene graph system (cell 0x10cc458, or the framework's GetSystemService
// at cell 0x10c9378: handed, not handed, or no framework) answers HasModel (22), the object module (32: 4 AddPending)
// and the lighting manager (49: 12 ResetObjectLighting) or none. The string table text comes through tsfake's resource
// manager (cell 0x10f51a8), each ask noted, the texts at most 15 characters (a longer one leaves the small buffer, and
// the image's cRZString frees through the image's heap). The object's +0x90 is null or a buffer laid out as the effects
// extension (released through its base), +0xbc..+0xc4 two words equal or not, +0xc8..+0xd0 a vector of 0 to 4
// cRZString-sized elements, each a fake (33 DeletingDestruct). UndoAllSkins 0xaea5c0 (ours) is stood in on both sides,
// noting its argument. ModelName's `out` is a short cRZString, empty or holding a text before the call.
// Narrowings (the original crashes on each): an owner that forwards its primitives answers the tracker (the query's
// answer is unchecked); the system is present whenever LoadOrQueueModel asks it for HasModel or the module (it calls
// them unchecked); the main object has an object info and a tree owner (ModelName calls them unchecked); the object is
// never null (`this` 0x13c: the face is read through the vbptr unchecked).
constexpr At kModelFaceAt[] = {{78, {2, Ret::Int, true, "LoadModel", "ab"}}};
constexpr auto kModelFaceSlots = With(kFaceSlots, kModelFaceAt);
constexpr drawfx::Iface kModelFace{"cIObject", 135, kModelFaceSlots.data(), false, kDeclared};
constexpr At kModelOwnerAt[] = {{0, {2, Ret::Int, true, "QueryInterface", "ua"}}, // the out is a local
                                {61, {0, Ret::Int, true, "GetObjectInfo", ""}},
                                {89, {0, Ret::Int, true, "GetTreeOwner", ""}},
                                {104, {0, Ret::Int, true, "ForwardsPrimitives", ""}}};
constexpr auto kModelOwnerSlots = With(kOwnerSlots, kModelOwnerAt);
constexpr drawfx::Iface kModelOwner{"cTSObject", 190, kModelOwnerSlots.data(), false, kDeclared};
constexpr At kModelShadowAt[] = {{4, {0, Ret::Int, true, "Shutdown", ""}}};
constexpr auto kModelShadowSlots = With(kShadowSlots, kModelShadowAt);
constexpr drawfx::Iface kModelShadow{"cIShadow", 22, kModelShadowSlots.data(), false, kDeclared};
constexpr At kModelEffectsAt[] = {{7, {2, Ret::Int, true, "Slot7", "uu"}}, {8, {1, Ret::Int, true, "Slot8", "u"}}};
constexpr auto kModelEffectsSlots = With(kEffectsSlots, kModelEffectsAt);
constexpr drawfx::Iface kModelEffects{"cITSEffectsExtension", 12, kModelEffectsSlots.data(), false, kDeclared};
constexpr At kTrackerAt[] = {{2, kRelease}, {6, {0, Ret::Int, true, "GetHost", ""}}};
constexpr auto kTrackerSlots = Plain<7>(kTrackerAt);
constexpr drawfx::Iface kTracker{"cIEdithMTObject", 7, kTrackerSlots.data(), false, kDeclared};
constexpr At kHostAt[] = {{11, {0, Ret::Int, true, "GetMainObject", ""}}};
constexpr auto kHostSlots = Plain<12>(kHostAt);
constexpr drawfx::Iface kHost{"TrackerHost", 12, kHostSlots.data(), false, kDeclared};
constexpr At kModelInfoAt[] = {{34, {0, Ret::Int, true, "Slot34", ""}}, {76, {0, Ret::Int, true, "Slot76", ""}}};
constexpr auto kModelInfoSlots = Plain<77>(kModelInfoAt);
constexpr drawfx::Iface kModelInfo{"TokenObjectInfo", 77, kModelInfoSlots.data(), false, kDeclared};
constexpr At kTreeOwnerAt[] = {{11, {0, Ret::Int, true, "Slot11", ""}}};
constexpr auto kTreeOwnerSlots = Plain<12>(kTreeOwnerAt);
constexpr drawfx::Iface kTreeOwner{"TreeOwner", 12, kTreeOwnerSlots.data(), false, kDeclared};
constexpr At kSystemAt[] = {{2, kRelease},
                            {22, {2, Ret::Int, true, "HasModel", "sW1"}},
                            {32, {0, Ret::Int, true, "ObjectModule", ""}},
                            {49, {0, Ret::Int, true, "GetLightingManager", ""}}};
constexpr auto kSystemSlots = Plain<50>(kSystemAt);
constexpr drawfx::Iface kSystem{"cTSSGSystem", 50, kSystemSlots.data(), false, kDeclared};
constexpr At kModuleAt[] = {{4, {1, Ret::Int, true, "AddPending", "a"}}};
constexpr auto kModuleSlots = Plain<5>(kModuleAt);
constexpr drawfx::Iface kModule{"cIObjectModule", 5, kModuleSlots.data(), false, kDeclared};
constexpr At kLightingAt[] = {{12, {1, Ret::Int, true, "ResetObjectLighting", "a"}}};
constexpr auto kLightingSlots = Plain<13>(kLightingAt);
constexpr drawfx::Iface kLighting{"cILightingManager", 13, kLightingSlots.data(), false, kDeclared};
constexpr At kFrameworkAt[] = {{5, {3, Ret::Int, true, "GetSystemService", "uua"}}};
constexpr auto kFrameworkSlots = Plain<6>(kFrameworkAt);
constexpr drawfx::Iface kFramework{"cIGZFrameWork", 6, kFrameworkSlots.data(), false, kDeclared};
constexpr At kElementAt[] = {{33, {1, Ret::Int, true, "DeletingDestruct", "u"}}};
constexpr auto kElementSlots = Plain<34>(kElementAt);
constexpr drawfx::Iface kElement{"cRZString", 34, kElementSlots.data(), false, kDeclared};
constexpr uint32_t kStateCell = 0x10cc458, kFrameworkCell = 0x10c9378;
constexpr uint32_t kTrackerIid = 0x5a6216f6;
constexpr unsigned kElements = 4;

struct ModelWorld {
    Fake tracker, host, main, info, treeOwner, system, module, lighting, framework, heldBase;
    Fake elements[kElements];
    alignas(8) uint8_t elementBytes[kElements][0x20];
    EffectsBuffer held;                         // the object at +0x90
    alignas(8) uint8_t out[sizeof(cRZString)]; // ModelName's out
    bool found, hands, dropShadow;
    const char *text;
};
ModelWorld gm;

// The main object's GetAttribute: attribute 0 (the model name entry) from value[0].
uint32_t MainAttribute(Fake &self, const uint32_t *args)
{
    if (args[0] != 0) drawfx::gErrors.emplace_back("the main object's GetAttribute asked for an index ModelName does not read");
    return self.value[0];
}
// The framework's GetSystemService: the system handed (counted) when gm.hands says so.
uint32_t ModelService(Fake &self, const uint32_t *args)
{
    if (args[0] != 0x9a353ce8u || args[1] != 0xfa353cdbu) {
        drawfx::gErrors.emplace_back("GetSystemService asked for another service");
        return 0;
    }
    if (!gm.hands) return self.ret[5];
    ++gm.system.refs;
    *reinterpret_cast<void **>(uintptr_t(args[2])) = &gm.system;
    return 1;
}
// The shadow's Shutdown: the state noted, the shadow dropped from +0x8c when gm.dropShadow says so.
uint32_t ShadowShutdown(Fake &self, const uint32_t *)
{
    NoteObjectState();
    if (gm.dropShadow) At32<void *>(gw.object, 0x8c) = nullptr;
    return self.ret[4];
}
bool ModelAnswer(const tsfake::Ask &ask, std::string &text)
{
    drawfx::Note("text ask", {ask.type, ask.group, ask.instance, ask.keyWord3, uint32_t(ask.loadFlags)});
    if (gm.found) text = gm.text;
    return gm.found;
}
void __cdecl StandUndo(nGZSceneGraph::cIObjectGraphNode *node) { drawfx::Note("undo skins", drawfx::P(node)); }

void BuildModel(uint32_t seed, drawfx::Cells &cells)
{
    Build(seed, cells);
    gw.face.Reset<kModelFace>(101);
    gw.decoy.Reset<kModelFace>(102);
    gw.owner.Reset<kModelOwner>(103);
    gw.oldShadow.Reset<kModelShadow>(105);
    gw.effects.Reset<kModelEffects>(108);
    gm.tracker.Reset<kTracker>(180);
    gm.host.Reset<kHost>(181);
    gm.main.Reset<kModelOwner>(182);
    gm.info.Reset<kModelInfo>(183);
    gm.treeOwner.Reset<kTreeOwner>(184);
    gm.system.Reset<kSystem>(185);
    gm.module.Reset<kModule>(186);
    gm.lighting.Reset<kLighting>(187);
    gm.framework.Reset<kFramework>(188);
    gm.heldBase.Reset<kExtension>(189);
    for (unsigned i = 0; i < kElements; ++i) gm.elements[i].Reset<kElement>(190 + i);
    // Set here so the cells come back after the case; each case writes its own values.
    cells.Set(kStateCell, 0u);
    cells.Set(kFrameworkCell, 0u);
}

constexpr uint32_t kModelKinds[] = {7, 8, 9, 10, 11, 12, 13, 2, 0, 0x10a, 0xffffffffu};
constexpr uint32_t kEntryWords[] = {0, 1, 2, 0x84, 0xffff, 0x10000, 0xffff0000u, 0x8000, 0x7fff};
const char *const kTexts[] = {"model", "  spaced  ", "", "\tTab\n", "abcdefghijklmno", " x", "a b"};

void FillModel(std::mt19937 &rng, unsigned which)
{
    World &w = gw;
    Object &o = w.object;
    // The system: 0 in its cell, 1 handed by the framework, 2 no framework, 3 the framework hands nothing.
    const uint32_t mode = which == 2 ? rng() % 4 : which == 1 ? rng() % 2 : 0;
    *GameAddress<uint32_t>(kStateCell) = mode == 0 ? drawfx::P(&gm.system) : 0u;
    *GameAddress<uint32_t>(kFrameworkCell) = mode == 2 ? 0u : drawfx::P(&gm.framework);
    gm.hands = mode != 3;
    gm.framework.Returns(5, ByteWord(rng, 0));
    gm.framework.On(5, ModelService);
    gm.system.Returns(22, ByteWord(rng, AnyBool(rng)));
    gm.system.Returns(32, drawfx::P(&gm.module));
    gm.system.Returns(49, rng() % 3 ? drawfx::P(&gm.lighting) : 0u);
    // The main object and its name.
    gm.main.value[0] = rng() % 4 ? kEntryWords[rng() % std::size(kEntryWords)] : Word(rng);
    gm.main.On(13, MainAttribute);
    gm.main.Returns(61, drawfx::P(&gm.info));
    gm.main.Returns(89, drawfx::P(&gm.treeOwner));
    gm.info.Returns(34, rng() % 4 ? kEntryWords[rng() % std::size(kEntryWords)] : Word(rng));
    gm.info.Returns(76, rng() % 2 ? uint32_t(rng() % 3) : Word(rng));
    gm.treeOwner.Returns(11, rng() % 2 ? uint32_t(rng() % 3) : Word(rng));
    gm.found = rng() % 4 != 0;
    gm.text = kTexts[rng() % std::size(kTexts)];
    // The owner, its tracker and the tracker's host (or the tracker itself).
    const uint32_t faceOwner = rng() % 5 ? drawfx::P(&w.owner) : 0u;
    for (Fake *f : {&w.face, &w.decoy}) {
        f->value[7] = faceOwner;
        f->On(34, FaceParent);
    }
    w.owner.Returns(104, ByteWord(rng, AnyBool(rng)));
    w.owner.Returns(98, kModelKinds[rng() % std::size(kModelKinds)]);
    w.owner.AddFace(kTrackerIid, gm.tracker);
    gm.tracker.Returns(6, rng() % 4 ? drawfx::P(&gm.host) : drawfx::P(&gm.tracker));
    gm.host.Returns(11, drawfx::P(&gm.main));
    // Detach's: the parent, the shadow, the vectors and +0x90.
    w.parent = rng() % 2 ? &w.named : nullptr;
    w.named.On(46, RemoveChild);
    w.oldShadow.On(4, ShadowShutdown);
    gm.dropShadow = rng() % 3 == 0;
    const uint32_t entry = Word(rng);
    At32<uint32_t>(o, 0xbc) = entry;
    At32<uint32_t>(o, 0xc0) = rng() % 2 ? entry : Word(rng);
    const unsigned count = rng() % (kElements + 1);
    for (unsigned i = 0; i < kElements; ++i) {
        std::memset(gm.elementBytes[i], 0, 0x20);
        gm.elements[i].Embed(gm.elementBytes[i]);
    }
    At32<void *>(o, 0xc8) = gm.elementBytes[0];
    At32<void *>(o, 0xcc) = gm.elementBytes[0] + 0x20 * count;
    EffectsBuffer &h = gm.held;
    h.face = nullptr;
    h.vbtable[0] = -4;
    h.vbtable[1] = 4;
    h.vbptr = h.vbtable;
    gm.heldBase.Embed(&h.base);
    gm.heldBase.On(2, ReleaseNoting);
    At32<void *>(o, 0x90) = rng() % 3 ? static_cast<void *>(&h.face) : nullptr;
}

constexpr unsigned kModelCases = 3;
using M2 = uint8_t(__cdecl *)(void *, void *);
void RunModel(unsigned which, bool original, std::mt19937 &rng)
{
    World &w = gw;
    Fill(rng, false);
    FillModel(rng, which);
    Object &o = w.object;
    void *const aggregate = o.bytes + kAggregateFace;
    switch (which) {
    case 0: {
        auto *out = reinterpret_cast<cRZString *>(gm.out);
        out->mVTable = cRZString::VTable();
        std::construct_at(&out->mString);
        out->mRefCount = 0;
        if (rng() % 2) out->mString.assign(kTexts[rng() % std::size(kTexts)]);
        drawfx::Note("result", Body<M2>(original, 0x25a3d0, &nTSSG::ModelName)(out, &gm.main));
        sgfx::NoteText("out", out->mString.c_str());
        drawfx::Note("out", {drawfx::Ptr(uint32_t(uintptr_t(out->mVTable))), uint32_t(out->mString.size()), out->mRefCount});
        std::destroy_at(&out->mString);
        break;
    }
    case 1: Body<V0>(original, 0x25ffa0, &B::LoadOrQueueModel)(aggregate, nullptr); break;
    case 2: Body<V0>(original, 0x261480, &B::Detach)(aggregate, nullptr); break;
    }
    drawfx::Note("refs", {uint32_t(gm.tracker.refs), uint32_t(gm.system.refs), uint32_t(gm.heldBase.refs),
                          uint32_t(w.extension.refs), uint32_t(w.owner.refs), uint32_t(w.oldShadow.refs)});
    drawfx::Note("system cell", drawfx::Norm(*GameAddress<uint32_t>(kStateCell)));
    NoteObject("object", o);
}

} // namespace

// Verifies: HeldObjectCount 0x25c900, HeldObjectAt 0x25c850, LoadOnce 0x25f700, CreateShadow 0x25b360, ShadowMode
// 0x25cb50, PassObjectIdToHeld 0x25d6a0, HasShadowSubset 0x3accf0, the cIObject slots ResetRootTransform 0x264860, Update
// 0x261af0, FindNamedNode 0x267070, ForEachSkinExtension 0x261b80, UpdateRoom 0x26a0e0, Show 0x25f290, Hide 0x25f3e0,
// and the aggregate slots SetEdithObject 0x265730, QueryEdithObject 0x25cb30, PlaceAndApply 0x260f20, EnsureLoaded
// 0x2601b0, Activate 0x25fef0; lane 261125o: SyncPlacement 0x25bed0, UpdateTransform 0x26a350, UpdateShadowMode
// 0x26a550, PlacedShadowMode 0x25cab0.
DIFF_TEST(SG_ObjectPlacement, 0x26a0e0)
{
    gCtx = &ctx;
    shape::StandIn find{0xae7490, &nGZSceneGraph::FindNodeByName, &StandFind};
    shape::StandIn nextSkin{0xaea060, &nGZSceneGraph::NextSkinExtension, &StandNextSkin};
    shape::StandIn subset{0x3acd30, &nTSSG::FindSubsetMaterial, &StandSubset};
    shape::StandIn ground{0x7ddd90, &worldheights::WithLevelOfGround, &StandGround};
    shape::StandIn framework{0x1ae18d, &GZCOM, &StandFramework};
    shape::StandIn shownBones{0x26a700u, &nTSSG::cObjectBonesBodies::UpdateShownBones, &StandShownBones};
    shape::StandIn rootBone{0x3ace40, &nTSSG::FindRootBone, &StandRootBone};
    shape::StandIn objectById{0x3abe70, &DesignMode::ObjectById, &StandObjectById};
    shape::StandIn scene{0x211ce1u, &nTSSG::GetCachedSceneManager, &StandScene}; // ours since lane 261126e: both sides
    shape::StandIn cutout{0x258250u, &nTSSG::cObjectPlacementBodies::AttachCutout, &StandCutout}; // ours since lane 261126m
    unsigned reached[kCases] = {};
    sgfx::CheckSides(ctx, "cObject placement", kCases * 200, [&](uint32_t seed, drawfx::Cells &cells) { Build(seed, cells); },
                     [&](bool original, std::mt19937 &rng) {
                         const unsigned which = unsigned(rng() % kCases);
                         if (!original) ++reached[which];
                         RunCase(which, original, rng);
                         ++ctx.cases;
                     });
    for (unsigned i = 0; i < kCases; ++i)
        if (!reached[i]) ctx.Fail("a case was never run");
}

// Verifies (lane 261125q): the cIPlaceable slots SetFacing 0x25fa20, MoveTo 0x261070, PutInContainerSlot 0x25fc20,
// Unplace 0x260bc0; (lane 261126ab) the cIObject slots SettleOnGround 0x263d10 and RaiseToTerrain 0x263e20.
DIFF_TEST(SG_ObjectPlaceable, 0x260bc0)
{
    gCtx = &ctx;
    shape::StandIn objectHeight{0x7e5370u, &worldheights::ObjectHeightAt, &StandObjectHeight};
    shape::StandIn groundHeight{0x7e4680u, &worldheights::GroundHeightAt, &StandGroundHeight};
    shape::StandIn find{0xae7490, &nGZSceneGraph::FindNodeByName, &StandFind};
    shape::StandIn ground{0x7ddd90, &worldheights::WithLevelOfGround, &StandGround};
    shape::StandIn positionAt{0x7e55c0, &worldheights::ObjectPositionAt, &StandPositionAt};
    shape::StandIn messageMalloc{0x1be3b0, &RZMemory::Malloc, &StandMessageMalloc};
    shape::StandIn scene{0x211ce1u, &nTSSG::GetCachedSceneManager, &StandScene}; // ours since lane 261126e: both sides
    shape::StandIn cutout{0x258250u, &nTSSG::cObjectPlacementBodies::AttachCutout, &StandCutout}; // ours since lane 261126m
    shape::StandIn nearest{0x256d10u, &nGZSceneGraph::NodeInterfaceRef::AssignNearestOfKind, &StandNearest}; // ours since lane 261126e: both sides
    shape::StandIn detach{0x264330u, &nTSSG::cObjectPlacementBodies::DetachCutout, &StandDetach}; // ours since lane 261126m
    shape::StandIn unplaced{0x269ce0u, &nTSSG::SendWorldChangedMessage, &StandUnplacedMessage};
    shape::StandIn allowsFacing{0x7e8a30u, &ObjectPlacement::ValidateFacing, &StandAllowsFacing};  // ours since lane 261126e: both sides
    shape::StandIn allowsPoint{0x7e8c10u, &ObjectPlacement::ValidatePosition, &StandAllowsPoint}; // ours since lane 261126e: both sides
    shape::StandIn hang{0x262580u, &nTSSG::cObjectPlacementBodies::HangUnderSlotNode, &StandHang}; // ours since lane 261126m
    shape::StandIn postTransform{0x263c70u, &nTSSG::cObjectPlacementBodies::MovePostTransform, &StandPostTransform}; // ours since lane 261126m
    unsigned reached[kPlaceCases] = {};
    sgfx::CheckSides(ctx, "cObject placeable", kPlaceCases * 300,
                     [&](uint32_t seed, drawfx::Cells &cells) { BuildPlaceable(seed, cells); },
                     [&](bool original, std::mt19937 &rng) {
                         const unsigned which = unsigned(rng() % kPlaceCases);
                         if (!original) ++reached[which];
                         RunPlaceable(which, original, rng);
                         ++ctx.cases;
                     });
    for (unsigned i = 0; i < kPlaceCases; ++i)
        if (!reached[i]) ctx.Fail("a case was never run");
}

// Verifies (lane 261125s): the aggregate slots SetOwnerFlags 0x25f530, LoadFromFileRef 0x25f600, SaveToFileRef 0x260f50.
DIFF_TEST(SG_ObjectFileRef, 0x260f50)
{
    gCtx = &ctx;
    unsigned reached[kFileCases] = {};
    sgfx::CheckSides(ctx, "cObject file ref", kFileCases * 300, [&](uint32_t seed, drawfx::Cells &cells) { BuildFile(seed, cells); },
                     [&](bool original, std::mt19937 &rng) {
                         const unsigned which = unsigned(rng() % kFileCases);
                         if (!original) ++reached[which];
                         RunFile(which, original, rng);
                         ++ctx.cases;
                     });
    for (unsigned i = 0; i < kFileCases; ++i)
        if (!reached[i]) ctx.Fail("a case was never run");
}

// Verifies (lane 261126a): ModelName 0x25a3d0, the aggregate slots LoadOrQueueModel 0x25ffa0 and Detach 0x261480.
DIFF_TEST(SG_ObjectModel, 0x261480)
{
    gCtx = &ctx;
    tsfake::ManagerFixture strings(ctx);
    strings.InstallManagerOnly();
    tsfake::gAnswerer = ModelAnswer;
    shape::StandIn undo{0xaea5c0, &nGZSceneGraph::UndoAllSkins, &StandUndo};
    unsigned reached[kModelCases] = {};
    sgfx::CheckSides(ctx, "cObject model", kModelCases * 300, [&](uint32_t seed, drawfx::Cells &cells) { BuildModel(seed, cells); },
                     [&](bool original, std::mt19937 &rng) {
                         const unsigned which = unsigned(rng() % kModelCases);
                         if (!original) ++reached[which];
                         RunModel(which, original, rng);
                         ++ctx.cases;
                     });
    for (unsigned i = 0; i < kModelCases; ++i)
        if (!reached[i]) ctx.Fail("a case was never run");
}
