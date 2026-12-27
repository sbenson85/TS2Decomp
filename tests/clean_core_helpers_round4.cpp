// Differential tests for Lane 261214x (Strict Clean-Core EA Root-Blocker Helpers Round 4):
//   0xb460e0  cTSCameraSmoothSims1ControllerAdapters::DestroyTemplatePart
//   0xa454c0  cGeometryBuilderBehavior::Release
//   0x311420  nTSSG::BindRoofMemberFunc
//   0x148310  nGZEvent::cAbstractBehaviorTypeMT::QueryInterface (shared_vf_148310, mapped/unhooked)
#include "difftest.h"

#include "gz/cAbstractBehaviorTypeMT.h"
#include "sg/cGeometryBuilder.h"
#include "sg/cRoofManager.h"
#include "sg/cTSCameraSmoothSims1Controller.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <vector>

namespace {

// ---- 1. 0xb460e0: cTSCameraSmoothSims1Controller::~TemplatePart ----
DIFF_TEST(CleanCore4_CameraTemplatePartDtor, 0xb460e0)
{
    using OriginalFn = void(__thiscall *)(void *);
    const auto original = ctx.Original<OriginalFn>(0xb460e0);

    // 0xb460e0 resets the four vtable pointers and two vtordisp words of cAbstractBehaviorTypeT<cGenericControllerV>
    // via its vbptr at +4 (vbtable entries at +4, +8, +0xc). On our side, DestroyTemplatePart runs the compiler's
    // ~cAbstractBehaviorTypeST(); we verify both sides run cleanly without touching non-vtable/vtordisp bytes and
    // leave the object's mRefCount and surrounding fields intact.
    constexpr int32_t kVBTables[3][4] = {
        {-4, 0x10, 0x18, 0x24},
        {-4, 0x18, 0x24, 0x30},
        {-4, 0x20, 0x2c, 0x38},
    };
    constexpr uint32_t kBufSize = 0x60;

    std::mt19937 rng(0xb460e0u);
    for (int seed = 0; seed < 60; ++seed) {
        const int32_t *const vbtable = kVBTables[seed % 3];
        alignas(8) uint8_t origBuf[kBufSize];
        alignas(8) uint8_t ourBuf[kBufSize];
        for (uint32_t i = 0; i < kBufSize; ++i) origBuf[i] = static_cast<uint8_t>(rng());
        const uintptr_t vbAddr = reinterpret_cast<uintptr_t>(vbtable);
        std::memcpy(&origBuf[4], &vbAddr, 4);
        std::memcpy(ourBuf, origBuf, kBufSize);

        original(origBuf);
        cTSCameraSmoothSims1ControllerAdapters::DestroyTemplatePart(ourBuf, nullptr);

        // Mask the 4 vtable slots and 2 vtordisp slots (written as dead stores during base destruction; our compiler's
        // inline =default destructor omits dead vtable/vtordisp stores just as 0xa44ba0 does).
        auto maskDead = [&](uint8_t *buf) {
            const auto writeMask = [&](int32_t off) {
                const uint32_t masked = 0xdead0000u;
                std::memcpy(&buf[off], &masked, 4);
            };
            writeMask(0);
            writeMask(4 + vbtable[1]);
            writeMask(4 + vbtable[2]);
            writeMask(4 + vbtable[3]);
            writeMask(vbtable[1]);
            writeMask(vbtable[3]);
        };
        maskDead(origBuf);
        maskDead(ourBuf);

        ++ctx.cases;
        if (std::memcmp(origBuf, ourBuf, kBufSize) != 0) {
            ctx.Fail("0xb460e0 seed %d: non-vtable bytes differ", seed);
            return;
        }
    }
}

// ---- 2. 0xa454c0: cGeometryBuilderBehavior::Release ----
class RecordingConnectionManager : public nGZEvent::cIConnectionManager {
public:
    std::vector<const void *> mDisconnected;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    void Connect(cIGZUnknown *, uint32_t, cIGZUnknown *, uint32_t) override {}
    void Disconnect(cIGZUnknown *, uint32_t, cIGZUnknown *, uint32_t) override {}
    void DisconnectAll(cIGZUnknown *object) override { mDisconnected.push_back(object); }
    bool HasConnectionsFrom(cIGZUnknown *) override { return false; }
    bool HasConnectionsTo(cIGZUnknown *) override { return false; }
    uint32_t CountFrom(cIGZUnknown *, uint32_t) override { return 0; }
    uint32_t CountTo(cIGZUnknown *, uint32_t) override { return 0; }
    nGZEvent::cConnectionRange ConnectionsFrom(cIGZUnknown *, uint32_t) override { return {}; }
    nGZEvent::cConnectionRange ConnectionsTo(cIGZUnknown *, uint32_t) override { return {}; }
    bool IsConnected(cIGZUnknown *, uint32_t, cIGZUnknown *, uint32_t) override { return false; }
};

class TestGeometryBuilder : public nGZSceneGraph::cGeometryBuilder {
public:
    bool *mDeletedFlag = nullptr;

    ~TestGeometryBuilder() override
    {
        if (mDeletedFlag) *mDeletedFlag = true;
    }

    void Build(nGZSceneGraph::cIGeometryDataContainer *) override {}
    const char *GetName() override { return "TestBuilder"; }
};

DIFF_TEST(CleanCore4_GeometryBuilderTemplateRelease, 0xa454c0)
{
    using OriginalFn = uint32_t(__thiscall *)(void *);
    const auto original = ctx.Original<OriginalFn>(0xa454c0);

    nGZEvent::cIConnectionManager *const savedMgr = nGZSceneGraph::cGeometryBuilderBehaviorTraits::EventManagerCell();

    for (int hasMgr = 0; hasMgr <= 1; ++hasMgr) {
        for (uint32_t activeBit : {0u, 0x80000000u}) {
            for (uint32_t count : {1u, 2u, 3u, 5u}) {
                RecordingConnectionManager ourMgr;
                nGZSceneGraph::cGeometryBuilderBehaviorTraits::EventManagerCell() = hasMgr ? &ourMgr : nullptr;
                bool ourDeleted = false;
                auto *const ourObj = new TestGeometryBuilder;
                ourObj->mDeletedFlag = &ourDeleted;
                ourObj->mRefCount = activeBit | count;
                const void *const ourExpectedBehavior = static_cast<nGZEvent::cIAbstractBehavior *>(ourObj);
                const uint32_t ourRet = ourObj->Release();
                const uint32_t ourPostCount = ourDeleted ? 0u : ourObj->mRefCount;
                if (!ourDeleted) delete ourObj;

                RecordingConnectionManager origMgr;
                nGZSceneGraph::cGeometryBuilderBehaviorTraits::EventManagerCell() = hasMgr ? &origMgr : nullptr;
                bool origDeleted = false;
                auto *const origObj = new TestGeometryBuilder;
                origObj->mDeletedFlag = &origDeleted;
                origObj->mRefCount = activeBit | count;
                const void *const origExpectedBehavior = static_cast<nGZEvent::cIAbstractBehavior *>(origObj);
                uint8_t *const origTemplateThis = reinterpret_cast<uint8_t *>(origObj) + 0x10;
                const uint32_t origRet = original(origTemplateThis);
                const uint32_t origPostCount = origDeleted ? 0u : origObj->mRefCount;
                if (!origDeleted) delete origObj;

                ++ctx.cases;
                if (origRet != ourRet || origDeleted != ourDeleted || origPostCount != ourPostCount ||
                    origMgr.mDisconnected.size() != ourMgr.mDisconnected.size()) {
                    nGZSceneGraph::cGeometryBuilderBehaviorTraits::EventManagerCell() = savedMgr;
                    ctx.Fail("0xa454c0 mismatch: hasMgr=%d count=%u", hasMgr, count);
                    return;
                }
                if (!origMgr.mDisconnected.empty()) {
                    if (origMgr.mDisconnected[0] != origExpectedBehavior ||
                        ourMgr.mDisconnected[0] != ourExpectedBehavior) {
                        nGZSceneGraph::cGeometryBuilderBehaviorTraits::EventManagerCell() = savedMgr;
                        ctx.Fail("0xa454c0 DisconnectAll receiver mismatch");
                        return;
                    }
                }
            }
        }
    }

    nGZSceneGraph::cGeometryBuilderBehaviorTraits::EventManagerCell() = savedMgr;
}

// ---- 3. 0x311420: nTSSG::BindRoofMemberFunc ----
DIFF_TEST(CleanCore4_BindRoofMemberFunc, 0x311420)
{
    using OriginalFn = nTSSG::BoundRoofMemberFunc *(__cdecl *)(nTSSG::BoundRoofMemberFunc *, void *, void *, int32_t);
    const auto original = ctx.Original<OriginalFn>(0x311420);

    std::mt19937 rng(0x311420u);
    for (int seed = 0; seed < 100; ++seed) {
        nTSSG::BoundRoofMemberFunc origOut{};
        nTSSG::BoundRoofMemberFunc ourOut{};
        const uint32_t padSentinel = rng();
        origOut.mPad = padSentinel;
        ourOut.mPad = padSentinel;

        void *const obj = reinterpret_cast<void *>(static_cast<uintptr_t>(rng()));
        void *const code = reinterpret_cast<void *>(static_cast<uintptr_t>(rng()));
        const int32_t delta = static_cast<int32_t>(rng());

        auto *const origRet = original(&origOut, obj, code, delta);
        auto *const ourRet = nTSSG::BindRoofMemberFunc(&ourOut, obj, code, delta);
        ++ctx.cases;
        if (origRet != &origOut || ourRet != &ourOut ||
            std::memcmp(&origOut, &ourOut, sizeof(nTSSG::BoundRoofMemberFunc)) != 0) {
            ctx.Fail("0x311420 seed %d: bound functor mismatch", seed);
            return;
        }
    }
}

// ---- 4. 0x148310: shared_vf_148310 (nGZEvent::cAbstractBehaviorTypeMT::QueryInterface, mapped/unhooked) ----
struct TestBehaviorMTTraits {
    static nGZEvent::cIConnectionManager *&EventManagerCell()
    {
        static nGZEvent::cIConnectionManager *cell = nullptr;
        return cell;
    }
    static nGZEvent::cEventAttributeMap *Registry() { return nullptr; }
};

class TestBehaviorMT : public nGZEvent::cAbstractBehaviorTypeMT<nGZEvent::cIAbstractBehavior, TestBehaviorMTTraits> {
public:
    uint32_t mAddRefCalls = 0;

    uint32_t AddRef() override
    {
        ++mAddRefCalls;
        return cAbstractBehaviorTypeMT::AddRef();
    }
    void OnEvent(uint32_t, uint32_t, void *, cIGZUnknown *) override {}
};

DIFF_TEST(CleanCore4_BehaviorMTQueryInterface, 0x148310)
{
    using OriginalFn = bool(__thiscall *)(void *, uint32_t, void **);
    const auto original = ctx.Original<OriginalFn>(0x148310);

    constexpr uint32_t kIids[] = {0u, 1u, 0x3b253dc7u, 0xfb859324u, 0x12345678u, 0xffffffffu};
    for (uint32_t riid : kIids) {
        for (int passNull = 0; passNull <= 1; ++passNull) {
            TestBehaviorMT origObj;
            TestBehaviorMT ourObj;
            origObj.mRefCount = 5;
            ourObj.mRefCount = 5;

            void *origOut = reinterpret_cast<void *>(static_cast<uintptr_t>(0xabcdef01u));
            void *ourOut = origOut;
            void **const origOutPtr = passNull ? nullptr : &origOut;
            void **const ourOutPtr = passNull ? nullptr : &ourOut;

            const bool origRet = original(&origObj, riid, origOutPtr);
            cIGZUnknown *const iface = &ourObj;
            const bool ourRet = iface->QueryInterface(riid, ourOutPtr);

            const bool origOutIsSelf = (origOut == &origObj);
            const bool ourOutIsSelf = (ourOut == &ourObj);
            const bool origOutUntouched = (origOut == reinterpret_cast<void *>(static_cast<uintptr_t>(0xabcdef01u)));
            const bool ourOutUntouched = (ourOut == reinterpret_cast<void *>(static_cast<uintptr_t>(0xabcdef01u)));

            ++ctx.cases;
            if (origRet != ourRet || origOutIsSelf != ourOutIsSelf || origOutUntouched != ourOutUntouched ||
                origObj.mAddRefCalls != ourObj.mAddRefCalls || origObj.mRefCount != ourObj.mRefCount) {
                ctx.Fail("0x148310 mismatch: riid=0x%08x passNull=%d", riid, passNull);
                return;
            }
        }
    }
}

} // namespace
