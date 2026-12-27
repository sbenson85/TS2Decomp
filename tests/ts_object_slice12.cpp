// Differential and populated 4-way lifetime tests for the twelfth cTSObject slice (src/ts/cTSObjectSlice12.cpp,
// lane 261220u): routing / entry-point & named-link cluster:
//   - GetPortalIndex (slot 228, 0x5ae8d0)
//   - FindNamedPairForRooms (slot 230, 0x5adfd0)
//   - FindRoutingSlotIndex (slot 231, 0x5adca0)
//   - CollectNamedLinks (slot 347, 0x5ac9f0)
//   - CollectRoutingSlotLinks (slot 348, 0x5acfb0)
//   - AppendRoomPortalLinks (slot 349, 0x5ae550)
//   - OppositeDirectionName (0x5aed30)
//   - CollectLinkedObjectPortal (0x5acab0)
//   - FindContainmentSlotIndexByName (0x5adda0)
//   - FindNamedEntryIndex (0x5aeb50)
//   - TSObjectNamedEntry::TSObjectNamedEntry (0x5aaae0)
//
// All dynamic containers in this cluster (mNamedEntries, mNamedPairs, cRZString, TSRoomPortalLink output vector) use
// the CRT allocator (operator new 0x824632 / operator delete 0x824624), verified from disassembly of 0x5aa070,
// 0x5aa330, and 0x41dcf0. The RAII Harness patches 0x824632 / 0x824624 to host operator new / delete, stands in
// FixedToPosition (0x7dcc00) to avoid terrain lookups, and routes cached world DB (0x10cc45c) to a recording fake.
//
// Narrowings (docs/verification.md):
// - CollectLinkedObjectPortal (0x5acab0): excludes the unreachable case sourceSlot == nullptr && targetSlot != nullptr,
//   because the original has ORIGINAL-BUG (0x5acecb) dereferencing sourceSlot->NegatesActorRadius() unconditionally when
//   targetSlot is non-null.
// - AppendRoomPortalLinks (0x5ae550): compares the 30 defined bytes of each 32-byte TSRoomPortalLink (+0x00..+0x1d);
//   the trailing 2-byte struct padding (+0x1e..+0x1f) is uninitialized stack memory in the original.
// - GetPortalIndex (0x5ae8d0): compares the returned room id by its low 16 bits when found (GetRoomAtPosition defines
//   int16_t in ax) and full 32-bit 0xffffffff when not found.
// - TSObjectNamedEntry::TSObjectNamedEntry (0x5aaae0): compares all constructed fields (mObjectId, mFlags, mSlotIndex,
//   mName text/size/capacity/refcount, mContainmentSlot) and checks mOffset / mFacing are untouched; cRZString vtable
//   word differs between image (0xd9b470) and host (OwnVTable), so mName is compared by content rather than raw vptr.
// - Names are ASCII (matching _strlwr / LowerCase in C locale); facing notches in GetNamedEntryWorldPosition are 0..7
//   and levels 1..5.
#include "code_patch.h"
#include "vt_pairs.h"
#include "difftest.h"
#include "free_recorder.h"
#include "shape.h"

#include "gz/cIGZString.h"
#include "rz/cRZString.h"
#include "ts/cTSObject.h"
#include "world/WorldTileMath.h"

#include "hook/hooks.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

template <typename Fn> void Set(void **vtable, size_t slot, Fn fn)
{
    vtable[slot] = reinterpret_cast<void *>(fn);
}

template <typename Fn, typename Member> Fn Ours(Member member)
{
    void *code = shape::MemberCodeWord(member);
    uint32_t offset = 0;
    if (shape::VcallThunkOffset(code, &offset)) {
        auto *const vt = vtpair::OurTable(cTSObject::kVTablePrimary);
        return reinterpret_cast<Fn>(vt[offset / 4]);
    }
    return reinterpret_cast<Fn>(code);
}

uint32_t HashBytes(const void *data, size_t len)
{
    const auto *p = static_cast<const uint8_t *>(data);
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < len; ++i) h = (h ^ p[i]) * 16777619u;
    return h;
}

uint32_t HashStr(const std::string &s) { return HashBytes(s.data(), s.size()); }

uint32_t FloatBits(float f)
{
    uint32_t bits = 0;
    std::memcpy(&bits, &f, 4);
    return bits;
}

// ---- Deterministic RNG & call trace ----

std::vector<uint32_t> gTrace;
uint32_t gRng = 0;

uint32_t NextRng()
{
    gRng = gRng * 1664525u + 1013904223u;
    return gRng;
}

template <typename... Args> void Note(uint32_t tag, Args... args)
{
    difftest::NotCounted nc;
    gTrace.push_back(tag);
    (gTrace.push_back(static_cast<uint32_t>(args)), ...);
}

// ---- CRT new/delete bridge so image and host share one heap ----

void *__cdecl CrtNew(size_t n) { return ::operator new(n); }
void __cdecl CrtDelete(void *p) { ::operator delete(p); }

// ---- Fake objects & interfaces ----

struct FakeSlotBase {
    void **vt = nullptr;
    uint32_t slotTag = 0;
};

struct FakeRoutingSlot {
    void **vt = nullptr;
    FakeSlotBase base;
    uint32_t id = 0;
    bool isSeat = false;
    bool isContainer = false;
    bool bit22 = false;
    bool bit23 = false;
    bool negatesFirst = false;
    bool negatesSecond = false;
    bool ignoresRadius = false;
    uint32_t negatesCalls = 0;
    bool hasName0 = false;
    std::string name0;
    bool hasName1 = false;
    std::string name1;
    std::string dirtyName1; // written even when hasName1 == false
    int32_t facing = 0;
    float offset[3] = {0.0f, 0.0f, 0.0f};
};

struct FakeContainmentSlot {
    void **vt = nullptr;
    FakeSlotBase base;
    uint32_t id = 0;
    bool hasName = false;
    std::string name;
};

struct FakeSelector {
    void **vt = nullptr;
    uint32_t id = 0;
    uint32_t guid = 0;
};

struct FakeObject {
    void **vt = nullptr;
    uint32_t tag = 0;
    int32_t refs = 1;
    int16_t objectId = 0;
    int32_t kindSeq[6] = {8, 8, 8, 8, 8, 8};
    uint32_t kindIdx = 0;
    bool available = true;
    uint16_t facingAttr = 0;
    int16_t level = 1;
    int32_t fixedPos[3] = {0, 0, 0};
    bool isClosestTile = true;
    bool isKind8Wall = false;
    bool forwardsPrimitives = false;
    FakeSelector selector;
    uint16_t attrs[0x72] = {};
    int32_t containmentSlotCount = 0;
    std::vector<FakeContainmentSlot *> containmentSlots;
    int32_t routingSlotCount = 0;
    std::vector<FakeRoutingSlot *> routingSlots;
    int16_t findRoutingSlotReturn = 0;
    FakeObject *sibling = nullptr;
};

// Map from FakeSlotBase* to owning slot info for GetSlotName / GetSlotFacing.
struct SlotLookupEntry {
    FakeSlotBase *base;
    bool isRouting;
    void *owner;
};
std::vector<SlotLookupEntry> gSlotLookup;

void RegisterRoutingSlot(FakeRoutingSlot &s)
{
    gSlotLookup.push_back({&s.base, true, &s});
}
void RegisterContainmentSlot(FakeContainmentSlot &s)
{
    gSlotLookup.push_back({&s.base, false, &s});
}

const SlotLookupEntry *FindSlotBase(void *p)
{
    for (const auto &e : gSlotLookup) {
        if (e.base == p) return &e;
    }
    return nullptr;
}

// ---- World / Globals / ObjectTable / PartitionManager fakes ----

struct FakeGlobals {
    void **vt = nullptr;
};
struct FakeObjectTable {
    void **vt = nullptr;
};
struct FakeWorldDb {
    void **vt = nullptr;
};
struct FakePartitions {
    void **vt = nullptr;
};

void *gObjVt[364];
void *gSubjectVt[364]; // vtable for the cTSObject under test itself
void *gRoutingSlotVt[64];
void *gContainmentSlotVt[16];
void *gSlotBaseVt[18];
void *gSelectorVt[82];
void *gGlobalsVt[32];
void *gTableVt[36];
void *gWorldDbVt[44];
void *gPartitionsVt[84];

FakeGlobals gGlobals;
FakeObjectTable gTable;
FakeWorldDb gWorldDb;
FakePartitions gPartitions;

struct WorldConfig {
    std::vector<std::pair<int32_t, FakeObject *>> tableObjects;
    std::vector<uint16_t> roomSeq;
    uint32_t roomCursor = 0;
    // Subject (cTSObject under test) virtual overrides:
    int32_t subjectKind = 8;
    int16_t subjectObjectId = 10;
    bool subjectIsKind8Wall = false;
    bool subjectForwardsPrimitives = false;
    FakeObject *subjectSibling = nullptr;
    std::vector<FakeContainmentSlot *> subjectContainmentSlots;
    int32_t subjectContainmentCount = 0;
    std::vector<FakeRoutingSlot *> subjectRoutingSlots;
    // What CollectNamedLinks fake appends when RebuildNamedLinks calls slot 347:
    std::vector<TSObjectNamedEntry> rebuildEntries;
    std::vector<TSObjectNamedPair> rebuildPairs;
    bool rebuildCallsReal347 = false;
    // For CollectNamedLinks test: record CollectRoutingSlotLinks calls without mutating
    bool stubCollectRoutingSlotLinks = false;
} gCfg;

// ---- FakeObject methods (gObjVt) ----

uint32_t __fastcall ObjAddRef(void *self, void *)
{
    auto *const o = static_cast<FakeObject *>(self);
    ++o->refs;
    Note(1001, o->tag, static_cast<uint32_t>(o->refs));
    return static_cast<uint32_t>(o->refs);
}

uint32_t __fastcall ObjRelease(void *self, void *)
{
    auto *const o = static_cast<FakeObject *>(self);
    --o->refs;
    Note(1002, o->tag, static_cast<uint32_t>(o->refs));
    return static_cast<uint32_t>(o->refs);
}

uint32_t __fastcall ObjGetAttribute(void *self, void *, uint32_t index)
{
    auto *const o = static_cast<FakeObject *>(self);
    const uint16_t idx = static_cast<uint16_t>(index);
    const uint16_t val = (idx < 0x72) ? o->attrs[idx] : 0;
    Note(1013, o->tag, index, val);
    return (NextRng() & 0xffff0000u) | val;
}

void *__fastcall ObjGetFixedPosition(void *self, void *)
{
    auto *const o = static_cast<FakeObject *>(self);
    Note(1033, o->tag);
    return o->fixedPos;
}

uint32_t __fastcall ObjGetCategory(void *self, void *)
{
    auto *const o = static_cast<FakeObject *>(self);
    Note(1036, o->tag, static_cast<uint16_t>(o->level));
    return (NextRng() & 0xffff0000u) | static_cast<uint16_t>(o->level);
}

uint32_t __fastcall ObjGetObjectId(void *self, void *)
{
    auto *const o = static_cast<FakeObject *>(self);
    Note(1047, o->tag, static_cast<uint16_t>(o->objectId));
    return (NextRng() & 0xffff0000u) | static_cast<uint16_t>(o->objectId);
}

void *__fastcall ObjGetObjectInfo(void *self, void *)
{
    auto *const o = static_cast<FakeObject *>(self);
    Note(1061, o->tag);
    return &o->selector;
}

int32_t __fastcall ObjGetSlotCount(void *self, void *)
{
    auto *const o = static_cast<FakeObject *>(self);
    Note(1066, o->tag, static_cast<uint32_t>(o->containmentSlotCount));
    return o->containmentSlotCount;
}

void *__fastcall ObjGetSlot(void *self, void *, int32_t index)
{
    auto *const o = static_cast<FakeObject *>(self);
    void *res = (index >= 0 && static_cast<size_t>(index) < o->containmentSlots.size()) ? o->containmentSlots[index]
                                                                                         : nullptr;
    Note(1068, o->tag, static_cast<uint32_t>(index), res ? static_cast<FakeContainmentSlot *>(res)->id : 0u);
    return res;
}

float *__fastcall ObjGetRoutingSlotOffset(void *self, void *, float *out, uint32_t index, float radius)
{
    auto *const o = static_cast<FakeObject *>(self);
    Note(1076, o->tag, index, FloatBits(radius));
    if (index < o->routingSlots.size() && o->routingSlots[index]) {
        std::memcpy(out, o->routingSlots[index]->offset, 12);
    } else {
        out[0] = out[1] = out[2] = 0.0f;
    }
    return out;
}

uint8_t __fastcall ObjGetSlotName(void *self, void *, void *slotBase, uint32_t nameIndex, cIGZString *outName,
                                  uint8_t throwOnFail)
{
    auto *const o = static_cast<FakeObject *>(self);
    const SlotLookupEntry *const e = FindSlotBase(slotBase);
    Note(1082, o->tag, e ? (e->isRouting ? static_cast<FakeRoutingSlot *>(e->owner)->id
                                         : static_cast<FakeContainmentSlot *>(e->owner)->id)
                         : 0u,
         nameIndex, throwOnFail);
    if (!e) return 0;
    if (e->isRouting) {
        auto *const rs = static_cast<FakeRoutingSlot *>(e->owner);
        if (nameIndex == 0) {
            if (!rs->hasName0) return 0;
            outName->FromChar(rs->name0.c_str());
            return 1;
        }
        if (nameIndex == 1) {
            if (!rs->hasName1) {
                if (!rs->dirtyName1.empty()) outName->FromChar(rs->dirtyName1.c_str());
                return 0;
            }
            outName->FromChar(rs->name1.c_str());
            return 1;
        }
        return 0;
    }
    auto *const cs = static_cast<FakeContainmentSlot *>(e->owner);
    if (nameIndex != 0 || !cs->hasName) return 0;
    outName->FromChar(cs->name.c_str());
    return 1;
}

int32_t __fastcall ObjGetSlotFacing(void *self, void *, void *slotBase, uint32_t index)
{
    auto *const o = static_cast<FakeObject *>(self);
    const SlotLookupEntry *const e = FindSlotBase(slotBase);
    const int32_t facing = (e && e->isRouting) ? static_cast<FakeRoutingSlot *>(e->owner)->facing : 0;
    Note(1084, o->tag, e && e->isRouting ? static_cast<FakeRoutingSlot *>(e->owner)->id : 0u, index,
         static_cast<uint32_t>(facing));
    return facing;
}

int32_t __fastcall ObjObjectKind(void *self, void *)
{
    auto *const o = static_cast<FakeObject *>(self);
    const int32_t k = o->kindSeq[o->kindIdx < 6 ? o->kindIdx++ : 5];
    Note(1098, o->tag, static_cast<uint32_t>(k));
    return k;
}

uint32_t __fastcall ObjIsAvailable(void *self, void *)
{
    auto *const o = static_cast<FakeObject *>(self);
    Note(1188, o->tag, o->available ? 1u : 0u);
    return (NextRng() & 0xffffff00u) | (o->available ? 1u : 0u);
}

uint32_t __fastcall ObjIsClosestTile(void *self, void *, int32_t slotIndex)
{
    auto *const o = static_cast<FakeObject *>(self);
    Note(1226, o->tag, static_cast<uint32_t>(slotIndex), o->isClosestTile ? 1u : 0u);
    return (NextRng() & 0xffffff00u) | (o->isClosestTile ? 1u : 0u);
}

uint32_t __fastcall ObjFindRoutingSlotIndex(void *self, void *, void *routingSlot)
{
    auto *const o = static_cast<FakeObject *>(self);
    const uint32_t rsId = routingSlot ? static_cast<FakeRoutingSlot *>(routingSlot)->id : 0u;
    Note(1231, o->tag, rsId, static_cast<uint16_t>(o->findRoutingSlotReturn));
    return (NextRng() & 0xffff0000u) | static_cast<uint16_t>(o->findRoutingSlotReturn);
}

int32_t __fastcall ObjGetRoutingSlotCount(void *self, void *)
{
    auto *const o = static_cast<FakeObject *>(self);
    Note(1250, o->tag, static_cast<uint32_t>(o->routingSlotCount));
    return o->routingSlotCount;
}

void *__fastcall ObjGetRoutingSlot(void *self, void *, int32_t index)
{
    auto *const o = static_cast<FakeObject *>(self);
    void *res =
        (index >= 0 && static_cast<size_t>(index) < o->routingSlots.size()) ? o->routingSlots[index] : nullptr;
    Note(1251, o->tag, static_cast<uint32_t>(index), res ? static_cast<FakeRoutingSlot *>(res)->id : 0u);
    return res;
}

void __fastcall ObjCollectRoutingSlotLinks(void *self, void *, void *source)
{
    auto *const o = static_cast<FakeObject *>(self);
    Note(1348, o->tag, source ? 1u : 0u);
}

// ---- Subject (cTSObject under test) virtual slots (gSubjectVt) ----

uint32_t __fastcall SubjGetObjectId(void *, void *)
{
    Note(2047, static_cast<uint16_t>(gCfg.subjectObjectId));
    return (NextRng() & 0xffff0000u) | static_cast<uint16_t>(gCfg.subjectObjectId);
}

int32_t __fastcall SubjGetSlotCount(void *, void *)
{
    Note(2066, static_cast<uint32_t>(gCfg.subjectContainmentCount));
    return gCfg.subjectContainmentCount;
}

void *__fastcall SubjGetSlot(void *, void *, int32_t index)
{
    void *res = (index >= 0 && static_cast<size_t>(index) < gCfg.subjectContainmentSlots.size())
                    ? gCfg.subjectContainmentSlots[index]
                    : nullptr;
    Note(2068, static_cast<uint32_t>(index), res ? static_cast<FakeContainmentSlot *>(res)->id : 0u);
    return res;
}

uint8_t __fastcall SubjGetSlotName(void *, void *, void *slotBase, uint32_t nameIndex, cIGZString *outName,
                                   uint8_t throwOnFail)
{
    const SlotLookupEntry *const e = FindSlotBase(slotBase);
    Note(2082, e ? (e->isRouting ? static_cast<FakeRoutingSlot *>(e->owner)->id
                                 : static_cast<FakeContainmentSlot *>(e->owner)->id)
                 : 0u,
         nameIndex, throwOnFail);
    if (!e) return 0;
    if (e->isRouting) {
        auto *const rs = static_cast<FakeRoutingSlot *>(e->owner);
        if (nameIndex == 0 && rs->hasName0) {
            outName->FromChar(rs->name0.c_str());
            return 1;
        }
        return 0;
    }
    auto *const cs = static_cast<FakeContainmentSlot *>(e->owner);
    if (nameIndex == 0 && cs->hasName) {
        outName->FromChar(cs->name.c_str());
        return 1;
    }
    return 0;
}

int32_t __fastcall SubjObjectKind(void *, void *)
{
    Note(2098, static_cast<uint32_t>(gCfg.subjectKind));
    return gCfg.subjectKind;
}

uint32_t __fastcall SubjForwardsPrimitives(void *, void *)
{
    Note(2104, gCfg.subjectForwardsPrimitives ? 1u : 0u);
    return (NextRng() & 0xffffff00u) | (gCfg.subjectForwardsPrimitives ? 1u : 0u);
}

uint32_t __fastcall SubjIsKind8Wall(void *, void *)
{
    Note(2309, gCfg.subjectIsKind8Wall ? 1u : 0u);
    return (NextRng() & 0xffffff00u) | (gCfg.subjectIsKind8Wall ? 1u : 0u);
}

void __fastcall SubjCollectNamedLinks(void *self, void *, void *target)
{
    Note(2347, self == target ? 1u : 0u);
    auto *const obj = static_cast<cTSObject *>(target);
    for (const auto &e : gCfg.rebuildEntries) obj->mNamedEntries.push_back(e);
    for (const auto &p : gCfg.rebuildPairs) obj->mNamedPairs.push_back(p);
}

void __fastcall SubjCollectRoutingSlotLinks(void *self, void *, void *source)
{
    uint32_t srcTag = 0;
    if (source == self)
        srcTag = 999u;
    else if (source)
        srcTag = static_cast<FakeObject *>(source)->tag;
    Note(2348, srcTag);
}

void *__fastcall SubjFindGroupSibling(void *, void *)
{
    Note(2358, gCfg.subjectSibling ? gCfg.subjectSibling->tag : 0u);
    return gCfg.subjectSibling;
}

// ---- Routing slot / Containment slot / Selector methods ----

void *__fastcall RoutingAsSlot(void *self, void *)
{
    auto *const s = static_cast<FakeRoutingSlot *>(self);
    Note(3003, s->id);
    return &s->base;
}

uint32_t __fastcall RoutingNegatesRadius(void *self, void *)
{
    auto *const s = static_cast<FakeRoutingSlot *>(self);
    const bool ans = (s->negatesCalls++ == 0) ? s->negatesFirst : s->negatesSecond;
    Note(3023, s->id, ans ? 1u : 0u);
    return (NextRng() & 0xffffff00u) | (ans ? 1u : 0u);
}

uint32_t __fastcall RoutingIgnoresRadius(void *self, void *)
{
    auto *const s = static_cast<FakeRoutingSlot *>(self);
    Note(3025, s->id, s->ignoresRadius ? 1u : 0u);
    return (NextRng() & 0xffffff00u) | (s->ignoresRadius ? 1u : 0u);
}

uint32_t __fastcall RoutingIsSeat(void *self, void *)
{
    auto *const s = static_cast<FakeRoutingSlot *>(self);
    Note(3042, s->id, s->isSeat ? 1u : 0u);
    return (NextRng() & 0xffffff00u) | (s->isSeat ? 1u : 0u);
}

uint32_t __fastcall RoutingBit22(void *self, void *)
{
    auto *const s = static_cast<FakeRoutingSlot *>(self);
    Note(3043, s->id, s->bit22 ? 1u : 0u);
    return (NextRng() & 0xffffff00u) | (s->bit22 ? 1u : 0u);
}

uint32_t __fastcall RoutingBit23(void *self, void *)
{
    auto *const s = static_cast<FakeRoutingSlot *>(self);
    Note(3044, s->id, s->bit23 ? 1u : 0u);
    return (NextRng() & 0xffffff00u) | (s->bit23 ? 1u : 0u);
}

uint32_t __fastcall RoutingIsContainer(void *self, void *)
{
    auto *const s = static_cast<FakeRoutingSlot *>(self);
    Note(3045, s->id, s->isContainer ? 1u : 0u);
    return (NextRng() & 0xffffff00u) | (s->isContainer ? 1u : 0u);
}

void *__fastcall ContainmentAsSlot(void *self, void *)
{
    auto *const s = static_cast<FakeContainmentSlot *>(self);
    Note(3103, s->id);
    return &s->base;
}

int32_t __fastcall SelectorGetGuid(void *self, void *)
{
    auto *const s = static_cast<FakeSelector *>(self);
    Note(3228, s->id, s->guid);
    return static_cast<int32_t>(s->guid);
}

// ---- Globals / Table / WorldDB / Partitions ----

void *__fastcall GlobalsGetObjectTable(void *, void *)
{
    Note(4026);
    return &gTable;
}

void *__fastcall TableFindObject(void *, void *, int32_t id)
{
    Note(4129, static_cast<uint32_t>(id));
    for (const auto &kv : gCfg.tableObjects) {
        if (kv.first == id) return kv.second;
    }
    return nullptr;
}

void *__fastcall WorldDbGetPartitions(void *, void *)
{
    Note(4239);
    return &gPartitions;
}

uint32_t __fastcall PartitionsGetRoomAtPos(void *, void *, const float *pos, int32_t kind, uint32_t exact)
{
    int32_t level = 0;
    std::memcpy(&level, pos + 2, 4);
    const uint16_t room =
        gCfg.roomSeq.empty() ? 0xffffu : gCfg.roomSeq[gCfg.roomCursor++ % gCfg.roomSeq.size()];
    Note(4380, FloatBits(pos[0]), FloatBits(pos[1]), static_cast<uint32_t>(level), static_cast<uint32_t>(kind),
         exact & 0xffu, room);
    return (NextRng() & 0xffff0000u) | room;
}

float *__cdecl FixedToPositionStandIn(float *out, const int32_t *fixed, int32_t level)
{
    Note(5000, static_cast<uint32_t>(fixed[0]), static_cast<uint32_t>(fixed[1]), static_cast<uint32_t>(level));
    out[0] = static_cast<float>(fixed[0]) / 65536.0f;
    out[1] = static_cast<float>(fixed[1]) / 65536.0f;
    out[2] = static_cast<float>(level) * 3.0f;
    return out;
}

void SetUpVtables()
{
    static bool done = false;
    if (done) return;
    done = true;

    Set(gObjVt, 1, &ObjAddRef);
    Set(gObjVt, 2, &ObjRelease);
    Set(gObjVt, 13, &ObjGetAttribute);
    Set(gObjVt, 33, &ObjGetFixedPosition);
    Set(gObjVt, 36, &ObjGetCategory);
    Set(gObjVt, 47, &ObjGetObjectId);
    Set(gObjVt, 61, &ObjGetObjectInfo);
    Set(gObjVt, 66, &ObjGetSlotCount);
    Set(gObjVt, 68, &ObjGetSlot);
    Set(gObjVt, 76, &ObjGetRoutingSlotOffset);
    Set(gObjVt, 82, &ObjGetSlotName);
    Set(gObjVt, 84, &ObjGetSlotFacing);
    Set(gObjVt, 98, &ObjObjectKind);
    Set(gObjVt, 188, &ObjIsAvailable);
    Set(gObjVt, 226, &ObjIsClosestTile);
    Set(gObjVt, 231, &ObjFindRoutingSlotIndex);
    Set(gObjVt, 250, &ObjGetRoutingSlotCount);
    Set(gObjVt, 251, &ObjGetRoutingSlot);
    Set(gObjVt, 348, &ObjCollectRoutingSlotLinks);

    Set(gSubjectVt, 47, &SubjGetObjectId);
    Set(gSubjectVt, 66, &SubjGetSlotCount);
    Set(gSubjectVt, 68, &SubjGetSlot);
    Set(gSubjectVt, 82, &SubjGetSlotName);
    Set(gSubjectVt, 98, &SubjObjectKind);
    Set(gSubjectVt, 104, &SubjForwardsPrimitives);
    Set(gSubjectVt, 309, &SubjIsKind8Wall);
    Set(gSubjectVt, 347, &SubjCollectNamedLinks);
    Set(gSubjectVt, 348, &SubjCollectRoutingSlotLinks);
    Set(gSubjectVt, 358, &SubjFindGroupSibling);

    Set(gRoutingSlotVt, 3, &RoutingAsSlot);
    Set(gRoutingSlotVt, 23, &RoutingNegatesRadius);
    Set(gRoutingSlotVt, 25, &RoutingIgnoresRadius);
    Set(gRoutingSlotVt, 42, &RoutingIsSeat);
    Set(gRoutingSlotVt, 43, &RoutingBit22);
    Set(gRoutingSlotVt, 44, &RoutingBit23);
    Set(gRoutingSlotVt, 45, &RoutingIsContainer);

    Set(gContainmentSlotVt, 3, &ContainmentAsSlot);
    Set(gSelectorVt, 28, &SelectorGetGuid);

    Set(gGlobalsVt, 26, &GlobalsGetObjectTable);
    Set(gTableVt, 29, &TableFindObject);
    Set(gWorldDbVt, 39, &WorldDbGetPartitions);
    Set(gPartitionsVt, 80, &PartitionsGetRoomAtPos);

    gGlobals.vt = gGlobalsVt;
    gTable.vt = gTableVt;
    gWorldDb.vt = gWorldDbVt;
    gPartitions.vt = gPartitionsVt;
}

// ---- RAII Harness ----

struct ImageCell {
    void **cell;
    void *saved;
    ImageCell(difftest::Context &ctx, uint32_t rva, void *value) : cell(ctx.image.At<void *>(rva)), saved(*cell)
    {
        *cell = value;
    }
    ~ImageCell() { *cell = saved; }
    ImageCell(const ImageCell &) = delete;
    ImageCell &operator=(const ImageCell &) = delete;
};

struct Harness {
    ImageCell worldDbCell;
    shape::StandIn fixedToPosition{0x7dcc00, &worldmath::FixedToPosition, &FixedToPositionStandIn};
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&CrtNew)};
    shape::CodePatch gameDelete{0x824624, shape::CodeOf(&CrtDelete)};

    explicit Harness(difftest::Context &ctx) : worldDbCell(ctx, 0x10cc45c, &gWorldDb)
    {
        SetUpVtables();
        gTrace.reserve(8192);
    }
    ~Harness()
    {
        gSlotLookup.clear();
        gCfg = WorldConfig{};
    }
};

// ---- Helper to create / destroy a clean heap cTSObject shell ----

struct TestObject {
    alignas(8) uint8_t storage[sizeof(cTSObject)];

    TestObject()
    {
        std::memset(storage, 0, sizeof(storage));
        void **vt = gSubjectVt;
        std::memcpy(storage, &vt, sizeof(vt));
        // Construct vectors in place at +0x2a8 and +0x2b4 (and point mContext at +0x40 to &gGlobals).
        ::new (storage + offsetof(cTSObject, mNamedEntries)) std::vector<TSObjectNamedEntry>();
        ::new (storage + offsetof(cTSObject, mNamedPairs)) std::vector<TSObjectNamedPair>();
        void *const ctxPtr = &gGlobals;
        std::memcpy(&Obj()->mContext, &ctxPtr, sizeof(ctxPtr));
    }
    ~TestObject()
    {
        void *const nullPtr = nullptr;
        std::memcpy(&Obj()->mContext, &nullPtr, sizeof(nullPtr));
        Obj()->mNamedEntries.~vector();
        Obj()->mNamedPairs.~vector();
    }
    TestObject(const TestObject &) = delete;
    TestObject &operator=(const TestObject &) = delete;

    cTSObject *Obj() { return reinterpret_cast<cTSObject *>(storage); }
};

// ---- Snapshot helpers for entries and pairs ----

struct EntrySnap {
    int16_t objectId = 0;
    uint16_t flags = 0;
    int32_t slotIndex = 0;
    std::string name;
    uint32_t offsetBits[3] = {};
    int32_t facing = 0;
    int16_t containmentSlot = 0;

    bool operator==(const EntrySnap &) const = default;
};

struct PairSnap {
    int32_t firstEntry = -1;
    int32_t secondEntry = -1;
    std::string first;
    std::string second;
    uint8_t isLinked = 0;

    bool operator==(const PairSnap &) const = default;
};

std::vector<EntrySnap> SnapshotEntries(const cTSObject &obj)
{
    std::vector<EntrySnap> out;
    out.reserve(obj.mNamedEntries.size());
    for (const auto &e : obj.mNamedEntries) {
        EntrySnap s;
        s.objectId = e.mObjectId;
        s.flags = e.mFlags;
        s.slotIndex = e.mSlotIndex;
        s.name = e.mName.mString;
        for (int k = 0; k < 3; ++k) s.offsetBits[k] = FloatBits(e.mOffset[k]);
        s.facing = e.mFacing;
        s.containmentSlot = e.mContainmentSlot;
        out.push_back(std::move(s));
    }
    return out;
}

std::vector<PairSnap> SnapshotPairs(const cTSObject &obj)
{
    std::vector<PairSnap> out;
    out.reserve(obj.mNamedPairs.size());
    for (const auto &p : obj.mNamedPairs) {
        PairSnap s;
        s.firstEntry = p.mFirstEntry;
        s.secondEntry = p.mSecondEntry;
        s.first = p.mFirst.mString;
        s.second = p.mSecond.mString;
        s.isLinked = p.mIsLinkedObject;
        out.push_back(std::move(s));
    }
    return out;
}

TSObjectNamedEntry MakeEntry(int16_t objId, int32_t slotIdx, const char *name, float x = 0.25f, float y = -0.5f,
                             float z = 0.0f, uint16_t flags = 0, int32_t facing = 0, int16_t cslot = 0)
{
    TSObjectNamedEntry e;
    e.mObjectId = objId;
    e.mFlags = flags;
    e.mSlotIndex = slotIdx;
    e.mName.mString = name;
    e.mOffset[0] = x;
    e.mOffset[1] = y;
    e.mOffset[2] = z;
    e.mFacing = facing;
    e.mContainmentSlot = cslot;
    return e;
}

TSObjectNamedPair MakePair(int32_t firstIdx, int32_t secondIdx, const char *first = "", const char *second = "",
                           uint8_t linked = 0)
{
    TSObjectNamedPair p;
    p.mFirstEntry = firstIdx;
    p.mSecondEntry = secondIdx;
    p.mFirst.mString = first;
    p.mSecond.mString = second;
    p.mIsLinkedObject = linked;
    return p;
}

FakeObject MakeFakeObject(uint32_t tag, int16_t objId, std::mt19937 &r)
{
    FakeObject o;
    o.vt = gObjVt;
    o.tag = tag;
    o.refs = 5;
    o.objectId = objId;
    o.available = (r() % 4) != 0;
    o.facingAttr = static_cast<uint16_t>(r() % 8);
    o.attrs[1] = o.facingAttr;
    o.level = static_cast<int16_t>(1 + (r() % 5));
    o.fixedPos[0] = static_cast<int32_t>((r() % 40) << 16 | (r() & 0xffff));
    o.fixedPos[1] = static_cast<int32_t>((r() % 40) << 16 | (r() & 0xffff));
    o.fixedPos[2] = 0;
    o.selector.vt = gSelectorVt;
    o.selector.id = tag;
    o.selector.guid = r();
    return o;
}

// Recording cIGZString subclass for testing virtual Erase/Append in OppositeDirectionName.
class RecordingRZString : public cRZString {
public:
    cRZString *Erase(uint32_t pos, uint32_t count) override
    {
        Note(6026, pos, count);
        return cRZString::Erase(pos, count);
    }
    cRZString *Append(const cIGZString &other) override
    {
        Note(6019, other.Strlen(), HashBytes(other.ToChar(), other.Strlen()));
        return cRZString::Append(other);
    }
};

} // namespace

// ---- 1. 0x5aaae0: TSObjectNamedEntry::TSObjectNamedEntry ----

DIFF_TEST(TSObject_NamedEntryConstruct, 0x5aaae0)
{
    using Fn = void *(__thiscall *)(void *);
    const Fn orig = ctx.Original<Fn>(0x5aaae0);
    std::mt19937 r(12001);

    for (uint32_t seed = 0; seed < 64; ++seed) {
        alignas(8) uint8_t bufA[sizeof(TSObjectNamedEntry)];
        alignas(8) uint8_t bufB[sizeof(TSObjectNamedEntry)];
        for (size_t i = 0; i < sizeof(bufA); ++i) {
            const uint8_t b = static_cast<uint8_t>(r() | 1u); // nonzero sentinel everywhere
            bufA[i] = b;
            bufB[i] = b;
        }
        uint8_t savedUntouched[16];
        std::memcpy(savedUntouched, bufA + 0x28, 16);

        void *retA = orig(bufA);
        void *retB = ::new (bufB) TSObjectNamedEntry();

        auto *a = reinterpret_cast<TSObjectNamedEntry *>(bufA);
        auto *b = reinterpret_cast<TSObjectNamedEntry *>(bufB);

        ++ctx.cases;
        const bool ok = (retA == bufA) && (retB == bufB) && (a->mObjectId == 0) && (b->mObjectId == 0) &&
                        (a->mFlags == 0) && (b->mFlags == 0) && (a->mSlotIndex == 0) && (b->mSlotIndex == 0) &&
                        (a->mContainmentSlot == 0) && (b->mContainmentSlot == 0) && (a->mName.mString == "") &&
                        (b->mName.mString == "") && (a->mName.mRefCount == 0) && (b->mName.mRefCount == 0) &&
                        (std::memcmp(bufA + 0x28, savedUntouched, 16) == 0) &&
                        (std::memcmp(bufB + 0x28, savedUntouched, 16) == 0);
        if (!ok) {
            ctx.Fail("TSObjectNamedEntry ctor seed %u mismatch (id %d/%d flags %u/%u slot %d/%d cslot %d/%d)", seed,
                     a->mObjectId, b->mObjectId, a->mFlags, b->mFlags, a->mSlotIndex, b->mSlotIndex,
                     a->mContainmentSlot, b->mContainmentSlot);
        }
        a->mName.~cRZString();
        b->mName.~cRZString();
    }
}

// ---- 2. 0x5aeb50: cTSObject::FindNamedEntryIndex ----

DIFF_TEST(TSObject_FindNamedEntryIndex, 0x5aeb50)
{
    using Fn = uint32_t(__thiscall *)(void *, const char *);
    Harness harness(ctx);
    const Fn orig = ctx.Original<Fn>(0x5aeb50);
    const Fn ours = Ours<Fn>(&cTSObject::FindNamedEntryIndex);

    constexpr const char *kPool[] = {
        "",
        "a",
        "door_n",
        "door_s",
        "DOOR_N",
        "fifteen_chars__",
        "sixteen_chars___",
        "a_very_long_heap_allocated_routing_slot_name_01",
        "a_very_long_heap_allocated_routing_slot_name_02",
        "#iopl1",
    };

    std::mt19937 r(12002);
    for (uint32_t seed = 0; seed < 300; ++seed) {
        TestObject a, b;
        const uint32_t count = seed < 10 ? seed : (r() % 8);
        for (uint32_t i = 0; i < count; ++i) {
            // Deliberately introduce duplicates to verify backward search returns the LAST matching index.
            const char *name = (seed % 3 == 0 && i > 0) ? kPool[2] : kPool[r() % std::size(kPool)];
            a.Obj()->mNamedEntries.push_back(MakeEntry(static_cast<int16_t>(i), static_cast<int32_t>(i), name));
            b.Obj()->mNamedEntries.push_back(MakeEntry(static_cast<int16_t>(i), static_cast<int32_t>(i), name));
        }

        const char *query = (seed % 4 == 0) ? kPool[2] : kPool[r() % std::size(kPool)];
        const int16_t ra = static_cast<int16_t>(orig(a.Obj(), query));
        const int16_t rb = static_cast<int16_t>(ours(b.Obj(), query));

        ++ctx.cases;
        if (ra != rb) {
            ctx.Fail("FindNamedEntryIndex seed %u query '%s' count %u: orig %d, ours %d", seed, query, count, ra, rb);
        }
    }
}

// ---- 3. 0x5adda0: cTSObject::FindContainmentSlotIndexByName ----

DIFF_TEST(TSObject_FindContainmentSlotIndexByName, 0x5adda0)
{
    using Fn = int32_t(__thiscall *)(void *, void *, const char *);
    Harness harness(ctx);
    const Fn orig = ctx.Original<Fn>(0x5adda0);
    const Fn ours = Ours<Fn>(&cTSObject::FindContainmentSlotIndexByName);

    constexpr const char *kNames[] = {
        "",
        "seat_a",
        "seat_b",
        "long_containment_slot_name_heap_01",
        "long_containment_slot_name_heap_02",
        "missing",
    };

    std::mt19937 r(12003);
    for (uint32_t seed = 0; seed < 300; ++seed) {
        TestObject a, b;
        FakeObject target = MakeFakeObject(50, 100, r);
        const bool nullObj = (seed % 15 == 0);
        const int32_t slotCount = (seed % 15 == 1) ? -1 : static_cast<int32_t>(r() % 6);
        target.containmentSlotCount = slotCount;

        std::vector<FakeContainmentSlot> slots(slotCount > 0 ? static_cast<size_t>(slotCount) : 0);
        target.containmentSlots.clear();
        gSlotLookup.clear();
        for (int32_t i = 0; i < slotCount; ++i) {
            slots[i].vt = gContainmentSlotVt;
            slots[i].base.vt = gSlotBaseVt;
            slots[i].id = 300u + static_cast<uint32_t>(i);
            slots[i].hasName = (r() % 3) != 0;
            slots[i].name = kNames[r() % (std::size(kNames) - 1)];
            RegisterContainmentSlot(slots[i]);
            target.containmentSlots.push_back((r() % 5 == 0) ? nullptr : &slots[i]);
        }

        const char *query = kNames[r() % std::size(kNames)];
        void *const argObj = nullObj ? nullptr : &target;

        gTrace.clear();
        gRng = seed + 1;
        const int32_t ra = orig(a.Obj(), argObj, query);
        const auto trA = gTrace;

        gTrace.clear();
        gRng = seed + 1;
        const int32_t rb = ours(b.Obj(), argObj, query);
        const auto trB = gTrace;

        ++ctx.cases;
        if (ra != rb || trA != trB) {
            ctx.Fail("FindContainmentSlotIndexByName seed %u: ret %d/%d trace %zu/%zu", seed, ra, rb, trA.size(),
                     trB.size());
        }
    }
}

// ---- 4. 0x5adca0: cTSObject::FindRoutingSlotIndex (slot 231) ----

DIFF_TEST(TSObject_FindRoutingSlotIndex, 0x5adca0)
{
    using Fn = uint32_t(__thiscall *)(void *, void *);
    Harness harness(ctx);
    const Fn orig = ctx.Original<Fn>(0x5adca0);
    const Fn ours = Ours<Fn>(&cTSObject::FindRoutingSlotIndex);

    constexpr const char *kNames[] = {"", "chair_0", "chair_1", "long_seat_slot_name_exceeding_sso_16"};
    std::mt19937 r(12004);

    for (uint32_t seed = 0; seed < 300; ++seed) {
        TestObject a, b;
        gSlotLookup.clear();

        FakeRoutingSlot rs;
        rs.vt = gRoutingSlotVt;
        rs.base.vt = gSlotBaseVt;
        rs.id = 101;
        rs.isSeat = (seed % 5 != 0);
        rs.isContainer = (seed % 4 != 0);
        rs.hasName0 = (seed % 3 != 0);
        rs.name0 = kNames[r() % std::size(kNames)];
        RegisterRoutingSlot(rs);

        const int32_t cCount = static_cast<int32_t>(r() % 5);
        std::vector<FakeContainmentSlot> cSlots(static_cast<size_t>(cCount));
        gCfg = WorldConfig{};
        gCfg.subjectContainmentCount = cCount;
        for (int32_t i = 0; i < cCount; ++i) {
            cSlots[i].vt = gContainmentSlotVt;
            cSlots[i].base.vt = gSlotBaseVt;
            cSlots[i].id = 400u + static_cast<uint32_t>(i);
            cSlots[i].hasName = (r() % 3 != 0);
            cSlots[i].name = kNames[r() % std::size(kNames)];
            RegisterContainmentSlot(cSlots[i]);
            gCfg.subjectContainmentSlots.push_back((r() % 5 == 0) ? nullptr : &cSlots[i]);
        }

        void *const argSlot = (seed % 11 == 0) ? nullptr : &rs;

        gTrace.clear();
        gRng = seed + 7;
        const int16_t ra = static_cast<int16_t>(orig(a.Obj(), argSlot));
        const auto trA = gTrace;

        gTrace.clear();
        gRng = seed + 7;
        const int16_t rb = static_cast<int16_t>(ours(b.Obj(), argSlot));
        const auto trB = gTrace;

        ++ctx.cases;
        if (ra != rb || trA != trB) {
            ctx.Fail("FindRoutingSlotIndex seed %u: ret %d/%d trace %zu/%zu", seed, ra, rb, trA.size(), trB.size());
        }
    }
}

// ---- 5. 0x5aed30: cTSObject::OppositeDirectionName ----

DIFF_TEST(TSObject_OppositeDirectionName, 0x5aed30)
{
    using Fn = uint32_t(__cdecl *)(const cRZString *, cRZString *);
    Harness harness(ctx);
    const Fn orig = ctx.Original<Fn>(0x5aed30);
    const Fn ours = reinterpret_cast<Fn>(&cTSObject::OppositeDirectionName);

    const std::vector<std::string> inputs = {
        // All 10 suffixes, bare / short / mixed-case / uppercase / long (>15 chars)
        "_n",
        "_N",
        "door_n",
        "Door_N",
        "very_long_portal_slot_prefix_exceeding_sso_n",
        "_s",
        "_S",
        "door_s",
        "DOOR_S",
        "very_long_portal_slot_prefix_exceeding_sso_S",
        "_e",
        "_E",
        "gate_e",
        "Gate_E",
        "very_long_portal_slot_prefix_exceeding_sso_e",
        "_w",
        "_W",
        "gate_w",
        "GATE_W",
        "very_long_portal_slot_prefix_exceeding_sso_W",
        "_nw",
        "_NW",
        "diag_nw",
        "Diag_Nw",
        "very_long_portal_slot_prefix_exceeding_sso_nw",
        "_se",
        "_SE",
        "diag_se",
        "DIAG_Se",
        "very_long_portal_slot_prefix_exceeding_sso_SE",
        "_ne",
        "_NE",
        "diag_ne",
        "Diag_nE",
        "very_long_portal_slot_prefix_exceeding_sso_ne",
        "_sw",
        "_SW",
        "diag_sw",
        "Diag_Sw",
        "very_long_portal_slot_prefix_exceeding_sso_SW",
        "_top",
        "_TOP",
        "stair_top",
        "Stair_Top",
        "very_long_staircase_portal_prefix_top",
        "_bottom",
        "_BOTTOM",
        "stair_bottom",
        "Stair_BoTtOm",
        "very_long_staircase_portal_prefix_BOTTOM",
        // Non-matching cases
        "",
        "a",
        "_",
        "_x",
        "door_north",
        "door_n1",
        "stair_top_",
        "stair_bottoms",
        "plain_routing_slot_without_direction_suffix",
    };

    const std::vector<std::string> preOut = {"", "old", "preexisting_long_heap_allocated_output_string"};

    for (const std::string &inText : inputs) {
        for (const std::string &initOut : preOut) {
            cRZString inA(inText), inB(inText);
            RecordingRZString outA, outB;
            outA.mString = initOut;
            outB.mString = initOut;

            gTrace.clear();
            const uint8_t ra = static_cast<uint8_t>(orig(&inA, &outA) & 0xffu);
            const auto trA = gTrace;

            gTrace.clear();
            const uint8_t rb = static_cast<uint8_t>(ours(&inB, &outB) & 0xffu);
            const auto trB = gTrace;

            ++ctx.cases;
            if (ra != rb || outA.mString != outB.mString || trA != trB) {
                ctx.Fail("OppositeDirectionName('%s', init='%s'): ret %u/%u out '%s'/'%s' trace %zu/%zu",
                         inText.c_str(), initOut.c_str(), ra, rb, outA.mString.c_str(), outB.mString.c_str(),
                         trA.size(), trB.size());
            }
        }
    }

    // Verify 0 leaked CRT blocks across repeated heap-allocating calls.
    {
        difftest::AllocationCounter counter;
        for (const std::string &inText : inputs) {
            cRZString in(inText), out("preexisting_heap_buffer_for_leak_check");
            (void)cTSObject::OppositeDirectionName(&in, &out);
        }
        ++ctx.cases;
        if (counter.Blocks() != 0) {
            ctx.Fail("OppositeDirectionName leaked %lld CRT block(s)", static_cast<long long>(counter.Blocks()));
        }
    }
}

// ---- 6. 0x5ae8d0: cTSObject::GetPortalIndex (slot 228) ----

DIFF_TEST(TSObject_GetPortalIndex, 0x5ae8d0)
{
    using Fn = uint32_t(__thiscall *)(void *, uint32_t, uint32_t);
    Harness harness(ctx);
    const Fn orig = ctx.Original<Fn>(0x5ae8d0);
    const Fn ours = Ours<Fn>(&cTSObject::GetPortalIndex);

    std::mt19937 r(12006);
    for (uint32_t seed = 0; seed < 400; ++seed) {
        TestObject a, b;
        gCfg = WorldConfig{};

        FakeObject o0 = MakeFakeObject(1, 10, r);
        FakeObject o1 = MakeFakeObject(2, -5, r); // negative int16_t id
        FakeObject o2 = MakeFakeObject(3, 25, r);
        o0.available = (seed % 5 != 0);
        o1.available = (seed % 4 != 0);
        o2.available = true;
        gCfg.tableObjects = {{10, &o0}, {-5, &o1}, {25, &o2}};

        gCfg.roomSeq = {0, 1, 7, 0xffff, 0x7fff, 0x8002};
        const bool initialized = (seed % 3 != 0);
        const bool placementUpdated = (seed % 2 == 0);
        a.Obj()->mInitialized = b.Obj()->mInitialized = initialized ? 1 : 0;
        a.Obj()->mPlacementUpdated = b.Obj()->mPlacementUpdated = placementUpdated ? 1 : 0;

        // Populate initial entries and rebuild entries, including negative slot indices & duplicates where 1st fails.
        const uint32_t entryCount = r() % 6;
        const int16_t ids[] = {10, -5, 25, 99};
        const int32_t slots[] = {-2, 0, 1, 3, 7};
        for (uint32_t i = 0; i < entryCount; ++i) {
            const auto e = MakeEntry(ids[r() % 4], slots[r() % 5], "e", static_cast<float>(static_cast<int32_t>(r() % 9) - 4) * 0.25f,
                                     static_cast<float>(static_cast<int32_t>(r() % 9) - 4) * 0.25f, 0.0f);
            a.Obj()->mNamedEntries.push_back(e);
            b.Obj()->mNamedEntries.push_back(e);
        }
        const uint32_t rebuildCount = r() % 5;
        for (uint32_t i = 0; i < rebuildCount; ++i) {
            gCfg.rebuildEntries.push_back(MakeEntry(ids[r() % 4], slots[r() % 5], "r", 0.5f, -0.5f, 0.0f));
        }

        // Widen objectId and portal with junk upper 16 bits to verify only low 16 bits are used (and portal sign-extended).
        const uint32_t argObjId = (r() & 0xffff0000u) | static_cast<uint16_t>(ids[r() % 4]);
        const uint32_t argPortal = (r() & 0xffff0000u) | static_cast<uint16_t>(slots[r() % 5]);

        gTrace.clear();
        gCfg.roomCursor = seed;
        gRng = seed + 13;
        const uint32_t ra = orig(a.Obj(), argObjId, argPortal);
        const auto trA = gTrace;

        gTrace.clear();
        gCfg.roomCursor = seed;
        gRng = seed + 13;
        const uint32_t rb = ours(b.Obj(), argObjId, argPortal);
        const auto trB = gTrace;

        ++ctx.cases;
        // When GetRoomAtPosition (tag 4380) ran, only the low 16 bits (int16_t room id) are defined; otherwise both
        // sides must return exact 32-bit 0xffffffff (-1).
        const bool calledPartitions = std::find(trA.begin(), trA.end(), 4380u) != trA.end();
        const bool match = calledPartitions ? ((ra & 0xffffu) == (rb & 0xffffu)) : (ra == 0xffffffffu && rb == 0xffffffffu);
        if (!match || trA != trB || SnapshotEntries(*a.Obj()) != SnapshotEntries(*b.Obj())) {
            ctx.Fail("GetPortalIndex seed %u: ret 0x%x/0x%x trace %zu/%zu", seed, ra, rb, trA.size(), trB.size());
        }
    }
}

// ---- 7. 0x5adfd0: cTSObject::FindNamedPairForRooms (slot 230) ----

DIFF_TEST(TSObject_FindNamedPairForRooms, 0x5adfd0)
{
    using Fn = uint32_t(__thiscall *)(void *, uint32_t, uint32_t, uint16_t *, uint16_t *, uint16_t *, uint16_t *);
    Harness harness(ctx);
    const Fn orig = ctx.Original<Fn>(0x5adfd0);
    const Fn ours = Ours<Fn>(&cTSObject::FindNamedPairForRooms);

    std::mt19937 r(12007);
    for (uint32_t seed = 0; seed < 500; ++seed) {
        TestObject a, b;
        gCfg = WorldConfig{};

        FakeObject o0 = MakeFakeObject(1, 11, r);
        FakeObject o1 = MakeFakeObject(2, 22, r);
        FakeObject o2 = MakeFakeObject(3, 33, r);
        o0.available = (seed % 6 != 0);
        o1.available = (seed % 7 != 0);
        o2.available = true;
        gCfg.tableObjects = {{11, &o0}, {22, &o1}, {33, &o2}};

        const uint16_t roomChoices[] = {1, 2, 3, 0xffff};
        gCfg.roomSeq.clear();
        for (int i = 0; i < 12; ++i) gCfg.roomSeq.push_back(roomChoices[r() % 4]);

        const uint32_t entryCount = r() % 6;
        const int16_t ids[] = {11, 22, 33, 99};
        for (uint32_t i = 0; i < entryCount; ++i) {
            const auto e = MakeEntry(ids[r() % 4], static_cast<int32_t>(i * 3 + 1), "p", 0.25f * i, -0.25f * i, 0.0f);
            a.Obj()->mNamedEntries.push_back(e);
            b.Obj()->mNamedEntries.push_back(e);
        }

        const uint32_t pairCount = r() % 6;
        for (uint32_t i = 0; i < pairCount; ++i) {
            const int32_t idxA = (r() % 5 == 0) ? -1 : static_cast<int32_t>(r() % (entryCount + 2));
            const int32_t idxB = (r() % 5 == 0) ? -1 : static_cast<int32_t>(r() % (entryCount + 2));
            a.Obj()->mNamedPairs.push_back(MakePair(idxA, idxB));
            b.Obj()->mNamedPairs.push_back(MakePair(idxA, idxB));
        }

        // Widen roomA and roomB with junk upper 16 bits.
        const uint32_t roomA = (r() & 0xffff0000u) | roomChoices[r() % 3];
        const uint32_t roomB = (r() & 0xffff0000u) | roomChoices[r() % 3];

        uint16_t outA[4] = {0xaaaa, 0xbbbb, 0xcccc, 0xdddd};
        uint16_t outB[4] = {0xaaaa, 0xbbbb, 0xcccc, 0xdddd};

        gTrace.clear();
        gCfg.roomCursor = 0;
        gRng = seed + 29;
        const uint8_t ra = static_cast<uint8_t>(orig(a.Obj(), roomA, roomB, &outA[0], &outA[1], &outA[2], &outA[3]) & 0xffu);
        const auto trA = gTrace;

        gTrace.clear();
        gCfg.roomCursor = 0;
        gRng = seed + 29;
        const uint8_t rb = static_cast<uint8_t>(ours(b.Obj(), roomA, roomB, &outB[0], &outB[1], &outB[2], &outB[3]) & 0xffu);
        const auto trB = gTrace;

        ++ctx.cases;
        if (ra != rb || std::memcmp(outA, outB, sizeof(outA)) != 0 || trA != trB) {
            ctx.Fail("FindNamedPairForRooms seed %u: ret %u/%u out (%u,%u,%u,%u)/(%u,%u,%u,%u) trace %zu/%zu", seed, ra,
                     rb, outA[0], outA[1], outA[2], outA[3], outB[0], outB[1], outB[2], outB[3], trA.size(), trB.size());
        }
    }
    // Explicit deterministic reverse-match case (firstRoom == roomB && secondRoom == roomA, distinct entries).
    {
        TestObject a, b;
        gCfg = WorldConfig{};
        FakeObject o0 = MakeFakeObject(1, 11, r);
        FakeObject o1 = MakeFakeObject(2, 22, r);
        o0.available = o1.available = true;
        gCfg.tableObjects = {{11, &o0}, {22, &o1}};
        gCfg.roomSeq = {2, 1};
        a.Obj()->mNamedEntries.push_back(MakeEntry(11, 3, "a"));
        a.Obj()->mNamedEntries.push_back(MakeEntry(22, 7, "b"));
        a.Obj()->mNamedPairs.push_back(MakePair(0, 1));
        b.Obj()->mNamedEntries.push_back(MakeEntry(11, 3, "a"));
        b.Obj()->mNamedEntries.push_back(MakeEntry(22, 7, "b"));
        b.Obj()->mNamedPairs.push_back(MakePair(0, 1));
        uint16_t outA[4] = {0xaaaa, 0xbbbb, 0xcccc, 0xdddd};
        uint16_t outB[4] = {0xaaaa, 0xbbbb, 0xcccc, 0xdddd};
        gTrace.clear();
        gCfg.roomCursor = 0;
        gRng = 999;
        const uint8_t ra = static_cast<uint8_t>(orig(a.Obj(), 0x12340001u, 0x56780002u, &outA[0], &outA[1], &outA[2], &outA[3]) & 0xffu);
        const auto trA = gTrace;
        gTrace.clear();
        gCfg.roomCursor = 0;
        gRng = 999;
        const uint8_t rb = static_cast<uint8_t>(ours(b.Obj(), 0x12340001u, 0x56780002u, &outB[0], &outB[1], &outB[2], &outB[3]) & 0xffu);
        const auto trB = gTrace;
        ++ctx.cases;
        if (ra != 1 || rb != 1 || outA[0] != 22 || outA[1] != 7 || outA[2] != 11 || outA[3] != 3 ||
            std::memcmp(outA, outB, sizeof(outA)) != 0 || trA != trB) {
            ctx.Fail("FindNamedPairForRooms deterministic reverse: ret %u/%u out (%u,%u,%u,%u)/(%u,%u,%u,%u)",
                     ra, rb, outA[0], outA[1], outA[2], outA[3], outB[0], outB[1], outB[2], outB[3]);
        }
    }
}

// ---- 8. 0x5ac9f0: cTSObject::CollectNamedLinks (slot 347) ----

DIFF_TEST(TSObject_CollectNamedLinks, 0x5ac9f0)
{
    using Fn = void(__thiscall *)(void *, void *);
    Harness harness(ctx);
    const Fn orig = ctx.Original<Fn>(0x5ac9f0);
    const Fn ours = Ours<Fn>(&cTSObject::CollectNamedLinks);

    // Subject's slot 13 (GetAttribute) returns 0 for IOPL target ids so CollectLinkedObjectPortal exits early after
    // checking attrs 0x5a and 0x5f (full IOPL behavior is tested exhaustively in TSObject_CollectLinkedObjectPortal).
    static auto subjGetAttr = [](void *, void *, uint32_t idx) -> uint32_t {
        Note(2013, idx);
        return (NextRng() & 0xffff0000u) | 0u;
    };
    Set(gSubjectVt, 13, static_cast<uint32_t(__fastcall *)(void *, void *, uint32_t)>(subjGetAttr));

    std::mt19937 r(12008);
    const int32_t kinds[] = {0, 2, 8, 10, 11, 12};

    for (uint32_t seed = 0; seed < 120; ++seed) {
        TestObject selfA, selfB, targetA, targetB;
        FakeObject sibling = MakeFakeObject(77, 77, r);
        const bool sameTarget = ((seed / 6) % 2 == 0);
        const bool hasSibling = ((seed / 12) % 2 == 0);

        gCfg = WorldConfig{};
        gCfg.subjectKind = kinds[seed % std::size(kinds)];
        gCfg.subjectSibling = hasSibling ? &sibling : nullptr;

        cTSObject *const tgtA = sameTarget ? selfA.Obj() : targetA.Obj();
        cTSObject *const tgtB = sameTarget ? selfB.Obj() : targetB.Obj();

        const int32_t refsBeforeA = sibling.refs;
        gTrace.clear();
        gRng = seed + 41;
        orig(selfA.Obj(), tgtA);
        const auto trA = gTrace;
        const int32_t refsAfterA = sibling.refs;

        sibling.refs = refsBeforeA;
        gTrace.clear();
        gRng = seed + 41;
        ours(selfB.Obj(), tgtB);
        const auto trB = gTrace;
        const int32_t refsAfterB = sibling.refs;

        ++ctx.cases;
        if (trA != trB || refsAfterA != refsBeforeA || refsAfterB != refsBeforeA) {
            ctx.Fail("CollectNamedLinks seed %u kind %d hasSib %d: trace %zu/%zu refs %d/%d (init %d)", seed,
                     gCfg.subjectKind, hasSibling ? 1 : 0, trA.size(), trB.size(), refsAfterA, refsAfterB, refsBeforeA);
        }
    }
}

// ---- 9. 0x5acfb0: cTSObject::CollectRoutingSlotLinks (slot 348) ----

DIFF_TEST(TSObject_CollectRoutingSlotLinks, 0x5acfb0)
{
    using Fn = void(__thiscall *)(void *, void *);
    Harness harness(ctx);
    const Fn orig = ctx.Original<Fn>(0x5acfb0);
    const Fn ours = Ours<Fn>(&cTSObject::CollectRoutingSlotLinks);

    constexpr const char *kSlotNames[] = {
        "Door_N",
        "Door_S",
        "Gate_E",
        "Gate_W",
        "Diag_NW",
        "Diag_SE",
        "Diag_NE",
        "Diag_SW",
        "Stair_Top",
        "Stair_Bottom",
        "Seat_Plain",
        "Long_Heap_Routing_Slot_Name_N",
        "Long_Heap_Routing_Slot_Name_S",
        "Long_Heap_Seat_Slot_No_Suffix",
    };

    std::mt19937 r(12009);
    for (uint32_t seed = 0; seed < 500; ++seed) {
        TestObject a, b;
        gCfg = WorldConfig{};
        gSlotLookup.clear();

        const bool initialized = (seed % 17 != 0);
        const bool nullSource = (seed % 23 == 0);
        a.Obj()->mInitialized = b.Obj()->mInitialized = initialized ? 1 : 0;

        // Pre-populate 0..2 entries to exercise duplicate detection & door closest-tile updates.
        const uint32_t preCount = seed % 3;
        for (uint32_t i = 0; i < preCount; ++i) {
            const auto e = MakeEntry(static_cast<int16_t>(50 + i), static_cast<int32_t>(i),
                                     i == 0 ? "door_n" : "seat_plain", 1.0f, 2.0f, 3.0f, 0x0303, 2, 4);
            a.Obj()->mNamedEntries.push_back(e);
            b.Obj()->mNamedEntries.push_back(e);
        }

        FakeObject src = MakeFakeObject(80, static_cast<int16_t>(100 + (seed % 50)), r);
        const int32_t kindPool[] = {0, 2, 7, 8, 9, 10, 11, 12, 13};
        // Pick a consistent kind most of the time, occasionally varying across repeated ObjectKind calls!
        const int32_t baseKind = kindPool[r() % std::size(kindPool)];
        for (int k = 0; k < 6; ++k) src.kindSeq[k] = (seed % 19 == 0) ? kindPool[r() % std::size(kindPool)] : baseKind;
        src.isClosestTile = (r() % 2 == 0);

        const int32_t rCount = (seed % 29 == 0) ? -1 : static_cast<int32_t>(r() % 7);
        src.routingSlotCount = rCount;
        std::vector<FakeRoutingSlot> rSlots(rCount > 0 ? static_cast<size_t>(rCount) : 0);
        for (int32_t i = 0; i < rCount; ++i) {
            auto &rs = rSlots[i];
            rs.vt = gRoutingSlotVt;
            rs.base.vt = gSlotBaseVt;
            rs.id = 500u + static_cast<uint32_t>(i);
            rs.isSeat = (r() % 2 == 0);
            rs.isContainer = (r() % 3 == 0);
            rs.bit22 = (r() % 2 == 0);
            rs.bit23 = (r() % 2 == 0);
            rs.negatesFirst = (r() % 2 == 0);
            rs.negatesSecond = (r() % 3 == 0) ? !rs.negatesFirst : rs.negatesFirst; // test both calls independently!
            rs.ignoresRadius = (r() % 2 == 0);
            rs.hasName0 = (r() % 6 != 0);
            rs.name0 = kSlotNames[r() % std::size(kSlotNames)];
            rs.hasName1 = (r() % 2 == 0);
            rs.name1 = kSlotNames[r() % std::size(kSlotNames)];
            rs.dirtyName1 = (r() % 2 == 0) ? "DIRTY_FALLBACK_LONG_TEXT" : "dirty";
            rs.facing = static_cast<int32_t>(r() % 25) - 12; // includes negative facings for signed % 8
            rs.offset[0] = static_cast<float>(static_cast<int32_t>(r() % 21) - 10) * 0.25f;
            rs.offset[1] = static_cast<float>(static_cast<int32_t>(r() % 21) - 10) * 0.25f;
            rs.offset[2] = static_cast<float>(static_cast<int32_t>(r() % 9) - 4) * 0.5f;
            RegisterRoutingSlot(rs);
            src.routingSlots.push_back((r() % 8 == 0) ? nullptr : &rs);
        }

        const int32_t cCount = static_cast<int32_t>(r() % 4);
        src.containmentSlotCount = cCount;
        std::vector<FakeContainmentSlot> cSlots(static_cast<size_t>(cCount));
        for (int32_t i = 0; i < cCount; ++i) {
            cSlots[i].vt = gContainmentSlotVt;
            cSlots[i].base.vt = gSlotBaseVt;
            cSlots[i].id = 600u + static_cast<uint32_t>(i);
            cSlots[i].hasName = true;
            // Lowercased slot name so containment match hits frequently!
            cSlots[i].name = (i == 0) ? "seat_plain" : "long_heap_seat_slot_no_suffix";
            RegisterContainmentSlot(cSlots[i]);
            src.containmentSlots.push_back(&cSlots[i]);
        }

        void *const argSrc = nullSource ? nullptr : &src;

        // Run original
        src.kindIdx = 0;
        for (auto &rs : rSlots) rs.negatesCalls = 0;
        gTrace.clear();
        gRng = seed + 53;
        orig(a.Obj(), argSrc);
        const auto trA = gTrace;

        // Run ours
        src.kindIdx = 0;
        for (auto &rs : rSlots) rs.negatesCalls = 0;
        gTrace.clear();
        gRng = seed + 53;
        ours(b.Obj(), argSrc);
        const auto trB = gTrace;

        ++ctx.cases;
        if (trA != trB || SnapshotEntries(*a.Obj()) != SnapshotEntries(*b.Obj()) ||
            SnapshotPairs(*a.Obj()) != SnapshotPairs(*b.Obj())) {
            ctx.Fail("CollectRoutingSlotLinks seed %u: entries %zu/%zu pairs %zu/%zu trace %zu/%zu", seed,
                     a.Obj()->mNamedEntries.size(), b.Obj()->mNamedEntries.size(), a.Obj()->mNamedPairs.size(),
                     b.Obj()->mNamedPairs.size(), trA.size(), trB.size());
        }
    }
}

// ---- 10. 0x5acab0: cTSObject::CollectLinkedObjectPortal ----

DIFF_TEST(TSObject_CollectLinkedObjectPortal, 0x5acab0)
{
    using Fn = void(__thiscall *)(void *, void *, uint32_t);
    Harness harness(ctx);
    const Fn orig = ctx.Original<Fn>(0x5acab0);
    const Fn ours = Ours<Fn>(&cTSObject::CollectLinkedObjectPortal);

    std::mt19937 r(12010);
    for (uint32_t seed = 0; seed < 400; ++seed) {
        TestObject a, b;
        gCfg = WorldConfig{};
        gSlotLookup.clear();

        // Pre-populate 0..2 entries so pair indexes aren't always 0/1.
        for (uint32_t i = 0; i < (seed % 3); ++i) {
            a.Obj()->mNamedEntries.push_back(MakeEntry(static_cast<int16_t>(i), 0, "pre"));
            b.Obj()->mNamedEntries.push_back(MakeEntry(static_cast<int16_t>(i), 0, "pre"));
        }

        const bool nullSource = (seed % 29 == 0);
        const bool isFirst = (seed % 2 == 0);
        // Widen bool with junk upper bytes (and non-1 nonzero low byte for true).
        const uint32_t widenedFlag = isFirst ? ((r() & 0xffffff00u) | (1u + (r() % 3))) : (r() & 0xffffff00u);

        FakeObject src = MakeFakeObject(90, 101, r);
        FakeObject tgt = MakeFakeObject(91, 202, r);
        tgt.selector.guid = (r() << 16) | (r() & 0xffffu);

        const int16_t targetId = (seed % 11 == 0) ? 0 : (seed % 13 == 0 ? static_cast<int16_t>(-42) : 202);
        const bool targetInTable = (seed % 9 != 0);
        if (targetInTable && targetId != 0) {
            gCfg.tableObjects.push_back({static_cast<int32_t>(targetId), &tgt});
        }

        // Source & target routing slots
        FakeRoutingSlot srcRs, tgtRs;
        srcRs.vt = tgtRs.vt = gRoutingSlotVt;
        srcRs.base.vt = tgtRs.base.vt = gSlotBaseVt;
        srcRs.id = 701;
        tgtRs.id = 702;
        srcRs.negatesFirst = (r() % 2 == 0);
        srcRs.negatesSecond = (r() % 2 == 0);
        srcRs.isContainer = (r() % 2 == 0);
        tgtRs.isContainer = (r() % 2 == 0);
        srcRs.facing = static_cast<int32_t>(r() % 21) - 10;
        tgtRs.facing = static_cast<int32_t>(r() % 21) - 10;
        srcRs.offset[0] = 1.25f;
        srcRs.offset[1] = -2.5f;
        srcRs.offset[2] = 0.75f;
        tgtRs.offset[0] = -0.5f;
        tgtRs.offset[1] = 3.0f;
        tgtRs.offset[2] = 1.5f;
        RegisterRoutingSlot(srcRs);
        RegisterRoutingSlot(tgtRs);

        src.findRoutingSlotReturn = static_cast<int16_t>(1 + (r() % 4));
        tgt.findRoutingSlotReturn = static_cast<int16_t>(1 + (r() % 4));

        const uint32_t slotMode = r() % 6;
        // Narrowing (ORIGINAL-BUG 0x5acecb): never set sourceSlot == nullptr while targetSlot != nullptr.
        const bool hasSrcSlot = (slotMode != 0);
        const bool hasTgtSlot = (slotMode != 0 && slotMode != 1);

        src.routingSlotCount = 3;
        src.routingSlots = {hasSrcSlot ? &srcRs : nullptr, hasSrcSlot ? &srcRs : nullptr, nullptr};
        tgt.routingSlotCount = 3;
        tgt.routingSlots = {hasTgtSlot ? &tgtRs : nullptr, hasTgtSlot ? &tgtRs : nullptr, nullptr};

        const int16_t srcSlotIdx = (seed % 17 == 0) ? -1 : ((seed % 19 == 0) ? 3 : static_cast<int16_t>(r() % 2));
        const int16_t tgtSlotIdx = (seed % 23 == 0) ? -1 : ((seed % 27 == 0) ? 3 : static_cast<int16_t>(r() % 2));

        const uint16_t guidHigh = static_cast<uint16_t>(tgt.selector.guid >> 16) ^ ((seed % 15 == 0) ? 1u : 0u);
        const uint16_t guidLow = static_cast<uint16_t>(tgt.selector.guid & 0xffffu) ^ ((seed % 16 == 0) ? 1u : 0u);

        const uint32_t baseAttr = isFirst ? 0x58u : 0x5du;
        src.attrs[baseAttr + 0] = static_cast<uint16_t>(srcSlotIdx);
        src.attrs[baseAttr + 1] = static_cast<uint16_t>(tgtSlotIdx);
        src.attrs[baseAttr + 2] = static_cast<uint16_t>(targetId);
        src.attrs[baseAttr + 3] = guidLow;
        src.attrs[baseAttr + 4] = guidHigh;

        void *const argSrc = nullSource ? nullptr : &src;
        const int32_t refsInit = tgt.refs;

        srcRs.negatesCalls = tgtRs.negatesCalls = 0;
        gTrace.clear();
        gRng = seed + 67;
        orig(a.Obj(), argSrc, widenedFlag);
        const auto trA = gTrace;
        const int32_t refsAfterA = tgt.refs;

        tgt.refs = refsInit;
        srcRs.negatesCalls = tgtRs.negatesCalls = 0;
        gTrace.clear();
        gRng = seed + 67;
        ours(b.Obj(), argSrc, widenedFlag);
        const auto trB = gTrace;
        const int32_t refsAfterB = tgt.refs;

        ++ctx.cases;
        if (trA != trB || refsAfterA != refsInit || refsAfterB != refsInit ||
            SnapshotEntries(*a.Obj()) != SnapshotEntries(*b.Obj()) ||
            SnapshotPairs(*a.Obj()) != SnapshotPairs(*b.Obj())) {
            ctx.Fail("CollectLinkedObjectPortal seed %u isFirst %d: entries %zu/%zu pairs %zu/%zu trace %zu/%zu refs %d/%d",
                     seed, isFirst ? 1 : 0, a.Obj()->mNamedEntries.size(), b.Obj()->mNamedEntries.size(),
                     a.Obj()->mNamedPairs.size(), b.Obj()->mNamedPairs.size(), trA.size(), trB.size(), refsAfterA,
                     refsAfterB);
        }
    }
}

// ---- 11. 0x5ae550: cTSObject::AppendRoomPortalLinks (slot 349) ----

DIFF_TEST(TSObject_AppendRoomPortalLinks, 0x5ae550)
{
    using Fn = void(__thiscall *)(void *, std::vector<TSRoomPortalLink> *, uint32_t);
    Harness harness(ctx);
    const Fn orig = ctx.Original<Fn>(0x5ae550);
    const Fn ours = Ours<Fn>(&cTSObject::AppendRoomPortalLinks);

    std::mt19937 r(12011);
    const int32_t kinds[] = {0, 8, 10, 12};

    for (uint32_t seed = 0; seed < 400; ++seed) {
        TestObject a, b;
        gCfg = WorldConfig{};

        FakeObject o0 = MakeFakeObject(1, 10, r);
        FakeObject o1 = MakeFakeObject(2, 20, r);
        FakeObject o2 = MakeFakeObject(3, -3, r);
        o0.available = (seed % 7 != 0);
        o1.available = (seed % 8 != 0);
        o2.available = true;
        gCfg.tableObjects = {{10, &o0}, {20, &o1}, {-3, &o2}};

        gCfg.subjectKind = kinds[seed % std::size(kinds)];
        gCfg.subjectIsKind8Wall = ((seed / 4) % 2 == 0);
        gCfg.subjectForwardsPrimitives = ((seed / 8) % 2 == 0);
        gCfg.subjectObjectId = (seed % 5 == 0) ? static_cast<int16_t>(-17) : static_cast<int16_t>(300 + (seed % 50));

        // Include negative signed int16_t rooms (e.g. 0x8003) and 0xffff (kNoRoom) to verify sign-extension and filtering.
        const uint16_t roomPool[] = {1, 2, 3, 0xffff, 0x8003};
        for (int i = 0; i < 16; ++i) gCfg.roomSeq.push_back(roomPool[r() % std::size(roomPool)]);

        a.Obj()->mInitialized = b.Obj()->mInitialized = (seed % 3 != 0) ? 1 : 0;
        a.Obj()->mPlacementUpdated = b.Obj()->mPlacementUpdated = (seed % 2 == 0) ? 1 : 0;

        const int16_t ids[] = {10, 20, -3, 99};
        const uint32_t eCount = r() % 6;
        for (uint32_t i = 0; i < eCount; ++i) {
            const auto e = MakeEntry(ids[r() % 4], static_cast<int32_t>(i * 2 + 1), "e", 0.5f, -0.5f, 0.0f);
            a.Obj()->mNamedEntries.push_back(e);
            b.Obj()->mNamedEntries.push_back(e);
        }
        const uint32_t pCount = r() % 6;
        for (uint32_t i = 0; i < pCount; ++i) {
            const int32_t idxA = (r() % 5 == 0) ? -1 : static_cast<int32_t>(r() % (eCount + 2));
            const int32_t idxB = (r() % 5 == 0) ? -1 : static_cast<int32_t>(r() % (eCount + 2));
            a.Obj()->mNamedPairs.push_back(MakePair(idxA, idxB));
            b.Obj()->mNamedPairs.push_back(MakePair(idxA, idxB));
        }

        // Also provide rebuild entries/pairs for when RebuildNamedLinks clears & refills.
        gCfg.rebuildEntries.push_back(MakeEntry(10, 1, "a", 0.25f, 0.25f, 0.0f));
        gCfg.rebuildEntries.push_back(MakeEntry(20, 2, "b", -0.25f, 0.25f, 0.0f));
        gCfg.rebuildPairs.push_back(MakePair(0, 1, "a", "b"));

        std::vector<TSRoomPortalLink> outA, outB;
        const uint32_t ownerArg = (r() & 0xffff0000u) | (r() & 0xffffu);

        gTrace.clear();
        gCfg.roomCursor = 0;
        gRng = seed + 89;
        orig(a.Obj(), &outA, ownerArg);
        const auto trA = gTrace;

        gTrace.clear();
        gCfg.roomCursor = 0;
        gRng = seed + 89;
        ours(b.Obj(), &outB, ownerArg);
        const auto trB = gTrace;

        ++ctx.cases;
        bool linksMatch = (outA.size() == outB.size());
        for (size_t i = 0; linksMatch && i < outA.size(); ++i) {
            // Compare all 30 defined bytes (+0x00..+0x1d); trailing 2-byte padding (+0x1e..+0x1f) is uninitialized in orig.
            if (std::memcmp(&outA[i], &outB[i], 30) != 0) linksMatch = false;
        }
        if (!linksMatch || trA != trB) {
            ctx.Fail("AppendRoomPortalLinks seed %u: count %zu/%zu trace %zu/%zu", seed, outA.size(), outB.size(),
                     trA.size(), trB.size());
        }
    }
}

// ---- 12. Populated 4-way lifetime, reallocation & zero-leak test ----

DIFF_TEST(TSObject_Slice12LifetimeAndRealloc, 0x5acfb0)
{
    using CollectFn = void(__thiscall *)(void *, void *);
    using LinkFn = void(__thiscall *)(void *, void *, uint32_t);
    using RebuildFn = void(__thiscall *)(void *);
    using PortalFn = void(__thiscall *)(void *, std::vector<TSRoomPortalLink> *, uint32_t);
    Harness harness(ctx);

    const CollectFn origCollect = ctx.Original<CollectFn>(0x5acfb0);
    const CollectFn oursCollect = Ours<CollectFn>(&cTSObject::CollectRoutingSlotLinks);
    const LinkFn origLink = ctx.Original<LinkFn>(0x5acab0);
    const LinkFn oursLink = Ours<LinkFn>(&cTSObject::CollectLinkedObjectPortal);
    const RebuildFn origRebuild = ctx.Original<RebuildFn>(0x5aec30);
    const RebuildFn oursRebuild = Ours<RebuildFn>(&cTSObject::RebuildNamedLinks);
    const PortalFn origPortal = ctx.Original<PortalFn>(0x5ae550);
    const PortalFn oursPortal = Ours<PortalFn>(&cTSObject::AppendRoomPortalLinks);

    std::mt19937 r(12012);
    // Build a rich source object with 12 routing slots (triggering multiple vector reallocations + heap-allocated >15-char strings).
    FakeObject src = MakeFakeObject(1, 55, r);
    FakeObject tgt = MakeFakeObject(2, 66, r);
    src.available = tgt.available = true;
    tgt.selector.guid = 0x12345678u;
    gCfg = WorldConfig{};
    gCfg.tableObjects = {{55, &src}, {66, &tgt}};
    gCfg.roomSeq = {1, 2, 3, 4};

    const char *longNames[12] = {
        "long_heap_door_routing_01_n",    "long_heap_door_routing_01_s",
        "long_heap_door_routing_02_e",    "long_heap_door_routing_02_w",
        "long_heap_door_routing_03_nw",   "long_heap_door_routing_03_se",
        "long_heap_door_routing_04_ne",   "long_heap_door_routing_04_sw",
        "long_heap_stair_routing_05_top", "long_heap_stair_routing_05_bottom",
        "long_heap_seat_routing_06_a",    "long_heap_seat_routing_06_b",
    };

    std::vector<FakeRoutingSlot> rSlots(12);
    gSlotLookup.clear();
    src.routingSlotCount = 12;
    src.kindSeq[0] = src.kindSeq[1] = src.kindSeq[2] = src.kindSeq[3] = src.kindSeq[4] = src.kindSeq[5] = 8;
    for (int i = 0; i < 12; ++i) {
        auto &rs = rSlots[i];
        rs.vt = gRoutingSlotVt;
        rs.base.vt = gSlotBaseVt;
        rs.id = 800u + static_cast<uint32_t>(i);
        rs.isSeat = (i >= 10);
        rs.hasName0 = true;
        rs.name0 = longNames[i];
        rs.hasName1 = (i >= 10);
        rs.name1 = "long_heap_linked_seat_partner_name";
        rs.facing = i % 8;
        RegisterRoutingSlot(rs);
        src.routingSlots.push_back(&rs);
    }

    FakeRoutingSlot tgtSlot;
    tgtSlot.vt = gRoutingSlotVt;
    tgtSlot.base.vt = gSlotBaseVt;
    tgtSlot.id = 900;
    tgtSlot.facing = 3;
    RegisterRoutingSlot(tgtSlot);
    tgt.routingSlotCount = 1;
    tgt.routingSlots = {&tgtSlot};

    // Configure both #IOPL1 and #IOPL2 (remember "#IOPL1 linked object" is 20 chars -> heap-allocated std::string!).
    for (int link = 0; link < 2; ++link) {
        const uint32_t base = (link == 0) ? 0x58u : 0x5du;
        src.attrs[base + 0] = static_cast<uint16_t>(link);
        src.attrs[base + 1] = 0;
        src.attrs[base + 2] = 66;
        src.attrs[base + 3] = 0x5678u;
        src.attrs[base + 4] = 0x1234u;
    }

    // 4-way cross-lifetime test: (orig/ours populate) x (orig/ours clear via RebuildNamedLinks / dtor) with zero leaked blocks.
    TSRoomPortalLink baselineLinks[64]{};
    size_t baselineLinkCount = 0;
    bool haveBaselineLinks = false;
    for (int producer = 0; producer < 2; ++producer) {
        for (int cleaner = 0; cleaner < 2; ++cleaner) {
            bool linksDiverged = false;
            size_t gotLinkCount = 0;
            bool badSizes = false;
            size_t gotEntries = 0, gotPairs = 0;
            bool notCleared = false;
            int64_t leakedBlocks = 0;
            {
                difftest::AllocationCounter counter;
                {
                    TestObject obj;
                    obj.Obj()->mInitialized = 1;
                    obj.Obj()->mPlacementUpdated = 0;
                    src.kindIdx = 0;
                    for (auto &rs : rSlots) rs.negatesCalls = 0;

                    if (producer == 0) {
                        origCollect(obj.Obj(), &src);
                        origLink(obj.Obj(), &src, 1);
                        origLink(obj.Obj(), &src, 0);
                    } else {
                        oursCollect(obj.Obj(), &src);
                        oursLink(obj.Obj(), &src, 1);
                        oursLink(obj.Obj(), &src, 0);
                    }

                    // Confirm growth actually happened (12 + 4 = 16 entries, 12 + 2 = 14 pairs).
                    gotEntries = obj.Obj()->mNamedEntries.size();
                    gotPairs = obj.Obj()->mNamedPairs.size();
                    if (gotEntries != 16 || gotPairs != 14) badSizes = true;

                    // AppendRoomPortalLinks on a fresh vector growing from 0 -> 4+ edges (triggers CRT vector reallocation).
                    std::vector<TSRoomPortalLink> links;
                    gCfg.roomCursor = 0;
                    if (producer == 0)
                        origPortal(obj.Obj(), &links, 42);
                    else
                        oursPortal(obj.Obj(), &links, 42);

                    gotLinkCount = links.size();
                    if (gotLinkCount > 64) {
                        linksDiverged = true;
                    } else if (!haveBaselineLinks) {
                        baselineLinkCount = gotLinkCount;
                        for (size_t k = 0; k < baselineLinkCount; ++k) {
                            baselineLinks[k] = links[k];
                            baselineLinks[k].mPad = 0;
                        }
                        haveBaselineLinks = true;
                    } else if (gotLinkCount != baselineLinkCount) {
                        linksDiverged = true;
                    } else {
                        for (size_t k = 0; k < baselineLinkCount; ++k) {
                            TSRoomPortalLink cur = links[k];
                            cur.mPad = 0;
                            if (std::memcmp(&cur, &baselineLinks[k], offsetof(TSRoomPortalLink, mPad)) != 0) {
                                linksDiverged = true;
                                break;
                            }
                        }
                    }

                    // Cross-clear via RebuildNamedLinks (with empty rebuild entries/pairs) to exercise original vs our
                    // vector/string element destruction before ~TestObject frees the buffers.
                    obj.Obj()->mPlacementUpdated = 1;
                    if (cleaner == 0)
                        origRebuild(obj.Obj());
                    else
                        oursRebuild(obj.Obj());

                    if (!obj.Obj()->mNamedEntries.empty() || !obj.Obj()->mNamedPairs.empty()) notCleared = true;
                }
                leakedBlocks = counter.Blocks();
            }
            ++ctx.cases;
            if (badSizes) {
                ctx.Fail("Lifetime combo (%d,%d): unexpected sizes %zu / %zu", producer, cleaner, gotEntries, gotPairs);
            }
            if (linksDiverged) {
                ctx.Fail("Lifetime combo (%d,%d): AppendRoomPortalLinks output diverged (size %zu vs %zu)", producer,
                         cleaner, gotLinkCount, baselineLinkCount);
            }
            if (notCleared) {
                ctx.Fail("Lifetime combo (%d,%d): RebuildNamedLinks did not clear vectors", producer, cleaner);
            }
            if (leakedBlocks != 0) {
                ctx.Fail("Lifetime combo (%d,%d) leaked %lld CRT block(s)", producer, cleaner,
                         static_cast<long long>(leakedBlocks));
            }
        }
    }
}
