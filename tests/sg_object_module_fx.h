#pragma once
// The fakes nTSSG::cObjectModule's tests plug into the game (lane 261123t; tests/sg_object_module.cpp). svcfx fakes
// (tests/ts_services_fixture.h) and "views" (objects with more than svcfx's 96 slots, or a vbptr at +4), each standing in
// for the real producer or consumer named next to it. The answers come from gDraw, which the driver redraws before every
// operation from its own generator (never from inside a fake), so both sides see the same answers in the same order;
// counters inside gDraw advance with the calls, the same on both sides.
//
//   F(0)  the director framework (cRZCOMDllDirector: Globals' director static gives it, GetClassObject slot 3) and the
//         framework (cell 0x10c9378, cGZFramework::GetSystemService slot 5: the message server 0x04fa845b / 0x652294c7,
//         the id walks' holder). GetClassObject: the rebuild class 0xb21be28b gives F(15) (or nothing), the four node
//         classes (cSimNode / cObjectNode / the portal / other node of nTSSG) give a node view from gDraw's picks
//   F(1)  the application (cell 0x10cc288, cTSGlobals): 33 the game mode object, 24 the lots manager, 26 the lot
//         object handler (each a fake or null)
//   F(2)  the game mode object (cTSGameMode's state): 17 the mode, 31 the sub-mode
//   F(3)  the lots manager (cTSLotManager): 43 whether the object's info is on a lot being handled (bool)
//   F(4)  the lot object handler: 17 an object id (the water change's ids)
//   F(5)  the scene graph's system service (cell 0x10cc458, nTSSG::cSgSystemService): 66 the state object F(6)
//   F(6)  the state object (nTSSG's node state manager): 6 (node, mode)
//   F(7)  the world DB (cell 0x10cc45c, nTSWorld::cWorldDB): 39 partitions F(8), 65 CountObjects, 71 IsInside (tiles
//         logged by x, y, level)
//   F(8)  the world DB's partitions (cWorldPartitionManager): 76 (id, out vector, kind) lists 16-byte tile records
//   F(9)  the effects manager (cell 0x10faf84, 0xb39000's; cTSEffectsManager): 31 SetDebugBit (bit, bool)
//   F(10) an object's info (cTSObjectInfo, an object's slot 61): 8 the name, 14 the node kind
//   F(11) a node's owner (the cTSObject the node view's slot 120 gives): 10 (unknown), 42 the position, 43 the level
//   F(12) the message (cRZMessage2Standard; its 0x65297976 face is itself): 4 type, 9 data 1, 14 data 2, 32 the data F(13)
//   F(13) the message's data object (cGZUnknown holder of the floor / water change): QueryInterface gives gData
//   F(14) a node's 0x1d517d52 face (cIRenderableNode's object face): 6
//   F(15) the rebuild object the director makes (0xb21be28b): the mode Notify passes
//   F(16..19) the node views' virtual base (nTSSG::cPortalNode's cIGZUnknown): QueryInterface 0x1d517d52 gives F(14),
//         0x1a34f3f4 an enable view (when gDraw says), slot 3 (the owner word)
//   F(20) the enable views' virtual base (counted)
//   F(21) the message server (cGZMessageServer2): 5 AddNotification, 6 RemoveNotification (target, id)
//   gNodes[4]   node views (nTSSG::cPortalNode's cIPortalNode face, vbptr at +4 to F(16 + k)): 19 SetTag, 77, 81, 83,
//               88, 89, 90, 92 SetPosition, 98, 99 IsHeld, 111, 120 GetOwner
//   gObjects[6] object views (nTSSG::cTSObject's face): 1 / 2 counted, 7, 8 SetNode, 9 / 12 GetNode, 13 flags, 47 id,
//               61 info, 98 type, 234
//   gEnables[4] enable views (the node's 0x1a34f3f4 face, vbptr at +4 to F(20)): 11, 12
//   gData       the floor / water change data (cTSFloorChange / cTSWaterChange): words 1-5, slot 2 Release
// Code stand-ins (StandIn on both sides: each is ours since lane 261126e):
//   0x7e3520 IsPlaced (cTSObject placed), 0x7e3690 a tile's object (cWorldDB::GetObjectOnTile), 0x7e3730 the object at a
//   point (world picking).
#include "code_patch.h"
#include "ts_services_fixture.h"

#include "app/AppServices2.h"
#include "game/game.h"
#include "simantics/ServiceRefVector.h"
#include "world/WorldObjectQueries.h"

#include <cstdint>
#include <cstring>
#include <memory>
#include <utility>

namespace omfx {

using svcfx::Ev;
using svcfx::F;
using svcfx::Norm;
using svcfx::Obj;
using svcfx::P;

constexpr uint32_t kStandardMessageIid = 0x65297976;
constexpr uint32_t kFloorChangeIid = 0x6ab8193d, kWaterChangeIid = 0x4b70433e;
constexpr uint32_t kPortalNodeIid = 0xfa1c39ed, kNodeObjectIid = 0x1d517d52, kNodeEnableIid = 0x1a34f3f4;
constexpr uint32_t kRebuildClass = 0xb21be28b;
constexpr uint32_t kNodeClasses[] = {0xfa34f3eb, 0xfa1c39f7, 0x7d4f2bb8, 0xfd4f2ec7};
constexpr uint32_t kMessageServerId = 0x04fa845b, kMessageServerIid = 0x652294c7;

constexpr unsigned kNodes = 4, kObjects = 6, kEnables = 4;
enum : unsigned {
    fDirector = 0, fApp, fMode, fLots, fHandler, fStateService, fState, fWorldDb, fPartitions, fEffects, fInfo, fOwner,
    fMessage, fData, fNodeObject, fRebuild, fNodeBase, fEnableBase = fNodeBase + kNodes, fServer
};

inline uint32_t Bits(float f)
{
    uint32_t w;
    std::memcpy(&w, &f, 4);
    return w;
}
inline uint32_t Hash(const char *s, size_t n)
{
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; ++i) h = (h ^ uint8_t(s[i])) * 16777619u;
    return h;
}

// ---- the answers --------------------------------------------------------------------------------------------------

constexpr unsigned kRing = 8;
struct Draw {
    unsigned nodePick[kRing] = {}, nodeAt = 0; // the director's node per GetClassObject
    bool rebuild = true;                       // the director makes the rebuild object
    uint32_t enableBits = 0;                   // bit k: node k's unknown answers its enable view
    uint32_t enableRet = 1;                    // what that QueryInterface returns (al read)
    int32_t counts[kRing] = {}; unsigned countAt = 0;   // CountObjects
    uint32_t inside[kRing] = {}; unsigned insideAt = 0; // IsInside
    unsigned records = 0; int32_t tiles[3][3] = {};     // the partition's records
    int tileObject[16] = {}; unsigned tileObjectAt = 0; // 0x7e3690: an object view index or -1
    int objectAt = -1;                                  // 0x7e3730
    uint32_t placed[kRing] = {}; unsigned placedAt = 0; // 0x7e3520
    float position[3] = {};                             // the owner's slot 42
    int32_t data[5] = {};                               // gData's words 1-5
    bool messageQi = true;                              // the message answers 0x65297976
};
inline Draw gDraw;

// ---- views --------------------------------------------------------------------------------------------------------

constexpr unsigned kViewSlots = 236;
struct View;
using ViewCustom = uint32_t (*)(View *self, uint32_t *args);
struct View {
    void **vt;
    const int32_t *vbptr;
    uint32_t id;
    int32_t refs;
    int32_t vbtable[2];
    uint32_t answer[4]; // free words the driver draws (the object views' node answer)
    void *table[kViewSlots];
    uint32_t ret[kViewSlots];
    ViewCustom custom[kViewSlots];
    char kinds[kViewSlots][4];
};
inline View gNodes[kNodes], gObjects[kObjects], gEnables[kEnables];

inline uint32_t ViewDispatch(View *self, unsigned slot, const uint32_t *args, unsigned count)
{
    Ev(svcfx::evCall), Ev(self->id), Ev(slot), Ev(count);
    for (unsigned i = 0; i < count; ++i) {
        const char k = self->kinds[slot][i];
        Ev(k == 'd' ? args[i] : k == 'p' ? Norm(args[i]) : 0x5c1d0000);
    }
    if (self->custom[slot]) return self->custom[slot](self, const_cast<uint32_t *>(args));
    return self->ret[slot];
}
template <unsigned Slot, class Seq> struct VGen;
template <unsigned Slot, size_t... I> struct VGen<Slot, std::index_sequence<I...>> {
    static uint32_t __fastcall Fn(View *self, void *, svcfx::detail::Word<I>... a)
    {
        uint32_t args[] = {a..., 0u};
        return ViewDispatch(self, Slot, args, unsigned(sizeof...(I)));
    }
};
// Slot `Slot` takes arguments of the given kinds ('d' data, 'p' pointer, 'x' logged by the custom) and returns `result`
// or what `fn` computes.
template <unsigned Slot, size_t N> void SetSlot(View &v, const char (&kinds)[N], uint32_t result = 0, ViewCustom fn = nullptr)
{
    static_assert(Slot < kViewSlots && N - 1 <= 4, "view slot");
    v.table[Slot] = reinterpret_cast<void *>(&VGen<Slot, std::make_index_sequence<N - 1>>::Fn);
    v.ret[Slot] = result;
    v.custom[Slot] = fn;
    for (unsigned i = 0; i < 4; ++i) v.kinds[Slot][i] = i < N - 1 ? kinds[i] : 0;
}
inline void ResetView(View &v, uint32_t id, const void *base)
{
    std::memset(&v, 0, sizeof v);
    v.vt = v.table;
    v.id = id;
    v.refs = 1000;
    v.vbtable[0] = -4;
    v.vbtable[1] = base ? int32_t(P(base) - (P(&v) + 4)) : 0;
    v.vbptr = v.vbtable;
}

// ---- customs ------------------------------------------------------------------------------------------------------

// Node view 19 (cICompositionTreeNode::SetTag): the text by its length and hash.
inline uint32_t SetTag(View *, uint32_t *a)
{
    const char *text = reinterpret_cast<const char *>(uintptr_t(a[0]));
    Ev(uint32_t(std::strlen(text)));
    Ev(Hash(text, std::strlen(text)));
    return 0;
}
// Node view 92 (SetPosition): the three floats' bits and the level.
inline uint32_t SetPosition(View *, uint32_t *a)
{
    const auto *at = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
    Ev(at[0]), Ev(at[1]), Ev(at[2]);
    Ev(*reinterpret_cast<const uint32_t *>(uintptr_t(a[1])));
    return 0;
}
// Object view 1 / 2: its own count.
inline uint32_t ViewAddRef(View *self, uint32_t *) { return uint32_t(++self->refs); }
inline uint32_t ViewRelease(View *self, uint32_t *) { return uint32_t(--self->refs); }
// Object view 9 / 12 (GetNode: kind, iid, out): answer[0] a node index (or ~0: nothing written), answer[1] the result.
// Like every cTSObject GetNode, nothing written means a false answer (al clear; the upper bytes stay drawn).
inline uint32_t ObjectNode(View *self, uint32_t *a)
{
    const uint32_t k = self->answer[0];
    if (k < kNodes) {
        *reinterpret_cast<void **>(uintptr_t(a[2])) = &gNodes[k];
        ++F(fNodeBase + k).refs;
        return self->answer[1];
    }
    return self->answer[1] & ~0xffu;
}

// F(0) slot 3 (GetClassObject: class, iid, out).
inline uint32_t GetClassObject(Obj *, uint32_t *a)
{
    void **out = reinterpret_cast<void **>(uintptr_t(a[2]));
    if (a[0] == kRebuildClass) {
        if (!gDraw.rebuild) return 0;
        *out = &F(fRebuild);
        ++F(fRebuild).refs;
        return 1;
    }
    for (uint32_t c : kNodeClasses)
        if (a[0] == c) {
            // Narrowing: the director always makes the node (AddTSObject uses it unchecked: ORIGINAL-BUG).
            const unsigned k = gDraw.nodePick[gDraw.nodeAt++ % kRing];
            *out = &gNodes[k];
            ++F(fNodeBase + k).refs;
            return 1;
        }
    return 0;
}
// F(0) slot 5 (GetSystemService: id, iid, out).
inline uint32_t GetService(Obj *, uint32_t *a)
{
    if (a[0] != kMessageServerId || a[1] != kMessageServerIid) return 0;
    *reinterpret_cast<void **>(uintptr_t(a[2])) = &F(fServer);
    ++F(fServer).refs;
    return 1;
}
// The world DB's tile arguments: x, y, level (the segments byte is not compared: ours writes 0, the original leaves the
// stack's byte; nothing reads it, see the test's header).
inline void LogTile(uint32_t tile)
{
    const auto *t = reinterpret_cast<const int32_t *>(uintptr_t(tile));
    Ev(uint32_t(t[0])), Ev(uint32_t(t[1])), Ev(uint32_t(t[2]));
}
inline uint32_t CountObjects(Obj *, uint32_t *a)
{
    LogTile(a[0]);
    return uint32_t(gDraw.counts[gDraw.countAt++ % kRing]);
}
inline uint32_t IsInside(Obj *, uint32_t *a)
{
    LogTile(a[0]);
    return gDraw.inside[gDraw.insideAt++ % kRing];
}
// F(8) slot 76 (id, out, kind): whether the out vector came empty, then the drawn records on the allocator service.
inline uint32_t PartitionTiles(Obj *, uint32_t *a)
{
    auto *out = reinterpret_cast<ServiceBlockVector *>(uintptr_t(a[1]));
    Ev(out->mFirst == nullptr && out->mLast == nullptr && out->mEnd == nullptr);
    if (!gDraw.records) return 0;
    const uint32_t bytes = gDraw.records * 16;
    auto *block = static_cast<int32_t *>(as2::AllocateViaAllocatorService(bytes, 0));
    {
        difftest::NotCounted bookkeeping;
        svcfx::gAllocated.push_back(block);
    }
    for (unsigned r = 0; r < gDraw.records; ++r) {
        block[r * 4] = gDraw.tiles[r][0], block[r * 4 + 1] = gDraw.tiles[r][1], block[r * 4 + 2] = gDraw.tiles[r][2];
        block[r * 4 + 3] = 0x5eed0000 | r;
    }
    out->mFirst = block, out->mLast = block + gDraw.records * 4, out->mEnd = block + gDraw.records * 4;
    return 0;
}
// F(9) slot 31 (SetDebugBit: bit, bool): the bool's low byte.
inline uint32_t SetDebugBit(Obj *, uint32_t *a)
{
    Ev(a[1] & 0xff);
    return 0;
}
// F(11) slot 42 (the position into a float[3]).
inline uint32_t OwnerPosition(Obj *, uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gDraw.position, 12);
    return 0;
}
// F(12) slot 0: the message's standard face is itself (when gDraw says).
inline uint32_t MessageQuery(Obj *self, uint32_t *a)
{
    if (a[0] != kStandardMessageIid || !gDraw.messageQi) return 0;
    *reinterpret_cast<void **>(uintptr_t(a[1])) = self;
    ++self->refs;
    return 1;
}

// The change data: words 1-5 (the floor change's tile is words 3-5, the water change's x, y words 2, 3), counted.
struct DataObj {
    void **vt;
    int32_t w[5];
    int32_t refs;
};
inline DataObj gData;
inline uint32_t __fastcall DataRelease(DataObj *self, void *)
{
    Ev(svcfx::evCall), Ev(0x600), Ev(2), Ev(0);
    return uint32_t(--self->refs);
}
inline void *gDataVT[3] = {nullptr, nullptr, reinterpret_cast<void *>(&DataRelease)};
// F(13) slot 0: either change's data is gData. Narrowing: always answered (the original uses it unchecked, ORIGINAL-BUG).
inline uint32_t DataQuery(Obj *, uint32_t *a)
{
    *reinterpret_cast<void **>(uintptr_t(a[1])) = &gData;
    ++gData.refs;
    return 1;
}
// F(16 + k) slot 0: the node's object face F(14) (narrowing: always answered, Flush uses it unchecked: ORIGINAL-BUG),
// its enable view when gDraw says.
inline uint32_t NodeQuery(Obj *self, uint32_t *a)
{
    const unsigned k = self->id - 200 - fNodeBase;
    void **out = reinterpret_cast<void **>(uintptr_t(a[1]));
    if (a[0] == kNodeObjectIid) {
        *out = &F(fNodeObject);
        ++F(fNodeObject).refs;
        return 1;
    }
    if (a[0] == kNodeEnableIid && (gDraw.enableBits >> k & 1)) {
        *out = &gEnables[k];
        ++F(fEnableBase).refs;
        return gDraw.enableRet;
    }
    return 0;
}

// ---- code stand-ins -----------------------------------------------------------------------------------------------

inline uint32_t __cdecl StandIsPlaced(void *object)
{
    Ev(0x7e3520), Ev(Norm(P(object)));
    if (!object) return 0; // as the real 0x7e3520: no object is never placed
    return gDraw.placed[gDraw.placedAt++ % kRing];
}
inline void *__cdecl StandTileObject(int32_t index, const int32_t *tile, int32_t footprints)
{
    Ev(0x7e3690), Ev(uint32_t(index));
    LogTile(P(tile));
    Ev(uint32_t(footprints));
    const int k = gDraw.tileObject[gDraw.tileObjectAt++ % 16];
    return k < 0 ? nullptr : &gObjects[k];
}
inline void *__cdecl StandObjectAt(const float *point)
{
    Ev(0x7e3730), Ev(Bits(point[0])), Ev(Bits(point[1])), Ev(Bits(point[2]));
    return gDraw.objectAt < 0 ? nullptr : &gObjects[gDraw.objectAt];
}
struct Stands {
    shape::StandIn placed{0x7e3520u, &worldobjects::IsPlaced, &StandIsPlaced};
    // ours since lane 261126e: both sides
    shape::StandIn tileObject{0x7e3690u, &worldobjects::TileObject, &StandTileObject};
    shape::StandIn objectAt{0x7e3730u, &worldobjects::ObjectAtVertex, &StandObjectAt};
};

// ---- building -----------------------------------------------------------------------------------------------------

constexpr uint32_t kNodeTag = 0x0a000000, kObjectTag = 0x0a400000, kEnableTag = 0x0a800000;

inline void BuildFakes()
{
    gDraw = Draw{};
    F(fDirector).Set(3, "ddx", 0, &GetClassObject);
    F(fDirector).Set(5, "ddx", 0, &GetService);
    F(fApp).Set(33, "", &F(fMode));
    F(fApp).Set(24, "", &F(fLots));
    F(fApp).Set(26, "", &F(fHandler));
    F(fMode).Set(17, "");
    F(fMode).Set(31, "");
    F(fLots).Set(43, "p");
    F(fHandler).Set(17, "d");
    F(fStateService).Set(66, "", &F(fState));
    F(fState).Set(6, "pp");
    F(fWorldDb).Set(39, "", &F(fPartitions));
    F(fWorldDb).Set(65, "x", 0, &CountObjects);
    F(fWorldDb).Set(71, "x", 0, &IsInside);
    F(fPartitions).Set(76, "dxd", 0, &PartitionTiles);
    F(fEffects).Set(31, "dx", 0, &SetDebugBit);
    F(fInfo).Set(8, "", "");
    F(fInfo).Set(14, "");
    F(fOwner).Set(10, "p");
    F(fOwner).Set(42, "x", 0, &OwnerPosition);
    F(fOwner).Set(43, "");
    F(fMessage).Set(0, "dx", 0, &MessageQuery);
    F(fMessage).Set(4, "");
    F(fMessage).Set(9, "");
    F(fMessage).Set(14, "");
    F(fMessage).Set(32, "", &F(fData));
    F(fData).Set(0, "dx", 0, &DataQuery);
    F(fNodeObject).Set(6, "");
    for (unsigned k = 0; k < kNodes; ++k) {
        F(fNodeBase + k).Set(0, "dx", 0, &NodeQuery);
        F(fNodeBase + k).Set(3, "d");
    }
    F(fServer).Set(5, "pd", 1);
    F(fServer).Set(6, "pd", 1);

    for (unsigned k = 0; k < kNodes; ++k) {
        View &v = gNodes[k];
        ResetView(v, 0x300 + k, &F(fNodeBase + k));
        SetSlot<19>(v, "x", 0, &SetTag);
        SetSlot<77>(v, "");
        SetSlot<81>(v, "");
        SetSlot<83>(v, "");
        SetSlot<88>(v, "d");
        SetSlot<89>(v, "");
        SetSlot<90>(v, "");
        SetSlot<92>(v, "xx", 0, &SetPosition);
        SetSlot<98>(v, "");
        SetSlot<99>(v, "");
        SetSlot<111>(v, "");
        SetSlot<120>(v, "");
        svcfx::AddRange(&v, sizeof v, kNodeTag | k << 16);
    }
    for (unsigned k = 0; k < kObjects; ++k) {
        View &v = gObjects[k];
        ResetView(v, 0x400 + k, nullptr);
        SetSlot<1>(v, "", 0, &ViewAddRef);
        SetSlot<2>(v, "", 0, &ViewRelease);
        SetSlot<7>(v, "");
        SetSlot<8>(v, "dp");
        SetSlot<9>(v, "ddx", 0, &ObjectNode);
        SetSlot<12>(v, "ddx", 0, &ObjectNode);
        SetSlot<13>(v, "d");
        SetSlot<47>(v, "");
        SetSlot<61>(v, "", P(&F(fInfo)));
        SetSlot<98>(v, "");
        SetSlot<234>(v, "d");
        svcfx::AddRange(&v, sizeof v, kObjectTag | k << 16);
    }
    for (unsigned k = 0; k < kEnables; ++k) {
        View &v = gEnables[k];
        ResetView(v, 0x500 + k, &F(fEnableBase));
        SetSlot<11>(v, "");
        SetSlot<12>(v, "");
        svcfx::AddRange(&v, sizeof v, kEnableTag | k << 16);
    }
    std::memset(&gData, 0, sizeof gData);
    gData.vt = gDataVT;
    gData.refs = 1000;
}

inline void PlugCells(svcfx::Globals &g)
{
    g.Set(0x10c9378, &F(fDirector));
    g.Set(0x10cc288, &F(fApp));
    g.Set(0x10cc458, &F(fStateService));
    g.Set(0x10cc45c, &F(fWorldDb));
    g.Set(0x10faf84, &F(fEffects));
}

// The views' counts (the svcfx fakes' come from CaptureFakes) and gData's.
inline void CaptureViews(svcfx::Blob &b)
{
    for (const View &v : gNodes) b.push_back(uint32_t(v.refs));
    for (const View &v : gObjects) b.push_back(uint32_t(v.refs));
    for (const View &v : gEnables) b.push_back(uint32_t(v.refs));
    b.push_back(uint32_t(gData.refs));
}

} // namespace omfx
