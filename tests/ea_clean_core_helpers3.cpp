// Differential tests for lane 261214t (Strict Clean-Core EA Root-Blocker Helpers Round 3):
//   - 0x9afdb0  cGZDBPFIndexStaticAdapters::SetRecordMemSize (sibling implementors of cIGZDBPFIndex)
//   - 0x2a4cb0  nTSSG::SGTextPair::SGTextPair(const SGTextPair &)
//   - 0x2ec520  nGZSceneGraph::cGeometryNodeElement::cGeometryNodeElement(const cGeometryNodeElement &) (in_effect: callers)
//   - 0x548830  cEdithMTObject::QueryInterface
//   - 0x52f840  cTSObject::GetLinkedObject (slot 71)
//   - 0x52f7d0  cTSObject::GetSlotObject (slot 69)
//   - 0x204140  as2::Allocate20ViaAllocatorService
//   - 0x207e90  nPathPlanner::cQuadTree::Unlock (in_effect: callers)
//
// Pure STL skips (not reimplemented per guardrail): 0x57bf70 (std::unordered_set<uint32_t>::find; caller
// PrimRDelete.cpp:101 switched to TypeSet::find/end, covered by PrimR_Prim12), 0x17bd90 (std::_Fill_memset),
// 0x256950 / 0x2568e0 / 0x8138a0 (std::_Tree lower-bound helpers), and 0x315060 (std::basic_string copy ctor).

#include "difftest.h"

#include "app/AppServices2.h"
#include "gz/cGZDBPFIndexStatic.h"
#include "ifaces/cITSObjectSlot.h"
#include "ifaces/cTSObject.h"
#include "rz/cRZString.h"
#include "sg/cGeometryNode.h"
#include "simantics/cEdithMTObject.h"
#include "ts/cTSObject.h"
#include "ts/nTSSGNHoodOccupantManager.h"
#include "world/PathPlannerTree.h"

#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace {

void SetVTable(void *obj, void **vt)
{
    std::memcpy(obj, &vt, sizeof(vt));
}

const void *ReadVTable(const void *obj)
{
    const void *vt = nullptr;
    std::memcpy(&vt, obj, sizeof(vt));
    return vt;
}

// ============================================================================
// 1. 0x9afdb0: cGZDBPFIndexStaticAdapters::SetRecordMemSize
// ============================================================================

struct FakeDBPFIndex : cIGZDBPFIndex {
    cGZDBPFIndexRecord *mReturn = nullptr;
    const cGZPersistResourceKey *mLastKey = nullptr;
    uint32_t mLastAny = 0xdeadbeef;
    uint32_t mLastZero = 0xdeadbeef;
    int mFindCalls = 0;

    ~FakeDBPFIndex() override = default;
    bool IsModifiable() override { return false; }
    bool IsEmpty() override { return true; }
    uint32_t GetCount() override { return 0; }
    uint32_t GetTotalSize() override { return 0; }
    uint32_t GetTotalMemSize() override { return 0; }
    uint32_t GetDataEnd() override { return 0; }
    uint32_t GetSerializedSize() override { return 0; }
    void CollectTypes(std::set<uint32_t> *) override {}
    void CollectGroups(std::set<uint32_t> *) override {}
    uint32_t GetResourceKeyList(cGZDBPFResourceKeyList *, cIGZPersistResourceKeyFilter *) override { return 0; }
    cGZDBPFIndexRecord *FindRecord(const cGZPersistResourceKey *, uint32_t, uint32_t) override { return nullptr; }
    cGZDBPFIndexRecord *FindRecordForWrite(const cGZPersistResourceKey *key, uint32_t anyResource,
                                           uint32_t resourceZero) override
    {
        ++mFindCalls;
        mLastKey = key;
        mLastAny = anyResource;
        mLastZero = resourceZero;
        return mReturn;
    }
    void AddRecord(const cGZPersistResourceKey *, const cGZDBPFIndexRecord *) override {}
    bool RemoveRecord(const cGZPersistResourceKey *, cGZDBPFIndexRecord *, uint32_t, uint32_t) override { return false; }
    void SetRecordMemSize(const cGZPersistResourceKey *, uint32_t) override {}
    bool AllEntriesWithin(uint32_t, uint32_t) override { return true; }
    bool IsRangeFree(uint32_t, uint32_t) override { return true; }
    bool SetEntries(const cGZDBPFIndexEntry *, uint32_t, cIGZPersistDBSegmentNamespace *) override { return true; }
    void CopyEntries(cGZDBPFIndexEntry *, cIGZPersistDBSegmentNamespace *) override {}
    bool SetEntriesFromIndex(const uint32_t *, uint32_t, cIGZPersistDBSegmentNamespace *, uint32_t) override { return true; }
    void WriteIndexEntries(std::vector<uint32_t> *, cIGZPersistDBSegmentNamespace *, uint32_t) override {}
    void WriteCompressionDirectory(std::vector<uint32_t> *, cIGZPersistDBSegmentNamespace *, uint32_t) override {}
    void SetFlagOnAll() override {}
};

DIFF_TEST(EAHelpers3_DBPFIndex_SetRecordMemSize, 0x9afdb0)
{
    using Fn = void(__thiscall *)(cIGZDBPFIndex *, const cGZPersistResourceKey *, uint32_t);
    auto orig = ctx.Original<Fn>(0x9afdb0);
    std::mt19937 rng(0x9afdb0u);

    for (int i = 0; i < 64; ++i) {
        cGZPersistResourceKey key{rng(), rng(), rng(), rng()};
        const uint32_t initMem = (i & 1 ? 0x80000000u : 0u) | (rng() & 0x7fffffffu);
        const uint32_t newMem = (i & 2 ? 0x80000000u : 0u) | (rng() & 0x7fffffffu);
        const bool found = (i % 5) != 0;

        cGZDBPFIndexRecord recOrig{rng(), rng(), initMem};
        cGZDBPFIndexRecord recOurs = recOrig;

        FakeDBPFIndex idxOrig;
        idxOrig.mReturn = found ? &recOrig : nullptr;
        FakeDBPFIndex idxOurs;
        idxOurs.mReturn = found ? &recOurs : nullptr;

        orig(&idxOrig, &key, newMem);
        cGZDBPFIndexStaticAdapters::SetRecordMemSize(&idxOurs, nullptr, &key, newMem);

        if (idxOrig.mFindCalls != idxOurs.mFindCalls || idxOrig.mLastKey != idxOurs.mLastKey ||
            idxOrig.mLastAny != idxOurs.mLastAny || idxOrig.mLastZero != idxOurs.mLastZero)
            ctx.Fail("iter %d: FindRecordForWrite args mismatch", i);
        if (std::memcmp(&recOrig, &recOurs, sizeof(recOrig)) != 0)
            ctx.Fail("iter %d: record mismatch orig=%08x ours=%08x", i, recOrig.memSize, recOurs.memSize);
        ++ctx.cases;
    }
}

// ============================================================================
// 2. 0x2a4cb0: nTSSG::SGTextPair::SGTextPair(const SGTextPair &)
// ============================================================================

DIFF_TEST(EAHelpers3_SGTextPair_CopyConstruct, 0x2a4cb0)
{
    using Fn = nTSSG::SGTextPair *(__thiscall *)(nTSSG::SGTextPair *, const nTSSG::SGTextPair *);
    auto orig = ctx.Original<Fn>(0x2a4cb0);

    const char *const samples[] = {
        "", "x", "short_15_chars!", "exactly_16_chars", "a_very_long_string_that_uses_heap_allocation_for_testing_copy"
    };

    for (const char *s1 : samples) {
        for (const char *s2 : samples) {
            nTSSG::SGTextPair src;
            src.mFirst.mString.FromChar(s1);
            src.mSecond.mString.FromChar(s2);
            src.mFirst.mString.mRefCount = 7;
            src.mSecond.mString.mRefCount = 13;

            alignas(nTSSG::SGTextPair) uint8_t bufOrig[sizeof(nTSSG::SGTextPair)];
            alignas(nTSSG::SGTextPair) uint8_t bufOurs[sizeof(nTSSG::SGTextPair)];
            std::memset(bufOrig, 0xcd, sizeof(bufOrig));
            std::memset(bufOurs, 0xcd, sizeof(bufOurs));

            auto *pOrig = orig(reinterpret_cast<nTSSG::SGTextPair *>(bufOrig), &src);
            auto *pOurs = nTSSG::cNHoodOccupantManagerAdapters::CopyConstructTextPair(
                reinterpret_cast<nTSSG::SGTextPair *>(bufOurs), nullptr, &src);

            if (pOrig != reinterpret_cast<nTSSG::SGTextPair *>(bufOrig) ||
                pOurs != reinterpret_cast<nTSSG::SGTextPair *>(bufOurs))
                ctx.Fail("return ptr mismatch");

            if (pOrig->mFirst.mString.mString != pOurs->mFirst.mString.mString ||
                pOrig->mSecond.mString.mString != pOurs->mSecond.mString.mString ||
                pOrig->mFirst.mString.mRefCount != pOurs->mFirst.mString.mRefCount ||
                pOrig->mSecond.mString.mRefCount != pOurs->mSecond.mString.mRefCount ||
                pOurs->mFirst.mString.mRefCount != 0 || pOurs->mSecond.mString.mRefCount != 0)
                ctx.Fail("content/refcount mismatch for ('%s', '%s')", s1, s2);

            if (ReadVTable(&pOrig->mFirst.mString) != ctx.image.At<void>(cRZString::kVTable) ||
                ReadVTable(&pOurs->mFirst.mString) != cRZString::OwnVTable() ||
                ReadVTable(&pOrig->mSecond.mString) != ctx.image.At<void>(cRZString::kVTable) ||
                ReadVTable(&pOurs->mSecond.mString) != cRZString::OwnVTable())
                ctx.Fail("vtable mismatch");

            pOrig->~SGTextPair();
            pOurs->~SGTextPair();
            ++ctx.cases;
        }
    }
}

// ============================================================================
// 3. 0x2ec520: nGZSceneGraph::cGeometryNodeElement::cGeometryNodeElement(copy)
// ============================================================================

struct CountingUnknown : cIGZUnknown {
    int mId = 0;
    std::vector<int> *mLog = nullptr;
    int mRefs = 0;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        if (mLog) mLog->push_back(mId);
        return static_cast<uint32_t>(++mRefs);
    }
    uint32_t Release() override { return static_cast<uint32_t>(--mRefs); }
};

struct FakeStringPool {
    void **vt;
};
static std::vector<uint32_t> *gPoolAddRefs = nullptr;
static std::vector<uint32_t> *gPoolReleases = nullptr;
static void __fastcall FakePoolAddRef(void *, void *, uint32_t handle)
{
    if (gPoolAddRefs) gPoolAddRefs->push_back(handle);
}
static void __fastcall FakePoolRelease(void *, void *, uint32_t handle)
{
    if (gPoolReleases) gPoolReleases->push_back(handle);
}

DIFF_TEST(EAHelpers3_cGeometryNodeElement_CopyConstruct, 0x2ec520)
{
    using Elem = nGZSceneGraph::cGeometryNodeElement;
    using Fn = Elem *(__thiscall *)(Elem *, const Elem *);
    auto orig = ctx.Original<Fn>(0x2ec520);
    std::mt19937 rng(0x2ec520u);

    void *poolVt[12] = {};
    poolVt[6] = reinterpret_cast<void *>(&FakePoolAddRef);
    poolVt[7] = reinterpret_cast<void *>(&FakePoolRelease);
    FakeStringPool fakePool{poolVt};
    void **poolGlobal = ctx.image.At<void *>(0x10f9070);
    void *const savedPool = *poolGlobal;
    *poolGlobal = &fakePool;

    for (int trial = 0; trial < 20; ++trial) {
        std::vector<int> logOrig, logOurs;
        std::vector<uint32_t> poolAddOrig, poolAddOurs, poolRelOrig, poolRelOurs;
        CountingUnknown objsOrig[6], objsOurs[6];
        for (int i = 0; i < 6; ++i) {
            objsOrig[i].mId = i + 1;
            objsOrig[i].mLog = &logOrig;
            objsOurs[i].mId = i + 1;
            objsOurs[i].mLog = &logOurs;
        }

        Elem srcOrig, srcOurs;
        srcOrig.mVertexCount = srcOurs.mVertexCount = rng();
        srcOrig.mPrimitiveCount = srcOurs.mPrimitiveCount = rng();
        srcOrig.mDrawOrder = srcOurs.mDrawOrder = rng();
        srcOrig.mBoneCount = srcOurs.mBoneCount = rng();
        srcOrig.mNamePairCount = srcOurs.mNamePairCount = rng();
        srcOrig.mPrepared = srcOurs.mPrepared = static_cast<uint16_t>(rng());
        srcOrig.mUnidentified36 = srcOurs.mUnidentified36 = static_cast<uint16_t>(rng());
        const uint32_t cellVal = (trial & 1) ? 0xffffffffu : (0x100u + static_cast<uint32_t>(trial));
        srcOrig.mName.mCell.mValue = cellVal;
        srcOurs.mName.mCell.mValue = cellVal;
        srcOrig.mGroup = srcOurs.mGroup = rng();
        srcOrig.mPrimitiveType = srcOurs.mPrimitiveType = rng();
        srcOrig.mFirstIndex = srcOurs.mFirstIndex = rng();
        srcOrig.mBaseVertex = srcOurs.mBaseVertex = rng();
        srcOrig.mStateBlockBaseVertex = srcOurs.mStateBlockBaseVertex = rng();
        srcOrig.mStride0 = srcOurs.mStride0 = rng();
        srcOrig.mStride1 = srcOurs.mStride1 = rng();

        const size_t idxCount = trial == 0 ? 0 : static_cast<size_t>(1 + (rng() % 6));
        for (size_t k = 0; k < idxCount; ++k) {
            const uint32_t v = rng();
            srcOrig.mIndices.push_back(v);
            srcOurs.mIndices.push_back(v);
        }
        for (int i = 0; i < 6; ++i) {
            if ((rng() & 1) != 0) {
                srcOrig.mRefs[i].mPtr = &objsOrig[i];
                srcOurs.mRefs[i].mPtr = &objsOurs[i];
            }
        }

        alignas(Elem) uint8_t bufOrig[sizeof(Elem)];
        alignas(Elem) uint8_t bufOurs[sizeof(Elem)];
        std::memset(bufOrig, 0xaa, sizeof(bufOrig));
        std::memset(bufOurs, 0xaa, sizeof(bufOurs));

        gPoolAddRefs = &poolAddOrig;
        gPoolReleases = &poolRelOrig;
        Elem *pOrig = orig(reinterpret_cast<Elem *>(bufOrig), &srcOrig);

        gPoolAddRefs = &poolAddOurs;
        gPoolReleases = &poolRelOurs;
        Elem *pOurs = ::new (bufOurs) Elem(srcOurs);

        if (pOrig != reinterpret_cast<Elem *>(bufOrig) || pOurs != reinterpret_cast<Elem *>(bufOurs))
            ctx.Fail("trial %d: return ptr mismatch", trial);
        if (logOrig != logOurs || poolAddOrig != poolAddOurs)
            ctx.Fail("trial %d: AddRef/pool log mismatch", trial);
        if (pOrig->mVertexCount != pOurs->mVertexCount || pOrig->mPrimitiveCount != pOurs->mPrimitiveCount ||
            pOrig->mDrawOrder != pOurs->mDrawOrder || pOrig->mBoneCount != pOurs->mBoneCount ||
            pOrig->mNamePairCount != pOurs->mNamePairCount || pOrig->mPrepared != pOurs->mPrepared ||
            pOrig->mUnidentified36 != pOurs->mUnidentified36 || pOrig->mName.mCell.mValue != pOurs->mName.mCell.mValue ||
            pOrig->mGroup != pOurs->mGroup || pOrig->mIndices != pOurs->mIndices ||
            pOrig->mPrimitiveType != pOurs->mPrimitiveType || pOrig->mFirstIndex != pOurs->mFirstIndex ||
            pOrig->mBaseVertex != pOurs->mBaseVertex || pOrig->mStateBlockBaseVertex != pOurs->mStateBlockBaseVertex ||
            pOrig->mStride0 != pOurs->mStride0 || pOrig->mStride1 != pOurs->mStride1)
            ctx.Fail("trial %d: field mismatch", trial);
        for (int i = 0; i < 6; ++i) {
            if ((pOrig->mRefs[i].mPtr != nullptr) != (pOurs->mRefs[i].mPtr != nullptr))
                ctx.Fail("trial %d: ref[%d] nullness mismatch", trial, i);
        }

        gPoolAddRefs = nullptr;
        gPoolReleases = nullptr;
        pOrig->~Elem();
        pOurs->~Elem();
        // Clear raw pointers and handles on src before src destructors run.
        srcOrig.mName.mCell.mValue = 0xffffffffu;
        srcOurs.mName.mCell.mValue = 0xffffffffu;
        for (int i = 0; i < 6; ++i) {
            srcOrig.mRefs[i].mPtr = nullptr;
            srcOurs.mRefs[i].mPtr = nullptr;
        }
        ++ctx.cases;
    }
    *poolGlobal = savedPool;
}

// ============================================================================
// 4. 0x548830: cEdithMTObject::QueryInterface
// ============================================================================

struct MTQIEnv {
    int mAddRefs = 0;
};
static MTQIEnv *gMTQIEnv = nullptr;
static uint32_t __fastcall MTQI_AddRef(void *, void *)
{
    return static_cast<uint32_t>(++gMTQIEnv->mAddRefs);
}

DIFF_TEST(EAHelpers3_cEdithMTObject_QueryInterface, 0x548830)
{
    using Fn = uint8_t(__thiscall *)(cEdithMTObject *, uint32_t, void **);
    auto orig = ctx.Original<Fn>(0x548830);

    void *vt[4] = {};
    vt[1] = reinterpret_cast<void *>(&MTQI_AddRef);

    const uint32_t iids[] = {
        cEdithMTObject::kIidEdithMTObjectFace,
        cEdithMTObject::kIidEdithMTObject,
        cTSObject::kIidSerializable,
        cTSObject::kIidTSObject,
        cTSObject::kIidITSObject,
        0x00000001u, // cIGZUnknown (handled by cEdithObject)
        0x12345678u, // unknown
    };

    for (uint32_t iid : iids) {
        alignas(cEdithMTObject) uint8_t memOrig[sizeof(cEdithMTObject)]{};
        alignas(cEdithMTObject) uint8_t memOurs[sizeof(cEdithMTObject)]{};
        auto *oOrig = reinterpret_cast<cEdithMTObject *>(memOrig);
        auto *oOurs = reinterpret_cast<cEdithMTObject *>(memOurs);
        SetVTable(oOrig, vt);
        SetVTable(oOurs, vt);
        SetVTable(static_cast<cEdithObject *>(oOrig), vt);
        SetVTable(static_cast<cEdithObject *>(oOurs), vt);
        SetVTable(reinterpret_cast<uint8_t *>(static_cast<cEdithObject *>(oOrig)) + 4, vt);
        SetVTable(reinterpret_cast<uint8_t *>(static_cast<cEdithObject *>(oOurs)) + 4, vt);

        void *outOrig = reinterpret_cast<void *>(0xdeadbeefu);
        void *outOurs = reinterpret_cast<void *>(0xdeadbeefu);

        MTQIEnv envOrig{}, envOurs{};
        gMTQIEnv = &envOrig;
        const uint8_t rOrig = orig(oOrig, iid, &outOrig);
        gMTQIEnv = &envOurs;
        const uint8_t rOurs = oOurs->cEdithMTObject::QueryInterface(iid, &outOurs) ? 1 : 0;

        if (rOrig != rOurs || envOrig.mAddRefs != envOurs.mAddRefs)
            ctx.Fail("iid %08x: ret (%u vs %u) or addrefs (%d vs %d) mismatch", iid, rOrig, rOurs, envOrig.mAddRefs,
                     envOurs.mAddRefs);

        const intptr_t offOrig = outOrig == reinterpret_cast<void *>(0xdeadbeefu)
                                     ? -1
                                     : static_cast<intptr_t>(static_cast<uint8_t *>(outOrig) - memOrig);
        const intptr_t offOurs = outOurs == reinterpret_cast<void *>(0xdeadbeefu)
                                     ? -1
                                     : static_cast<intptr_t>(static_cast<uint8_t *>(outOurs) - memOurs);
        if (offOrig != offOurs)
            ctx.Fail("iid %08x: out offset mismatch (%td vs %td)", iid, offOrig, offOurs);
        ++ctx.cases;
    }
}

// ============================================================================
// 5 & 6. 0x52f840 (GetLinkedObject) & 0x52f7d0 (GetSlotObject)
// ============================================================================

struct TSObjLinkEnv {
    uint32_t mHasLinked = 0;
    uint32_t mContainerId = 0;
    void *mSlotPtr = nullptr;
    uint32_t mSlotOccupantId = 0;
    std::string mLog;
};
static TSObjLinkEnv *gLinkEnv = nullptr;

static void *__fastcall FakeGetSlot(void *, void *, int32_t idx)
{
    gLinkEnv->mLog += "GetSlot(" + std::to_string(idx) + ");";
    return gLinkEnv->mSlotPtr;
}
static uint32_t __fastcall FakeHasLinked(void *, void *)
{
    gLinkEnv->mLog += "HasLinked;";
    return gLinkEnv->mHasLinked;
}
static uint32_t __fastcall FakeGetContainerId(void *, void *)
{
    gLinkEnv->mLog += "GetContainerId;";
    return gLinkEnv->mContainerId;
}
static uint32_t __fastcall FakeSlotGetOccupantId(void *, void *)
{
    gLinkEnv->mLog += "GetOccupantId;";
    return gLinkEnv->mSlotOccupantId;
}
static void *__fastcall FakeGetResolvedObject(void *self, void *)
{
    gLinkEnv->mLog += "GetResolved;";
    return reinterpret_cast<void *>(reinterpret_cast<uintptr_t>(self) ^ 0x100u);
}

DIFF_TEST(EAHelpers3_cTSObject_GetLinkedObject, 0x52f840)
{
    using Fn = ifaces::cTSObject *(__thiscall *)(cTSObject *);
    auto orig = ctx.Original<Fn>(0x52f840);

    void *objVt[282] = {};
    objVt[72] = reinterpret_cast<void *>(&FakeHasLinked);
    objVt[73] = reinterpret_cast<void *>(&FakeGetContainerId);
    objVt[280] = reinterpret_cast<void *>(&FakeGetResolvedObject);

    struct DummyEntry {
        void **vt;
    };
    DummyEntry e1{objVt}, e2{objVt};
    void *table[4] = {&e1, nullptr, &e2, nullptr};

    alignas(ObjectRegistry) uint8_t registry[sizeof(ObjectRegistry)]{}; // raw: only its object table is read
    auto &reg = reinterpret_cast<ObjectRegistry &>(registry);
    reg.mObjectsBegin = table;
    reg.mObjectsEnd = table + 4;

    alignas(cTSObject) uint8_t mem[sizeof(cTSObject)]{};
    auto *obj = reinterpret_cast<cTSObject *>(mem);
    SetVTable(obj, objVt);
    obj->mObjectRegistry = &reg;

    const uint32_t hasVals[] = {0x00000000u, 0x12345600u, 0x00000001u, 0xabcd00ffu};
    const uint32_t idVals[] = {0x00000000u, 0x0000ffffu, 0x56780001u, 0x00000002u, 0x99990003u, 0x00000004u, 0x00000005u};

    for (uint32_t hv : hasVals) {
        for (uint32_t iv : idVals) {
            TSObjLinkEnv eOrig{hv, iv, nullptr, 0, {}}, eOurs{hv, iv, nullptr, 0, {}};
            gLinkEnv = &eOrig;
            auto *rOrig = orig(obj);
            gLinkEnv = &eOurs;
            auto *rOurs = obj->cTSObject::GetLinkedObject();
            if (rOrig != rOurs || eOrig.mLog != eOurs.mLog)
                ctx.Fail("hv=%08x iv=%08x: ret (%p vs %p) or log ('%s' vs '%s') mismatch", hv, iv, rOrig, rOurs,
                         eOrig.mLog.c_str(), eOurs.mLog.c_str());
            ++ctx.cases;
        }
    }
}

DIFF_TEST(EAHelpers3_cTSObject_GetSlotObject, 0x52f7d0)
{
    using Fn = ifaces::cTSObject *(__thiscall *)(cTSObject *, int32_t);
    auto orig = ctx.Original<Fn>(0x52f7d0);

    void *objVt[282] = {};
    objVt[68] = reinterpret_cast<void *>(&FakeGetSlot);
    objVt[280] = reinterpret_cast<void *>(&FakeGetResolvedObject);

    void *slotVt[8] = {};
    slotVt[4] = reinterpret_cast<void *>(&FakeSlotGetOccupantId);
    struct DummyObj {
        void **vt;
    };
    DummyObj fakeSlot{slotVt}, e1{objVt}, e2{objVt};
    void *table[3] = {&e1, nullptr, &e2};

    alignas(ObjectRegistry) uint8_t registry[sizeof(ObjectRegistry)]{}; // raw: only its object table is read
    auto &reg = reinterpret_cast<ObjectRegistry &>(registry);
    reg.mObjectsBegin = table;
    reg.mObjectsEnd = table + 3;

    alignas(cTSObject) uint8_t mem[sizeof(cTSObject)]{};
    auto *obj = reinterpret_cast<cTSObject *>(mem);
    SetVTable(obj, objVt);
    obj->mObjectRegistry = &reg;

    const uint32_t occVals[] = {0x00000000u, 0x0000ffffu, 0x77770001u, 0x00000002u, 0x88880003u, 0x00000004u};
    for (int hasSlot = 0; hasSlot < 2; ++hasSlot) {
        for (uint32_t ov : occVals) {
            const int32_t idx = hasSlot ? static_cast<int32_t>(ov & 7u) : -1;
            TSObjLinkEnv eOrig{0, 0, hasSlot ? &fakeSlot : nullptr, ov, {}};
            TSObjLinkEnv eOurs{0, 0, hasSlot ? &fakeSlot : nullptr, ov, {}};
            gLinkEnv = &eOrig;
            auto *rOrig = orig(obj, idx);
            gLinkEnv = &eOurs;
            auto *rOurs = obj->cTSObject::GetSlotObject(idx);
            if (rOrig != rOurs || eOrig.mLog != eOurs.mLog)
                ctx.Fail("hasSlot=%d ov=%08x: ret (%p vs %p) or log ('%s' vs '%s') mismatch", hasSlot, ov, rOrig, rOurs,
                         eOrig.mLog.c_str(), eOurs.mLog.c_str());
            ++ctx.cases;
        }
    }
}

// ============================================================================
// 7. 0x204140: as2::Allocate20ViaAllocatorService
// ============================================================================

struct FakeAllocEnv {
    std::vector<uint32_t> mSizes;
    std::vector<void *> mBlocks;
    ~FakeAllocEnv()
    {
        for (void *p : mBlocks) ::operator delete(p);
    }
};
static FakeAllocEnv *gAllocEnv = nullptr;
struct FakeAllocSvc {
    void **vt;
};
static FakeAllocSvc gFakeAllocSvc{};
static void *gFakeAllocVt[8] = {};
static FakeAllocSvc gFakeFw{};
static void *gFakeFwVt[8] = {};

static void *__fastcall FakeAlloc(void *, void *, uint32_t size)
{
    gAllocEnv->mSizes.push_back(size);
    void *p = ::operator new(size == 0 ? 1 : size);
    gAllocEnv->mBlocks.push_back(p);
    return p;
}
static uint32_t __fastcall FakeFwGetService(void *, void *, uint32_t id, uint32_t, void **out)
{
    *out = (id == 0x3ae4bea3u) ? static_cast<void *>(&gFakeAllocSvc) : nullptr;
    return 1;
}

struct AllocServiceGuard {
    difftest::Context &ctx;
    void *savedFw;
    void *savedCache;
    int savedGuard;

    explicit AllocServiceGuard(difftest::Context &c) : ctx(c)
    {
        gFakeAllocVt[3] = reinterpret_cast<void *>(&FakeAlloc);
        gFakeAllocSvc.vt = gFakeAllocVt;
        gFakeFwVt[5] = reinterpret_cast<void *>(&FakeFwGetService);
        gFakeFw.vt = gFakeFwVt;

        void **fw = ctx.image.At<void *>(0x10c9378);
        void **cache = ctx.image.At<void *>(0x10c95d4);
        int *guard = ctx.image.At<int>(0x10c95d8);
        savedFw = *fw;
        savedCache = *cache;
        savedGuard = *guard;
        *fw = &gFakeFw;
        *cache = &gFakeAllocSvc;
        *guard = 0;
    }
    ~AllocServiceGuard()
    {
        *ctx.image.At<void *>(0x10c9378) = savedFw;
        *ctx.image.At<void *>(0x10c95d4) = savedCache;
        *ctx.image.At<int>(0x10c95d8) = savedGuard;
    }
};

DIFF_TEST(EAHelpers3_Allocate20ViaAllocatorService, 0x204140)
{
    using Fn = void *(__stdcall *)(uint32_t, uint32_t);
    auto orig = ctx.Original<Fn>(0x204140);
    AllocServiceGuard scope(ctx);

    const uint32_t counts[] = {0, 1, 2, 7, 100};
    for (uint32_t c : counts) {
        FakeAllocEnv envOrig, envOurs;
        gAllocEnv = &envOrig;
        void *pOrig = orig(c, 0x12345678u);
        gAllocEnv = &envOurs;
        void *pOurs = as2::Allocate20ViaAllocatorService(c, 0x12345678u);

        if ((pOrig != nullptr) != (pOurs != nullptr) || envOrig.mSizes != envOurs.mSizes)
            ctx.Fail("count=%u: alloc mismatch", c);
        if (envOurs.mSizes.size() != 1 || envOurs.mSizes[0] != c * 20u)
            ctx.Fail("count=%u: expected %u bytes", c, c * 20u);
        ++ctx.cases;
    }
}

// ============================================================================
// 8. 0x207e90: nPathPlanner::cQuadTree::Unlock (in_effect: callers)
// ============================================================================

DIFF_TEST(EAHelpers3_cQuadTree_Unlock, 0x207e90)
{
    using Fn = void(__thiscall *)(nPathPlanner::cQuadTree *);
    auto orig = ctx.Original<Fn>(0x207e90);

    const int32_t depths[] = {0, 1, 2, 17, -1, 0x7fffffff, static_cast<int32_t>(0x80000000u)};
    for (int32_t d : depths) {
        alignas(nPathPlanner::cQuadTree) uint8_t memOrig[sizeof(nPathPlanner::cQuadTree)]{};
        alignas(nPathPlanner::cQuadTree) uint8_t memOurs[sizeof(nPathPlanner::cQuadTree)]{};
        auto *tOrig = reinterpret_cast<nPathPlanner::cQuadTree *>(memOrig);
        auto *tOurs = reinterpret_cast<nPathPlanner::cQuadTree *>(memOurs);
        tOrig->mLockDepth = d;
        tOurs->mLockDepth = d;

        orig(tOrig);
        tOurs->Unlock();

        if (tOrig->mLockDepth != tOurs->mLockDepth)
            ctx.Fail("depth=%d: orig=%d ours=%d", d, tOrig->mLockDepth, tOurs->mLockDepth);
        ++ctx.cases;
    }
}

} // namespace
