// Differential and populated 4-way cross-lifetime tests for cTSObject Slice 13a (lane 261220x):
//   - GZServiceAllocatorBase::AllocateShorts (0x194be0, src/rz/cGZAllocatorService.size.cpp)
//   - ObjectPlacement::PointOnByteTile (0x7e71c0, src/world/ObjectPlacement.cpp)
//   - ObjectPlacement::ObjectOnByteTile (0x7e9af0, src/world/ObjectPlacement.cpp)
//   - cTSObject::FillWordRange (0x52c3d0, src/ts/cTSObjectSlice13a.cpp)
//   - cTSObject::ReallocateWordArrayExact (0x47b8f0, src/ts/cTSObjectSlice13a.cpp)
//   - cTSObject::PlanRoute (slot 186, 0x541890, src/ts/cTSObjectSlice13a.cpp)
//   - cTSObject::TryStartQueuedAction (slot 204, 0x52e0f0, src/ts/cTSObjectSlice13a.cpp)
//
// Allocator boundaries verified from disassembly:
//   - mOwnerTable1 (+0x88) and mOwnerTable2 (+0x90): CRT operator new[] (0x8252b1) / operator delete[] (0x6c4b50).
//   - mObjectArrays (+0x198) outer buffer and mObjectArrayCursors (+0x1a4): CRT operator new (0x824632) / delete (0x824624).
//   - Each TSObjectWordArray element buffer inside mObjectArrays: GZ allocator service (0x10c95d4, slot 3 Allocate /
//     slot 4 Free) via AllocateShorts (0x194be0) / ReallocateWordArrayExact (0x47b8f0) / FreeThroughAllocatorService (0x197100).
//   - SnapState / SnapErrorReport (PointOnByteTile / ObjectOnByteTile): GZ allocator service.
//
// Narrowings (docs/verification.md):
//   - TryStartQueuedAction (0x52e0f0): when mOwnerTable1 or mOwnerTable2 grows, newly appended words
//     [oldCount..newCount-1] are left uninitialised by the original (0x52e293..0x52e2c6, 0x52e41e..0x52e456); we compare
//     preserved entries [0..min(oldCount, newCount)-1] and the new counts.
//   - TryStartQueuedAction (0x52e0f0): when mObjectArrays grows, MSVC 14.40 std::vector moves inner TSObjectWordArray
//     elements (0 extra GZ allocs) while the original copies them via 0x194be0 and frees the old buffers via 0x197100;
//     we compare final vector sizes, element contents, capacity >= 16, and verify 0 leaked blocks on both heaps + 4-way
//     cross-lifetime interoperability.
//   - PlanRoute (0x541890): inputs are valid game lot sizes (int32-representable GetWidthF/GetHeightF) and valid
//     non-null request / outPosition pointers.
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "gz/cIGZUnknown.h"
#include "hook/hooks.h"
#include "ifaces/cTSObject.h"
#include "rz/cGZAllocatorService.h"
#include "rz/cRZRandom.h"
#include "simantics/TreeSim.h"
#include "ts/cTSObject.h"
#include "world/ObjectPlacement.h"
#include "world/ObjectPlacementValidate.h"
#include "world/SnapState.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldIterators.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldService.h"

#include <algorithm>
#include <bit>
#include <climits>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <unordered_map>
#include <vector>

namespace {

template <typename Fn> void Set(void **vtable, size_t slot, Fn fn)
{
    vtable[slot] = reinterpret_cast<void *>(fn);
}

uint32_t FloatBits(float f)
{
    uint32_t bits = 0;
    std::memcpy(&bits, &f, sizeof(bits));
    return bits;
}

// ---- Call trace ----

std::vector<uint32_t> gTrace;

template <typename... Args> void Note(uint32_t tag, Args... args)
{
    difftest::NotCounted nc;
    gTrace.push_back(tag);
    (gTrace.push_back(static_cast<uint32_t>(args)), ...);
}

// ---- CRT heap bridge so image new/new[]/delete/delete[] share host CRT ----

void *__cdecl CrtNew(size_t n) { return ::operator new(n); }
void __cdecl CrtDelete(void *p) { ::operator delete(p); }
void *__cdecl CrtNewArr(size_t n) { return ::operator new[](n); }
void __cdecl CrtDeleteArr(void *p) { ::operator delete[](p); }

// ---- Tracked GZ allocator service fake (separate heap + leak & wrong-heap detector) ----

struct TrackedGzAllocator {
    void **vt = nullptr;
    std::unordered_map<void *, uint32_t> liveBlocks;
    uint32_t allocCount = 0;
    uint32_t freeCount = 0;
    bool wrongFree = false;
    bool logCalls = false;
};

void *gGzAllocVt[8];
TrackedGzAllocator *gActiveGzAlloc = nullptr;

uint32_t __fastcall GzAllocAddRef(void *, void *) { return 1; }
uint32_t __fastcall GzAllocRelease(void *, void *) { return 0; }

void *__fastcall GzAllocAllocate(void *, void *, uint32_t bytes)
{
    difftest::NotCounted nc;
    auto *const state = gActiveGzAlloc;
    void *const p = std::malloc(bytes ? bytes : 1u);
    if (state) {
        state->liveBlocks[p] = bytes;
        ++state->allocCount;
        if (state->logCalls) Note(0xA101, bytes);
    }
    return p;
}

void __fastcall GzAllocFree(void *, void *, void *mem)
{
    difftest::NotCounted nc;
    auto *const state = gActiveGzAlloc;
    if (!mem) return;
    if (state) {
        auto it = state->liveBlocks.find(mem);
        if (it == state->liveBlocks.end()) {
            state->wrongFree = true;
            return;
        }
        if (state->logCalls) Note(0xA102, it->second);
        state->liveBlocks.erase(it);
        ++state->freeCount;
    }
    std::free(mem);
}

void *__fastcall GzAllocReallocate(void *, void *, void *mem, uint32_t bytes)
{
    difftest::NotCounted nc;
    auto *const state = gActiveGzAlloc;
    if (mem && state) {
        auto it = state->liveBlocks.find(mem);
        if (it == state->liveBlocks.end()) {
            state->wrongFree = true;
            return nullptr;
        }
        state->liveBlocks.erase(it);
    }
    void *const p = std::realloc(mem, bytes ? bytes : 1u);
    if (state && p) state->liveBlocks[p] = bytes;
    return p;
}

struct TrackedGzScope {
    TrackedGzAllocator alloc;
    void **cachedCell = nullptr;
    int32_t *guardCell = nullptr;
    void *savedCached = nullptr;
    int32_t savedGuard = 0;
    TrackedGzAllocator *savedActive = nullptr;

    explicit TrackedGzScope(difftest::Context &ctx, bool log = false)
        : cachedCell(ctx.image.At<void *>(0x10c95d4)), guardCell(ctx.image.At<int32_t>(0x10c95d8)),
          savedCached(*cachedCell), savedGuard(*guardCell), savedActive(gActiveGzAlloc)
    {
        std::memset(gGzAllocVt, 0, sizeof(gGzAllocVt));
        Set(gGzAllocVt, 1, &GzAllocAddRef);
        Set(gGzAllocVt, 2, &GzAllocRelease);
        Set(gGzAllocVt, 3, &GzAllocAllocate);
        Set(gGzAllocVt, 4, &GzAllocFree);
        Set(gGzAllocVt, 5, &GzAllocReallocate);
        alloc.vt = gGzAllocVt;
        alloc.logCalls = log;
        gActiveGzAlloc = &alloc;
        *cachedCell = &alloc;
        *guardCell = INT32_MIN;
    }

    ~TrackedGzScope()
    {
        for (const auto &[ptr, _] : alloc.liveBlocks) std::free(ptr);
        alloc.liveBlocks.clear();
        gActiveGzAlloc = savedActive;
        *cachedCell = savedCached;
        *guardCell = savedGuard;
    }
};

// ============================================================================
// 1. GZServiceAllocatorBase::AllocateShorts (0x194be0)
// ============================================================================

void *gAllocShortFwVt[8];
void *gAllocShortSvcVt[8];
void *gAllocShortQueryOut = nullptr;
void *gAllocShortRetPtr = nullptr;

uint32_t __fastcall ShortSvcAddRef(void *, void *)
{
    Note(0x1001);
    return 1;
}
uint32_t __fastcall ShortSvcRelease(void *, void *)
{
    Note(0x1002);
    return 0;
}
void *__fastcall ShortSvcAllocate(void *self, void *, uint32_t bytes)
{
    Note(0x1003, bytes);
    return reinterpret_cast<void *>(reinterpret_cast<uintptr_t>(gAllocShortRetPtr) + (bytes & 0xffu) +
                                    (self == gAllocShortQueryOut ? 0x100u : 0x200u));
}
uint8_t __fastcall ShortFwGetService(void *, void *, uint32_t sid, uint32_t iid, void **out)
{
    Note(0x1004, sid, iid);
    *out = gAllocShortQueryOut;
    return gAllocShortQueryOut != nullptr ? 1 : 0;
}

DIFF_TEST(TSObjectSlice13a_AllocateShorts, 0x194be0)
{
    using Fn = void *(__cdecl *)(const void *, const uint32_t *);
    const Fn orig = ctx.Original<Fn>(0x194be0);

    std::memset(gAllocShortFwVt, 0, sizeof(gAllocShortFwVt));
    std::memset(gAllocShortSvcVt, 0, sizeof(gAllocShortSvcVt));
    Set(gAllocShortFwVt, 5, &ShortFwGetService);
    Set(gAllocShortSvcVt, 1, &ShortSvcAddRef);
    Set(gAllocShortSvcVt, 2, &ShortSvcRelease);
    Set(gAllocShortSvcVt, 3, &ShortSvcAllocate);

    struct StubObj {
        void **vt;
    };
    StubObj fw{gAllocShortFwVt};
    StubObj svc{gAllocShortSvcVt};
    StubObj cachedSvc{gAllocShortSvcVt};

    void **const fwGlobal = ctx.image.At<void *>(0x10c9378);
    void **const cached = ctx.image.At<void *>(0x10c95d4);
    int32_t *const guard = ctx.image.At<int32_t>(0x10c95d8);
    void *const savedFw = *fwGlobal;
    void *const savedCached = *cached;
    const int32_t savedGuard = *guard;

    const GZServiceAllocatorBase alloc{};
    std::mt19937 rng(0x194be0u);
    gAllocShortRetPtr = reinterpret_cast<void *>(0x12340000u);

    for (int firstUse = 0; firstUse < 2; ++firstUse) {
        for (int i = 0; i < 120; ++i) {
            const uint32_t count =
                i < 20 ? static_cast<uint32_t>(i) : (i % 4 ? (rng() % 0x10000u) : rng());
            void *ra = nullptr;
            void *rb = nullptr;
            void *ca = nullptr;
            void *cb = nullptr;
            std::vector<uint32_t> traceA;

            for (int side = 0; side < 2; ++side) {
                *fwGlobal = &fw;
                gAllocShortQueryOut = &svc;
                if (firstUse) {
                    *cached = nullptr;
                    *guard = 0;
                } else {
                    *cached = &cachedSvc;
                    *guard = INT32_MIN;
                }
                gTrace.clear();
                if (side == 0) {
                    ra = orig(&alloc, &count);
                    traceA = gTrace;
                    ca = *cached;
                } else {
                    rb = GZServiceAllocatorBase::AllocateShorts(alloc, count);
                    cb = *cached;
                }
            }
            ++ctx.cases;
            if (ra != rb || ca != cb || traceA != gTrace) {
                ctx.Fail("AllocateShorts firstUse=%d count=%u mismatch: r=%p/%p c=%p/%p", firstUse, count, ra, rb, ca,
                         cb);
            }
            if (firstUse && (*guard == 0 || *guard == -1)) {
                ctx.Fail("AllocateShorts firstUse: guard not marked initialized");
            }
        }
    }

    *fwGlobal = savedFw;
    *cached = savedCached;
    *guard = savedGuard;
}

// ============================================================================
// 2 & 3. ObjectPlacement::PointOnByteTile (0x7e71c0) & ObjectOnByteTile (0x7e9af0)
// ============================================================================

struct ByteTileWorldState {
    void **vt = nullptr;
    int32_t refs = 1;
    bool isInside = true;
    bool byteTile = false;
    bool useCoordMask = false;
    uint32_t insideMask = 0xffffffffu;
    uint32_t byteMask = 0u;
    uint32_t callIdx = 0;
};

void *gBtWorldVt[96];
void *gBtFwVt[8];
ByteTileWorldState *gBtWorld = nullptr;

uint32_t __fastcall BtWorldRelease(void *self, void *)
{
    auto *const w = static_cast<ByteTileWorldState *>(self);
    Note(0x2002);
    return static_cast<uint32_t>(--w->refs);
}

uint8_t __fastcall BtFwGetService(void *, void *, uint32_t sid, uint32_t iid, void **out)
{
    Note(0x2001, sid, iid);
    *out = gBtWorld;
    if (gBtWorld) ++gBtWorld->refs;
    return gBtWorld != nullptr ? 1 : 0;
}

bool __fastcall BtWorldIsInside(void *self, void *, const nTSWorld::WorldTile *tile)
{
    auto *const w = static_cast<ByteTileWorldState *>(self);
    Note(0x2010, static_cast<uint32_t>(tile->x), static_cast<uint32_t>(tile->y), static_cast<uint32_t>(tile->level));
    if (w->useCoordMask) {
        const uint32_t idx = w->callIdx & 31u;
        return ((w->insideMask >> idx) & 1u) != 0;
    }
    return w->isInside;
}

bool __fastcall BtWorldGetByteTile(void *self, void *, const nTSWorld::WorldTile *tile)
{
    auto *const w = static_cast<ByteTileWorldState *>(self);
    Note(0x2011, static_cast<uint32_t>(tile->x), static_cast<uint32_t>(tile->y), static_cast<uint32_t>(tile->level));
    if (w->useCoordMask) {
        const uint32_t idx = (w->callIdx++) & 31u;
        return ((w->byteMask >> idx) & 1u) != 0;
    }
    return w->byteTile;
}

struct SnapSummary {
    size_t count = 0;
    std::vector<uint32_t> words;
};

SnapSummary SummarizeSnap(const ObjectPlacement::SnapState &state)
{
    SnapSummary out;
    out.count = state.Reports().size();
    for (const auto &r : state.Reports()) {
        out.words.push_back(static_cast<uint32_t>(r.Code()));
        out.words.push_back(static_cast<uint32_t>(r.GetKind()));
        out.words.push_back(FloatBits(r.Position().x));
        out.words.push_back(FloatBits(r.Position().y));
        out.words.push_back(FloatBits(r.Position().z));
    }
    return out;
}

bool operator==(const SnapSummary &a, const SnapSummary &b) { return a.count == b.count && a.words == b.words; }

double __cdecl FakeGroundHeightAt(const nTSWorld::WorldPoint *pt)
{
    return static_cast<double>(pt->x) * 0.25 + static_cast<double>(pt->y) * 0.5 + static_cast<double>(pt->level);
}

DIFF_TEST(TSObjectSlice13a_PointOnByteTile, 0x7e71c0)
{
    using Fn = uint8_t(__cdecl *)(const float *, ObjectPlacement::SnapState *);
    const Fn orig = ctx.Original<Fn>(0x7e71c0);

    TrackedGzScope gz(ctx);
    shape::StandIn groundStand(0x7e4680, &worldheights::GroundHeightAt, &FakeGroundHeightAt);

    std::memset(gBtWorldVt, 0, sizeof(gBtWorldVt));
    std::memset(gBtFwVt, 0, sizeof(gBtFwVt));
    Set(gBtWorldVt, 2, &BtWorldRelease);
    Set(gBtWorldVt, 57, &BtWorldGetByteTile);
    Set(gBtWorldVt, 71, &BtWorldIsInside);
    Set(gBtFwVt, 5, &BtFwGetService);

    struct FwObj {
        void **vt;
    } fw{gBtFwVt};
    ByteTileWorldState world;
    world.vt = gBtWorldVt;
    gBtWorld = &world;

    void **const fwGlobal = ctx.image.At<void *>(0x10c9378);
    void **const worldCell = ctx.image.At<void *>(worldsvc::kWorldDbCell);
    void *const savedFw = *fwGlobal;
    void *const savedWorld = *worldCell;

    std::mt19937 rng(0x7e71c0u);
    const float coords[] = {-3.7f, -0.5f, 0.0f, 0.25f, 2.5f, 15.9f};

    for (int lazyInit = 0; lazyInit < 2; ++lazyInit) {
        for (int isInside = 0; isInside < 2; ++isInside) {
            for (int byteTile = 0; byteTile < 2; ++byteTile) {
                for (int withState = 0; withState < 2; ++withState) {
                    for (int rep = 0; rep < 4; ++rep) {
                        const float pos[3] = {
                            coords[rng() % 6],
                            coords[rng() % 6],
                            std::bit_cast<float>(static_cast<int32_t>((rng() % 5) - 1)),
                        };
                        uint8_t ra = 0;
                        uint8_t rb = 0;
                        int32_t refsA = 0;
                        int32_t refsB = 0;
                        SnapSummary snapA;
                        SnapSummary snapB;
                        std::vector<uint32_t> traceA;

                        for (int side = 0; side < 2; ++side) {
                            *fwGlobal = &fw;
                            *worldCell = lazyInit ? nullptr : &world;
                            world.refs = 1;
                            world.isInside = isInside != 0;
                            world.byteTile = byteTile != 0;
                            world.useCoordMask = false;
                            gTrace.clear();

                            ObjectPlacement::SnapState snap;
                            ObjectPlacement::SnapState *const snapPtr = withState ? &snap : nullptr;
                            if (side == 0) {
                                ra = orig(pos, snapPtr);
                                traceA = gTrace;
                                refsA = world.refs;
                                snapA = SummarizeSnap(snap);
                            } else {
                                rb = ObjectPlacement::PointOnByteTile(pos, snapPtr) ? 1 : 0;
                                refsB = world.refs;
                                snapB = SummarizeSnap(snap);
                            }
                        }
                        ++ctx.cases;
                        if (ra != rb || refsA != refsB || !(snapA == snapB) || traceA != gTrace ||
                            !gz.alloc.liveBlocks.empty() || gz.alloc.wrongFree) {
                            ctx.Fail("PointOnByteTile lazy=%d in=%d bt=%d st=%d mismatch: r=%u/%u refs=%d/%d live=%zu",
                                     lazyInit, isInside, byteTile, withState, ra, rb, refsA, refsB,
                                     gz.alloc.liveBlocks.size());
                        }
                    }
                }
            }
        }
    }

    *fwGlobal = savedFw;
    *worldCell = savedWorld;
    gBtWorld = nullptr;
}

// ---- ObjectOnByteTile (0x7e9af0) fakes ----

struct FakeByteSubject {
    void **vt = nullptr;
    uint16_t attr2a = 0;
    uint16_t attr52 = 0;
    bool qiReturns = false;
    void *qiOut = nullptr;
    bool slot107 = false;
    bool wantsByteTile = false;
    FootprintCache footprint{};
    std::vector<float> rects;
};

struct FakeBytePart {
    void **vt = nullptr;
    int32_t refs = 1;
    FakeBytePart *lead = nullptr;
    FakeBytePart *next = nullptr;
    FakeByteSubject *mainObj = nullptr;
    float offset[3] = {0.0f, 0.0f, 0.0f};
};

void *gBtSubjVt[160];
void *gBtPartVt[16];

bool __fastcall BtSubjQI(void *self, void *, uint32_t iid, void **out)
{
    auto *const s = static_cast<FakeByteSubject *>(self);
    Note(0x2100, iid);
    *out = s->qiOut;
    if (s->qiOut) {
        ++static_cast<FakeBytePart *>(s->qiOut)->refs;
    }
    return s->qiReturns;
}

uint16_t __fastcall BtSubjGetAttr(void *self, void *, uint32_t idx)
{
    auto *const s = static_cast<FakeByteSubject *>(self);
    Note(0x2101, idx);
    if (idx == 0x2a) return s->attr2a;
    if (idx == 0x52) return s->attr52;
    return 0;
}

void *__fastcall BtSubjGetFootprint(void *self, void *, void *pos, void *facing)
{
    auto *const s = static_cast<FakeByteSubject *>(self);
    const auto *p = static_cast<const float *>(pos);
    Note(0x2102, FloatBits(p[0]), FloatBits(p[1]), static_cast<uint32_t>(*static_cast<const int32_t *>(facing)));
    s->footprint.mBegin = s->rects.empty() ? nullptr : s->rects.data();
    s->footprint.mEnd = s->rects.empty() ? nullptr : (s->rects.data() + s->rects.size());
    s->footprint.mCapacity = s->footprint.mEnd;
    return &s->footprint;
}

bool __fastcall BtSubjSlot107(void *self, void *)
{
    auto *const s = static_cast<FakeByteSubject *>(self);
    Note(0x2103);
    return s->slot107;
}

bool __fastcall BtSubjAttr28Bit10(void *self, void *)
{
    auto *const s = static_cast<FakeByteSubject *>(self);
    Note(0x2104);
    return s->wantsByteTile;
}

uint32_t __fastcall BtPartRelease(void *self, void *)
{
    auto *const p = static_cast<FakeBytePart *>(self);
    Note(0x2110);
    return static_cast<uint32_t>(--p->refs);
}

void *__fastcall BtPartGetLead(void *self, void *)
{
    Note(0x2111);
    return static_cast<FakeBytePart *>(self)->lead;
}

void *__fastcall BtPartGetNext(void *self, void *)
{
    Note(0x2112);
    return static_cast<FakeBytePart *>(self)->next;
}

void *__fastcall BtPartGetMain(void *self, void *)
{
    Note(0x2113);
    return static_cast<FakeBytePart *>(self)->mainObj;
}

float *__cdecl FakePartOffsetFromLead(float *out, ifaces::ObjectTrackerHost *part, const int32_t *facing)
{
    const auto *const p = reinterpret_cast<const FakeBytePart *>(part);
    Note(0x2120, static_cast<uint32_t>(*facing));
    out[0] = p->offset[0];
    out[1] = p->offset[1];
    out[2] = p->offset[2];
    return out;
}

// Stand-in for PointOnByteTile inside ObjectOnByteTile test so we can drive arbitrary corner/part masks deterministically
// while still exercising real SnapState reporting.
uint32_t gFakePointMask = 0;
uint32_t gFakePointIdx = 0;
bool __cdecl StandPointOnByteTile(const float *position, ObjectPlacement::SnapState *state)
{
    Note(0x2130, FloatBits(position[0]), FloatBits(position[1]),
         static_cast<uint32_t>(std::bit_cast<int32_t>(position[2])), state != nullptr ? 1u : 0u);
    const bool hit = ((gFakePointMask >> (gFakePointIdx++ & 31u)) & 1u) != 0;
    if (hit && state) {
        state->Add(ObjectPlacement::SnapErrorReport(2, ObjectPlacement::kOnGround,
                                                    ObjectPlacement::Vec3{position[0], position[1], position[2]}));
    }
    return hit;
}

DIFF_TEST(TSObjectSlice13a_ObjectOnByteTile, 0x7e9af0)
{
    using Fn = uint8_t(__cdecl *)(void *, const float *, const int32_t *, ObjectPlacement::SnapState *);
    const Fn orig = ctx.Original<Fn>(0x7e9af0);

    TrackedGzScope gz(ctx);
    shape::StandIn groundStand(0x7e4680, &worldheights::GroundHeightAt, &FakeGroundHeightAt);
    shape::StandIn offsetStand(0x7e72b0, &ObjectPlacement::PartOffsetFromLead, &FakePartOffsetFromLead);
    shape::StandIn pointStand(0x7e71c0, &ObjectPlacement::PointOnByteTile, &StandPointOnByteTile);

    std::memset(gBtSubjVt, 0, sizeof(gBtSubjVt));
    std::memset(gBtPartVt, 0, sizeof(gBtPartVt));
    Set(gBtSubjVt, 0, &BtSubjQI);
    Set(gBtSubjVt, 13, &BtSubjGetAttr);
    Set(gBtSubjVt, 65, &BtSubjGetFootprint);
    Set(gBtSubjVt, 107, &BtSubjSlot107);
    Set(gBtSubjVt, 142, &BtSubjAttr28Bit10);
    Set(gBtPartVt, 2, &BtPartRelease);
    Set(gBtPartVt, 6, &BtPartGetLead);
    Set(gBtPartVt, 7, &BtPartGetNext);
    Set(gBtPartVt, 11, &BtPartGetMain);

    auto runCase = [&](const char *label, FakeByteSubject &subj, FakeBytePart *tracker, const float pos[3],
                       int32_t facing, uint32_t pointMask, bool withState) {
        uint8_t ra = 0;
        uint8_t rb = 0;
        int32_t refsA = 0;
        int32_t refsB = 0;
        SnapSummary snapA;
        SnapSummary snapB;
        std::vector<uint32_t> traceA;

        for (int side = 0; side < 2; ++side) {
            if (tracker) tracker->refs = 1;
            gFakePointMask = pointMask;
            gFakePointIdx = 0;
            gTrace.clear();
            ObjectPlacement::SnapState snap;
            ObjectPlacement::SnapState *const snapPtr = withState ? &snap : nullptr;
            if (side == 0) {
                ra = orig(&subj, pos, &facing, snapPtr);
                traceA = gTrace;
                refsA = tracker ? tracker->refs : 0;
                snapA = SummarizeSnap(snap);
            } else {
                rb = ObjectPlacement::ObjectOnByteTile(As<ifaces::cTSObject>(&subj), pos, &facing, snapPtr) ? 1 : 0;
                refsB = tracker ? tracker->refs : 0;
                snapB = SummarizeSnap(snap);
            }
        }
        ++ctx.cases;
        if (ra != rb || refsA != refsB || !(snapA == snapB) || traceA != gTrace ||
            !gz.alloc.liveBlocks.empty() || gz.alloc.wrongFree) {
            ctx.Fail("ObjectOnByteTile[%s] mismatch: r=%u/%u refs=%d/%d live=%zu", label, ra, rb, refsA, refsB,
                     gz.alloc.liveBlocks.size());
        }
        if (tracker && refsA != 1) {
            ctx.Fail("ObjectOnByteTile[%s]: tracker refcount leak (%d)", label, refsA);
        }
    };

    const float pos[3] = {4.5f, 7.25f, std::bit_cast<float>(int32_t{2})};
    const int32_t facing = 3;

    // A. Exempt via attr 0x2a bit 6 (0x40).
    {
        FakeByteSubject s;
        s.vt = gBtSubjVt;
        s.attr2a = 0x40;
        runCase("exempt", s, nullptr, pos, facing, 0xffffffffu, true);
        s.attr2a = 0xffff;
        runCase("exempt-allbits", s, nullptr, pos, facing, 0xffffffffu, false);
    }

    // B. Single-tile, slot107 == false: all 4 (wants, hit) x (state) + QI-false-with-out-set cleanup.
    for (int wants = 0; wants < 2; ++wants) {
        for (int hit = 0; hit < 2; ++hit) {
            for (int st = 0; st < 2; ++st) {
                FakeBytePart stray;
                stray.vt = gBtPartVt;
                FakeByteSubject s;
                s.vt = gBtSubjVt;
                s.slot107 = false;
                s.wantsByteTile = wants != 0;
                s.qiReturns = false;
                s.qiOut = (hit && st) ? &stray : nullptr;
                runCase("single-no-fp", s, s.qiOut ? &stray : nullptr, pos, facing, hit ? 1u : 0u, st != 0);
            }
        }
    }

    // C. Single-tile, slot107 == true: empty footprint, 1 rect (all 16 corner masks), 2 rects.
    for (int wants = 0; wants < 2; ++wants) {
        for (int st = 0; st < 2; ++st) {
            FakeByteSubject s;
            s.vt = gBtSubjVt;
            s.slot107 = true;
            s.wantsByteTile = wants != 0;
            runCase("fp-empty", s, nullptr, pos, facing, 0u, st != 0);

            s.rects = {1.0f, 2.0f, 3.0f, 4.0f};
            for (uint32_t mask = 0; mask < 16; ++mask) {
                runCase("fp-1rect", s, nullptr, pos, facing, mask, st != 0);
            }

            s.rects = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f};
            const uint32_t twoRectMasks[] = {0x00u, 0x0fu, 0xf0u, 0xffu, 0x1fu, 0x81u, 0xfeu};
            for (uint32_t mask : twoRectMasks) {
                runCase("fp-2rect", s, nullptr, pos, facing, mask, st != 0);
            }
        }
    }

    // D. Multi-tile path: 0 parts, 1 part, 3 parts with all combinations of wants/hits/state.
    {
        FakeBytePart tracker;
        tracker.vt = gBtPartVt;
        tracker.lead = nullptr;
        FakeByteSubject s;
        s.vt = gBtSubjVt;
        s.qiReturns = true;
        s.qiOut = &tracker;
        runCase("mt-0parts", s, &tracker, pos, facing, 0u, false);
        runCase("mt-0parts-st", s, &tracker, pos, facing, 0u, true);

        FakeByteSubject m0, m1, m2;
        m0.vt = m1.vt = m2.vt = gBtSubjVt;
        FakeBytePart p0, p1, p2;
        p0.vt = p1.vt = p2.vt = gBtPartVt;
        p0.mainObj = &m0;
        p0.offset[0] = 0.0f;
        p0.offset[1] = 0.0f;
        p0.offset[2] = std::bit_cast<float>(int32_t{0});
        p1.mainObj = &m1;
        p1.offset[0] = 1.0f;
        p1.offset[1] = -1.0f;
        p1.offset[2] = std::bit_cast<float>(int32_t{1});
        p2.mainObj = &m2;
        p2.offset[0] = 2.0f;
        p2.offset[1] = 0.5f;
        p2.offset[2] = std::bit_cast<float>(int32_t{-1});
        p0.next = &p1;
        p1.next = &p2;
        p2.next = nullptr;
        tracker.lead = &p0;

        for (uint32_t wantsMask = 0; wantsMask < 8; ++wantsMask) {
            m0.wantsByteTile = (wantsMask & 1u) != 0;
            m1.wantsByteTile = (wantsMask & 2u) != 0;
            m2.wantsByteTile = (wantsMask & 4u) != 0;
            for (uint32_t hitMask = 0; hitMask < 8; ++hitMask) {
                for (int st = 0; st < 2; ++st) {
                    runCase("mt-3parts", s, &tracker, pos, facing, hitMask, st != 0);
                }
            }
        }
    }
}

// ============================================================================
// 4. cTSObject::FillWordRange (0x52c3d0)
// ============================================================================

DIFF_TEST(TSObjectSlice13a_FillWordRange, 0x52c3d0)
{
    using Fn = void(__cdecl *)(int16_t *, int16_t *, const int32_t *);
    const Fn orig = ctx.Original<Fn>(0x52c3d0);

    const size_t lengths[] = {0, 1, 2, 3, 7, 8, 9, 15, 16, 17, 23, 24, 31, 32, 33};
    const int32_t values[] = {0, 1, -1, 0x00010000, 0x12345678, static_cast<int32_t>(0xffff8001u)};

    for (size_t len : lengths) {
        for (int32_t val : values) {
            std::vector<int16_t> bufA(len + 4, int16_t{0x5a5a});
            std::vector<int16_t> bufB = bufA;
            orig(bufA.data() + 2, bufA.data() + 2 + len, &val);
            cTSObject::FillWordRange(bufB.data() + 2, bufB.data() + 2 + len, &val);
            ++ctx.cases;
            if (bufA != bufB) {
                ctx.Fail("FillWordRange len=%zu val=0x%x mismatch", len, static_cast<uint32_t>(val));
            }
        }
    }

    // Aliasing cases: value pointer inside [first, last) (at start, middle, and last-1).
    for (size_t len : {size_t{2}, size_t{10}, size_t{20}}) {
        for (size_t aliasIdx : {size_t{0}, len / 2, len - 2}) {
            std::vector<int16_t> bufA(len + 4);
            for (size_t i = 0; i < bufA.size(); ++i) bufA[i] = static_cast<int16_t>(0x100 + i);
            std::vector<int16_t> bufB = bufA;
            const auto *valA = reinterpret_cast<const int32_t *>(bufA.data() + 2 + aliasIdx);
            const auto *valB = reinterpret_cast<const int32_t *>(bufB.data() + 2 + aliasIdx);
            orig(bufA.data() + 2, bufA.data() + 2 + len, valA);
            cTSObject::FillWordRange(bufB.data() + 2, bufB.data() + 2 + len, valB);
            ++ctx.cases;
            if (bufA != bufB) {
                ctx.Fail("FillWordRange alias len=%zu idx=%zu mismatch", len, aliasIdx);
            }
        }
    }
}

// ============================================================================
// 5. cTSObject::ReallocateWordArrayExact (0x47b8f0) + 4-way cross-lifetime
// ============================================================================

DIFF_TEST(TSObjectSlice13a_ReallocateWordArrayExact, 0x47b8f0)
{
    using Fn = void(__thiscall *)(TSObjectWordArray *, const uint32_t *);
    using DestroyRangeFn = void(__cdecl *)(TSObjectWordArray *, TSObjectWordArray *, void *);
    const Fn orig = ctx.Original<Fn>(0x47b8f0);
    const DestroyRangeFn origDestroy = ctx.Original<DestroyRangeFn>(0x52ba40);

    TrackedGzScope gz(ctx, true);

    const size_t initSizes[] = {0, 1, 5, 12};
    const uint32_t newCaps[] = {1, 8, 16, 24};

    for (size_t initSz : initSizes) {
        for (uint32_t cap : newCaps) {
            if (cap < initSz) continue;
            std::vector<int16_t> outA;
            std::vector<int16_t> outB;
            size_t capA = 0;
            size_t capB = 0;
            std::vector<uint32_t> traceA;
            std::vector<uint32_t> traceB;

            for (int side = 0; side < 2; ++side) {
                TSObjectWordArray vec;
                for (size_t i = 0; i < initSz; ++i) vec.push_back(static_cast<int16_t>(100 + i * 7));
                gTrace.clear();
                if (side == 0) {
                    orig(&vec, &cap);
                    traceA = gTrace;
                    outA.assign(vec.begin(), vec.end());
                    capA = vec.capacity();
                } else {
                    cTSObject::ReallocateWordArrayExact(&vec, nullptr, &cap);
                    traceB = gTrace;
                    outB.assign(vec.begin(), vec.end());
                    capB = vec.capacity();
                }
            }
            ++ctx.cases;
            if (outA != outB || capA != capB || traceA != traceB || !gz.alloc.liveBlocks.empty() ||
                gz.alloc.wrongFree) {
                ctx.Fail("ReallocateWordArrayExact init=%zu cap=%u mismatch: cap=%zu/%zu live=%zu wrong=%d", initSz,
                         cap, capA, capB, gz.alloc.liveBlocks.size(), gz.alloc.wrongFree ? 1 : 0);
            }
        }
    }

    // 4-way populated cross-lifetime test:
    //   (1) Original reallocates -> ours pushes/grows -> ours destroys
    //   (2) Ours reallocates -> original reallocates -> original destroys (0x52ba40)
    gz.alloc.logCalls = false;
    {
        TSObjectWordArray a;
        const uint32_t c1 = 16;
        orig(&a, &c1);
        for (int16_t v = 1; v <= 10; ++v) a.push_back(v);
        const uint32_t c2 = 32;
        cTSObject::ReallocateWordArrayExact(&a, nullptr, &c2);
        if (a.size() != 10 || a.capacity() != 32 || a[0] != 1 || a[9] != 10) {
            ctx.Fail("ReallocateWordArrayExact cross-lifetime (orig->ours) content mismatch");
        }
    }
    ++ctx.cases;
    if (!gz.alloc.liveBlocks.empty() || gz.alloc.wrongFree) {
        ctx.Fail("ReallocateWordArrayExact cross-lifetime (orig->ours) leak/wrongFree");
    }

    {
        TSObjectWordArray b;
        for (int16_t v = 10; v <= 16; ++v) b.push_back(v);
        const uint32_t c1 = 20;
        cTSObject::ReallocateWordArrayExact(&b, nullptr, &c1);
        const uint32_t c2 = 40;
        orig(&b, &c2);
        if (b.size() != 7 || b.capacity() != 40 || b[0] != 10 || b[6] != 16) {
            ctx.Fail("ReallocateWordArrayExact cross-lifetime (ours->orig) content mismatch");
        }
        origDestroy(&b, &b + 1, nullptr);
    }
    ++ctx.cases;
    if (!gz.alloc.liveBlocks.empty() || gz.alloc.wrongFree) {
        ctx.Fail("ReallocateWordArrayExact cross-lifetime (ours->orig) leak/wrongFree");
    }
}

// ============================================================================
// 6. cTSObject::PlanRoute (slot 186, 0x541890)
// ============================================================================

struct PlanRouteEnv {
    // WorldDB
    float widthF = 10.0f;
    float heightF = 10.0f;
    float heightF2 = 10.0f;
    int heightCalls = 0;
    uint32_t deckValue = 0;
    bool isDeck = false;
    bool hasFloor = true;
    bool insideAll = true;
    int insideFailAfter = -1; // if >= 0, IsInside returns false once insideCalls >= this
    int insideFailUntil = -1; // if >= 0, IsInside returns false while insideCalls < this
    int insideCalls = 0;
    int32_t countObjects = 0;
    bool byteTile = false;
    // Partitions / WallGraph
    bool hasWallGraph = true;
    bool wallCrosses = false;
    bool wallOnDiagonal = false;
    int16_t startRoom = 1;
    int16_t candRoom = 1;
    int roomCalls = 0;
    // Toolbar
    bool flag9dClear = false;
    // Subject
    uint16_t attr2a = 0x105u;
    uint16_t attr17 = 0;
    int32_t facingNotch = 2;
    int32_t facingNotchReturn2 = 5;
    int facingCalls = 0;
    uint8_t forwardsPrims = 0;
    // Tile objects
    std::vector<void *> tileObjs;
    // Placement callbacks
    int validateAcceptOnCall = 0; // -1 = never accept; -2 = accept all calls
    int validateCalls = 0;
    int validatePosAcceptOnCall = 0; // -1 = never accept; -2 = accept all calls
    int validatePosCalls = 0;
    bool objectOnByteTile = false;
    int objectOnByteTileCalls = 0;
    int objectOnByteTileMask = 0; // bit i => true on call i if useObjectOnByteTileMask
    bool useObjectOnByteTileMask = false;
    // Recording visited tiles (for spiral / line verification)
    std::vector<int32_t> visitedXY;
} gPr;

struct PrStubObj {
    void **vt = nullptr;
    bool slot144 = true;
};

void *gPrWorldVt[96];
void *gPrPartVt[90];
void *gPrGraphVt[26];
void *gPrToolbarVt[60];
void *gPrSimSysVt[64];
void *gPrSubjVt[190];
void *gPrOccVt[160];

PrStubObj gPrWorld{gPrWorldVt};
PrStubObj gPrPart{gPrPartVt};
PrStubObj gPrGraph{gPrGraphVt};
PrStubObj gPrToolbar{gPrToolbarVt};
PrStubObj gPrSimSys{gPrSimSysVt};
cRZRandom gPrRng;

float __fastcall PrGetWidthF(void *, void *)
{
    Note(0x3001);
    return gPr.widthF;
}
float __fastcall PrGetHeightF(void *, void *)
{
    Note(0x3002);
    return (gPr.heightCalls++ == 0) ? gPr.heightF : gPr.heightF2;
}
void *__fastcall PrGetPartitions(void *, void *)
{
    Note(0x3003);
    return &gPrPart;
}
bool __fastcall PrHasAnyFloor(void *, void *, const nTSWorld::WorldTile *t, int8_t mask, bool vis)
{
    Note(0x3004, static_cast<uint32_t>(t->x), static_cast<uint32_t>(t->y), static_cast<uint32_t>(t->level),
         static_cast<uint32_t>(static_cast<uint8_t>(mask)), vis ? 1u : 0u);
    return gPr.hasFloor;
}
bool __fastcall PrGetByteTile(void *, void *, const nTSWorld::WorldTile *t)
{
    Note(0x3005, static_cast<uint32_t>(t->x), static_cast<uint32_t>(t->y), static_cast<uint32_t>(t->level));
    return gPr.byteTile;
}
uint32_t __fastcall PrGetDeckFoundation(void *, void *, const nTSWorld::WorldTile *t)
{
    Note(0x3006, static_cast<uint32_t>(t->x), static_cast<uint32_t>(t->y), static_cast<uint32_t>(t->level),
         static_cast<uint32_t>(static_cast<uint8_t>(t->segments)));
    return gPr.deckValue;
}
int32_t __fastcall PrCountObjects(void *, void *, const nTSWorld::WorldTile *t)
{
    Note(0x3007, static_cast<uint32_t>(t->x), static_cast<uint32_t>(t->y));
    return gPr.countObjects;
}
bool __fastcall PrIsInside(void *, void *, const nTSWorld::WorldTile *t)
{
    const int idx = gPr.insideCalls++;
    gPr.visitedXY.push_back(t->x);
    gPr.visitedXY.push_back(t->y);
    Note(0x3008, static_cast<uint32_t>(t->x), static_cast<uint32_t>(t->y), static_cast<uint32_t>(t->level));
    if (!gPr.insideAll) return false;
    if (gPr.insideFailUntil >= 0 && idx < gPr.insideFailUntil) return false;
    if (gPr.insideFailAfter >= 0 && idx >= gPr.insideFailAfter) return false;
    return true;
}

void *__fastcall PrGraphForKind(void *, void *, int32_t kind)
{
    Note(0x3010, static_cast<uint32_t>(kind));
    return gPr.hasWallGraph ? &gPrGraph : nullptr;
}
bool __fastcall PrWallOnDiagonal(void *, void *, const worlditer::TileCoord *c)
{
    Note(0x3011, static_cast<uint32_t>(c->x), static_cast<uint32_t>(c->y), static_cast<uint32_t>(c->level));
    return gPr.wallOnDiagonal;
}
int16_t __fastcall PrGetRoomAtPosition(void *, void *, const float *pos, int32_t kind, bool exact)
{
    Note(0x3012, FloatBits(pos[0]), FloatBits(pos[1]), static_cast<uint32_t>(std::bit_cast<int32_t>(pos[2])),
         static_cast<uint32_t>(kind), exact ? 1u : 0u);
    return (gPr.roomCalls++ == 0) ? gPr.startRoom : gPr.candRoom;
}
bool __fastcall PrAnyWallCrosses(void *, void *, const float *a, const float *b, float *s, float *h, float *n)
{
    Note(0x3013, FloatBits(a[0]), FloatBits(a[1]), FloatBits(b[0]), FloatBits(b[1]), s ? 1u : 0u, h ? 1u : 0u,
         n ? 1u : 0u);
    return gPr.wallCrosses;
}
bool __fastcall PrToolbarFlag9DClear(void *, void *)
{
    Note(0x3014);
    return gPr.flag9dClear;
}
cRZRandom *__fastcall PrSimSysGetRandom(void *, void *)
{
    Note(0x3015);
    return &gPrRng;
}

uint16_t __fastcall PrSubjGetAttr(void *, void *, uint32_t idx)
{
    Note(0x3020, idx);
    if (idx == 0x2a) return gPr.attr2a;
    if (idx == 0x17) return gPr.attr17;
    return 0;
}
void __fastcall PrSubjSetAttr(void *, void *, uint32_t idx, uint16_t val)
{
    Note(0x3021, idx, val);
    if (idx == 0x2a) gPr.attr2a = val;
}
uint32_t __fastcall PrSubjGetFacingNotch(void *, void *)
{
    const int idx = gPr.facingCalls++;
    Note(0x3022, static_cast<uint32_t>(idx));
    return static_cast<uint32_t>(idx == 0 ? gPr.facingNotch : gPr.facingNotchReturn2);
}
uint8_t __fastcall PrSubjForwardsPrimitives(void *, void *)
{
    Note(0x3023);
    return gPr.forwardsPrims;
}
bool __fastcall PrOccSlot144(void *self, void *)
{
    auto *const o = static_cast<PrStubObj *>(self);
    Note(0x3024, o->slot144 ? 1u : 0u);
    return o->slot144;
}

bool __cdecl PrStandIsDeckFoundation(const uint32_t *key)
{
    Note(0x3030, *key);
    return gPr.isDeck;
}
void *__cdecl PrStandTileObject(int32_t index, const nTSWorld::WorldTile *tile, int32_t footprints)
{
    Note(0x3031, static_cast<uint32_t>(index), static_cast<uint32_t>(tile->x), static_cast<uint32_t>(tile->y),
         static_cast<uint32_t>(footprints));
    if (index < 0 || static_cast<size_t>(index) >= gPr.tileObjs.size()) return nullptr;
    return gPr.tileObjs[static_cast<size_t>(index)];
}
bool __cdecl PrStandObjectOnByteTile(ifaces::cTSObject *, const float *pos, const int32_t *facing,
                                     ObjectPlacement::SnapState *st)
{
    const int idx = gPr.objectOnByteTileCalls++;
    Note(0x3032, FloatBits(pos[0]), FloatBits(pos[1]), static_cast<uint32_t>(std::bit_cast<int32_t>(pos[2])),
         static_cast<uint32_t>(*facing), st ? 1u : 0u);
    if (gPr.useObjectOnByteTileMask) return ((gPr.objectOnByteTileMask >> (idx & 31)) & 1) != 0;
    return gPr.objectOnByteTile;
}
bool __cdecl PrStandValidate(ifaces::cTSObject *, const float *pos, const int32_t *facing, float size, float size2,
                             uint32_t word, ObjectPlacement::SnapState *st)
{
    const int idx = gPr.validateCalls++;
    Note(0x3033, FloatBits(pos[0]), FloatBits(pos[1]), static_cast<uint32_t>(std::bit_cast<int32_t>(pos[2])),
         static_cast<uint32_t>(*facing), FloatBits(size), FloatBits(size2), word, st ? 1u : 0u);
    return gPr.validateAcceptOnCall == -2 || (gPr.validateAcceptOnCall >= 0 && idx == gPr.validateAcceptOnCall);
}
bool __cdecl PrStandValidatePosition(ifaces::cTSObject *, const float *pos, float size, float size2, uint32_t word,
                                     ObjectPlacement::SnapState *st)
{
    const int idx = gPr.validatePosCalls++;
    Note(0x3034, FloatBits(pos[0]), FloatBits(pos[1]), static_cast<uint32_t>(std::bit_cast<int32_t>(pos[2])),
         FloatBits(size), FloatBits(size2), word, st ? 1u : 0u);
    return gPr.validatePosAcceptOnCall == -2 ||
           (gPr.validatePosAcceptOnCall >= 0 && idx == gPr.validatePosAcceptOnCall);
}

DIFF_TEST(TSObjectSlice13a_PlanRoute, 0x541890)
{
    using Fn = uint8_t(__thiscall *)(cTSObject *, const cTSObject::RouteRequest *, nTSWorld::WorldPoint *, int32_t *);
    const Fn orig = ctx.Original<Fn>(0x541890);

    std::memset(gPrWorldVt, 0, sizeof(gPrWorldVt));
    std::memset(gPrPartVt, 0, sizeof(gPrPartVt));
    std::memset(gPrGraphVt, 0, sizeof(gPrGraphVt));
    std::memset(gPrToolbarVt, 0, sizeof(gPrToolbarVt));
    std::memset(gPrSimSysVt, 0, sizeof(gPrSimSysVt));
    std::memset(gPrSubjVt, 0, sizeof(gPrSubjVt));
    std::memset(gPrOccVt, 0, sizeof(gPrOccVt));

    Set(gPrWorldVt, 39, &PrGetPartitions);
    Set(gPrWorldVt, 53, &PrHasAnyFloor);
    Set(gPrWorldVt, 57, &PrGetByteTile);
    Set(gPrWorldVt, 58, &PrGetDeckFoundation);
    Set(gPrWorldVt, 65, &PrCountObjects);
    Set(gPrWorldVt, 71, &PrIsInside);
    Set(gPrWorldVt, 79, &PrGetWidthF);
    Set(gPrWorldVt, 80, &PrGetHeightF);
    Set(gPrPartVt, 40, &PrGraphForKind);
    Set(gPrPartVt, 47, &PrWallOnDiagonal);
    Set(gPrPartVt, 80, &PrGetRoomAtPosition);
    Set(gPrGraphVt, 19, &PrAnyWallCrosses);
    Set(gPrToolbarVt, 55, &PrToolbarFlag9DClear);
    Set(gPrSimSysVt, 55, &PrSimSysGetRandom);
    Set(gPrSubjVt, 13, &PrSubjGetAttr);
    Set(gPrSubjVt, 14, &PrSubjSetAttr);
    Set(gPrSubjVt, 43, &PrSubjGetFacingNotch);
    Set(gPrSubjVt, 104, &PrSubjForwardsPrimitives);
    Set(gPrOccVt, 144, &PrOccSlot144);

    // Patch global caches for GetWorldDB (0x10cc298) and GetCachedSingletonB (0x10cc28c).
    void **const worldDbCache = ctx.image.At<void *>(0x10cc298);
    void **const toolbarCache = ctx.image.At<void *>(0x10cc28c);
    void *const savedWorldDb = *worldDbCache;
    void *const savedToolbar = *toolbarCache;
    *worldDbCache = &gPrWorld;
    *toolbarCache = &gPrToolbar;

    shape::StandIn deckStand(0x7e24f0, &worldcatalog::IsDeckFoundation, &PrStandIsDeckFoundation);
    shape::StandIn tileObjStand(0x7e3690, &worldobjects::TileObject, &PrStandTileObject);
    shape::StandIn byteTileStand(0x7e9af0, &ObjectPlacement::ObjectOnByteTile, &PrStandObjectOnByteTile);
    shape::StandIn validateStand(0x7e8c60, &ObjectPlacement::Validate, &PrStandValidate);
    shape::StandIn valPosStand(0x7e8c10, &ObjectPlacement::ValidatePosition, &PrStandValidatePosition);

    alignas(16) uint8_t objBuf[sizeof(cTSObject)];

    auto runCase = [&](const char *label, const PlanRouteEnv &env, const cTSObject::RouteRequest &req, bool withFacing,
                       uint32_t rngSeed = 0x12345u) {
        uint8_t ra = 0;
        uint8_t rb = 0;
        nTSWorld::WorldPoint posA{-99.0f, -99.0f, -99};
        nTSWorld::WorldPoint posB{-99.0f, -99.0f, -99};
        int32_t facA = -77;
        int32_t facB = -77;
        uint16_t attr2aA = 0;
        uint16_t attr2aB = 0;
        std::vector<uint32_t> traceA;
        std::vector<int32_t> visitedA;

        for (int side = 0; side < 2; ++side) {
            gPr = env;
            gPr.visitedXY.clear();
            gPrRng.Seed(rngSeed);
            std::memset(objBuf, 0, sizeof(objBuf));
            auto *const obj = reinterpret_cast<cTSObject *>(objBuf);
            void *const vtPtr = gPrSubjVt;
            std::memcpy(obj, &vtPtr, sizeof(vtPtr));
            // Place gPrSimSys at mTreeSim.mServiceC (object + 0x48) without AddRef/Release.
            void *const simSysPtr = &gPrSimSys;
            std::memcpy(objBuf + 0x48, &simSysPtr, sizeof(simSysPtr));

            gTrace.clear();
            nTSWorld::WorldPoint outPos{-99.0f, -99.0f, -99};
            int32_t outFac = -77;
            int32_t *const facPtr = withFacing ? &outFac : nullptr;

            if (side == 0) {
                ra = orig(obj, &req, &outPos, facPtr);
                posA = outPos;
                facA = outFac;
                attr2aA = gPr.attr2a;
                traceA = gTrace;
                visitedA = gPr.visitedXY;
            } else {
                rb = obj->cTSObject::PlanRoute(&req, &outPos, facPtr) ? 1 : 0;
                posB = outPos;
                facB = outFac;
                attr2aB = gPr.attr2a;
            }
        }

        ++ctx.cases;
        if (ra != rb || FloatBits(posA.x) != FloatBits(posB.x) || FloatBits(posA.y) != FloatBits(posB.y) ||
            posA.level != posB.level || facA != facB || attr2aA != attr2aB || traceA != gTrace ||
            visitedA != gPr.visitedXY) {
            ctx.Fail("PlanRoute[%s] mismatch: r=%u/%u pos=(%g,%g,%d)/(%g,%g,%d) fac=%d/%d attr=0x%x/0x%x trace=%zu/%zu",
                     label, ra, rb, posA.x, posA.y, posA.level, posB.x, posB.y, posB.level, facA, facB, attr2aA,
                     attr2aB, traceA.size(), gTrace.size());
        }
    };

    auto baseReq = []() {
        cTSObject::RouteRequest r{};
        r.mHasOrigin = 1;
        r.mX = 5 << 16;
        r.mY = 5 << 16;
        r.mLevel = 1;
        r.mDirection = -1;
        r.mSameRoom = 0;
        r.mAvoidOccupied = 0;
        r.mAvoidWalls = 0;
        r.mRespectByteTiles = 0;
        r.mClearAttr2aBit8 = 0;
        r.mUseMargin = 0;
        r.mApproachRotation = -1;
        r.mDestFacingNotch = 0;
        r.mAllowedDirectionsMask = 0xff;
        return r;
    };

    // 1. maxDim <= 0 (skips loop, restores attr 0x2a, returns false) + heightF > widthF (calls GetHeightF twice).
    {
        PlanRouteEnv e;
        e.widthF = 0.0f;
        e.heightF = 0.0f;
        auto r = baseReq();
        r.mClearAttr2aBit8 = 1;
        runCase("zero-dim", e, r, true);

        e.widthF = 4.0f;
        e.heightF = 6.0f;
        e.heightF2 = 7.0f;
        runCase("tall-lot", e, r, true);
    }

    // 2. Origin absent (mHasOrigin = 0), tile clamping low (< 1) and high (>= maxDim - 1).
    {
        PlanRouteEnv e;
        e.widthF = 8.0f;
        e.heightF = 8.0f;
        auto r = baseReq();
        r.mHasOrigin = 0;
        runCase("no-origin", e, r, false);

        r.mHasOrigin = 1;
        r.mX = 20 << 16;
        r.mY = -5 << 16;
        runCase("clamp-hi-lo", e, r, false);

        r.mX = -3 << 16;
        r.mY = 25 << 16;
        runCase("clamp-lo-hi", e, r, false);
    }

    // 3. Deck-foundation level lift (startTileLevel < 0, mSameRoom = 0 vs 1, isDeck = true/false, hasFloor = true/false).
    for (int sameRoom = 0; sameRoom < 2; ++sameRoom) {
        for (int isDeck = 0; isDeck < 2; ++isDeck) {
            for (int hasFloor = 0; hasFloor < 2; ++hasFloor) {
                PlanRouteEnv e;
                e.isDeck = isDeck != 0;
                e.hasFloor = hasFloor != 0;
                e.deckValue = isDeck ? 3u : 0u;
                auto r = baseReq();
                r.mLevel = 0; // TileBytesToFloats gives level = 0 - 1 = -1 (< 0!)
                r.mSameRoom = static_cast<uint8_t>(sameRoom);
                runCase("deck-lift", e, r, false);
            }
        }
    }

    // 4. Filter checks: WallOnDiagonal, mAvoidOccupied (null, self, slot144=true, slot144=false),
    //    mAvoidWalls (null graph, wallCrosses=true/false), mSameRoom (match, mismatch, -1 vs 0xffff),
    //    mRespectByteTiles x Flag9DClear x GetByteTile.
    {
        PlanRouteEnv e;
        e.widthF = 2.0f;
        e.heightF = 2.0f;
        e.insideFailAfter = 1; // let 1 inside tile run, then missCount hits maxMisses
        e.wallOnDiagonal = true;
        auto r = baseReq();
        r.mClearAttr2aBit8 = 1;
        runCase("wall-diag-fail", e, r, false);

        e.wallOnDiagonal = false;
        PrStubObj occAllow{gPrOccVt, true};
        PrStubObj occBlock{gPrOccVt, false};
        r.mAvoidOccupied = 1;
        e.countObjects = 0;
        runCase("occ-zero", e, r, false);
        e.countObjects = 3;
        e.tileObjs = {nullptr, reinterpret_cast<void *>(objBuf), &occAllow};
        runCase("occ-allow", e, r, false);
        e.tileObjs = {&occAllow, &occBlock, &occAllow};
        runCase("occ-block", e, r, false);

        r.mAvoidOccupied = 0;
        r.mAvoidWalls = 1;
        e.hasWallGraph = false;
        runCase("walls-nullgraph", e, r, false);
        e.hasWallGraph = true;
        e.wallCrosses = true;
        runCase("walls-cross", e, r, false);
        e.wallCrosses = false;
        runCase("walls-clear", e, r, false);

        r.mAvoidWalls = 0;
        r.mSameRoom = 1;
        e.startRoom = 7;
        e.candRoom = 7;
        runCase("room-match", e, r, false);
        e.candRoom = 8;
        runCase("room-mismatch", e, r, false);
        e.startRoom = -1;
        e.candRoom = -1;
        runCase("room-neg1-mismatch", e, r, false);

        r.mSameRoom = 0;
        r.mRespectByteTiles = 1;
        e.byteTile = true;
        e.flag9dClear = false;
        runCase("bytetile-blocked", e, r, false);
        e.flag9dClear = true;
        runCase("bytetile-override", e, r, false);
        e.flag9dClear = false;
        e.byteTile = false;
        runCase("bytetile-clear", e, r, false);
    }

    // 5. Path A (outFacing != null && mAllowedDirectionsMask != 0):
    //    ForwardsPrimitives x attr17 (<2 vs >=2), negative mDestFacingNotch, partial direction mask,
    //    ObjectOnByteTile blocking mid-loop, Validate succeeding on later k, mUseMargin=1.
    for (int fwd = 0; fwd < 2; ++fwd) {
        for (int a17 = 0; a17 < 2; ++a17) {
            for (int margin = 0; margin < 2; ++margin) {
                PlanRouteEnv e;
                e.widthF = 2.0f;
                e.heightF = 2.0f;
                e.insideFailAfter = 1;
                e.forwardsPrims = static_cast<uint8_t>(fwd);
                e.attr17 = static_cast<uint16_t>(a17 ? 2 : 1);
                e.validateAcceptOnCall = 1;
                auto r = baseReq();
                r.mUseMargin = static_cast<uint8_t>(margin);
                r.mDestFacingNotch = -3;
                r.mAllowedDirectionsMask = 0x55;
                runCase("pathA-combo", e, r, true, 0x99u + fwd * 7u + a17 * 3u);
            }
        }
    }
    // Path A with ObjectOnByteTile failing on k=0 or k=1 (sets byteTileOk = false and finishes loop).
    {
        PlanRouteEnv e;
        e.widthF = 2.0f;
        e.heightF = 2.0f;
        e.insideFailAfter = 1;
        e.forwardsPrims = 1;
        e.useObjectOnByteTileMask = true;
        e.objectOnByteTileMask = 1; // fail on first call
        e.validateAcceptOnCall = 0;
        auto r = baseReq();
        r.mRespectByteTiles = 1;
        runCase("pathA-byt-fail0", e, r, true);
        e.objectOnByteTileMask = 0; // pass all
        runCase("pathA-byt-pass", e, r, true);
        e.flag9dClear = true;
        e.objectOnByteTileMask = 0xff;
        runCase("pathA-byt-9dclear", e, r, true);
    }

    // 6. Path B (outFacing == null OR mAllowedDirectionsMask == 0):
    //    ObjectOnByteTile block/pass, ValidatePosition, outFacing non-null with mask == 0 (calls GetFacingNotch twice!).
    {
        PlanRouteEnv e;
        e.widthF = 2.0f;
        e.heightF = 2.0f;
        e.insideFailAfter = 1;
        e.forwardsPrims = 1;
        e.objectOnByteTile = true;
        auto r = baseReq();
        r.mRespectByteTiles = 1;
        r.mAllowedDirectionsMask = 0;
        runCase("pathB-byt-block", e, r, true);
        e.objectOnByteTile = false;
        runCase("pathB-mask0-with-fac", e, r, true);
        runCase("pathB-null-fac", e, r, false);
        e.flag9dClear = true;
        e.objectOnByteTile = true;
        runCase("pathB-9dclear", e, r, false);
    }

    // 7. Initial-tile octant nudge (both Path A and Path B; both tile changed and tile clamped-unchanged).
    for (int pathB = 0; pathB < 2; ++pathB) {
        for (int16_t appr : {int16_t{0}, int16_t{3}, int16_t{9}}) {
            PlanRouteEnv e;
            e.widthF = 10.0f;
            e.heightF = 10.0f;
            e.validateAcceptOnCall = -2;
            e.validatePosAcceptOnCall = -2;
            auto r = baseReq();
            r.mX = (5 << 16) + 0x2000;
            r.mY = (5 << 16) + 0x2000;
            r.mApproachRotation = appr;
            runCase("nudge-move", e, r, pathB == 0);

            // Clamped at corner (1, 1) with approachDir = 7 (SW: -1, -1) -> clamped back to (1, 1), no restart!
            r.mX = 1 << 16;
            r.mY = 1 << 16;
            r.mApproachRotation = 7;
            runCase("nudge-clamped-same", e, r, pathB == 0);
        }
    }

    // 8. All 9 StepSpiral arms (-1, 0..7) over 30 consecutive tiles each!
    for (int16_t arm = -1; arm <= 7; ++arm) {
        PlanRouteEnv e;
        e.widthF = 2.0f;
        e.heightF = 2.0f; // maxMisses = 16
        e.insideFailAfter = 30;
        e.validatePosAcceptOnCall = -1;
        auto r = baseReq();
        r.mX = 5 << 16;
        r.mY = 5 << 16;
        r.mDirection = -1;
        r.mApproachRotation = arm;
        runCase("spiral-arm", e, r, false);
    }

    // 9. Alternating linear search (mDirection = 0..7) over 12 consecutive tiles each!
    for (int32_t dir = 0; dir < 8; ++dir) {
        PlanRouteEnv e;
        e.widthF = 2.0f;
        e.heightF = 2.0f;
        e.insideFailAfter = 12;
        e.validatePosAcceptOnCall = -1;
        auto r = baseReq();
        r.mDirection = dir;
        runCase("linear-dir", e, r, false);
    }

    *worldDbCache = savedWorldDb;
    *toolbarCache = savedToolbar;
}

// ============================================================================
// 7. cTSObject::TryStartQueuedAction (slot 204, 0x52e0f0) + 4-way cross-lifetime
// ============================================================================

struct ResetFakeObj;

struct ResetFakeSlot {
    void **vt = nullptr;
    uint32_t id = 0;
    int16_t occupantId = 0;
};

struct ResetFakeFileRef {
    void **vt = nullptr;
    uint32_t group = 0x1234u;
};

struct ResetFakeSelector {
    void **vt = nullptr;
    uint32_t guid = 0xec987278u;
    ResetFakeFileRef *fileRef = nullptr;
};

struct ResetFakeStringSet {
    void **vt = nullptr;
    int32_t refs = 1;
    uint32_t count = 0;
};

struct ResetFakeObj {
    void **vt = nullptr;
    uint32_t tag = 0;
    int32_t refs = 1;
    uint16_t objectId = 0;
    uint32_t flags = 0;
    ResetFakeSelector *selector = nullptr;
    ResetFakeObj *resolved = nullptr;
    std::vector<ResetFakeSlot *> slots;
};

struct ResetEnv {
    uint32_t subjFlags = 0;
    uint8_t objectRemovedRet = 0;
    int32_t defField3a = 8;
    int32_t defField3b = 0;
    ResetFakeSelector *subjSelector = nullptr;
    bool persistHasStrSet = false;
    ResetFakeStringSet *strSet = nullptr;
    std::vector<ResetFakeSlot *> subjSlots;
    uint16_t attr5a = 0;
    uint16_t attr5f = 0;
    bool hasCleanupTree = false;
    bool hasPendingRouteWait = false;
    bool handleObjectResetRet = false;
    uint16_t entryTree3 = 0;
    uint16_t entryTree1 = 0x101u;
    void *treeOwner = reinterpret_cast<void *>(0x44440000u);
    int32_t cellPos[2] = {3 << 16, 4 << 16};
    int32_t cellLevel = 2;
    ResetFakeObj *cellContainer = nullptr;
    int16_t cellSlotIdx = 1;
    uint8_t cellIsPlaced = 0;
} gRs;

void *gRsSubjVt[364];
void *gRsTreeSimVt[52];
void *gRsDefVt[8];
void *gRsSelVt[80];
void *gRsFileRefVt[16];
void *gRsPersistVt[20];
void *gRsStrSetVt[10];
void *gRsSlotVt[14];
void *gRsObjVt[364];
void *gRsRegVt[80];

struct RsDummySvc {
    void **vt = nullptr;
};
RsDummySvc gRsDef{gRsDefVt};
RsDummySvc gRsPersist{gRsPersistVt};

// Subject vtable hooks (gRsSubjVt)
uint32_t __fastcall RsSubjAddRef(void *, void *)
{
    Note(0x4001);
    return 2;
}
uint32_t __fastcall RsSubjRelease(void *, void *)
{
    Note(0x4002);
    return 1;
}
uint16_t __fastcall RsSubjGetAttr(void *, void *, uint32_t idx)
{
    Note(0x4003, idx);
    if (idx == 0x5a) return gRs.attr5a;
    if (idx == 0x5f) return gRs.attr5f;
    return 0;
}
void __fastcall RsSubjSetAttr(void *, void *, uint32_t idx, uint16_t val)
{
    Note(0x4004, idx, val);
    if (idx == 0x5a) gRs.attr5a = val;
    if (idx == 0x5f) gRs.attr5f = val;
}
uint8_t __fastcall RsSubjTestFlags(void *, void *, uint32_t mask)
{
    Note(0x4005, mask);
    return (gRs.subjFlags & mask) != 0 ? 1 : 0;
}
void __fastcall RsSubjSetFlags(void *, void *, uint32_t mask, uint32_t on)
{
    Note(0x4006, mask, on);
    if (on) {
        gRs.subjFlags |= mask;
    } else {
        gRs.subjFlags &= ~mask;
    }
}
void *__fastcall RsSubjGetInfo(void *, void *)
{
    Note(0x4007);
    return gRs.subjSelector;
}
uint32_t __fastcall RsSubjGetSlotCount(void *, void *)
{
    Note(0x4008);
    return static_cast<uint32_t>(gRs.subjSlots.size());
}
void *__fastcall RsSubjGetSlot(void *, void *, int32_t idx)
{
    Note(0x4009, static_cast<uint32_t>(idx));
    if (idx < 0 || static_cast<size_t>(idx) >= gRs.subjSlots.size()) return nullptr;
    return gRs.subjSlots[static_cast<size_t>(idx)];
}
void *__fastcall RsSubjGetTreeOwner(void *, void *)
{
    Note(0x400a);
    return gRs.treeOwner;
}
uint16_t __fastcall RsSubjGetEntryTreeId(void *, void *, uint32_t kind)
{
    Note(0x400b, kind);
    if (kind == 3) return gRs.entryTree3;
    if (kind == 1) return gRs.entryTree1;
    return 0;
}
void __fastcall RsSubjSetFacing(void *, void *, int32_t *notch, uint32_t flag)
{
    Note(0x400c, static_cast<uint32_t>(*notch), flag);
}
void __fastcall RsSubjSetPosition(void *, void *, float *pos, uint32_t heightBits, uint32_t flag)
{
    Note(0x400d, FloatBits(pos[0]), FloatBits(pos[1]), static_cast<uint32_t>(std::bit_cast<int32_t>(pos[2])),
         heightBits, flag);
}
void __fastcall RsSubjPutInContainerSlot(void *, void *, void *container, int32_t slot, uint32_t flag)
{
    const auto *const c = static_cast<const ResetFakeObj *>(container);
    Note(0x400e, c ? c->tag : 0u, static_cast<uint32_t>(slot), flag);
}
void __fastcall RsSubjRemoveFromContainerSlot(void *, void *, uint32_t unplace, uint32_t partOnly)
{
    Note(0x400f, unplace, partOnly);
}
void __fastcall RsSubjGetCellPosition(void *, void *, int32_t *xy, int32_t *level, void **container, int16_t *slotIdx,
                                      uint8_t *isPlaced)
{
    Note(0x4010);
    xy[0] = gRs.cellPos[0];
    xy[1] = gRs.cellPos[1];
    *level = gRs.cellLevel;
    *container = gRs.cellContainer;
    *slotIdx = gRs.cellSlotIdx;
    *isPlaced = gRs.cellIsPlaced;
}
void __fastcall RsSubjResetObjectData(void *, void *, uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    Note(0x4011, a, b, c, d);
}
void __fastcall RsSubjBeginPlacement(void *, void *) { Note(0x4012); }
void __fastcall RsSubjEndPlacement(void *, void *) { Note(0x4013); }
bool __fastcall RsSubjHasPendingRouteWait(void *, void *)
{
    Note(0x4014);
    return gRs.hasPendingRouteWait;
}
void __fastcall RsSubjNotifyEvent(void *, void *, uint32_t ev, uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    Note(0x4015, ev, a, b, c, d);
}
bool __fastcall RsSubjHandleObjectReset(void *, void *, void *removed)
{
    Note(0x4016, removed != nullptr ? 1u : 0u);
    return gRs.handleObjectResetRet;
}
bool __fastcall RsSubjHasCleanupTree(void *, void *)
{
    Note(0x4017);
    return gRs.hasCleanupTree;
}
void __fastcall RsSubjRemoveCompanion(void *, void *) { Note(0x4018); }
void __fastcall RsSubjAddRouteObstacles(void *, void *) { Note(0x4019); }

uint8_t __fastcall RsTreeSimObjectRemoved(void *, void *, void *removed)
{
    Note(0x4020, removed != nullptr ? 1u : 0u);
    return gRs.objectRemovedRet;
}
int32_t __fastcall RsDefGetField(void *, void *, uint32_t idx)
{
    Note(0x4021, idx);
    if (idx == 0x3a) return gRs.defField3a;
    if (idx == 0x3b) return gRs.defField3b;
    return 0;
}
int32_t __fastcall RsSelGetGuid(void *self, void *)
{
    auto *const s = static_cast<ResetFakeSelector *>(self);
    Note(0x4022, s->guid);
    return static_cast<int32_t>(s->guid);
}
void *__fastcall RsSelGetFileRef(void *self, void *)
{
    auto *const s = static_cast<ResetFakeSelector *>(self);
    Note(0x4023);
    return s->fileRef;
}
uint32_t __fastcall RsFileRefGetGroup(void *self, void *)
{
    auto *const f = static_cast<ResetFakeFileRef *>(self);
    Note(0x4024, f->group);
    return f->group;
}
uint32_t __fastcall RsPersistGetResource(void *, void *, const uint32_t *key, uint32_t iid, void **out, uint32_t a4,
                                         uint32_t a5)
{
    Note(0x4025, key[0], key[1], key[2], key[3], iid, a4, a5);
    if (gRs.persistHasStrSet && gRs.strSet) {
        *out = gRs.strSet;
        ++gRs.strSet->refs;
        return 1;
    }
    *out = nullptr;
    return 0;
}
uint32_t __fastcall RsStrSetRelease(void *self, void *)
{
    auto *const s = static_cast<ResetFakeStringSet *>(self);
    Note(0x4026);
    return static_cast<uint32_t>(--s->refs);
}
uint32_t __fastcall RsStrSetGetCount(void *self, void *, uint32_t idx)
{
    auto *const s = static_cast<ResetFakeStringSet *>(self);
    Note(0x4027, idx);
    return s->count;
}
int16_t __fastcall RsSlotGetOccupant(void *self, void *)
{
    auto *const s = static_cast<ResetFakeSlot *>(self);
    Note(0x4028, s->id, static_cast<uint16_t>(s->occupantId));
    return s->occupantId;
}
void __fastcall RsSlotSetOccupant(void *self, void *, int16_t id)
{
    auto *const s = static_cast<ResetFakeSlot *>(self);
    Note(0x4029, s->id, static_cast<uint16_t>(id));
    s->occupantId = id;
}

uint32_t __fastcall RsObjAddRef(void *self, void *)
{
    auto *const o = static_cast<ResetFakeObj *>(self);
    Note(0x4030, o->tag);
    return static_cast<uint32_t>(++o->refs);
}
uint32_t __fastcall RsObjRelease(void *self, void *)
{
    auto *const o = static_cast<ResetFakeObj *>(self);
    Note(0x4031, o->tag);
    return static_cast<uint32_t>(--o->refs);
}
uint8_t __fastcall RsObjTestFlags(void *self, void *, uint32_t mask)
{
    auto *const o = static_cast<ResetFakeObj *>(self);
    Note(0x4032, o->tag, mask);
    return (o->flags & mask) != 0 ? 1 : 0;
}
uint16_t __fastcall RsObjGetObjectId(void *self, void *)
{
    auto *const o = static_cast<ResetFakeObj *>(self);
    Note(0x4033, o->tag, o->objectId);
    return o->objectId;
}
void *__fastcall RsObjGetInfo(void *self, void *)
{
    auto *const o = static_cast<ResetFakeObj *>(self);
    Note(0x4034, o->tag);
    return o->selector;
}
void *__fastcall RsObjGetSlot(void *self, void *, int32_t idx)
{
    auto *const o = static_cast<ResetFakeObj *>(self);
    Note(0x4035, o->tag, static_cast<uint32_t>(idx));
    if (idx < 0 || static_cast<size_t>(idx) >= o->slots.size()) return nullptr;
    return o->slots[static_cast<size_t>(idx)];
}
void *__fastcall RsObjGetResolved(void *self, void *)
{
    auto *const o = static_cast<ResetFakeObj *>(self);
    Note(0x4036, o->tag);
    return o->resolved;
}
void __fastcall RsRegNotifyObjectReset(void *, void *, int32_t id, int32_t arg)
{
    Note(0x4037, static_cast<uint32_t>(id), static_cast<uint32_t>(arg));
}

// Direct-call stand-ins for RemoveRouteObstacles (0x5aead0), RemoveFromContainerSlot (0x544a00), StartTree (0x577e10).
void __fastcall RsStandRemoveRouteObstacles(cTSObject *, void *) { Note(0x4040); }
void __fastcall RsStandRemoveFromContainerSlot(cTSObject *, void *, bool unplace, bool partOnly)
{
    Note(0x4041, unplace ? 1u : 0u, partOnly ? 1u : 0u);
}
uint32_t __fastcall RsStandStartTree(cTSTreeSim *, void *, ifaces::TreeOwner *owner, uint32_t treeId, uint32_t value)
{
    Note(0x4042, owner == gRs.treeOwner ? 1u : 0u, treeId, value);
    return 1;
}

struct ResetFakeRegistry {
    void **vt = nullptr;
    uint8_t pad[0x1a20] = {};
    void **begin = nullptr;
    void **end = nullptr;
};
static_assert(offsetof(ResetFakeRegistry, begin) == 0x1a24, "ResetFakeRegistry layout");

void InitResetVtables()
{
    std::memset(gRsSubjVt, 0, sizeof(gRsSubjVt));
    std::memset(gRsTreeSimVt, 0, sizeof(gRsTreeSimVt));
    std::memset(gRsDefVt, 0, sizeof(gRsDefVt));
    std::memset(gRsSelVt, 0, sizeof(gRsSelVt));
    std::memset(gRsFileRefVt, 0, sizeof(gRsFileRefVt));
    std::memset(gRsPersistVt, 0, sizeof(gRsPersistVt));
    std::memset(gRsStrSetVt, 0, sizeof(gRsStrSetVt));
    std::memset(gRsSlotVt, 0, sizeof(gRsSlotVt));
    std::memset(gRsObjVt, 0, sizeof(gRsObjVt));
    std::memset(gRsRegVt, 0, sizeof(gRsRegVt));

    Set(gRsSubjVt, 1, &RsSubjAddRef);
    Set(gRsSubjVt, 2, &RsSubjRelease);
    Set(gRsSubjVt, 13, &RsSubjGetAttr);
    Set(gRsSubjVt, 14, &RsSubjSetAttr);
    Set(gRsSubjVt, 25, &RsSubjTestFlags);
    Set(gRsSubjVt, 26, &RsSubjSetFlags);
    Set(gRsSubjVt, 61, &RsSubjGetInfo);
    Set(gRsSubjVt, 66, &RsSubjGetSlotCount);
    Set(gRsSubjVt, 68, &RsSubjGetSlot);
    Set(gRsSubjVt, 89, &RsSubjGetTreeOwner);
    Set(gRsSubjVt, 93, &RsSubjGetEntryTreeId);
    Set(gRsSubjVt, 170, &RsSubjSetFacing);
    Set(gRsSubjVt, 171, &RsSubjSetPosition);
    Set(gRsSubjVt, 174, &RsSubjPutInContainerSlot);
    Set(gRsSubjVt, 175, &RsSubjRemoveFromContainerSlot);
    Set(gRsSubjVt, 187, &RsSubjGetCellPosition);
    Set(gRsSubjVt, 201, &RsSubjResetObjectData);
    Set(gRsSubjVt, 215, &RsSubjBeginPlacement);
    Set(gRsSubjVt, 216, &RsSubjEndPlacement);
    Set(gRsSubjVt, 219, &RsSubjHasPendingRouteWait);
    Set(gRsSubjVt, 238, &RsSubjNotifyEvent);
    Set(gRsSubjVt, 334, &RsSubjHandleObjectReset);
    Set(gRsSubjVt, 346, &RsSubjHasCleanupTree);
    Set(gRsSubjVt, 354, &RsSubjRemoveCompanion);
    Set(gRsSubjVt, 356, &RsSubjAddRouteObstacles);

    Set(gRsTreeSimVt, 45, &RsTreeSimObjectRemoved);
    Set(gRsDefVt, 3, &RsDefGetField);
    Set(gRsSelVt, 28, &RsSelGetGuid);
    Set(gRsSelVt, 70, &RsSelGetFileRef);
    Set(gRsFileRefVt, 11, &RsFileRefGetGroup);
    Set(gRsPersistVt, 5, &RsPersistGetResource);
    Set(gRsStrSetVt, 2, &RsStrSetRelease);
    Set(gRsStrSetVt, 5, &RsStrSetGetCount);
    Set(gRsSlotVt, 4, &RsSlotGetOccupant);
    Set(gRsSlotVt, 8, &RsSlotSetOccupant);

    Set(gRsObjVt, 1, &RsObjAddRef);
    Set(gRsObjVt, 2, &RsObjRelease);
    Set(gRsObjVt, 25, &RsObjTestFlags);
    Set(gRsObjVt, 47, &RsObjGetObjectId);
    Set(gRsObjVt, 61, &RsObjGetInfo);
    Set(gRsObjVt, 68, &RsObjGetSlot);
    Set(gRsObjVt, 280, &RsObjGetResolved);

    Set(gRsRegVt, 71, &RsRegNotifyObjectReset);
}

struct ResetSubjectBox {
    alignas(16) uint8_t bytes[sizeof(cTSObject)];

    ResetSubjectBox()
    {
        std::memset(bytes, 0, sizeof(bytes));
        auto *const obj = Obj();
        void *const pVt = gRsSubjVt;
        void *const tVt = gRsTreeSimVt;
        std::memcpy(obj, &pVt, sizeof(pVt));
        std::memcpy(static_cast<cEdithObject *>(obj), &tVt, sizeof(tVt));
        ::new (&obj->mObjectArrays) std::vector<TSObjectWordArray>();
        ::new (&obj->mObjectArrayCursors) std::vector<int16_t>();
        obj->mDefinition = As<ifaces::cITSObjectDefinition>(&gRsDef);
    }

    ~ResetSubjectBox()
    {
        auto *const obj = Obj();
        delete[] obj->mOwnerTable1;
        obj->mOwnerTable1 = nullptr;
        delete[] obj->mOwnerTable2;
        obj->mOwnerTable2 = nullptr;
        obj->mObjectArrays.~vector();
        obj->mObjectArrayCursors.~vector();
    }

    cTSObject *Obj() { return reinterpret_cast<cTSObject *>(bytes); }
};

struct ResetSnapshot {
    uint8_t resetPending = 0;
    uint8_t placementUpdated = 0;
    uint16_t companionId = 0;
    uint16_t data1 = 0;
    uint16_t data2 = 0;
    uint16_t data3 = 0;
    uint16_t data8 = 0;
    uint16_t data19 = 0;
    uint16_t data3e = 0;
    int16_t t1Count = 0;
    int16_t t2Count = 0;
    std::vector<uint16_t> t1Preserved;
    std::vector<uint16_t> t2Preserved;
    size_t arrCount = 0;
    std::vector<std::vector<int16_t>> arrContents;
    bool allCapAtLeast16 = true;
    std::vector<int16_t> cursors;
    uint32_t subjFlags = 0;
    uint16_t attr5a = 0;
    uint16_t attr5f = 0;
    std::vector<int16_t> slotOccupants;

    bool operator==(const ResetSnapshot &o) const = default;
};

ResetSnapshot CaptureReset(const cTSObject *obj, int16_t oldT1, int16_t oldT2,
                           const std::vector<ResetFakeSlot *> &slots)
{
    ResetSnapshot s;
    s.resetPending = obj->mResetPending;
    s.placementUpdated = obj->mPlacementUpdated;
    s.companionId = obj->mCompanionObjectId;
    s.data1 = obj->mData[1];
    s.data2 = obj->mData[2];
    s.data3 = obj->mData[3];
    s.data8 = obj->mData[8];
    s.data19 = obj->mData[0x19];
    s.data3e = obj->mData[0x3e];
    s.t1Count = obj->mOwnerTable1Count;
    s.t2Count = obj->mOwnerTable2Count;
    const int32_t n1 = std::min<int32_t>(oldT1, obj->mOwnerTable1Count);
    for (int32_t i = 0; i < n1; ++i) s.t1Preserved.push_back(obj->mOwnerTable1[i]);
    const int32_t n2 = std::min<int32_t>(oldT2, obj->mOwnerTable2Count);
    for (int32_t i = 0; i < n2; ++i) s.t2Preserved.push_back(obj->mOwnerTable2[i]);
    s.arrCount = obj->mObjectArrays.size();
    for (const auto &a : obj->mObjectArrays) {
        s.arrContents.emplace_back(a.begin(), a.end());
        if (a.capacity() < 16) s.allCapAtLeast16 = false;
    }
    s.cursors = obj->mObjectArrayCursors;
    s.subjFlags = gRs.subjFlags;
    s.attr5a = gRs.attr5a;
    s.attr5f = gRs.attr5f;
    for (const auto *sl : slots) s.slotOccupants.push_back(sl ? sl->occupantId : int16_t{-1});
    return s;
}

DIFF_TEST(TSObjectSlice13a_TryStartQueuedAction, 0x52e0f0)
{
    using Fn = void(__thiscall *)(cTSObject *, void *, uint32_t);
    const Fn orig = ctx.Original<Fn>(0x52e0f0);

    InitResetVtables();
    TrackedGzScope gz(ctx);

    // Bridge image CRT new/new[]/delete/delete[] to host CRT so both sides share one CRT heap.
    shape::CodePatch pNew(0x824632, reinterpret_cast<void *>(&CrtNew));
    shape::CodePatch pDel(0x824624, reinterpret_cast<void *>(&CrtDelete));
    shape::CodePatch pNewArr(0x8252b1, reinterpret_cast<void *>(&CrtNewArr));
    shape::CodePatch pDelArr(0x6c4b50, reinterpret_cast<void *>(&CrtDeleteArr));

    shape::StandIn remObstStand(0x5aead0, shape::MemberCode(&cTSObject::RemoveRouteObstacles),
                                reinterpret_cast<void *>(&RsStandRemoveRouteObstacles));
    shape::StandIn remSlotStand(0x544a00, shape::VirtualMemberCode(&cTSObject::RemoveFromContainerSlot, vtpair::OurTable(cTSObject::kVTablePrimary)),
                                reinterpret_cast<void *>(&RsStandRemoveFromContainerSlot));
    shape::StandIn startTreeStand(
        0x577e10, shape::VirtualMemberCode(&cTSTreeSim::StartTree, vtpair::OurTable(cTSTreeSim::kVTable)),
        reinterpret_cast<void *>(&RsStandStartTree));

    // Patch persist system global cache (0x10faf6c).
    void **const persistCache = ctx.image.At<void *>(0x10faf6c);
    void *const savedPersist = *persistCache;
    *persistCache = &gRsPersist;

    ResetFakeRegistry reg;
    reg.vt = gRsRegVt;

    struct CaseSetup {
        ResetEnv env;
        uint16_t callDepth = 0;
        uint32_t stateFlags = 0;
        uint8_t initialized = 1;
        uint16_t objectId = 42;
        uint16_t companionId = 0;
        uint16_t data1 = 4;
        uint16_t data2 = 0;
        uint16_t data8 = 0x3fu;
        float standingHeight = 1.25f;
        int16_t initT1Count = 8;
        int16_t initT2Count = 0;
        size_t initArrCount = 0;
        size_t initArrCap = 0;
        bool passSelfAsRemoved = false;
        ResetFakeObj *removedObj = nullptr;
        uint32_t resetFlag = 7;
        std::vector<void *> registryVec;
    };

    auto runCase = [&](const char *label, CaseSetup &cs) {
        ResetSnapshot snapA;
        ResetSnapshot snapB;
        std::vector<uint32_t> traceA;
        std::vector<int32_t> refsA;
        std::vector<int32_t> refsB;

        // Remember original slot occupants to reset cleanly between sides.
        std::vector<int16_t> savedSlotOccs;
        for (auto *sl : cs.env.subjSlots) savedSlotOccs.push_back(sl ? sl->occupantId : 0);
        std::vector<int16_t> savedContOccs;
        if (cs.env.cellContainer) {
            for (auto *sl : cs.env.cellContainer->slots) savedContOccs.push_back(sl ? sl->occupantId : 0);
        }

        for (int side = 0; side < 2; ++side) {
            gRs = cs.env;
            for (size_t i = 0; i < cs.env.subjSlots.size(); ++i) {
                if (cs.env.subjSlots[i]) cs.env.subjSlots[i]->occupantId = savedSlotOccs[i];
            }
            if (cs.env.cellContainer) {
                for (size_t i = 0; i < cs.env.cellContainer->slots.size(); ++i) {
                    if (cs.env.cellContainer->slots[i]) cs.env.cellContainer->slots[i]->occupantId = savedContOccs[i];
                }
            }
            if (cs.env.strSet) cs.env.strSet->refs = 1;
            if (cs.removedObj) cs.removedObj->refs = 2;
            for (void *p : cs.registryVec) {
                if (auto *o = static_cast<ResetFakeObj *>(p)) {
                    o->refs = 2;
                    if (o->resolved) o->resolved->refs = 2;
                }
            }

            reg.begin = cs.registryVec.empty() ? nullptr : cs.registryVec.data();
            reg.end = cs.registryVec.empty() ? nullptr : (cs.registryVec.data() + cs.registryVec.size());

            {
                difftest::AllocationCounter crtCounter;
                {
                    ResetSubjectBox box;
                    cTSObject *const obj = box.Obj();
                    obj->mCallDepth = cs.callDepth;
                    obj->mStateFlags = cs.stateFlags;
                    obj->mInitialized = cs.initialized;
                    obj->mObjectId = cs.objectId;
                    obj->mCompanionObjectId = cs.companionId;
                    obj->mData[1] = cs.data1;
                    obj->mData[2] = cs.data2;
                    obj->mData[8] = cs.data8;
                    obj->mData[0x19] = 0x1234u;
                    obj->mData[0x3e] = 0x5678u;
                    obj->mStandingHeight = cs.standingHeight;
                    obj->mObjectRegistry = reinterpret_cast<ObjectRegistry *>(&reg);

                    obj->mOwnerTable1Count = cs.initT1Count;
                    if (cs.initT1Count > 0) {
                        obj->mOwnerTable1 = new uint16_t[static_cast<size_t>(cs.initT1Count)];
                        for (int16_t i = 0; i < cs.initT1Count; ++i) {
                            obj->mOwnerTable1[i] = static_cast<uint16_t>(0x100 + i);
                        }
                    }
                    obj->mOwnerTable2Count = cs.initT2Count;
                    if (cs.initT2Count > 0) {
                        obj->mOwnerTable2 = new uint16_t[static_cast<size_t>(cs.initT2Count)];
                        for (int16_t i = 0; i < cs.initT2Count; ++i) {
                            obj->mOwnerTable2[i] = static_cast<uint16_t>(0x200 + i);
                        }
                    }
                    obj->mObjectArrays.resize(cs.initArrCount);
                    for (size_t i = 0; i < cs.initArrCount; ++i) {
                        if (cs.initArrCap > 0) obj->mObjectArrays[i].reserve(cs.initArrCap);
                        obj->mObjectArrays[i].push_back(static_cast<int16_t>(10 + i));
                        obj->mObjectArrays[i].push_back(static_cast<int16_t>(20 + i));
                    }

                    void *const remPtr =
                        cs.passSelfAsRemoved ? static_cast<void *>(obj) : static_cast<void *>(cs.removedObj);
                    gTrace.clear();
                    if (side == 0) {
                        orig(obj, remPtr, cs.resetFlag);
                        difftest::NotCounted nc;
                        traceA = gTrace;
                        snapA = CaptureReset(obj, cs.initT1Count, cs.initT2Count, cs.env.subjSlots);
                        if (cs.removedObj) refsA.push_back(cs.removedObj->refs);
                        if (cs.env.strSet) refsA.push_back(cs.env.strSet->refs);
                        for (void *p : cs.registryVec) {
                            if (auto *o = static_cast<ResetFakeObj *>(p)) {
                                refsA.push_back(o->refs);
                                if (o->resolved) refsA.push_back(o->resolved->refs);
                            }
                        }
                    } else {
                        obj->cTSObject::TryStartQueuedAction(As<ifaces::cTSObject>(remPtr), cs.resetFlag);
                        difftest::NotCounted nc;
                        snapB = CaptureReset(obj, cs.initT1Count, cs.initT2Count, cs.env.subjSlots);
                        if (cs.removedObj) refsB.push_back(cs.removedObj->refs);
                        if (cs.env.strSet) refsB.push_back(cs.env.strSet->refs);
                        for (void *p : cs.registryVec) {
                            if (auto *o = static_cast<ResetFakeObj *>(p)) {
                                refsB.push_back(o->refs);
                                if (o->resolved) refsB.push_back(o->resolved->refs);
                            }
                        }
                    }
                }
                if (crtCounter.Blocks() != 0 || !gz.alloc.liveBlocks.empty() || gz.alloc.wrongFree) {
                    ctx.Fail("TryStartQueuedAction[%s] side=%d leak/wrongFree: crt=%lld gz=%zu wrong=%d", label, side,
                             crtCounter.Blocks(), gz.alloc.liveBlocks.size(), gz.alloc.wrongFree ? 1 : 0);
                }
            }
        }

        ++ctx.cases;
        if (!(snapA == snapB) || traceA != gTrace || refsA != refsB) {
            ctx.Fail("TryStartQueuedAction[%s] mismatch: trace=%zu/%zu refs=%zu/%zu", label, traceA.size(),
                     gTrace.size(), refsA.size(), refsB.size());
        }
    };

    // 1. Guards: already in reset (0x40000), callDepth > 0 (defers via mResetPending), ObjectRemoved returns true.
    {
        CaseSetup cs;
        cs.env.subjFlags = 0x40000u;
        runCase("already-in-reset", cs);

        cs.env.subjFlags = 0;
        cs.callDepth = 2;
        runCase("defer-calldepth", cs);

        cs.callDepth = 0;
        cs.env.objectRemovedRet = 1;
        runCase("objremoved-null", cs);

        cs.passSelfAsRemoved = true;
        runCase("objremoved-self", cs);

        cs.passSelfAsRemoved = false;
        ResetFakeObj other{gRsObjVt, 11, 2, 77};
        cs.removedObj = &other;
        runCase("objremoved-other", cs);
    }

    // 2. OwnerTable1 & OwnerTable2 & ObjectArrays resizing (grow, shrink, min-clamp 8, null selector/fileRef/strSet).
    {
        ResetFakeFileRef fref{gRsFileRefVt, 0xbeefu};
        ResetFakeSelector sel{gRsSelVt, 0x1111u, &fref};
        ResetFakeStringSet strSet{gRsStrSetVt, 1, 5};

        CaseSetup cs;
        cs.env.defField3a = 3; // clamped to 8
        cs.initT1Count = 12;   // shrink 12 -> 8
        cs.env.subjSelector = &sel;
        cs.env.persistHasStrSet = true;
        cs.env.strSet = &strSet;
        cs.initT2Count = 2; // grow 2 -> 5
        cs.env.defField3b = 3;
        cs.initArrCount = 1;
        cs.initArrCap = 4; // < 16 => reserve(16)
        runCase("resize-t1shrink-t2grow-arrgrow", cs);

        cs.env.defField3a = 14; // grow 8 -> 14
        cs.initT1Count = 8;
        strSet.count = 1;   // shrink 5 -> 1
        cs.initT2Count = 5;
        cs.env.defField3b = 2; // shrink 4 -> 2
        cs.initArrCount = 4;
        cs.initArrCap = 20; // >= 16 => skip reserve
        runCase("resize-t1grow-t2shrink-arrshrink", cs);

        cs.env.defField3a = 8;
        cs.initT1Count = 8; // unchanged
        cs.env.persistHasStrSet = false;
        cs.initT2Count = 0; // unchanged
        cs.env.defField3b = 0;
        cs.initArrCount = 0;
        runCase("resize-nochange-nostrset", cs);

        sel.fileRef = nullptr;
        runCase("null-fileref", cs);

        cs.env.subjSelector = nullptr;
        runCase("null-selector", cs);
    }

    // 3. Containment slots, container mData[2], and companion validation (deleting flag, out-of-range, null, flags, GUID).
    {
        ResetFakeSelector compBadSel{gRsSelVt, 0xdeadbeefu, nullptr};
        ResetFakeSelector compGoodSel{gRsSelVt, 0xec987278u, nullptr};

        ResetFakeObj occOk{gRsObjVt, 1, 2, 1, 0u, nullptr, nullptr};
        occOk.resolved = &occOk;
        ResetFakeObj occFlag40{gRsObjVt, 2, 2, 2, 0x40u, nullptr, nullptr};
        occFlag40.resolved = &occFlag40;
        ResetFakeObj occNullRes{gRsObjVt, 3, 2, 3, 0u, nullptr, nullptr};
        occNullRes.resolved = nullptr;
        ResetFakeObj compDel1{gRsObjVt, 4, 2, 4, 0x10000u, &compGoodSel, nullptr};
        compDel1.resolved = &compDel1;
        ResetFakeObj compDel2{gRsObjVt, 5, 2, 5, 0x20000u, &compGoodSel, nullptr};
        compDel2.resolved = &compDel2;
        ResetFakeObj compNoSel{gRsObjVt, 6, 2, 6, 0u, nullptr, nullptr};
        compNoSel.resolved = &compNoSel;
        ResetFakeObj compBadGuid{gRsObjVt, 7, 2, 7, 0u, &compBadSel, nullptr};
        compBadGuid.resolved = &compBadGuid;
        ResetFakeObj compGood{gRsObjVt, 8, 2, 8, 0u, &compGoodSel, nullptr};
        compGood.resolved = &compGood;

        ResetFakeSlot sl0{gRsSlotVt, 0, 0};
        ResetFakeSlot sl1{gRsSlotVt, 1, 1};  // valid
        ResetFakeSlot sl2{gRsSlotVt, 2, 2};  // flag 0x40 -> cleared
        ResetFakeSlot sl3{gRsSlotVt, 3, 3};  // null resolved -> cleared
        ResetFakeSlot sl4{gRsSlotVt, 4, 9};  // null entry -> cleared
        ResetFakeSlot sl5{gRsSlotVt, 5, 50}; // out of range -> cleared
        ResetFakeSlot sl6{gRsSlotVt, 6, -2}; // negative -> cleared

        CaseSetup cs;
        cs.registryVec = {&occOk, &occFlag40, &occNullRes, &compDel1, &compDel2, &compNoSel, &compBadGuid, &compGood,
                          nullptr};
        cs.env.subjSlots = {nullptr, &sl0, &sl1, &sl2, &sl3, &sl4, &sl5, &sl6};
        cs.data2 = 2; // flag 0x40 -> cleared
        cs.companionId = 8; // valid -> kept (and RemoveCompanionObject called later!)
        runCase("slots-container-comp-valid", cs);

        cs.data2 = 1; // valid -> kept
        for (uint16_t cid : {uint16_t{4}, uint16_t{5}, uint16_t{6}, uint16_t{7}, uint16_t{9}, uint16_t{99}}) {
            cs.companionId = cid;
            runCase("comp-invalid", cs);
        }

        cs.env.subjFlags = 0x10000u; // deleting: skips slots and mData[2] validation
        cs.data2 = 2;
        cs.companionId = 0;
        runCase("deleting-skips-slots", cs);
    }

    // 4. removedObject != null path (companion match, IOPL1 0x5a, IOPL2 0x5f, cleanup tree / pending route / initialized).
    {
        ResetFakeObj rem{gRsObjVt, 20, 2, 55};
        for (int matchComp = 0; matchComp < 2; ++matchComp) {
            for (int match5a = 0; match5a < 2; ++match5a) {
                for (int match5f = 0; match5f < 2; ++match5f) {
                    for (int cleanup = 0; cleanup < 2; ++cleanup) {
                        for (int wait = 0; wait < 2; ++wait) {
                            for (int init = 0; init < 2; ++init) {
                                // Only need full inner combinations when a portal link cleared.
                                if (!match5a && !match5f && (cleanup || wait || !init)) continue;
                                CaseSetup cs;
                                cs.removedObj = &rem;
                                cs.companionId = matchComp ? 55 : 56;
                                cs.env.attr5a = match5a ? 55 : 10;
                                cs.env.attr5f = match5f ? 55 : 11;
                                cs.env.hasCleanupTree = cleanup != 0;
                                cs.env.hasPendingRouteWait = wait != 0;
                                cs.initialized = static_cast<uint8_t>(init);
                                runCase("removed-other", cs);
                            }
                        }
                    }
                }
            }
        }
    }

    // 5. Post-branch reset & restore paths:
    //    - HandleObjectReset returns true (skips reset/NotifyObjectReset)
    //    - entryTree3 != 0 (NotifyObjectEvent(3), clears bit 5 of mData[8], StartTree)
    //    - stateFlags bit 6 set (direct RemoveFromContainerSlot, skips ResetObjectData & re-placement)
    //    - isPlaced == 1 with container vs without container
    //    - isPlaced == 0 with null container, container with null slot, container with valid slot
    {
        CaseSetup cs;
        cs.env.handleObjectResetRet = true;
        runCase("handle-reset-true", cs);

        cs.env.handleObjectResetRet = false;
        cs.env.entryTree3 = 0x200u;
        runCase("entry-tree-3", cs);

        cs.env.entryTree3 = 0;
        cs.stateFlags = 1u << 6;
        cs.companionId = 5;
        runCase("state-bit6-set", cs);

        cs.stateFlags = 0;
        cs.companionId = 0;
        cs.env.cellIsPlaced = 1;
        cs.env.cellContainer = nullptr;
        runCase("placed-world", cs);

        ResetFakeSlot contSlot{gRsSlotVt, 77, 0};
        ResetFakeObj cont{gRsObjVt, 30, 2, 88};
        cont.slots = {nullptr, &contSlot};
        cs.env.cellContainer = &cont;
        cs.env.cellSlotIdx = 1;
        runCase("placed-in-container", cs);

        cs.env.cellIsPlaced = 0;
        runCase("unplaced-container-validslot", cs);

        cs.env.cellSlotIdx = 0; // null slot
        runCase("unplaced-container-nullslot", cs);

        cs.env.cellContainer = nullptr;
        runCase("unplaced-nocontainer", cs);
    }

    // 6. Populated 4-way cross-lifetime test for TryStartQueuedAction:
    //    Original grows mOwnerTable1/2 + mObjectArrays (GZ inner buffers) + mObjectArrayCursors ->
    //    ours resizes (grows then shrinks) -> ours destroys; AND reverse direction (ours -> original -> original destroy)!
    {
        ResetFakeFileRef fref{gRsFileRefVt, 0x7777u};
        ResetFakeSelector sel{gRsSelVt, 0x1111u, &fref};
        ResetFakeStringSet strSet{gRsStrSetVt, 1, 6};
        gRs = {};
        gRs.defField3a = 10;
        gRs.defField3b = 3;
        gRs.subjSelector = &sel;
        gRs.persistHasStrSet = true;
        gRs.strSet = &strSet;
        gRs.handleObjectResetRet = true;

        difftest::AllocationCounter crtCounter;
        {
            // Direction A: original populates/grows -> ours grows & shrinks -> host destroys.
            ResetSubjectBox boxA;
            cTSObject *const a = boxA.Obj();
            a->mObjectId = 9;
            a->mObjectRegistry = reinterpret_cast<ObjectRegistry *>(&reg);
            reg.begin = reg.end = nullptr;

            orig(a, nullptr, 0);
            for (int i = 0; i < 10; ++i) a->mOwnerTable1[i] = static_cast<uint16_t>(100 + i);
            for (int i = 0; i < 6; ++i) a->mOwnerTable2[i] = static_cast<uint16_t>(200 + i);
            a->mObjectArrays[0].push_back(11);
            a->mObjectArrays[1].push_back(22);

            gRs.defField3a = 12;
            strSet.count = 4;
            gRs.defField3b = 2;
            a->cTSObject::TryStartQueuedAction(nullptr, 0);

            if (a->mOwnerTable1Count != 12 || a->mOwnerTable1[9] != 109 || a->mOwnerTable2Count != 4 ||
                a->mOwnerTable2[3] != 203 || a->mObjectArrays.size() != 2 || a->mObjectArrays[0].size() != 1 ||
                a->mObjectArrays[0][0] != 11 || a->mObjectArrays[1][0] != 22 ||
                a->mObjectArrayCursors.size() != 2 || a->mObjectArrayCursors[0] != -1 ||
                a->mObjectArrayCursors[1] != -1) {
                ctx.Fail("TryStartQueuedAction cross-lifetime (orig->ours) state mismatch");
            }

            // Direction B: ours populates/grows -> original grows & shrinks -> original destroys inner buffers.
            ResetSubjectBox boxB;
            cTSObject *const b = boxB.Obj();
            b->mObjectId = 10;
            b->mObjectRegistry = reinterpret_cast<ObjectRegistry *>(&reg);
            gRs.defField3a = 10;
            strSet.count = 6;
            gRs.defField3b = 3;
            b->cTSObject::TryStartQueuedAction(nullptr, 0);
            for (int i = 0; i < 10; ++i) b->mOwnerTable1[i] = static_cast<uint16_t>(100 + i);
            for (int i = 0; i < 6; ++i) b->mOwnerTable2[i] = static_cast<uint16_t>(200 + i);
            b->mObjectArrays[0].push_back(11);
            b->mObjectArrays[1].push_back(22);

            gRs.defField3a = 12;
            strSet.count = 4;
            gRs.defField3b = 2;
            orig(b, nullptr, 0);

            if (b->mOwnerTable1Count != 12 || b->mOwnerTable1[9] != 109 || b->mOwnerTable2Count != 4 ||
                b->mOwnerTable2[3] != 203 || b->mObjectArrays.size() != 2 || b->mObjectArrays[0].size() != 1 ||
                b->mObjectArrays[0][0] != 11 || b->mObjectArrays[1][0] != 22 ||
                b->mObjectArrayCursors.size() != 2 || b->mObjectArrayCursors[0] != -1 ||
                b->mObjectArrayCursors[1] != -1) {
                ctx.Fail("TryStartQueuedAction cross-lifetime (ours->orig) state mismatch");
            }
        }
        ++ctx.cases;
        if (crtCounter.Blocks() != 0 || !gz.alloc.liveBlocks.empty() || gz.alloc.wrongFree) {
            ctx.Fail("TryStartQueuedAction 4-way cross-lifetime leak/wrongFree: crt=%lld gz=%zu wrong=%d",
                     crtCounter.Blocks(), gz.alloc.liveBlocks.size(), gz.alloc.wrongFree ? 1 : 0);
        }
    }

    *persistCache = savedPersist;
}

} // namespace
