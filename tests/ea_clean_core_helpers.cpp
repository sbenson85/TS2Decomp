// Differential tests for the 11 EA strict clean-core root-blocker helpers (lane 261213zi):
//   0xc66aeb  cGZMessageServer2::Registration copy ctor
//   0x1ad622  cRZString::SplitAt
//   0x2ecb00  nGZSceneGraph::cGeometryNodeElement destructor
//   0x92fd87  cGZWin::ChildList copy ctor
//   0x99b840  cGZPersistDBSerialRecord 2-arg ctor (zeroed key)
//   0x9a74d0  PackedFileCompression::ReleaseCountedBlock
//   0x19d510  nTSWorld::PoolRect::Intersects
//   0x210dc9  ProductRef::Assign (virtual-base counted pointer assign)
//   0x99e7b0  DirFileEntry destructor
//   0x99e2c0  DirFileEntry copy ctor
//   0x99e3e0  DirFileEntry(const cRZString &) ctor

#include "code_patch.h"
#include "difftest.h"
#include "game/game.h"
#include "gz/cGZDBSegmentDirectoryFiles.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZPersistDBSerialRecord.h"
#include "gz/cGZWin.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "rz/GeneralAllocator.h"
#include "rz/RZMemory.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "sg/cGeometryNode.h"
#include "ts/cTSCatalog.h"
#include "world/cWorldCurvedPool.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <list>
#include <new>
#include <string>
#include <vector>

namespace {

struct Rng {
    uint32_t s;
    explicit Rng(uint32_t seed) : s(seed ? seed : 0x9e3779b9u) {}
    uint32_t next()
    {
        uint32_t x = s;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        return s = x;
    }
};

#define CC_CHECK(cond)                                                                      \
    do {                                                                                    \
        ++ctx.cases;                                                                        \
        if (!(cond)) {                                                                      \
            ctx.Fail("seed %u: %s (line %d)", static_cast<unsigned>(seed), #cond, __LINE__); \
            return;                                                                         \
        }                                                                                   \
    } while (0)

// Reusable fake cIGZUnknown / cIGZMessageTarget2 that logs AddRef/Release calls in order.
struct RefLog {
    struct Event {
        uint32_t id;
        bool isAdd;
        bool operator==(const Event &o) const { return id == o.id && isAdd == o.isAdd; }
    };
    std::vector<Event> events;
};

struct LoggedUnknown : public cIGZMessageTarget2 {
    uint32_t id = 0;
    uint32_t refs = 1;
    RefLog *log = nullptr;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        if (log) log->events.push_back({id, true});
        return ++refs;
    }
    uint32_t Release() override
    {
        if (log) log->events.push_back({id, false});
        return --refs;
    }
    bool DoMessage(void *) override { return false; }
};

std::string RandomText(Rng &rng, uint32_t maxLen)
{
    uint32_t len = rng.next() % (maxLen + 1);
    std::string s;
    s.reserve(len);
    for (uint32_t i = 0; i < len; ++i) {
        static constexpr char kAlpha[] = "abcXYZ019:/\\-_. ";
        s.push_back(kAlpha[rng.next() % (sizeof(kAlpha) - 1)]);
    }
    return s;
}

void FillGarbage(void *dst, size_t bytes, Rng &rng)
{
    auto *p = static_cast<uint8_t *>(dst);
    for (size_t i = 0; i < bytes; ++i) p[i] = static_cast<uint8_t>(rng.next());
}

// ============================================================================
// 1. 0xc66aeb: cGZMessageServer2::Registration copy constructor
// ============================================================================
DIFF_TEST(CleanCore_RegistrationCopy, 0xc66aeb)
{
    using Reg = cGZMessageServer2::Registration;
    using Fn = Reg *(__thiscall *)(Reg *, const Reg *);
    auto origFn = ctx.Original<Fn>(0xc66aeb);

    for (uint32_t seed = 0; seed < 200; ++seed) {
        Rng rng(0xc66aeb00u + seed);
        RefLog logA, logB;
        logA.events.reserve(4);
        logB.events.reserve(4);
        LoggedUnknown targetA, targetB;
        targetA.id = targetB.id = 100u + seed;
        targetA.log = &logA;
        targetB.log = &logB;

        const bool hasTarget = (rng.next() & 1u) != 0;
        const uint32_t typeVal = rng.next();

        alignas(Reg) uint8_t srcBufA[sizeof(Reg)], srcBufB[sizeof(Reg)];
        alignas(Reg) uint8_t dstBufA[sizeof(Reg)], dstBufB[sizeof(Reg)];
        FillGarbage(dstBufA, sizeof(dstBufA), rng);
        std::memcpy(dstBufB, dstBufA, sizeof(dstBufA));

        cIGZMessageTarget2 *ptrA = hasTarget ? &targetA : nullptr;
        cIGZMessageTarget2 *ptrB = hasTarget ? &targetB : nullptr;
        std::memcpy(srcBufA, &ptrA, sizeof(ptrA));
        std::memcpy(srcBufA + 4, &typeVal, sizeof(typeVal));
        std::memcpy(srcBufB, &ptrB, sizeof(ptrB));
        std::memcpy(srcBufB + 4, &typeVal, sizeof(typeVal));

        auto *dstA = reinterpret_cast<Reg *>(dstBufA);
        auto *dstB = reinterpret_cast<Reg *>(dstBufB);
        auto *srcA = reinterpret_cast<const Reg *>(srcBufA);
        auto *srcB = reinterpret_cast<const Reg *>(srcBufB);

        Reg *retA = origFn(dstA, srcA);
        Reg *retB = cGZMessageServer2Adapters::ConstructRegistrationCopy(dstB, nullptr, *srcB);

        CC_CHECK(retA == dstA);
        CC_CHECK(retB == dstB);
        CC_CHECK((dstA->target.Get() == &targetA) == (dstB->target.Get() == &targetB));
        CC_CHECK((dstA->target.Get() == nullptr) == (dstB->target.Get() == nullptr));
        CC_CHECK(dstA->type == dstB->type);
        CC_CHECK(dstA->type == typeVal);
        CC_CHECK(targetA.refs == targetB.refs);
        CC_CHECK(logA.events == logB.events);
    }
}

// ============================================================================
// 2. 0x1ad622: cRZString::SplitAt
// ============================================================================
DIFF_TEST(CleanCore_RZString_SplitAt, 0x1ad622)
{
    using Fn = bool(__thiscall *)(cRZString *, uint32_t, cRZString *);
    auto origFn = ctx.Original<Fn>(0x1ad622);

    // Warm allocator.
    {
        cRZString w1("0123456789abcdef0123456789"), w2("0123456789abcdef0123456789");
        w1.SplitAt('a', w2);
    }

    for (uint32_t seed = 0; seed < 300; ++seed) {
        Rng rng(0x1ad62200u + seed);
        std::string initSrc, initOut;
        char sep = ':';
        bool selfAlias = false;

        if (seed < 12) {
            static constexpr const char *kCases[] = {
                "", ":", ":::", ":abc", "abc:", "foo:bar:baz",
                "0123456789abcdef0123456789:tail0123456789abcdef",
                "0123456789abcdef0123456789_no_sep_here_at_all",
                "a:b", "no_sep", "0123456789abcdef:", ":0123456789abcdef",
            };
            initSrc = kCases[seed];
            initOut = (seed & 1) ? "preexisting_long_output_string_over_16_chars" : "old";
            selfAlias = (seed == 1 || seed == 5 || seed == 9);
        } else {
            uint32_t maxSrc = (rng.next() & 1u) ? 48u : 12u;
            uint32_t maxOut = (rng.next() & 1u) ? 48u : 12u;
            initSrc = RandomText(rng, maxSrc);
            initOut = RandomText(rng, maxOut);
            static constexpr char kSeps[] = ":/\\ .aZ0\0";
            sep = kSeps[rng.next() % (sizeof(kSeps) - 1)];
            selfAlias = (rng.next() % 16u) == 0;
        }
        // Widen char with non-zero junk upper bytes to verify ABI only inspects low byte.
        const uint32_t sepWord = (rng.next() & 0xffffff00u) | static_cast<uint8_t>(sep);
        const uint32_t srcRef = rng.next();
        const uint32_t outRef = rng.next();

        int64_t blocksA = 0, blocksB = 0;
        bool retA = false, retB = false;
        std::string resSrcA, resOutA, resSrcB, resOutB;
        uint32_t refSrcA = 0, refOutA = 0, refSrcB = 0, refOutB = 0;

        {
            cRZString sA(initSrc), oA(initOut);
            sA.mRefCount = srcRef;
            oA.mRefCount = outRef;
            {
                difftest::AllocationCounter ac;
                retA = origFn(&sA, sepWord, selfAlias ? &sA : &oA);
                ac.Stop();
                blocksA = ac.Blocks();
            }
            resSrcA = sA.mString;
            resOutA = (selfAlias ? sA : oA).mString;
            refSrcA = sA.mRefCount;
            refOutA = (selfAlias ? sA : oA).mRefCount;
        }
        {
            cRZString sB(initSrc), oB(initOut);
            sB.mRefCount = srcRef;
            oB.mRefCount = outRef;
            {
                difftest::AllocationCounter ac;
                retB = cRZStringAdapters::SplitAt(&sB, nullptr, static_cast<char>(sepWord), selfAlias ? sB : oB);
                ac.Stop();
                blocksB = ac.Blocks();
            }
            resSrcB = sB.mString;
            resOutB = (selfAlias ? sB : oB).mString;
            refSrcB = sB.mRefCount;
            refOutB = (selfAlias ? sB : oB).mRefCount;
        }

        CC_CHECK(retA == retB);
        CC_CHECK(resSrcA == resSrcB);
        CC_CHECK(resOutA == resOutB);
        CC_CHECK(refSrcA == refSrcB);
        CC_CHECK(refOutA == refOutB);
        CC_CHECK(blocksA == blocksB);
    }
}

// ============================================================================
// 3. 0x2ecb00: nGZSceneGraph::cGeometryNodeElement destructor
// ============================================================================
namespace geom_dtor_test {
std::vector<uint32_t> *gClosedHandles = nullptr;
void __fastcall FakeServiceCellClose(ServiceCell *cell, void *)
{
    if (gClosedHandles) gClosedHandles->push_back(cell->mValue);
    cell->mValue = 0xffffffffu;
}
} // namespace geom_dtor_test

DIFF_TEST(CleanCore_GeometryNodeElement_Destruct, 0x2ecb00)
{
    using Elem = nGZSceneGraph::cGeometryNodeElement;
    using Fn = void(__thiscall *)(Elem *);
    auto origFn = ctx.Original<Fn>(0x2ecb00);

    shape::StandIn closeStand{0xaeb760, &ServiceCell::Close, &geom_dtor_test::FakeServiceCellClose};

    for (uint32_t seed = 0; seed < 200; ++seed) {
        Rng rng(0x2ecb0000u + seed);
        RefLog logA, logB;
        logA.events.reserve(8);
        logB.events.reserve(8);
        std::array<LoggedUnknown, 6> refsA, refsB;
        for (uint32_t i = 0; i < 6; ++i) {
            refsA[i].id = refsB[i].id = i + 1;
            refsA[i].log = &logA;
            refsB[i].log = &logB;
        }
        const uint32_t mask = rng.next() & 0x3fu;
        const uint32_t count = (seed % 20 == 0) ? 1500u : (rng.next() % 12u); // 1500*4 >= 4096 tests aligned delete path
        const uint32_t cellVal = rng.next();

        alignas(Elem) uint8_t bufA[sizeof(Elem)];
        alignas(Elem) uint8_t bufB[sizeof(Elem)];
        auto *eA = ::new (bufA) Elem();
        auto *eB = ::new (bufB) Elem();
        eA->mName.mCell.mValue = cellVal;
        eB->mName.mCell.mValue = cellVal;
        eA->mIndices.assign(count, seed);
        eB->mIndices.assign(count, seed);
        for (uint32_t i = 0; i < 6; ++i) {
            if (mask & (1u << i)) {
                eA->mRefs[i].mPtr = &refsA[i];
                eB->mRefs[i].mPtr = &refsB[i];
            }
        }

        std::vector<uint32_t> closedA, closedB;
        closedA.reserve(4);
        closedB.reserve(4);
        int64_t blocksA = 0, blocksB = 0;

        {
            geom_dtor_test::gClosedHandles = &closedA;
            difftest::AllocationCounter ac;
            origFn(eA);
            ac.Stop();
            blocksA = ac.Blocks();
        }
        {
            geom_dtor_test::gClosedHandles = &closedB;
            difftest::AllocationCounter ac;
            nGZSceneGraph::cGeometryNodeAdapters::DestructElement(eB, nullptr);
            ac.Stop();
            blocksB = ac.Blocks();
        }
        geom_dtor_test::gClosedHandles = nullptr;

        CC_CHECK(logA.events == logB.events);
        CC_CHECK(closedA == closedB);
        CC_CHECK(eA->mName.mCell.mValue == eB->mName.mCell.mValue);
        CC_CHECK(eA->mIndices.empty() && eB->mIndices.empty());
        CC_CHECK(blocksA == blocksB);
    }
}

// ============================================================================
// 5. 0x92fd87: cGZWin::ChildList copy constructor
// ============================================================================
DIFF_TEST(CleanCore_WinChildList_Copy, 0x92fd87)
{
    using CL = cGZWin::ChildList;
    using Fn = CL *(__thiscall *)(CL *, const CL *);
    auto origFn = ctx.Original<Fn>(0x92fd87);

    for (uint32_t seed = 0; seed < 200; ++seed) {
        Rng rng(0x92fd8700u + seed);
        CL src;
        const uint32_t n = rng.next() % 10u;
        for (uint32_t i = 0; i < n; ++i) {
            src.windows.push_back(reinterpret_cast<ifaces::cIGZWin *>(static_cast<uintptr_t>(0x1000u + rng.next())));
        }
        src.lockCount = rng.next() | 1u;

        alignas(CL) uint8_t bufA[sizeof(CL)], bufB[sizeof(CL)];
        FillGarbage(bufA, sizeof(bufA), rng);
        std::memcpy(bufB, bufA, sizeof(bufA));
        auto *dstA = reinterpret_cast<CL *>(bufA);
        auto *dstB = reinterpret_cast<CL *>(bufB);

        int64_t blocksA = 0, blocksB = 0;
        CL *retA = nullptr, *retB = nullptr;
        {
            difftest::AllocationCounter ac;
            retA = origFn(dstA, &src);
            ac.Stop();
            blocksA = ac.Blocks();
        }
        {
            difftest::AllocationCounter ac;
            retB = cGZWinAdapters::ConstructChildListCopy(dstB, nullptr, src);
            ac.Stop();
            blocksB = ac.Blocks();
        }

        CC_CHECK(retA == dstA);
        CC_CHECK(retB == dstB);
        CC_CHECK(dstA->lockCount == 0 && dstB->lockCount == 0);
        CC_CHECK(dstA->windows == dstB->windows);
        CC_CHECK(dstA->windows == src.windows);
        CC_CHECK(blocksA == blocksB);

        dstA->~ChildList();
        dstB->~ChildList();
    }
}

// ============================================================================
// 6. 0x99b840: cGZPersistDBSerialRecord 2-arg constructor (zeroed key)
// ============================================================================
DIFF_TEST(CleanCore_SerialRecord_ConstructNoKey, 0x99b840)
{
    using Fn = cGZPersistDBSerialRecord *(__thiscall *)(void *, cIGZUnknown *, uint32_t);
    auto origFn = ctx.Original<Fn>(0x99b840);
    auto ourFn = reinterpret_cast<Fn>(const_cast<uint8_t *>(&cGZPersistDBSerialRecord_ConstructorNoKey));

    for (uint32_t seed = 0; seed < 200; ++seed) {
        Rng rng(0x99b84000u + seed);
        RefLog logA, logB;
        logA.events.reserve(4);
        logB.events.reserve(4);
        LoggedUnknown childA, childB;
        childA.id = childB.id = 77u;
        childA.log = &logA;
        childB.log = &logB;

        const bool hasChild = (rng.next() & 1u) != 0;
        static constexpr uint32_t kSwapCases[] = {0u, 1u, 0xffu, 0x100u, 0x101u, 0xdeadbeefu};
        const uint32_t skipByteSwap = (seed < 6) ? kSwapCases[seed] : rng.next();

        alignas(cGZPersistDBSerialRecord) uint8_t bufA[sizeof(cGZPersistDBSerialRecord)];
        alignas(cGZPersistDBSerialRecord) uint8_t bufB[sizeof(cGZPersistDBSerialRecord)];
        FillGarbage(bufA, sizeof(bufA), rng);
        std::memcpy(bufB, bufA, sizeof(bufA));

        cGZPersistDBSerialRecord *retA = origFn(bufA, hasChild ? &childA : nullptr, skipByteSwap);
        cGZPersistDBSerialRecord *retB = ourFn(bufB, hasChild ? &childB : nullptr, skipByteSwap);

        CC_CHECK(retA == reinterpret_cast<cGZPersistDBSerialRecord *>(bufA));
        CC_CHECK(retB == reinterpret_cast<cGZPersistDBSerialRecord *>(bufB));
        CC_CHECK(logA.events == logB.events);
        CC_CHECK(childA.refs == childB.refs);

        auto vtAt = [](const uint8_t *b, size_t off) {
            const void *v = nullptr;
            std::memcpy(&v, b + off, sizeof(v));
            return v;
        };
        CC_CHECK(vtAt(bufA, 0x00) == GameAddress(cGZPersistDBSerialRecord::kVTable));
        CC_CHECK(vtAt(bufB, 0x00) == cGZPersistDBSerialRecord::OwnVTable());
        CC_CHECK(vtAt(bufA, 0x04) == GameAddress(cGZPersistDBSerialRecord::kRecordVTable));
        CC_CHECK(vtAt(bufB, 0x04) == cGZPersistDBSerialRecord::OwnRecordVTable());
        CC_CHECK(vtAt(bufA, 0x20) == GameAddress(cGZPersistDBSerialRecord::kOStreamVTable));
        CC_CHECK(vtAt(bufB, 0x20) == cGZPersistDBSerialRecord::OwnOStreamVTable());
        CC_CHECK(vtAt(bufA, 0x30) == GameAddress(cGZPersistDBSerialRecord::kIStreamVTable));
        CC_CHECK(vtAt(bufB, 0x30) == cGZPersistDBSerialRecord::OwnIStreamVTable());

        CC_CHECK(std::memcmp(bufA + 0x08, bufB + 0x08, 0x14) == 0);
        void *storedA = nullptr, *storedB = nullptr;
        std::memcpy(&storedA, bufA + 0x1c, 4);
        std::memcpy(&storedB, bufB + 0x1c, 4);
        CC_CHECK(storedA == (hasChild ? static_cast<void *>(&childA) : nullptr));
        CC_CHECK(storedB == (hasChild ? static_cast<void *>(&childB) : nullptr));
        CC_CHECK(std::memcmp(bufA + 0x24, bufB + 0x24, 0x0c) == 0);
        CC_CHECK(std::memcmp(bufA + 0x34, bufB + 0x34, 0x0d) == 0);
    }
}

// ============================================================================
// 7. 0x9a74d0: PackedFileCompression::ReleaseCountedBlock
// ============================================================================
namespace counted_block_test {
struct FreeEvent {
    GeneralAllocator *allocator;
    void *ptr;
    bool operator==(const FreeEvent &o) const { return allocator == o.allocator && ptr == o.ptr; }
};
std::vector<FreeEvent> *gFrees = nullptr;
void __fastcall FakeGeneralFree(GeneralAllocator *alloc, void *, void *mem)
{
    if (gFrees) gFrees->push_back({alloc, mem});
}
} // namespace counted_block_test

DIFF_TEST(CleanCore_ReleaseCountedBlock, 0x9a74d0)
{
    using Fn = void(__thiscall *)(uint32_t **);
    auto origFn = ctx.Original<Fn>(0x9a74d0);

    shape::StandIn freeStand{0x1c6c5a, &GeneralAllocator::Free, &counted_block_test::FakeGeneralFree};

    for (uint32_t seed = 0; seed < 200; ++seed) {
        Rng rng(0x9a74d000u + seed);
        const bool isNull = (rng.next() % 5u) == 0;
        static constexpr int32_t kCounts[] = {1, 2, 3, 0, -1, 100};
        const int32_t initCount = (seed < 6) ? kCounts[seed] : static_cast<int32_t>(rng.next() % 5u);

        uint32_t blockA = static_cast<uint32_t>(initCount);
        uint32_t blockB = static_cast<uint32_t>(initCount);
        uint32_t *slotA = isNull ? nullptr : &blockA;
        uint32_t *slotB = isNull ? nullptr : &blockB;

        std::vector<counted_block_test::FreeEvent> freesA, freesB;

        counted_block_test::gFrees = &freesA;
        origFn(&slotA);

        counted_block_test::gFrees = &freesB;
        PackedFileCompression::ReleaseCountedBlock(&slotB, nullptr);
        counted_block_test::gFrees = nullptr;

        CC_CHECK(blockA == blockB);
        CC_CHECK((slotA == nullptr) == (slotB == nullptr));
        CC_CHECK(freesA.size() == freesB.size());
        if (!freesA.empty()) {
            CC_CHECK(freesA[0].allocator == &ts2_rva_10cb098);
            CC_CHECK(freesB[0].allocator == &ts2_rva_10cb098);
            CC_CHECK(freesA[0].ptr == &blockA);
            CC_CHECK(freesB[0].ptr == &blockB);
        }
    }
}

// ============================================================================
// 8. 0x19d510: nTSWorld::PoolRect::Intersects
// ============================================================================
DIFF_TEST(CleanCore_PoolRect_Intersects, 0x19d510)
{
    using Rect = nTSWorld::PoolRect;
    using Fn = bool(__thiscall *)(const Rect *, const Rect *);
    auto origFn = ctx.Original<Fn>(0x19d510);

    const float qnan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();

    std::vector<std::pair<Rect, Rect>> cases = {
        {{0.0f, 0.0f, 10.0f, 10.0f}, {5.0f, 5.0f, 15.0f, 15.0f}},
        {{0.0f, 0.0f, 10.0f, 10.0f}, {10.0f, 0.0f, 20.0f, 10.0f}},
        {{0.0f, 0.0f, 10.0f, 10.0f}, {0.0f, 10.0f, 10.0f, 20.0f}},
        {{0.0f, 0.0f, 10.0f, 10.0f}, {10.001f, 0.0f, 20.0f, 10.0f}},
        {{0.0f, 0.0f, 10.0f, 10.0f}, {0.0f, 10.001f, 10.0f, 20.0f}},
        {{10.001f, 0.0f, 20.0f, 10.0f}, {0.0f, 0.0f, 10.0f, 10.0f}},
        {{0.0f, 10.001f, 10.0f, 20.0f}, {0.0f, 0.0f, 10.0f, 10.0f}},
        {{-0.0f, -0.0f, +0.0f, +0.0f}, {+0.0f, +0.0f, -0.0f, -0.0f}},
        {{-inf, -inf, inf, inf}, {0.0f, 0.0f, 1.0f, 1.0f}},
        {{0.0f, 0.0f, 1.0f, 1.0f}, {inf, 0.0f, inf, 1.0f}},
        {{qnan, 0.0f, 10.0f, 10.0f}, {0.0f, 0.0f, 5.0f, 5.0f}},
        {{0.0f, qnan, 10.0f, 10.0f}, {0.0f, 0.0f, 5.0f, 5.0f}},
        {{0.0f, 0.0f, qnan, 10.0f}, {20.0f, 0.0f, 25.0f, 5.0f}},
        {{0.0f, 0.0f, 10.0f, qnan}, {0.0f, 20.0f, 5.0f, 25.0f}},
        {{0.0f, 0.0f, 10.0f, 10.0f}, {qnan, 0.0f, 5.0f, 5.0f}},
        {{0.0f, 0.0f, 10.0f, 10.0f}, {0.0f, qnan, 5.0f, 5.0f}},
        {{0.0f, 0.0f, 10.0f, 10.0f}, {0.0f, 0.0f, qnan, 5.0f}},
        {{0.0f, 0.0f, 10.0f, 10.0f}, {0.0f, 0.0f, 5.0f, qnan}},
    };
    for (uint32_t seed = 0; seed < cases.size(); ++seed) {
        const auto &[a, b] = cases[seed];
        const bool rA = origFn(&a, &b);
        const bool rB = nTSWorld::cWorldCurvedPoolAdapters::PoolRectIntersects(&a, nullptr, b);
        CC_CHECK(rA == rB);
    }

    for (uint32_t seed = 0; seed < 500; ++seed) {
        Rng rng(0x19d51000u + seed);
        auto rf = [&]() -> float {
            const uint32_t k = rng.next() % 16u;
            if (k == 0) return qnan;
            if (k == 1) return -0.0f;
            if (k == 2) return 0.0f;
            return static_cast<float>(static_cast<int32_t>(rng.next() % 21u) - 10) * 0.5f;
        };
        Rect a{rf(), rf(), rf(), rf()};
        Rect b{rf(), rf(), rf(), rf()};
        const bool rA = origFn(&a, &b);
        const bool rB = nTSWorld::cWorldCurvedPoolAdapters::PoolRectIntersects(&a, nullptr, b);
        CC_CHECK(rA == rB);
    }
}

// ============================================================================
// 9. 0x210dc9: ProductRef::Assign (virtual-base counted pointer assign)
// ============================================================================
struct FakeVBProduct {
    const void *vtable = nullptr;   // +0x00
    const int32_t *vbptr = nullptr; // +0x04
    uint32_t pad[4] = {};           // +0x08..+0x17
    LoggedUnknown unknown;          // +0x18 (offset from +4 is +0x14)
    int32_t vbtable[2] = {0, static_cast<int32_t>(offsetof(FakeVBProduct, unknown) - 4)};

    FakeVBProduct() { vbptr = vbtable; }
};

DIFF_TEST(CleanCore_ProductRef_Assign, 0x210dc9)
{
    using Fn = ProductRef *(__thiscall *)(ProductRef *, void *);
    auto origFn = ctx.Original<Fn>(0x210dc9);

    for (uint32_t seed = 0; seed < 200; ++seed) {
        Rng rng(0x210dc900u + seed);
        RefLog logA, logB;
        logA.events.reserve(4);
        logB.events.reserve(4);
        FakeVBProduct p1A, p2A, p1B, p2B;
        p1A.unknown.id = p1B.unknown.id = 1;
        p2A.unknown.id = p2B.unknown.id = 2;
        p1A.unknown.log = p2A.unknown.log = &logA;
        p1B.unknown.log = p2B.unknown.log = &logB;

        auto pick = [&](uint32_t idx, FakeVBProduct &a, FakeVBProduct &b) -> void * {
            if (idx == 0) return nullptr;
            return (idx == 1) ? static_cast<void *>(&a) : static_cast<void *>(&b);
        };
        const uint32_t oldIdx = rng.next() % 3u;
        const uint32_t newIdx = rng.next() % 3u;

        void *oldA = pick(oldIdx, p1A, p2A);
        void *newA = pick(newIdx, p1A, p2A);
        void *oldB = pick(oldIdx, p1B, p2B);
        void *newB = pick(newIdx, p1B, p2B);

        alignas(ProductRef) uint8_t refBufA[sizeof(ProductRef)], refBufB[sizeof(ProductRef)];
        std::memcpy(refBufA, &oldA, sizeof(oldA));
        std::memcpy(refBufB, &oldB, sizeof(oldB));
        auto *refA = reinterpret_cast<ProductRef *>(refBufA);
        auto *refB = reinterpret_cast<ProductRef *>(refBufB);

        ProductRef *retA = origFn(refA, newA);
        ProductRef *retB = cTSCatalogAdapters::AssignProductRef(refB, nullptr, newB);

        CC_CHECK(retA == refA);
        CC_CHECK(retB == refB);
        CC_CHECK(static_cast<void *>(refA->Get()) == newA);
        CC_CHECK(static_cast<void *>(refB->Get()) == newB);
        CC_CHECK(logA.events == logB.events);
        CC_CHECK(p1A.unknown.refs == p1B.unknown.refs);
        CC_CHECK(p2A.unknown.refs == p2B.unknown.refs);
    }
}

// ============================================================================
// 10. 0x99e7b0: DirFileEntry destructor
// ============================================================================
DIFF_TEST(CleanCore_DirFileEntry_Destruct, 0x99e7b0)
{
    using Fn = void(__thiscall *)(DirFileEntry *);
    auto origFn = ctx.Original<Fn>(0x99e7b0);

    for (uint32_t seed = 0; seed < 200; ++seed) {
        Rng rng(0x99e7b000u + seed);
        const std::string text = (seed % 25 == 0) ? std::string(4200, 'x') : RandomText(rng, (rng.next() & 1u) ? 48u : 12u);
        const uint32_t nOpen = rng.next() % 5u;

        RefLog logA, logB;
        logA.events.reserve(8);
        logB.events.reserve(8);
        std::array<LoggedUnknown, 5> recsA, recsB;
        for (uint32_t i = 0; i < 5; ++i) {
            recsA[i].id = recsB[i].id = i + 1;
            recsA[i].log = &logA;
            recsB[i].log = &logB;
        }

        alignas(DirFileEntry) uint8_t bufA[sizeof(DirFileEntry)], bufB[sizeof(DirFileEntry)];
        auto *eA = ::new (bufA) DirFileEntry();
        auto *eB = ::new (bufB) DirFileEntry();
        eA->name.mString = text;
        eB->name.mString = text;
        for (uint32_t i = 0; i < nOpen; ++i) {
            const bool isNull = (rng.next() % 4u) == 0;
            eA->open.emplace_back(isNull ? nullptr : reinterpret_cast<cGZDBSDFRecord *>(&recsA[i]));
            eB->open.emplace_back(isNull ? nullptr : reinterpret_cast<cGZDBSDFRecord *>(&recsB[i]));
        }

        int64_t blocksA = 0, blocksB = 0;
        {
            difftest::AllocationCounter ac;
            origFn(eA);
            ac.Stop();
            blocksA = ac.Blocks();
        }
        {
            difftest::AllocationCounter ac;
            cGZDBSegmentDirectoryFilesAdapters::DestructDirFileEntry(eB, nullptr);
            ac.Stop();
            blocksB = ac.Blocks();
        }

        CC_CHECK(logA.events == logB.events);
        CC_CHECK(eA->name.mString.empty() && eB->name.mString.empty());
        CC_CHECK(blocksA == blocksB);
    }
}

// ============================================================================
// 11. 0x99e2c0: DirFileEntry copy constructor
// ============================================================================
DIFF_TEST(CleanCore_DirFileEntry_Copy, 0x99e2c0)
{
    using Fn = DirFileEntry *(__thiscall *)(DirFileEntry *, const DirFileEntry *);
    auto origFn = ctx.Original<Fn>(0x99e2c0);

    for (uint32_t seed = 0; seed < 200; ++seed) {
        Rng rng(0x99e2c000u + seed);
        const std::string text = RandomText(rng, (rng.next() & 1u) ? 48u : 12u);
        const uint32_t nOpen = rng.next() % 5u;

        RefLog logA, logB;
        logA.events.reserve(8);
        logB.events.reserve(8);
        std::array<LoggedUnknown, 5> recsA, recsB;
        for (uint32_t i = 0; i < 5; ++i) {
            recsA[i].id = recsB[i].id = i + 10;
            recsA[i].log = &logA;
            recsB[i].log = &logB;
        }

        DirFileEntry srcA, srcB;
        srcA.name.mString = text;
        srcA.name.mRefCount = rng.next() | 1u;
        srcB.name.mString = text;
        srcB.name.mRefCount = srcA.name.mRefCount;
        for (uint32_t i = 0; i < nOpen; ++i) {
            const bool isNull = (rng.next() % 4u) == 0;
            srcA.open.emplace_back(isNull ? nullptr : reinterpret_cast<cGZDBSDFRecord *>(&recsA[i]));
            srcB.open.emplace_back(isNull ? nullptr : reinterpret_cast<cGZDBSDFRecord *>(&recsB[i]));
        }

        alignas(DirFileEntry) uint8_t bufA[sizeof(DirFileEntry)], bufB[sizeof(DirFileEntry)];
        FillGarbage(bufA, sizeof(bufA), rng);
        std::memcpy(bufB, bufA, sizeof(bufA));
        auto *dstA = reinterpret_cast<DirFileEntry *>(bufA);
        auto *dstB = reinterpret_cast<DirFileEntry *>(bufB);

        int64_t blocksA = 0, blocksB = 0;
        DirFileEntry *retA = nullptr, *retB = nullptr;
        {
            difftest::AllocationCounter ac;
            retA = origFn(dstA, &srcA);
            ac.Stop();
            blocksA = ac.Blocks();
        }
        {
            difftest::AllocationCounter ac;
            retB = cGZDBSegmentDirectoryFilesAdapters::CopyDirFileEntry(dstB, nullptr, srcB);
            ac.Stop();
            blocksB = ac.Blocks();
        }

        CC_CHECK(retA == dstA);
        CC_CHECK(retB == dstB);
        CC_CHECK(dstA->name.VTableWordForBuilders() == cRZString::GameVTable());
        CC_CHECK(dstB->name.VTableWordForBuilders() == cRZString::OwnVTable());
        CC_CHECK(dstA->name.mString == dstB->name.mString);
        CC_CHECK(dstA->name.mRefCount == 0 && dstB->name.mRefCount == 0);
        CC_CHECK(dstA->open.size() == dstB->open.size());
        CC_CHECK(logA.events == logB.events);
        CC_CHECK(blocksA == blocksB);

        auto itA = dstA->open.begin(), itB = dstB->open.begin();
        for (uint32_t i = 0; i < nOpen; ++i, ++itA, ++itB) {
            const bool nullA = itA->record == nullptr;
            const bool nullB = itB->record == nullptr;
            CC_CHECK(nullA == nullB);
            if (!nullA) {
                CC_CHECK(reinterpret_cast<LoggedUnknown *>(itA->record)->id ==
                         reinterpret_cast<LoggedUnknown *>(itB->record)->id);
            }
        }

        dstA->~DirFileEntry();
        dstB->~DirFileEntry();
    }
}

// ============================================================================
// 12. 0x99e3e0: DirFileEntry(const cRZString &) constructor
// ============================================================================
DIFF_TEST(CleanCore_DirFileEntry_ConstructFromName, 0x99e3e0)
{
    using Fn = DirFileEntry *(__thiscall *)(DirFileEntry *, const cRZString *);
    auto origFn = ctx.Original<Fn>(0x99e3e0);

    for (uint32_t seed = 0; seed < 200; ++seed) {
        Rng rng(0x99e3e000u + seed);
        cRZString src(RandomText(rng, (rng.next() & 1u) ? 48u : 12u));
        src.mRefCount = rng.next() | 1u;

        alignas(DirFileEntry) uint8_t bufA[sizeof(DirFileEntry)], bufB[sizeof(DirFileEntry)];
        FillGarbage(bufA, sizeof(bufA), rng);
        std::memcpy(bufB, bufA, sizeof(bufA));
        auto *dstA = reinterpret_cast<DirFileEntry *>(bufA);
        auto *dstB = reinterpret_cast<DirFileEntry *>(bufB);

        int64_t blocksA = 0, blocksB = 0;
        DirFileEntry *retA = nullptr, *retB = nullptr;
        {
            difftest::AllocationCounter ac;
            retA = origFn(dstA, &src);
            ac.Stop();
            blocksA = ac.Blocks();
        }
        {
            difftest::AllocationCounter ac;
            retB = cGZDBSegmentDirectoryFilesAdapters::ConstructDirFileEntry(dstB, nullptr, src);
            ac.Stop();
            blocksB = ac.Blocks();
        }

        CC_CHECK(retA == dstA);
        CC_CHECK(retB == dstB);
        CC_CHECK(dstA->name.VTableWordForBuilders() == cRZString::GameVTable());
        CC_CHECK(dstB->name.VTableWordForBuilders() == cRZString::OwnVTable());
        CC_CHECK(dstA->name.mString == dstB->name.mString);
        CC_CHECK(dstA->name.mRefCount == 0 && dstB->name.mRefCount == 0);
        CC_CHECK(dstA->open.empty() && dstB->open.empty());
        CC_CHECK(blocksA == blocksB);

        dstA->~DirFileEntry();
        dstB->~DirFileEntry();
    }
}

#undef CC_CHECK

} // namespace
