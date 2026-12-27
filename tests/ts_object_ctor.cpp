// Differential tests for cTSObject's constructor (0x52c4b0, src/ts/cTSObjectCtor.cpp) and its embedded cEdithObject
// subobject constructor (0x578b50).
//
// Coverage:
//   - TSObject_ConstructTreeSim (0x578b50): 1,000 seeds with non-zero pre-filled raw memory + guard bytes, with/without
//     debug service. Compares return value, call trace, all three cEdithObject vtables (+0, +4, +0x70), every byte
//     (mStack vtable normalized via vtpair::ToGameWords, mReplayMap heap shape verified, mComponents zeroed), refcounts,
//     teardown via +4 deleting destructor, and AllocationCounter::Blocks() == 0.
//   - TSObject_Construct (0x52c4b0): 600 seeds with non-zero pre-filled raw memory + guard bytes across all branches:
//     null/non-null registry, with/without debug service, null/non-null selector->GetFileRef(), persist GetResource
//     success/failure (including non-zero upper bytes with al==0 and non-null *out on failure), varied string counts
//     (0/1/small/noisy upper bits), GetWordField(0x2d), GetField(0x3a) (<8 / negative / 7 / 8 / >8 / noisy upper bits),
//     GetField(0x3b) (0 / 1 / small / 255 / 256 / >256 clamp), GZCOM GetClassObject success/failure for both
//     cTSStringSet and cTSInventoryToken, and distinct TSGlobals()->GetSimulator() return values across the two calls.
//     Compares return value, call trace, all four pre-A2 vtable words (+0, +4, +8, +0x74), byte-for-byte state (heap
//     pointers verified by pointed-to contents/shapes), refcounts, load refs, and zero leaks across CRT + game heaps.
//   - TSObject_ConstructDestructMatrix (0x52c4b0 / 0x52cef0): full 4-way populated lifetime matrix
//     (orig ctor / our ctor) x (orig dtor / our dtor) on populated cTSObject instances (object arrays grown through
//     GZServiceAllocator, material overrides map with heap strings, named entries/pairs, alarms, effects, slot vectors,
//     footprint caches, counted pointers, and tree sim components) under svcfx::AllocatorScope + AllocationCounter +
//     HeapWatcher, asserting AllocationCounter::Blocks() == 0 and GeneralAllocator live blocks == 0 in all 4 combos.
//
// Narrowed (docs/verification.md):
//   - selector is always non-null because the original dereferences mSelector unchecked at 0x52c845 (AddLoadRef).
//   - mDefinition returned by selector->GetDefinition() is always non-null because the original dereferences it
//     unchecked at 0x52c8f2 (GetWordField(0x2d)).
//   - Raw heap pointer addresses (mReplayMap, mOwnerTable1, mOwnerTable2, mObjectArrays, mObjectArrayCursors,
//     mAttachment, mMaterialOverrides sentinel) are not compared by address; their pointed-to contents, sizes,
//     capacities, refcounts, and vtable identities are compared instead.
//   - Struct padding bytes (cTSTreeSim +0x2d..+0x2f, +0x3a..+0x3b, +0x6d..+0x6f; cTSObject +0x87, +0x8e..+0x8f,
//     +0x18a..+0x18b, +0x1ce..+0x1cf, +0x1e3, +0x236..+0x237, +0x281..+0x283, +0x29e..+0x29f, +0x2a7, +0x2e4..+0x2e7
//     including the empty TSObjectEffectLess comparator byte at +0x2e4, and +0x2e9..+0x2eb) are masked: MSVC 14.40
//     widens adjacent zero stores into aligned dwords, leaving different padding bytes than MSVC 2003 while every
//     live and untouched member field matches byte-for-byte.
#include "code_patch.h"
#include "free_recorder.h"
#include "shape.h"
#include "simantics_treesim_services.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "gz/cIGZCOM.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/cGZAllocatorService.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSRelationshipTable.h"
#include "ts/cTSStringSet.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace {

using namespace tsw;
using shape::P;

// --- Shared watched-block tracker (covers both CRT heap via AllocationCounter and GeneralAllocator via HeapWatcher) --
// Tracks live watched pointers in a fixed-capacity table (zero heap allocations) so duplicate notifications from
// AllocatorScope (service slot + patched RZMemory::Malloc/Free) and frees of NotCounted test buffers never skew counts.

struct WatchedHeapCounter {
    static constexpr size_t kCap = 4096;
    static inline void *sSlots[kCap] = {};
    static inline int64_t sLiveBlocks = 0;
    static inline bool sOverflow = false;

    static void OnAlloc(void *p, size_t)
    {
        if (!p) return;
        size_t idx = (reinterpret_cast<uintptr_t>(p) * 2654435761u) & (kCap - 1);
        for (size_t probe = 0; probe < kCap; ++probe) {
            void *const cur = sSlots[idx];
            if (cur == p) return; // already recorded (duplicate notification from AllocatorScope)
            if (cur == nullptr || cur == reinterpret_cast<void *>(1)) {
                sSlots[idx] = p;
                ++sLiveBlocks;
                return;
            }
            idx = (idx + 1) & (kCap - 1);
        }
        sOverflow = true;
    }
    static void OnResize(void *, size_t) {}
    static void OnFree(void *p)
    {
        if (!p) return;
        size_t idx = (reinterpret_cast<uintptr_t>(p) * 2654435761u) & (kCap - 1);
        for (size_t probe = 0; probe < kCap; ++probe) {
            void *const cur = sSlots[idx];
            if (cur == nullptr) return; // never tracked (e.g., allocated under NotCounted)
            if (cur == p) {
                sSlots[idx] = reinterpret_cast<void *>(1); // tombstone
                --sLiveBlocks;
                return;
            }
            idx = (idx + 1) & (kCap - 1);
        }
    }

    static constexpr difftest::HeapWatcher kWatcher = {&OnAlloc, &OnResize, &OnFree};

    WatchedHeapCounter()
    {
        std::memset(sSlots, 0, sizeof(sSlots));
        sLiveBlocks = 0;
        sOverflow = false;
        difftest::WatchHeap(&kWatcher);
    }
    ~WatchedHeapCounter() { difftest::WatchHeap(nullptr); }
    int64_t Blocks() const { return sLiveBlocks; }
    bool Overflowed() const { return sOverflow; }
};

void *const *TableAt(uint32_t word)
{
    return static_cast<void *const *>(reinterpret_cast<const void *>(static_cast<uintptr_t>(word)));
}

// --- 0x578b50 helpers -------------------------------------------------------------------------------------------------

struct TreeSimResult {
    std::vector<uint32_t> trace;
    std::vector<uint32_t> state;
    uint32_t ret = 0;
};

bool HasEdithTables(const cEdithObject *obj, int side)
{
    const uint32_t words[3] = {vtpair::WordAt(obj, 0), vtpair::WordAt(obj, 4), vtpair::WordAt(obj, 0x70)};
    const uint32_t rvas[3] = {cEdithObject::kVTable, cEdithObject::kUnknownVTable, cEdithObject::kEdithVTable};
    const vtpair::Side expected = side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
    for (int i = 0; i < 3; ++i) {
        if (!vtpair::IsTableOf(words[i], expected, rvas[i])) return false;
    }
    return true;
}

bool IsTreeSimPadding(uint32_t off)
{
    return (off >= 0x2d && off < 0x30) || (off >= 0x3a && off < 0x3c) || (off >= 0x6d && off < 0x70);
}

void SnapshotEdithConstructed(const cEdithObject *obj, TreeSimResult &res)
{
    uint8_t b[sizeof(cEdithObject)];
    std::memcpy(b, obj, sizeof(b));
    // The padding goes first: the original's constructor (0x578b50, whose base 0x5755e0 stores only the byte at +0x2c, the
    // 16-bit word at +0x38 and the byte at +0x6c) leaves the memory's junk in it, and a word holding junk can happen to be the
    // address of a table of ours, which ToGameWords would rewrite, the bytes beside the padding too. The same bytes are left
    // out of the comparison below either way.
    for (uint32_t off = 0; off < sizeof(b); ++off) {
        if (IsTreeSimPadding(off)) b[off] = 0;
    }
    vtpair::ToGameWords(b, sizeof(b));
    for (uint32_t off = 0; off < sizeof(cEdithObject); ++off) {
        const bool heap = (off >= 0x50 && off < 0x54) || (off >= 0x58 && off < 0x64);
        res.state.push_back((heap || IsTreeSimPadding(off)) ? 0u : b[off]);
    }
    const TreeReplayNode *head = obj->mReplayMap.mList.mHead;
    res.state.push_back(head && head->next == head && head->prev == head);
    bool bucketsOk = true;
    for (const TreeReplayBucket &bucket : obj->mReplayMap.mBuckets) {
        bucketsOk = bucketsOk && bucket.mFirst == head && bucket.mLast == head;
    }
    res.state.push_back(bucketsOk);
    res.state.push_back(static_cast<uint32_t>(obj->mReplayMap.mBuckets.size()));
    res.state.push_back(static_cast<uint32_t>(obj->mReplayMap.mBuckets.capacity()));
    res.state.push_back(static_cast<uint32_t>(obj->mComponents.size()));
    res.state.push_back(static_cast<uint32_t>(obj->mComponents.capacity()));
}

// --- 0x52c4b0 test world ----------------------------------------------------------------------------------------------

constexpr uint32_t kEvSelectorAddRef = 0x1001;
constexpr uint32_t kEvSelectorRelease = 0x1002;
constexpr uint32_t kEvSelectorGetDef = 0x1004;
constexpr uint32_t kEvSelectorAddLoadRef = 0x103c;
constexpr uint32_t kEvSelectorReleaseLoadRef = 0x103d;
constexpr uint32_t kEvSelectorGetFileRef = 0x1046;

constexpr uint32_t kEvDefAddRef = 0x2001;
constexpr uint32_t kEvDefRelease = 0x2002;
constexpr uint32_t kEvDefGetField = 0x2003;
constexpr uint32_t kEvDefGetWordField = 0x2005;

constexpr uint32_t kEvFileRefGetGroup = 0x300b;
constexpr uint32_t kEvPersistGetResource = 0x4005;
constexpr uint32_t kEvStringSetGetCount = 0x5005;
constexpr uint32_t kEvStringSetRelease = 0x5002;
constexpr uint32_t kEvGzcomGetClassObj = 0x6003;
constexpr uint32_t kEvContextGetSim = 0x7003;
constexpr uint32_t kEvContextGetDefTable = 0x7018;
constexpr uint32_t kEvCountedAddRef = 0x8001;
constexpr uint32_t kEvCountedRelease = 0x8002;

struct FakeObj {
    void **vt;
    uint32_t id;
    int32_t refs;
};

struct CtorWorld {
    LifeFx life;
    void *vtSelector[81];
    void *vtDef[20];
    void *vtFileRef[32];
    void *vtPersist[16];
    void *vtStringSet[38];
    void *vtGzcom[14];
    void *vtExtra[8];

    FakeObj selector;
    FakeObj definition;
    FakeObj fileRef;
    FakeObj persist;
    FakeObj semiGlobalStrings;
    FakeObj gzcom;
    FakeObj createdStringSet;
    FakeObj createdInvToken;
    FakeObj secondSimulator;
    FakeObj extras[8]; // extra counted objects for the 4-way populated matrix

    // Case knobs:
    bool hasFileRef = false;
    uint32_t fileRefGroup = 0;
    uint32_t persistResult = 0; // full 32-bit return value (tests al-only check!)
    bool persistWritesOutOnFail = false;
    uint32_t semiGlobalCount = 0;
    int32_t defField3a = 8;
    int32_t defField3b = 0;
    int32_t defWordField2d = 0;
    bool gzcomStringSetOk = true;
    bool gzcomStringSetWriteNullOnFail = false;
    bool gzcomInvTokenOk = true;
    bool gzcomInvTokenWriteNullOnFail = false;
    bool distinctSecondSim = false;
    uint32_t simCallCount = 0;
    uint32_t defTableVal = 0;
    int32_t selectorLoadRefs = 0;

    std::vector<uint32_t> log;

    void Emit(uint32_t tag)
    {
        difftest::NotCounted nc;
        log.push_back(tag);
    }
    void Emit(uint32_t tag, uint32_t a)
    {
        difftest::NotCounted nc;
        log.push_back(tag);
        log.push_back(a);
    }
    void Emit(uint32_t tag, uint32_t a, uint32_t b)
    {
        difftest::NotCounted nc;
        log.push_back(tag);
        log.push_back(a);
        log.push_back(b);
    }
};

CtorWorld gWorld;

// --- Recording fake vtable functions ----------------------------------------------------------------------------------

uint32_t __fastcall SelectorAddRef(FakeObj *self, void *)
{
    gWorld.Emit(kEvSelectorAddRef);
    return static_cast<uint32_t>(++self->refs);
}
uint32_t __fastcall SelectorRelease(FakeObj *self, void *)
{
    gWorld.Emit(kEvSelectorRelease);
    return static_cast<uint32_t>(--self->refs);
}
void *__fastcall SelectorGetDefinition(FakeObj *, void *)
{
    gWorld.Emit(kEvSelectorGetDef);
    return &gWorld.definition;
}
void __fastcall SelectorAddLoadRef(FakeObj *, void *)
{
    gWorld.Emit(kEvSelectorAddLoadRef);
    ++gWorld.selectorLoadRefs;
}
int32_t __fastcall SelectorReleaseLoadRef(FakeObj *, void *)
{
    gWorld.Emit(kEvSelectorReleaseLoadRef);
    return --gWorld.selectorLoadRefs;
}
void *__fastcall SelectorGetFileRef(FakeObj *, void *)
{
    gWorld.Emit(kEvSelectorGetFileRef);
    return gWorld.hasFileRef ? &gWorld.fileRef : nullptr;
}

uint32_t __fastcall DefAddRef(FakeObj *self, void *)
{
    gWorld.Emit(kEvDefAddRef);
    return static_cast<uint32_t>(++self->refs);
}
uint32_t __fastcall DefRelease(FakeObj *self, void *)
{
    gWorld.Emit(kEvDefRelease);
    return static_cast<uint32_t>(--self->refs);
}
int32_t __fastcall DefGetField(FakeObj *, void *, uint32_t index)
{
    gWorld.Emit(kEvDefGetField, index);
    if (index == 0x3a) return gWorld.defField3a;
    if (index == 0x3b) return gWorld.defField3b;
    return -1;
}
int32_t __fastcall DefGetWordField(FakeObj *, void *, uint32_t index)
{
    gWorld.Emit(kEvDefGetWordField, index);
    if (index == 0x2d) return gWorld.defWordField2d;
    return -1;
}

uint32_t __fastcall FileRefGetGroup(FakeObj *, void *)
{
    gWorld.Emit(kEvFileRefGetGroup);
    return gWorld.fileRefGroup;
}

uint32_t __fastcall PersistGetResource(FakeObj *, void *, const uint32_t *key, uint32_t iid, void **out, uint32_t a4,
                                       uint32_t a5)
{
    gWorld.Emit(kEvPersistGetResource, key ? key[0] : 0u, key ? key[1] : 0u);
    gWorld.Emit(key ? key[2] : 0u, key ? key[3] : 0u, iid);
    gWorld.Emit(a4, a5);
    const bool ok = static_cast<uint8_t>(gWorld.persistResult) != 0;
    if (ok || gWorld.persistWritesOutOnFail) {
        ++gWorld.semiGlobalStrings.refs;
        *out = &gWorld.semiGlobalStrings;
    }
    return gWorld.persistResult;
}

uint32_t __fastcall StringSetRelease(FakeObj *self, void *)
{
    gWorld.Emit(kEvStringSetRelease, self->id);
    return static_cast<uint32_t>(--self->refs);
}
uint32_t __fastcall StringSetGetCount(FakeObj *, void *, int32_t language)
{
    gWorld.Emit(kEvStringSetGetCount, static_cast<uint32_t>(language));
    return gWorld.semiGlobalCount;
}

uint32_t __fastcall GzcomGetClassObject(FakeObj *, void *, uint32_t clsid, uint32_t iid, void **ppv)
{
    gWorld.Emit(kEvGzcomGetClassObj, clsid, iid);
    if (clsid == cTSStringSet::kClassId && iid == cITSStringSet::kIid) {
        if (gWorld.gzcomStringSetOk) {
            ++gWorld.createdStringSet.refs;
            *ppv = &gWorld.createdStringSet;
            return 1;
        }
        if (gWorld.gzcomStringSetWriteNullOnFail) *ppv = nullptr;
        return 0;
    }
    if (clsid == cTSInventoryToken::kClassId && iid == cITSInventoryToken::kInterfaceId) {
        if (gWorld.gzcomInvTokenOk) {
            ++gWorld.createdInvToken.refs;
            *ppv = &gWorld.createdInvToken;
            return 1;
        }
        if (gWorld.gzcomInvTokenWriteNullOnFail) *ppv = nullptr;
        return 0;
    }
    return 0;
}

void *__fastcall ContextGetSimulator(void *, void *)
{
    const uint32_t n = gWorld.simCallCount++;
    gWorld.Emit(kEvContextGetSim, n);
    if (n > 0 && gWorld.distinctSecondSim) return &gWorld.secondSimulator;
    return &gWorld.life.gate;
}
uint32_t __fastcall ContextGetObjectDefTable(void *, void *)
{
    gWorld.Emit(kEvContextGetDefTable);
    return gWorld.defTableVal;
}

uint32_t __fastcall ExtraAddRef(FakeObj *self, void *)
{
    gWorld.Emit(kEvCountedAddRef, self->id);
    return static_cast<uint32_t>(++self->refs);
}
uint32_t __fastcall ExtraRelease(FakeObj *self, void *)
{
    gWorld.Emit(kEvCountedRelease, self->id);
    return static_cast<uint32_t>(--self->refs);
}

cIGZCOM *__cdecl StandGZCOM() { return reinterpret_cast<cIGZCOM *>(&gWorld.gzcom); }

class InstalledPersistService {
public:
    explicit InstalledPersistService(void *service) : mSaved(ts2_rva_10faf6c) { ts2_rva_10faf6c = service; }
    ~InstalledPersistService() { ts2_rva_10faf6c = mSaved; }
    InstalledPersistService(const InstalledPersistService &) = delete;
    InstalledPersistService &operator=(const InstalledPersistService &) = delete;

private:
    void *const mSaved;
};

void InitCtorWorld(uint32_t seed)
{
    BuildLife(gWorld.life, seed);
    gWorld.life.vtContext[3] = reinterpret_cast<void *>(&ContextGetSimulator);
    gWorld.life.vtContext[24] = reinterpret_cast<void *>(&ContextGetObjectDefTable);

    std::memset(gWorld.vtSelector, 0, sizeof(gWorld.vtSelector));
    gWorld.vtSelector[1] = reinterpret_cast<void *>(&SelectorAddRef);
    gWorld.vtSelector[2] = reinterpret_cast<void *>(&SelectorRelease);
    gWorld.vtSelector[4] = reinterpret_cast<void *>(&SelectorGetDefinition);
    gWorld.vtSelector[60] = reinterpret_cast<void *>(&SelectorAddLoadRef);
    gWorld.vtSelector[61] = reinterpret_cast<void *>(&SelectorReleaseLoadRef);
    gWorld.vtSelector[70] = reinterpret_cast<void *>(&SelectorGetFileRef);

    std::memset(gWorld.vtDef, 0, sizeof(gWorld.vtDef));
    gWorld.vtDef[1] = reinterpret_cast<void *>(&DefAddRef);
    gWorld.vtDef[2] = reinterpret_cast<void *>(&DefRelease);
    gWorld.vtDef[3] = reinterpret_cast<void *>(&DefGetField);
    gWorld.vtDef[5] = reinterpret_cast<void *>(&DefGetWordField);

    std::memset(gWorld.vtFileRef, 0, sizeof(gWorld.vtFileRef));
    gWorld.vtFileRef[11] = reinterpret_cast<void *>(&FileRefGetGroup);

    std::memset(gWorld.vtPersist, 0, sizeof(gWorld.vtPersist));
    gWorld.vtPersist[5] = reinterpret_cast<void *>(&PersistGetResource);

    std::memset(gWorld.vtStringSet, 0, sizeof(gWorld.vtStringSet));
    gWorld.vtStringSet[2] = reinterpret_cast<void *>(&StringSetRelease);
    gWorld.vtStringSet[5] = reinterpret_cast<void *>(&StringSetGetCount);

    std::memset(gWorld.vtGzcom, 0, sizeof(gWorld.vtGzcom));
    gWorld.vtGzcom[3] = reinterpret_cast<void *>(&GzcomGetClassObject);

    std::memset(gWorld.vtExtra, 0, sizeof(gWorld.vtExtra));
    gWorld.vtExtra[1] = reinterpret_cast<void *>(&ExtraAddRef);
    gWorld.vtExtra[2] = reinterpret_cast<void *>(&ExtraRelease);

    gWorld.selector = {gWorld.vtSelector, 10, 5};
    gWorld.definition = {gWorld.vtDef, 20, 5};
    gWorld.fileRef = {gWorld.vtFileRef, 30, 5};
    gWorld.persist = {gWorld.vtPersist, 40, 5};
    gWorld.semiGlobalStrings = {gWorld.vtStringSet, 50, 5};
    gWorld.gzcom = {gWorld.vtGzcom, 60, 5};
    gWorld.createdStringSet = {gWorld.vtStringSet, 70, 5};
    gWorld.createdInvToken = {gWorld.vtExtra, 80, 5};
    gWorld.secondSimulator = {gWorld.vtExtra, 90, 5};
    for (uint32_t i = 0; i < 8; ++i) gWorld.extras[i] = {gWorld.vtExtra, 100u + i, 5};

    gWorld.simCallCount = 0;
    gWorld.selectorLoadRefs = 0;
    gWorld.log.clear();
    gTrace.clear();
    gBase = &gWorld;
    gBaseSize = sizeof(gWorld);
}

void ConfigureCase(uint32_t seed, ObjectRegistry *&registry, bool &withDebug)
{
    std::mt19937 r(seed * 2654435761u + 17u);
    withDebug = (seed % 3) != 0;
    registry = (seed % 4 == 0) ? nullptr : reinterpret_cast<ObjectRegistry *>(static_cast<uintptr_t>(0x12340000u + seed * 4u));

    gWorld.hasFileRef = (seed % 5) != 0;
    gWorld.fileRefGroup = 0x7f000000u ^ (r() & 0x00ffffffu);

    // Exercise PersistGetResource return values: 0, 0 with junk high bytes (al==0), 1, noisy non-zero al.
    switch (seed % 7) {
    case 0:
        gWorld.persistResult = 0;
        gWorld.persistWritesOutOnFail = false;
        break;
    case 1:
        gWorld.persistResult = 0;
        gWorld.persistWritesOutOnFail = true; // verifies RAII Release even when GetResource returns false
        break;
    case 2:
        gWorld.persistResult = 0xdeadbe00u; // non-zero eax, zero al -> must NOT call GetStringCount
        gWorld.persistWritesOutOnFail = false;
        break;
    case 3:
        gWorld.persistResult = 1;
        gWorld.persistWritesOutOnFail = false;
        break;
    default:
        gWorld.persistResult = (r() & 0xffffff00u) | (1u + (r() % 255u));
        gWorld.persistWritesOutOnFail = false;
        break;
    }

    static constexpr uint32_t kSemiCounts[] = {0u, 1u, 3u, 8u, 19u, 0xabcd0000u, 0x55aa0007u, 0x12340014u};
    gWorld.semiGlobalCount = kSemiCounts[seed % std::size(kSemiCounts)];

    // GetField(0x3a): test negative, 0, <8, 7, 8, 9, larger, and noisy upper 16 bits.
    static constexpr int32_t kField3aValues[] = {
        -10, -1, 0, 1, 7, 8, 9, 16, 37, static_cast<int32_t>(0x12340003u), static_cast<int32_t>(0xabcd000au),
        static_cast<int32_t>(0x0000ffffu),
    };
    gWorld.defField3a = kField3aValues[(seed / 3) % std::size(kField3aValues)];

    // GetField(0x3b): test 0, 1, 2, 5, 17, 255, 256, 257 (clamped), 310 (clamped).
    static constexpr int32_t kField3bValues[] = {0, 1, 2, 5, 17, 255, 256, 257, 310};
    gWorld.defField3b = kField3bValues[(seed / 5) % std::size(kField3bValues)];

    gWorld.defWordField2d = static_cast<int32_t>(r());

    gWorld.gzcomStringSetOk = (seed & 1u) != 0;
    gWorld.gzcomStringSetWriteNullOnFail = (seed & 2u) != 0;
    gWorld.gzcomInvTokenOk = (seed & 4u) != 0;
    gWorld.gzcomInvTokenWriteNullOnFail = (seed & 8u) != 0;
    gWorld.distinctSecondSim = (seed % 2) == 0;
    gWorld.defTableVal = (seed % 3 == 0) ? 0u : 0x55aa55aau;
}

void AppendWord(std::vector<uint32_t> &out, uint32_t v)
{
    difftest::NotCounted nc;
    out.push_back(v);
}

bool HasTSObjectTables(const cTSObject *obj, int side)
{
    const uint32_t words[4] = {vtpair::WordAt(obj, 0x00), vtpair::WordAt(obj, 0x04), vtpair::WordAt(obj, 0x08),
                               vtpair::WordAt(obj, 0x74)};
    const uint32_t rvas[4] = {cTSObject::kVTablePrimary, cTSObject::kVTableTreeSim, cTSObject::kVTableUnknown,
                              cTSObject::kVTableEdith};
    const vtpair::Side expected = side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
    for (int i = 0; i < 4; ++i) {
        if (!vtpair::IsTableOf(words[i], expected, rvas[i])) return false;
    }
    return true;
}

// Normalizes the constructed cTSObject into a layout- and heap-address-independent snapshot while verifying every
// initialized field, vtable pointer, heap buffer content, container shape, and guard byte.
void SnapshotTSObject(const cTSObject *obj, const uint8_t *rawAfter, size_t guardBytes, std::vector<uint32_t> &out)
{
    uint8_t b[sizeof(cTSObject)];
    std::memcpy(b, obj, sizeof(b));
    // Normalize cTSObject's 4 compiler vtables (+0, +4, +8, +0x74) and mStack's vtable (+0x1c).
    vtpair::ToGameWords(b, sizeof(b));

    // Mask only raw heap pointers whose pointed-to contents/shapes are checked explicitly below,
    // plus struct padding bytes (including the empty TSObjectEffectLess comparator byte at +0x2e4).
    auto isMasked = [](uint32_t off) -> bool {
        if (off >= 0x04 && off < 0x84 && IsTreeSimPadding(off - 0x04)) return true;
        if (off >= 0x04 + 0x50 && off < 0x04 + 0x54) return true; // mTreeSim.mReplayMap.mList.mHead
        if (off >= 0x04 + 0x58 && off < 0x04 + 0x64) return true; // mTreeSim.mReplayMap.mBuckets pointers
        if (off == 0x87) return true;                             // mPadAfterInitialized
        if (off >= 0x88 && off < 0x8c) return true;               // mOwnerTable1
        if (off >= 0x8e && off < 0x90) return true;               // mPadAfterTable1
        if (off >= 0x90 && off < 0x94) return true;               // mOwnerTable2
        if (off >= 0x18a && off < 0x18c) return true;             // mPadAfterData
        if (off >= 0x198 && off < 0x1a4) return true;             // mObjectArrays pointers
        if (off >= 0x1a4 && off < 0x1b0) return true;             // mObjectArrayCursors pointers
        if (off >= 0x1c8 && off < 0x1cc) return true;             // mAttachment (new cTSRelationshipTable)
        if (off >= 0x1ce && off < 0x1d0) return true;             // mPadAfterId
        if (off == 0x1e3) return true;                            // mPadBeforeBaseFootprint
        if (off >= 0x236 && off < 0x238) return true;             // mPadBeforeDef
        if (off >= 0x281 && off < 0x284) return true;             // mPadAfterTempsSaved
        if (off >= 0x288 && off < 0x28c) return true;             // mMaterialOverrides sentinel head
        if (off >= 0x29e && off < 0x2a0) return true;             // mPadBeforeLightingValue
        if (off == 0x2a7) return true;                            // mPadAfterPlacementUpdated
        if (off >= 0x2e4 && off < 0x2e8) return true;             // empty TSObjectEffectLess comparator + padding
        if (off >= 0x2e9 && off < 0x2ec) return true;             // padding after mUnidentified2E8
        return false;
    };

    for (uint32_t off = 0; off < sizeof(cTSObject); ++off) {
        AppendWord(out, isMasked(off) ? 0u : b[off]);
    }
    for (size_t i = 0; i < guardBytes; ++i) {
        AppendWord(out, rawAfter[i]);
    }

    // Verify cTSTreeSim mReplayMap shape:
    const TreeReplayNode *replayHead = obj->mReplayMap.mList.mHead;
    AppendWord(out, replayHead && replayHead->next == replayHead && replayHead->prev == replayHead);
    bool replayBucketsOk = true;
    for (const TreeReplayBucket &bucket : obj->mReplayMap.mBuckets) {
        replayBucketsOk = replayBucketsOk && bucket.mFirst == replayHead && bucket.mLast == replayHead;
    }
    AppendWord(out, replayBucketsOk);
    AppendWord(out, static_cast<uint32_t>(obj->mReplayMap.mBuckets.size()));
    AppendWord(out, static_cast<uint32_t>(obj->mReplayMap.mBuckets.capacity()));

    // Verify mOwnerTable1 & mOwnerTable2 allocations and zero-initialization:
    AppendWord(out, obj->mOwnerTable1 != nullptr);
    bool table1Zero = obj->mOwnerTable1 != nullptr;
    for (int32_t i = 0; i < obj->mOwnerTable1Count && table1Zero; ++i) {
        if (obj->mOwnerTable1[i] != 0) table1Zero = false;
    }
    AppendWord(out, table1Zero);

    AppendWord(out, obj->mOwnerTable2 != nullptr);
    bool table2Zero = obj->mOwnerTable2 != nullptr;
    for (int32_t i = 0; i < obj->mOwnerTable2Count && table2Zero; ++i) {
        if (obj->mOwnerTable2[i] != 0) table2Zero = false;
    }
    AppendWord(out, table2Zero);

    // Verify mObjectArrays & mObjectArrayCursors:
    AppendWord(out, static_cast<uint32_t>(obj->mObjectArrays.size()));
    AppendWord(out, static_cast<uint32_t>(obj->mObjectArrays.capacity()));
    bool arraysOk = true;
    for (const TSObjectWordArray &arr : obj->mObjectArrays) {
        if (arr.size() != 0 || arr.capacity() != 16 || arr.data() == nullptr) {
            arraysOk = false;
            break;
        }
    }
    AppendWord(out, arraysOk);

    AppendWord(out, static_cast<uint32_t>(obj->mObjectArrayCursors.size()));
    AppendWord(out, static_cast<uint32_t>(obj->mObjectArrayCursors.capacity()));
    bool cursorsOk = true;
    for (int16_t cur : obj->mObjectArrayCursors) {
        if (cur != -1) {
            cursorsOk = false;
            break;
        }
    }
    AppendWord(out, cursorsOk);

    // Verify mAttachment is a valid empty cTSRelationshipTable with mRefCount == 1:
    const auto *rel = reinterpret_cast<const cTSRelationshipTable *>(obj->mAttachment);
    AppendWord(out, rel != nullptr);
    if (rel) {
        const uint32_t vt0 = vtpair::WordAt(rel, 0);
        const uint32_t vt4 = vtpair::WordAt(rel, 4);
        const bool vt0Ok = vtpair::IsTableOf(vt0, vtpair::Side::Original, cTSRelationshipTable::kOriginalVTable) ||
                           vtpair::IsTableOf(vt0, vtpair::Side::Ours, cTSRelationshipTable::kOriginalVTable);
        const bool vt4Ok = vtpair::IsTableOf(vt4, vtpair::Side::Original, cTSRelationshipTable::kOriginalSerialVTable) ||
                           vtpair::IsTableOf(vt4, vtpair::Side::Ours, cTSRelationshipTable::kOriginalSerialVTable);
        AppendWord(out, vt0Ok);
        AppendWord(out, vt4Ok);
        AppendWord(out, rel->mRefCount);
        AppendWord(out, rel->mResourceType);
        AppendWord(out, rel->mResourceGroup);
        AppendWord(out, rel->mOwnerPerson);
        AppendWord(out, rel->mModified ? 1u : 0u);
        AppendWord(out, static_cast<uint32_t>(rel->mEntries.size()));
        AppendWord(out, static_cast<uint32_t>(rel->mEntries.bucket_count()));
        AppendWord(out, rel->mStorage == nullptr);
    }

    // Verify mMaterialOverrides empty std::map:
    AppendWord(out, obj->mMaterialOverrides.empty());
    AppendWord(out, static_cast<uint32_t>(obj->mMaterialOverrides.size()));

    // Refcounts & load refs:
    AppendWord(out, static_cast<uint32_t>(gWorld.selector.refs));
    AppendWord(out, static_cast<uint32_t>(gWorld.selectorLoadRefs));
    AppendWord(out, static_cast<uint32_t>(gWorld.definition.refs));
    AppendWord(out, static_cast<uint32_t>(gWorld.semiGlobalStrings.refs));
    AppendWord(out, static_cast<uint32_t>(gWorld.createdStringSet.refs));
    AppendWord(out, static_cast<uint32_t>(gWorld.createdInvToken.refs));
    AppendWord(out, static_cast<uint32_t>(gWorld.life.context.refs));
    AppendWord(out, static_cast<uint32_t>(gWorld.life.gate.refs));
    AppendWord(out, static_cast<uint32_t>(gWorld.life.serviceC.refs));
    AppendWord(out, static_cast<uint32_t>(gWorld.life.debug.refs));
}

void RecordFinalCounts(std::vector<uint32_t> &out)
{
    AppendWord(out, static_cast<uint32_t>(gWorld.selector.refs));
    AppendWord(out, static_cast<uint32_t>(gWorld.selectorLoadRefs));
    AppendWord(out, static_cast<uint32_t>(gWorld.definition.refs));
    AppendWord(out, static_cast<uint32_t>(gWorld.semiGlobalStrings.refs));
    AppendWord(out, static_cast<uint32_t>(gWorld.createdStringSet.refs));
    AppendWord(out, static_cast<uint32_t>(gWorld.createdInvToken.refs));
    AppendWord(out, static_cast<uint32_t>(gWorld.life.context.refs));
    AppendWord(out, static_cast<uint32_t>(gWorld.life.gate.refs));
    AppendWord(out, static_cast<uint32_t>(gWorld.life.serviceC.refs));
    AppendWord(out, static_cast<uint32_t>(gWorld.life.debug.refs));
    for (const FakeObj &ex : gWorld.extras) AppendWord(out, static_cast<uint32_t>(ex.refs));
}

void PopulateObject(cTSObject *obj, uint32_t seed)
{
    std::mt19937 r(seed * 1103515245u + 12345u);

    // Grow object arrays beyond initial capacity 16 to exercise GZServiceAllocator realloc + free.
    for (size_t i = 0; i < obj->mObjectArrays.size() && i < 4; ++i) {
        const size_t n = 1 + (r() % 24);
        for (size_t j = 0; j < n; ++j) obj->mObjectArrays[i].push_back(static_cast<int16_t>(j * 3 + i));
        obj->mObjectArrayCursors[i] = static_cast<int16_t>(n / 2);
    }

    // Material overrides map with heap-allocated (>15 char) cRZString keys and counted entries.
    const uint32_t matCount = 1 + (r() % 3);
    for (uint32_t i = 0; i < matCount; ++i) {
        std::string key = "long_subset_material_key_" + std::to_string(seed) + "_" + std::to_string(i);
        auto *entry = reinterpret_cast<cITSModelMaterialEntry *>(&gWorld.extras[i % 4]);
        obj->mMaterialOverrides[cRZString(key)] = entry;
    }

    // Named entries & pairs with long strings.
    obj->mNamedEntries.resize(1 + (r() % 3));
    for (size_t i = 0; i < obj->mNamedEntries.size(); ++i) {
        obj->mNamedEntries[i].mObjectId = static_cast<int16_t>(i + 1);
        obj->mNamedEntries[i].mName = ("named_entry_long_text_" + std::to_string(i)).c_str();
    }
    obj->mNamedPairs.resize(1 + (r() % 2));
    for (size_t i = 0; i < obj->mNamedPairs.size(); ++i) {
        obj->mNamedPairs[i].mFirst = ("pair_first_long_endpoint_" + std::to_string(i)).c_str();
        obj->mNamedPairs[i].mSecond = ("pair_second_long_endpoint_" + std::to_string(i)).c_str();
    }

    // Alarms & effects.
    obj->mAlarms.resize(1 + (r() % 3));
    for (uint32_t i = 0; i < 2; ++i) obj->mEffects.push({0, nullptr, static_cast<int32_t>(i), 0, 0, nullptr});

    // Slot vectors (ServiceRefVector -> allocator service) with counted fakes.
    for (uint32_t i = 0; i < 2; ++i) {
        obj->mSlots.PushBack(&gWorld.extras[4 + (i & 1)]);
        obj->mRoutingSlots.PushBack(&gWorld.extras[6 + (i & 1)]);
        obj->mModelSlots.PushBack(&gWorld.extras[i & 1]);
    }

    // Footprint caches (allocated through allocator service).
    for (FootprintCache *cache : {&obj->mBaseFootprint, &obj->mFootprint}) {
        const uint32_t rects = 1 + (r() % 3);
        cache->mBegin = static_cast<float *>(AllocateThroughAllocatorService(rects * 16u));
        cache->mEnd = cache->mBegin + rects * 4u;
        cache->mCapacity = cache->mBegin + rects * 4u;
    }

    // Optional counted members.
    auto takeRef = [](FakeObj &f) -> FakeObj * {
        ++f.refs;
        return &f;
    };
    obj->mUnidentified23C = reinterpret_cast<cIGZUnknown *>(takeRef(gWorld.extras[2]));
    obj->mInteractionTable = reinterpret_cast<ifaces::cITSTreeTable *>(takeRef(gWorld.extras[3]));
    obj->mDataTables = reinterpret_cast<cITSDataTables *>(takeRef(gWorld.extras[5]));

    // TreeSim components.
    obj->mComponents.push_back(
        {7u, cRZAutoRefCount<cIEdithObjectAggregate>(reinterpret_cast<cIEdithObjectAggregate *>(&gWorld.extras[7]))});
}

void ReportVecDiff(difftest::Context &ctx, const char *name, uint32_t seed, const char *what,
                   const std::vector<uint32_t> &want, const std::vector<uint32_t> &got)
{
    size_t k = 0;
    while (k < want.size() && k < got.size() && want[k] == got[k]) ++k;
    ctx.Fail("%s seed %u (%s): %zu/%zu words, first diff at %zu: 0x%x/0x%x", name, seed, what, want.size(), got.size(),
             k, k < want.size() ? want[k] : 0xdeadu, k < got.size() ? got[k] : 0xdeadu);
}

} // namespace

// ---- 0x578b50: cTSObject embedded cEdithObject / mTreeSim subobject constructor --------------------------------------

DIFF_TEST(TSObject_ConstructTreeSim, 0x578b50)
{
    using CtorFn = cEdithObject *(__thiscall *)(void *);
    using DeleteFn = void *(__thiscall *)(void *, uint32_t);
    const auto original = ctx.Original<CtorFn>(0x578b50);

    // Warm one-time CRT/image allocations before starting AllocationCounter.
    {
        LifeFx warmFx;
        BuildLife(warmFx, 0);
        const InstalledServices warmServices(warmFx, true);
        alignas(16) uint8_t warmRaw[sizeof(cEdithObject)];
        auto *const warmObj = reinterpret_cast<cEdithObject *>(warmRaw);
        original(warmObj);
        reinterpret_cast<DeleteFn>(TableAt(vtpair::WordAt(warmObj, 4))[3])(static_cast<cRZUnknown *>(warmObj), 0);
        cTSObject::ConstructTreeSim(warmObj, nullptr);
        reinterpret_cast<DeleteFn>(TableAt(vtpair::WordAt(warmObj, 4))[3])(static_cast<cRZUnknown *>(warmObj), 0);
        gBase = nullptr;
        gBaseSize = 0;
    }

    for (uint32_t seed = 0; seed < 1000; ++seed) {
        TreeSimResult res[2];
        for (int side = 0; side < 2; ++side) {
            LifeFx fx;
            const bool withDebug = (seed % 3) != 0;
            BuildLife(fx, seed);
            const InstalledServices services(fx, withDebug);

            alignas(16) uint8_t raw[sizeof(cEdithObject) + 16];
            std::mt19937 r(seed * 747796405u + 2891336453u);
            for (uint8_t &byte : raw) byte = static_cast<uint8_t>(r() | 1u); // non-zero pre-fill

            auto *const obj = reinterpret_cast<cEdithObject *>(raw);
            gTrace.clear();
            gHitCount = 0;
            gThrowAt = 0;

            difftest::AllocationCounter heap;
            cEdithObject *const ret = side == 0 ? original(obj) : cTSObject::ConstructTreeSim(obj, nullptr);
            res[side].ret = (ret == obj) ? 1u : 0u;
            {
                difftest::NotCounted nc;
                res[side].trace = gTrace;
                SnapshotEdithConstructed(obj, res[side]);
                for (size_t i = sizeof(cEdithObject); i < sizeof(raw); ++i) res[side].state.push_back(raw[i]);
                for (Cell *c : {static_cast<Cell *>(&fx.context), &fx.gate, &fx.serviceC, &fx.debug})
                    res[side].state.push_back(static_cast<uint32_t>(c->refs));
            }
            if (!HasEdithTables(obj, side)) {
                ctx.Fail("ConstructTreeSim seed %u: side %d vtables do not match cEdithObject", seed, side);
            }

            // Tear down through the object's own +4 deleting destructor (flags = 0).
            gTrace.clear();
            void *const delRet =
                reinterpret_cast<DeleteFn>(TableAt(vtpair::WordAt(obj, 4))[3])(static_cast<cRZUnknown *>(obj), 0);
            heap.Stop();

            {
                difftest::NotCounted nc;
                res[side].state.push_back(delRet == obj);
                res[side].state.insert(res[side].state.end(), gTrace.begin(), gTrace.end());
                for (Cell *c : {static_cast<Cell *>(&fx.context), &fx.gate, &fx.serviceC, &fx.debug})
                    res[side].state.push_back(static_cast<uint32_t>(c->refs));
            }
            if (heap.Blocks() != 0) {
                ctx.Fail("ConstructTreeSim seed %u side %d: leaked %lld CRT block(s)", seed, side, heap.Blocks());
            }
            gBase = nullptr;
            gBaseSize = 0;
        }
        ++ctx.cases;
        if (res[0].ret != res[1].ret) {
            ctx.Fail("ConstructTreeSim seed %u: ret %u/%u", seed, res[0].ret, res[1].ret);
        }
        if (res[0].trace != res[1].trace) {
            ReportVecDiff(ctx, "ConstructTreeSim", seed, "trace", res[0].trace, res[1].trace);
        }
        if (res[0].state != res[1].state) {
            ReportVecDiff(ctx, "ConstructTreeSim", seed, "state", res[0].state, res[1].state);
        }
    }
}

// ---- 0x52c4b0: cTSObject constructor ---------------------------------------------------------------------------------

DIFF_TEST(TSObject_Construct, 0x52c4b0)
{
    using CtorFn = cTSObject *(__thiscall *)(void *, cITSObjectSelector *, ObjectRegistry *);
    using DtorFn = void(__thiscall *)(void *);
    const auto originalCtor = ctx.Original<CtorFn>(0x52c4b0);
    const auto originalDtor = ctx.Original<DtorFn>(0x52cef0);

    svcfx::AllocatorScope allocatorScope;
    shape::StandIn gzcomStandIn{0x1ae18d, &::GZCOM, &StandGZCOM};
    gWorld.log.reserve(4096);
    gTrace.reserve(4096);

    // Warm one-time CRT/image allocations before starting AllocationCounter.
    {
        InitCtorWorld(0);
        ObjectRegistry *warmReg = nullptr;
        bool warmDebug = true;
        ConfigureCase(0, warmReg, warmDebug);
        const InstalledServices warmSvc(gWorld.life, warmDebug);
        const InstalledPersistService warmPersist(&gWorld.persist);
        alignas(16) uint8_t warmRaw[sizeof(cTSObject)];
        auto *const warmObj = reinterpret_cast<cTSObject *>(warmRaw);
        auto *const warmSel = reinterpret_cast<cITSObjectSelector *>(&gWorld.selector);
        originalCtor(warmObj, warmSel, warmReg);
        originalDtor(warmObj);
        cTSObject::Construct(warmObj, nullptr, warmSel, warmReg);
        warmObj->cTSObject::~cTSObject();
        gBase = nullptr;
        gBaseSize = 0;
    }

    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::vector<uint32_t> logs[2];
        std::vector<uint32_t> states[2];
        uint32_t rets[2] = {};

        for (int side = 0; side < 2; ++side) {
            InitCtorWorld(seed);
            ObjectRegistry *registry = nullptr;
            bool withDebug = false;
            ConfigureCase(seed, registry, withDebug);

            const InstalledServices services(gWorld.life, withDebug);
            const InstalledPersistService persist(&gWorld.persist);

            alignas(16) uint8_t raw[sizeof(cTSObject) + 16];
            std::mt19937 r(seed * 2246822519u + 3266489917u);
            for (uint8_t &byte : raw) byte = static_cast<uint8_t>(r() | 1u); // non-zero pre-fill

            // Prime the CRT heap with dirty non-zero freed blocks matching owner-table sizes so new uint16_t[]
            // returns non-zero memory, ensuring owner-table zeroing loops are genuinely verified.
            {
                difftest::NotCounted nc;
                int16_t t1 = static_cast<int16_t>(gWorld.defField3a);
                if (t1 < 8) t1 = 8;
                const size_t t2 = static_cast<size_t>(static_cast<int16_t>(gWorld.semiGlobalCount));
                auto *const dirty1 = new uint16_t[static_cast<size_t>(t1)];
                std::memset(dirty1, 0xa5, static_cast<size_t>(t1) * sizeof(uint16_t));
                delete[] dirty1;
                if (t2 > 0) {
                    auto *const dirty2 = new uint16_t[t2];
                    std::memset(dirty2, 0x5a, t2 * sizeof(uint16_t));
                    delete[] dirty2;
                }
            }

            auto *const obj = reinterpret_cast<cTSObject *>(raw);
            auto *const selector = reinterpret_cast<cITSObjectSelector *>(&gWorld.selector);

            WatchedHeapCounter watched;
            difftest::AllocationCounter heap;

            cTSObject *const ret =
                side == 0 ? originalCtor(obj, selector, registry) : cTSObject::Construct(obj, nullptr, selector, registry);
            rets[side] = (ret == obj) ? 1u : 0u;

            {
                difftest::NotCounted nc;
                logs[side] = gWorld.log;
                logs[side].push_back(0xeeee0000u);
                logs[side].insert(logs[side].end(), gTrace.begin(), gTrace.end());
                SnapshotTSObject(obj, raw + sizeof(cTSObject), 16, states[side]);
            }
            if (!HasTSObjectTables(obj, side)) {
                ctx.Fail("TSObject_Construct seed %u: side %d vtables do not match cTSObject", seed, side);
            }

            // Destroy with matching destructor so every allocation made by ctor is freed.
            if (side == 0) originalDtor(obj);
            else obj->cTSObject::~cTSObject();

            heap.Stop();
            if (heap.Blocks() != 0 || watched.Blocks() != 0 || watched.Overflowed()) {
                ctx.Fail("TSObject_Construct seed %u side %d: leaked CRT=%lld watched=%lld overflow=%d", seed, side,
                         heap.Blocks(), watched.Blocks(), watched.Overflowed() ? 1 : 0);
            }
            {
                difftest::NotCounted nc;
                RecordFinalCounts(states[side]);
            }
            gBase = nullptr;
            gBaseSize = 0;
        }
        ++ctx.cases;
        if (rets[0] != rets[1]) ctx.Fail("TSObject_Construct seed %u: ret %u/%u", seed, rets[0], rets[1]);
        if (logs[0] != logs[1]) ReportVecDiff(ctx, "TSObject_Construct", seed, "log", logs[0], logs[1]);
        if (states[0] != states[1]) ReportVecDiff(ctx, "TSObject_Construct", seed, "state", states[0], states[1]);
    }
}

// ---- Full 4-way populated lifetime matrix: (orig/our ctor) x (orig/our dtor) -----------------------------------------

DIFF_TEST(TSObject_ConstructDestructMatrix, 0x52c4b0)
{
    using CtorFn = cTSObject *(__thiscall *)(void *, cITSObjectSelector *, ObjectRegistry *);
    using DtorFn = void(__thiscall *)(void *);
    const auto originalCtor = ctx.Original<CtorFn>(0x52c4b0);
    const auto originalDtor = ctx.Original<DtorFn>(0x52cef0);

    svcfx::AllocatorScope allocatorScope;
    shape::StandIn gzcomStandIn{0x1ae18d, &::GZCOM, &StandGZCOM};
    gWorld.log.reserve(8192);
    gTrace.reserve(8192);

    // Warm one-time CRT/image allocations before starting AllocationCounter.
    {
        InitCtorWorld(0);
        ObjectRegistry *warmReg = nullptr;
        bool warmDebug = true;
        ConfigureCase(0, warmReg, warmDebug);
        gWorld.defField3b = 2;
        const InstalledServices warmSvc(gWorld.life, warmDebug);
        const InstalledPersistService warmPersist(&gWorld.persist);
        alignas(16) uint8_t warmRaw[sizeof(cTSObject)];
        auto *const warmObj = reinterpret_cast<cTSObject *>(warmRaw);
        auto *const warmSel = reinterpret_cast<cITSObjectSelector *>(&gWorld.selector);
        originalCtor(warmObj, warmSel, warmReg);
        PopulateObject(warmObj, 0);
        originalDtor(warmObj);
        gBase = nullptr;
        gBaseSize = 0;
    }

    static constexpr const char *kComboNames[4] = {"orig+orig", "orig+ours", "ours+orig", "ours+ours"};

    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::vector<uint32_t> comboTraces[4];
        std::vector<uint32_t> comboCounts[4];

        for (int combo = 0; combo < 4; ++combo) {
            const bool ourCtor = (combo & 2) != 0;
            const bool ourDtor = (combo & 1) != 0;

            InitCtorWorld(seed);
            ObjectRegistry *registry = nullptr;
            bool withDebug = false;
            ConfigureCase(seed, registry, withDebug);
            // Keep array count moderate (1..8) in the populated matrix so growth tests stay fast & thorough.
            gWorld.defField3b = 1 + static_cast<int32_t>(seed % 8);

            const InstalledServices services(gWorld.life, withDebug);
            const InstalledPersistService persist(&gWorld.persist);

            alignas(16) uint8_t raw[sizeof(cTSObject)];
            std::memset(raw, 0xcd, sizeof(raw));
            auto *const obj = reinterpret_cast<cTSObject *>(raw);
            auto *const selector = reinterpret_cast<cITSObjectSelector *>(&gWorld.selector);

            WatchedHeapCounter watched;
            difftest::AllocationCounter heap;

            if (ourCtor) cTSObject::Construct(obj, nullptr, selector, registry);
            else originalCtor(obj, selector, registry);

            PopulateObject(obj, seed);
            gWorld.log.clear();
            gTrace.clear();

            if (ourDtor) obj->cTSObject::~cTSObject();
            else originalDtor(obj);

            heap.Stop();
            if (heap.Blocks() != 0 || watched.Blocks() != 0 || watched.Overflowed()) {
                ctx.Fail("Matrix seed %u (%s): leaked CRT=%lld watched=%lld overflow=%d", seed, kComboNames[combo],
                         heap.Blocks(), watched.Blocks(), watched.Overflowed() ? 1 : 0);
            }
            {
                difftest::NotCounted nc;
                comboTraces[combo] = gWorld.log;
                comboTraces[combo].push_back(0xdddd0000u);
                comboTraces[combo].insert(comboTraces[combo].end(), gTrace.begin(), gTrace.end());
                RecordFinalCounts(comboCounts[combo]);
            }
            gBase = nullptr;
            gBaseSize = 0;
        }
        ++ctx.cases;
        for (int combo = 1; combo < 4; ++combo) {
            if (comboTraces[combo] != comboTraces[0]) {
                ReportVecDiff(ctx, "Matrix", seed, kComboNames[combo], comboTraces[0], comboTraces[combo]);
            }
            if (comboCounts[combo] != comboCounts[0]) {
                ReportVecDiff(ctx, "MatrixCounts", seed, kComboNames[combo], comboCounts[0], comboCounts[combo]);
            }
        }
    }
}
