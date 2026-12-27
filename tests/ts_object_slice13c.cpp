// Differential and lifetime tests for cTSObject Slice 13c (src/ts/cTSObjectSlice13c.cpp, lane 261221a):
//   - AddRouteObstacles (slot 356, 0x5aad40)
//   - AddRouteObstaclesImpl (0x5aad70)
//   - GetNamedEntryWorldFacing (0x5adf10)
//   - PortalBlockedCallback (0x5af7c0)
//   - PortalClosedCallback (0x5af6b0)
//
// Allocator boundaries:
// - Local vectors in AddRouteObstaclesImpl (ResolvedEntry, PortalEndpoint) use CRT std::allocator (0x5aa7c0/0x5aa610/
//   0x824624). We patch 0x824632 / 0x824624 to host operator new / delete so both sides share one counted heap and
//   verify AllocationCounter::Blocks() == 0 across populated runs (including >4KB big-block vector growth).
// - Footprint RectBuffer in AddRouteObstaclesImpl uses GZServiceAllocator (freed via FreeThroughAllocatorService
//   0x197100), exercised through svcfx::AllocatorScope + AppendFootprintRect in our CollectFootprintRects stand-in.
//
// Narrowings (docs/verification.md):
// - Void functions AddRouteObstacles (0x5aad40) and AddRouteObstaclesImpl (0x5aad70) do not compare eax (callers ignore
//   eax); bool functions GetNamedEntryWorldFacing (0x5adf10), PortalBlockedCallback (0x5af7c0), and PortalClosedCallback
//   (0x5af6b0) compare al only.
// - cITSRouteManager::AddPortal arg 9 and AddLink arg 17 (isRank2 bool) compare the low byte only, because the original
//   writes only the low byte of the stack slot (`sete byte ptr [ebp - 0x6c]`) and pushes the dword (`cTSRouteManager`
//   reads only the bool byte).
// - cITSRouteManager::AddLink int16_t args (objectId, startGroup, startSubId, endGroup, endSubId) and
//   cTSObject::GetPortalIndex args in PortalBlockedCallback compare the low 16 bits (matching the callees' 16-bit reads).
// - Callback function pointers passed to AddPortal / AddLink are normalized: image RVA 0x5af7c0 / host
//   &cTSObject::PortalBlockedCallback -> kBlockedCbMarker, image RVA 0x5af6b0 / host &cTSObject::PortalClosedCallback
//   -> kClosedCbMarker, null -> 0.
// - Footprint rectangles and coordinates are finite numbers (reachable game states; no NaNs).
#include "code_patch.h"
#include "vt_pairs.h"
#include "difftest.h"
#include "free_recorder.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "hook/hooks.h"
#include "sg/FootprintRects.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectFootprint.h"
#include "world/ObjectPlacementRules.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <new>
#include <random>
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

uint32_t FloatBits(float f)
{
    uint32_t bits = 0;
    std::memcpy(&bits, &f, 4);
    return bits;
}

constexpr uint32_t kBlockedCbMarker = 0x70010001u;
constexpr uint32_t kClosedCbMarker = 0x70020002u;

// ---- Call trace ----

std::vector<uint32_t> gTrace;

template <typename... Args> void Note(uint32_t tag, Args... args)
{
    difftest::NotCounted nc;
    gTrace.push_back(tag);
    (gTrace.push_back(static_cast<uint32_t>(args)), ...);
}

// ---- CRT new/delete bridge ----

void *__cdecl CrtNew(size_t n) { return ::operator new(n); }
void __cdecl CrtDelete(void *p) { ::operator delete(p); }

// ---- Fake objects & interfaces ----

struct FakeFuncTable {
    void **vt = nullptr;
    uint32_t tag = 0;
    uint32_t falseTreeId = 0;
};

struct FakeTreeOwner {
    uint32_t tag = 0;
};

struct FakeObject {
    void **vt = nullptr;
    uint32_t tag = 0;
    int32_t refs = 1;
    uint16_t objectId = 0;
    uint32_t available = 1;
    uint32_t pendingRouteWait = 0;
    uint32_t isRoutingContainer = 0;
    int32_t kindSeq[8] = {8, 8, 8, 8, 8, 8, 8, 8};
    uint32_t kindCursor = 0;
    int16_t category = 1;
    int32_t facingNotch = 0;
    float defKeyPos[3] = {0.0f, 0.0f, 0.0f};
    uint32_t entryTree0f = 1;
    uint32_t hasFalseTree0f = 0;
    uint16_t attrs[0x72] = {};
    uint32_t attrNoise = 0;
    int16_t arg0 = 0;
    uint8_t notifyEventRet = 0;
    uint32_t portalIndexBase = 0;
    uint8_t runTreeRet = 0;
    FakeFuncTable funcTable;
    FakeTreeOwner treeOwner;
    FakeObject *sibling = nullptr;
    FootprintCache footprint = {};
};

struct FakeGlobals {
    void **vt = nullptr;
};

struct FakeObjectTable {
    void **vt = nullptr;
};

struct FakeRouteManager {
    void **vt = nullptr;
    uint32_t active = 1;
    uint32_t nextPortalId = 100;
    std::vector<uint32_t> portalIdSeq;
    uint32_t portalIdCursor = 0;
};

void *gObjVt[364];
void *gSubjectVt[364];
void *gFuncTableVt[16];
void *gGlobalsVt[32];
void *gTableVt[36];
void *gRouteMgrVt[44];

FakeGlobals gGlobals;
FakeObjectTable gTable;
FakeRouteManager gRouteMgr;

void *gOrigBlockedCb = nullptr;
void *gOrigClosedCb = nullptr;

uint32_t NormalizeCallback(uint32_t ptr)
{
    if (ptr == 0) return 0;
    if (ptr == reinterpret_cast<uint32_t>(gOrigBlockedCb) ||
        ptr == reinterpret_cast<uint32_t>(reinterpret_cast<void *>(&cTSObject::PortalBlockedCallback))) {
        return kBlockedCbMarker;
    }
    if (ptr == reinterpret_cast<uint32_t>(gOrigClosedCb) ||
        ptr == reinterpret_cast<uint32_t>(reinterpret_cast<void *>(&cTSObject::PortalClosedCallback))) {
        return kClosedCbMarker;
    }
    return ptr;
}

struct WorldState {
    std::vector<std::pair<int32_t, FakeObject *>> tableObjects;

    // Subject (cTSObject under test) virtual overrides:
    int32_t subjectRefs = 1;
    uint16_t subjectObjectId = 10;
    uint32_t subjectAvailable = 1;
    uint32_t subjectPendingRouteWait = 0;
    int32_t subjectKindRank = 0;
    int32_t subjectKindSeq[8] = {8, 8, 8, 8, 8, 8, 8, 8};
    uint32_t subjectKindCursor = 0;
    int16_t subjectCategorySeq[16] = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
    uint32_t subjectCategoryCursor = 0;
    int32_t subjectFacingNotch = 0;
    float subjectDefKey[3] = {2.0f, 3.0f, 0.0f};
    uint8_t subjectNotifyEventRet = 0;
    int16_t subjectArg0 = 0;
    void *subjectSibling = nullptr; // FakeObject* or subject itself
    FootprintCache subjectFootprint = {};

    // Stand-in behaviors for RebuildNamedLinks / GetNamedEntryWorldPosition / CollectFootprintRects:
    struct PosAnswer {
        bool ok = false;
        nTSWorld::WorldPoint pos = {-1.0f, -1.0f, 0};
    };
    std::vector<PosAnswer> entryPositions;
    uint32_t entryPosCursor = 0;

    bool layer0Ok = false;
    std::vector<std::array<float, 4>> layer0Rects;
    bool layer2Ok = false;
    std::vector<std::array<float, 4>> layer2Rects;
} gState;

void *gSubjectPtr = nullptr;

uint32_t TagOfObj(void *p)
{
    if (!p) return 0;
    if (p == gSubjectPtr) return 9999u;
    return static_cast<FakeObject *>(p)->tag;
}

// ---- FakeObject vtable (gObjVt) ----

uint32_t __fastcall ObjAddRef(void *self, void *)
{
    auto *o = static_cast<FakeObject *>(self);
    ++o->refs;
    Note(101, o->tag, o->refs);
    return static_cast<uint32_t>(o->refs);
}

uint32_t __fastcall ObjRelease(void *self, void *)
{
    auto *o = static_cast<FakeObject *>(self);
    --o->refs;
    Note(102, o->tag, o->refs);
    return static_cast<uint32_t>(o->refs);
}

uint32_t __fastcall ObjGetAttribute(void *self, void *, uint32_t index)
{
    auto *o = static_cast<FakeObject *>(self);
    Note(113, o->tag, index);
    const uint16_t val = (index < 0x72) ? o->attrs[index] : 0;
    return (o->attrNoise & 0xffff0000u) | val;
}

uint32_t __fastcall ObjGetCategory(void *self, void *)
{
    auto *o = static_cast<FakeObject *>(self);
    Note(136, o->tag);
    return (o->attrNoise & 0xffff0000u) | static_cast<uint16_t>(o->category);
}

void *__fastcall ObjGetDefinitionKey(void *self, void *, float *out)
{
    auto *o = static_cast<FakeObject *>(self);
    Note(142, o->tag);
    out[0] = o->defKeyPos[0];
    out[1] = o->defKeyPos[1];
    out[2] = o->defKeyPos[2];
    return out;
}

int32_t __fastcall ObjGetFacingNotch(void *self, void *)
{
    auto *o = static_cast<FakeObject *>(self);
    Note(143, o->tag);
    return o->facingNotch;
}

uint32_t __fastcall ObjGetObjectId(void *self, void *)
{
    auto *o = static_cast<FakeObject *>(self);
    Note(147, o->tag);
    return (o->attrNoise & 0xffff0000u) | o->objectId;
}

void *__fastcall ObjGetFootprintRects(void *self, void *, const float *pos, const int32_t *facing)
{
    auto *o = static_cast<FakeObject *>(self);
    Note(165, o->tag, FloatBits(pos[0]), FloatBits(pos[1]), FloatBits(pos[2]), *facing);
    return &o->footprint;
}

void *__fastcall ObjGetTreeOwner(void *self, void *)
{
    auto *o = static_cast<FakeObject *>(self);
    Note(189, o->tag);
    return &o->treeOwner;
}

void *__fastcall ObjGetFunctionTable(void *self, void *)
{
    auto *o = static_cast<FakeObject *>(self);
    Note(191, o->tag);
    return &o->funcTable;
}

uint32_t __fastcall ObjGetEntryTreeId(void *self, void *, uint32_t entry)
{
    auto *o = static_cast<FakeObject *>(self);
    Note(193, o->tag, entry);
    return o->entryTree0f;
}

int32_t __fastcall ObjObjectKind(void *self, void *)
{
    auto *o = static_cast<FakeObject *>(self);
    const int32_t k = o->kindSeq[o->kindCursor < 8 ? o->kindCursor++ : 7];
    Note(198, o->tag, k);
    return k;
}

uint32_t __fastcall ObjIsAvailable(void *self, void *)
{
    auto *o = static_cast<FakeObject *>(self);
    Note(288, o->tag);
    return o->available;
}

uint32_t __fastcall ObjIsRoutingContainer(void *self, void *)
{
    auto *o = static_cast<FakeObject *>(self);
    Note(325, o->tag);
    return o->isRoutingContainer;
}

uint32_t __fastcall ObjGetPortalIndex(void *self, void *, uint32_t objId, uint32_t slotIdx)
{
    auto *o = static_cast<FakeObject *>(self);
    Note(328, o->tag, objId & 0xffffu, slotIdx & 0xffffu);
    return o->portalIndexBase + ((objId & 0xffu) ^ ((slotIdx & 0xffu) << 3));
}

uint32_t __fastcall ObjRunTree(void *self, void *, void *owner, uint32_t subjectId, uint32_t treeId, uint16_t *args,
                               uint32_t result, uint32_t flag, uint32_t keepTemps)
{
    auto *o = static_cast<FakeObject *>(self);
    const uint32_t ownerTag = owner ? static_cast<FakeTreeOwner *>(owner)->tag : 0u;
    Note(340, o->tag, ownerTag, subjectId, treeId, result, flag, keepTemps & 0xffu);
    for (int i = 0; i < 9; ++i) Note(341, i, args[i]);
    return (o->attrNoise & 0xffffff00u) | o->runTreeRet;
}

uint32_t __fastcall ObjHasFalseTree(void *self, void *, uint32_t index)
{
    auto *o = static_cast<FakeObject *>(self);
    Note(342, o->tag, index);
    return o->hasFalseTree0f;
}

// ---- Subject vtable (gSubjectVt) ----

uint32_t __fastcall SubjAddRef(void *, void *)
{
    ++gState.subjectRefs;
    Note(501, gState.subjectRefs);
    return static_cast<uint32_t>(gState.subjectRefs);
}

uint32_t __fastcall SubjRelease(void *, void *)
{
    --gState.subjectRefs;
    Note(502, gState.subjectRefs);
    return static_cast<uint32_t>(gState.subjectRefs);
}

uint32_t __fastcall SubjGetArgument(void *, void *, uint32_t index)
{
    Note(519, index);
    return 0xbeef0000u | static_cast<uint16_t>(gState.subjectArg0);
}

uint32_t __fastcall SubjGetCategory(void *, void *)
{
    const int16_t cat = gState.subjectCategorySeq[gState.subjectCategoryCursor < 16 ? gState.subjectCategoryCursor++ : 15];
    Note(536, static_cast<uint16_t>(cat));
    return 0xcafe0000u | static_cast<uint16_t>(cat);
}

void *__fastcall SubjGetDefinitionKey(void *, void *, float *out)
{
    Note(542);
    out[0] = gState.subjectDefKey[0];
    out[1] = gState.subjectDefKey[1];
    out[2] = gState.subjectDefKey[2];
    return out;
}

int32_t __fastcall SubjGetFacingNotch(void *, void *)
{
    Note(543);
    return gState.subjectFacingNotch;
}

uint32_t __fastcall SubjGetObjectId(void *, void *)
{
    Note(547);
    return 0xabcd0000u | gState.subjectObjectId;
}

void *__fastcall SubjGetFootprintRects(void *, void *, const float *pos, const int32_t *facing)
{
    Note(565, FloatBits(pos[0]), FloatBits(pos[1]), FloatBits(pos[2]), *facing);
    return &gState.subjectFootprint;
}

int32_t __fastcall SubjObjectKind(void *, void *)
{
    const int32_t k = gState.subjectKindSeq[gState.subjectKindCursor < 8 ? gState.subjectKindCursor++ : 7];
    Note(598, k);
    return k;
}

uint32_t __fastcall SubjIsAvailable(void *, void *)
{
    Note(688);
    return gState.subjectAvailable;
}

uint32_t __fastcall SubjHasPendingRouteWait(void *, void *)
{
    Note(719);
    return gState.subjectPendingRouteWait;
}

int32_t __fastcall SubjGetKindRank(void *, void *)
{
    Note(727);
    return gState.subjectKindRank;
}

uint32_t __fastcall SubjNotifyObjectEvent(void *, void *, uint32_t eventKind, uint32_t subjectId, void *args,
                                          uint32_t flag, uint32_t keepTemps)
{
    Note(738, eventKind, subjectId, args != nullptr ? 1u : 0u, flag, keepTemps);
    return 0x12340000u | gState.subjectNotifyEventRet;
}

void *__fastcall SubjFindGroupSibling(void *, void *)
{
    Note(858, TagOfObj(gState.subjectSibling));
    return gState.subjectSibling;
}

// ---- FunctionTable / Globals / ObjectTable / RouteManager fakes ----

uint32_t __fastcall FuncTableGetFalseTreeId(void *self, void *, uint32_t index)
{
    auto *ft = static_cast<FakeFuncTable *>(self);
    Note(909, ft->tag, index);
    return ft->falseTreeId;
}

void *__fastcall GlobalsGetObjectTable(void *, void *)
{
    Note(1026);
    return &gTable;
}

void *__fastcall TableFindObject(void *, void *, int32_t id)
{
    Note(2029, id);
    for (const auto &kv : gState.tableObjects) {
        if (kv.first == id) return kv.second;
    }
    return nullptr;
}

uint32_t __fastcall RouteMgrIsActive(void *, void *)
{
    Note(3011);
    return gRouteMgr.active;
}

uint32_t __fastcall RouteMgrAddObjectObstacle(void *, void *, uint32_t obstacleId, float minX, float minY, float maxX,
                                              float maxY, int32_t level, float cost, int32_t tier, uint32_t p9,
                                              uint32_t p10, uint32_t flag)
{
    Note(3023, obstacleId, FloatBits(minX), FloatBits(minY), FloatBits(maxX), FloatBits(maxY), level, FloatBits(cost),
         tier, p9, p10, flag & 0xffu);
    return 1;
}

uint32_t __fastcall RouteMgrAddPortal(void *, void *, uint32_t objId, uint32_t y0, uint32_t x0, uint32_t tag0Ptr,
                                      uint32_t y1, uint32_t x1, uint32_t tag1Ptr, uint32_t cost, uint32_t isRank2,
                                      uint32_t blockedCb, uint32_t closedCb, uint32_t level)
{
    const auto *t0 = reinterpret_cast<const uint32_t *>(static_cast<uintptr_t>(tag0Ptr));
    const auto *t1 = reinterpret_cast<const uint32_t *>(static_cast<uintptr_t>(tag1Ptr));
    Note(3026, objId, y0, x0, t0[0], t0[1], y1, x1, t1[0], t1[1], cost, isRank2 & 0xffu, NormalizeCallback(blockedCb),
         NormalizeCallback(closedCb), level);
    if (gRouteMgr.portalIdCursor < gRouteMgr.portalIdSeq.size()) {
        return gRouteMgr.portalIdSeq[gRouteMgr.portalIdCursor++];
    }
    return gRouteMgr.nextPortalId++;
}

uint32_t __fastcall RouteMgrAddPortalObstacle(void *, void *, int32_t portalId, float minX, float minY, float maxX,
                                              float maxY, uint32_t level, uint32_t costBits, uint32_t flag)
{
    Note(3027, portalId, FloatBits(minX), FloatBits(minY), FloatBits(maxX), FloatBits(maxY), level, costBits, flag);
    return 1;
}

uint32_t __fastcall RouteMgrRemovePortalObstacle(void *, void *, int32_t portalId, float minX, float minY, float maxX,
                                                 float maxY, uint32_t level, uint32_t costBits, uint32_t flag)
{
    Note(3028, portalId, FloatBits(minX), FloatBits(minY), FloatBits(maxX), FloatBits(maxY), level, costBits, flag);
    return 1;
}

uint32_t __fastcall RouteMgrAddLink(void *, void *, uint32_t objectId, uint32_t startGroup, float startX, float startY,
                                    int32_t startLevel, float startAngle, uint32_t startSubId, uint32_t startTagPtr,
                                    uint32_t endGroup, float endX, float endY, int32_t endLevel, float endAngle,
                                    uint32_t endSubId, uint32_t endTagPtr, float cost, uint32_t isRank2,
                                    uint32_t oneWay, uint32_t blockedCb)
{
    const auto *t0 = reinterpret_cast<const uint32_t *>(static_cast<uintptr_t>(startTagPtr));
    const auto *t1 = reinterpret_cast<const uint32_t *>(static_cast<uintptr_t>(endTagPtr));
    Note(3033, objectId & 0xffffu, startGroup & 0xffffu, FloatBits(startX), FloatBits(startY), startLevel,
         FloatBits(startAngle), startSubId & 0xffffu, t0[0], t0[1], endGroup & 0xffffu, FloatBits(endX),
         FloatBits(endY), endLevel, FloatBits(endAngle), endSubId & 0xffffu, t1[0], t1[1], FloatBits(cost),
         isRank2 & 0xffu, oneWay, NormalizeCallback(blockedCb));
    return 1;
}

// ---- Stand-ins for already-verified callees ----

void __fastcall AddRouteObstaclesImplStandIn(void *self, void *) { Note(5000, TagOfObj(self)); }

void __fastcall RebuildNamedLinksStandIn(void *self, void *) { Note(5001, TagOfObj(self)); }

uint8_t __fastcall GetNamedEntryWorldPositionStandIn(void *self, void *, const TSObjectNamedEntry *entry,
                                                     nTSWorld::WorldPoint *out)
{
    Note(5002, TagOfObj(self), static_cast<uint16_t>(entry->mObjectId), entry->mSlotIndex);
    if (gState.entryPosCursor < gState.entryPositions.size()) {
        const auto &ans = gState.entryPositions[gState.entryPosCursor++];
        if (ans.ok && out) *out = ans.pos;
        return ans.ok ? 1 : 0;
    }
    return 0;
}

bool __cdecl CollectFootprintRectsStandIn(ifaces::cTSObject *subject, const float *position, const int32_t *facing,
                                          int32_t layer, uint32_t allCells, FootprintCache *out)
{
    Note(5003, TagOfObj(subject), FloatBits(position[0]), FloatBits(position[1]), FloatBits(position[2]), *facing,
         layer, allCells);
    const bool ok = (layer == 0) ? gState.layer0Ok : gState.layer2Ok;
    if (!ok) return false;
    const auto &rects = (layer == 0) ? gState.layer0Rects : gState.layer2Rects;
    out->mEnd = out->mBegin;
    for (const auto &r : rects) {
        AppendFootprintRect(out, r[0], r[1], r[2], r[3]);
    }
    return true;
}

struct VTableInit {
    VTableInit()
    {
        Set(gObjVt, 1, &ObjAddRef);
        Set(gObjVt, 2, &ObjRelease);
        Set(gObjVt, 13, &ObjGetAttribute);
        Set(gObjVt, 36, &ObjGetCategory);
        Set(gObjVt, 42, &ObjGetDefinitionKey);
        Set(gObjVt, 43, &ObjGetFacingNotch);
        Set(gObjVt, 47, &ObjGetObjectId);
        Set(gObjVt, 65, &ObjGetFootprintRects);
        Set(gObjVt, 89, &ObjGetTreeOwner);
        Set(gObjVt, 91, &ObjGetFunctionTable);
        Set(gObjVt, 93, &ObjGetEntryTreeId);
        Set(gObjVt, 98, &ObjObjectKind);
        Set(gObjVt, 188, &ObjIsAvailable);
        Set(gObjVt, 225, &ObjIsRoutingContainer);
        Set(gObjVt, 228, &ObjGetPortalIndex);
        Set(gObjVt, 240, &ObjRunTree);
        Set(gObjVt, 242, &ObjHasFalseTree);

        Set(gSubjectVt, 1, &SubjAddRef);
        Set(gSubjectVt, 2, &SubjRelease);
        Set(gSubjectVt, 19, &SubjGetArgument);
        Set(gSubjectVt, 36, &SubjGetCategory);
        Set(gSubjectVt, 42, &SubjGetDefinitionKey);
        Set(gSubjectVt, 43, &SubjGetFacingNotch);
        Set(gSubjectVt, 47, &SubjGetObjectId);
        Set(gSubjectVt, 65, &SubjGetFootprintRects);
        Set(gSubjectVt, 98, &SubjObjectKind);
        Set(gSubjectVt, 188, &SubjIsAvailable);
        Set(gSubjectVt, 219, &SubjHasPendingRouteWait);
        Set(gSubjectVt, 227, &SubjGetKindRank);
        Set(gSubjectVt, 238, &SubjNotifyObjectEvent);
        Set(gSubjectVt, 358, &SubjFindGroupSibling);

        Set(gFuncTableVt, 9, &FuncTableGetFalseTreeId);
        Set(gGlobalsVt, 26, &GlobalsGetObjectTable);
        Set(gTableVt, 29, &TableFindObject);

        Set(gRouteMgrVt, 11, &RouteMgrIsActive);
        Set(gRouteMgrVt, 23, &RouteMgrAddObjectObstacle);
        Set(gRouteMgrVt, 26, &RouteMgrAddPortal);
        Set(gRouteMgrVt, 27, &RouteMgrAddPortalObstacle);
        Set(gRouteMgrVt, 28, &RouteMgrRemovePortalObstacle);
        Set(gRouteMgrVt, 33, &RouteMgrAddLink);

        gGlobals.vt = gGlobalsVt;
        gTable.vt = gTableVt;
        gRouteMgr.vt = gRouteMgrVt;
    }
} const gVTableInit;

// Minimal RAII cTSObject holder (raw zeroed storage, only primary vtable, mTreeSim.mContext, mNamedEntries, mNamedPairs).
struct TestObject {
    alignas(16) uint8_t storage[sizeof(cTSObject)]{};

    TestObject()
    {
        std::memset(storage, 0, sizeof(storage));
        void **vt = gSubjectVt;
        std::memcpy(storage, &vt, sizeof(vt));
        void *ctx = &gGlobals;
        std::memcpy(storage + 0x40, &ctx, sizeof(ctx));
        ::new (&Obj()->mNamedEntries) std::vector<TSObjectNamedEntry>();
        ::new (&Obj()->mNamedPairs) std::vector<TSObjectNamedPair>();
    }
    ~TestObject()
    {
        Obj()->mNamedPairs.~vector();
        Obj()->mNamedEntries.~vector();
    }
    TestObject(const TestObject &) = delete;
    TestObject &operator=(const TestObject &) = delete;

    cTSObject *Obj() { return reinterpret_cast<cTSObject *>(storage); }
};

struct GlobalCellGuard {
    void **cell;
    void *saved;
    GlobalCellGuard(difftest::Context &ctx, uint32_t rva, void *value)
        : cell(ctx.image.At<void *>(rva)), saved(*cell)
    {
        *cell = value;
    }
    ~GlobalCellGuard() { *cell = saved; }
    GlobalCellGuard(const GlobalCellGuard &) = delete;
    GlobalCellGuard &operator=(const GlobalCellGuard &) = delete;
};

FakeObject MakeObj(uint32_t tag, uint16_t id)
{
    FakeObject o;
    o.vt = gObjVt;
    o.tag = tag;
    o.objectId = id;
    o.funcTable.vt = gFuncTableVt;
    o.funcTable.tag = tag * 10u + 1u;
    o.treeOwner.tag = tag * 10u + 2u;
    return o;
}

uint32_t PackWords(uint16_t lo, uint16_t hi) { return static_cast<uint32_t>(lo) | (static_cast<uint32_t>(hi) << 16); }

} // namespace

// ---- 1. AddRouteObstacles (slot 356, 0x5aad40) ----

DIFF_TEST(TSObject_AddRouteObstacles, 0x5aad40)
{
    shape::StandIn implPatch{0x5aad70, shape::MemberCode(&cTSObject::AddRouteObstaclesImpl),
                             reinterpret_cast<const void *>(&AddRouteObstaclesImplStandIn)};
    auto orig = ctx.Original<void(__thiscall *)(cTSObject *)>(0x5aad40);
    auto ours = Ours<void(__thiscall *)(cTSObject *)>(&cTSObject::AddRouteObstacles);

    const uint32_t availVals[] = {0x00000000u, 0x12345600u, 0x00000001u, 0xdeadbe01u, 0x000000ffu};
    const uint32_t waitVals[] = {0x00000000u, 0xabcdef00u, 0x00000001u, 0xfeedfa01u, 0x00000080u};

    for (uint32_t av : availVals) {
        for (uint32_t wt : waitVals) {
            std::vector<uint32_t> origTrace, oursTrace;
            int64_t leaked = 0;
            {
                TestObject obj;
                gSubjectPtr = obj.Obj();
                gState.subjectAvailable = av;
                gState.subjectPendingRouteWait = wt;
                gTrace.clear();
                {
                    difftest::AllocationCounter counter;
                    orig(obj.Obj());
                    leaked += counter.Blocks();
                }
                origTrace = gTrace;

                gTrace.clear();
                {
                    difftest::AllocationCounter counter;
                    ours(obj.Obj());
                    leaked += counter.Blocks();
                }
                oursTrace = gTrace;
                gSubjectPtr = nullptr;
            }
            ++ctx.cases;
            if (origTrace != oursTrace) {
                ctx.Fail("AddRouteObstacles mismatch (av=%08x wt=%08x): orig trace %zu vs ours %zu", av, wt,
                         origTrace.size(), oursTrace.size());
                return;
            }
            if (leaked != 0) {
                ctx.Fail("AddRouteObstacles leaked %lld block(s)", static_cast<long long>(leaked));
                return;
            }
        }
    }
}

// ---- 2. GetNamedEntryWorldFacing (0x5adf10) ----

DIFF_TEST(TSObject_GetNamedEntryWorldFacing, 0x5adf10)
{
    auto orig = ctx.Original<uint8_t(__thiscall *)(cTSObject *, const TSObjectNamedEntry *, uint16_t *)>(0x5adf10);
    auto ours = Ours<uint8_t(__thiscall *)(cTSObject *, const TSObjectNamedEntry *, uint16_t *)>(
        &cTSObject::GetNamedEntryWorldFacing);

    std::mt19937 rng(0x5adf10u);
    for (uint32_t seed = 0; seed < 400; ++seed) {
        FakeObject target = MakeObj(200, static_cast<uint16_t>(rng()));
        const int16_t objId = (seed % 7 == 0) ? static_cast<int16_t>(-12 - (seed % 5)) : static_cast<int16_t>(seed % 19);
        target.objectId = static_cast<uint16_t>(objId);
        target.available = (seed % 4 == 0) ? (rng() & 0xffffff00u) : ((rng() & 0xffffff00u) | (1u + (rng() % 255u)));
        target.attrs[1] = static_cast<uint16_t>(rng());
        target.attrNoise = rng();

        gState.tableObjects.clear();
        if (seed % 5 != 0) {
            gState.tableObjects.push_back({static_cast<int32_t>(objId), &target});
        }

        TSObjectNamedEntry entry;
        entry.mObjectId = objId;
        const int32_t facingChoices[] = {0, 1, 2, 3, 4, 5, 6, 7, -1, -8, 8, 15, 0x10002, -100};
        entry.mFacing = facingChoices[seed % std::size(facingChoices)];

        const bool passNull = (seed % 6 == 0);
        uint16_t origOut = 0x5a5au;
        uint16_t oursOut = 0x5a5au;
        uint8_t origRet = 0, oursRet = 0;
        std::vector<uint32_t> origTrace, oursTrace;
        int32_t origRefs = 0, oursRefs = 0;
        int64_t leaked = 0;
        {
            TestObject subj;
            gSubjectPtr = subj.Obj();

            target.refs = 10;
            gTrace.clear();
            {
                difftest::AllocationCounter counter;
                origRet = orig(subj.Obj(), &entry, passNull ? nullptr : &origOut);
                leaked += counter.Blocks();
            }
            origTrace = gTrace;
            origRefs = target.refs;

            target.refs = 10;
            gTrace.clear();
            {
                difftest::AllocationCounter counter;
                oursRet = ours(subj.Obj(), &entry, passNull ? nullptr : &oursOut);
                leaked += counter.Blocks();
            }
            oursTrace = gTrace;
            oursRefs = target.refs;

            gSubjectPtr = nullptr;
        }
        ++ctx.cases;
        if (origRet != oursRet || origOut != oursOut || origRefs != 10 || oursRefs != 10 || origTrace != oursTrace) {
            ctx.Fail("GetNamedEntryWorldFacing seed %u mismatch: ret %u/%u out %04x/%04x refs %d/%d trace %zu/%zu",
                     seed, origRet, oursRet, origOut, oursOut, origRefs, oursRefs, origTrace.size(), oursTrace.size());
            return;
        }
        if (leaked != 0) {
            ctx.Fail("GetNamedEntryWorldFacing seed %u leaked %lld block(s)", seed, static_cast<long long>(leaked));
            return;
        }
    }
}

// ---- 3. PortalClosedCallback (0x5af6b0) ----

DIFF_TEST(TSObject_PortalClosedCallback, 0x5af6b0)
{
    GlobalCellGuard globalsGuard(ctx, 0x10cc288, &gGlobals);
    auto orig = ctx.Original<uint8_t(__cdecl *)(uint32_t *, uint32_t, uint32_t, uint32_t, uint32_t, const int16_t *)>(
        0x5af6b0);
    auto ours = &cTSObject::PortalClosedCallback;

    std::mt19937 rng(0x5af6b0u);
    for (uint32_t seed = 0; seed < 400; ++seed) {
        const int16_t id0 = (seed % 5 == 0) ? static_cast<int16_t>(-7) : static_cast<int16_t>(10 + (seed % 11));
        const int16_t id1 = (seed % 7 == 0) ? static_cast<int16_t>(-3) : static_cast<int16_t>(30 + (seed % 13));
        FakeObject obj0 = MakeObj(300, static_cast<uint16_t>(id0));
        FakeObject obj1 = MakeObj(301, static_cast<uint16_t>(id1));

        // Cover all 4 combinations of bits 0..1 plus high-bit noise.
        obj0.attrs[0x16] = static_cast<uint16_t>((seed & 3u) | (rng() & 0xfffcu));
        obj1.attrs[0x16] = static_cast<uint16_t>(((seed >> 2) & 3u) | (rng() & 0xfffcu));
        obj0.attrNoise = rng();
        obj1.attrNoise = rng();

        gState.tableObjects.clear();
        if (seed % 9 != 1) gState.tableObjects.push_back({static_cast<int32_t>(id0), &obj0});
        if (seed % 9 != 2) gState.tableObjects.push_back({static_cast<int32_t>(id1), &obj1});

        const uint32_t s0First = PackWords(static_cast<uint16_t>(rng()), static_cast<uint16_t>(id0));
        const uint32_t s0Second = rng();
        const uint32_t s1First = PackWords(static_cast<uint16_t>(rng()), static_cast<uint16_t>(id1));
        const uint32_t s1Second = rng();
        const int16_t searcherId = static_cast<int16_t>(seed % 3 == 0 ? 0 : 77);
        const int16_t *searcherPtr = (seed % 8 == 0) ? nullptr : &searcherId;

        uint32_t origOut = 0x77777777u;
        uint32_t oursOut = 0x77777777u;
        uint8_t origRet = 0, oursRet = 0;
        std::vector<uint32_t> origTrace, oursTrace;
        int32_t origR0 = 0, origR1 = 0, oursR0 = 0, oursR1 = 0;
        int64_t leaked = 0;
        {
            obj0.refs = obj1.refs = 10;
            gTrace.clear();
            {
                difftest::AllocationCounter counter;
                origRet = orig(&origOut, s0First, s0Second, s1First, s1Second, searcherPtr);
                leaked += counter.Blocks();
            }
            origTrace = gTrace;
            origR0 = obj0.refs;
            origR1 = obj1.refs;

            obj0.refs = obj1.refs = 10;
            gTrace.clear();
            {
                difftest::AllocationCounter counter;
                oursRet = ours(&oursOut, s0First, s0Second, s1First, s1Second, searcherPtr) ? 1 : 0;
                leaked += counter.Blocks();
            }
            oursTrace = gTrace;
            oursR0 = obj0.refs;
            oursR1 = obj1.refs;
        }
        ++ctx.cases;
        if (origRet != oursRet || origOut != oursOut || origR0 != 10 || origR1 != 10 || oursR0 != 10 || oursR1 != 10 ||
            origTrace != oursTrace) {
            ctx.Fail("PortalClosedCallback seed %u mismatch: ret %u/%u out %08x/%08x refs (%d,%d)/(%d,%d)", seed,
                     origRet, oursRet, origOut, oursOut, origR0, origR1, oursR0, oursR1);
            return;
        }
        if (leaked != 0) {
            ctx.Fail("PortalClosedCallback seed %u leaked %lld block(s)", seed, static_cast<long long>(leaked));
            return;
        }
    }
}

// ---- 4. PortalBlockedCallback (0x5af7c0) ----

DIFF_TEST(TSObject_PortalBlockedCallback, 0x5af7c0)
{
    GlobalCellGuard globalsGuard(ctx, 0x10cc288, &gGlobals);
    auto orig =
        ctx.Original<uint8_t(__cdecl *)(bool *, float *, uint32_t, uint32_t, uint32_t, uint32_t, const int16_t *)>(
            0x5af7c0);
    auto ours = &cTSObject::PortalBlockedCallback;

    std::mt19937 rng(0x5af7c0u);
    for (uint32_t seed = 0; seed < 800; ++seed) {
        const int16_t searcherVal =
            (seed % 11 == 0) ? 0 : ((seed % 13 == 0) ? static_cast<int16_t>(-4) : static_cast<int16_t>(1 + (seed % 7)));
        const int16_t nearId = (seed % 9 == 0) ? static_cast<int16_t>(-21) : static_cast<int16_t>(20 + (seed % 7));
        const int16_t farId = (seed % 10 == 0) ? static_cast<int16_t>(-31) : static_cast<int16_t>(40 + (seed % 7));

        FakeObject searcher = MakeObj(400, static_cast<uint16_t>(searcherVal));
        FakeObject nearObj = MakeObj(401, static_cast<uint16_t>(nearId));
        FakeObject farObj = MakeObj(402, static_cast<uint16_t>(farId));

        searcher.runTreeRet = (seed % 2 == 0) ? 0 : static_cast<uint8_t>(1 + (seed % 5));
        searcher.attrNoise = rng();

        nearObj.isRoutingContainer = ((seed / 2) % 3 != 0) ? (1u | (rng() & 0xffffff00u)) : (rng() & 0xffffff00u);
        nearObj.funcTable.falseTreeId =
            ((seed / 6) % 3 == 0) ? (rng() & 0xffff0000u)
                                  : ((rng() & 0xffff0000u) | static_cast<uint16_t>((seed % 2 == 0) ? 0x1234 : 0x8005));
        nearObj.category = static_cast<int16_t>(1 + (seed % 5));
        nearObj.portalIndexBase = 100u + (seed % 17u);
        nearObj.attrs[0x35] = static_cast<uint16_t>(static_cast<int16_t>((seed % 15) - 7) * 25);
        nearObj.attrNoise = rng();

        farObj.isRoutingContainer = ((seed / 3) % 3 != 0) ? (1u | (rng() & 0xffffff00u)) : (rng() & 0xffffff00u);
        farObj.funcTable.falseTreeId =
            ((seed / 9) % 3 == 0) ? (rng() & 0xffff0000u)
                                  : ((rng() & 0xffff0000u) | static_cast<uint16_t>(((rng() & 1u) == 0) ? 0x2345 : 0x9007));
        farObj.category = static_cast<int16_t>(2 + (seed % 4));
        farObj.portalIndexBase = 200u + (seed % 19u);
        farObj.attrs[0x35] = static_cast<uint16_t>(static_cast<int16_t>((seed % 13) - 6) * 30);
        farObj.attrNoise = rng();

        gState.tableObjects.clear();
        if (seed % 17 != 1) gState.tableObjects.push_back({static_cast<int32_t>(searcherVal), &searcher});
        if (seed % 17 != 2) gState.tableObjects.push_back({static_cast<int32_t>(nearId), &nearObj});
        if (seed % 17 != 3) gState.tableObjects.push_back({static_cast<int32_t>(farId), &farObj});

        const uint32_t nearFirst = PackWords(static_cast<uint16_t>(rng()), static_cast<uint16_t>(nearId));
        const uint32_t nearSecond = PackWords(static_cast<uint16_t>(rng()), static_cast<uint16_t>(seed % 11));
        const uint32_t farFirst = PackWords(static_cast<uint16_t>(rng()), static_cast<uint16_t>(farId));
        const uint32_t farSecond = PackWords(static_cast<uint16_t>(rng()), static_cast<uint16_t>((seed + 3) % 11));
        const int16_t *searcherPtr = (seed % 19 == 0) ? nullptr : &searcherVal;
        const bool passCost = (seed % 4 != 0);

        bool origBlocked = false, oursBlocked = false;
        float origCost = -42.0f, oursCost = -42.0f;
        uint8_t origRet = 0, oursRet = 0;
        std::vector<uint32_t> origTrace, oursTrace;
        int32_t oR[3] = {}, uR[3] = {};
        int64_t leaked = 0;
        {
            searcher.refs = nearObj.refs = farObj.refs = 10;
            gTrace.clear();
            {
                difftest::AllocationCounter counter;
                origRet = orig(&origBlocked, passCost ? &origCost : nullptr, nearFirst, nearSecond, farFirst, farSecond,
                               searcherPtr);
                leaked += counter.Blocks();
            }
            origTrace = gTrace;
            oR[0] = searcher.refs;
            oR[1] = nearObj.refs;
            oR[2] = farObj.refs;

            searcher.refs = nearObj.refs = farObj.refs = 10;
            gTrace.clear();
            {
                difftest::AllocationCounter counter;
                oursRet = ours(&oursBlocked, passCost ? &oursCost : nullptr, nearFirst, nearSecond, farFirst, farSecond,
                               searcherPtr)
                              ? 1
                              : 0;
                leaked += counter.Blocks();
            }
            oursTrace = gTrace;
            uR[0] = searcher.refs;
            uR[1] = nearObj.refs;
            uR[2] = farObj.refs;
        }
        ++ctx.cases;
        if (origRet != oursRet || origBlocked != oursBlocked || FloatBits(origCost) != FloatBits(oursCost) ||
            oR[0] != 10 || oR[1] != 10 || oR[2] != 10 || uR[0] != 10 || uR[1] != 10 || uR[2] != 10 ||
            origTrace != oursTrace) {
            ctx.Fail("PortalBlockedCallback seed %u mismatch: ret %u/%u blk %d/%d cost %08x/%08x trace %zu/%zu", seed,
                     origRet, oursRet, origBlocked, oursBlocked, FloatBits(origCost), FloatBits(oursCost),
                     origTrace.size(), oursTrace.size());
            return;
        }
        if (leaked != 0) {
            ctx.Fail("PortalBlockedCallback seed %u leaked %lld block(s)", seed, static_cast<long long>(leaked));
            return;
        }
    }
}

// ---- 5. AddRouteObstaclesImpl (0x5aad70) ----

DIFF_TEST(TSObject_AddRouteObstaclesImpl, 0x5aad70)
{
    svcfx::AllocatorScope allocScope;
    GlobalCellGuard routeMgrGuard(ctx, 0x10cc2b8, &gRouteMgr);
    shape::CodePatch crtNewPatch{0x824632, reinterpret_cast<const void *>(&CrtNew)};
    shape::CodePatch crtDelPatch{0x824624, reinterpret_cast<const void *>(&CrtDelete)};
    shape::StandIn rebuildPatch{0x5aec30, shape::MemberCode(&cTSObject::RebuildNamedLinks),
                                reinterpret_cast<const void *>(&RebuildNamedLinksStandIn)};
    shape::StandIn posPatch{0x5ae240, shape::MemberCode(&cTSObject::GetNamedEntryWorldPosition),
                            reinterpret_cast<const void *>(&GetNamedEntryWorldPositionStandIn)};
    shape::StandIn collectPatch{0x7e95b0, reinterpret_cast<const void *>(&ObjectPlacement::CollectFootprintRects),
                                reinterpret_cast<const void *>(&CollectFootprintRectsStandIn)};

    gOrigBlockedCb = ctx.image.At<void>(0x5af7c0);
    gOrigClosedCb = ctx.image.At<void>(0x5af6b0);

    auto orig = ctx.Original<void(__thiscall *)(cTSObject *)>(0x5aad70);
    auto ours = Ours<void(__thiscall *)(cTSObject *)>(&cTSObject::AddRouteObstaclesImpl);

    auto runCase = [&](const char *label, uint32_t seed, const std::vector<TSObjectNamedEntry> &entries,
                       const std::vector<TSObjectNamedPair> &pairs, std::vector<FakeObject> &objs,
                       FakeObject *siblingPtr, bool siblingIsSelf) -> bool {
        // Warm up once outside AllocationCounter? No, all allocations inside orig/ours are balanced per call!
        std::vector<uint32_t> origTrace, oursTrace;
        std::vector<int32_t> origRefs, oursRefs;
        int32_t origSubjRefs = 0, oursSubjRefs = 0;
        int64_t origLeaked = 0, oursLeaked = 0;

        auto executeSide = [&](bool isOurs, std::vector<uint32_t> &outTrace, std::vector<int32_t> &outObjRefs,
                               int32_t &outSubjRefs, int64_t &outLeaked) {
            TestObject subj;
            {
                difftest::NotCounted setup;
                subj.Obj()->mNamedEntries.reserve(entries.size());
                for (const auto &e : entries) subj.Obj()->mNamedEntries.push_back(e);
                subj.Obj()->mNamedPairs = pairs;
                gSubjectPtr = subj.Obj();
                gState.subjectRefs = 10;
                gState.subjectKindCursor = 0;
                gState.subjectCategoryCursor = 0;
                gState.entryPosCursor = 0;
                gState.subjectSibling = siblingIsSelf ? static_cast<void *>(subj.Obj()) : static_cast<void *>(siblingPtr);
                gRouteMgr.nextPortalId = 100;
                gRouteMgr.portalIdCursor = 0;
                for (auto &o : objs) {
                    o.refs = 10;
                    o.kindCursor = 0;
                }
                gTrace.clear();
            }

            {
                difftest::AllocationCounter counter;
                if (isOurs)
                    ours(subj.Obj());
                else
                    orig(subj.Obj());
                outLeaked = counter.Blocks();
            }

            {
                difftest::NotCounted teardown;
                outTrace = gTrace;
                outSubjRefs = gState.subjectRefs;
                outObjRefs.clear();
                for (const auto &o : objs) outObjRefs.push_back(o.refs);
                gSubjectPtr = nullptr;
            }
        };

        executeSide(false, origTrace, origRefs, origSubjRefs, origLeaked);
        executeSide(true, oursTrace, oursRefs, oursSubjRefs, oursLeaked);

        ++ctx.cases;
        if (origTrace != oursTrace) {
            size_t diffIdx = 0;
            while (diffIdx < origTrace.size() && diffIdx < oursTrace.size() && origTrace[diffIdx] == oursTrace[diffIdx]) {
                ++diffIdx;
            }
            ctx.Fail("%s seed %u trace mismatch at word %zu (orig len %zu, ours len %zu): orig=%08x ours=%08x", label,
                     seed, diffIdx, origTrace.size(), oursTrace.size(),
                     diffIdx < origTrace.size() ? origTrace[diffIdx] : 0u,
                     diffIdx < oursTrace.size() ? oursTrace[diffIdx] : 0u);
            return false;
        }
        if (origSubjRefs != 10 || oursSubjRefs != 10 || origRefs != oursRefs) {
            ctx.Fail("%s seed %u refcount mismatch: subj %d/%d", label, seed, origSubjRefs, oursSubjRefs);
            return false;
        }
        for (size_t i = 0; i < oursRefs.size(); ++i) {
            if (oursRefs[i] != 10) {
                ctx.Fail("%s seed %u obj[%zu] refcount imbalance: %d", label, seed, i, oursRefs[i]);
                return false;
            }
        }
        if (origLeaked != 0 || oursLeaked != 0) {
            ctx.Fail("%s seed %u leaked blocks: orig=%lld ours=%lld", label, seed, static_cast<long long>(origLeaked),
                     static_cast<long long>(oursLeaked));
            return false;
        }
        return true;
    };

    // --- Directed cases: cover every geometric octant, axis-swap bug, stair swap, and big-block (>4KB) vector growth ---

    // Case A: Inactive route manager & < 2 entries.
    for (int sub = 0; sub < 3; ++sub) {
        gRouteMgr.active = (sub == 0) ? 0u : 1u;
        gRouteMgr.portalIdSeq.clear();
        gState.subjectKindRank = 1;
        gState.subjectKindSeq[0] = gState.subjectKindSeq[1] = gState.subjectKindSeq[2] = 0;
        gState.tableObjects.clear();
        gState.entryPositions.clear();
        std::vector<FakeObject> objs;
        std::vector<TSObjectNamedEntry> entries;
        if (sub == 2) {
            TSObjectNamedEntry e;
            e.mObjectId = 1;
            entries.push_back(e);
        }
        std::vector<TSObjectNamedPair> pairs;
        if (!runCase("EarlyExit", static_cast<uint32_t>(sub), entries, pairs, objs, nullptr, false)) return;
    }

    // Case B: Door (kind 8) across all 8 octants (orthogonal & diagonal) + zero delta + asymmetric layer 0 & layer 2 rects!
    {
        // Offsets covering all 8 octants (0..7) + (0,0) zero delta!
        const std::array<std::pair<float, float>, 9> deltas = {{
            {1.0f, 0.0f},   // octant 0 (orth)
            {1.0f, 1.0f},   // octant 1 (diag)
            {0.0f, 1.0f},   // octant 2 (orth)
            {-1.0f, 1.0f},  // octant 3 (diag)
            {-1.0f, 0.0f},  // octant 4 (orth)
            {-1.0f, -1.0f}, // octant 5 (diag)
            {0.0f, -1.0f},  // octant 6 (orth)
            {1.0f, -1.0f},  // octant 7 (diag)
            {0.0f, 0.0f},   // zero delta -> octant 0 (orth)
        }};
        for (size_t oct = 0; oct < deltas.size(); ++oct) {
            gRouteMgr.active = 1;
            gRouteMgr.portalIdSeq = {500u + static_cast<uint32_t>(oct), 600u + static_cast<uint32_t>(oct)};
            gState.subjectObjectId = 42;
            gState.subjectKindRank = (oct % 2 == 0) ? 2 : 0;
            for (int k = 0; k < 8; ++k) gState.subjectKindSeq[k] = 8;
            for (int c = 0; c < 16; ++c) gState.subjectCategorySeq[c] = static_cast<int16_t>(2 + (c % 3));
            gState.subjectDefKey[0] = 4.25f;
            gState.subjectDefKey[1] = 7.75f;
            gState.subjectDefKey[2] = 1.0f;
            gState.subjectFacingNotch = static_cast<int32_t>(oct % 8);

            std::vector<FakeObject> objs;
            objs.push_back(MakeObj(10, 50));
            objs[0].available = 1;
            objs[0].entryTree0f = 0x1001;
            objs[0].hasFalseTree0f = (oct % 2 == 0) ? 1u : 0u;
            objs[0].attrs[0x35] = static_cast<uint16_t>(static_cast<int16_t>(oct) * 15 - 30);
            objs[0].attrs[1] = 2;
            for (int k = 0; k < 8; ++k) objs[0].kindSeq[k] = 8;

            gState.tableObjects = {{50, &objs[0]}};

            // Two pairs creating two portals at asymmetric coordinates so Layer 0 vs Layer 2 (swapped center axes)
            // pick DIFFERENT closest portals!
            // Portal A near (worldX=1.0, worldY=10.0) -> planner (mY=10.0, mX=1.0).
            // Portal B near (worldX=10.0, worldY=1.0) -> planner (mY=1.0, mX=10.0).
            // Rect at [0.5, 9.5, 1.5, 10.5] has centerX=1.0, centerY=10.0:
            //   Layer 0 uses (centerY=10.0, centerX=1.0) -> distance 0 to Portal A (500+oct)!
            //   Layer 2 uses (centerX=1.0, centerY=10.0) -> distance 0 to Portal B (600+oct)!
            std::vector<TSObjectNamedEntry> entries(4);
            for (int i = 0; i < 4; ++i) {
                entries[i].mObjectId = 50;
                entries[i].mFlags = static_cast<uint16_t>(0x10 + i);
                entries[i].mSlotIndex = i;
                entries[i].mFacing = i;
                entries[i].mContainmentSlot = static_cast<int16_t>(i + 1);
            }
            gState.entryPositions = {
                {true, {1.0f, 10.0f, 1}},
                {true, {1.0f + deltas[oct].second, 10.0f + deltas[oct].first, 1}},
                {true, {10.0f, 1.0f, 1}},
                {true, {10.5f, 1.0f, 1}},
            };
            std::vector<TSObjectNamedPair> pairs(2);
            pairs[0].mFirstEntry = 0;
            pairs[0].mSecondEntry = 1;
            pairs[1].mFirstEntry = 2;
            pairs[1].mSecondEntry = 3;

            gState.layer0Ok = true;
            gState.layer0Rects = {
                {3.0f, 1.0f, 3.0f, 2.0f},  // degenerate x1 == x2 (skipped)
                {1.0f, 5.0f, 2.0f, 4.0f},  // degenerate y1 > y2 (skipped)
                {0.5f, 9.5f, 1.5f, 10.5f}, // valid -> closest to Portal A in layer 0
            };
            gState.layer2Ok = true;
            gState.layer2Rects = {
                {2.0f, 2.0f, 1.0f, 3.0f},  // degenerate x1 > x2 (skipped)
                {0.5f, 9.5f, 1.5f, 10.5f}, // valid -> closest to Portal B in layer 2 (ORIGINAL-BUG!)
            };

            if (!runCase("DoorOctant", static_cast<uint32_t>(oct), entries, pairs, objs, nullptr, false)) return;
        }
    }

    // Case B2: Dense asymmetric portal distractors + separate ep0/ep1 coverage to kill centerX/centerY and push_back mutants.
    {
        gRouteMgr.active = 1;
        gRouteMgr.portalIdSeq = {901u, 902u, 903u, 904u, 905u, 906u};
        gState.subjectObjectId = 44;
        gState.subjectKindRank = 0;
        for (int k = 0; k < 8; ++k) gState.subjectKindSeq[k] = 8;
        for (int c = 0; c < 16; ++c) gState.subjectCategorySeq[c] = 2;
        gState.subjectDefKey[0] = 2.0f;
        gState.subjectDefKey[1] = 2.0f;
        gState.subjectDefKey[2] = 0.0f;
        gState.subjectFacingNotch = 0;

        std::vector<FakeObject> objs;
        objs.push_back(MakeObj(12, 52));
        objs[0].available = 1;
        objs[0].entryTree0f = 1;
        for (int k = 0; k < 8; ++k) objs[0].kindSeq[k] = 8;
        gState.tableObjects = {{52, &objs[0]}};

        std::vector<TSObjectNamedEntry> entries(12);
        for (int i = 0; i < 12; ++i) {
            entries[i].mObjectId = 52;
            entries[i].mSlotIndex = i;
        }
        // Rect 0 = [1.0, 5.0, 2.0, 8.0] -> true centerX=1.5, centerY=6.5; Rect 1 = [12.0, 12.0, 13.0, 13.0] -> r[4]=12.0.
        // Portal 901: ep0=(x=1.5, y=6.5), ep1=(x=25, y=25) -> ep0 exact match for Layer 0 (centerY=6.5, centerX=1.5).
        // Portal 902: ep0=(x=25, y=25), ep1=(x=6.5, y=1.5) -> ep1 exact match for Layer 2 (centerX=1.5, centerY=6.5).
        // Portal 903: distractors for (r[1]+r[2])*0.5=3.5 and (r[0]+r[3])*0.5=4.5.
        // Portal 904: distractors for *1.5 (centerX*3=4.5, centerY*3=19.5).
        // Portal 905: distractors for (r[2]+r[3])*0.5=5.0.
        // Portal 906: distractors for (r[1]+r[4])*0.5=8.5.
        gState.entryPositions = {
            {true, {1.5f, 6.5f, 1}},  {true, {25.0f, 25.0f, 1}},
            {true, {25.0f, 25.0f, 1}}, {true, {6.5f, 1.5f, 1}},
            {true, {3.5f, 6.5f, 1}},  {true, {4.5f, 6.5f, 1}},
            {true, {4.5f, 19.5f, 1}}, {true, {19.5f, 4.5f, 1}},
            {true, {1.5f, 5.0f, 1}},  {true, {5.0f, 1.5f, 1}},
            {true, {1.5f, 8.5f, 1}},  {true, {8.5f, 1.5f, 1}},
        };
        std::vector<TSObjectNamedPair> pairs(6);
        for (int i = 0; i < 6; ++i) {
            pairs[i].mFirstEntry = i * 2;
            pairs[i].mSecondEntry = i * 2 + 1;
        }
        gState.layer0Ok = true;
        gState.layer0Rects = {{1.0f, 5.0f, 2.0f, 8.0f}, {12.0f, 12.0f, 13.0f, 13.0f}};
        gState.layer2Ok = true;
        gState.layer2Rects = {{1.0f, 5.0f, 2.0f, 8.0f}, {12.0f, 12.0f, 13.0f, 13.0f}};

        if (!runCase("DoorClosestGeometry", 0, entries, pairs, objs, nullptr, false)) return;
    }

    // Case B3: Exact distance tie between two portals to kill `dist < bestDist` -> `dist <= bestDist`.
    {
        gRouteMgr.active = 1;
        gRouteMgr.portalIdSeq = {801u, 802u};
        gState.subjectObjectId = 45;
        gState.subjectKindRank = 0;
        for (int k = 0; k < 8; ++k) gState.subjectKindSeq[k] = 8;
        for (int c = 0; c < 16; ++c) gState.subjectCategorySeq[c] = 2;

        std::vector<FakeObject> objs;
        objs.push_back(MakeObj(13, 53));
        objs[0].available = 1;
        objs[0].entryTree0f = 1;
        for (int k = 0; k < 8; ++k) objs[0].kindSeq[k] = 8;
        gState.tableObjects = {{53, &objs[0]}};

        std::vector<TSObjectNamedEntry> entries(4);
        for (int i = 0; i < 4; ++i) {
            entries[i].mObjectId = 53;
            entries[i].mSlotIndex = i;
        }
        // Rect [2,2,4,4] center=(3,3). Portal 801 at (3,4) (dist 1) & (3,5); Portal 802 at (3,2) (dist 1) & (3,1).
        gState.entryPositions = {
            {true, {3.0f, 4.0f, 1}}, {true, {3.0f, 5.0f, 1}},
            {true, {3.0f, 2.0f, 1}}, {true, {3.0f, 1.0f, 1}},
        };
        std::vector<TSObjectNamedPair> pairs(2);
        pairs[0].mFirstEntry = 0;
        pairs[0].mSecondEntry = 1;
        pairs[1].mFirstEntry = 2;
        pairs[1].mSecondEntry = 3;
        gState.layer0Ok = true;
        gState.layer0Rects = {{2.0f, 2.0f, 4.0f, 4.0f}};
        gState.layer2Ok = false;
        gState.layer2Rects.clear();

        if (!runCase("DoorClosestTieBreak", 0, entries, pairs, objs, nullptr, false)) return;
    }

    // Case C: Door with portalId == 0 and empty portalEndpoints (verifies portalId==0 skip and empty-endpoints guard).
    for (int sub = 0; sub < 3; ++sub) {
        gRouteMgr.active = 1;
        gRouteMgr.portalIdSeq = (sub == 0) ? std::vector<uint32_t>{0u} : std::vector<uint32_t>{0u, 777u};
        gState.subjectObjectId = 43;
        gState.subjectKindRank = 0;
        for (int k = 0; k < 8; ++k) gState.subjectKindSeq[k] = 8;
        for (int c = 0; c < 16; ++c) gState.subjectCategorySeq[c] = 2;

        std::vector<FakeObject> objs;
        objs.push_back(MakeObj(11, 51));
        objs[0].available = 1;
        objs[0].entryTree0f = (sub == 2) ? 0u : 1u; // sub==2 -> no portals added -> endpoints empty!
        for (int k = 0; k < 8; ++k) objs[0].kindSeq[k] = 8;
        gState.tableObjects = {{51, &objs[0]}};

        std::vector<TSObjectNamedEntry> entries(4);
        for (int i = 0; i < 4; ++i) {
            entries[i].mObjectId = 51;
            entries[i].mSlotIndex = i;
        }
        gState.entryPositions = {
            {true, {1.0f, 1.0f, 0}},
            {true, {2.0f, 1.0f, 0}},
            {true, {10.0f, 10.0f, 0}},
            {true, {11.0f, 10.0f, 0}},
        };
        std::vector<TSObjectNamedPair> pairs(sub == 1 ? 2 : 1);
        pairs[0].mFirstEntry = 0;
        pairs[0].mSecondEntry = 1;
        if (sub == 1) {
            pairs[1].mFirstEntry = 2;
            pairs[1].mSecondEntry = 3;
        }
        gState.layer0Ok = true;
        gState.layer0Rects = {{0.5f, 0.5f, 1.5f, 1.5f}};
        gState.layer2Ok = (sub != 2);
        gState.layer2Rects = {{0.5f, 0.5f, 1.5f, 1.5f}};
        if (!runCase("DoorZeroPortal", static_cast<uint32_t>(sub), entries, pairs, objs, nullptr, false)) return;
    }

    // Case D: Stairs/Portal kinds 10 and 12 — railMode 0..5, sibling null / self / lower / equal / higher, degenerate footprints!
    for (uint32_t c = 0; c < 64; ++c) {
        gRouteMgr.active = 1;
        gRouteMgr.portalIdSeq.clear();
        gState.subjectObjectId = static_cast<uint16_t>(100 + c);
        gState.subjectKindRank = 1;
        const int32_t subjKind = (c % 2 == 0) ? 10 : 12;
        for (int k = 0; k < 8; ++k) gState.subjectKindSeq[k] = subjKind;
        gState.subjectNotifyEventRet = (c % 11 == 0) ? 0 : 1;
        gState.subjectArg0 = static_cast<int16_t>(c % 6); // covers 0, 1, 2, 3, 4, 5!
        for (int i = 0; i < 16; ++i) gState.subjectCategorySeq[i] = 3;
        gState.subjectFootprint = {nullptr, nullptr, nullptr, 1.0f, 2.0f, (c % 7 == 0) ? 1.0f : 3.0f,
                                   (c % 9 == 0) ? 2.0f : 5.0f};

        std::vector<FakeObject> objs;
        objs.push_back(MakeObj(20, 70));
        objs[0].available = 1;
        objs[0].entryTree0f = 0x200;
        objs[0].hasFalseTree0f = (c % 2 == 0) ? 1u : 0u;
        const int32_t linkKinds[] = {10, 11, 12, 9};
        for (int k = 0; k < 8; ++k) objs[0].kindSeq[k] = linkKinds[c % 4];
        objs[0].category = static_cast<int16_t>(2 + ((c / 6) % 3)); // 2 (<3), 3 (==3), 4 (>3 -> triggers swap!)
        objs[0].facingNotch = static_cast<int32_t>(c % 8);
        objs[0].defKeyPos[0] = 5.0f;
        objs[0].defKeyPos[1] = 6.0f;
        objs[0].footprint = {nullptr, nullptr, nullptr, 4.0f, 6.0f, (c % 8 == 0) ? 4.0f : 7.0f,
                             (c % 10 == 0) ? 6.0f : 9.0f};

        gState.tableObjects = {{70, &objs[0]}};

        std::vector<TSObjectNamedEntry> entries(2);
        entries[0].mObjectId = 70;
        entries[0].mSlotIndex = ((c / 2) % 3 == 0) ? 0 : 1;
        entries[0].mContainmentSlot = 2;
        entries[1].mObjectId = 70;
        entries[1].mSlotIndex = ((c / 2) % 3 == 1) ? 0 : 2;
        entries[1].mContainmentSlot = 3;

        gState.entryPositions = {{true, {1.25f, 2.5f, 1}}, {true, {3.75f, 4.5f, 2}}};
        std::vector<TSObjectNamedPair> pairs(1);
        pairs[0].mFirstEntry = 0;
        pairs[0].mSecondEntry = 1;

        const bool siblingNull = (c % 5 == 0);
        const bool siblingSelf = (c % 5 == 1);
        FakeObject *sib = (siblingNull || siblingSelf) ? nullptr : &objs[0];

        if (!runCase("StairRails", c, entries, pairs, objs, sib, siblingSelf)) return;
    }

    // Case E: Populated >4KB big-block CRT vector growth (220 entries * 20 B = 4,400 B > 4,096 B) + AllocationCounter == 0!
    {
        gRouteMgr.active = 1;
        gRouteMgr.portalIdSeq.clear();
        gState.subjectObjectId = 200;
        gState.subjectKindRank = 0;
        for (int k = 0; k < 8; ++k) gState.subjectKindSeq[k] = 8;
        for (int i = 0; i < 16; ++i) gState.subjectCategorySeq[i] = 2;

        std::vector<FakeObject> objs;
        objs.push_back(MakeObj(30, 80));
        objs[0].available = 1;
        objs[0].entryTree0f = 1;
        for (int k = 0; k < 8; ++k) objs[0].kindSeq[k] = 8;
        gState.tableObjects = {{80, &objs[0]}};

        constexpr size_t kBigCount = 220;
        std::vector<TSObjectNamedEntry> entries(kBigCount);
        gState.entryPositions.clear();
        for (size_t i = 0; i < kBigCount; ++i) {
            entries[i].mObjectId = 80;
            entries[i].mSlotIndex = static_cast<int32_t>(i);
            gState.entryPositions.push_back({true, {static_cast<float>(i) * 0.5f, 1.0f, 0}});
        }
        // 110 door pairs -> 220 portalEndpoints (220 * 20 = 4,400 B > 4,096 B) -> triggers >4KB CRT big-block allocation on BOTH vectors!
        std::vector<TSObjectNamedPair> pairs(kBigCount / 2);
        for (size_t i = 0; i < pairs.size(); ++i) {
            pairs[i].mFirstEntry = static_cast<int32_t>(i * 2);
            pairs[i].mSecondEntry = static_cast<int32_t>(i * 2 + 1);
        }
        gState.layer0Ok = false;
        gState.layer2Ok = false;

        if (!runCase("BigBlockVectors", 0, entries, pairs, objs, nullptr, false)) return;
    }

    // --- Randomized fuzz cases covering mixed valid/invalid pairs, missing objects/trees/facings, all kinds ---
    std::mt19937 rng(0x5aad70u);
    for (uint32_t seed = 0; seed < 300; ++seed) {
        gRouteMgr.active = (seed % 29 == 0) ? 0u : 1u;
        gRouteMgr.portalIdSeq.clear();
        gState.subjectObjectId = static_cast<uint16_t>(rng());
        gState.subjectKindRank = static_cast<int32_t>(seed % 4);
        const int32_t subjKinds[] = {0, 8, 9, 10, 11, 12};
        const int32_t subjKind = subjKinds[seed % std::size(subjKinds)];
        for (int k = 0; k < 8; ++k) gState.subjectKindSeq[k] = subjKind;
        for (int c = 0; c < 16; ++c) gState.subjectCategorySeq[c] = static_cast<int16_t>(1 + (rng() % 5));
        gState.subjectFacingNotch = static_cast<int32_t>(rng() % 8);
        gState.subjectDefKey[0] = static_cast<float>(static_cast<int32_t>(rng() % 20) - 10) * 0.25f;
        gState.subjectDefKey[1] = static_cast<float>(static_cast<int32_t>(rng() % 20) - 10) * 0.25f;
        gState.subjectDefKey[2] = 0.0f;
        gState.subjectNotifyEventRet = (rng() % 3 == 0) ? 0 : 1;
        gState.subjectArg0 = static_cast<int16_t>(rng() % 5);
        gState.subjectFootprint = {nullptr, nullptr, nullptr, 1.0f, 2.0f, 3.0f, 4.0f};

        std::vector<FakeObject> objs;
        objs.reserve(4);
        gState.tableObjects.clear();
        for (int i = 0; i < 3; ++i) {
            const int16_t id = static_cast<int16_t>(10 + i);
            FakeObject o = MakeObj(500u + static_cast<uint32_t>(i), static_cast<uint16_t>(id));
            o.available = (rng() % 4 == 0) ? 0u : 1u;
            o.entryTree0f = (rng() % 5 == 0) ? (rng() & 0xffff0000u) : (1u | (rng() & 0xffff0000u));
            o.hasFalseTree0f = (rng() % 2 == 0) ? 0u : 1u;
            o.attrs[1] = static_cast<uint16_t>(rng() % 8);
            o.attrs[0x35] = static_cast<uint16_t>(static_cast<int16_t>(rng() % 200) - 100);
            o.category = static_cast<int16_t>(1 + (rng() % 5));
            o.facingNotch = static_cast<int32_t>(rng() % 8);
            o.footprint = {nullptr, nullptr, nullptr, 2.0f, 3.0f, 5.0f, 6.0f};
            const int32_t k = subjKinds[rng() % std::size(subjKinds)];
            for (int j = 0; j < 8; ++j) o.kindSeq[j] = k;
            objs.push_back(o);
        }
        for (int i = 0; i < 3; ++i) {
            if (rng() % 6 != 0) gState.tableObjects.push_back({10 + i, &objs[i]});
        }

        const size_t nEntries = 2 + (rng() % 5);
        std::vector<TSObjectNamedEntry> entries(nEntries);
        gState.entryPositions.clear();
        for (size_t i = 0; i < nEntries; ++i) {
            entries[i].mObjectId = static_cast<int16_t>(10 + (rng() % 4)); // 13 = missing
            entries[i].mFlags = static_cast<uint16_t>(rng());
            entries[i].mSlotIndex = static_cast<int32_t>(rng() % 3);
            entries[i].mFacing = static_cast<int32_t>(rng() % 8);
            entries[i].mContainmentSlot = static_cast<int16_t>(rng() % 4);
            const bool posOk = (rng() % 5 != 0);
            const float px = static_cast<float>(static_cast<int32_t>(rng() % 32) - 16) * 0.25f;
            const float py = static_cast<float>(static_cast<int32_t>(rng() % 32) - 16) * 0.25f;
            gState.entryPositions.push_back({posOk, {px, py, static_cast<int32_t>(rng() % 4)}});
        }

        const size_t nPairs = rng() % 6;
        std::vector<TSObjectNamedPair> pairs(nPairs);
        for (size_t i = 0; i < nPairs; ++i) {
            const int mode = static_cast<int>(rng() % 10);
            if (mode == 0) {
                pairs[i].mFirstEntry = -1;
                pairs[i].mSecondEntry = 0;
            } else if (mode == 1) {
                pairs[i].mFirstEntry = static_cast<int32_t>(nEntries);
                pairs[i].mSecondEntry = 0;
            } else if (mode == 2) {
                pairs[i].mFirstEntry = 0;
                pairs[i].mSecondEntry = -1;
            } else if (mode == 3) {
                pairs[i].mFirstEntry = 0;
                pairs[i].mSecondEntry = static_cast<int32_t>(nEntries);
            } else {
                pairs[i].mFirstEntry = static_cast<int32_t>(rng() % nEntries);
                pairs[i].mSecondEntry = static_cast<int32_t>(rng() % nEntries);
            }
        }

        gState.layer0Ok = (rng() % 3 != 0);
        gState.layer0Rects.clear();
        for (uint32_t r = 0; r < (rng() % 4); ++r) {
            const float x0 = static_cast<float>(static_cast<int32_t>(rng() % 16) - 8) * 0.5f;
            const float y0 = static_cast<float>(static_cast<int32_t>(rng() % 16) - 8) * 0.5f;
            gState.layer0Rects.push_back({x0, y0, x0 + (rng() % 3 ? 1.0f : 0.0f), y0 + (rng() % 3 ? 1.5f : -0.5f)});
        }
        gState.layer2Ok = (rng() % 3 != 0);
        gState.layer2Rects.clear();
        for (uint32_t r = 0; r < (rng() % 4); ++r) {
            const float x0 = static_cast<float>(static_cast<int32_t>(rng() % 16) - 8) * 0.5f;
            const float y0 = static_cast<float>(static_cast<int32_t>(rng() % 16) - 8) * 0.5f;
            gState.layer2Rects.push_back({x0, y0, x0 + (rng() % 3 ? 1.0f : 0.0f), y0 + (rng() % 3 ? 1.5f : -0.5f)});
        }

        FakeObject *sib = (rng() % 3 == 0) ? nullptr : &objs[0];
        if (!runCase("Fuzz", seed, entries, pairs, objs, sib, false)) return;
    }
}
