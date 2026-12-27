// Differential tests for cTSPersistDBSegmentT<cTSPersistDBSegmentWithRollbackT<cGZDBSegmentPackedFile>>
// (src/ts/cTSPersistDBSegmentT.{h,cpp}) and cGZDBSegmentPackedFile::~cGZDBSegmentPackedFile (0x9a7500).
//
// Coverage summary (shared across all status rows naming this file):
// - Every virtual slot on all 5 faces (+0, +4, +440, +448, +452) is invoked through our real compiler-emitted vtables
//   on real cTSPersistDBSegmentPackedFile objects and compared against the original image's implementations (return
//   values, field mutations, call logs, refcounts, and heap allocations/frees).
// - All 22 hooked adapters in cTSPersistDBSegmentPackedFileAdapters are differentially exercised through routed copies
//   of the 5 vtables (and direct adapter entrypoints for Create, DeletingDestructor, TranslateKey) in
//   cTSPersistDBSegmentT_HookedAdapters.
// - Base non-deleting destructor adapter cGZDBSegmentPackedFileAdapters::Destructor (0x9a7500) is differentially tested
//   in cTSPersistDBSegmentT_FactoryAndDestructor.
// - Factory (0x1d2b60) tested across all 6 accepted IIDs + rejected IID, verifying face offsets, refcounts, vtables,
//   namespace self-binding, and default field state.
// - Deleting destructor (0x1d22b0, +4 thunk 0x1d2233) and base non-deleting destructor (0x9a7500) tested with populated
//   rule deques, key-status map, long path string, cache/namespace refs, and DeleteRecorder heap accounting.
// - Rollback lifecycle (Compact 0x1d29f0, Close 0x1d26f0, Flush 0x1d3b10, BeginRollback 0x1d44d0, IsRollbackEnabled
//   0x1458b0, IsUnchanged 0x1d26a0, EndRollback 0x1d29c0, Rollback 0x1d2f30, SetDeleteIfEmptyOnRollback 0x1d4530)
//   tested across all flag/dirty/empty/error combinations via shape::StandIn and fake PersistSystem/ResourceManager.
// - Open (0x1d3ee0), Shutdown (0x1d4570, +4 thunk 0x1d4591), CloseRecord (0x1d2700), rule registration (0x1d24b0,
//   0x1d2440), key translation (0x1d45e0, 0x1d4680, 0x1d46c0, 0x1d46b3, 0x1d46f3), and key status map (0x1d2600,
//   0x1d4170) tested across all branches and edge cases.
#include "code_patch.h"
#include "difftest.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistResourceKeyFilter.h"
#include "ifaces/PersistResourceManager.h"
#include "ifaces/cIGZPersistDBSegment.h"
#include "ifaces/cITSPersistSystem.h"
#include "rz/PathFileOps.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cTSPersistDBSegmentT.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

std::string gLog;

uint32_t Mix(uint32_t x)
{
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    return x ^ (x >> 16);
}

void *PackedFileVTableSlot(unsigned slot)
{
    return static_cast<void *const *>(const_cast<void *>(cGZDBSegmentPackedFile::OwnVTable()))[slot];
}

void *PackedFileSegmentSlot(unsigned slot)
{
    return static_cast<void *const *>(const_cast<void *>(cGZDBSegmentPackedFile::OwnSegmentVTable()))[slot];
}

void *PersistSegmentSlot(unsigned slot)
{
    return static_cast<void *const *>(const_cast<void *>(cGZPersistDBSegment::OwnVTable()))[slot];
}

class FakeRule : public cITSPersistKeyTranslation {
public:
    uint32_t mId = 0;
    bool mApplies = false;
    uint32_t mRefCount = 0;

    bool QueryInterface(uint32_t, void **) override { gLog += "qi;"; return false; }
    uint32_t AddRef() override
    {
        ++mRefCount;
        char buf[32];
        std::snprintf(buf, sizeof(buf), "addref(%u);", mId);
        gLog += buf;
        return mRefCount;
    }
    uint32_t Release() override
    {
        if (mRefCount) --mRefCount;
        char buf[32];
        std::snprintf(buf, sizeof(buf), "release(%u);", mId);
        gLog += buf;
        return mRefCount;
    }
    bool TranslateKey(const cGZPersistResourceKey *from, cGZPersistResourceKey *to) override
    {
        char buf[96];
        std::snprintf(buf, sizeof(buf), "rule %u (%08x %08x %08x %08x);", mId, from->type, from->group, from->instance,
                      from->resource);
        gLog += buf;
        to->group = from->group ^ (0x1000u * (mId + 1)); // written even when the rule does not apply
        if (mApplies) to->instance = from->instance + mId;
        return mApplies;
    }
};

class FakeUnknown : public cIGZUnknown {
public:
    uint32_t mId = 0;
    uint32_t mRefCount = 0;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        ++mRefCount;
        char buf[32];
        std::snprintf(buf, sizeof(buf), "unk_add(%u);", mId);
        gLog += buf;
        return mRefCount;
    }
    uint32_t Release() override
    {
        if (mRefCount) --mRefCount;
        char buf[32];
        std::snprintf(buf, sizeof(buf), "unk_rel(%u);", mId);
        gLog += buf;
        return mRefCount;
    }
};

cTSPersistDBSegmentPackedFile *NewDetachedSegment()
{
    auto *seg = new cTSPersistDBSegmentPackedFile();
    seg->AddRef(); // keep alive while dropping the constructor's self-referencing mNamespace
    seg->cGZPersistDBSegment::SetNamespace(nullptr);
    return seg;
}

void Fill(RefCountedDeque &rules, FakeRule *fakes, uint32_t count, uint32_t shift)
{
    void *nullItem = nullptr;
    for (uint32_t i = 0; i < shift; ++i) rules.PushBack(&nullItem);
    for (uint32_t i = 0; i < count; ++i) {
        void *p = &fakes[i];
        rules.PushBack(&p);
    }
    for (uint32_t i = 0; i < shift; ++i) rules.PopFront();
}

struct KeyOutcome {
    bool answer;
    cGZPersistResourceKey key;
    std::string log;
};

bool SameKeyOutcome(const KeyOutcome &a, const KeyOutcome &b)
{
    return a.answer == b.answer && std::memcmp(&a.key, &b.key, sizeof(a.key)) == 0 && a.log == b.log;
}

// ---- Stand-in state shared by Open / CloseRecord / Rollback tests ------------------------------------------

struct StandState {
    uint8_t openResult = 1;
    bool testForRecordResult = false;
    bool closeRecordResult = true;
    uint8_t compactResult = 1;
    uint8_t closeResult = 1;
    uint8_t flushResult = 1;
    uint8_t reopenResult = 1;
    uint32_t keyListCount = 0;
    const char *pathText = "C:\\fake\\seg.package";
    cGZPersistResourceKey *poisonRecordKey = nullptr;
    const void *expectedSegmentBase = nullptr;
};

StandState gStand;

uint8_t __fastcall StandOpen(cGZPersistDBSegment *self, void *, bool read, bool write)
{
    char buf[64];
    std::snprintf(buf, sizeof(buf), "Open(%d,%d,off=%d);", int(read), int(write),
                  int(reinterpret_cast<const char *>(self) - static_cast<const char *>(gStand.expectedSegmentBase)));
    gLog += buf;
    return gStand.openResult;
}

bool __fastcall StandDoTestForRecord(cGZPersistDBSegment *self, void *, const cGZPersistResourceKey &key)
{
    char buf[96];
    std::snprintf(buf, sizeof(buf), "TestForRecord(%08x,%08x,%08x,%08x,off=%d);", key.type, key.group, key.instance,
                  key.resource,
                  int(reinterpret_cast<const char *>(self) - static_cast<const char *>(gStand.expectedSegmentBase)));
    gLog += buf;
    return gStand.testForRecordResult;
}

bool __fastcall StandBaseCloseRecord(cGZPersistDBSegment *self, void *, cIGZPersistDBRecord *record)
{
    char buf[64];
    std::snprintf(buf, sizeof(buf), "BaseCloseRecord(off=%d,rec=%d);",
                  int(reinterpret_cast<const char *>(self) - static_cast<const char *>(gStand.expectedSegmentBase)),
                  record != nullptr ? 1 : 0);
    gLog += buf;
    // Mutate the record's key during Base::CloseRecord to prove CloseRecord copied the key beforehand.
    if (gStand.poisonRecordKey != nullptr) {
        gStand.poisonRecordKey->type = 0xdeadbeefu;
        gStand.poisonRecordKey->group = 0xbaadf00du;
    }
    return gStand.closeRecordResult;
}

uint8_t __fastcall StandCompact(cGZDBSegmentPackedFile *self, void *)
{
    auto *seg = static_cast<cTSPersistDBSegmentPackedFile *>(self);
    char buf[64];
    std::snprintf(buf, sizeof(buf), "Compact(off=%d,def=%d);",
                  int(reinterpret_cast<const char *>(self) - static_cast<const char *>(gStand.expectedSegmentBase)),
                  int(seg->mCompactDeferred));
    gLog += buf;
    return gStand.compactResult;
}

uint8_t __fastcall StandClose(cGZPersistDBSegment *self, void *)
{
    auto *seg = static_cast<cTSPersistDBSegmentPackedFile *>(self);
    char buf[64];
    std::snprintf(buf, sizeof(buf), "Close(off=%d,rb=%d);",
                  int(reinterpret_cast<const char *>(self) - static_cast<const char *>(gStand.expectedSegmentBase)),
                  int(seg->mRollbackEnabled));
    gLog += buf;
    return gStand.closeResult;
}

uint8_t __fastcall StandFlush(cGZPersistDBSegment *self, void *)
{
    auto *seg = static_cast<cTSPersistDBSegmentPackedFile *>(self);
    char buf[64];
    std::snprintf(buf, sizeof(buf), "Flush(off=%d,rb=%d);",
                  int(reinterpret_cast<const char *>(self) - static_cast<const char *>(gStand.expectedSegmentBase)),
                  int(seg->mRollbackEnabled));
    gLog += buf;
    return gStand.flushResult;
}

uint8_t __fastcall StandReopen(cGZDBSegmentPackedFile *self, void *)
{
    auto *seg = static_cast<cTSPersistDBSegmentPackedFile *>(self);
    char buf[64];
    std::snprintf(buf, sizeof(buf), "Reopen(off=%d,rb=%d);",
                  int(reinterpret_cast<const char *>(self) - static_cast<const char *>(gStand.expectedSegmentBase)),
                  int(seg->mRollbackEnabled));
    gLog += buf;
    return gStand.reopenResult;
}

void __fastcall StandGetPath(cGZDBSegmentPackedFile *self, void *, cIGZString &out)
{
    char buf[48];
    std::snprintf(buf, sizeof(buf), "GetPath(off=%d);",
                  int(reinterpret_cast<const char *>(self) - static_cast<const char *>(gStand.expectedSegmentBase)));
    gLog += buf;
    out.FromChar(gStand.pathText, static_cast<uint32_t>(std::strlen(gStand.pathText)));
}

bool __fastcall StandShutdown(cGZDBSegmentPackedFile *self, void *)
{
    char buf[48];
    std::snprintf(buf, sizeof(buf), "BaseShutdown(off=%d);",
                  int(reinterpret_cast<const char *>(self) - static_cast<const char *>(gStand.expectedSegmentBase)));
    gLog += buf;
    return true;
}

uint32_t __fastcall StandGetResourceKeyList(cGZPersistDBSegment *self, void *, cIGZPersistResourceKeyList *list,
                                            cIGZPersistResourceKeyFilter *filter)
{
    uint32_t probeKey[4] = {0x11111111u, 0x22222222u, 0x33333333u, 0x44444444u};
    const bool filterIncludes = filter != nullptr ? filter->IsKeyIncluded(probeKey) : false;
    char buf[96];
    std::snprintf(buf, sizeof(buf), "GetResourceKeyList(off=%d,list=%d,filter=%d,inc=%d);",
                  int(reinterpret_cast<const char *>(self) - static_cast<const char *>(gStand.expectedSegmentBase)),
                  list != nullptr ? 1 : 0, filter != nullptr ? 1 : 0, int(filterIncludes));
    gLog += buf;
    return gStand.keyListCount;
}

bool __cdecl StandPathDelete(const cIGZString *path)
{
    gLog += "PathDelete(";
    gLog += path != nullptr ? path->ToChar() : "<null>";
    gLog += ");";
    return true;
}

// ---- Fakes for CloseRecord & Rollback ----------------------------------------------------------------------

class FakeRecord : public cIGZPersistDBRecord {
public:
    cGZPersistResourceKey mKey = {0x11223344u, 0x55667788u, 0x99aabbccu, 0xddeeff00u};
    uint32_t mAccessFlags = 0;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    const cGZPersistResourceKey &GetKey() const override { gLog += "GetKey;"; return mKey; }
    void SetKey(const cGZPersistResourceKey &key) override { mKey = key; }
    uint32_t GetAccessFlags() const override { gLog += "GetAccessFlags;"; return mAccessFlags; }
    bool Close() override { return true; }
    bool Abort() override { return true; }
    uint32_t ReadBytes(void *, uint32_t) override { return 0; }
    uint32_t WriteBytes(const void *, uint32_t) override { return 0; }
    uint32_t GetSize() override { return 0; }
    bool SetSize(uint32_t) override { return false; }
    uint32_t GetPosition() override { return 0; }
    bool SeekAbsolute(uint32_t) override { return false; }
    bool SeekRelative(int32_t) override { return false; }
    bool QueryChild(uint32_t, void **) override { return false; }
    void SetChild(cIGZUnknown *) override {}
    bool TestHighFlags(uint8_t) override { return false; }
    void SetHighFlags(uint8_t, bool) override {}
};

// Minimal fake PersistResourceManager table: slot 30 (+0x78) is RemoveSegment(void *segment).
struct FakeResourceManager {
    void *const *vtbl;
    static bool __fastcall RemoveSegment(FakeResourceManager *, void *, void *segment)
    {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "RemoveSegment(off=%d);",
                      int(static_cast<const char *>(segment) - static_cast<const char *>(gStand.expectedSegmentBase)));
        gLog += buf;
        return true;
    }
    static void *const *VTable()
    {
        static void *slots[32] = {};
        slots[30] = reinterpret_cast<void *>(&RemoveSegment);
        return slots;
    }
    FakeResourceManager() : vtbl(VTable()) {}
};

// Minimal fake cITSPersistSystem table:
// slot 2 (+0x08): Release
// slot 3 (+0x0c): GetResourceManager()
// slot 57 (+0xe4): RegisterSegmentForKey(segment, key, expected)
struct FakePersistSystem {
    void *const *vtbl;
    FakeResourceManager *mResMgr = nullptr;

    static uint32_t __fastcall Release(FakePersistSystem *, void *)
    {
        gLog += "PersistSys.Release;";
        return 1;
    }
    static void *__fastcall GetResourceManager(FakePersistSystem *self, void *)
    {
        gLog += "GetResourceManager;";
        return self->mResMgr;
    }
    static uint32_t __fastcall RegisterSegmentForKey(FakePersistSystem *, void *, void *segment,
                                                     const cGZPersistResourceKey *key, uint32_t expected)
    {
        char buf[128];
        std::snprintf(buf, sizeof(buf), "RegisterSegmentForKey(off=%d,%08x,%08x,%08x,%08x,%u);",
                      int(static_cast<const char *>(segment) - static_cast<const char *>(gStand.expectedSegmentBase)),
                      key->type, key->group, key->instance, key->resource, expected);
        gLog += buf;
        return 1;
    }
    static void *const *VTable()
    {
        static void *slots[60] = {};
        slots[2] = reinterpret_cast<void *>(&Release);
        slots[3] = reinterpret_cast<void *>(&GetResourceManager);
        slots[57] = reinterpret_cast<void *>(&RegisterSegmentForKey);
        return slots;
    }
    explicit FakePersistSystem(FakeResourceManager *mgr) : vtbl(VTable()), mResMgr(mgr) {}
};

// Minimal fake cIGZFrameWork: slot 5 (+0x14) is GetSystemService(serviceId, iid, void **out).
struct FakeFramework {
    void *const *vtbl;
    void *mPersistSys = nullptr;

    static bool __fastcall GetSystemService(FakeFramework *self, void *, uint32_t serviceId, uint32_t iid, void **out)
    {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "GetSystemService(%08x,%08x);", serviceId, iid);
        gLog += buf;
        *out = self->mPersistSys;
        return true;
    }
    static void *const *VTable()
    {
        static void *slots[8] = {};
        slots[5] = reinterpret_cast<void *>(&GetSystemService);
        return slots;
    }
    explicit FakeFramework(void *persistSys) : vtbl(VTable()), mPersistSys(persistSys) {}
};

} // namespace

// ---- 1. Key translation: 0x1d45e0, 0x1d4680, 0x1d46c0, 0x1d46b3, 0x1d46f3 ----------------------------------

DIFF_TEST(cTSPersistDBSegmentT_KeyTranslation, 0x1d45e0)
{
    svcfx::AllocatorScope allocator;
    using KeyFn = bool(__thiscall *)(const void *, const cGZPersistResourceKey *, cGZPersistResourceKey *);
    auto origTranslate = ctx.Original<bool(__thiscall *)(const void *, const cGZPersistResourceKey *,
                                                         cGZPersistResourceKey *, const void *)>(0x1d45e0);
    const KeyFn origSlots[4] = {ctx.Original<KeyFn>(0x1d4680), ctx.Original<KeyFn>(0x1d46c0),
                                ctx.Original<KeyFn>(0x1d46b3), ctx.Original<KeyFn>(0x1d46f3)};
    const char *const kWhat[5] = {"on load", "for save", "on load (namespace)", "for save (namespace)", "rule walk"};
    uint32_t applied = 0, missed = 0, empty = 0, untranslated = 0;

    for (uint32_t seed = 0; seed < 600; ++seed) {
        const uint32_t r = Mix(seed + 1);
        FakeRule loadRules[9], saveRules[9];
        for (uint32_t i = 0; i < 9; ++i) {
            loadRules[i].mId = i;
            saveRules[i].mId = 100 + i;
            loadRules[i].mApplies = (Mix(seed * 31 + i) % 5) == 0;
            saveRules[i].mApplies = (Mix(seed * 37 + i + 50) % 5) == 0;
        }
        auto *seg = NewDetachedSegment();
        seg->mUntranslated = (r & 7) == 0;
        const uint32_t loadCount = (r >> 3) % 10, saveCount = (r >> 7) % 10;
        Fill(seg->mOnLoad.Deque(), loadRules, loadCount, (r >> 11) % 7);
        Fill(seg->mForSave.Deque(), saveRules, saveCount, (r >> 15) % 7);

        cITSPersistDBSegment *tsFace = seg;
        cIGZPersistDBSegmentNamespace *nsFace = seg;
        const cGZPersistResourceKey from = {Mix(seed + 7), Mix(seed + 8), Mix(seed + 9), Mix(seed + 10)};
        const bool inPlace = (r >> 19) & 1;

        for (uint32_t what = 0; what < 5; ++what) {
            KeyOutcome out[2];
            for (int side = 0; side < 2; ++side) {
                gLog.clear();
                cGZPersistResourceKey key = from, result = {0xeeeeeeee, 0xdddddddd, 0xcccccccc, 0xbbbbbbbb};
                cGZPersistResourceKey *to = inPlace ? &key : &result;
                bool answer;
                if (side == 0) {
                    if (what < 4)
                        answer = origSlots[what](what < 2 ? static_cast<const void *>(tsFace)
                                                          : static_cast<const void *>(nsFace),
                                                 &key, to);
                    else
                        answer = origTranslate(tsFace, &key, to, (seed & 1) ? &seg->mOnLoad.Deque() : &seg->mForSave.Deque());
                } else {
                    switch (what) {
                    case 0: answer = tsFace->MapKeyOnLoad(&key, to); break;
                    case 1: answer = tsFace->MapKeyForSave(&key, to); break;
                    case 2: answer = nsFace->MapKeyOnLoad(&key, to); break;
                    case 3: answer = nsFace->MapKeyForSave(&key, to); break;
                    default:
                        answer = cTSPersistKeyRuleList::Translate(&key, to,
                                                                  (seed & 1) ? seg->mOnLoad.Deque() : seg->mForSave.Deque());
                        break;
                    }
                }
                out[side] = {answer, *to, gLog};
            }
            ++ctx.cases;
            if (what == 0) {
                if (seg->mUntranslated) ++untranslated;
                else if (loadCount == 0) ++empty;
                else if (out[0].answer) ++applied;
                else ++missed;
            }
            if (!SameKeyOutcome(out[0], out[1]))
                ctx.Fail("seed %u %s: answer %d vs %d", seed, kWhat[what], out[0].answer, out[1].answer);
        }
        delete seg;
    }
    if (applied < 30 || missed < 30 || empty < 20 || untranslated < 20)
        ctx.Fail("coverage: %u applied, %u missed, %u empty, %u untranslated", applied, missed, empty, untranslated);
}

// ---- 2. Factory (0x1d2b60), Deleting Destructor (0x1d22b0 / 0x1d2233), Base Destructor (0x9a7500) ----------

DIFF_TEST(cTSPersistDBSegmentT_FactoryAndDestructor, 0x1d2b60)
{
    svcfx::AllocatorScope allocator;
    auto origCreate = ctx.Original<bool(__cdecl *)(uint32_t, void **)>(0x1d2b60);
    auto origDeletingDtor = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x1d22b0);
    auto origDeletingDtorThunk = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x1d2233);
    auto origBaseDtor = ctx.Original<void(__thiscall *)(void *)>(0x9a7500);

    const uint32_t kIids[] = {
        cIGZDBSegmentPackedFile::kIid,         // +0
        cIGZPersistDBSegment::kIID,            // +4
        1u,                                    // +4 (cIGZUnknown)
        cITSPersistDBSegmentWithRollback::kIid,// +440
        cITSPersistDBSegment::kIid,            // +448
        cTSPersistDBSegmentPackedFile::kNamespaceIid, // +452
        0x12345678u,                           // unsupported
    };
    const int kExpectedOffset[] = {0, 4, 4, 440, 448, 452, -1};

    // Part A: Factory 0x1d2b60 for every IID
    for (size_t i = 0; i < sizeof(kIids) / sizeof(kIids[0]); ++i) {
        const uint32_t riid = kIids[i];
        void *out[2] = {reinterpret_cast<void *>(0x11111111u), reinterpret_cast<void *>(0x11111111u)};
        const bool ok0 = origCreate(riid, &out[0]);
        const bool ok1 = cTSPersistDBSegmentPackedFile::Create(riid, &out[1]);
        ++ctx.cases;
        if (ok0 != ok1) ctx.Fail("Create(0x%08x): ok %d vs %d", riid, ok0, ok1);
        if (!ok0) {
            if (out[0] != out[1]) ctx.Fail("Create(0x%08x) failed: out %p vs %p", riid, out[0], out[1]);
            continue;
        }
        auto *seg0 = reinterpret_cast<cTSPersistDBSegmentPackedFile *>(static_cast<char *>(out[0]) - kExpectedOffset[i]);
        auto *seg1 = reinterpret_cast<cTSPersistDBSegmentPackedFile *>(static_cast<char *>(out[1]) - kExpectedOffset[i]);

        // Verify all 5 vtables match vt_pairs on both sides
        const uint32_t vtables[5] = {
            cTSPersistDBSegmentPackedFile::kVTable, cTSPersistDBSegmentPackedFile::kSegmentVTable,
            cTSPersistDBSegmentPackedFile::kRollbackVTable, cTSPersistDBSegmentPackedFile::kTsSegmentVTable,
            cTSPersistDBSegmentPackedFile::kNamespaceVTable,
        };
        const size_t offsets[5] = {0, 4, 440, 448, 452};
        for (int v = 0; v < 5; ++v) {
            const uint32_t w0 = *reinterpret_cast<const uint32_t *>(reinterpret_cast<const char *>(seg0) + offsets[v]);
            const uint32_t w1 = *reinterpret_cast<const uint32_t *>(reinterpret_cast<const char *>(seg1) + offsets[v]);
            if (!vtpair::IsTableOf(w0, vtpair::Side::Original, vtables[v]) ||
                !vtpair::IsTableOf(w1, vtpair::Side::Ours, vtables[v])) {
                ctx.Fail("Create(0x%08x) face +%zu vtable mismatch: orig=0x%08x ours=0x%08x", riid, offsets[v], w0, w1);
            }
        }
        // Check initialized state & namespace self-reference
        if (seg0->mRollbackEnabled != seg1->mRollbackEnabled ||
            seg0->mDeleteIfEmptyOnRollback != seg1->mDeleteIfEmptyOnRollback ||
            seg0->mCompactDeferred != seg1->mCompactDeferred ||
            seg0->mSegmentGroup != seg1->mSegmentGroup || seg0->mKind != seg1->mKind ||
            seg0->mNamespaceGroup != seg1->mNamespaceGroup || seg0->mUntranslated != seg1->mUntranslated ||
            seg0->mOnLoad.Deque().Size() != seg1->mOnLoad.Deque().Size() ||
            seg0->mForSave.Deque().Size() != seg1->mForSave.Deque().Size() ||
            seg0->mKeyStatus.size() != seg1->mKeyStatus.size()) {
            ctx.Fail("Create(0x%08x) field mismatch", riid);
        }
        // Clean up both objects (clear self-referencing namespace first, then Release twice to destroy)
        seg0->cGZPersistDBSegment::SetNamespace(nullptr);
        seg1->cGZPersistDBSegment::SetNamespace(nullptr);
        origDeletingDtor(seg0, 1u);
        delete seg1;
    }

    // Part B: Deleting destructor 0x1d22b0 (flags 0 and 1) and +4 thunk 0x1d2233
    shape::DeleteRecorder deletes;
    for (int mode = 0; mode < 3; ++mode) { // 0: flags=0, 1: flags=1, 2: +4 thunk (flags=1 via delete segment face)
        std::string logs[2];
        bool freedSelf[2] = {};
        for (int side = 0; side < 2; ++side) {
            auto *seg = NewDetachedSegment();
            FakeRule loadRules[3], saveRules[2];
            for (uint32_t i = 0; i < 3; ++i) { loadRules[i].mId = 10 + i; seg->AddOnLoadKeyTranslation(&loadRules[i]); }
            for (uint32_t i = 0; i < 2; ++i) { saveRules[i].mId = 20 + i; seg->AddForSaveKeyTranslation(&saveRules[i]); }
            seg->SetKeyStatus(0x1111u, 1u);
            seg->SetKeyStatus(0x2222u, 2u);
            seg->SetKeyStatus(0x3333u, 3u);
            seg->mPath.FromChar("C:\\very_long_directory_path_exceeding_sso_capacity_for_heap_free.package", 73);
            FakeUnknown cacheObj;
            cacheObj.mId = 99;
            seg->cGZPersistDBSegment::SetSegmentCache(&cacheObj);

            gLog.clear();
            deletes.Begin();
            if (side == 0) {
                if (mode == 0) origDeletingDtor(seg, 0u);
                else if (mode == 1) origDeletingDtor(seg, 1u);
                else origDeletingDtorThunk(static_cast<cGZPersistDBSegment *>(seg), 1u);
            } else {
                if (mode == 0) seg->~cTSPersistDBSegmentPackedFile();
                else if (mode == 1) delete seg;
                else delete static_cast<cGZPersistDBSegment *>(seg); // invokes +4 slot 33 adjustor thunk!
            }
            deletes.End();
            for (int k = 0; k < deletes.Count(); ++k) {
                if (deletes.At(k).block == seg && deletes.At(k).size == sizeof(cTSPersistDBSegmentPackedFile))
                    freedSelf[side] = true;
            }
            logs[side] = gLog;
            deletes.Release();
            if (mode == 0) ::operator delete(seg, sizeof(cTSPersistDBSegmentPackedFile));
        }
        ++ctx.cases;
        if (logs[0] != logs[1] || freedSelf[0] != freedSelf[1]) {
            ctx.Fail("DeletingDtor mode %d mismatch: freed %d vs %d\n  orig: %s\n  ours: %s", mode, freedSelf[0],
                     freedSelf[1], logs[0].c_str(), logs[1].c_str());
        }
    }

    // Part C: Base non-deleting destructor 0x9a7500 (cGZDBSegmentPackedFile::~cGZDBSegmentPackedFile)
    {
        std::string logs[2];
        bool freedSelf[2] = {};
        for (int side = 0; side < 2; ++side) {
            auto *pf = new cGZDBSegmentPackedFile();
            pf->mPath.FromChar("C:\\another_long_path_for_base_packed_file_destructor_test.package", 65);
            FakeUnknown cacheObj, nsObj;
            cacheObj.mId = 50;
            nsObj.mId = 51;
            pf->cGZPersistDBSegment::SetSegmentCache(&cacheObj);
            pf->cGZPersistDBSegment::SetNamespace(&nsObj);

            gLog.clear();
            deletes.Begin();
            if (side == 0) origBaseDtor(pf);
            else cGZDBSegmentPackedFileAdapters::Destructor(pf, nullptr);
            deletes.End();
            for (int k = 0; k < deletes.Count(); ++k) {
                if (deletes.At(k).block == pf) freedSelf[side] = true;
            }
            logs[side] = gLog;
            deletes.Release();
            ::operator delete(pf, sizeof(cGZDBSegmentPackedFile));
        }
        ++ctx.cases;
        if (logs[0] != logs[1] || freedSelf[0] || freedSelf[1]) {
            ctx.Fail("BaseDtor 0x9a7500 mismatch: freed %d vs %d\n  orig: %s\n  ours: %s", freedSelf[0], freedSelf[1],
                     logs[0].c_str(), logs[1].c_str());
        }
    }
}

// ---- 2b. Intermediate base destructors of cTSPersistDBSegmentWithRollbackT (0x1d20b0, 0x1d23a0) -------------
//
// Both run on the object while the derived part (key rule lists, key status map) is left untouched, exactly as the
// derived destructor's tail does: reset the three intermediate vtables, then run the packed-file base destructor
// (releasing cache/namespace, freeing the path). The deleting form frees 0x1c0 bytes when bit 0 of flags is set.
// Both sides run on a populated detached segment; logs (releases of the fakes) and frees must match.

DIFF_TEST(cTSPersistDBSegmentWithRollbackT_BaseDestructors, 0x1d23a0)
{
    svcfx::AllocatorScope allocator;
    auto origDtor = ctx.Original<void(__thiscall *)(void *)>(0x1d20b0);
    auto origDeletingDtor = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x1d23a0);
    using A = cTSPersistDBSegmentPackedFileAdapters;
    using RB = A::RollbackBase;

    shape::DeleteRecorder deletes;
    for (int mode = 0; mode < 3; ++mode) { // 0: non-deleting, 1: deleting flags=0, 2: deleting flags=1
        std::string logs[2];
        bool freed[2] = {};
        size_t freedSize[2] = {};
        void *ret[2] = {};
        void *seg[2] = {};
        for (int side = 0; side < 2; ++side) {
            auto *s = NewDetachedSegment();
            seg[side] = s;
            s->mPath.FromChar("C:\\very_long_directory_path_exceeding_sso_capacity_for_heap_free.package", 73);
            FakeUnknown cacheObj, nsObj;
            cacheObj.mId = 77;
            nsObj.mId = 78;
            s->cGZPersistDBSegment::SetSegmentCache(&cacheObj);
            s->cGZPersistDBSegment::SetNamespace(&nsObj);
            auto *rb = static_cast<RB *>(s);

            gLog.clear();
            deletes.Begin();
            if (side == 0) {
                if (mode == 0) origDtor(rb);
                else ret[side] = origDeletingDtor(rb, mode == 1 ? 0u : 1u);
            } else {
                if (mode == 0) A::RollbackBaseDestructor(rb, nullptr);
                else ret[side] = A::RollbackBaseDeletingDestructor(rb, nullptr, mode == 1 ? 0u : 1u);
            }
            deletes.End();
            for (int k = 0; k < deletes.Count(); ++k) {
                if (deletes.At(k).block == s) {
                    freed[side] = true;
                    freedSize[side] = deletes.At(k).size;
                }
            }
            logs[side] = gLog;
            deletes.Release();
            if (!freed[side]) ::operator delete(s, sizeof(cTSPersistDBSegmentPackedFile));
        }
        ++ctx.cases;
        const bool retOk = mode == 0 || (ret[0] == static_cast<void *>(static_cast<RB *>(static_cast<cTSPersistDBSegmentPackedFile *>(seg[0]))) &&
                                         ret[1] == static_cast<void *>(static_cast<RB *>(static_cast<cTSPersistDBSegmentPackedFile *>(seg[1]))));
        if (logs[0] != logs[1] || freed[0] != freed[1] || freedSize[0] != freedSize[1] || !retOk ||
            (mode == 2 && (!freed[0] || freedSize[0] != sizeof(RB)))) {
            ctx.Fail("RollbackBase dtor mode %d mismatch: freed %d vs %d size %zu vs %zu ret ok %d\n  orig: %s\n  ours: %s",
                     mode, freed[0], freed[1], freedSize[0], freedSize[1], retOk, logs[0].c_str(), logs[1].c_str());
        }
    }
}

// ---- 3. QueryInterface, AddRef/Release, AsPersistDBSegment, and metadata slots on all 5 faces --------------

DIFF_TEST(cTSPersistDBSegmentT_QueryInterfaceAndFaces, 0x1d4000)
{
    svcfx::AllocatorScope allocator;
    using QiFn = bool(__thiscall *)(void *, uint32_t, void **);
    using RefFn = uint32_t(__thiscall *)(void *);
    using SegFn = void *(__thiscall *)(void *);
    using GetU32Fn = uint32_t(__thiscall *)(void *);

    const QiFn origQi[5] = {ctx.Original<QiFn>(0x1d4000), ctx.Original<QiFn>(0x1d4052), ctx.Original<QiFn>(0x1d405a),
                            ctx.Original<QiFn>(0x1d4065), ctx.Original<QiFn>(0x1d4070)};
    const RefFn origAddRef[4] = {ctx.Original<RefFn>(0x1d2555), ctx.Original<RefFn>(0x1d255d),
                                 ctx.Original<RefFn>(0x1d2568), ctx.Original<RefFn>(0x1d2573)};
    const RefFn origRelease[4] = {ctx.Original<RefFn>(0x1d41f5), ctx.Original<RefFn>(0x1d41fd),
                                  ctx.Original<RefFn>(0x1d4208), ctx.Original<RefFn>(0x1d4213)};
    const SegFn origAsSeg[2] = {ctx.Original<SegFn>(0x1d26da), ctx.Original<SegFn>(0x1d26e5)};
    auto origSlot59 = ctx.Original<GetU32Fn>(0x1d3da0);
    auto origSetDeleteEmpty = ctx.Original<void(__thiscall *)(void *, bool)>(0x1d4530);

    const uint32_t kIids[] = {
        cIGZDBSegmentPackedFile::kIid, cIGZPersistDBSegment::kIID, 1u,
        cITSPersistDBSegmentWithRollback::kIid, cITSPersistDBSegment::kIid,
        cTSPersistDBSegmentPackedFile::kNamespaceIid, 0xdeadbeefu,
    };

    auto *seg0 = NewDetachedSegment();
    auto *seg1 = NewDetachedSegment();
    // Keep high refcount so Release tests never trigger Destroy.
    for (int i = 0; i < 20; ++i) { seg0->AddRef(); seg1->AddRef(); }

    cIGZUnknown *faces0[5] = {
        static_cast<cIGZDBSegmentPackedFile *>(seg0), static_cast<cGZPersistDBSegment *>(seg0),
        static_cast<cITSPersistDBSegmentWithRollback *>(seg0), static_cast<cITSPersistDBSegment *>(seg0),
        static_cast<cIGZPersistDBSegmentNamespace *>(seg0),
    };
    cIGZUnknown *faces1[5] = {
        static_cast<cIGZDBSegmentPackedFile *>(seg1), static_cast<cGZPersistDBSegment *>(seg1),
        static_cast<cITSPersistDBSegmentWithRollback *>(seg1), static_cast<cITSPersistDBSegment *>(seg1),
        static_cast<cIGZPersistDBSegmentNamespace *>(seg1),
    };

    for (int f = 0; f < 5; ++f) {
        for (uint32_t riid : kIids) {
            void *p0 = reinterpret_cast<void *>(0xaaaaaaaa);
            void *p1 = reinterpret_cast<void *>(0xaaaaaaaa);
            const bool r0 = origQi[f](faces0[f], riid, &p0);
            const bool r1 = faces1[f]->QueryInterface(riid, &p1);
            const intptr_t off0 = r0 ? (static_cast<char *>(p0) - reinterpret_cast<char *>(seg0)) : -1;
            const intptr_t off1 = r1 ? (static_cast<char *>(p1) - reinterpret_cast<char *>(seg1)) : -1;
            ++ctx.cases;
            if (r0 != r1 || off0 != off1)
                ctx.Fail("QI face %d riid 0x%08x: r=%d/%d off=%d/%d", f, riid, r0, r1, int(off0), int(off1));
            if (!r0 && (p0 != p1)) ctx.Fail("QI fail modified out");
        }
    }

    // AddRef / Release adjustor thunks on faces +4, +440, +448, +452
    for (int f = 1; f < 5; ++f) {
        const uint32_t a0 = origAddRef[f - 1](faces0[f]);
        const uint32_t a1 = faces1[f]->AddRef();
        const uint32_t r0 = origRelease[f - 1](faces0[f]);
        const uint32_t r1 = faces1[f]->Release();
        ++ctx.cases;
        if (a0 != a1 || r0 != r1) ctx.Fail("AddRef/Release face %d: add=%u/%u rel=%u/%u", f, a0, a1, r0, r1);
    }

    // AsPersistDBSegment adjustor thunks on +440 and +448
    {
        void *s0a = origAsSeg[0](static_cast<cITSPersistDBSegmentWithRollback *>(seg0));
        void *s1a = static_cast<cITSPersistDBSegmentWithRollback *>(seg1)->GetPersistDBSegment();
        void *s0b = origAsSeg[1](static_cast<cITSPersistDBSegment *>(seg0));
        void *s1b = static_cast<cITSPersistDBSegment *>(seg1)->GetPersistDBSegment();
        ++ctx.cases;
        if ((static_cast<char *>(s0a) - reinterpret_cast<char *>(seg0)) !=
                (static_cast<char *>(s1a) - reinterpret_cast<char *>(seg1)) ||
            (static_cast<char *>(s0b) - reinterpret_cast<char *>(seg0)) !=
                (static_cast<char *>(s1b) - reinterpret_cast<char *>(seg1))) {
            ctx.Fail("AsPersistDBSegment offset mismatch");
        }
    }

    // Metadata getters/setters (+0 slot 59 = 0x1d3da0, +440 slot 9 = 0x1d4530, +448 slots 4..7, +452 slots 5..6)
    {
        auto *ts0 = static_cast<cITSPersistDBSegment *>(seg0);
        auto *ts1 = static_cast<cITSPersistDBSegment *>(seg1);
        auto *ns0 = static_cast<cIGZPersistDBSegmentNamespace *>(seg0);
        auto *ns1 = static_cast<cIGZPersistDBSegmentNamespace *>(seg1);
        auto *rb0 = static_cast<cITSPersistDBSegmentWithRollback *>(seg0);
        auto *rb1 = static_cast<cITSPersistDBSegmentWithRollback *>(seg1);

        ts0->SetSegmentGroup(0x11223344u);
        ts1->SetSegmentGroup(0x11223344u);
        ts0->SetKind(0x55667788u);
        ts1->SetKind(0x55667788u);
        ns0->SetGroup(0x99aabbccu);
        ns1->SetGroup(0x99aabbccu);
        origSetDeleteEmpty(rb0, true);
        rb1->SetDeleteIfEmptyOnRollback(true);

        ++ctx.cases;
        if (origSlot59(seg0) != seg1->GetSegmentGroupPrimary() || ts0->GetSegmentGroup() != ts1->GetSegmentGroup() ||
            ts0->GetKind() != ts1->GetKind() || ns0->GetGroup() != ns1->GetGroup() ||
            seg0->mDeleteIfEmptyOnRollback != seg1->mDeleteIfEmptyOnRollback ||
            seg1->GetSegmentGroup() == seg1->GetGroup()) {
            ctx.Fail("Metadata slot mismatch");
        }
        origSetDeleteEmpty(rb0, false);
        rb1->SetDeleteIfEmptyOnRollback(false);
        ++ctx.cases;
        if (seg0->mDeleteIfEmptyOnRollback != seg1->mDeleteIfEmptyOnRollback) ctx.Fail("SetDeleteIfEmptyOnRollback false mismatch");
    }

    delete seg0;
    delete seg1;
}

// ---- 4. Shutdown: 0x1d4570 (+0 slot 5) and 0x1d4591 (+4 slot 4 thunk) --------------------------------------

DIFF_TEST(cTSPersistDBSegmentT_Shutdown, 0x1d4570)
{
    svcfx::AllocatorScope allocator;
    auto origShutdown0 = ctx.Original<bool(__thiscall *)(void *)>(0x1d4570);
    auto origShutdown4 = ctx.Original<bool(__thiscall *)(void *)>(0x1d4591);
    shape::StandIn baseShutdown(0x9b0530u, PackedFileVTableSlot(5), &StandShutdown);

    for (int face = 0; face < 2; ++face) {
        std::string logs[2];
        bool results[2] = {};
        uint32_t sizes[2][2] = {};
        for (int side = 0; side < 2; ++side) {
            auto *seg = NewDetachedSegment();
            gStand.expectedSegmentBase = seg;
            FakeRule loadRules[2], saveRules[2];
            loadRules[0].mId = 1; loadRules[1].mId = 2;
            saveRules[0].mId = 3; saveRules[1].mId = 4;
            seg->AddOnLoadKeyTranslation(&loadRules[0]);
            seg->AddOnLoadKeyTranslation(&loadRules[1]);
            seg->AddForSaveKeyTranslation(&saveRules[0]);
            seg->AddForSaveKeyTranslation(&saveRules[1]);

            gLog.clear();
            if (side == 0) {
                results[side] = face == 0 ? origShutdown0(seg) : origShutdown4(static_cast<cGZPersistDBSegment *>(seg));
            } else {
                results[side] = face == 0 ? static_cast<cIGZDBSegmentPackedFile *>(seg)->Shutdown()
                                          : static_cast<cGZPersistDBSegment *>(seg)->Shutdown();
            }
            logs[side] = gLog;
            sizes[side][0] = seg->mOnLoad.Deque().Size();
            sizes[side][1] = seg->mForSave.Deque().Size();
            delete seg;
        }
        ++ctx.cases;
        if (results[0] != results[1] || logs[0] != logs[1] || sizes[0][0] != sizes[1][0] ||
            sizes[0][1] != sizes[1][1] || sizes[1][0] != 0 || sizes[1][1] != 0) {
            ctx.Fail("Shutdown face %d mismatch: r=%d/%d\n  orig: %s\n  ours: %s", face, results[0], results[1],
                     logs[0].c_str(), logs[1].c_str());
        }
    }
}

// ---- 5. Open: 0x1d3ee0 (+4 slot 5) -------------------------------------------------------------------------

DIFF_TEST(cTSPersistDBSegmentT_Open, 0x1d3ee0)
{
    svcfx::AllocatorScope allocator;
    auto origOpen = ctx.Original<uint8_t(__thiscall *)(void *, bool, bool)>(0x1d3ee0);
    shape::StandIn baseOpen(0x9ad830u, PackedFileSegmentSlot(5), &StandOpen);
    shape::StandIn baseTest(0x9aa4d0u, PackedFileSegmentSlot(35), &StandDoTestForRecord);

    for (int openOk = 0; openOk <= 1; ++openOk) {
        for (int hasMarker = 0; hasMarker <= 1; ++hasMarker) {
            for (int read = 0; read <= 1; ++read) {
                for (int write = 0; write <= 1; ++write) {
                    std::string logs[2];
                    uint8_t res[2] = {};
                    bool untran[2] = {};
                    for (int side = 0; side < 2; ++side) {
                        auto *seg = NewDetachedSegment();
                        seg->mUntranslated = (openOk == 0); // ensure failure leaves mUntranslated untouched
                        gStand.expectedSegmentBase = seg;
                        gStand.openResult = static_cast<uint8_t>(openOk);
                        gStand.testForRecordResult = (hasMarker != 0);
                        gLog.clear();

                        cGZPersistDBSegment *face = seg;
                        if (side == 0) res[side] = origOpen(face, read != 0, write != 0);
                        else res[side] = face->Open(read != 0, write != 0);
                        logs[side] = gLog;
                        untran[side] = seg->mUntranslated;
                        delete seg;
                    }
                    ++ctx.cases;
                    if (res[0] != res[1] || untran[0] != untran[1] || logs[0] != logs[1]) {
                        ctx.Fail("Open(ok=%d,marker=%d,r=%d,w=%d): res %u/%u untran %d/%d\n  orig: %s\n  ours: %s",
                                 openOk, hasMarker, read, write, res[0], res[1], untran[0], untran[1], logs[0].c_str(),
                                 logs[1].c_str());
                    }
                }
            }
        }
    }
}

// ---- 6. CloseRecord: 0x1d2700 (+4 slot 24) -----------------------------------------------------------------

DIFF_TEST(cTSPersistDBSegmentT_CloseRecord, 0x1d2700)
{
    svcfx::AllocatorScope allocator;
    auto origCloseRecord = ctx.Original<bool(__thiscall *)(void *, cIGZPersistDBRecord *)>(0x1d2700);
    shape::StandIn baseCloseRecord(0x99ba90u, PersistSegmentSlot(24), &StandBaseCloseRecord);

    FakeResourceManager resMgr;
    FakePersistSystem persistSys(&resMgr);
    FakeFramework fw(&persistSys);

    void **fwGlobal = ctx.image.At<void *>(0x10c9378);
    void *savedFw = *fwGlobal;
    *fwGlobal = &fw;

    const uint32_t kAccessFlags[] = {0u, 1u, 2u, 3u, 4u, 0xfffffffdu, 0xffffffffu};
    for (uint32_t flags : kAccessFlags) {
        for (int baseRet = 0; baseRet <= 1; ++baseRet) {
            std::string logs[2];
            bool res[2] = {};
            for (int side = 0; side < 2; ++side) {
                auto *seg = NewDetachedSegment();
                FakeRecord rec;
                rec.mAccessFlags = flags;
                rec.mKey = {0x11223344u, 0x55667788u, 0x99aabbccu, 0xddeeff00u};
                gStand.expectedSegmentBase = seg;
                gStand.closeRecordResult = (baseRet != 0);
                gStand.poisonRecordKey = &rec.mKey;
                gLog.clear();

                cGZPersistDBSegment *face = seg;
                if (side == 0) res[side] = origCloseRecord(face, &rec);
                else res[side] = face->CloseRecord(&rec);
                logs[side] = gLog;
                gStand.poisonRecordKey = nullptr;
                delete seg;
            }
            ++ctx.cases;
            if (res[0] != res[1] || logs[0] != logs[1]) {
                ctx.Fail("CloseRecord(flags=0x%08x,baseRet=%d): res %d/%d\n  orig: %s\n  ours: %s", flags, baseRet,
                         res[0], res[1], logs[0].c_str(), logs[1].c_str());
            }
        }
    }

    *fwGlobal = savedFw;
}

// ---- 7. Rollback lifecycle: 0x1d29f0, 0x1d26f0, 0x1d3b10, 0x1d44d0, 0x1d26a0, 0x1d29c0, 0x1d2f30 -----------

DIFF_TEST(cTSPersistDBSegmentWithRollbackT_RollbackLifecycle, 0x1d2f30)
{
    svcfx::AllocatorScope allocator;
    auto origCompact = ctx.Original<uint8_t(__thiscall *)(void *)>(0x1d29f0);
    auto origClose = ctx.Original<uint8_t(__thiscall *)(void *)>(0x1d26f0);
    auto origFlush = ctx.Original<uint8_t(__thiscall *)(void *)>(0x1d3b10);
    auto origBegin = ctx.Original<bool(__thiscall *)(void *)>(0x1d44d0);
    auto origIsUnchanged = ctx.Original<bool(__thiscall *)(void *)>(0x1d26a0);
    auto origEnd = ctx.Original<bool(__thiscall *)(void *)>(0x1d29c0);
    auto origRollback = ctx.Original<bool(__thiscall *)(void *, bool)>(0x1d2f30);

    shape::StandIn sCompact(0x9a8370u, PackedFileVTableSlot(36), &StandCompact);
    shape::StandIn sClose(0x9a8080u, PackedFileSegmentSlot(9), &StandClose);
    shape::StandIn sFlush(0x9ab4f0u, PackedFileSegmentSlot(10), &StandFlush);
    shape::StandIn sReopen(0x9b0620u, PackedFileVTableSlot(23), &StandReopen);
    shape::StandIn sGetPath(0x9ac850u, PackedFileVTableSlot(8), &StandGetPath);
    shape::StandIn sShutdown(0x9b0530u, PackedFileVTableSlot(5), &StandShutdown);
    shape::StandIn sKeyList(0x99ce70u, PersistSegmentSlot(19), &StandGetResourceKeyList);
    shape::StandIn sPathDelete(0x1c2e25u, &PathDelete, &StandPathDelete);

    FakeResourceManager resMgr;
    FakePersistSystem persistSys(&resMgr);
    void **cacheGlobal = ctx.image.At<void *>(0x10faf6c);
    void *savedCache = *cacheGlobal;
    *cacheGlobal = &persistSys;

    // 7a. Compact (0x1d29f0)
    for (int rb = 0; rb <= 1; ++rb) {
        for (int ret = 0; ret <= 1; ++ret) {
            std::string logs[2];
            uint8_t res[2] = {};
            bool def[2] = {};
            for (int side = 0; side < 2; ++side) {
                auto *seg = NewDetachedSegment();
                seg->mRollbackEnabled = (rb != 0);
                seg->mCompactDeferred = false;
                gStand.expectedSegmentBase = seg;
                gStand.compactResult = static_cast<uint8_t>(ret);
                gLog.clear();
                if (side == 0) res[side] = origCompact(seg);
                else res[side] = static_cast<cIGZDBSegmentPackedFile *>(seg)->Compact();
                logs[side] = gLog;
                def[side] = seg->mCompactDeferred;
                delete seg;
            }
            ++ctx.cases;
            if (res[0] != res[1] || def[0] != def[1] || logs[0] != logs[1])
                ctx.Fail("Compact(rb=%d,ret=%d) mismatch", rb, ret);
        }
    }

    // 7b. Close (0x1d26f0)
    for (int rb = 0; rb <= 1; ++rb) {
        for (int ret = 0; ret <= 1; ++ret) {
            std::string logs[2];
            uint8_t res[2] = {};
            bool rbAfter[2] = {};
            for (int side = 0; side < 2; ++side) {
                auto *seg = NewDetachedSegment();
                seg->mRollbackEnabled = (rb != 0);
                gStand.expectedSegmentBase = seg;
                gStand.closeResult = static_cast<uint8_t>(ret);
                gLog.clear();
                cGZPersistDBSegment *face = seg;
                if (side == 0) res[side] = origClose(face);
                else res[side] = face->Close();
                logs[side] = gLog;
                rbAfter[side] = seg->mRollbackEnabled;
                delete seg;
            }
            ++ctx.cases;
            if (res[0] != res[1] || rbAfter[0] != rbAfter[1] || logs[0] != logs[1])
                ctx.Fail("Close(rb=%d,ret=%d) mismatch", rb, ret);
        }
    }

    // 7c. Flush (0x1d3b10)
    for (int rb = 0; rb <= 1; ++rb) {
        for (int compacting = 0; compacting <= 1; ++compacting) {
            for (int ret = 0; ret <= 1; ++ret) {
                std::string logs[2];
                uint8_t res[2] = {};
                for (int side = 0; side < 2; ++side) {
                    auto *seg = NewDetachedSegment();
                    seg->mRollbackEnabled = (rb != 0);
                    seg->mCompacting = static_cast<uint8_t>(compacting);
                    gStand.expectedSegmentBase = seg;
                    gStand.flushResult = static_cast<uint8_t>(ret);
                    gLog.clear();
                    cGZPersistDBSegment *face = seg;
                    if (side == 0) res[side] = origFlush(face);
                    else res[side] = face->Flush();
                    logs[side] = gLog;
                    delete seg;
                }
                ++ctx.cases;
                if (res[0] != res[1] || logs[0] != logs[1])
                    ctx.Fail("Flush(rb=%d,compacting=%d,ret=%d) mismatch", rb, compacting, ret);
            }
        }
    }

    // 7d. BeginRollback (0x1d44d0)
    for (int flushRet = 0; flushRet <= 1; ++flushRet) {
        std::string logs[2];
        bool res[2] = {}, rbAfter[2] = {};
        for (int side = 0; side < 2; ++side) {
            auto *seg = NewDetachedSegment();
            seg->mRollbackEnabled = false;
            gStand.expectedSegmentBase = seg;
            gStand.flushResult = static_cast<uint8_t>(flushRet);
            gLog.clear();
            cITSPersistDBSegmentWithRollback *rbFace = seg;
            if (side == 0) res[side] = origBegin(rbFace);
            else res[side] = rbFace->BeginRollback();
            logs[side] = gLog;
            rbAfter[side] = rbFace->IsRollbackEnabled();
            delete seg;
        }
        ++ctx.cases;
        if (res[0] != res[1] || rbAfter[0] != rbAfter[1] || logs[0] != logs[1])
            ctx.Fail("BeginRollback(flushRet=%d) mismatch", flushRet);
    }

    // 7e. IsUnchanged (0x1d26a0) — all 8 dirty flag combinations
    for (int mask = 0; mask < 8; ++mask) {
        bool res[2] = {};
        for (int side = 0; side < 2; ++side) {
            auto *seg = NewDetachedSegment();
            seg->mIndexDirty = static_cast<uint8_t>((mask >> 0) & 1);
            seg->mHeaderDirty = static_cast<uint8_t>((mask >> 1) & 1);
            seg->mFreeRangesDirty = static_cast<uint8_t>((mask >> 2) & 1);
            cITSPersistDBSegmentWithRollback *rbFace = seg;
            if (side == 0) res[side] = origIsUnchanged(rbFace);
            else res[side] = rbFace->IsUnchanged();
            delete seg;
        }
        ++ctx.cases;
        if (res[0] != res[1]) ctx.Fail("IsUnchanged(mask=%d) mismatch: %d vs %d", mask, res[0], res[1]);
    }

    // 7f. EndRollback (0x1d29c0)
    for (int deferred = 0; deferred <= 1; ++deferred) {
        for (int flushRet = 0; flushRet <= 1; ++flushRet) {
            std::string logs[2];
            bool res[2] = {}, rbAfter[2] = {}, defAfter[2] = {};
            for (int side = 0; side < 2; ++side) {
                auto *seg = NewDetachedSegment();
                seg->mRollbackEnabled = true;
                seg->mCompactDeferred = (deferred != 0);
                gStand.expectedSegmentBase = seg;
                gStand.flushResult = static_cast<uint8_t>(flushRet);
                gStand.compactResult = 1;
                gLog.clear();
                cITSPersistDBSegmentWithRollback *rbFace = seg;
                if (side == 0) res[side] = origEnd(rbFace);
                else res[side] = rbFace->EndRollback();
                logs[side] = gLog;
                rbAfter[side] = seg->mRollbackEnabled;
                defAfter[side] = seg->mCompactDeferred;
                delete seg;
            }
            ++ctx.cases;
            if (res[0] != res[1] || rbAfter[0] != rbAfter[1] || defAfter[0] != defAfter[1] || logs[0] != logs[1])
                ctx.Fail("EndRollback(def=%d,flush=%d) mismatch", deferred, flushRet);
        }
    }

    // 7g. Rollback (0x1d2f30) — all combinations of keepChanges, rollbackEnabled, deleteIfEmpty, keyListCount, reopenResult
    for (int keep = 0; keep <= 1; ++keep) {
        for (int rb = 0; rb <= 1; ++rb) {
            for (int delEmpty = 0; delEmpty <= 1; ++delEmpty) {
                for (uint32_t keyCount : {0u, 3u}) {
                    for (int reopenRet = 0; reopenRet <= 1; ++reopenRet) {
                        std::string logs[2];
                        bool res[2] = {}, rbAfter[2] = {};
                        for (int side = 0; side < 2; ++side) {
                            auto *seg = NewDetachedSegment();
                            seg->mRollbackEnabled = (rb != 0);
                            seg->mDeleteIfEmptyOnRollback = (delEmpty != 0);
                            gStand.expectedSegmentBase = seg;
                            gStand.reopenResult = static_cast<uint8_t>(reopenRet);
                            gStand.keyListCount = keyCount;
                            gLog.clear();
                            cITSPersistDBSegmentWithRollback *rbFace = seg;
                            if (side == 0) res[side] = origRollback(rbFace, keep != 0);
                            else res[side] = rbFace->Rollback(keep != 0);
                            logs[side] = gLog;
                            rbAfter[side] = seg->mRollbackEnabled;
                            delete seg;
                        }
                        ++ctx.cases;
                        if (res[0] != res[1] || rbAfter[0] != rbAfter[1] || logs[0] != logs[1]) {
                            ctx.Fail("Rollback(keep=%d,rb=%d,del=%d,keys=%u,reopen=%d): res %d/%d rb %d/%d\n  orig: %s\n  ours: %s",
                                     keep, rb, delEmpty, keyCount, reopenRet, res[0], res[1], rbAfter[0], rbAfter[1],
                                     logs[0].c_str(), logs[1].c_str());
                        }
                    }
                }
            }
        }
    }

    *cacheGlobal = savedCache;
}

// ---- 8. Rule registration (0x1d24b0, 0x1d2440) and KeyStatus map (0x1d2600, 0x1d4170) ----------------------

DIFF_TEST(cTSPersistDBSegmentT_RuleRegistrationAndKeyStatus, 0x1d24b0)
{
    svcfx::AllocatorScope allocator;
    auto origAddOnLoad = ctx.Original<void(__thiscall *)(void *, cITSPersistKeyTranslation *)>(0x1d24b0);
    auto origAddForSave = ctx.Original<void(__thiscall *)(void *, cITSPersistKeyTranslation *)>(0x1d2440);
    auto origSetKeyStatus = ctx.Original<bool(__thiscall *)(void *, uint32_t, uint32_t)>(0x1d2600);
    auto origGetKeyStatus = ctx.Original<uint32_t(__thiscall *)(void *, uint32_t)>(0x1d4170);

    // 8a. AddOnLoadKeyTranslation (0x1d24b0) and AddForSaveKeyTranslation (0x1d2440), including nullptr
    for (int which = 0; which < 2; ++which) {
        std::string logs[2];
        uint32_t refs[2][3] = {};
        uint32_t sizes[2] = {};
        for (int side = 0; side < 2; ++side) {
            auto *seg = NewDetachedSegment();
            FakeRule rules[3];
            for (uint32_t i = 0; i < 3; ++i) rules[i].mId = 100u * which + i;
            cITSPersistDBSegment *tsFace = seg;
            gLog.clear();
            cITSPersistKeyTranslation *inputs[4] = {&rules[0], nullptr, &rules[1], &rules[2]};
            for (auto *rule : inputs) {
                if (side == 0) {
                    if (which == 0) origAddOnLoad(tsFace, rule);
                    else origAddForSave(tsFace, rule);
                } else {
                    if (which == 0) tsFace->AddOnLoadKeyTranslation(rule);
                    else tsFace->AddForSaveKeyTranslation(rule);
                }
            }
            logs[side] = gLog;
            for (int i = 0; i < 3; ++i) refs[side][i] = rules[i].mRefCount;
            sizes[side] = (which == 0 ? seg->mOnLoad.Deque().Size() : seg->mForSave.Deque().Size());
            delete seg;
        }
        ++ctx.cases;
        if (logs[0] != logs[1] || sizes[0] != sizes[1] || refs[0][0] != refs[1][0] || refs[0][1] != refs[1][1] ||
            refs[0][2] != refs[1][2]) {
            ctx.Fail("AddRule(%d) mismatch\n  orig: %s\n  ours: %s", which, logs[0].c_str(), logs[1].c_str());
        }
    }

    // 8b. SetKeyStatus (0x1d2600) and GetKeyStatus (0x1d4170)
    auto *seg0 = NewDetachedSegment();
    auto *seg1 = NewDetachedSegment();
    cITSPersistDBSegment *ts0 = seg0;
    cITSPersistDBSegment *ts1 = seg1;

    const uint32_t kTypes[] = {0u, 1u, 0x100u, 0x7fffffffu, 0x80000000u, 0xfffffffeu, 0xffffffffu};
    for (uint32_t step = 0; step < 200; ++step) {
        const uint32_t r = Mix(step + 42);
        const uint32_t type = (r & 1) ? kTypes[(r >> 1) % 7] : (Mix(step * 17) % 16);
        const uint32_t op = (r >> 5) % 3;
        if (op == 0) {
            const uint32_t status = (r >> 8) % 5; // 0..4 (non-sentinel)
            const bool b0 = origSetKeyStatus(ts0, type, status);
            const bool b1 = ts1->SetKeyStatus(type, status);
            ++ctx.cases;
            if (b0 != b1) ctx.Fail("SetKeyStatus(0x%08x, %u): %d vs %d", type, status, b0, b1);
        } else if (op == 1) {
            const bool b0 = origSetKeyStatus(ts0, type, 0xffffffffu);
            const bool b1 = ts1->SetKeyStatus(type, 0xffffffffu);
            ++ctx.cases;
            if (b0 != b1) ctx.Fail("EraseKeyStatus(0x%08x): %d vs %d", type, b0, b1);
        } else {
            const uint32_t v0 = origGetKeyStatus(ts0, type);
            const uint32_t v1 = ts1->GetKeyStatus(type);
            ++ctx.cases;
            if (v0 != v1) ctx.Fail("GetKeyStatus(0x%08x): 0x%08x vs 0x%08x", type, v0, v1);
        }
    }
    // Verify final map contents match for every tested key
    for (uint32_t type : kTypes) {
        const uint32_t v0 = origGetKeyStatus(ts0, type);
        const uint32_t v1 = ts1->GetKeyStatus(type);
        ++ctx.cases;
        if (v0 != v1) ctx.Fail("Final GetKeyStatus(0x%08x): 0x%08x vs 0x%08x", type, v0, v1);
    }

    delete seg0;
    delete seg1;
}

// ---- 9. Hooked adapters (cTSPersistDBSegmentPackedFileAdapters) via routed vtables and direct entrypoints ---

DIFF_TEST(cTSPersistDBSegmentT_HookedAdapters, 0x1d2b60)
{
    svcfx::AllocatorScope allocator;
    using A = cTSPersistDBSegmentPackedFileAdapters;
    using KeyFn = bool(__thiscall *)(const void *, const cGZPersistResourceKey *, cGZPersistResourceKey *);

    // Build routed copies of all 5 compiler-emitted vtables, installing every hooked slot adapter.
    void *routedPrimary[60];
    void *routedSegment[50];
    void *routedRollback[10];
    void *routedTsSegment[14];
    void *routedNamespace[7];
    std::memcpy(routedPrimary, &ts2_cTSPersistDBSegmentPackedFile_vftable, sizeof(routedPrimary));
    std::memcpy(routedSegment, &ts2_cTSPersistDBSegmentPackedFile_segment_vftable, sizeof(routedSegment));
    std::memcpy(routedRollback, &ts2_cTSPersistDBSegmentPackedFile_rollback_vftable, sizeof(routedRollback));
    std::memcpy(routedTsSegment, &ts2_cTSPersistDBSegmentPackedFile_tssegment_vftable, sizeof(routedTsSegment));
    std::memcpy(routedNamespace, &ts2_cTSPersistDBSegmentPackedFile_namespace_vftable, sizeof(routedNamespace));

    routedPrimary[0] = reinterpret_cast<void *>(&A::QueryInterface);
    routedPrimary[5] = reinterpret_cast<void *>(&A::Shutdown);
    routedPrimary[36] = reinterpret_cast<void *>(&A::Compact);

    routedSegment[5] = reinterpret_cast<void *>(&A::Open);
    routedSegment[9] = reinterpret_cast<void *>(&A::Close);
    routedSegment[10] = reinterpret_cast<void *>(&A::Flush);
    routedSegment[24] = reinterpret_cast<void *>(&A::CloseRecord);

    routedRollback[4] = reinterpret_cast<void *>(&A::BeginRollback);
    routedRollback[6] = reinterpret_cast<void *>(&A::IsUnchanged);
    routedRollback[7] = reinterpret_cast<void *>(&A::EndRollback);
    routedRollback[8] = reinterpret_cast<void *>(&A::Rollback);

    routedTsSegment[8] = reinterpret_cast<void *>(&A::AddOnLoadKeyTranslation);
    routedTsSegment[9] = reinterpret_cast<void *>(&A::AddForSaveKeyTranslation);
    routedTsSegment[10] = reinterpret_cast<void *>(&A::MapKeyForSave);
    routedTsSegment[11] = reinterpret_cast<void *>(&A::MapKeyOnLoad);
    routedTsSegment[12] = reinterpret_cast<void *>(&A::SetKeyStatus);
    routedTsSegment[13] = reinterpret_cast<void *>(&A::GetKeyStatus);

    routedNamespace[3] = reinterpret_cast<void *>(&A::MapKeyForSaveNamespace);
    routedNamespace[4] = reinterpret_cast<void *>(&A::MapKeyOnLoadNamespace);

    struct RoutedVTablesScope {
        cTSPersistDBSegmentPackedFile *seg;
        void *saved[5];
        RoutedVTablesScope(cTSPersistDBSegmentPackedFile *s, void *v0, void *v1, void *v2, void *v3, void *v4) : seg(s)
        {
            const size_t kOff[5] = {0, 4, 440, 448, 452};
            void *tables[5] = {v0, v1, v2, v3, v4};
            for (int i = 0; i < 5; ++i) {
                char *slot = reinterpret_cast<char *>(seg) + kOff[i];
                std::memcpy(&saved[i], slot, sizeof(void *));
                std::memcpy(slot, &tables[i], sizeof(void *));
            }
        }
        ~RoutedVTablesScope()
        {
            const size_t kOff[5] = {0, 4, 440, 448, 452};
            for (int i = 0; i < 5; ++i) {
                char *slot = reinterpret_cast<char *>(seg) + kOff[i];
                std::memcpy(slot, &saved[i], sizeof(void *));
            }
        }
    };

    // 9a. A::Create (0x1d2b60)
    {
        auto origCreate = ctx.Original<bool(__cdecl *)(uint32_t, void **)>(0x1d2b60);
        auto origDeletingDtor = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x1d22b0);
        for (uint32_t riid : {cITSPersistDBSegment::kIid, 0x12345678u}) {
            void *out0 = reinterpret_cast<void *>(0x11111111u);
            void *out1 = reinterpret_cast<void *>(0x11111111u);
            const bool ok0 = origCreate(riid, &out0);
            const bool ok1 = A::Create(riid, &out1);
            ++ctx.cases;
            if (ok0 != ok1) ctx.Fail("Adapter Create(0x%08x): %d vs %d", riid, ok0, ok1);
            if (ok0) {
                auto *s0 = reinterpret_cast<cTSPersistDBSegmentPackedFile *>(static_cast<char *>(out0) - 448);
                auto *s1 = reinterpret_cast<cTSPersistDBSegmentPackedFile *>(static_cast<char *>(out1) - 448);
                s0->cGZPersistDBSegment::SetNamespace(nullptr);
                s1->cGZPersistDBSegment::SetNamespace(nullptr);
                origDeletingDtor(s0, 1u);
                delete s1;
            } else if (out0 != out1) {
                ctx.Fail("Adapter Create fail modified out");
            }
        }
    }

    // 9b. A::DeletingDestructor (0x1d22b0), flags = 0 and flags = 1
    {
        auto origDeletingDtor = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x1d22b0);
        shape::DeleteRecorder deletes;
        for (uint32_t flags : {0u, 1u}) {
            std::string logs[2];
            bool freedSelf[2] = {};
            bool retOk[2] = {};
            for (int side = 0; side < 2; ++side) {
                auto *seg = NewDetachedSegment();
                FakeRule rule;
                rule.mId = 77;
                seg->AddOnLoadKeyTranslation(&rule);
                FakeUnknown cacheObj;
                cacheObj.mId = 88;
                seg->cGZPersistDBSegment::SetSegmentCache(&cacheObj);
                gLog.clear();
                deletes.Begin();
                void *ret = side == 0 ? origDeletingDtor(seg, flags)
                                      : static_cast<void *>(A::DeletingDestructor(seg, nullptr, flags));
                deletes.End();
                retOk[side] = (ret == seg);
                for (int k = 0; k < deletes.Count(); ++k) {
                    if (deletes.At(k).block == seg && deletes.At(k).size == sizeof(cTSPersistDBSegmentPackedFile))
                        freedSelf[side] = true;
                }
                logs[side] = gLog;
                deletes.Release();
                if (flags == 0u) ::operator delete(seg, sizeof(cTSPersistDBSegmentPackedFile));
            }
            ++ctx.cases;
            if (!retOk[0] || !retOk[1] || freedSelf[0] != freedSelf[1] || logs[0] != logs[1]) {
                ctx.Fail("Adapter DeletingDestructor(flags=%u) mismatch: ret=%d/%d freed=%d/%d", flags, retOk[0],
                         retOk[1], freedSelf[0], freedSelf[1]);
            }
        }
    }

    // 9c. Routed vtable adapters for +0, +4, +440, +448, +452 and direct A::TranslateKey
    {
        shape::StandIn sShutdown(0x9b0530u, PackedFileVTableSlot(5), &StandShutdown);
        shape::StandIn sCompact(0x9a8370u, PackedFileVTableSlot(36), &StandCompact);
        shape::StandIn sOpen(0x9ad830u, PackedFileSegmentSlot(5), &StandOpen);
        shape::StandIn sTest(0x9aa4d0u, PackedFileSegmentSlot(35), &StandDoTestForRecord);
        shape::StandIn sClose(0x9a8080u, PackedFileSegmentSlot(9), &StandClose);
        shape::StandIn sFlush(0x9ab4f0u, PackedFileSegmentSlot(10), &StandFlush);
        shape::StandIn sCloseRecord(0x99ba90u, PersistSegmentSlot(24), &StandBaseCloseRecord);
        shape::StandIn sReopen(0x9b0620u, PackedFileVTableSlot(23), &StandReopen);

        FakeResourceManager resMgr;
        FakePersistSystem persistSys(&resMgr);
        FakeFramework fw(&persistSys);
        void **fwGlobal = ctx.image.At<void *>(0x10c9378);
        void *savedFw = *fwGlobal;
        *fwGlobal = &fw;
        void **cacheGlobal = ctx.image.At<void *>(0x10faf6c);
        void *savedCache = *cacheGlobal;
        *cacheGlobal = &persistSys;

        auto origQi = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(0x1d4000);
        auto origShutdown = ctx.Original<bool(__thiscall *)(void *)>(0x1d4570);
        auto origCompact = ctx.Original<uint8_t(__thiscall *)(void *)>(0x1d29f0);
        auto origOpen = ctx.Original<uint8_t(__thiscall *)(void *, bool, bool)>(0x1d3ee0);
        auto origClose = ctx.Original<uint8_t(__thiscall *)(void *)>(0x1d26f0);
        auto origFlush = ctx.Original<uint8_t(__thiscall *)(void *)>(0x1d3b10);
        auto origCloseRec = ctx.Original<bool(__thiscall *)(void *, cIGZPersistDBRecord *)>(0x1d2700);
        auto origBegin = ctx.Original<bool(__thiscall *)(void *)>(0x1d44d0);
        auto origIsUnchanged = ctx.Original<bool(__thiscall *)(void *)>(0x1d26a0);
        auto origEnd = ctx.Original<bool(__thiscall *)(void *)>(0x1d29c0);
        auto origRollback = ctx.Original<bool(__thiscall *)(void *, bool)>(0x1d2f30);
        auto origAddOnLoad = ctx.Original<void(__thiscall *)(void *, cITSPersistKeyTranslation *)>(0x1d24b0);
        auto origAddForSave = ctx.Original<void(__thiscall *)(void *, cITSPersistKeyTranslation *)>(0x1d2440);
        auto origMapOnLoad = ctx.Original<KeyFn>(0x1d4680);
        auto origMapForSave = ctx.Original<KeyFn>(0x1d46c0);
        auto origMapOnLoadNs = ctx.Original<KeyFn>(0x1d46b3);
        auto origMapForSaveNs = ctx.Original<KeyFn>(0x1d46f3);
        auto origSetStatus = ctx.Original<bool(__thiscall *)(void *, uint32_t, uint32_t)>(0x1d2600);
        auto origGetStatus = ctx.Original<uint32_t(__thiscall *)(void *, uint32_t)>(0x1d4170);
        auto origTranslate = ctx.Original<bool(__thiscall *)(const void *, const cGZPersistResourceKey *,
                                                             cGZPersistResourceKey *, const void *)>(0x1d45e0);

        auto *seg0 = NewDetachedSegment();
        auto *seg1 = NewDetachedSegment();
        for (int i = 0; i < 10; ++i) { seg0->AddRef(); seg1->AddRef(); }

        {
            RoutedVTablesScope routedScope(seg1, routedPrimary, routedSegment, routedRollback, routedTsSegment,
                                           routedNamespace);

            // +0: QueryInterface
            for (uint32_t riid : {cITSPersistDBSegment::kIid, 0xdeadbeefu}) {
                void *p0 = nullptr, *p1 = nullptr;
                const bool r0 = origQi(seg0, riid, &p0);
                const bool r1 = static_cast<cIGZDBSegmentPackedFile *>(seg1)->QueryInterface(riid, &p1);
                ++ctx.cases;
                if (r0 != r1 || (r0 && (static_cast<char *>(p0) - reinterpret_cast<char *>(seg0)) !=
                                           (static_cast<char *>(p1) - reinterpret_cast<char *>(seg1)))) {
                    ctx.Fail("Routed QueryInterface(0x%08x) mismatch", riid);
                }
            }

            // +4: Open
            gStand.openResult = 1;
            gStand.testForRecordResult = true;
            std::string log0, log1;
            gStand.expectedSegmentBase = seg0; gLog.clear();
            const uint8_t open0 = origOpen(static_cast<cGZPersistDBSegment *>(seg0), true, true);
            log0 = gLog;
            gStand.expectedSegmentBase = seg1; gLog.clear();
            const uint8_t open1 = static_cast<cGZPersistDBSegment *>(seg1)->Open(true, true);
            log1 = gLog;
            ++ctx.cases;
            if (open0 != open1 || seg0->mUntranslated != seg1->mUntranslated || log0 != log1)
                ctx.Fail("Routed Open mismatch");
            seg0->mUntranslated = false;
            seg1->mUntranslated = false;

            // +4: CloseRecord
            FakeRecord rec0, rec1;
            rec0.mAccessFlags = 2u; rec1.mAccessFlags = 2u;
            gStand.closeRecordResult = true;
            gStand.expectedSegmentBase = seg0; gLog.clear();
            const bool cr0 = origCloseRec(static_cast<cGZPersistDBSegment *>(seg0), &rec0);
            log0 = gLog;
            gStand.expectedSegmentBase = seg1; gLog.clear();
            const bool cr1 = static_cast<cGZPersistDBSegment *>(seg1)->CloseRecord(&rec1);
            log1 = gLog;
            ++ctx.cases;
            if (cr0 != cr1 || log0 != log1) ctx.Fail("Routed CloseRecord mismatch");

            // +440: BeginRollback, IsUnchanged, +0 Compact, +4 Flush, +440 EndRollback, Rollback, +4 Close
            gStand.flushResult = 1;
            gStand.compactResult = 1;
            gStand.reopenResult = 1;
            gStand.closeResult = 1;

            gStand.expectedSegmentBase = seg0; gLog.clear();
            const bool br0 = origBegin(static_cast<cITSPersistDBSegmentWithRollback *>(seg0));
            log0 = gLog;
            gStand.expectedSegmentBase = seg1; gLog.clear();
            const bool br1 = static_cast<cITSPersistDBSegmentWithRollback *>(seg1)->BeginRollback();
            log1 = gLog;
            ++ctx.cases;
            if (br0 != br1 || seg0->mRollbackEnabled != seg1->mRollbackEnabled || log0 != log1)
                ctx.Fail("Routed BeginRollback mismatch");

            seg0->mIndexDirty = 1; seg1->mIndexDirty = 1;
            const bool iu0a = origIsUnchanged(static_cast<cITSPersistDBSegmentWithRollback *>(seg0));
            const bool iu1a = static_cast<cITSPersistDBSegmentWithRollback *>(seg1)->IsUnchanged();
            seg0->mIndexDirty = 0; seg1->mIndexDirty = 0;
            const bool iu0b = origIsUnchanged(static_cast<cITSPersistDBSegmentWithRollback *>(seg0));
            const bool iu1b = static_cast<cITSPersistDBSegmentWithRollback *>(seg1)->IsUnchanged();
            ++ctx.cases;
            if (iu0a != iu1a || iu0b != iu1b || iu1a || !iu1b) ctx.Fail("Routed IsUnchanged mismatch");

            gStand.expectedSegmentBase = seg0; gLog.clear();
            const uint8_t cmp0 = origCompact(seg0);
            const uint8_t fl0 = origFlush(static_cast<cGZPersistDBSegment *>(seg0));
            log0 = gLog;
            gStand.expectedSegmentBase = seg1; gLog.clear();
            const uint8_t cmp1 = static_cast<cIGZDBSegmentPackedFile *>(seg1)->Compact();
            const uint8_t fl1 = static_cast<cGZPersistDBSegment *>(seg1)->Flush();
            log1 = gLog;
            ++ctx.cases;
            if (cmp0 != cmp1 || fl0 != fl1 || seg0->mCompactDeferred != seg1->mCompactDeferred || log0 != log1)
                ctx.Fail("Routed Compact/Flush mismatch");

            gStand.expectedSegmentBase = seg0; gLog.clear();
            const bool er0 = origEnd(static_cast<cITSPersistDBSegmentWithRollback *>(seg0));
            log0 = gLog;
            gStand.expectedSegmentBase = seg1; gLog.clear();
            const bool er1 = static_cast<cITSPersistDBSegmentWithRollback *>(seg1)->EndRollback();
            log1 = gLog;
            ++ctx.cases;
            if (er0 != er1 || seg0->mRollbackEnabled != seg1->mRollbackEnabled ||
                seg0->mCompactDeferred != seg1->mCompactDeferred || log0 != log1) {
                ctx.Fail("Routed EndRollback mismatch");
            }

            seg0->mRollbackEnabled = true; seg1->mRollbackEnabled = true;
            gStand.expectedSegmentBase = seg0; gLog.clear();
            const bool rb0 = origRollback(static_cast<cITSPersistDBSegmentWithRollback *>(seg0), false);
            log0 = gLog;
            gStand.expectedSegmentBase = seg1; gLog.clear();
            const bool rb1 = static_cast<cITSPersistDBSegmentWithRollback *>(seg1)->Rollback(false);
            log1 = gLog;
            ++ctx.cases;
            if (rb0 != rb1 || seg0->mRollbackEnabled != seg1->mRollbackEnabled || log0 != log1)
                ctx.Fail("Routed Rollback mismatch");

            seg0->mRollbackEnabled = true; seg1->mRollbackEnabled = true;
            gStand.expectedSegmentBase = seg0; gLog.clear();
            const uint8_t cl0 = origClose(static_cast<cGZPersistDBSegment *>(seg0));
            log0 = gLog;
            gStand.expectedSegmentBase = seg1; gLog.clear();
            const uint8_t cl1 = static_cast<cGZPersistDBSegment *>(seg1)->Close();
            log1 = gLog;
            ++ctx.cases;
            if (cl0 != cl1 || seg0->mRollbackEnabled != seg1->mRollbackEnabled || log0 != log1)
                ctx.Fail("Routed Close mismatch");

            // +448 & +452: AddOnLoad/AddForSave, MapKeyOnLoad/ForSave (both faces), TranslateKey, Set/GetKeyStatus
            FakeRule loadRule0, loadRule1, saveRule0, saveRule1;
            loadRule0.mId = 1; loadRule0.mApplies = true;
            loadRule1.mId = 1; loadRule1.mApplies = true;
            saveRule0.mId = 2; saveRule0.mApplies = true;
            saveRule1.mId = 2; saveRule1.mApplies = true;

            auto *ts0 = static_cast<cITSPersistDBSegment *>(seg0);
            auto *ts1 = static_cast<cITSPersistDBSegment *>(seg1);
            auto *ns0 = static_cast<cIGZPersistDBSegmentNamespace *>(seg0);
            auto *ns1 = static_cast<cIGZPersistDBSegmentNamespace *>(seg1);

            gLog.clear(); origAddOnLoad(ts0, &loadRule0); origAddForSave(ts0, &saveRule0); log0 = gLog;
            gLog.clear(); ts1->AddOnLoadKeyTranslation(&loadRule1); ts1->AddForSaveKeyTranslation(&saveRule1); log1 = gLog;
            ++ctx.cases;
            if (log0 != log1 || seg0->mOnLoad.Deque().Size() != seg1->mOnLoad.Deque().Size() ||
                seg0->mForSave.Deque().Size() != seg1->mForSave.Deque().Size()) {
                ctx.Fail("Routed AddKeyTranslation mismatch");
            }

            const cGZPersistResourceKey from = {0x10u, 0x20u, 0x30u, 0x40u};
            for (int which = 0; which < 5; ++which) {
                cGZPersistResourceKey k0 = {}, k1 = {};
                bool a0 = false, a1 = false;
                gLog.clear();
                if (which == 0) a0 = origMapOnLoad(ts0, &from, &k0);
                else if (which == 1) a0 = origMapForSave(ts0, &from, &k0);
                else if (which == 2) a0 = origMapOnLoadNs(ns0, &from, &k0);
                else if (which == 3) a0 = origMapForSaveNs(ns0, &from, &k0);
                else a0 = origTranslate(ts0, &from, &k0, &seg0->mOnLoad.Deque());
                log0 = gLog;

                gLog.clear();
                if (which == 0) a1 = ts1->MapKeyOnLoad(&from, &k1);
                else if (which == 1) a1 = ts1->MapKeyForSave(&from, &k1);
                else if (which == 2) a1 = ns1->MapKeyOnLoad(&from, &k1);
                else if (which == 3) a1 = ns1->MapKeyForSave(&from, &k1);
                else a1 = A::TranslateKey(ts1, nullptr, &from, &k1, &seg1->mOnLoad.Deque());
                log1 = gLog;
                ++ctx.cases;
                if (a0 != a1 || std::memcmp(&k0, &k1, sizeof(k0)) != 0 || log0 != log1)
                    ctx.Fail("Routed KeyTranslation(%d) mismatch", which);
            }

            const bool ss0 = origSetStatus(ts0, 0x42u, 7u);
            const bool ss1 = ts1->SetKeyStatus(0x42u, 7u);
            const uint32_t gs0 = origGetStatus(ts0, 0x42u);
            const uint32_t gs1 = ts1->GetKeyStatus(0x42u);
            const bool es0 = origSetStatus(ts0, 0x42u, 0xffffffffu);
            const bool es1 = ts1->SetKeyStatus(0x42u, 0xffffffffu);
            const uint32_t gs0b = origGetStatus(ts0, 0x42u);
            const uint32_t gs1b = ts1->GetKeyStatus(0x42u);
            ++ctx.cases;
            if (ss0 != ss1 || gs0 != gs1 || es0 != es1 || gs0b != gs1b || gs1 != 7u || gs1b != 0xffffffffu)
                ctx.Fail("Routed KeyStatus mismatch");

            // +0: Shutdown
            gStand.expectedSegmentBase = seg0; gLog.clear();
            const bool sh0 = origShutdown(seg0);
            log0 = gLog;
            gStand.expectedSegmentBase = seg1; gLog.clear();
            const bool sh1 = static_cast<cIGZDBSegmentPackedFile *>(seg1)->Shutdown();
            log1 = gLog;
            ++ctx.cases;
            if (sh0 != sh1 || log0 != log1 || seg0->mOnLoad.Deque().Size() != 0 || seg1->mOnLoad.Deque().Size() != 0 ||
                seg0->mForSave.Deque().Size() != 0 || seg1->mForSave.Deque().Size() != 0) {
                ctx.Fail("Routed Shutdown mismatch");
            }
        }

        delete seg0;
        delete seg1;
        *fwGlobal = savedFw;
        *cacheGlobal = savedCache;
    }
}
