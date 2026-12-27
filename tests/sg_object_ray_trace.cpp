// Differential test of nTSSG::cObject's RayTrace 0x268b70 (primary slot 8, opcode 0x78); lane 261126l,
// src/sg/cObjectPrimitives.cpp. Both sides run on a world built afresh from the same seed; each receiver is a fake of
// its own with a table of the slots the body calls, every slot at its image arity:
//   the globals ifaces::cITSGlobals 26 (no arguments), the object table ifaces::GscObjectTable 29 (1);
//   the owner and the end / hit objects ifaces::cTSObject 0 QueryInterface (2), 6 the resolver (0), 9 the model query
//     (3), 20 SetArgument (2), 47 GetObjectId (0), 66 / 250 / 253 the slot lists' counts (0), 68 / 251 / 254 their
//     entries (1), 71 the linked object (0), 78 / 80 the slot positions (2: out, index), 79 (3: out, index, 0), 82 the
//     key's bone name (4: key, 0, string out, flag), 98 ObjectKind (0), 104 ForwardsPrimitives (0);
//   the resolver 7 (7); the slot entries 3 the key (0); the tracker 1 / 2 (0), 6 GetHost (0); the host 11 GetMainObject
//     (0);
//   the scene nodes (cIObject, released through their virtual base's slot 2) 54 GetWorldTransform (sret), 91
//     FindNamedNode (1), 120 GetOwner (0); the bones (cITransformNode) 54 GetWorldTransform (sret);
//   the hits (cICompositionTreeNode) 0 QueryInterface (2), 25 IsKindOf (1), 34 GetParent (0), 48 TestFlag (1);
//   the state service nTSSG::cTSSGSystem 33 the scene manager (0), 46 the lot (0); the manager 17 the scene (0); the
//     scene cISceneNode 92 SceneRayCast (3: t, strategy, ray); the lot 3 the strategy (0) (the strategy itself has no
//     slot called: every one traps);
//   the world DB nTSWorld::cIWorldDB 52 HasFloorOrGround (3).
// Any other slot traps. Stand-ins on both sides: GrowByShapeBounds 0xae7d00, WithTileValue 0x7ddd30,
// PositionToTileQuadrant 0x7dd6c0, worldstructure::StructureNear 0x7e1a00 and IsTileFlat 0x7e18d0 (each logs what it is
// handed and answers from the case). Answers narrower than a dword carry garbage above them. The scene's ray cast
// answers from the case's script (a hit and its t, or none), logging the t it is handed and the ray's shape and count.
//
// Compared per case: the answer, or the thrown short; the event log (every fake call with its arguments, pointers as
// fake ids, texts by content, floats by bits); every counted fake's final reference count.
// Narrowings:
//   - HasFloorOrGround's quadrant and checkVisible arguments are logged on their low byte (the original pushes the
//     quadrant field's dword, whose upper three bytes PositionToTileQuadrant never writes, and the world DB reads the
//     byte; checkVisible is a bool).
//   - Mode 1 (no target) calls slot 71 on the null target for any hit with an object the source checks do not pass
//     over (ORIGINAL-BUG in the source): the game would crash there, so in mode 1 a hit whose node has an object is
//     kept only when the source's checks pass it over (its node is the source's, or its object the source's linked
//     one, with t below 1e-5), else the script takes the safe hit (no node) instead.
#include "code_patch.h"
#include "difftest.h"
#include "drawfx_core.h"

#include "rz/cRZString.h"
#include "sg/SGUtilities.h"
#include "sg/cObjectPrimitives.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <random>
#include <vector>

namespace {

struct TrapHit {};

std::vector<uint32_t> gLog;
void L(uint32_t tag, std::initializer_list<uint32_t> words)
{
    gLog.push_back(0xe0000000u | tag << 8 | uint32_t(words.size()));
    for (uint32_t w : words) gLog.push_back(w);
}
uint32_t TextHash(const char *s)
{
    uint32_t h = 2166136261u;
    for (; *s; ++s) h = (h ^ uint8_t(*s)) * 16777619u;
    return h;
}
uint32_t Bits(float f)
{
    uint32_t b;
    std::memcpy(&b, &f, 4);
    return b;
}

struct Fake {
    void **vt;
    uint32_t id;
    int32_t refs;
};
// A face with a vbptr at +4 whose table's second entry leads to its counted base (released through it).
struct Based {
    void **vt;
    const int32_t *vbptr;
    Fake base;
};

template <unsigned N> struct Table {
    void *slots[N];
};

void __fastcall Trap(void *self, void *);
template <unsigned N> void FillTraps(Table<N> &t)
{
    for (auto &s : t.slots) s = reinterpret_cast<void *>(&Trap);
}

constexpr unsigned kObjects = 6, kFaces = 5, kBones = 3, kHits = 8, kEntries = 4, kTrackers = 2, kHosts = 2,
                   kCasts = 7, kFloorCalls = 8;
constexpr unsigned kSafeHit = kHits - 1; // no parent, no node
const int32_t kBasedVbtable[2] = {-4, 4}; // the base right after the vbptr

// Tags: the object slots 0x1000 + slot, the faces 0x3000 + slot, the bones 0x3400 + slot, the hits 0x4000 + slot.
constexpr uint32_t kTagObject = 0x1000, kTagResolver = 0x2007, kTagFace = 0x3000, kTagBone = 0x3400, kTagHit = 0x4000,
                   kTagEntryKey = 0x5003, kTagTracker = 0x5100, kTagHostMain = 0x520b, kTagGlobals = 0x0f1a,
                   kTagFind = 0x0f1d, kTagStateManager = 0x6021, kTagStateLot = 0x602e, kTagManagerScene = 0x6111,
                   kTagCast = 0x625c, kTagLotStrategy = 0x6303, kTagHasFloor = 0x7034, kTagGrow = 0x8001,
                   kTagWithTile = 0x8002, kTagQuadrant = 0x8003, kTagStructure = 0x8004, kTagFlat = 0x8005;

struct World {
    // the object under test: +0x88 the owner
    alignas(8) uint8_t object[0x150];
    Fake globals, objectTable, owner, resolver, state, manager, scene, lot, strategy, world;
    Fake objects[kObjects], bones[kBones], hits[kHits], entries[kEntries], trackers[kTrackers], hosts[kHosts];
    Based faces[kFaces];
    uint8_t param[0x14];
    bool noManager, noScene;
    uint32_t resolved[2]; // resolver slot 7's eax per call (ax)
    unsigned resolveCall;
    int findAnswer[2];    // FindObject's object per call, or -1
    unsigned findCall;
    // the objects
    uint32_t forwards[kObjects]; // slot 104's eax (al)
    unsigned trackerOf[kObjects];
    int modelOut[kObjects];      // the face slot 9 hands out, or -1
    uint32_t modelAnswer[kObjects];
    int32_t counts[kObjects][3]; // by list kind 1..3
    unsigned entryOf[kObjects][3];
    float positions[kObjects][3][3];
    bool positionOwn[kObjects][3]; // the slot answers its own storage rather than the out
    float positionStore[kObjects][3];
    uint32_t nameAnswer[kObjects]; // slot 82's eax (al)
    const char *nameText[kObjects];
    int linked[kObjects];
    int32_t kind[kObjects];
    uint32_t objectId[kObjects]; // slot 47's eax (ax)
    uint32_t entryKey[kEntries];
    unsigned hostOf[kTrackers];
    int mainOf[kHosts];
    // the scene nodes and bones
    float faceFrame[kFaces][7];
    int faceOwner[kFaces];
    int boneAnswer[2]; // FindNamedNode's bone per call, or -1
    unsigned boneCall;
    float boneFrame[kBones][7];
    float box[2][6]; // GrowByShapeBounds's per call
    unsigned growCall;
    // the hits
    int parent[kHits];
    uint32_t isKind[kHits]; // slot 25's eax (al)
    int hitFace[kHits];
    uint32_t flag12[kHits], flag13[kHits]; // slot 48's eax (al)
    // the ray casts
    int castHit[kCasts];
    float castT[kCasts];
    unsigned castCount, castCall;
    // the world
    int32_t tileZ[kFloorCalls], tile[kFloorCalls][3];
    uint8_t quadrant[kFloorCalls];
    uint32_t hasFloor[kFloorCalls], structure[kFloorCalls], flat[kFloorCalls];
    unsigned withTileCall, quadrantCall, floorCall, structureCall, flatCall;
    bool targetKeySet; // mode 0: the target's slot has a key (for the path counters)
};
World gW;

uint32_t Id(const void *p)
{
    if (!p) return 0;
    if (p == gW.object) return 1;
    for (const Fake *f : {&gW.globals, &gW.objectTable, &gW.owner, &gW.resolver, &gW.state, &gW.manager, &gW.scene,
                          &gW.lot, &gW.strategy, &gW.world})
        if (p == f) return f->id;
    for (const Fake &f : gW.objects)
        if (p == &f) return f.id;
    for (const Fake &f : gW.bones)
        if (p == &f) return f.id;
    for (const Fake &f : gW.hits)
        if (p == &f) return f.id;
    for (const Fake &f : gW.entries)
        if (p == &f) return f.id;
    for (const Fake &f : gW.trackers)
        if (p == &f) return f.id;
    for (const Fake &f : gW.hosts)
        if (p == &f) return f.id;
    for (const Based &b : gW.faces)
        if (p == &b) return b.base.id + 0x100;
    return 0xdead;
}

void __fastcall Trap(void *self, void *)
{
    L(0xbad, {Id(self)});
    throw TrapHit{};
}

int ObjectIndex(const Fake *f) { return f >= gW.objects && f < gW.objects + kObjects ? int(f - gW.objects) : -1; }
Fake *ObjectAt(int k) { return k < 0 ? nullptr : &gW.objects[k]; }
Based *FaceAt(int k) { return k < 0 ? nullptr : &gW.faces[k]; }

// ---- counted bases (cIGZUnknown: AddRef 1, Release 2) ----
uint32_t __fastcall AddRef(Fake *self, void *) { L(1, {self->id}); return uint32_t(++self->refs); }
uint32_t __fastcall Release(Fake *self, void *) { L(2, {self->id}); return uint32_t(--self->refs); }

// ---- the globals: 26 the object table; the table's 29 FindObject ----
void *__fastcall GlobalsObjects(Fake *self, void *) { L(kTagGlobals, {self->id}); return &gW.objectTable; }
void *__fastcall FindObject(Fake *self, void *, int32_t id)
{
    L(kTagFind, {self->id, uint32_t(id)});
    return gW.findCall < 2 ? ObjectAt(gW.findAnswer[gW.findCall++]) : nullptr;
}

// ---- cTSObject (the owner and the objects) ----
uint32_t __fastcall ObjectQuery(Fake *self, void *, uint32_t iid, void **out)
{
    L(kTagObject + 0, {self->id, iid, uint32_t(out != nullptr), uint32_t(*out != nullptr)});
    const int k = ObjectIndex(self);
    if (k < 0) return 0x3c3c3c00u;
    Fake &tracker = gW.trackers[gW.trackerOf[k]];
    ++tracker.refs;
    *out = &tracker;
    return 0x3c3c3c01u;
}
void *__fastcall OwnerResolver(Fake *self, void *) { L(kTagObject + 6, {self->id}); return &gW.resolver; }
uint32_t __fastcall QueryModel(Fake *self, void *, uint32_t cls, uint32_t iid, void **ref)
{
    L(kTagObject + 9, {self->id, cls, iid, uint32_t(ref != nullptr), Id(*ref)});
    const int k = ObjectIndex(self);
    if (Based *const out = FaceAt(gW.modelOut[k])) {
        ++out->base.refs;
        *ref = out;
    }
    return gW.modelAnswer[k];
}
uint32_t __fastcall SetArgument(Fake *self, void *, uint32_t index, uint32_t value)
{
    L(kTagObject + 20, {self->id, index, value});
    return 0x51515151u;
}
uint32_t __fastcall ObjectId(Fake *self, void *)
{
    L(kTagObject + 47, {self->id});
    return gW.objectId[ObjectIndex(self)];
}
template <int List> int32_t __fastcall ListCount(Fake *self, void *)
{
    L(kTagObject + (List == 1 ? 253 : List == 2 ? 250 : 66), {self->id});
    return gW.counts[ObjectIndex(self)][List - 1];
}
template <int List> void *__fastcall ListEntry(Fake *self, void *, uint32_t index)
{
    L(kTagObject + (List == 1 ? 254 : List == 2 ? 251 : 68), {self->id, index});
    return &gW.entries[gW.entryOf[ObjectIndex(self)][List - 1]];
}
const float *Position(Fake *self, int list, float *out)
{
    const int k = ObjectIndex(self);
    float *const to = gW.positionOwn[k][list - 1] ? gW.positionStore[k] : out;
    std::memcpy(to, gW.positions[k][list - 1], 12);
    return to;
}
const float *__fastcall Position1(Fake *self, void *, float *out, uint32_t index)
{
    L(kTagObject + 80, {self->id, uint32_t(out != nullptr), index});
    return Position(self, 1, out);
}
const float *__fastcall Position2(Fake *self, void *, float *out, uint32_t index, uint32_t zero)
{
    L(kTagObject + 79, {self->id, uint32_t(out != nullptr), index, zero});
    return Position(self, 2, out);
}
const float *__fastcall Position3(Fake *self, void *, float *out, uint32_t index)
{
    L(kTagObject + 78, {self->id, uint32_t(out != nullptr), index});
    return Position(self, 3, out);
}
uint32_t __fastcall BoneName(Fake *self, void *, uint32_t key, uint32_t zero, cRZString *out, uint32_t flag)
{
    L(kTagObject + 82, {self->id, key, zero, uint32_t(out != nullptr), flag});
    const int k = ObjectIndex(self);
    out->mString.assign(gW.nameText[k]); // within the 15-character buffer: never allocates
    return gW.nameAnswer[k];
}
void *__fastcall Linked(Fake *self, void *)
{
    L(kTagObject + 71, {self->id});
    return ObjectAt(gW.linked[ObjectIndex(self)]);
}
int32_t __fastcall Kind(Fake *self, void *)
{
    L(kTagObject + 98, {self->id});
    return gW.kind[ObjectIndex(self)];
}
uint32_t __fastcall Forwards(Fake *self, void *)
{
    L(kTagObject + 104, {self->id});
    return gW.forwards[ObjectIndex(self)];
}
uint32_t __fastcall Resolve(Fake *self, void *, uint32_t kind, uint32_t id, uint32_t a, uint32_t b, uint32_t c,
                            uint32_t d, uint32_t e)
{
    L(kTagResolver, {self->id, kind, id, a, b, c, d, e});
    return gW.resolveCall < 2 ? gW.resolved[gW.resolveCall++] : 0x77770000u;
}

// ---- the slot entries' 3, the tracker's 6, the host's 11 ----
uint32_t __fastcall EntryKey(Fake *self, void *)
{
    L(kTagEntryKey, {self->id});
    return gW.entryKey[unsigned(self - gW.entries)];
}
void *__fastcall TrackerHost(Fake *self, void *)
{
    L(kTagTracker + 6, {self->id});
    return &gW.hosts[gW.hostOf[unsigned(self - gW.trackers)]];
}
void *__fastcall HostMain(Fake *self, void *)
{
    L(kTagHostMain, {self->id});
    return ObjectAt(gW.mainOf[unsigned(self - gW.hosts)]);
}

// ---- the scene nodes: 54 GetWorldTransform, 91 FindNamedNode, 120 GetOwner; the bones' 54 ----
float *__fastcall FaceTransform(Based *self, void *, float *out)
{
    L(kTagFace + 54, {Id(self), uint32_t(out != nullptr)});
    std::memcpy(out, gW.faceFrame[self - gW.faces], 28);
    return out;
}
void *__fastcall FindNamed(Based *self, void *, const char *name)
{
    L(kTagFace + 91, {Id(self), name ? TextHash(name) : 0u});
    const int bone = gW.boneCall < 2 ? gW.boneAnswer[gW.boneCall++] : -1;
    return bone < 0 ? nullptr : &gW.bones[bone];
}
void *__fastcall FaceOwner(Based *self, void *)
{
    L(kTagFace + 120, {Id(self)});
    return ObjectAt(gW.faceOwner[self - gW.faces]);
}
float *__fastcall BoneTransform(Fake *self, void *, float *out)
{
    L(kTagBone + 54, {self->id, uint32_t(out != nullptr)});
    std::memcpy(out, gW.boneFrame[self - gW.bones], 28);
    return out;
}

// ---- the hits: 0 QueryInterface, 25 IsKindOf, 34 GetParent, 48 TestFlag ----
uint32_t __fastcall HitQuery(Fake *self, void *, uint32_t iid, void **out)
{
    L(kTagHit + 0, {self->id, iid, uint32_t(out != nullptr), uint32_t(*out != nullptr)});
    Based *const face = FaceAt(gW.hitFace[self - gW.hits]);
    if (!face) return 0x2d2d2d00u;
    ++face->base.refs;
    *out = face;
    return 0x2d2d2d01u;
}
uint32_t __fastcall HitIsKind(Fake *self, void *, uint32_t iid)
{
    L(kTagHit + 25, {self->id, iid});
    return gW.isKind[self - gW.hits];
}
void *__fastcall HitParent(Fake *self, void *)
{
    L(kTagHit + 34, {self->id});
    const int p = gW.parent[self - gW.hits];
    return p < 0 ? nullptr : &gW.hits[p];
}
uint32_t __fastcall HitFlag(Fake *self, void *, uint32_t flag)
{
    L(kTagHit + 48, {self->id, flag});
    const unsigned h = unsigned(self - gW.hits);
    return flag == 0x12 ? gW.flag12[h] : flag == 0x13 ? gW.flag13[h] : 0x99999901u;
}

// ---- the state service's 33 / 46, the manager's 17, the scene's 92, the lot's 3 ----
void *__fastcall StateManager(Fake *self, void *)
{
    L(kTagStateManager, {self->id});
    return gW.noManager ? nullptr : &gW.manager;
}
void *__fastcall StateLot(Fake *self, void *) { L(kTagStateLot, {self->id}); return &gW.lot; }
void *__fastcall ManagerScene(Fake *self, void *)
{
    L(kTagManagerScene, {self->id});
    return gW.noScene ? nullptr : &gW.scene;
}
void *__fastcall LotStrategy(Fake *self, void *) { L(kTagLotStrategy, {self->id}); return &gW.strategy; }
uint32_t __fastcall SceneRayCast(Fake *self, void *, float *t, void *strategy, const uint32_t *ray)
{
    L(kTagCast, {self->id, Id(strategy), Bits(*t), ray[1], ray[2], ray[3], ray[4], ray[5], ray[6], ray[7]});
    const unsigned at = gW.castCall++;
    if (at >= gW.castCount || gW.castHit[at] < 0) return 0;
    *t = gW.castT[at];
    return uint32_t(reinterpret_cast<uintptr_t>(&gW.hits[gW.castHit[at]]));
}

// ---- the world DB's 52 HasFloorOrGround ----
uint32_t __fastcall HasFloor(Fake *self, void *, const int32_t *tile, uint32_t quadrant, uint32_t checkVisible)
{
    L(kTagHasFloor, {self->id, uint32_t(tile[0]), uint32_t(tile[1]), uint32_t(tile[2]),
                     uint32_t(*reinterpret_cast<const uint8_t *>(tile + 3)), quadrant & 0xff, checkVisible & 0xff});
    const unsigned at = gW.floorCall++ % kFloorCalls;
    return gW.hasFloor[at];
}

// ---- stand-ins (both sides) ----
void __cdecl StandGrow(float *box, int32_t skip, void *frame, void *node)
{
    L(kTagGrow, {Bits(box[0]), Bits(box[1]), Bits(box[2]), Bits(box[3]), Bits(box[4]), Bits(box[5]), uint32_t(skip),
                 Id(frame), Id(node)});
    std::memcpy(box, gW.box[gW.growCall++ & 1], 24);
}
int32_t *__cdecl StandWithTile(int32_t *out, const int32_t *in)
{
    L(kTagWithTile, {uint32_t(in[0]), uint32_t(in[1]), uint32_t(in[2])});
    out[0] = in[0];
    out[1] = in[1];
    out[2] = gW.tileZ[gW.withTileCall++ % kFloorCalls];
    return out;
}
worldmath::TileQuadrant *__cdecl StandQuadrant(worldmath::TileQuadrant *out, const float *position)
{
    L(kTagQuadrant, {Bits(position[0]), Bits(position[1]), Bits(position[2])});
    const unsigned at = gW.quadrantCall++ % kFloorCalls;
    out->x = gW.tile[at][0];
    out->y = gW.tile[at][1];
    out->level = gW.tile[at][2];
    out->quadrant = gW.quadrant[at]; // the three bytes after it are left alone, as the image's
    return out;
}
void LogTile(uint32_t tag, const nTSWorld::WorldTile *tile, uint32_t extra)
{
    const int32_t *const t = reinterpret_cast<const int32_t *>(tile);
    L(tag, {uint32_t(t[0]), uint32_t(t[1]), uint32_t(t[2]), uint32_t(*reinterpret_cast<const uint8_t *>(t + 3)), extra});
}
bool __cdecl StandStructure(const nTSWorld::WorldTile *tile, uint32_t arg)
{
    LogTile(kTagStructure, tile, arg);
    return gW.structure[gW.structureCall++ % kFloorCalls] != 0;
}
bool __cdecl StandFlat(const nTSWorld::WorldTile *tile)
{
    LogTile(kTagFlat, tile, 0);
    return gW.flat[gW.flatCall++ % kFloorCalls] != 0;
}

// ---- tables ----
Table<3> gCountedVT;
Table<27> gGlobalsVT;
Table<30> gObjectTableVT;
Table<255> gObjectVT;
Table<8> gResolverVT;
Table<4> gEntryVT;
Table<7> gTrackerVT;
Table<12> gHostVT;
Table<121> gFaceVT;
Table<55> gBoneVT;
Table<49> gHitVT;
Table<47> gStateVT;
Table<18> gManagerVT;
Table<93> gSceneVT;
Table<4> gLotVT;
Table<4> gStrategyVT;
Table<53> gWorldVT;

template <class F> void *V(F f) { return reinterpret_cast<void *>(f); }

void BuildTables()
{
    FillTraps(gCountedVT); FillTraps(gGlobalsVT); FillTraps(gObjectTableVT); FillTraps(gObjectVT);
    FillTraps(gResolverVT); FillTraps(gEntryVT); FillTraps(gTrackerVT); FillTraps(gHostVT); FillTraps(gFaceVT);
    FillTraps(gBoneVT); FillTraps(gHitVT); FillTraps(gStateVT); FillTraps(gManagerVT); FillTraps(gSceneVT);
    FillTraps(gLotVT); FillTraps(gStrategyVT); FillTraps(gWorldVT);
    gCountedVT.slots[1] = V(&AddRef);
    gCountedVT.slots[2] = V(&Release);
    gGlobalsVT.slots[26] = V(&GlobalsObjects);
    gObjectTableVT.slots[29] = V(&FindObject);
    gObjectVT.slots[0] = V(&ObjectQuery);
    gObjectVT.slots[6] = V(&OwnerResolver);
    gObjectVT.slots[9] = V(&QueryModel);
    gObjectVT.slots[20] = V(&SetArgument);
    gObjectVT.slots[47] = V(&ObjectId);
    gObjectVT.slots[66] = V(&ListCount<3>);
    gObjectVT.slots[68] = V(&ListEntry<3>);
    gObjectVT.slots[71] = V(&Linked);
    gObjectVT.slots[78] = V(&Position3);
    gObjectVT.slots[79] = V(&Position2);
    gObjectVT.slots[80] = V(&Position1);
    gObjectVT.slots[82] = V(&BoneName);
    gObjectVT.slots[98] = V(&Kind);
    gObjectVT.slots[104] = V(&Forwards);
    gObjectVT.slots[250] = V(&ListCount<2>);
    gObjectVT.slots[251] = V(&ListEntry<2>);
    gObjectVT.slots[253] = V(&ListCount<1>);
    gObjectVT.slots[254] = V(&ListEntry<1>);
    gResolverVT.slots[7] = V(&Resolve);
    gEntryVT.slots[3] = V(&EntryKey);
    gTrackerVT.slots[1] = V(&AddRef);
    gTrackerVT.slots[2] = V(&Release);
    gTrackerVT.slots[6] = V(&TrackerHost);
    gHostVT.slots[11] = V(&HostMain);
    gFaceVT.slots[54] = V(&FaceTransform);
    gFaceVT.slots[91] = V(&FindNamed);
    gFaceVT.slots[120] = V(&FaceOwner);
    gBoneVT.slots[54] = V(&BoneTransform);
    gHitVT.slots[0] = V(&HitQuery);
    gHitVT.slots[25] = V(&HitIsKind);
    gHitVT.slots[34] = V(&HitParent);
    gHitVT.slots[48] = V(&HitFlag);
    gStateVT.slots[33] = V(&StateManager);
    gStateVT.slots[46] = V(&StateLot);
    gManagerVT.slots[17] = V(&ManagerScene);
    gSceneVT.slots[92] = V(&SceneRayCast);
    gLotVT.slots[3] = V(&LotStrategy);
    gWorldVT.slots[52] = V(&HasFloor);
}

void Init(Fake &f, void *vt, uint32_t id)
{
    f.vt = static_cast<void **>(vt);
    f.id = id;
    f.refs = 1;
}
void Init(Based &b, void *vt, uint32_t id)
{
    b.vt = static_cast<void **>(vt);
    b.vbptr = kBasedVbtable;
    Init(b.base, gCountedVT.slots, id);
}

template <class T, size_t N> const T &Pick(std::mt19937 &rng, const T (&from)[N]) { return from[rng() % N]; }
bool Chance(std::mt19937 &rng, unsigned percent) { return rng() % 100 < percent; }
// a 16-bit answer with garbage above it
uint32_t Word(std::mt19937 &rng, uint16_t value) { return (rng() & 0xffff0000u) | value; }
// a byte answer with garbage above it
uint32_t Byte(std::mt19937 &rng, uint8_t value) { return (rng() & 0xffffff00u) | value; }
uint32_t Truth(std::mt19937 &rng, unsigned percent)
{
    static const uint8_t kTrue[] = {1, 1, 0x80, 0xff};
    return Byte(rng, Chance(rng, percent) ? Pick(rng, kTrue) : 0);
}
float Nice(std::mt19937 &rng)
{
    static const float kNice[] = {0.0f, 1.0f, -1.0f, 0.5f, 2.0f, -2.5f, 10.0f, 0.25f, 3.0f, -0.75f, 100.0f, 64.0f};
    return Pick(rng, kNice);
}

// Whether the end at (list at `listAt`, index at `listAt` + 1) of object `k` has a slot key (no throw assumed).
bool EndKeySet(int k, int listAt)
{
    const uint8_t list = gW.param[listAt], index = gW.param[listAt + 1];
    if (k < 0 || list < 1 || list > 3) return false;
    if (int32_t(index) >= gW.counts[k][list - 1]) return false; // throws 0x1b
    return gW.entryKey[gW.entryOf[k][list - 1]] != 0;
}

// The node above a hit that RayTrace takes for its object node (the walk up: a node of the kind, or the topmost).
int Holder(int h)
{
    for (;;) {
        const int p = gW.parent[h];
        if ((gW.isKind[h] & 0xff) || p < 0) return h;
        h = p;
    }
}

// The world for one case: every draw from the case's own generator, the same on both sides.
void Build(uint32_t seed)
{
    std::mt19937 rng(seed);
    World &w = gW;
    std::memset(w.object, 0xcd, sizeof(w.object));
    const void *owner = &w.owner;
    std::memcpy(w.object + 0x88, &owner, 4);

    Init(w.world, gWorldVT.slots, 10);
    Init(w.globals, gGlobalsVT.slots, 11);
    Init(w.objectTable, gObjectTableVT.slots, 12);
    Init(w.owner, gObjectVT.slots, 13);
    Init(w.resolver, gResolverVT.slots, 14);
    Init(w.state, gStateVT.slots, 15);
    Init(w.manager, gManagerVT.slots, 16);
    Init(w.scene, gSceneVT.slots, 17);
    Init(w.lot, gLotVT.slots, 18);
    Init(w.strategy, gStrategyVT.slots, 19);
    for (unsigned k = 0; k < kObjects; ++k) Init(w.objects[k], gObjectVT.slots, 20 + k);
    for (unsigned k = 0; k < kFaces; ++k) Init(w.faces[k], gFaceVT.slots, 40 + k);
    for (unsigned k = 0; k < kBones; ++k) Init(w.bones[k], gBoneVT.slots, 60 + k);
    for (unsigned k = 0; k < kHits; ++k) Init(w.hits[k], gHitVT.slots, 70 + k);
    for (unsigned k = 0; k < kEntries; ++k) Init(w.entries[k], gEntryVT.slots, 80 + k);
    for (unsigned k = 0; k < kTrackers; ++k) Init(w.trackers[k], gTrackerVT.slots, 90 + k);
    for (unsigned k = 0; k < kHosts; ++k) Init(w.hosts[k], gHostVT.slots, 95 + k);

    for (auto &b : w.param) b = uint8_t(rng());
    static const uint8_t kModes[] = {0, 0, 0, 0, 1, 1, 1, 2, 0xff, 0x80};
    w.param[4] = Chance(rng, 90) ? Pick(rng, kModes) : uint8_t(rng());
    static const uint8_t kLists[] = {0, 1, 2, 3, 1, 2, 3, 4, 0xff};
    static const uint8_t kIndices[] = {0, 1, 2, 3, 4, 5, 0x7f, 0x80, 0xff};
    for (int at : {8, 0xf}) {
        if (Chance(rng, 90)) w.param[at] = Pick(rng, kLists);
        if (Chance(rng, 90)) w.param[at + 1] = Pick(rng, kIndices);
    }
    static const uint8_t kFlags[] = {0, 1, 1, 0xfe, 0xff, 3};
    if (Chance(rng, 90)) w.param[0x13] = Pick(rng, kFlags);
    w.noManager = Chance(rng, 3);
    w.noScene = Chance(rng, 3);
    static const uint16_t kIds[] = {0, 1, 5, 0x7fff, 0x8000, 0xffff, 0xfffe, 0x1234, 0x8001};
    for (auto &r : w.resolved) r = Word(rng, Chance(rng, 50) ? Pick(rng, kIds) : uint16_t(rng()));
    w.resolveCall = 0;
    for (auto &f : w.findAnswer) f = Chance(rng, 96) ? int(rng() % kObjects) : -1;
    w.findCall = 0;

    static const int32_t kCounts[] = {0, 1, 2, 3, 4, 5, 6, -1, INT32_MIN, INT32_MAX, 0x80, 0xff, 0x100};
    static const char *const kTexts[] = {"", "ROOT_BIND", "a", "eyes_target_15", "x y"};
    static const int32_t kKinds[] = {9, 9, 9, 8, 10, 0x109, 2, 0, -9};
    for (unsigned k = 0; k < kObjects; ++k) {
        w.forwards[k] = Truth(rng, 20);
        w.trackerOf[k] = rng() % kTrackers;
        w.modelOut[k] = Chance(rng, 96) ? int(rng() % kFaces) : -1;
        w.modelAnswer[k] = rng();
        for (unsigned l = 0; l < 3; ++l) {
            w.counts[k][l] = Chance(rng, 85) ? Pick(rng, kCounts) : int32_t(rng() % 300);
            w.entryOf[k][l] = rng() % kEntries;
            for (float &f : w.positions[k][l]) f = Nice(rng);
            w.positionOwn[k][l] = Chance(rng, 50);
        }
        for (float &f : w.positionStore[k]) f = Nice(rng);
        w.nameAnswer[k] = Truth(rng, 75);
        w.nameText[k] = Pick(rng, kTexts);
        w.linked[k] = Chance(rng, 40) ? int(rng() % kObjects) : -1;
        w.kind[k] = Chance(rng, 85) ? Pick(rng, kKinds) : int32_t(rng());
        w.objectId[k] = Word(rng, Chance(rng, 50) ? Pick(rng, kIds) : uint16_t(rng()));
    }
    for (auto &key : w.entryKey) {
        static const uint32_t kKeys[] = {1, 0x80000000u, 0xffffffffu, 0x1234, 0x100};
        key = Chance(rng, 70) ? Pick(rng, kKeys) : 0;
    }
    for (auto &h : w.hostOf) h = rng() % kHosts;
    for (auto &m : w.mainOf) m = Chance(rng, 93) ? int(rng() % kObjects) : -1;
    for (unsigned k = 0; k < kFaces; ++k) {
        for (float &f : w.faceFrame[k]) f = Nice(rng);
        w.faceOwner[k] = Chance(rng, 85) ? int(rng() % kObjects) : -1;
    }
    for (auto &b : w.boneAnswer) b = Chance(rng, 70) ? int(rng() % kBones) : -1;
    w.boneCall = 0;
    for (auto &frame : w.boneFrame)
        for (float &f : frame) f = Nice(rng);
    for (auto &box : w.box)
        for (float &f : box) f = Chance(rng, 15) ? 0.0f : Nice(rng);
    w.growCall = 0;

    for (unsigned h = 0; h < kHits; ++h) {
        w.parent[h] = h + 2 < kHits && Chance(rng, 40) ? int(h + 1 + rng() % (kSafeHit - 1 - h)) : -1;
        w.isKind[h] = Truth(rng, 50);
        w.hitFace[h] = Chance(rng, 85) ? int(rng() % kFaces) : -1;
        w.flag12[h] = Truth(rng, 30);
        w.flag13[h] = Truth(rng, 40);
    }
    w.parent[kSafeHit] = -1;
    w.hitFace[kSafeHit] = -1;
    static const float kTs[] = {0.0f, 1e-6f, 1e-5f, 1.0001e-5f, 0.5f, 0.99999f, 0.999995f, 1.0f,
                                std::numeric_limits<float>::quiet_NaN(), -0.0f, -1.0f, 2.0f, 0.25f};
    w.castCount = rng() % (kCasts + 1);
    for (unsigned i = 0; i < kCasts; ++i) {
        w.castHit[i] = Chance(rng, 92) ? int(rng() % kHits) : -1;
        w.castT[i] = Pick(rng, kTs);
    }
    w.castCall = 0;

    static const int32_t kTileZ[] = {0, 1, -1, 0x3f800000, 0x7fffffff};
    for (unsigned i = 0; i < kFloorCalls; ++i) {
        w.tileZ[i] = Pick(rng, kTileZ);
        for (auto &v : w.tile[i]) v = int32_t(rng() % 64) - 4;
        w.quadrant[i] = uint8_t(rng());
        w.hasFloor[i] = Truth(rng, 40);
        w.structure[i] = Chance(rng, 40);
        w.flat[i] = Chance(rng, 50);
    }
    w.withTileCall = w.quadrantCall = w.floorCall = w.structureCall = w.flatCall = 0;

    // The source end's object (the one its checks ask for its link) and scene node, and whether its slot key holds.
    const int source = w.findAnswer[0];
    int sourceMain = source;
    if (source >= 0 && (w.forwards[source] & 0xff)) sourceMain = w.mainOf[w.hostOf[w.trackerOf[source]]];
    const int sourceFace = sourceMain >= 0 ? w.modelOut[sourceMain] : -1;
    const uint8_t mode = w.param[4];
    w.targetKeySet = mode == 0 && EndKeySet(w.findAnswer[1], 0xf);
    // Narrowing (see the top): mode 1 keeps only hits the source's checks pass over.
    if (mode == 1) {
        static const float kNear[] = {0.0f, 1e-6f, -0.0f, -1.0f, 9.9e-6f};
        for (unsigned i = 0; i < kCasts; ++i) {
            if (w.castHit[i] < 0) continue;
            const int face = w.hitFace[Holder(w.castHit[i])];
            if (face < 0 || w.faceOwner[face] < 0) continue;
            const int owner = w.faceOwner[face];
            if (face == sourceFace || (source >= 0 && owner == w.linked[source])) w.castT[i] = Pick(rng, kNear);
            else w.castHit[i] = int(kSafeHit);
        }
    }
}

struct Outcome {
    int32_t ret = 0x100;
    int32_t thrown = -1;
    bool trapped = false;
    std::vector<uint32_t> log;
    std::vector<int32_t> refs;
};

using Fn = int32_t(__thiscall *)(void *, void *, const uint8_t *);

Outcome Run(uint32_t seed, Fn original)
{
    Build(seed);
    gLog.clear();
    Outcome o;
    try {
        if (original) o.ret = original(gW.object, nullptr, gW.param);
        else o.ret = nTSSG::cObjectPrimitivesBodies::RayTrace(gW.object, nullptr, nullptr, gW.param);
    } catch (short code) {
        o.thrown = code;
    } catch (TrapHit &) {
        o.trapped = true;
    }
    o.log = gLog;
    for (const Based &b : gW.faces) o.refs.push_back(b.base.refs);
    for (const Fake &f : gW.trackers) o.refs.push_back(f.refs);
    return o;
}

unsigned Count(const Outcome &o, uint32_t tag)
{
    unsigned n = 0;
    for (uint32_t word : o.log)
        if ((word & 0xf0000000u) == 0xe0000000u && (word >> 8 & 0xfffff) == tag) ++n;
    return n;
}
bool Has(const Outcome &o, uint32_t tag) { return Count(o, tag) != 0; }
// The last SetArgument's value.
uint32_t LastArgument(const Outcome &o)
{
    uint32_t value = 0x12345678u;
    for (size_t i = 0; i + 3 < o.log.size(); ++i)
        if (o.log[i] == (0xe0000000u | (kTagObject + 20) << 8 | 3u)) value = o.log[i + 3];
    return value;
}

void Compare(difftest::Context &ctx, uint32_t seed, const Outcome &a, const Outcome &b, unsigned &failures)
{
    ++ctx.cases;
    if (a.trapped || b.trapped) {
        ctx.Fail("seed %u: an unexpected slot was called (original %d, ours %d)", seed, int(a.trapped), int(b.trapped));
        ++failures;
    } else if (a.ret != b.ret || a.thrown != b.thrown) {
        ctx.Fail("seed %u: answer %d / thrown %d, ours %d / %d", seed, a.ret, a.thrown, b.ret, b.thrown);
        ++failures;
    } else if (a.log != b.log) {
        size_t at = 0;
        while (at < a.log.size() && at < b.log.size() && a.log[at] == b.log[at]) ++at;
        ctx.Fail("seed %u: event log differs at word %u (%08x, ours %08x)", seed, unsigned(at),
                 at < a.log.size() ? a.log[at] : 0u, at < b.log.size() ? b.log[at] : 0u);
        ++failures;
    } else if (a.refs != b.refs) {
        ctx.Fail("seed %u: reference counts differ", seed);
        ++failures;
    }
}

struct Fixture {
    drawfx::Cells cells;
    shape::StandIn grow{0xae7d00, &nGZSceneGraph::GrowByShapeBounds, &StandGrow};
    shape::StandIn withTile{0x7ddd30, &worldmath::WithTileValue, &StandWithTile};
    shape::StandIn quadrant{0x7dd6c0, &worldmath::PositionToTileQuadrant, &StandQuadrant};
    shape::StandIn structure{0x7e1a00, &worldstructure::StructureNear, &StandStructure};
    shape::StandIn flat{0x7e18d0, &worldstructure::IsTileFlat, &StandFlat};
    Fixture()
    {
        BuildTables();
        cells.Set(0x10cc288, &gW.globals); // TSGlobals: the simulator's globals
        cells.Set(0x10cc458, &gW.state);   // GetCachedStateService
        cells.Set(0x10cc45c, &gW.world);   // GetWorldDB
        gLog.reserve(4096);
    }
};

} // namespace

// Verifies (lane 261126l): nTSSG::cObject's RayTrace 0x268b70.
DIFF_TEST(SG_ObjectRayTrace, 0x268b70)
{
    Fixture fixture;
    const Fn original = ctx.Original<Fn>(0x268b70);
    // every path, reached by ours: no scene manager, no scene, each throw (0x17, 0x1b), a mode past 1, no first hit,
    // the target's answer without a key (or past 0.99999 with one), another object's answer, the floor stop, a blocked
    // ray without a floor test, a clear ray after hits, a kind-9 pass, IsTileFlat, StructureNear, mode 1 cast, a bone
    // found, the bounds centre taken
    constexpr unsigned kPaths = 18;
    unsigned reached[kPaths] = {};
    unsigned failures = 0;
    for (uint32_t seed = 0; seed < 8000 && failures < 5; ++seed) {
        const Outcome a = Run(seed, original);
        const Outcome b = Run(seed, nullptr);
        const bool cast = Has(b, kTagCast);
        const bool answered = Has(b, kTagObject + 47);
        const bool blocked = b.thrown < 0 && LastArgument(b) == 0xffffffffu;
        if (b.ret == 0 && !Has(b, kTagManagerScene)) ++reached[0];
        if (b.ret == 0 && Has(b, kTagManagerScene) && !Has(b, kTagGlobals)) ++reached[1];
        if (b.thrown == 0x17) ++reached[2];
        if (b.thrown == 0x1b) ++reached[3];
        if (b.ret == 0 && Has(b, kTagGlobals) && !cast && b.thrown < 0) ++reached[4];
        if (b.ret == 1 && cast && !Has(b, kTagHit + 34)) ++reached[5];
        if (b.ret == 1 && answered && !gW.targetKeySet) ++reached[6];
        if (b.ret == 1 && answered && gW.targetKeySet) ++reached[7];
        if (b.ret == 0 && answered) ++reached[8];
        if (blocked && Has(b, kTagHasFloor)) ++reached[9];
        if (blocked && !Has(b, kTagHasFloor)) ++reached[10];
        if (b.ret == 1 && Has(b, kTagHit + 34) && !answered) ++reached[11];
        if (Count(b, kTagObject + 98) >= 2) ++reached[12];
        if (Has(b, kTagFlat)) ++reached[13];
        if (Has(b, kTagStructure)) ++reached[14];
        if (cast && gW.param[4] == 1 && Has(b, kTagHit + 34)) ++reached[15];
        if (Has(b, kTagBone + 54)) ++reached[16];
        if (Has(b, kTagGrow) && cast) ++reached[17];
        Compare(ctx, seed, a, b, failures);
    }
    for (unsigned i = 0; i < kPaths; ++i)
        if (!reached[i]) ctx.Fail("path %u never reached", i);
}
