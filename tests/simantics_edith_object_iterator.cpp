// Differential tests for cEdithObjectIterator (0x14 bytes, single face cIEdithObjectIterator : cIGZUnknown,
// IID 0xdb6c6a05, game vtable 0xe91a6c, 14 slots) and EdithTilePos::operator== (0xc0bdcf).
//
// RVAs covered:
//   Hooked own bodies: 0xc0bcef (ctor from object), 0xc0bd34 (ctor from tile), 0xc0bd79 (dtor),
//   0xc0bdcf (EdithTilePos::operator==), 0xc0c079 (QueryInterface), 0xc0bf94 (InitFromIterator),
//   0xc0c026 (InitFromTile), 0xc0bfd9 (InitFromObject), 0xc0bdf2 (Equals), 0xc0be42 (Advance),
//   0xc0bf75 (deleting dtor, slot 13).
//   Unhooked folded bodies tested through both vtables: 0x148fb0 (AddRef, slot 1), 0x1bf485 (Release, slot 2),
//   0x145770 (GetObject / GetCurrentObject, slots 8 / 11), 0x744eb0 (IsEmpty, slot 9),
//   0x46390 (GetStartObject, slot 10), 0x147780 (GetTilePos, slot 12).
//
// Narrowings:
//   - When 0xc0bcef constructs from a null object, the original only zeros byte +0x12 (leaving +0x10/+0x11
//     and +0x13 padding uninitialised); our C++ zero-initialises all 3 bytes of mTile, so for null-object
//     construction bytes +0x10/+0x11 and +0x13 padding are not compared.
//   - Byte +0x13 is struct tail padding and is excluded from byte comparisons.
#include "difftest.h"
#include "code_patch.h"
#include "free_recorder.h"
#include "ifaces/cTSObjectStub.h"
#include "shape.h"
#include "simantics/cEdithObjectIterator.h"
#include "vt_pairs.h"
#include "world/WorldObjectQueries.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <new>
#include <random>
#include <vector>

namespace {

const void *OurEdithIterVTable()
{
    static const uint32_t kOff[1] = {0};
    return shape::Ours<cEdithObjectIterator>(kOff).face[0];
}

const vtpair::Entry kEdithIterPairs[] = {
    {"cEdithObjectIterator", cEdithObjectIterator::kOriginalVTable, &OurEdithIterVTable},
};
REGISTER_VT_PAIRS(kEdithIterPairs);

struct World;
World *gWorld = nullptr;
std::vector<uint32_t> gTrace;
uint32_t gCallSeq = 0;

uint32_t Mix32(uint32_t x)
{
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

void LogCall(uint32_t tag, std::initializer_list<uint32_t> args)
{
    ++gCallSeq;
    gTrace.push_back(tag);
    for (uint32_t a : args) gTrace.push_back(a);
    gTrace.push_back(0xbeef0000u | tag);
}

// Fake cTSObject deriving from the generated stub so only slots used by cEdithObjectIterator are answered.
class FakeObj : public ifaces::cTSObjectStub<FakeObj> {
public:
    uint32_t mTag = 0;
    int32_t mRefs = 1;
    int16_t mContainerId = 0;
    int16_t mContainerSlot = 0;
    FakeObj *mLinkedParent = nullptr;
    int32_t mSlotCount = 0;
    FakeObj *mSlots[4] = {};
    uint8_t mTile[3] = {0, 0, 0};
    bool mReturnAltTileBuf = false;
    uint8_t mAltTileBuf[4] = {0, 0, 0, 0xdd};

    [[noreturn]] void Unasked(const char *iface, const char *slot) const
    {
        std::fprintf(stderr, "FakeObj unexpected slot %s::%s\n", iface, slot);
        std::abort();
    }

    uint32_t AddRef() override
    {
        LogCall(1, {mTag});
        return static_cast<uint32_t>(++mRefs);
    }
    uint32_t Release() override
    {
        LogCall(2, {mTag});
        return static_cast<uint32_t>(--mRefs);
    }
    uint32_t GetSlotCount() override
    {
        LogCall(66, {mTag});
        return static_cast<uint32_t>(mSlotCount);
    }
    ifaces::cTSObject *GetSlotObject(int32_t index) override
    {
        LogCall(69, {mTag, static_cast<uint32_t>(index)});
        if (index < 0 || index >= 4) return nullptr;
        return mSlots[index];
    }
    ifaces::cTSObject *GetLinkedObject() override
    {
        LogCall(71, {mTag});
        return mLinkedParent;
    }
    int16_t GetContainerId() override
    {
        LogCall(73, {mTag});
        return mContainerId;
    }
    int16_t GetContainerSlot() override
    {
        LogCall(74, {mTag});
        return mContainerSlot;
    }
    uint8_t *GetTileBytes(uint8_t *out) override
    {
        LogCall(101, {mTag});
        if (mReturnAltTileBuf) {
            mAltTileBuf[0] = mTile[0];
            mAltTileBuf[1] = mTile[1];
            mAltTileBuf[2] = mTile[2];
            out[0] = 0x11;
            out[1] = 0x22;
            out[2] = 0x33;
            return mAltTileBuf;
        }
        out[0] = mTile[0];
        out[1] = mTile[1];
        out[2] = mTile[2];
        return out;
    }
};

// Fake cIEdithObjectIterator for testing InitFromIterator and Equals against an arbitrary interface implementation.
class FakeIter : public cIEdithObjectIterator {
public:
    ifaces::cTSObject *mStart = nullptr;
    ifaces::cTSObject *mCur = nullptr;
    EdithTilePos mTile{{0, 0, 0}};

    bool QueryInterface(uint32_t, void **) override { std::abort(); }
    uint32_t AddRef() override { std::abort(); }
    uint32_t Release() override { std::abort(); }
    bool InitFromIterator(cIEdithObjectIterator *) override { std::abort(); }
    bool InitFromTile(const EdithTilePos *) override { std::abort(); }
    bool InitFromObject(ifaces::cTSObject *) override { std::abort(); }
    bool Equals(cIEdithObjectIterator *) override { std::abort(); }
    cIEdithObjectIterator *Advance() override { std::abort(); }
    ifaces::cTSObject *GetObject() override { std::abort(); }
    bool IsEmpty() override { std::abort(); }
    ifaces::cTSObject *GetStartObject() override
    {
        LogCall(210, {});
        return mStart;
    }
    ifaces::cTSObject *GetCurrentObject() override
    {
        LogCall(211, {});
        return mCur;
    }
    EdithTilePos *GetTilePos() override
    {
        LogCall(212, {});
        return &mTile;
    }
};

constexpr int kMaxObjs = 10;

struct World {
    FakeObj objs[kMaxObjs];
    // Tile-level linked list of objects (by index into objs[]).
    std::vector<int> tileChain;
    int32_t expectedTile[3] = {0, 0, 0};
    bool matchAnyTile = true;

    void Reset()
    {
        tileChain.clear();
        for (int i = 0; i < kMaxObjs; ++i) {
            objs[i] = FakeObj{};
            objs[i].mTag = static_cast<uint32_t>(i + 1);
            objs[i].mRefs = 10;
        }
    }

    int IndexOf(const ifaces::cTSObject *p) const
    {
        if (!p) return -1;
        for (int i = 0; i < kMaxObjs; ++i) {
            if (static_cast<const ifaces::cTSObject *>(&objs[i]) == p) return i;
        }
        return -1;
    }

    uint32_t TagOf(const ifaces::cTSObject *p) const
    {
        int idx = IndexOf(p);
        return idx < 0 ? 0u : objs[idx].mTag;
    }
};

ifaces::cTSObject *__cdecl StubFirstOnTile(const nTSWorld::WorldTile *tile, int32_t footprints)
{
    LogCall(301, {static_cast<uint32_t>(tile->x), static_cast<uint32_t>(tile->y),
                  static_cast<uint32_t>(tile->level), static_cast<uint32_t>(footprints)});
    if (!gWorld || gWorld->tileChain.empty()) return nullptr;
    if (!gWorld->matchAnyTile &&
        (tile->x != gWorld->expectedTile[0] || tile->y != gWorld->expectedTile[1] ||
         tile->level != gWorld->expectedTile[2])) {
        return nullptr;
    }
    return &gWorld->objs[gWorld->tileChain.front()];
}

ifaces::cTSObject *__cdecl StubAfterOnTile(const nTSWorld::WorldTile *tile, ifaces::cTSObject *object,
                                           int32_t footprints)
{
    const uint32_t objTag = gWorld ? gWorld->TagOf(object) : 0u;
    LogCall(302, {static_cast<uint32_t>(tile->x), static_cast<uint32_t>(tile->y),
                  static_cast<uint32_t>(tile->level), objTag, static_cast<uint32_t>(footprints)});
    if (!gWorld) return nullptr;
    int idx = gWorld->IndexOf(object);
    for (size_t i = 0; i < gWorld->tileChain.size(); ++i) {
        if (gWorld->tileChain[i] == idx && i + 1 < gWorld->tileChain.size()) {
            return &gWorld->objs[gWorld->tileChain[i + 1]];
        }
    }
    return nullptr;
}

ifaces::cTSObject *__cdecl StubBeforeOnTile(const nTSWorld::WorldTile *tile, ifaces::cTSObject *object,
                                            int32_t footprints)
{
    const uint32_t objTag = gWorld ? gWorld->TagOf(object) : 0u;
    LogCall(303, {static_cast<uint32_t>(tile->x), static_cast<uint32_t>(tile->y),
                  static_cast<uint32_t>(tile->level), objTag, static_cast<uint32_t>(footprints)});
    if (!gWorld) return nullptr;
    int idx = gWorld->IndexOf(object);
    for (size_t i = 1; i < gWorld->tileChain.size(); ++i) {
        if (gWorld->tileChain[i] == idx) {
            return &gWorld->objs[gWorld->tileChain[i - 1]];
        }
    }
    return nullptr;
}

template <class Ret, class... Args> Ret CallSlot(void *obj, unsigned slot, Args... args)
{
    void **vt = nullptr;
    std::memcpy(&vt, obj, sizeof(vt));
    return reinterpret_cast<Ret(__thiscall *)(void *, Args...)>(vt[slot])(obj, args...);
}

// Snapshot of iterator fields (normalising object pointers to tags and vtable words via vtpair).
struct IterSnap {
    uint32_t vtWord = 0;
    uint32_t refCount = 0;
    uint32_t startTag = 0;
    uint32_t curTag = 0;
    uint8_t tile[3] = {0, 0, 0};
    int32_t refs[kMaxObjs] = {};
    std::vector<uint32_t> trace;
};

IterSnap CaptureIter(const void *raw, const World &w)
{
    IterSnap s;
    s.vtWord = vtpair::WordAt(raw, 0);
    s.refCount = shape::Word(raw, 4);
    ifaces::cTSObject *startPtr = nullptr;
    ifaces::cTSObject *curPtr = nullptr;
    std::memcpy(&startPtr, static_cast<const uint8_t *>(raw) + 8, sizeof(startPtr));
    std::memcpy(&curPtr, static_cast<const uint8_t *>(raw) + 0xc, sizeof(curPtr));
    s.startTag = w.TagOf(startPtr);
    s.curTag = w.TagOf(curPtr);
    std::memcpy(s.tile, static_cast<const uint8_t *>(raw) + 0x10, 3);
    for (int i = 0; i < kMaxObjs; ++i) s.refs[i] = w.objs[i].mRefs;
    s.trace = gTrace;
    return s;
}

bool SameSnap(const IterSnap &orig, const IterSnap &ours, bool compareTileXY = true)
{
    if (!vtpair::Same(orig.vtWord, ours.vtWord)) return false;
    if (orig.refCount != ours.refCount || orig.startTag != ours.startTag || orig.curTag != ours.curTag) return false;
    if (compareTileXY) {
        if (std::memcmp(orig.tile, ours.tile, 3) != 0) return false;
    } else {
        if (orig.tile[2] != ours.tile[2]) return false;
    }
    if (std::memcmp(orig.refs, ours.refs, sizeof(orig.refs)) != 0) return false;
    return orig.trace == ours.trace;
}

uint32_t gTrapHits = 0;

uint32_t gRecordedAddRefHits = 0;
uint32_t __fastcall RecordedAddRef(void *self, void *)
{
    ++gRecordedAddRefHits;
    return ++(*reinterpret_cast<uint32_t *>(static_cast<uint8_t *>(self) + 4));
}

} // namespace

// -----------------------------------------------------------------------------
// 0xc0bdcf: EdithTilePos::operator==
// -----------------------------------------------------------------------------
DIFF_TEST(EdithTilePos_Equals, 0xc0bdcf)
{
    auto original = ctx.Original<bool(__thiscall *)(const EdithTilePos *, const EdithTilePos *)>(0xc0bdcf);
    std::mt19937 rng(0x26121801u);

    const uint8_t edgeVals[] = {0x00, 0x01, 0x7f, 0x80, 0xfe, 0xff};
    struct PaddedTile {
        uint8_t guardBefore[4];
        EdithTilePos pos;
        uint8_t guardAfter[5];
    };

    auto runPair = [&](uint8_t a0, uint8_t a1, uint8_t a2, uint8_t b0, uint8_t b1, uint8_t b2) {
        PaddedTile pa{{0xaa, 0xbb, 0xcc, 0xdd}, {{a0, a1, a2}}, {0x11, 0x22, 0x33, 0x44, 0x55}};
        PaddedTile pb{{0xee, 0xff, 0x12, 0x34}, {{b0, b1, b2}}, {0x66, 0x77, 0x88, 0x99, 0xab}};
        const bool orig = original(&pa.pos, &pb.pos);
        const bool ours = (pa.pos == pb.pos);
        ++ctx.cases;
        if (orig != ours) {
            ctx.Fail("EdithTilePos(%u,%u,%u) == (%u,%u,%u): orig=%d ours=%d", a0, a1, a2, b0, b1, b2, orig, ours);
        }
    };

    for (uint8_t v : edgeVals) {
        runPair(v, v, v, v, v, v);
        runPair(v, 0, 0, static_cast<uint8_t>(v ^ 1), 0, 0);
        runPair(0, v, 0, 0, static_cast<uint8_t>(v ^ 1), 0);
        runPair(0, 0, v, 0, 0, static_cast<uint8_t>(v ^ 1));
    }
    for (int i = 0; i < 400; ++i) {
        uint8_t a0 = static_cast<uint8_t>(rng()), a1 = static_cast<uint8_t>(rng()), a2 = static_cast<uint8_t>(rng());
        uint8_t b0 = a0, b1 = a1, b2 = a2;
        switch (rng() % 5) {
        case 0: break; // equal
        case 1: b0 = static_cast<uint8_t>(rng()); break;
        case 2: b1 = static_cast<uint8_t>(rng()); break;
        case 3: b2 = static_cast<uint8_t>(rng()); break;
        default:
            b0 = static_cast<uint8_t>(rng());
            b1 = static_cast<uint8_t>(rng());
            b2 = static_cast<uint8_t>(rng());
            break;
        }
        runPair(a0, a1, a2, b0, b1, b2);
    }
}

// -----------------------------------------------------------------------------
// 0xc0bcef (ctor from object), 0xc0bd34 (ctor from tile), 0xc0bd79 (dtor), 0xc0bf75 (deleting dtor)
// -----------------------------------------------------------------------------
DIFF_TEST(EdithObjectIterator_CtorsAndDtor, 0xc0bcef)
{
    auto origCtorObj = ctx.Original<void *(__thiscall *)(void *, ifaces::cTSObject *)>(0xc0bcef);
    auto origCtorTile = ctx.Original<void *(__thiscall *)(void *, const EdithTilePos *)>(0xc0bd34);
    auto origDtor = ctx.Original<void(__thiscall *)(void *)>(0xc0bd79);
    auto origDelDtor = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0xc0bf75);

    shape::StandIn standFirst(0x7deff0, &worldobjects::FirstObjectOnTile, &StubFirstOnTile);

    // 1. Construct from object (null and non-null, both normal and alt tile buffer).
    for (int mode = 0; mode < 3; ++mode) {
        World wa, wb;
        wa.Reset();
        wb.Reset();
        wa.objs[0].mTile[0] = 0x80;
        wa.objs[0].mTile[1] = 0x7f;
        wa.objs[0].mTile[2] = 0x03;
        wa.objs[0].mReturnAltTileBuf = (mode == 2);
        wb.objs[0] = wa.objs[0];

        alignas(8) uint8_t bufa[sizeof(cEdithObjectIterator)];
        alignas(8) uint8_t bufb[sizeof(cEdithObjectIterator)];
        std::memset(bufa, 0xa5, sizeof(bufa));
        std::memset(bufb, 0xa5, sizeof(bufb));

        gWorld = &wa;
        gTrace.clear();
        void *ra = origCtorObj(bufa, mode == 0 ? nullptr : static_cast<ifaces::cTSObject *>(&wa.objs[0]));
        IterSnap sa = CaptureIter(bufa, wa);

        gWorld = &wb;
        gTrace.clear();
        void *rb = ::new (bufb) cEdithObjectIterator(mode == 0 ? nullptr : static_cast<ifaces::cTSObject *>(&wb.objs[0]));
        IterSnap sb = CaptureIter(bufb, wb);

        ++ctx.cases;
        if (ra != bufa || rb != bufb || !SameSnap(sa, sb, /*compareTileXY=*/mode != 0)) {
            ctx.Fail("ConstructFromObject mode %d mismatch", mode);
        }

        // Destroy both sides and compare Release order & final refcounts.
        gWorld = &wa;
        gTrace.clear();
        origDtor(bufa);
        IterSnap da = CaptureIter(bufa, wa);

        gWorld = &wb;
        gTrace.clear();
        reinterpret_cast<cEdithObjectIterator *>(bufb)->cEdithObjectIterator::~cEdithObjectIterator();
        IterSnap db = CaptureIter(bufb, wb);

        ++ctx.cases;
        if (!SameSnap(da, db, /*compareTileXY=*/mode != 0)) {
            ctx.Fail("Destruct after ConstructFromObject mode %d mismatch", mode);
        }
    }

    // 2. Construct from tile (empty tile and non-empty tile with signed edge bytes).
    const EdithTilePos tiles[] = {{{0, 0, 1}}, {{0x7f, 0x80, 0xff}}, {{5, 9, 2}}};
    for (int t = 0; t < 3; ++t) {
        for (int empty = 0; empty < 2; ++empty) {
            World wa, wb;
            wa.Reset();
            wb.Reset();
            if (!empty) {
                wa.tileChain = {2, 3};
                wb.tileChain = {2, 3};
            }

            alignas(8) uint8_t bufa[sizeof(cEdithObjectIterator)];
            alignas(8) uint8_t bufb[sizeof(cEdithObjectIterator)];
            std::memset(bufa, 0x5a, sizeof(bufa));
            std::memset(bufb, 0x5a, sizeof(bufb));

            gWorld = &wa;
            gTrace.clear();
            void *ra = origCtorTile(bufa, &tiles[t]);
            IterSnap sa = CaptureIter(bufa, wa);

            gWorld = &wb;
            gTrace.clear();
            void *rb = ::new (bufb) cEdithObjectIterator(&tiles[t]);
            IterSnap sb = CaptureIter(bufb, wb);

            ++ctx.cases;
            if (ra != bufa || rb != bufb || !SameSnap(sa, sb)) {
                ctx.Fail("ConstructFromTile t=%d empty=%d mismatch", t, empty);
            }

            gWorld = &wa;
            gTrace.clear();
            origDtor(bufa);
            IterSnap da = CaptureIter(bufa, wa);

            gWorld = &wb;
            gTrace.clear();
            reinterpret_cast<cEdithObjectIterator *>(bufb)->cEdithObjectIterator::~cEdithObjectIterator();
            IterSnap db = CaptureIter(bufb, wb);

            ++ctx.cases;
            if (!SameSnap(da, db)) {
                ctx.Fail("Destruct after ConstructFromTile t=%d empty=%d mismatch", t, empty);
            }
        }
    }

    // 3. Destructor release order with distinct start and current objects (must Release current BEFORE start).
    {
        World wa, wb;
        wa.Reset();
        wb.Reset();
        alignas(8) uint8_t bufa[sizeof(cEdithObjectIterator)];
        alignas(8) uint8_t bufb[sizeof(cEdithObjectIterator)];

        gWorld = &wa;
        origCtorObj(bufa, &wa.objs[0]);
        ifaces::cTSObject *curA = &wa.objs[1];
        std::memcpy(bufa + 0xc, &curA, sizeof(curA));

        gWorld = &wb;
        auto *iterB = ::new (bufb) cEdithObjectIterator(&wb.objs[0]);
        iterB->mCurrentObject.mObject = &wb.objs[1];

        gWorld = &wa;
        gTrace.clear();
        origDtor(bufa);
        std::vector<uint32_t> traceA = gTrace;

        gWorld = &wb;
        gTrace.clear();
        iterB->cEdithObjectIterator::~cEdithObjectIterator();
        std::vector<uint32_t> traceB = gTrace;

        ++ctx.cases;
        if (traceA != traceB || wa.objs[0].mRefs != wb.objs[0].mRefs || wa.objs[1].mRefs != wb.objs[1].mRefs) {
            ctx.Fail("Destructor release order mismatch");
        }
    }

    // 4. Deleting destructor (0xc0bf75, slot 13): flags 0, 1, 2, 3 with FreeRecorder.
    {
        gTrace.reserve(1024);
        for (uint32_t flags : {0u, 1u, 2u, 3u}) {
            World wa, wb;
            wa.Reset();
            wb.Reset();

            void *memA = ::operator new(sizeof(cEdithObjectIterator));
            void *memB = ::operator new(sizeof(cEdithObjectIterator));
            gWorld = &wa;
            origCtorObj(memA, &wa.objs[0]);
            gWorld = &wb;
            ::new (memB) cEdithObjectIterator(&wb.objs[0]);

            size_t freesA = 0, freesB = 0;
            bool freedA = false, freedB = false;
            void *retA = nullptr;
            void *retB = nullptr;
            std::vector<uint32_t> traceA, traceB;

            {
                gWorld = &wa;
                gTrace.clear();
                difftest::FreeRecorder rec;
                retA = origDelDtor(memA, flags);
                rec.Stop();
                freesA = rec.Count();
                freedA = rec.Freed(memA);
                traceA = gTrace;
            }
            {
                gWorld = &wb;
                gTrace.clear();
                difftest::FreeRecorder rec;
                retB = CallSlot<void *>(memB, 13, flags);
                rec.Stop();
                freesB = rec.Count();
                freedB = rec.Freed(memB);
                traceB = gTrace;
            }

            if ((flags & 1) == 0) {
                ::operator delete(memA, sizeof(cEdithObjectIterator));
                ::operator delete(memB, sizeof(cEdithObjectIterator));
            }

            const bool shouldFree = (flags & 1) != 0;
            ++ctx.cases;
            if (retA != memA || retB != memB || traceA != traceB || freesA != freesB ||
                freesA != (shouldFree ? 1u : 0u) || freedA != shouldFree || freedB != shouldFree) {
                ctx.Fail("DeletingDestructor flags=%u mismatch (frees %zu/%zu)", flags, freesA, freesB);
            }
        }
    }
    gWorld = nullptr;
}

// -----------------------------------------------------------------------------
// Table-driven all-14-slots test through both vtables:
//   0: QueryInterface (0xc0c079)    7: Advance (0xc0be42)
//   1: AddRef         (0x148fb0)    8: GetObject (0x145770)
//   2: Release        (0x1bf485)    9: IsEmpty (0x744eb0)
//   3: InitFromIter   (0xc0bf94)   10: GetStartObject (0x46390)
//   4: InitFromTile   (0xc0c026)   11: GetCurrentObject (0x145770)
//   5: InitFromObject (0xc0bfd9)   12: GetTilePos (0x147780)
//   6: Equals         (0xc0bdf2)   13: DeletingDestructor (0xc0bf75)
// -----------------------------------------------------------------------------
DIFF_TEST(EdithObjectIterator_Slots, 0xc0c079)
{
    auto origCtorObj = ctx.Original<void *(__thiscall *)(void *, ifaces::cTSObject *)>(0xc0bcef);
    auto origCtorTile = ctx.Original<void *(__thiscall *)(void *, const EdithTilePos *)>(0xc0bd34);
    auto origDtor = ctx.Original<void(__thiscall *)(void *)>(0xc0bd79);

    shape::StandIn standFirst(0x7deff0, &worldobjects::FirstObjectOnTile, &StubFirstOnTile);
    shape::StandIn standAfter(0x7e33d0, &worldobjects::ObjectOnTileAfter, &StubAfterOnTile);
    shape::StandIn standBefore(0x7e3e50, &worldobjects::ObjectOnTileBefore, &StubBeforeOnTile);

    // --- Slot 0: QueryInterface (0xc0c079) + Slot 1: AddRef (0x148fb0) ---
    {
        World wa, wb;
        wa.Reset();
        wb.Reset();
        alignas(8) uint8_t bufa[sizeof(cEdithObjectIterator)];
        alignas(8) uint8_t bufb[sizeof(cEdithObjectIterator)];
        gWorld = &wa;
        origCtorObj(bufa, &wa.objs[0]);
        gWorld = &wb;
        ::new (bufb) cEdithObjectIterator(&wb.objs[0]);

        constexpr uint32_t kIidUnknown = 1;
        for (uint32_t iid : {kIidUnknown, cIEdithObjectIterator::kIid, 0x12345678u, 0u}) {
            void *sentinel = reinterpret_cast<void *>(0xdeadbeefu);
            void *outA = sentinel;
            void *outB = sentinel;
            const bool ra = CallSlot<bool>(bufa, 0, iid, &outA);
            const bool rb = CallSlot<bool>(bufb, 0, iid, &outB);
            ++ctx.cases;
            const bool expectMatch = (iid == kIidUnknown || iid == cIEdithObjectIterator::kIid);
            if (ra != rb || ra != expectMatch ||
                (expectMatch ? (outA != bufa || outB != bufb) : (outA != sentinel || outB != sentinel)) ||
                shape::Word(bufa, 4) != shape::Word(bufb, 4)) {
                ctx.Fail("QueryInterface iid=0x%x mismatch", iid);
            }
        }

        // Verify QueryInterface dispatches AddRef virtually via slot 1.
        void *vtCopyA[14], *vtCopyB[14];
        void **savedVtA = shape::VTableAt(bufa, 0);
        void **savedVtB = shape::VTableAt(bufb, 0);
        std::memcpy(vtCopyA, savedVtA, sizeof(vtCopyA));
        std::memcpy(vtCopyB, savedVtB, sizeof(vtCopyB));
        vtCopyA[1] = reinterpret_cast<void *>(&RecordedAddRef);
        vtCopyB[1] = reinterpret_cast<void *>(&RecordedAddRef);
        shape::VTableAt(bufa, 0) = vtCopyA;
        shape::VTableAt(bufb, 0) = vtCopyB;

        void *outA = nullptr, *outB = nullptr;
        gRecordedAddRefHits = 0;
        CallSlot<bool>(bufa, 0, cIEdithObjectIterator::kIid, &outA);
        const uint32_t hitsA = gRecordedAddRefHits;
        gRecordedAddRefHits = 0;
        CallSlot<bool>(bufb, 0, cIEdithObjectIterator::kIid, &outB);
        const uint32_t hitsB = gRecordedAddRefHits;

        shape::VTableAt(bufa, 0) = savedVtA;
        shape::VTableAt(bufb, 0) = savedVtB;
        ++ctx.cases;
        if (hitsA != 1 || hitsB != 1) ctx.Fail("QueryInterface virtual AddRef hits %u/%u", hitsA, hitsB);

        // Slot 1: direct AddRef calls, including wraparound edge.
        for (uint32_t start : {0u, 1u, 0xfffffffeu, 0xffffffffu}) {
            *reinterpret_cast<uint32_t *>(bufa + 4) = start;
            *reinterpret_cast<uint32_t *>(bufb + 4) = start;
            const uint32_t ra = CallSlot<uint32_t>(bufa, 1);
            const uint32_t rb = CallSlot<uint32_t>(bufb, 1);
            ++ctx.cases;
            if (ra != rb || shape::Word(bufa, 4) != shape::Word(bufb, 4)) {
                ctx.Fail("AddRef start=0x%x mismatch", start);
            }
        }

        gWorld = &wa;
        origDtor(bufa);
        gWorld = &wb;
        reinterpret_cast<cEdithObjectIterator *>(bufb)->cEdithObjectIterator::~cEdithObjectIterator();
    }

    // --- Slot 2: Release (0x1bf485) ---
    {
        gTrace.reserve(1024);
        for (uint32_t startCount : {3u, 2u, 1u, 0u}) {
            World wa, wb;
            wa.Reset();
            wb.Reset();

            void *memA = ::operator new(sizeof(cEdithObjectIterator));
            void *memB = ::operator new(sizeof(cEdithObjectIterator));
            gWorld = &wa;
            origCtorObj(memA, &wa.objs[0]);
            gWorld = &wb;
            ::new (memB) cEdithObjectIterator(&wb.objs[0]);
            *reinterpret_cast<uint32_t *>(static_cast<uint8_t *>(memA) + 4) = startCount;
            *reinterpret_cast<uint32_t *>(static_cast<uint8_t *>(memB) + 4) = startCount;

            size_t freesA = 0, freesB = 0;
            bool freedA = false, freedB = false;
            uint32_t ra = 0, rb = 0;
            std::vector<uint32_t> traceA, traceB;

            {
                gWorld = &wa;
                gTrace.clear();
                difftest::FreeRecorder rec;
                ra = CallSlot<uint32_t>(memA, 2);
                rec.Stop();
                freesA = rec.Count();
                freedA = rec.Freed(memA);
                traceA = gTrace;
            }
            {
                gWorld = &wb;
                gTrace.clear();
                difftest::FreeRecorder rec;
                rb = CallSlot<uint32_t>(memB, 2);
                rec.Stop();
                freesB = rec.Count();
                freedB = rec.Freed(memB);
                traceB = gTrace;
            }

            const bool shouldFree = (startCount <= 1u);
            ++ctx.cases;
            if (ra != rb || traceA != traceB || freesA != freesB ||
                freesA != (shouldFree ? 1u : 0u) || freedA != shouldFree || freedB != shouldFree) {
                ctx.Fail("Release startCount=%u mismatch (ret %u/%u frees %zu/%zu)", startCount, ra, rb,
                         freesA, freesB);
            }
            if (!shouldFree) {
                if (shape::Word(memA, 4) != shape::Word(memB, 4)) ctx.Fail("Release remaining count mismatch");
                gWorld = &wa;
                origDtor(memA);
                ::operator delete(memA, sizeof(cEdithObjectIterator));
                gWorld = &wb;
                delete reinterpret_cast<cEdithObjectIterator *>(memB);
            }
        }
    }

    // --- Slots 3, 4, 5, 8, 9, 10, 11, 12: InitFromIterator, InitFromTile, InitFromObject, accessors ---
    {
        World wa, wb;
        wa.Reset();
        wb.Reset();
        wa.objs[0].mTile[0] = 1; wa.objs[0].mTile[1] = 2; wa.objs[0].mTile[2] = 3;
        wa.objs[1].mTile[0] = 9; wa.objs[1].mTile[1] = 8; wa.objs[1].mTile[2] = 7;
        wa.objs[1].mReturnAltTileBuf = true;
        wa.tileChain = {2};
        for (int i = 0; i < kMaxObjs; ++i) wb.objs[i] = wa.objs[i];
        wb.tileChain = wa.tileChain;

        alignas(8) uint8_t bufa[sizeof(cEdithObjectIterator)];
        alignas(8) uint8_t bufb[sizeof(cEdithObjectIterator)];
        gWorld = &wa;
        origCtorObj(bufa, &wa.objs[0]);
        gWorld = &wb;
        ::new (bufb) cEdithObjectIterator(&wb.objs[0]);

        // Slot 3: InitFromIterator from fake iterator holding obj[1] as start, obj[3] as current, tile {4,5,6}.
        FakeIter fakeA, fakeB;
        fakeA.mStart = &wa.objs[1]; fakeA.mCur = &wa.objs[3]; fakeA.mTile = {{4, 5, 6}};
        fakeB.mStart = &wb.objs[1]; fakeB.mCur = &wb.objs[3]; fakeB.mTile = {{4, 5, 6}};

        gWorld = &wa; gTrace.clear();
        const bool r3a = CallSlot<bool>(bufa, 3, static_cast<cIEdithObjectIterator *>(&fakeA));
        IterSnap s3a = CaptureIter(bufa, wa);
        gWorld = &wb; gTrace.clear();
        const bool r3b = CallSlot<bool>(bufb, 3, static_cast<cIEdithObjectIterator *>(&fakeB));
        IterSnap s3b = CaptureIter(bufb, wb);
        ++ctx.cases;
        if (r3a != r3b || !r3a || !SameSnap(s3a, s3b)) ctx.Fail("InitFromIterator mismatch");

        // Slot 4: InitFromTile
        const EdithTilePos t4{{0x7f, 0x81, 0x04}};
        gWorld = &wa; gTrace.clear();
        const bool r4a = CallSlot<bool>(bufa, 4, &t4);
        IterSnap s4a = CaptureIter(bufa, wa);
        gWorld = &wb; gTrace.clear();
        const bool r4b = CallSlot<bool>(bufb, 4, &t4);
        IterSnap s4b = CaptureIter(bufb, wb);
        ++ctx.cases;
        if (r4a != r4b || !r4a || !SameSnap(s4a, s4b)) ctx.Fail("InitFromTile mismatch");

        // Slots 8, 9, 10, 11, 12 when non-empty.
        ++ctx.cases;
        if (wa.TagOf(CallSlot<ifaces::cTSObject *>(bufa, 8)) != wb.TagOf(CallSlot<ifaces::cTSObject *>(bufb, 8)) ||
            CallSlot<bool>(bufa, 9) != CallSlot<bool>(bufb, 9) || CallSlot<bool>(bufa, 9) != false ||
            wa.TagOf(CallSlot<ifaces::cTSObject *>(bufa, 10)) != wb.TagOf(CallSlot<ifaces::cTSObject *>(bufb, 10)) ||
            wa.TagOf(CallSlot<ifaces::cTSObject *>(bufa, 11)) != wb.TagOf(CallSlot<ifaces::cTSObject *>(bufb, 11)) ||
            std::memcmp(CallSlot<EdithTilePos *>(bufa, 12), CallSlot<EdithTilePos *>(bufb, 12), 3) != 0) {
            ctx.Fail("Accessors (non-empty) mismatch");
        }

        // Slot 5: InitFromObject(non-null with alt buffer) then InitFromObject(nullptr) (tile must remain unchanged!).
        gWorld = &wa; gTrace.clear();
        const bool r5a = CallSlot<bool>(bufa, 5, static_cast<ifaces::cTSObject *>(&wa.objs[1]));
        IterSnap s5a = CaptureIter(bufa, wa);
        gWorld = &wb; gTrace.clear();
        const bool r5b = CallSlot<bool>(bufb, 5, static_cast<ifaces::cTSObject *>(&wb.objs[1]));
        IterSnap s5b = CaptureIter(bufb, wb);
        ++ctx.cases;
        if (r5a != r5b || !r5a || !SameSnap(s5a, s5b)) ctx.Fail("InitFromObject(non-null) mismatch");

        gWorld = &wa; gTrace.clear();
        const bool r5na = CallSlot<bool>(bufa, 5, static_cast<ifaces::cTSObject *>(nullptr));
        IterSnap s5na = CaptureIter(bufa, wa);
        gWorld = &wb; gTrace.clear();
        const bool r5nb = CallSlot<bool>(bufb, 5, static_cast<ifaces::cTSObject *>(nullptr));
        IterSnap s5nb = CaptureIter(bufb, wb);
        ++ctx.cases;
        if (r5na != r5nb || !r5na || !SameSnap(s5na, s5nb)) ctx.Fail("InitFromObject(null) mismatch");

        // Slots 8, 9, 10, 11, 12 when empty.
        ++ctx.cases;
        if (CallSlot<ifaces::cTSObject *>(bufa, 8) != nullptr || CallSlot<ifaces::cTSObject *>(bufb, 8) != nullptr ||
            CallSlot<bool>(bufa, 9) != true || CallSlot<bool>(bufb, 9) != true ||
            CallSlot<ifaces::cTSObject *>(bufa, 10) != nullptr || CallSlot<ifaces::cTSObject *>(bufb, 10) != nullptr ||
            CallSlot<ifaces::cTSObject *>(bufa, 11) != nullptr || CallSlot<ifaces::cTSObject *>(bufb, 11) != nullptr ||
            std::memcmp(CallSlot<EdithTilePos *>(bufa, 12), CallSlot<EdithTilePos *>(bufb, 12), 3) != 0) {
            ctx.Fail("Accessors (empty) mismatch");
        }

        gWorld = &wa;
        origDtor(bufa);
        gWorld = &wb;
        reinterpret_cast<cEdithObjectIterator *>(bufb)->cEdithObjectIterator::~cEdithObjectIterator();
    }

    // --- Slot 6: Equals (0xc0bdf2) ---
    {
        World wa, wb;
        wa.Reset();
        wb.Reset();
        wa.objs[0].mTile[0] = 10; wa.objs[0].mTile[1] = 20; wa.objs[0].mTile[2] = 3;
        wb.objs[0] = wa.objs[0];

        alignas(8) uint8_t bufa[sizeof(cEdithObjectIterator)];
        alignas(8) uint8_t bufb[sizeof(cEdithObjectIterator)];

        auto checkEq = [&](int selfStart, int selfCur, EdithTilePos selfTile,
                           int othStart, int othCur, EdithTilePos othTile, const char *label) {
            gWorld = &wa;
            origCtorObj(bufa, selfStart < 0 ? nullptr : &wa.objs[selfStart]);
            gWorld = &wb;
            ::new (bufb) cEdithObjectIterator(selfStart < 0 ? nullptr : &wb.objs[selfStart]);

            // Set exact mCurrentObject and mTile without extra noise.
            if (selfCur != selfStart) {
                gWorld = &wa;
                if (selfCur >= 0) wa.objs[selfCur].AddRef();
                if (selfStart >= 0) wa.objs[selfStart].Release();
                ifaces::cTSObject *curA = selfCur < 0 ? nullptr : &wa.objs[selfCur];
                std::memcpy(bufa + 0xc, &curA, sizeof(curA));

                gWorld = &wb;
                reinterpret_cast<cEdithObjectIterator *>(bufb)->mCurrentObject.Assign(
                    selfCur < 0 ? nullptr : &wb.objs[selfCur]);
            }
            std::memcpy(bufa + 0x10, selfTile.mBytes, 3);
            std::memcpy(bufb + 0x10, selfTile.mBytes, 3);

            FakeIter fa, fb;
            fa.mStart = othStart < 0 ? nullptr : &wa.objs[othStart];
            fa.mCur = othCur < 0 ? nullptr : &wa.objs[othCur];
            fa.mTile = othTile;
            fb.mStart = othStart < 0 ? nullptr : &wb.objs[othStart];
            fb.mCur = othCur < 0 ? nullptr : &wb.objs[othCur];
            fb.mTile = othTile;

            gWorld = &wa; gTrace.clear();
            const bool ra = CallSlot<bool>(bufa, 6, static_cast<cIEdithObjectIterator *>(&fa));
            std::vector<uint32_t> ta = gTrace;

            gWorld = &wb; gTrace.clear();
            const bool rb = CallSlot<bool>(bufb, 6, static_cast<cIEdithObjectIterator *>(&fb));
            std::vector<uint32_t> tb = gTrace;

            ++ctx.cases;
            if (ra != rb || ta != tb) {
                ctx.Fail("Equals(%s) mismatch: ret %d/%d trace %zu/%zu", label, ra, rb, ta.size(), tb.size());
            }

            gWorld = &wa; origDtor(bufa);
            gWorld = &wb; reinterpret_cast<cEdithObjectIterator *>(bufb)->cEdithObjectIterator::~cEdithObjectIterator();
        };

        const EdithTilePos tA{{10, 20, 3}};
        const EdithTilePos tB0{{11, 20, 3}};
        const EdithTilePos tB1{{10, 21, 3}};
        const EdithTilePos tB2{{10, 20, 4}};

        checkEq(0, 0, tA, 0, 0, tA, "all-equal");
        checkEq(0, 0, tA, 0, 1, tA, "diff-cur");
        checkEq(0, -1, tA, 1, -1, tB0, "both-empty-diff-start-and-tile");
        checkEq(0, -1, tA, 0, 0, tA, "self-empty-other-nonempty");
        checkEq(0, 0, tA, 1, 0, tA, "diff-start");
        checkEq(0, 0, tA, 0, 0, tB0, "diff-tile-0");
        checkEq(0, 0, tA, 0, 0, tB1, "diff-tile-1");
        checkEq(0, 0, tA, 0, 0, tB2, "diff-tile-2");
    }

    // --- Slot 7: Advance (0xc0be42) - structured tree + 500 randomized worlds ---
    {
        auto runTree = [&](const World &proto, const EdithTilePos &tile, bool fromObj, int startObjIdx,
                           uint32_t seed) {
            World wa = proto, wb = proto;
            // Re-point internal pointers to each world's own objs[] array.
            for (int i = 0; i < kMaxObjs; ++i) {
                int pIdx = proto.IndexOf(proto.objs[i].mLinkedParent);
                wa.objs[i].mLinkedParent = pIdx < 0 ? nullptr : &wa.objs[pIdx];
                wb.objs[i].mLinkedParent = pIdx < 0 ? nullptr : &wb.objs[pIdx];
                for (int s = 0; s < 4; ++s) {
                    int cIdx = proto.IndexOf(proto.objs[i].mSlots[s]);
                    wa.objs[i].mSlots[s] = cIdx < 0 ? nullptr : &wa.objs[cIdx];
                    wb.objs[i].mSlots[s] = cIdx < 0 ? nullptr : &wb.objs[cIdx];
                }
            }

            alignas(8) uint8_t bufa[sizeof(cEdithObjectIterator)];
            alignas(8) uint8_t bufb[sizeof(cEdithObjectIterator)];
            gWorld = &wa;
            if (fromObj) origCtorObj(bufa, startObjIdx < 0 ? nullptr : &wa.objs[startObjIdx]);
            else origCtorTile(bufa, &tile);
            gWorld = &wb;
            if (fromObj) ::new (bufb) cEdithObjectIterator(startObjIdx < 0 ? nullptr : &wb.objs[startObjIdx]);
            else ::new (bufb) cEdithObjectIterator(&tile);

            for (int step = 0; step < 32; ++step) {
                gWorld = &wa; gTrace.clear();
                void *retA = CallSlot<void *>(bufa, 7);
                IterSnap sa = CaptureIter(bufa, wa);

                gWorld = &wb; gTrace.clear();
                void *retB = CallSlot<void *>(bufb, 7);
                IterSnap sb = CaptureIter(bufb, wb);

                ++ctx.cases;
                if (retA != bufa || retB != bufb || !SameSnap(sa, sb, /*compareTileXY=*/!(fromObj && startObjIdx < 0))) {
                    ctx.Fail("Advance seed=%u step=%d mismatch (cur %u/%u trace %zu/%zu)", seed, step,
                             sa.curTag, sb.curTag, sa.trace.size(), sb.trace.size());
                }
                if (sa.curTag == 0) break;
            }

            // Calling Advance one more time on an already-empty iterator must be a no-op returning this.
            gWorld = &wa; gTrace.clear();
            void *ea = CallSlot<void *>(bufa, 7);
            IterSnap sea = CaptureIter(bufa, wa);
            gWorld = &wb; gTrace.clear();
            void *eb = CallSlot<void *>(bufb, 7);
            IterSnap seb = CaptureIter(bufb, wb);
            ++ctx.cases;
            if (ea != bufa || eb != bufb || !SameSnap(sea, seb, /*compareTileXY=*/!(fromObj && startObjIdx < 0))) {
                ctx.Fail("Advance(empty) seed=%u mismatch", seed);
            }

            gWorld = &wa; origDtor(bufa);
            gWorld = &wb; reinterpret_cast<cEdithObjectIterator *>(bufb)->cEdithObjectIterator::~cEdithObjectIterator();
        };

        // Hand-crafted nested container tree:
        // Tile chain: obj0 -> obj1 -> obj2
        // obj0 slots: [null, obj3 (slot 1), obj4 (slot 2)]
        // obj3 slots: [obj5 (slot 0)]
        // obj2 slots: [obj6 (slot 0), null, obj7 (slot 2)]
        {
            World w;
            w.Reset();
            w.tileChain = {0, 1, 2};
            w.objs[0].mSlotCount = 3;
            w.objs[0].mSlots[1] = &w.objs[3];
            w.objs[0].mSlots[2] = &w.objs[4];
            w.objs[3].mContainerId = 1;
            w.objs[3].mContainerSlot = 1;
            w.objs[3].mLinkedParent = &w.objs[0];
            w.objs[3].mSlotCount = 1;
            w.objs[3].mSlots[0] = &w.objs[5];
            w.objs[4].mContainerId = -1; // negative signed 16-bit container id (still nonzero)
            w.objs[4].mContainerSlot = 2;
            w.objs[4].mLinkedParent = &w.objs[0];
            w.objs[5].mContainerId = 3;
            w.objs[5].mContainerSlot = 0;
            w.objs[5].mLinkedParent = &w.objs[3];
            w.objs[2].mSlotCount = 3;
            w.objs[2].mSlots[0] = &w.objs[6];
            w.objs[2].mSlots[2] = &w.objs[7];
            w.objs[6].mContainerId = 2;
            w.objs[6].mContainerSlot = 0;
            w.objs[6].mLinkedParent = &w.objs[2];
            w.objs[7].mContainerId = 2;
            w.objs[7].mContainerSlot = 2;
            w.objs[7].mLinkedParent = &w.objs[2];
            for (int i = 0; i < kMaxObjs; ++i) {
                w.objs[i].mTile[0] = 4;
                w.objs[i].mTile[1] = 7;
                w.objs[i].mTile[2] = 2;
            }
            const EdithTilePos t{{4, 7, 2}};
            runTree(w, t, false, -1, 9001);
            runTree(w, t, true, 1, 9002);  // start mid-tile (stops at startObject = obj1!)
            runTree(w, t, true, 3, 9003);  // start at contained object obj3
            runTree(w, t, true, -1, 9004); // start at null
        }

        // Negative mSlotCount edge (verifies signed jl/jge comparison in Advance).
        {
            World w;
            w.Reset();
            w.tileChain = {0};
            w.objs[0].mSlotCount = -1;
            w.objs[0].mSlots[0] = &w.objs[1];
            const EdithTilePos t{{1, 1, 1}};
            runTree(w, t, false, -1, 9005);
        }

        // Negative mContainerSlot (-2 -> +1 == -1) edge (verifies movsx on GetContainerSlot during ascent).
        // Start at obj1 so Advance descends into obj2 (mCurrentObject != mStartObject) and then ascends from obj2
        // to obj0 via GetContainerSlot() + 1 (-1 signed vs 0xffff unsigned, changing whether obj0 slots are queried).
        {
            World w;
            w.Reset();
            w.tileChain = {1};
            w.objs[0].mSlotCount = 1;
            w.objs[0].mSlots[0] = nullptr;
            w.objs[1].mSlotCount = 1;
            w.objs[1].mSlots[0] = &w.objs[2];
            w.objs[2].mContainerId = 1;
            w.objs[2].mContainerSlot = -2; // movsx -> -2, +1 -> -1 (if zero-extended would be 0xfffe+1=0xffff!)
            w.objs[2].mLinkedParent = &w.objs[0];
            const EdithTilePos t{{2, 3, 1}};
            runTree(w, t, true, 1, 9006);
        }

        // Self-argument calls: InitFromIterator(this), Equals(this), and aliasing InitFromTile(GetTilePos()).
        {
            World wa, wb;
            wa.Reset();
            wb.Reset();
            wa.tileChain = {0, 1};
            wb.tileChain = {0, 1};
            wa.objs[0].mTile[0] = 7;
            wa.objs[0].mTile[1] = 11;
            wa.objs[0].mTile[2] = 2;
            wb.objs[0].mTile[0] = 7;
            wb.objs[0].mTile[1] = 11;
            wb.objs[0].mTile[2] = 2;

            alignas(8) uint8_t bufa[sizeof(cEdithObjectIterator)];
            alignas(8) uint8_t bufb[sizeof(cEdithObjectIterator)];
            gWorld = &wa;
            origCtorObj(bufa, &wa.objs[0]);
            gWorld = &wb;
            ::new (bufb) cEdithObjectIterator(&wb.objs[0]);

            // Equals(this)
            gWorld = &wa;
            gTrace.clear();
            const uint8_t eqA = CallSlot<uint8_t>(bufa, 6, bufa);
            const IterSnap eqSnapA = CaptureIter(bufa, wa);
            gWorld = &wb;
            gTrace.clear();
            const uint8_t eqB = CallSlot<uint8_t>(bufb, 6, bufb);
            const IterSnap eqSnapB = CaptureIter(bufb, wb);
            ++ctx.cases;
            if ((eqA & 1u) != (eqB & 1u) || !SameSnap(eqSnapA, eqSnapB)) {
                ctx.Fail("Equals(this) mismatch: ret %u/%u", eqA & 1u, eqB & 1u);
            }

            // InitFromIterator(this) after advancing so current != start
            gWorld = &wa;
            CallSlot<void *>(bufa, 7);
            gTrace.clear();
            const uint8_t iiA = CallSlot<uint8_t>(bufa, 3, bufa);
            const IterSnap iiSnapA = CaptureIter(bufa, wa);
            gWorld = &wb;
            CallSlot<void *>(bufb, 7);
            gTrace.clear();
            const uint8_t iiB = CallSlot<uint8_t>(bufb, 3, bufb);
            const IterSnap iiSnapB = CaptureIter(bufb, wb);
            ++ctx.cases;
            if ((iiA & 1u) != (iiB & 1u) || !SameSnap(iiSnapA, iiSnapB)) {
                ctx.Fail("InitFromIterator(this) mismatch: ret %u/%u", iiA & 1u, iiB & 1u);
            }

            // InitFromTile(GetTilePos()): tile aliases &mTile (verifies read-before-write order)
            gWorld = &wa;
            gTrace.clear();
            const uint8_t itA = CallSlot<uint8_t>(bufa, 4, CallSlot<EdithTilePos *>(bufa, 12));
            const IterSnap itSnapA = CaptureIter(bufa, wa);
            gWorld = &wb;
            gTrace.clear();
            const uint8_t itB = CallSlot<uint8_t>(bufb, 4, CallSlot<EdithTilePos *>(bufb, 12));
            const IterSnap itSnapB = CaptureIter(bufb, wb);
            ++ctx.cases;
            if ((itA & 1u) != (itB & 1u) || !SameSnap(itSnapA, itSnapB)) {
                ctx.Fail("InitFromTile(GetTilePos()) mismatch: ret %u/%u", itA & 1u, itB & 1u);
            }

            gWorld = &wa;
            origDtor(bufa);
            gWorld = &wb;
            reinterpret_cast<cEdithObjectIterator *>(bufb)->~cEdithObjectIterator();
        }

        // 500 randomized tile + containment forests (acyclic trees so traversal always terminates).
        std::mt19937 rng(0x26121802u);
        for (uint32_t seed = 0; seed < 500; ++seed) {
            World w;
            w.Reset();
            const int nTile = static_cast<int>(rng() % 4); // 0..3 objects on the tile
            for (int i = 0; i < nTile; ++i) w.tileChain.push_back(i);
            // Remaining objects can be placed in containment slots of lower-indexed objects.
            int nextFree = nTile;
            for (int parent = 0; parent < nextFree && nextFree < kMaxObjs; ++parent) {
                const int nSlots = static_cast<int>(rng() % 5); // 0..4
                w.objs[parent].mSlotCount = (rng() % 16 == 0) ? -1 : nSlots;
                for (int s = 0; s < nSlots && nextFree < kMaxObjs; ++s) {
                    if (rng() % 3 == 0) {
                        int child = nextFree++;
                        w.objs[parent].mSlots[s] = &w.objs[child];
                        w.objs[child].mContainerId = static_cast<int16_t>((rng() % 2) ? (parent + 1) : -(parent + 1));
                        w.objs[child].mContainerSlot = static_cast<int16_t>(s);
                        w.objs[child].mLinkedParent = (rng() % 10 == 0) ? nullptr : &w.objs[parent];
                    }
                }
            }
            const EdithTilePos t{{static_cast<uint8_t>(rng()), static_cast<uint8_t>(rng()),
                                  static_cast<uint8_t>(rng() % 5)}};
            for (int i = 0; i < kMaxObjs; ++i) {
                w.objs[i].mTile[0] = t.mBytes[0];
                w.objs[i].mTile[1] = t.mBytes[1];
                w.objs[i].mTile[2] = t.mBytes[2];
                w.objs[i].mReturnAltTileBuf = (rng() % 2) != 0;
            }
            const bool fromObj = (rng() % 2) != 0;
            const int startIdx = (nextFree > 0 && rng() % 5 != 0) ? static_cast<int>(rng() % nextFree) : -1;
            runTree(w, t, fromObj, startIdx, seed);
        }
    }
    gWorld = nullptr;
}

// -----------------------------------------------------------------------------
// Adapter route test: original-built objects with trap vtables prove every
// adapter in cEdithObjectIteratorAdapters calls its member qualified and never
// dispatches virtually back into its own hook.
// -----------------------------------------------------------------------------
DIFF_TEST(EdithObjectIterator_Adapters, 0xc0bf94)
{
    auto origCtorObj = ctx.Original<void *(__thiscall *)(void *, ifaces::cTSObject *)>(0xc0bcef);
    auto origCtorTile = ctx.Original<void *(__thiscall *)(void *, const EdithTilePos *)>(0xc0bd34);
    shape::StandIn standFirst(0x7deff0, &worldobjects::FirstObjectOnTile, &StubFirstOnTile);
    shape::StandIn standAfter(0x7e33d0, &worldobjects::ObjectOnTileAfter, &StubAfterOnTile);
    shape::StandIn standBefore(0x7e3e50, &worldobjects::ObjectOnTileBefore, &StubBeforeOnTile);

    // Trap vtable: every hooked virtual slot (0, 3, 4, 5, 6, 7, 13) traps if called virtually!
    // Slot 1 (AddRef) is a recorder so QueryInterface's legitimate virtual AddRef is verified.
    void *trapVt[14];
    for (int i = 0; i < 14; ++i) trapVt[i] = shape::TrapFor<shape::Count<gTrapHits>>(0);
    trapVt[0] = shape::TrapFor<shape::Count<gTrapHits>>(2);  // QueryInterface (ret 8)
    trapVt[1] = reinterpret_cast<void *>(&RecordedAddRef);
    trapVt[3] = shape::TrapFor<shape::Count<gTrapHits>>(1);  // InitFromIterator (ret 4)
    trapVt[4] = shape::TrapFor<shape::Count<gTrapHits>>(1);  // InitFromTile (ret 4)
    trapVt[5] = shape::TrapFor<shape::Count<gTrapHits>>(1);  // InitFromObject (ret 4)
    trapVt[6] = shape::TrapFor<shape::Count<gTrapHits>>(1);  // Equals (ret 4)
    trapVt[7] = shape::TrapFor<shape::Count<gTrapHits>>(0);  // Advance (ret 0)
    trapVt[13] = shape::TrapFor<shape::Count<gTrapHits>>(1); // DeletingDestructor (ret 4)

    World w;
    w.Reset();
    w.tileChain = {0, 1};
    w.objs[0].mTile[0] = 3; w.objs[0].mTile[1] = 4; w.objs[0].mTile[2] = 1;
    w.objs[1].mTile[0] = 3; w.objs[1].mTile[1] = 4; w.objs[1].mTile[2] = 1;
    gWorld = &w;

    alignas(8) uint8_t raw[sizeof(cEdithObjectIterator)];
    origCtorObj(raw, &w.objs[0]);
    auto *it = reinterpret_cast<cEdithObjectIterator *>(raw);
    shape::VTableAt(raw, 0) = trapVt;
    gTrapHits = 0;
    gRecordedAddRefHits = 0;

    void *out = nullptr;
    const bool qiOk = cEdithObjectIteratorAdapters::QueryInterface(it, nullptr, cIEdithObjectIterator::kIid, &out);
    ++ctx.cases;
    if (!qiOk || out != it || gRecordedAddRefHits != 1 || gTrapHits != 0) {
        ctx.Fail("Adapter QueryInterface failed or trapped (traps=%u addref=%u)", gTrapHits, gRecordedAddRefHits);
    }

    FakeIter fake;
    fake.mStart = &w.objs[1];
    fake.mCur = &w.objs[1];
    fake.mTile = {{3, 4, 1}};
    ++ctx.cases;
    if (!cEdithObjectIteratorAdapters::InitFromIterator(it, nullptr, &fake) || gTrapHits != 0) {
        ctx.Fail("Adapter InitFromIterator failed or trapped");
    }

    const EdithTilePos tile{{3, 4, 1}};
    ++ctx.cases;
    if (!cEdithObjectIteratorAdapters::InitFromTile(it, nullptr, &tile) || gTrapHits != 0) {
        ctx.Fail("Adapter InitFromTile failed or trapped");
    }

    ++ctx.cases;
    if (!cEdithObjectIteratorAdapters::InitFromObject(it, nullptr, &w.objs[0]) || gTrapHits != 0) {
        ctx.Fail("Adapter InitFromObject failed or trapped");
    }

    fake.mStart = &w.objs[0];
    fake.mCur = &w.objs[0];
    ++ctx.cases;
    if (!cEdithObjectIteratorAdapters::Equals(it, nullptr, &fake) || gTrapHits != 0) {
        ctx.Fail("Adapter Equals failed or trapped");
    }

    cIEdithObjectIterator *adv = cEdithObjectIteratorAdapters::Advance(it, nullptr);
    ++ctx.cases;
    if (adv != it || it->mCurrentObject.Get() != &w.objs[1] || gTrapHits != 0) {
        ctx.Fail("Adapter Advance failed or trapped");
    }

    cEdithObjectIteratorAdapters::Destruct(it, nullptr);
    ++ctx.cases;
    if (gTrapHits != 0) ctx.Fail("Adapter Destruct trapped");

    // Test ConstructFromObject, ConstructFromTile, and DeletingDestructor adapters.
    gTrace.reserve(1024);
    void *heapObj = ::operator new(sizeof(cEdithObjectIterator));
    cEdithObjectIterator *built1 = cEdithObjectIteratorAdapters::ConstructFromObject(heapObj, nullptr, &w.objs[0]);
    ++ctx.cases;
    if (built1 != heapObj || !vtpair::IsTableOf(vtpair::WordAt(heapObj, 0), vtpair::Side::Ours, cEdithObjectIterator::kOriginalVTable)) {
        ctx.Fail("Adapter ConstructFromObject vtable/return mismatch");
    }
    shape::VTableAt(heapObj, 0) = trapVt;
    {
        gTrace.clear();
        difftest::FreeRecorder rec;
        void *del1 = cEdithObjectIteratorAdapters::DeletingDestructor(built1, nullptr, 1);
        rec.Stop();
        ++ctx.cases;
        if (del1 != heapObj || rec.Count() != 1 || !rec.Freed(heapObj) || gTrapHits != 0) {
            ctx.Fail("Adapter DeletingDestructor(1) failed or trapped");
        }
    }

    alignas(8) uint8_t raw2[sizeof(cEdithObjectIterator)];
    cEdithObjectIterator *built2 = cEdithObjectIteratorAdapters::ConstructFromTile(raw2, nullptr, &tile);
    ++ctx.cases;
    if (built2 != reinterpret_cast<cEdithObjectIterator *>(raw2) ||
        !vtpair::IsTableOf(vtpair::WordAt(raw2, 0), vtpair::Side::Ours, cEdithObjectIterator::kOriginalVTable)) {
        ctx.Fail("Adapter ConstructFromTile vtable/return mismatch");
    }
    shape::VTableAt(raw2, 0) = trapVt;
    {
        gTrace.clear();
        difftest::FreeRecorder rec;
        void *del0 = cEdithObjectIteratorAdapters::DeletingDestructor(built2, nullptr, 0);
        rec.Stop();
        ++ctx.cases;
        if (del0 != raw2 || rec.Count() != 0 || gTrapHits != 0) {
            ctx.Fail("Adapter DeletingDestructor(0) failed or trapped");
        }
    }

    // Also confirm origCtorTile + DeletingDestructor adapter works on original-built object.
    origCtorTile(raw2, &tile);
    shape::VTableAt(raw2, 0) = trapVt;
    cEdithObjectIteratorAdapters::DeletingDestructor(reinterpret_cast<cEdithObjectIterator *>(raw2), nullptr, 0);
    ++ctx.cases;
    if (gTrapHits != 0) ctx.Fail("Adapter DeletingDestructor on original-built trapped");
    gWorld = nullptr;
}
