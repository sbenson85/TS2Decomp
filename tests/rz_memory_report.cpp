// Differential tests for src/rz/cRZMemoryReport.h (lane HQ): the memory hook's and report's constructors, the 4-byte
// CountFromOne and the global DbgHelp load wrapper, against the image's.
//
// cRZMemoryReport_Hook (0xc696ce): junk object with margins, random text pointers: the window, the returned pointer.
// cRZMemoryReport_CountFromOne (0x1baa70): the same.
// cRZMemoryReport_LoadGlobalDbgHelp (0x1bcc62): DbgHelpTable::Load stood in on both sides (shape::StandIn over 0x1bc8a7 and
//   ours): the table it is called on (0x10cb000) and the result (al) handed back, for answers 0, 1, 0xff and junk.
// cRZMemoryReport_Construct (0xc696d9): the Load stand-in again (logs, answers junk); the object (0x24 bytes, junk, 8-byte
//   margins) with the lock's block word compared by its CRITICAL_SECTION's state, the globals 0x1103060 (by what it points
//   at: a 4-byte block holding 1) and 0x1103064 (the object), the Load calls. Both sides' locks and blocks are freed after.
#include "difftest.h"
#include "code_patch.h"
#include "app/ReportBlockers.h"
#include "app/ReportWrite.h"
#include "app/ReporterDump.h"
#include "game/game.h"
#include "rz/RZFileStreams.h"
#include "rz/cRZMemoryReport.h"
#include "rz/cRZProcessMemoryInfo.h"
#include "vt_pairs.h"

#include <windows.h>
#include <dbghelp.h>

#include <cstring>
#include <fstream>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace {

constexpr int kMargin = 8;

std::vector<uint32_t> gLoadLog;
uint32_t gLoadAnswer = 0;
uintptr_t gBase = 0;

uint32_t __fastcall StandLoad(void *table, void *)
{
    gLoadLog.push_back(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(table) - gBase));
    return gLoadAnswer;
}

uint32_t WordAt(const uint8_t *p, size_t off)
{
    uint32_t v;
    std::memcpy(&v, p + off, 4);
    return v;
}

// Two hook objects in their margins: equal bytes, each table word its own side's (a vtable pair).
bool SameHook(const uint8_t *a, const uint8_t *b, size_t size)
{
    const size_t after = kMargin + 4;
    return vtpair::IsTableOf(WordAt(a, kMargin), vtpair::Side::Original, cRZMemoryHook::kVTable) &&
           vtpair::IsTableOf(WordAt(b, kMargin), vtpair::Side::Ours, cRZMemoryHook::kVTable) &&
           std::memcmp(a, b, kMargin) == 0 && std::memcmp(a + after, b + after, size - after) == 0;
}

} // namespace

DIFF_TEST(cRZMemoryReport_Hook, 0xc696ce)
{
    auto orig = ctx.Original<void *(__thiscall *)(void *, const char *)>(0xc696ce);
    std::mt19937 rng(0xc696ce);
    for (int i = 0; i < 40; ++i) {
        ++ctx.cases;
        uint8_t a[4 + 2 * kMargin], b[sizeof a];
        for (auto &x : a) x = static_cast<uint8_t>(rng());
        std::memcpy(b, a, sizeof a);
        const char *text = reinterpret_cast<const char *>(static_cast<uintptr_t>(rng()));
        void *ra = orig(a + kMargin, text);
        void *rb = cRZMemoryReportAdapters::ConstructHook(b + kMargin, nullptr, text);
        if (ra != a + kMargin || rb != b + kMargin) ctx.Fail("returned %p / %p", ra, rb);
        if (!SameHook(a, b, sizeof a)) ctx.Fail("case %d: the object differs", i);
        // The destructor (0xc69881, run by the image's exit thunk 0xd9898d) against ours on junk.
        for (auto &x : a) x = static_cast<uint8_t>(rng());
        std::memcpy(b, a, sizeof a);
        ctx.Original<void(__thiscall *)(void *)>(0xc69881)(a + kMargin);
        reinterpret_cast<cRZMemoryHook *>(b + kMargin)->~cRZMemoryHook();
        if (!SameHook(a, b, sizeof a)) ctx.Fail("case %d: the destroyed object differs", i);
    }
}

DIFF_TEST(cRZMemoryReport_CountFromOne, 0x1baa70)
{
    auto orig = ctx.Original<void *(__thiscall *)(void *)>(0x1baa70);
    std::mt19937 rng(0x1baa70);
    for (int i = 0; i < 40; ++i) {
        ++ctx.cases;
        uint8_t a[4 + 2 * kMargin], b[sizeof a];
        for (auto &x : a) x = static_cast<uint8_t>(rng());
        std::memcpy(b, a, sizeof a);
        void *ra = orig(a + kMargin);
        void *rb = cRZMemoryReportAdapters::ConstructCount(b + kMargin, nullptr);
        if (ra != a + kMargin || rb != b + kMargin) ctx.Fail("returned %p / %p", ra, rb);
        if (std::memcmp(a, b, sizeof a) != 0) ctx.Fail("case %d: the object differs", i);
    }
}

DIFF_TEST(cRZMemoryReport_LoadGlobalDbgHelp, 0x1bcc62)
{
    gBase = reinterpret_cast<uintptr_t>(ctx.image.At<void>(0));
    shape::StandIn load(0x1bc8a7, &appbase::DbgHelpTable::Load, &StandLoad);
    auto orig = ctx.Original<uint8_t(__cdecl *)()>(0x1bcc62);
    std::mt19937 rng(0x1bcc62);
    for (int i = 0; i < 40; ++i) {
        ++ctx.cases;
        gLoadAnswer = i < 3 ? (i == 2 ? 0xff : i) : static_cast<uint32_t>(rng());
        gLoadLog.clear();
        const uint8_t ra = orig();
        auto logA = gLoadLog;
        gLoadLog.clear();
        const uint8_t rb = LoadGlobalDbgHelp();
        if (ra != rb) ctx.Fail("case %d: %02x vs ours %02x", i, ra, rb);
        if (logA != gLoadLog || logA.size() != 1 || logA[0] != appbase::DbgHelpTable::kGlobal)
            ctx.Fail("case %d: Load calls differ", i);
    }
}

namespace {
// The report as a comparable form: the lock's block word by its CRITICAL_SECTION's state, the rest as it is.
// The lock's table (+8) as whether it is its side's cRZCriticalSection table (a vtable pair, tests/vt_pairs.h).
std::vector<uint32_t> ReportForm(const uint8_t *w, vtpair::Side side)
{
    std::vector<uint32_t> out;
    for (size_t off = 0; off < 0x24 + 2 * kMargin; off += 4) out.push_back(WordAt(w, off));
    constexpr uint32_t kReportVTableTag = 0x20c4;
    constexpr uint32_t kLockVTableTag = 0x10c4;
    const uint32_t reportTable = WordAt(w, kMargin + 0);
    out[(kMargin + 0) / 4] = vtpair::IsTableOf(reportTable, side, cRZMemoryReport::kVTable) ? kReportVTableTag : reportTable;
    const uint32_t block = WordAt(w, kMargin + 0xc);
    out[(kMargin + 0xc) / 4] = block != 0;
    const uint32_t table = WordAt(w, kMargin + 8);
    out[(kMargin + 8) / 4] = vtpair::IsTableOf(table, side, cRZCriticalSection::kVTable) ? kLockVTableTag : table;
    if (block) {
        const auto *cs = reinterpret_cast<const CRITICAL_SECTION *>(static_cast<uintptr_t>(block));
        out.push_back(static_cast<uint32_t>(cs->LockCount));
        out.push_back(static_cast<uint32_t>(cs->RecursionCount));
        out.push_back(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(cs->OwningThread)));
        out.push_back(WordAt(reinterpret_cast<const uint8_t *>(cs), 0x18));
    }
    return out;
}
} // namespace

DIFF_TEST(cRZMemoryReport_Construct, 0xc696d9)
{
    gBase = reinterpret_cast<uintptr_t>(ctx.image.At<void>(0));
    shape::StandIn load(0x1bc8a7, &appbase::DbgHelpTable::Load, &StandLoad);
    auto orig = ctx.Original<void *(__thiscall *)(void *)>(0xc696d9);
    const uint32_t savedCount = *ctx.image.At<uint32_t>(cRZMemoryReport::kCountRva);
    const uint32_t savedReport = *ctx.image.At<uint32_t>(cRZMemoryReport::kReportRva);
    std::mt19937 rng(0xc696d9);
    for (int i = 0; i < 40; ++i) {
        ++ctx.cases;
        alignas(8) uint8_t w[2][0x24 + 2 * kMargin];
        for (auto &x : w[0]) x = static_cast<uint8_t>(rng());
        std::memcpy(w[1], w[0], sizeof w[0]);
        gLoadAnswer = static_cast<uint32_t>(rng());
        std::vector<uint32_t> form[2], log[2];
        uint32_t count[2], report[2];
        void *returned[2];
        for (int side = 0; side < 2; ++side) {
            *ctx.image.At<uint32_t>(cRZMemoryReport::kCountRva) = static_cast<uint32_t>(rng());
            *ctx.image.At<uint32_t>(cRZMemoryReport::kReportRva) = static_cast<uint32_t>(rng());
            gLoadLog.clear();
            uint8_t *object = w[side] + kMargin;
            returned[side] = side == 0 ? orig(object) : cRZMemoryReportAdapters::ConstructReport(object, nullptr);
            form[side] = ReportForm(w[side], side == 0 ? vtpair::Side::Original : vtpair::Side::Ours);
            log[side] = gLoadLog;
            const uint32_t c = *ctx.image.At<uint32_t>(cRZMemoryReport::kCountRva);
            auto *countObject = reinterpret_cast<uint32_t *>(static_cast<uintptr_t>(c));
            count[side] = c ? *countObject | static_cast<uint32_t>(HeapSize(GetProcessHeap(), 0, countObject)) << 8 : 0;
            report[side] = *ctx.image.At<uint32_t>(cRZMemoryReport::kReportRva) -
                           static_cast<uint32_t>(reinterpret_cast<uintptr_t>(object));
            reinterpret_cast<cRZMemoryReport *>(object)->mLock.Destruct();
            HeapFree(GetProcessHeap(), 0, countObject);
            if (returned[side] != object) ctx.Fail("case %d side %d: returned %p", i, side, returned[side]);
        }
        if (form[0] != form[1]) ctx.Fail("case %d: the object differs", i);
        if (count[0] != count[1] || count[0] != (1u | 4u << 8)) ctx.Fail("case %d: the count block %08x vs ours %08x", i, count[0], count[1]);
        if (report[0] != 0 || report[1] != 0) ctx.Fail("case %d: the report global", i);
        if (log[0] != log[1] || log[0].size() != 1 || log[0][0] != appbase::DbgHelpTable::kGlobal) ctx.Fail("case %d: Load calls", i);
    }
    *ctx.image.At<uint32_t>(cRZMemoryReport::kCountRva) = savedCount;
    *ctx.image.At<uint32_t>(cRZMemoryReport::kReportRva) = savedReport;
}

namespace {

// Scoped guard for the global heap vector at 0x1103054.
class HeapsVectorScope {
public:
    explicit HeapsVectorScope(difftest::Context &ctx)
        : mVec(ctx.image.At<std::vector<MemoryReportHeap *>>(cRZMemoryReport::kHeapsRva))
    {
        std::memcpy(mSaved, mVec, sizeof(mSaved));
        ::new (mVec) std::vector<MemoryReportHeap *>();
    }
    ~HeapsVectorScope()
    {
        mVec->~vector();
        std::memcpy(mVec, mSaved, sizeof(mSaved));
    }
    std::vector<MemoryReportHeap *> *mVec;
    uint8_t mSaved[sizeof(std::vector<MemoryReportHeap *>)];
};

std::vector<std::string> gReportLog;
uint32_t gFakePagefile = 0;

uint32_t __fastcall StandPagefileBytes(rz::cRZProcessMemoryInfo *, void *) { return gFakePagefile; }

MemoryReportHeap *__fastcall StandHeapCtor(void *mem, void *, uint32_t idx, const char *name, bool trackCs,
                                           bool trackDet, uint32_t buckets, MemoryReportObjectDumper *dumper)
{
    std::memset(mem, 0, sizeof(MemoryReportHeap));
    auto *h = static_cast<MemoryReportHeap *>(mem);
    h->mIndex = idx;
    h->mName = name;
    h->mTrackCallstacks = trackCs;
    h->mTrackDetails = trackDet;
    h->mObjectDumper = dumper;
    h->mCurrent.mOverheadBytes = 100;
    char buf[128];
    std::snprintf(buf, sizeof(buf), "ctor:%u:%s:%d:%d:%u:%p", idx, name ? name : "", trackCs, trackDet, buckets,
                  static_cast<void *>(dumper));
    gReportLog.push_back(buf);
    return h;
}

void __fastcall StandHeapDtor(MemoryReportHeap *heap, void *)
{
    char buf[64];
    std::snprintf(buf, sizeof(buf), "dtor:%u", heap->mIndex);
    gReportLog.push_back(buf);
}

void __fastcall StandRecordAlloc(MemoryReportHeap *heap, void *, void *ptr, uint32_t size, CountFromOne *cnt)
{
    char buf[96];
    std::snprintf(buf, sizeof(buf), "alloc:%u:%p:%u:%u", heap->mIndex, ptr, size, cnt ? cnt->value : 0u);
    gReportLog.push_back(buf);
}

void __fastcall StandRecordFree(MemoryReportHeap *heap, void *, void *ptr, uint32_t size)
{
    char buf[96];
    std::snprintf(buf, sizeof(buf), "free:%u:%p:%u", heap->mIndex, ptr, size);
    gReportLog.push_back(buf);
}

std::vector<uint32_t> gFakeWalkFrames;
uint32_t gLastWalkMaxFrames = 0;

uint32_t __fastcall StandWalkStack(CountFromOne *walker, void *, uint32_t *outFrames, uint32_t maxFrames)
{
    gLastWalkMaxFrames = maxFrames;
    const uint32_t n = static_cast<uint32_t>(gFakeWalkFrames.size()) < maxFrames
                           ? static_cast<uint32_t>(gFakeWalkFrames.size())
                           : maxFrames;
    for (uint32_t i = 0; i < n; ++i) {
        outFrames[i] = gFakeWalkFrames[i] ^ (walker ? walker->value : 0u);
    }
    return n;
}

void __fastcall StandResolveFrame(CountFromOne *walker, void *, cRZString *out, const uint32_t *frame, uint32_t flags)
{
    char buf[64];
    std::snprintf(buf, sizeof(buf), "sym:%08x:%u:%u", *frame, flags, walker ? walker->value : 0u);
    out->FromChar(buf);
}

void __fastcall StandWriteSection1(MemoryReportWriter *w, void *, cRZOFStream *s, ExternalHeapEntry *p8, int32_t p9)
{
    s->SetRZCharStr("SEC1\n");
    char buf[96];
    std::snprintf(buf, sizeof(buf), "s1:%u:%u:%u:%u:%u:%p:%d", w->mMinBytes, w->mMinAllocs, w->mMaxEntries,
                  w->mIncludeDetails, w->mReportFlags, static_cast<void *>(p8), p9);
    gReportLog.push_back(buf);
}

void __fastcall StandWriteSection2(MemoryReportWriter *, void *, cRZOFStream *s)
{
    s->SetRZCharStr("SEC2\n");
    gReportLog.push_back("s2");
}

void __fastcall StandWriteSection3(MemoryReportWriter *, void *, cRZOFStream *s, const cRZFileName *fn, uint32_t flags,
                                   const std::vector<cRZString> *filters)
{
    s->SetRZCharStr("SEC3\n");
    std::string line = "s3:" + fn->mName.mString + ":" + std::to_string(flags) + ":";
    if (filters) {
        for (const auto &f : *filters) line += f.mString + ",";
    }
    gReportLog.push_back(line);
}

std::string SandboxPathA(const wchar_t *rel)
{
    const std::wstring w = difftest::SandboxPath(rel);
    std::string out;
    out.reserve(w.size());
    for (wchar_t ch : w) out.push_back(static_cast<char>(ch));
    return out;
}

std::string ReadWholeFile(const std::string &path)
{
    std::ifstream in(path, std::ios::binary);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

} // namespace

DIFF_TEST(cRZMemoryReport_ParseReportFlags, 0xc6a573)
{
    gBase = reinterpret_cast<uintptr_t>(ctx.image.At<void>(0));
    shape::StandIn load(0x1bc8a7, &appbase::DbgHelpTable::Load, &StandLoad);
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *, const char *)>(0xc6a573);
    cRZMemoryReport dummy;
    // Free dummy's CountFromOne so we don't leak (constructor ran above).
    delete *ctx.image.At<CountFromOne *>(cRZMemoryReport::kCountRva);
    *ctx.image.At<CountFromOne *>(cRZMemoryReport::kCountRva) = nullptr;

    const char *cases[] = {
        "",
        ";;;",
        "CAB",
        "TAB",
        "CABD",
        "TABD",
        "CACD",
        "TACD",
        "AppCAB",
        "AppTAB",
        "AppCABD",
        "AppTABD",
        "AppCACD",
        "AppTACD",
        "ALL",
        "AppALL",
        "Objects",
        "NONE",
        "cab;tAb;appcabd;objects",
        ";;ALL;;AppALL;;Objects;;",
        "ALL;NONE;TAB",
        "UNKNOWN;CAB;NOPE;AppTACD",
    };

    for (const char *spec : cases) {
        ++ctx.cases;
        const uint32_t ra = orig(&dummy, spec);
        const uint32_t rb = dummy.ParseReportFlags(spec);
        if (ra != rb) ctx.Fail("spec '%s': %08x vs ours %08x", spec, ra, rb);
    }

    // ORIGINAL-BUG (0xc6a58e): nullptr is UB in original std::string(nullptr); verify our guard returns 0.
    ++ctx.cases;
    if (dummy.ParseReportFlags(nullptr) != 0) ctx.Fail("ParseReportFlags(nullptr) should return 0");
}

DIFF_TEST(cRZMemoryReport_StatsAndSnapshot, 0xc6bef7)
{
    auto origHeapDelta = ctx.Original<void(__thiscall *)(HeapStats *, const HeapStats *)>(0xc6bef7);
    auto origCsDelta = ctx.Original<void(__thiscall *)(CallstackStats *, const CallstackStats *)>(0xc6beaa);
    auto origUpdateSnap = ctx.Original<void(__thiscall *)(MemoryReportHeap *, bool)>(0xc6c138);
    auto origTotalBytes = ctx.Original<uint32_t(__cdecl *)()>(0xc6c741);

    std::mt19937 rng(0xc6bef7);
    for (int i = 0; i < 20; ++i) {
        ++ctx.cases;
        HeapStats cur{}, a{}, b{};
        cur.mCurrentBytes = static_cast<int32_t>(rng());
        cur.mPeakBytes = static_cast<int32_t>(rng());
        cur.mFreeCount = static_cast<int32_t>(rng());
        cur.mAllocCount = static_cast<int32_t>(rng());
        cur.mTotalAllocBytes = (static_cast<uint64_t>(rng()) << 32) | rng();
        cur.mOverheadBytes = static_cast<int32_t>(rng());
        cur.mUnused1C = static_cast<int32_t>(rng());

        a.mCurrentBytes = static_cast<int32_t>(rng());
        a.mPeakBytes = static_cast<int32_t>(rng());
        a.mFreeCount = static_cast<int32_t>(rng());
        a.mAllocCount = static_cast<int32_t>(rng());
        a.mTotalAllocBytes = (static_cast<uint64_t>(rng()) << 32) | (cur.mTotalAllocBytes + (i == 0 ? 1u : rng()));
        a.mOverheadBytes = static_cast<int32_t>(rng());
        a.mUnused1C = static_cast<int32_t>(rng());
        b = a;

        origHeapDelta(&a, &cur);
        b.ComputeDelta(&cur);
        if (std::memcmp(&a, &b, sizeof(HeapStats)) != 0) ctx.Fail("HeapStats::ComputeDelta case %d differs", i);
    }

    for (int i = 0; i < 20; ++i) {
        ++ctx.cases;
        CallstackStats cur{}, a{}, b{};
        cur.mFreeCount = static_cast<int32_t>(rng());
        cur.mAllocCount = static_cast<int32_t>(rng());
        cur.mTotalAllocBytes = static_cast<int64_t>((static_cast<uint64_t>(rng()) << 32) | rng());
        cur.mId = static_cast<int32_t>(rng());
        cur.mPeakBytes = static_cast<int32_t>(rng());
        cur.mCurrentBytes = static_cast<int32_t>(rng());
        cur.mMinBytes = static_cast<int32_t>(rng());
        cur.mMaxBytes = static_cast<int32_t>(rng());
        cur.mUnused24 = static_cast<int32_t>(rng());

        a.mFreeCount = static_cast<int32_t>(rng());
        a.mAllocCount = static_cast<int32_t>(rng());
        a.mTotalAllocBytes =
            static_cast<int64_t>((static_cast<uint64_t>(rng()) << 32) |
                                 (static_cast<uint64_t>(cur.mTotalAllocBytes) + (i == 0 ? 1u : rng())));
        a.mId = static_cast<int32_t>(rng());
        a.mPeakBytes = static_cast<int32_t>(rng());
        a.mCurrentBytes = static_cast<int32_t>(rng());
        a.mMinBytes = static_cast<int32_t>(rng());
        a.mMaxBytes = static_cast<int32_t>(rng());
        a.mUnused24 = static_cast<int32_t>(rng());
        b = a;

        origCsDelta(&a, &cur);
        b.ComputeDelta(&cur);
        if (std::memcmp(&a, &b, sizeof(CallstackStats)) != 0)
            ctx.Fail("CallstackStats::ComputeDelta case %d differs", i);
    }

    // UpdateSnapshot (0xc6c138) for both computeDelta=false and true with 0, 1, 3 callstack records.
    for (int count : {0, 1, 3}) {
        for (bool delta : {false, true}) {
            ++ctx.cases;
            MemoryReportHeap ha(0, "ha", false, false, 8, nullptr);
            MemoryReportHeap hb(0, "hb", false, false, 8, nullptr);
            ha.mCurrent.mCurrentBytes = 500;
            ha.mCurrent.mPeakBytes = 900;
            ha.mCurrent.mFreeCount = 3;
            ha.mCurrent.mAllocCount = 10;
            ha.mCurrent.mTotalAllocBytes = 0x100000005ll;
            ha.mCurrent.mOverheadBytes = 40;
            ha.mCurrent.mUnused1C = 7;
            ha.mDelta.mCurrentBytes = 200;
            ha.mDelta.mTotalAllocBytes = 0x000000010ll;
            hb.mCurrent = ha.mCurrent;
            hb.mDelta = ha.mDelta;

            for (int k = 0; k < count; ++k) {
                CallstackRecord rec{};
                rec.mCurrent.mAllocCount = 10 + k;
                rec.mCurrent.mFreeCount = 2 + k;
                rec.mCurrent.mTotalAllocBytes = 1000ll + k;
                rec.mCurrent.mId = 300 + k;
                rec.mCurrent.mPeakBytes = 400 + k;
                rec.mCurrent.mCurrentBytes = 50 + k;
                rec.mCurrent.mMinBytes = 60 + k;
                rec.mCurrent.mMaxBytes = 70 + k;
                rec.mCurrent.mUnused24 = 80 + k;
                rec.mDelta.mAllocCount = 1;
                rec.mDelta.mTotalAllocBytes = 500ll;
                ha.mCallstacks.push_back(rec);
                hb.mCallstacks.push_back(rec);
            }

            origUpdateSnap(&ha, delta);
            hb.UpdateSnapshot(delta);

            if (std::memcmp(&ha.mDelta, &hb.mDelta, sizeof(HeapStats)) != 0)
                ctx.Fail("UpdateSnapshot(%d, %d): heap delta differs", count, delta);
            auto ita = ha.mCallstacks.begin();
            auto itb = hb.mCallstacks.begin();
            for (; ita != ha.mCallstacks.end(); ++ita, ++itb) {
                if (std::memcmp(&ita->mDelta, &itb->mDelta, sizeof(CallstackStats)) != 0)
                    ctx.Fail("UpdateSnapshot(%d, %d): callstack delta differs", count, delta);
            }
        }
    }

    // TotalTrackedBytes (0xc6c741).
    {
        HeapsVectorScope heaps(ctx);
        ++ctx.cases;
        if (origTotalBytes() != cRZMemoryReport::TotalTrackedBytes()) ctx.Fail("TotalTrackedBytes empty differs");

        MemoryReportHeap h1(0, "h1", false, false, 8, nullptr);
        MemoryReportHeap h2(1, "h2", false, false, 8, nullptr);
        h1.mCurrent.mAllocCount = 10;
        h1.mCurrent.mFreeCount = 3;
        h1.mCurrent.mOverheadBytes = 100;
        h1.mCurrent.mCurrentBytes = 2048;
        h2.mCurrent.mAllocCount = 5;
        h2.mCurrent.mFreeCount = 5;
        h2.mCurrent.mOverheadBytes = -12;
        h2.mCurrent.mCurrentBytes = 512;
        heaps.mVec->push_back(&h1);
        heaps.mVec->push_back(&h2);
        ++ctx.cases;
        const uint32_t ta = origTotalBytes();
        const uint32_t tb = cRZMemoryReport::TotalTrackedBytes();
        if (ta != tb) ctx.Fail("TotalTrackedBytes %u vs %u", ta, tb);
    }
}

DIFF_TEST(cRZMemoryReport_LifecycleAndHeaps, 0xc6aca2)
{
    gBase = reinterpret_cast<uintptr_t>(ctx.image.At<void>(0));
    shape::StandIn load(0x1bc8a7, &appbase::DbgHelpTable::Load, &StandLoad);
    HeapsVectorScope heaps(ctx);
    shape::StandIn standPagefile(0x1bc274, &rz::cRZProcessMemoryInfo::PagefileBytes, &StandPagefileBytes);
    shape::StandIn standAlloc(0xc6aa8c, &MemoryReportHeap::RecordAlloc, &StandRecordAlloc);
    shape::StandIn standFree(0xc6ac2e, &MemoryReportHeap::RecordFree, &StandRecordFree);

    auto origReg = ctx.Original<void(__thiscall *)(void *, const char *, uint32_t *, bool, bool, uint32_t,
                                                   MemoryReportObjectDumper *)>(0xc6aca2);
    auto origAlloc = ctx.Original<void(__thiscall *)(void *, int32_t, uint32_t, void *)>(0xc69a1e);
    auto origFree = ctx.Original<void(__thiscall *)(void *, int32_t, uint32_t, void *)>(0xc69e56);
    auto origDtor = ctx.Original<void(__thiscall *)(void *)>(0xc69888);
    auto origDelDtor = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0xc69955);
    auto origIsEnabled = ctx.Original<bool(__thiscall *)(void *)>(0x150f10);
    auto origIsReporting = ctx.Original<bool(__thiscall *)(void *)>(0x1458b0);
    auto origDisable = ctx.Original<void(__thiscall *)(void *)>(0x4dc940);

    CountFromOne fakeCount;
    fakeCount.value = 42;
    CountFromOne *savedCount = *ctx.image.At<CountFromOne *>(cRZMemoryReport::kCountRva);
    *ctx.image.At<CountFromOne *>(cRZMemoryReport::kCountRva) = &fakeCount;

    // 1. Folded slots 6, 7, 8 (IsEnabled, IsReporting, Disable).
    {
        ++ctx.cases;
        cRZMemoryReport r;
        delete *ctx.image.At<CountFromOne *>(cRZMemoryReport::kCountRva);
        *ctx.image.At<CountFromOne *>(cRZMemoryReport::kCountRva) = &fakeCount;
        r.mEnabled = 1;
        r.mInReport = false;
        if (origIsEnabled(&r) != r.IsEnabled() || !r.IsEnabled()) ctx.Fail("IsEnabled(1) differs");
        if (origIsReporting(&r) != r.IsReporting() || r.IsReporting()) ctx.Fail("IsReporting(0) differs");
        r.mInReport = true;
        if (origIsReporting(&r) != r.IsReporting() || !r.IsReporting()) ctx.Fail("IsReporting(1) differs");
        origDisable(&r);
        const uint8_t afterOrig = r.mEnabled;
        r.mEnabled = 1;
        r.Disable();
        if (afterOrig != r.mEnabled || r.mEnabled != 0) ctx.Fail("Disable differs");
    }

    // 2. RegisterHeap, RecordAlloc, RecordFree, and Destruct/DeletingDestructor.
    {
        ++ctx.cases;
        std::vector<std::string> log[2];
        uint32_t ids[2][2] = {};
        int32_t overhead[2][2] = {};
        size_t cap[2] = {};

        for (int side = 0; side < 2; ++side) {
            heaps.mVec->clear();
            heaps.mVec->shrink_to_fit();
            heaps.mVec->reserve(1);
            gReportLog.clear();
            gFakePagefile = 10000;

            alignas(8) uint8_t mem[sizeof(cRZMemoryReport)];
            auto *rep = cRZMemoryReportAdapters::ConstructReport(mem, nullptr);
            delete *ctx.image.At<CountFromOne *>(cRZMemoryReport::kCountRva);
            *ctx.image.At<CountFromOne *>(cRZMemoryReport::kCountRva) = &fakeCount;
            rep->mFilterNames.emplace_back("filterA");

            if (side == 0) {
                origReg(rep, "Main", &ids[side][0], true, false, 64, nullptr);
                gFakePagefile = 15000;
                origReg(rep, "Aux", &ids[side][1], false, true, 128, nullptr);
                origAlloc(rep, 0, 256, reinterpret_cast<void *>(0x1000));
                origFree(rep, 1, 128, reinterpret_cast<void *>(0x2000));
            } else {
                rep->RegisterHeap("Main", &ids[side][0], true, false, 64, nullptr);
                gFakePagefile = 15000;
                rep->RegisterHeap("Aux", &ids[side][1], false, true, 128, nullptr);
                rep->RecordAlloc(0, 256, reinterpret_cast<void *>(0x1000));
                rep->RecordFree(1, 128, reinterpret_cast<void *>(0x2000));
            }

            cap[side] = heaps.mVec->capacity();
            overhead[side][0] = (*heaps.mVec)[0]->mCurrent.mOverheadBytes;
            overhead[side][1] = (*heaps.mVec)[1]->mCurrent.mOverheadBytes;
            // Insert a nullptr slot to verify destructor skips null entries cleanly.
            heaps.mVec->push_back(nullptr);

            if (side == 0) {
                origDtor(rep);
            } else {
                cRZMemoryReportAdapters::DestructReport(rep, nullptr);
            }
            heaps.mVec->clear();
            log[side] = gReportLog;
        }
        if (log[0] != log[1] || ids[0][0] != ids[1][0] || ids[0][1] != ids[1][1] ||
            overhead[0][0] != overhead[1][0] || overhead[0][1] != overhead[1][1] || cap[0] < 30 || cap[1] < 30) {
            ctx.Fail("RegisterHeap/RecordAlloc/RecordFree/Destruct differs");
        }

        // DeletingDestructor flags=0 and flags=1.
        ++ctx.cases;
        auto *ha = static_cast<cRZMemoryReport *>(::operator new(sizeof(cRZMemoryReport)));
        cRZMemoryReportAdapters::ConstructReport(ha, nullptr);
        delete *ctx.image.At<CountFromOne *>(cRZMemoryReport::kCountRva);
        *ctx.image.At<CountFromOne *>(cRZMemoryReport::kCountRva) = &fakeCount;
        if (origDelDtor(ha, 1) != ha) ctx.Fail("orig deldtor(1) return");

        auto *hb = new cRZMemoryReport();
        delete *ctx.image.At<CountFromOne *>(cRZMemoryReport::kCountRva);
        *ctx.image.At<CountFromOne *>(cRZMemoryReport::kCountRva) = &fakeCount;
        if (cRZMemoryReportAdapters::DeletingDestructReport(hb, nullptr, 1) != hb) ctx.Fail("ours deldtor(1) return");
    }

    *ctx.image.At<CountFromOne *>(cRZMemoryReport::kCountRva) = savedCount;
}

DIFF_TEST(cRZMemoryReport_StackAndFormat, 0xc6a768)
{
    gBase = reinterpret_cast<uintptr_t>(ctx.image.At<void>(0));
    shape::StandIn load(0x1bc8a7, &appbase::DbgHelpTable::Load, &StandLoad);
    shape::StandIn standWalk(0x1bc1fc, &CountFromOne::CaptureCurrentStack, &StandWalkStack);
    shape::StandIn standResolve(0x1bacbd, &CountFromOne::FormatAddress, &StandResolveFrame);

    auto origFmtCtor = ctx.Original<void *(__thiscall *)(void *, CountFromOne *)>(0xc697bf);
    auto origFmtDtor = ctx.Original<void(__thiscall *)(void *)>(0xc698db);
    auto origFmtFrames = ctx.Original<void(__thiscall *)(void *, const uint32_t *, uint32_t, uint32_t, cIGZString *)>(0xc69e73);
    auto origCapture = ctx.Original<void(__thiscall *)(CapturedStack *, CountFromOne *, uint32_t, uint32_t)>(0xc6bf3b);
    auto origDump = ctx.Original<void(__thiscall *)(void *, cIGZString *, uint32_t, uint32_t, uint32_t)>(0xc6a768);

    CountFromOne walker;
    walker.value = 0x10;
    CountFromOne *savedCount = *ctx.image.At<CountFromOne *>(cRZMemoryReport::kCountRva);
    *ctx.image.At<CountFromOne *>(cRZMemoryReport::kCountRva) = &walker;

    // 1. SymbolFormatter ctor / dtor.
    {
        ++ctx.cases;
        alignas(8) uint8_t buf[2][sizeof(SymbolFormatter) + 2 * kMargin];
        std::memset(buf, 0xcc, sizeof(buf));
        void *ra = origFmtCtor(buf[0] + kMargin, &walker);
        void *rb = cRZMemoryReportAdapters::ConstructFormatter(buf[1] + kMargin, nullptr, &walker);
        if (ra != buf[0] + kMargin || rb != buf[1] + kMargin) ctx.Fail("SymbolFormatter ctor return");
        auto *fa = reinterpret_cast<SymbolFormatter *>(buf[0] + kMargin);
        auto *fb = reinterpret_cast<SymbolFormatter *>(buf[1] + kMargin);
        if (fa->mWalker != &walker || fb->mWalker != &walker) ctx.Fail("SymbolFormatter mWalker");
        for (int i = 0; i < 8; ++i) {
            if (!fa->mScratch[i].mString.empty() || !fb->mScratch[i].mString.empty())
                ctx.Fail("SymbolFormatter scratch[%d] not empty", i);
        }
        origFmtDtor(fa);
        cRZMemoryReportAdapters::DestructFormatter(fb, nullptr);
    }

    // 2. CapturedStack::Capture across skip < count, skip == count, skip > count.
    gFakeWalkFrames = {0x100, 0x200, 0x300, 0x400, 0x500};
    for (uint32_t skip : {0u, 2u, 5u, 8u}) {
        ++ctx.cases;
        CapturedStack sa{}, sb{};
        std::memset(&sa, 0xaa, sizeof(sa));
        std::memset(&sb, 0xaa, sizeof(sb));
        origCapture(&sa, &walker, skip, 32);
        sb.Capture(&walker, skip, 32);
        if (sa.mFrameCount != sb.mFrameCount ||
            std::memcmp(sa.mFrames, sb.mFrames, sizeof(sa.mFrames)) != 0) {
            ctx.Fail("Capture skip=%u differs (%u vs %u)", skip, sa.mFrameCount, sb.mFrameCount);
        }
    }

    // ORIGINAL-BUG (0xc6bf66): guard when captured - skip > 48 (ours clamps to 48 instead of overflowing mFrames[48]).
    {
        ++ctx.cases;
        gFakeWalkFrames.assign(55, 0x1234u);
        CapturedStack sb{};
        sb.Capture(&walker, 0, 55);
        if (sb.mFrameCount != CapturedStack::kMaxStoredFrames) ctx.Fail("Capture >48 clamp failed");
    }

    // ORIGINAL-BUG (0xc6bf3b): guard when maxFrames > 64 (ours clamps to 64 before walking into rawFrames[64]).
    {
        ++ctx.cases;
        gFakeWalkFrames.assign(80, 0x5678u);
        gLastWalkMaxFrames = 0;
        CapturedStack sb{};
        sb.Capture(&walker, 0, 80);
        if (gLastWalkMaxFrames != CapturedStack::kMaxRawFrames)
            ctx.Fail("Capture >64 clamp failed: walked %u", gLastWalkMaxFrames);
        if (sb.mFrameCount != CapturedStack::kMaxStoredFrames)
            ctx.Fail("Capture >64 stored count failed: %u", sb.mFrameCount);
    }

    // 3. SymbolFormatter::FormatFrames and cRZMemoryReport::DumpCallstack.
    gFakeWalkFrames = {0x1111, 0x2222, 0x3333, 0x4444};
    {
        ++ctx.cases;
        SymbolFormatter fmt(&walker);
        const uint32_t frames[] = {0xaaaa, 0xbbbb, 0xcccc};
        cRZString oa("init"), ob("init");
        origFmtFrames(&fmt, frames, 0, 7, &oa);
        fmt.FormatFrames(frames, 0, 7, &ob);
        if (oa.mString != ob.mString) ctx.Fail("FormatFrames(0) differs");

        origFmtFrames(&fmt, frames, 3, 7, &oa);
        fmt.FormatFrames(frames, 3, 7, &ob);
        if (oa.mString != ob.mString) ctx.Fail("FormatFrames(3) differs: '%s' vs '%s'", oa.mString.c_str(), ob.mString.c_str());

        cRZMemoryReport rep;
        delete *ctx.image.At<CountFromOne *>(cRZMemoryReport::kCountRva);
        *ctx.image.At<CountFromOne *>(cRZMemoryReport::kCountRva) = &walker;

        cRZString da("stale_text"), db("stale_text");
        origDump(&rep, &da, 1, 10, 3);
        rep.DumpCallstack(&db, 1, 10, 3);
        if (da.mString != db.mString) ctx.Fail("DumpCallstack differs: '%s' vs '%s'", da.mString.c_str(), db.mString.c_str());
    }

    *ctx.image.At<CountFromOne *>(cRZMemoryReport::kCountRva) = savedCount;
}

DIFF_TEST(cRZMemoryReport_WriteReport, 0xc69efd)
{
    gBase = reinterpret_cast<uintptr_t>(ctx.image.At<void>(0));
    shape::StandIn load(0x1bc8a7, &appbase::DbgHelpTable::Load, &StandLoad);
    HeapsVectorScope heaps(ctx);
    // Redirect original image's cRZOFStream to our verified cRZOFStream (the original image's CRT stdio table is not initialized).
    shape::CodePatch patchOfCtor(0x1b4dd2, const_cast<uint8_t *>(&cRZOFStream_ConstructorFromString));
    shape::CodePatch patchOfDtor(0x1b52d8, const_cast<uint8_t *>(&cRZOFStream_Destructor));
    shape::CodePatch patchOfFlush(0x1b5939, shape::OurVirtualBody<cRZOFStream>(&cRZOFStream::Flush));
    shape::StandIn standSec1(0xc6ae7d, &MemoryReportWriter::WriteHeapSummary, &StandWriteSection1);
    shape::StandIn standSec2(0xc6b4a7, &MemoryReportWriter::WriteMachineMemory, &StandWriteSection2);
    shape::StandIn standSec3(0xc6ba27, &MemoryReportWriter::WriteDetailedReports, &StandWriteSection3);

    auto origCopyFn = ctx.Original<cRZFileName *(__thiscall *)(void *, const cRZFileName *)>(0xc69761);
    auto origWriterCtor = ctx.Original<MemoryReportWriter *(__thiscall *)(void *)>(0xc6972c);
    auto origWriteReport = ctx.Original<void(__thiscall *)(void *, cRZFileName *, uint32_t,
                                                           const std::vector<cRZString> *, uint32_t, uint32_t, uint32_t,
                                                           bool, ExternalHeapEntry *, int32_t)>(0xc69efd);

    // 1. CopyFileName (0xc69761).
    {
        ++ctx.cases;
        cRZString srcPath(SandboxPathA(L"memrep_copy\\file.dat").c_str());
        cRZFileName src(srcPath);
        alignas(8) uint8_t dstA[sizeof(cRZFileName)], dstB[sizeof(cRZFileName)];
        origCopyFn(dstA, &src);
        cRZMemoryReportAdapters::CopyFileName(dstB, nullptr, &src);
        auto *fa = reinterpret_cast<cRZFileName *>(dstA);
        auto *fb = reinterpret_cast<cRZFileName *>(dstB);
        if (fa->mDrive.mString != fb->mDrive.mString || fa->mDir.mString != fb->mDir.mString ||
            fa->mName.mString != fb->mName.mString || fa->mExt.mString != fb->mExt.mString ||
            fa->mFull.mString != fb->mFull.mString) {
            ctx.Fail("CopyFileName differs");
        }
        fa->~cRZFileName();
        fb->~cRZFileName();
    }

    // 2. MemoryReportWriter ctor (0xc6972c).
    {
        ++ctx.cases;
        CountFromOne cnt;
        CountFromOne *savedCount = *ctx.image.At<CountFromOne *>(cRZMemoryReport::kCountRva);
        *ctx.image.At<CountFromOne *>(cRZMemoryReport::kCountRva) = &cnt;

        alignas(8) uint8_t wa[sizeof(MemoryReportWriter)], wb[sizeof(MemoryReportWriter)];
        std::memset(wa, 0x55, sizeof(wa));
        std::memset(wb, 0x55, sizeof(wb));
        origWriterCtor(wa);
        cRZMemoryReportAdapters::ConstructWriter(wb, nullptr);
        auto *a = reinterpret_cast<MemoryReportWriter *>(wa);
        auto *b = reinterpret_cast<MemoryReportWriter *>(wb);
        if (a->mReportIndex != b->mReportIndex || a->mReportIndex != 0 || a->mFormatter.mWalker != &cnt ||
            b->mFormatter.mWalker != &cnt || std::strcmp(a->mSeparator, b->mSeparator) != 0) {
            ctx.Fail("MemoryReportWriter ctor differs");
        }
        a->mFormatter.~SymbolFormatter();
        b->mFormatter.~SymbolFormatter();
        *ctx.image.At<CountFromOne *>(cRZMemoryReport::kCountRva) = savedCount;
    }

    // 3. WriteReport (0xc69efd -> 0xc6a1cf) inside difftest::SandboxPath.
    {
        CountFromOne cnt;
        CountFromOne *savedCount = *ctx.image.At<CountFromOne *>(cRZMemoryReport::kCountRva);
        cRZMemoryReport *savedRep = *ctx.image.At<cRZMemoryReport *>(cRZMemoryReport::kReportRva);
        int32_t *guardPtr = ctx.image.At<int32_t>(MemoryReportWriter::kInitGuardRva);
        MemoryReportWriter *writerPtr = ctx.image.At<MemoryReportWriter>(MemoryReportWriter::kStaticRva);
        const int32_t savedGuard = *guardPtr;
        uint8_t savedWriter[sizeof(MemoryReportWriter)];
        std::memcpy(savedWriter, writerPtr, sizeof(savedWriter));

        *ctx.image.At<CountFromOne *>(cRZMemoryReport::kCountRva) = &cnt;

        std::vector<std::string> log[2];
        std::string fileContents[2];
        uint32_t filterGens[2][3] = {};
        std::vector<std::string> finalFilters[2];

        for (int side = 0; side < 2; ++side) {
            ++ctx.cases;
            // Pre-initialize writer cleanly before each side so both sides start at mReportIndex == 0.
            ::new (writerPtr) MemoryReportWriter();
            *guardPtr = 1;
            gReportLog.clear();

            cRZMemoryReport rep;
            delete *ctx.image.At<CountFromOne *>(cRZMemoryReport::kCountRva);
            *ctx.image.At<CountFromOne *>(cRZMemoryReport::kCountRva) = &cnt;
            *ctx.image.At<cRZMemoryReport *>(cRZMemoryReport::kReportRva) = &rep;

            MemoryReportHeap heap(0, "heap", false, false, 8, nullptr);
            heap.mCurrent.mCurrentBytes = 1024;
            heap.mCurrent.mAllocCount = 5;
            heaps.mVec->clear();
            heaps.mVec->push_back(&heap);

            const std::wstring dirW = difftest::SandboxPath(side == 0 ? L"memrep_orig" : L"memrep_ours");
            CreateDirectoryW(dirW.c_str(), nullptr);
            const std::string dirStr = SandboxPathA(side == 0 ? L"memrep_orig\\" : L"memrep_ours\\");
            cRZString pathStr(dirStr.c_str());
            cRZFileName file(pathStr);

            std::vector<cRZString> emptyFilters;
            std::vector<cRZString> filters1;
            filters1.emplace_back("SimAntics");
            filters1.emplace_back("Audio");
            std::vector<cRZString> filtersSameDiffCase;
            filtersSameDiffCase.emplace_back("SIMANTICS");
            filtersSameDiffCase.emplace_back("audio");
            std::vector<cRZString> filters2;
            filters2.emplace_back("Render");

            auto callWrite = [&](const std::vector<cRZString> &flt) {
                if (side == 0) {
                    origWriteReport(&rep, &file, 0x3f, &flt, 16, 2, 50, true, nullptr, 0);
                } else {
                    rep.WriteReport(&file, 0x3f, &flt, 16, 2, 50, true, nullptr, 0);
                }
            };

            // Disabled -> early return.
            rep.mEnabled = 0;
            callWrite(emptyFilters);
            if (!gReportLog.empty()) ctx.Fail("side %d: disabled WriteReport should not run", side);

            // Re-entrant (mInReport == true) -> early return.
            rep.mEnabled = 1;
            rep.mInReport = true;
            callWrite(emptyFilters);
            if (!gReportLog.empty()) ctx.Fail("side %d: re-entrant WriteReport should not run", side);
            rep.mInReport = false;

            // Active calls: filters1 (gen 0->1), filtersSameDiffCase (stays 1), filters2 (1->2).
            callWrite(filters1);
            filterGens[side][0] = rep.mFilterGeneration;
            callWrite(filtersSameDiffCase);
            filterGens[side][1] = rep.mFilterGeneration;
            callWrite(filters2);
            filterGens[side][2] = rep.mFilterGeneration;

            for (const auto &s : rep.mFilterNames) finalFilters[side].push_back(s.mString);
            log[side] = gReportLog;

            const std::string outTxt =
                SandboxPathA(side == 0 ? L"memrep_orig\\MemoryReport1.txt" : L"memrep_ours\\MemoryReport1.txt");
            fileContents[side] = ReadWholeFile(outTxt);

            heaps.mVec->clear();
            writerPtr->mFormatter.~SymbolFormatter();
        }

        if (log[0] != log[1]) ctx.Fail("WriteReport call log differs");
        if (fileContents[0] != fileContents[1] || fileContents[0].empty()) ctx.Fail("WriteReport output file differs");
        if (filterGens[0][0] != filterGens[1][0] || filterGens[0][0] != 1 ||
            filterGens[0][1] != filterGens[1][1] || filterGens[0][1] != 1 ||
            filterGens[0][2] != filterGens[1][2] || filterGens[0][2] != 2) {
            ctx.Fail("WriteReport filterGeneration differs");
        }
        if (finalFilters[0] != finalFilters[1] || finalFilters[0].size() != 1 || finalFilters[0][0] != "render") {
            ctx.Fail("WriteReport final filters differ");
        }

        std::memcpy(writerPtr, savedWriter, sizeof(savedWriter));
        *guardPtr = savedGuard;
        *ctx.image.At<CountFromOne *>(cRZMemoryReport::kCountRva) = savedCount;
        *ctx.image.At<cRZMemoryReport *>(cRZMemoryReport::kReportRva) = savedRep;
    }
}

// =============================================================================
// Lane 261215r: complete cRZMemoryReport tail differential tests (38 RVAs)
// =============================================================================

namespace {

struct IatPatch {
    void **mSlot;
    void *mSaved;
    IatPatch(difftest::Context &ctx, uint32_t rva, const void *fn)
        : mSlot(ctx.image.At<void *>(rva)), mSaved(*mSlot)
    {
        *mSlot = const_cast<void *>(fn);
    }
    ~IatPatch() { *mSlot = mSaved; }
};

struct DbgHelpTableScope {
    appbase::DbgHelpTable *mTable;
    appbase::DbgHelpTable mSaved;
    explicit DbgHelpTableScope(difftest::Context &ctx) : mTable(ctx.image.At<appbase::DbgHelpTable>(appbase::DbgHelpTable::kGlobal))
    {
        std::memcpy(&mSaved, mTable, sizeof(mSaved));
        std::memset(mTable, 0, sizeof(*mTable));
    }
    ~DbgHelpTableScope() { std::memcpy(mTable, &mSaved, sizeof(mSaved)); }
};

std::vector<uint32_t> gScriptedStackPcs;
std::vector<uint32_t> gScriptedStackFrames;
size_t gWalkStep = 0;
std::vector<uint32_t> gWalkCallLog;

BOOL WINAPI FakeStackWalk(DWORD machineType, HANDLE process, HANDLE thread, LPSTACKFRAME frame, PVOID, PVOID,
                          PVOID fnAccess, PVOID modBase, PVOID)
{
    gWalkCallLog.push_back(machineType);
    gWalkCallLog.push_back(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(process)));
    gWalkCallLog.push_back(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(thread)));
    gWalkCallLog.push_back(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(fnAccess)));
    gWalkCallLog.push_back(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(modBase)));
    if (gWalkStep >= gScriptedStackPcs.size()) {
        return FALSE;
    }
    frame->AddrPC.Offset = gScriptedStackPcs[gWalkStep];
    frame->AddrFrame.Offset = gScriptedStackFrames[gWalkStep];
    ++gWalkStep;
    return TRUE;
}

HANDLE WINAPI FakeGetCurrentThread() { return reinterpret_cast<HANDLE>(0x55aa); }

std::vector<DWORD> gSymOptionsLog;
DWORD WINAPI FakeSymSetOptions(DWORD opt)
{
    gSymOptionsLog.push_back(opt);
    return opt;
}

std::vector<std::pair<std::string, uint32_t>> gFakeModules;
void __cdecl StandLoadSymbolModules(void *, uint32_t, std::vector<appbase::ModuleInfo> *modules)
{
    modules->clear();
    for (const auto &entry : gFakeModules) {
        appbase::ModuleInfo info;
        info.name.FromChar(entry.first.c_str());
        info.size = entry.second;
        modules->push_back(info);
    }
}

BOOL gFakeSymOk = FALSE;
std::string gFakeRawSym;
BOOL gFakeUndecOk = FALSE;
std::string gFakeUndecSym;
BOOL gFakeLineOk = FALSE;
std::string gFakeLineFile;
DWORD gFakeLineNum = 0;

BOOL WINAPI FakeSymGetSymFromAddr(HANDLE, DWORD, PDWORD disp, PIMAGEHLP_SYMBOL sym)
{
    if (!gFakeSymOk) return FALSE;
    if (disp) *disp = 0;
    std::snprintf(sym->Name, sym->MaxNameLength, "%s", gFakeRawSym.c_str());
    return TRUE;
}

DWORD WINAPI FakeUnDecorate(PCSTR, PSTR out, DWORD maxLen, DWORD)
{
    if (!gFakeUndecOk) return 0;
    std::snprintf(out, maxLen, "%s", gFakeUndecSym.c_str());
    return static_cast<DWORD>(std::strlen(out));
}

BOOL WINAPI FakeSymGetLineFromAddr(HANDLE, DWORD, PDWORD disp, PIMAGEHLP_LINE line)
{
    if (!gFakeLineOk) return FALSE;
    if (disp) *disp = 0;
    line->LineNumber = gFakeLineNum;
    line->FileName = const_cast<CHAR *>(gFakeLineFile.c_str());
    return TRUE;
}

uint32_t __cdecl StandFindModuleOfAddress(const void *addr, cIGZString *name, uint32_t *section, uint32_t *offset)
{
    name->FromChar("FakeMod.dll");
    *section = 2;
    *offset = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(addr)) & 0xffffu;
    return 1;
}

uint8_t __cdecl StandLoadSymbolModulesOnce() { return 1; }

std::vector<std::string> gFakeSourceLines;
uint32_t __cdecl StandReadFileLine(const char *, int32_t lineIdx, cRZString *out)
{
    out->mString.clear();
    if (lineIdx < 0 || static_cast<size_t>(lineIdx) >= gFakeSourceLines.size()) return 0;
    out->FromChar(gFakeSourceLines[static_cast<size_t>(lineIdx)].c_str());
    return 1;
}

void WINAPI FakeGlobalMemoryStatus(LPMEMORYSTATUS status)
{
    std::memset(status, 0, sizeof(*status));
    status->dwLength = sizeof(*status);
    status->dwTotalPhys = 512u * 1024u * 1024u;
    status->dwAvailPhys = 128u * 1024u * 1024u;
}

uint32_t gFakePeakPagefile = 0;
uint32_t gFakePageFaults = 0;
uint32_t gFakeWorkingSet = 0;
uint32_t gFakePeakWorkingSet = 0;

uint32_t __fastcall StandPeakPagefile(rz::cRZProcessMemoryInfo *, void *) { return gFakePeakPagefile; }
uint32_t __fastcall StandPageFaults(rz::cRZProcessMemoryInfo *, void *) { return gFakePageFaults; }
uint32_t __fastcall StandWorkingSet(rz::cRZProcessMemoryInfo *, void *) { return gFakeWorkingSet; }
uint32_t __fastcall StandPeakWorkingSet(rz::cRZProcessMemoryInfo *, void *) { return gFakePeakWorkingSet; }

struct FakeObjectDumper : MemoryReportObjectDumper {
    int mCalls = 0;
    void DumpObjects() override { ++mCalls; }
};

void __stdcall StandCollectModuleSizes(bool deferLoad, std::vector<ModuleSummary> *out)
{
    out->clear();
    for (const auto &entry : gFakeModules) {
        ModuleSummary ms;
        ms.mName.FromChar(entry.first.c_str());
        ms.mSize = entry.second + (deferLoad ? 0u : 1u);
        out->push_back(ms);
    }
}

} // namespace

// 0x1bc789 (WalkStackFrames), 0x1bc1fc (CaptureCurrentStack), 0x1bbf88 (CollectModuleSizes)
DIFF_TEST(cRZMemoryReport_WalkAndCollect, 0x1bc789)
{
    gBase = reinterpret_cast<uintptr_t>(ctx.image.At<void>(0));
    DbgHelpTableScope dbg(ctx);
    shape::StandIn load(0x1bc8a7, &appbase::DbgHelpTable::Load, &StandLoad);
    shape::StandIn loadMods(0x1bb026, &appbase::LoadSymbolModules, &StandLoadSymbolModules);
    IatPatch patchThread(ctx, 0xd9a190, reinterpret_cast<const void *>(&FakeGetCurrentThread));

    auto origWalk = ctx.Original<void(__thiscall *)(CountFromOne *, CONTEXT *, uint32_t *, uint32_t *, void *, void *)>(0x1bc789);
    auto origCapture = ctx.Original<uint32_t(__thiscall *)(CountFromOne *, uint32_t *, uint32_t)>(0x1bc1fc);
    auto origCollect = ctx.Original<void(__stdcall *)(bool, std::vector<ModuleSummary> *)>(0x1bbf88);

    CountFromOne walker;
    dbg.mTable->process = reinterpret_cast<void *>(0x1234);
    dbg.mTable->processId = 77;
    dbg.mTable->symFunctionTableAccess = reinterpret_cast<void *>(0x2222);
    dbg.mTable->symGetModuleBase = reinterpret_cast<void *>(0x3333);
    dbg.mTable->symSetOptions = reinterpret_cast<void *>(&FakeSymSetOptions);

    // 1. WalkStackFrames (0x1bc789): null stackWalk, zero count, normal frames, zero AddrFrame stop, maxCount cap.
    for (int mode = 0; mode < 5; ++mode) {
        ++ctx.cases;
        dbg.mTable->stackWalk = (mode == 0) ? nullptr : reinterpret_cast<void *>(&FakeStackWalk);
        if (mode == 1) {
            gScriptedStackPcs = {0x1000, 0x2000};
            gScriptedStackFrames = {0x10, 0x20};
        } else if (mode == 2) {
            gScriptedStackPcs = {0x1000, 0x2000, 0x3000, 0x4000};
            gScriptedStackFrames = {0x10, 0x20, 0x30, 0x40};
        } else if (mode == 3) {
            gScriptedStackPcs = {0x1000, 0x2000, 0x3000};
            gScriptedStackFrames = {0x10, 0x20, 0x0}; // stops before 0x3000
        } else {
            gScriptedStackPcs = {0x1000, 0x2000, 0x3000, 0x4000, 0x5000};
            gScriptedStackFrames = {0x10, 0x20, 0x30, 0x40, 0x50};
        }

        CONTEXT c{};
        c.Eip = 0xaaaa;
        c.Ebp = 0xbbbb;
        c.Esp = 0xcccc;
        uint32_t framesA[8] = {}, framesB[8] = {};
        uint32_t countA = (mode == 1) ? 0u : (mode == 4 ? 2u : 8u);
        uint32_t countB = countA;

        gWalkStep = 0;
        gWalkCallLog.clear();
        origWalk(&walker, &c, framesA, &countA, dbg.mTable->process, reinterpret_cast<void *>(0x99));
        auto logA = gWalkCallLog;

        gWalkStep = 0;
        gWalkCallLog.clear();
        walker.WalkStackFrames(&c, framesB, &countB, dbg.mTable->process, reinterpret_cast<void *>(0x99));
        if (countA != countB || logA != gWalkCallLog || std::memcmp(framesA, framesB, sizeof(framesA)) != 0) {
            ctx.Fail("WalkStackFrames mode %d differs (%u vs %u)", mode, countA, countB);
        }
    }

    // 2. CaptureCurrentStack (0x1bc1fc): Load fails (returns 0) and Load succeeds.
    dbg.mTable->stackWalk = reinterpret_cast<void *>(&FakeStackWalk);
    gScriptedStackPcs = {0x100, 0x200, 0x300, 0x400};
    gScriptedStackFrames = {0x10, 0x20, 0x30, 0x40};
    for (uint32_t loadOk : {0u, 1u}) {
        ++ctx.cases;
        gLoadAnswer = loadOk;
        uint32_t fa[8] = {}, fb[8] = {};
        gWalkStep = 0;
        const uint32_t ra = origCapture(&walker, fa, 8);
        gWalkStep = 0;
        const uint32_t rb = walker.CaptureCurrentStack(fb, 8);
        if (ra != rb || std::memcmp(fa, fb, sizeof(fa)) != 0) {
            ctx.Fail("CaptureCurrentStack loadOk=%u differs (%u vs %u)", loadOk, ra, rb);
        }
    }

    // 3. CollectModuleSizes (0x1bbf88): deferLoad false and true, 0 and 3 modules.
    gLoadAnswer = 1;
    for (bool defer : {false, true}) {
        for (int nMods : {0, 3}) {
            ++ctx.cases;
            gFakeModules.clear();
            for (int i = 0; i < nMods; ++i) {
                gFakeModules.emplace_back("mod" + std::to_string(i) + ".dll", 0x10000u * static_cast<uint32_t>(i + 1));
            }
            std::vector<ModuleSummary> oa, ob;
            gSymOptionsLog.clear();
            origCollect(defer, &oa);
            auto optA = gSymOptionsLog;
            gSymOptionsLog.clear();
            CollectModuleSizes(defer, &ob);
            if (optA != gSymOptionsLog || oa.size() != ob.size()) {
                ctx.Fail("CollectModuleSizes(%d, %d) differs", defer, nMods);
            }
            for (size_t i = 0; i < oa.size(); ++i) {
                if (oa[i].mName.mString != ob[i].mName.mString || oa[i].mSize != ob[i].mSize) {
                    ctx.Fail("CollectModuleSizes(%d, %d) item %zu differs", defer, nMods, i);
                }
            }
        }
    }
}

// 0x1bacbd (FormatAddress), 0xc69a5b (FormatSingleFrame), 0xc6a343 (FormatStackBlocks)
DIFF_TEST(cRZMemoryReport_FormatAddress, 0x1bacbd)
{
    DbgHelpTableScope dbg(ctx);
    shape::StandIn standLoadOnce(0x1bcf4a, &appbase::LoadSymbolModulesOnce, &StandLoadSymbolModulesOnce);
    shape::StandIn standFindMod(0x1bbe01, &appbase::FindModuleOfAddress, &StandFindModuleOfAddress);
    shape::StandIn standReadLine(0x1bbd40, &appbase::ReadFileLine, &StandReadFileLine);

    auto origFmtAddr = ctx.Original<void(__thiscall *)(CountFromOne *, cRZString *, const uint32_t *, uint32_t)>(0x1bacbd);
    auto origSingle = ctx.Original<void(__thiscall *)(SymbolFormatter *, const uint32_t *, uint32_t)>(0xc69a5b);
    auto origBlocks = ctx.Original<void(__thiscall *)(SymbolFormatter *, const uint32_t *, uint32_t, uint32_t, bool)>(0xc6a343);

    // Pre-initialize the original's static symbol cache (0x10cb07c / guard 0x10cb084) so original 0x1bacbd skips
    // _Init_thread_header / atexit on the uninitialized CRT table.
    auto *origCacheMap = ctx.image.At<std::map<uint32_t, cRZString>>(0x10cb07c);
    auto *origCacheGuard = ctx.image.At<int32_t>(0x10cb084);
    uint8_t savedCacheMap[sizeof(std::map<uint32_t, cRZString>)];
    const int32_t savedCacheGuard = *origCacheGuard;
    std::memcpy(savedCacheMap, origCacheMap, sizeof(savedCacheMap));
    ::new (origCacheMap) std::map<uint32_t, cRZString>();
    *origCacheGuard = static_cast<int32_t>(0x80000000u);

    dbg.mTable->process = reinterpret_cast<void *>(0x4321);
    dbg.mTable->symGetSymFromAddr = reinterpret_cast<void *>(&FakeSymGetSymFromAddr);
    dbg.mTable->unDecorateSymbolName = reinterpret_cast<void *>(&FakeUnDecorate);
    dbg.mTable->symGetLineFromAddr = reinterpret_cast<void *>(&FakeSymGetLineFromAddr);

    // Distinct addresses so static cache doesn't collide across sub-cases.
    uint32_t nextAddr = 0x40010000u;
    struct Case {
        bool symOk;
        bool hasUndecFn;
        bool undecOk;
        bool lineOk;
        uint32_t walkerVal;
        uint32_t incSrc;
        DWORD lineNum;
    };
    const Case cases[] = {
        {false, true, false, false, 1, 0, 0},   // SymGetSymFromAddr fails -> FindModuleOfAddress
        {true, false, false, false, 1, 0, 0},   // no undec fn, SymGetLineFromAddr fails
        {true, true, false, true, 1, 0, 42},    // undec fails, full path
        {true, true, true, true, 0, 0, 15},     // undec succeeds, short filename via FileNameOf
        {true, true, true, true, 1, 1, 4},      // includeSource=1, skips "}" and "{" to find real line
        {true, true, true, true, 1, 1, 2},      // includeSource=1, only empty/"{" -> no source appended
    };
    gFakeRawSym = "?RawSym@@YAXXZ";
    gFakeUndecSym = "void RawSym(void)";
    gFakeLineFile = "C:\\src\\foo\\bar.cpp";
    gFakeSourceLines = {"   ", "{", "  int x = 1;  ", " } "};

    for (const Case &tc : cases) {
        ++ctx.cases;
        const uint32_t addr = nextAddr++;
        gFakeSymOk = tc.symOk ? TRUE : FALSE;
        dbg.mTable->unDecorateSymbolName = tc.hasUndecFn ? reinterpret_cast<void *>(&FakeUnDecorate) : nullptr;
        gFakeUndecOk = tc.undecOk ? TRUE : FALSE;
        gFakeLineOk = tc.lineOk ? TRUE : FALSE;
        gFakeLineNum = tc.lineNum;

        CountFromOne walker;
        walker.value = tc.walkerVal;
        cRZString oa, ob;
        origFmtAddr(&walker, &oa, &addr, tc.incSrc);
        walker.FormatAddress(&ob, &addr, tc.incSrc);
        if (oa.mString != ob.mString) {
            ctx.Fail("FormatAddress addr=0x%x differs: '%s' vs '%s'", addr, oa.mString.c_str(), ob.mString.c_str());
        }
        // Second call hits the cache on both sides.
        cRZString oa2, ob2;
        origFmtAddr(&walker, &oa2, &addr, tc.incSrc);
        walker.FormatAddress(&ob2, &addr, tc.incSrc);
        if (oa2.mString != ob2.mString || oa2.mString != oa.mString) {
            ctx.Fail("FormatAddress cache hit addr=0x%x differs", addr);
        }
    }

    origCacheMap->~map();
    std::memcpy(origCacheMap, savedCacheMap, sizeof(savedCacheMap));
    *origCacheGuard = savedCacheGuard;

    // FormatSingleFrame (0xc69a5b) and FormatStackBlocks (0xc6a343) with FormatAddress stood in.
    {
        auto standFmt = [](CountFromOne *, void *, cRZString *out, const uint32_t *frame, uint32_t incSrc) {
            char buf[128];
            if (incSrc) {
                std::snprintf(buf, sizeof(buf), "file.cpp(%u): Sym_%x\n  code_%u();", *frame & 0xffu, *frame, *frame);
            } else {
                std::snprintf(buf, sizeof(buf), "file.cpp(%u): Sym_%x", *frame & 0xffu, *frame);
            }
            out->FromChar(buf);
        };
        void(__fastcall *fn)(CountFromOne *, void *, cRZString *, const uint32_t *, uint32_t) = standFmt;
        shape::StandIn standAddr(0x1bacbd, &CountFromOne::FormatAddress, fn);

        CountFromOne walker;
        SymbolFormatter fa(&walker), fb(&walker);
        const uint32_t frames[] = {0x1101u, 0x2202u, 0x3303u};
        for (uint32_t incSrc : {0u, 1u}) {
            ++ctx.cases;
            origSingle(&fa, &frames[0], incSrc);
            fb.FormatSingleFrame(&frames[0], incSrc);
            for (int k = 0; k < 4; ++k) {
                if (fa.mScratch[k].mString != fb.mScratch[k].mString) {
                    ctx.Fail("FormatSingleFrame(inc=%u) scratch[%d] differs: '%s' vs '%s'", incSrc, k,
                             fa.mScratch[k].mString.c_str(), fb.mScratch[k].mString.c_str());
                }
            }
            for (bool numbered : {false, true}) {
                ++ctx.cases;
                origBlocks(&fa, frames, 3, incSrc, numbered);
                fb.FormatStackBlocks(frames, 3, incSrc, numbered);
                for (int k = 0; k < 8; ++k) {
                    if (fa.mScratch[k].mString != fb.mScratch[k].mString) {
                        ctx.Fail("FormatStackBlocks(inc=%u, num=%d) scratch[%d] differs", incSrc, numbered, k);
                    }
                }
            }
        }
    }
}

// 0xc69dc0, 0xc69df1, 0xc69e25, 0xc69b5c, 0xc6a541, 0xc6ac0f, 0xc695d5, 0xc6aa50, 0xc6be6d, 0xc6c108, 0xc69587, 0xc69a41
DIFF_TEST(cRZMemoryReport_FormatHelpers, 0xc69dc0)
{
    auto origS32 = ctx.Original<void(__thiscall *)(MemoryReportWriter *, char *, size_t, int32_t)>(0xc69dc0);
    auto origS64 = ctx.Original<void(__thiscall *)(MemoryReportWriter *, char *, size_t, int64_t)>(0xc69df1);
    auto origU32 = ctx.Original<void(__thiscall *)(MemoryReportWriter *, char *, size_t, int32_t)>(0xc69e25);
    auto origPct = ctx.Original<int32_t(__stdcall *)(int64_t, int64_t)>(0xc69b5c);
    auto origOver = ctx.Original<int32_t(__thiscall *)(MemoryReportWriter *)>(0xc6a541);
    auto origHeapRec = ctx.Original<void(__thiscall *)(HeapStats *, int32_t, uint32_t)>(0xc6ac0f);
    auto origCsCtor = ctx.Original<CallstackStats *(__thiscall *)(void *)>(0xc695d5);
    auto origCsRec = ctx.Original<void(__thiscall *)(CallstackStats *, int32_t, uint32_t)>(0xc6aa50);
    auto origCsAcc = ctx.Original<void(__thiscall *)(CallstackStats *, const CallstackStats *)>(0xc6be6d);
    auto origCsFmt = ctx.Original<void(__thiscall *)(const CallstackStats *, cIGZString *)>(0xc6c108);
    auto origRecCtor = ctx.Original<CallstackRecord *(__thiscall *)(void *)>(0xc69587);
    auto origPush = ctx.Original<void(__thiscall *)(CapturedStack *, const uint32_t *)>(0xc69a41);

    CountFromOne cnt;
    CountFromOne *savedCount = *ctx.image.At<CountFromOne *>(cRZMemoryReport::kCountRva);
    *ctx.image.At<CountFromOne *>(cRZMemoryReport::kCountRva) = &cnt;
    MemoryReportWriter w;
    *ctx.image.At<CountFromOne *>(cRZMemoryReport::kCountRva) = savedCount;

    // Megabyte formatters.
    for (int32_t v : {0, 1024, -2048, 1048576, -5242880, 0x7fffffff}) {
        ++ctx.cases;
        char a[80] = {}, b[80] = {};
        origS32(&w, a, sizeof(a), v);
        w.FormatSignedMegabytes32(b, sizeof(b), v);
        if (std::strcmp(a, b) != 0) ctx.Fail("FormatSignedMegabytes32(%d): '%s' vs '%s'", v, a, b);

        origU32(&w, a, sizeof(a), v);
        w.FormatUnsignedMegabytes32(b, sizeof(b), v);
        if (std::strcmp(a, b) != 0) ctx.Fail("FormatUnsignedMegabytes32(%d): '%s' vs '%s'", v, a, b);
    }
    for (int64_t v : {0ll, 1048576ll, -1048576ll, 0x100000000ll, -0x200000000ll}) {
        ++ctx.cases;
        char a[80] = {}, b[80] = {};
        origS64(&w, a, sizeof(a), v);
        w.FormatSignedMegabytes64(b, sizeof(b), v);
        if (std::strcmp(a, b) != 0) ctx.Fail("FormatSignedMegabytes64(%lld): '%s' vs '%s'", v, a, b);
    }

    // ComputePercent (0xc69b5c).
    const std::pair<int64_t, int64_t> pctCases[] = {{0, 0}, {50, 0}, {25, 100}, {-25, 100}, {0x100000000ll, 0x400000000ll}};
    for (const auto &p : pctCases) {
        ++ctx.cases;
        if (origPct(p.first, p.second) != ComputePercent(p.first, p.second)) {
            ctx.Fail("ComputePercent(%lld, %lld) differs", p.first, p.second);
        }
    }

    // TotalTrackerOverheadBytes (0xc6a541).
    {
        HeapsVectorScope heaps(ctx);
        ++ctx.cases;
        if (origOver(&w) != w.TotalTrackerOverheadBytes()) ctx.Fail("TotalTrackerOverheadBytes empty differs");
        MemoryReportHeap h1(0, "h1", true, false, 8, nullptr);
        CallstackRecord r1;
        h1.mCallstacks.push_back(r1);
        h1.mCallstacks.push_back(r1);
        h1.mAllocMap[1] = &h1.mCallstacks.front();
        h1.mCallstackMap[&h1.mCallstacks.front().mStack] = &h1.mCallstacks.front();
        heaps.mVec->push_back(&h1);
        ++ctx.cases;
        if (origOver(&w) != w.TotalTrackerOverheadBytes()) ctx.Fail("TotalTrackerOverheadBytes non-empty differs");
    }

    // HeapStats::RecordAlloc (0xc6ac0f), CallstackStats ctor/RecordAlloc/Accumulate/FormatSummary, CallstackRecord ctor, PushFrame.
    {
        ++ctx.cases;
        HeapStats ha{}, hb{};
        ha.mPeakBytes = 100;
        hb = ha;
        for (auto [peak, sz] : std::vector<std::pair<int32_t, uint32_t>>{{50, 64}, {200, 128}, {150, 0xfffffff0u}}) {
            origHeapRec(&ha, peak, sz);
            hb.RecordAlloc(peak, sz);
        }
        if (std::memcmp(&ha, &hb, sizeof(HeapStats)) != 0) ctx.Fail("HeapStats::RecordAlloc differs");

        ++ctx.cases;
        alignas(8) uint8_t ca[sizeof(CallstackStats)], cb[sizeof(CallstackStats)];
        std::memset(ca, 0xaa, sizeof(ca));
        std::memset(cb, 0xaa, sizeof(cb));
        origCsCtor(ca);
        cRZMemoryReportAdapters::ConstructCallstackStats(cb, nullptr);
        if (std::memcmp(ca, cb, sizeof(CallstackStats)) != 0) ctx.Fail("CallstackStats ctor differs");

        auto *sa = reinterpret_cast<CallstackStats *>(ca);
        auto *sb = reinterpret_cast<CallstackStats *>(cb);
        for (auto [id, sz] : std::vector<std::pair<int32_t, uint32_t>>{{10, 500}, {5, 100}, {25, 1200}}) {
            origCsRec(sa, id, sz);
            sb->RecordAlloc(id, sz);
        }
        if (std::memcmp(sa, sb, sizeof(CallstackStats)) != 0) ctx.Fail("CallstackStats::RecordAlloc differs");

        CallstackStats other;
        other.mFreeCount = 2;
        other.mAllocCount = 7;
        other.mTotalAllocBytes = 9000;
        other.mCurrentBytes = 300;
        other.mMinBytes = 50;
        other.mMaxBytes = 2000;
        origCsAcc(sa, &other);
        sb->Accumulate(&other);
        if (std::memcmp(sa, sb, sizeof(CallstackStats)) != 0) ctx.Fail("CallstackStats::Accumulate differs");

        cRZString oa, ob;
        origCsFmt(sa, &oa);
        sb->FormatSummary(&ob);
        if (oa.mString != ob.mString) ctx.Fail("CallstackStats::FormatSummary differs: '%s' vs '%s'", oa.mString.c_str(), ob.mString.c_str());

        ++ctx.cases;
        alignas(8) uint8_t ra[sizeof(CallstackRecord)], rb[sizeof(CallstackRecord)];
        std::memset(ra, 0x55, sizeof(ra));
        std::memset(rb, 0x55, sizeof(rb));
        origRecCtor(ra);
        cRZMemoryReportAdapters::ConstructCallstackRecord(rb, nullptr);
        if (std::memcmp(ra, rb, sizeof(CallstackRecord)) != 0) ctx.Fail("CallstackRecord ctor differs");

        ++ctx.cases;
        CapturedStack pfa{}, pfb{};
        for (uint32_t i = 0; i < 52; ++i) {
            const uint32_t f = 0x1000u + i;
            origPush(&pfa, &f);
            pfb.PushFrame(&f);
        }
        if (pfa.mFrameCount != pfb.mFrameCount || std::memcmp(pfa.mFrames, pfb.mFrames, sizeof(pfa.mFrames)) != 0) {
            ctx.Fail("CapturedStack::PushFrame differs");
        }
    }
}

// 0xc695a4, 0xc69974, 0xc69cac, 0xc695f8, 0xc6981b, 0xc6aa8c, 0xc6ac2e, 0xc6a4e5, 0xc6bfa5, 0xc69b87, 0xc6a852
DIFF_TEST(cRZMemoryReport_CacheAndHeapTracking, 0xc695f8)
{
    shape::StandIn standWalk(0x1bc1fc, &CountFromOne::CaptureCurrentStack, &StandWalkStack);

    auto origCacheCtor = ctx.Original<CallstackCache *(__thiscall *)(void *, uint32_t)>(0xc695a4);
    auto origCacheIns = ctx.Original<void(__thiscall *)(CallstackCache *, const CapturedStack *, CallstackRecord *)>(0xc69974);
    auto origCacheFind = ctx.Original<CallstackRecord *(__thiscall *)(const CallstackCache *, const CapturedStack *)>(0xc69cac);
    auto origHeapCtor = ctx.Original<MemoryReportHeap *(__thiscall *)(void *, uint32_t, const char *, bool, bool, uint32_t, MemoryReportObjectDumper *)>(0xc695f8);
    auto origHeapDtor = ctx.Original<void(__thiscall *)(MemoryReportHeap *)>(0xc6981b);
    auto origHeapAlloc = ctx.Original<void(__thiscall *)(MemoryReportHeap *, void *, uint32_t, CountFromOne *)>(0xc6aa8c);
    auto origHeapFree = ctx.Original<void(__thiscall *)(MemoryReportHeap *, void *, uint32_t)>(0xc6ac2e);
    auto origCollect = ctx.Original<void(__thiscall *)(MemoryReportHeap *, CallstackList *)>(0xc6a4e5);
    auto origSort = ctx.Original<void(__thiscall *)(MemoryReportHeap *, CallstackList *, uint32_t)>(0xc6bfa5);
    auto origFilterFrames = ctx.Original<void(__stdcall *)(const CapturedStack *, SymbolFormatter *, const std::vector<cRZString> *, CapturedStack *, bool)>(0xc69b87);
    auto origFilterHeap = ctx.Original<void(__thiscall *)(MemoryReportHeap *, CallstackList *, SymbolFormatter *, const std::vector<cRZString> *, bool)>(0xc6a852);

    // 1. CallstackCache ctor (0xc695a4), Insert (0xc69974), Find (0xc69cac).
    {
        ++ctx.cases;
        alignas(8) uint8_t ca[sizeof(CallstackCache)], cb[sizeof(CallstackCache)];
        std::memset(ca, 0xaa, sizeof(ca));
        std::memset(cb, 0xaa, sizeof(cb));
        origCacheCtor(ca, 4);
        cRZMemoryReportAdapters::ConstructCallstackCache(cb, nullptr, 4);
        auto *a = reinterpret_cast<CallstackCache *>(ca);
        auto *b = reinterpret_cast<CallstackCache *>(cb);
        if (a->mCount != b->mCount || b->mCount != 0 || a->mEntries.size() != b->mEntries.size() ||
            b->mEntries.size() != 4 || (a->mCursor - a->mEntries.data()) != (b->mCursor - b->mEntries.data())) {
            ctx.Fail("CallstackCache ctor state differs");
        }

        CapturedStack stacks[6]{};
        CallstackRecord recs[6]{};
        for (int i = 0; i < 6; ++i) {
            stacks[i].mFrameCount = static_cast<uint8_t>(1 + (i % 3));
            for (uint8_t j = 0; j < stacks[i].mFrameCount; ++j) {
                stacks[i].mFrames[j] = static_cast<uint32_t>((i + 1) * 0x100 + j * 4);
            }
        }
        // Empty find & null find.
        if (origCacheFind(a, nullptr) != b->Find(nullptr) || origCacheFind(a, &stacks[0]) != b->Find(&stacks[0])) {
            ctx.Fail("CallstackCache empty Find differs");
        }
        // Insert 6 items into capacity-4 ring (triggers wrap-around and duplicate skip).
        for (int idx : {0, 0, 1, 2, 3, 4, 5}) {
            origCacheIns(a, &stacks[idx], &recs[idx]);
            b->Insert(&stacks[idx], &recs[idx]);
            for (int q = 0; q < 6; ++q) {
                if (origCacheFind(a, &stacks[q]) != b->Find(&stacks[q])) {
                    ctx.Fail("CallstackCache Find after insert %d query %d differs", idx, q);
                }
            }
        }
        a->~CallstackCache();
        b->~CallstackCache();
    }

    // 2. MemoryReportHeap ctor/dtor/RecordAlloc/RecordFree/CollectCallstacks/SortCallstacks.
    {
        ++ctx.cases;
        CountFromOne walker;
        alignas(8) uint8_t ha[sizeof(MemoryReportHeap)], hb[sizeof(MemoryReportHeap)];
        std::memset(ha, 0, sizeof(ha));
        std::memset(hb, 0, sizeof(hb));
        origHeapCtor(ha, 3, "SimHeap", true, true, 16, nullptr);
        cRZMemoryReportAdapters::ConstructHeap(hb, nullptr, 3, "SimHeap", true, true, 16, nullptr);
        auto *a = reinterpret_cast<MemoryReportHeap *>(ha);
        auto *b = reinterpret_cast<MemoryReportHeap *>(hb);

        // 10 frames so skipFrames=8 leaves 2 frames.
        gFakeWalkFrames = {1, 2, 3, 4, 5, 6, 7, 8, 0x1000, 0x2000};
        origHeapAlloc(a, reinterpret_cast<void *>(0x100), 256, &walker);
        b->RecordAlloc(reinterpret_cast<void *>(0x100), 256, &walker);
        // Same stack -> cache hit.
        origHeapAlloc(a, reinterpret_cast<void *>(0x200), 512, &walker);
        b->RecordAlloc(reinterpret_cast<void *>(0x200), 512, &walker);
        // Different stack -> new record (rec 2).
        gFakeWalkFrames = {1, 2, 3, 4, 5, 6, 7, 8, 0x3000, 0x4000};
        origHeapAlloc(a, reinterpret_cast<void *>(0x300), 128, &walker);
        b->RecordAlloc(reinterpret_cast<void *>(0x300), 128, &walker);
        // Third stack -> large total alloc bytes but 0 current bytes so CAB and TAB sort orders disagree.
        gFakeWalkFrames = {1, 2, 3, 4, 5, 6, 7, 8, 0x5000, 0x6000};
        origHeapAlloc(a, reinterpret_cast<void *>(0x500), 2048, &walker);
        b->RecordAlloc(reinterpret_cast<void *>(0x500), 2048, &walker);
        origHeapFree(a, reinterpret_cast<void *>(0x500), 2048);
        b->RecordFree(reinterpret_cast<void *>(0x500), 2048);

        // Free tracked & untracked pointers.
        origHeapFree(a, reinterpret_cast<void *>(0x200), 512);
        b->RecordFree(reinterpret_cast<void *>(0x200), 512);
        origHeapFree(a, reinterpret_cast<void *>(0x9999), 64);
        b->RecordFree(reinterpret_cast<void *>(0x9999), 64);

        if (std::memcmp(&a->mCurrent, &b->mCurrent, sizeof(HeapStats)) != 0 ||
            a->mCallstacks.size() != b->mCallstacks.size() || a->mAllocMap.size() != b->mAllocMap.size()) {
            ctx.Fail("MemoryReportHeap RecordAlloc/RecordFree differs");
        }

        // Snapshot delta so all 6 sort modes have distinct orderings.
        a->UpdateSnapshot(false);
        b->UpdateSnapshot(false);
        gFakeWalkFrames = {1, 2, 3, 4, 5, 6, 7, 8, 0x3000, 0x4000};
        origHeapAlloc(a, reinterpret_cast<void *>(0x400), 1024, &walker);
        b->RecordAlloc(reinterpret_cast<void *>(0x400), 1024, &walker);
        gFakeWalkFrames = {1, 2, 3, 4, 5, 6, 7, 8, 0x5000, 0x6000};
        origHeapAlloc(a, reinterpret_cast<void *>(0x600), 64, &walker);
        b->RecordAlloc(reinterpret_cast<void *>(0x600), 64, &walker);
        origHeapFree(a, reinterpret_cast<void *>(0x600), 64);
        b->RecordFree(reinterpret_cast<void *>(0x600), 64);
        origHeapAlloc(a, reinterpret_cast<void *>(0x700), 32, &walker);
        b->RecordAlloc(reinterpret_cast<void *>(0x700), 32, &walker);
        origHeapFree(a, reinterpret_cast<void *>(0x700), 32);
        b->RecordFree(reinterpret_cast<void *>(0x700), 32);
        a->UpdateSnapshot(true);
        b->UpdateSnapshot(true);

        CallstackList la, lb;
        origCollect(a, &la);
        b->CollectCallstacks(&lb);
        if (la.size() != lb.size() || la.size() != 3) ctx.Fail("CollectCallstacks size differs");

        for (uint32_t mode : {1u, 2u, 4u, 8u, 0x10u, 0x20u, 0x99u}) {
            ++ctx.cases;
            origSort(a, &la, mode);
            b->SortCallstacks(&lb, mode);
            for (size_t i = 0; i < la.size(); ++i) {
                if (la[i]->mCurrent.mId != lb[i]->mCurrent.mId) {
                    ctx.Fail("SortCallstacks mode 0x%x item %zu differs", mode, i);
                }
            }
        }

        // 3. FilterCallstackFrames (0xc69b87) and MemoryReportHeap::FilterCallstacks (0xc6a852).
        auto standFmt = [](CountFromOne *, void *, cRZString *out, const uint32_t *frame, uint32_t) {
            char buf[64];
            if ((*frame & ~1u) == 0x1000u || (*frame & ~1u) == 0x3000u) {
                std::snprintf(buf, sizeof(buf), "a.cpp(1): DropMe_%x", *frame);
            } else {
                std::snprintf(buf, sizeof(buf), "a.cpp(2): KeepMe_%x", *frame);
            }
            out->FromChar(buf);
        };
        void(__fastcall *fn)(CountFromOne *, void *, cRZString *, const uint32_t *, uint32_t) = standFmt;
        shape::StandIn standAddr(0x1bacbd, &CountFromOne::FormatAddress, fn);

        SymbolFormatter fmt(&walker);
        std::vector<cRZString> emptyFilters;
        std::vector<cRZString> filters;
        filters.emplace_back("*dropme*");

        CapturedStack inS = a->mCallstacks.front().mStack;
        CapturedStack outA{}, outB{};
        origFilterFrames(&inS, &fmt, &emptyFilters, &outA, false);
        FilterCallstackFrames(&inS, &fmt, &emptyFilters, &outB, false);
        if (std::memcmp(&outA, &outB, sizeof(CapturedStack)) != 0) ctx.Fail("FilterCallstackFrames(empty) differs");

        origFilterFrames(&inS, &fmt, &filters, &outA, false);
        FilterCallstackFrames(&inS, &fmt, &filters, &outB, false);
        if (std::memcmp(&outA, &outB, sizeof(CapturedStack)) != 0 || outB.mFrameCount != 1) {
            ctx.Fail("FilterCallstackFrames(filtered) differs");
        }

        // Make all records collapse to the same frame after filtering to exercise Accumulate merge path!
        auto standMerge = [](CountFromOne *, void *, cRZString *out, const uint32_t *frame, uint32_t) {
            if ((*frame & ~1u) == 0x1000u || (*frame & ~1u) == 0x3000u || (*frame & ~1u) == 0x5000u) {
                out->FromChar("a.cpp(1): DropMe");
            } else {
                out->FromChar("a.cpp(2): KeepMe");
            }
        };
        void(__fastcall *fnMerge)(CountFromOne *, void *, cRZString *, const uint32_t *, uint32_t) = standMerge;
        shape::StandIn standAddr2(0x1bacbd, &CountFromOne::FormatAddress, fnMerge);
        // Set second frame equal on all records so filtered stacks match.
        for (auto &rec : a->mCallstacks) rec.mStack.mFrames[1] = 0x5555;
        for (auto &rec : b->mCallstacks) rec.mStack.mFrames[1] = 0x5555;

        CallstackList fa, fb;
        origFilterHeap(a, &fa, &fmt, &filters, false);
        b->FilterCallstacks(&fb, &fmt, &filters, false);
        if (fa.size() != fb.size() || fa.size() != 1 ||
            std::memcmp(&fa[0]->mCurrent, &fb[0]->mCurrent, sizeof(CallstackStats)) != 0) {
            ctx.Fail("MemoryReportHeap::FilterCallstacks merge differs (%zu vs %zu)", fa.size(), fb.size());
        }

        origHeapDtor(a);
        cRZMemoryReportAdapters::DestructHeap(b, nullptr);
        uint32_t filtPtrA = 0, filtPtrB = 0;
        std::memcpy(&filtPtrA, ha + offsetof(MemoryReportHeap, mFilteredStorage), 4);
        std::memcpy(&filtPtrB, hb + offsetof(MemoryReportHeap, mFilteredStorage), 4);
        if (std::memcmp(ha, hb, 4) != 0 || filtPtrA != filtPtrB || filtPtrB != 0) {
            ctx.Fail("MemoryReportHeap dtor post-state differs (0x%x vs 0x%x)", filtPtrA, filtPtrB);
        }
    }
}

// 0xc6a7d2, 0xc6ae7d, 0xc6b4a7, 0xc6b802, 0xc6bcd9, 0xc6b893, 0xc6b242, 0xc6ad49, 0xc6ba27
DIFF_TEST(cRZMemoryReport_Writers, 0xc6ae7d)
{
    gBase = reinterpret_cast<uintptr_t>(ctx.image.At<void>(0));
    HeapsVectorScope heaps(ctx);
    IatPatch patchMem(ctx, 0xd9a3d0, reinterpret_cast<const void *>(&FakeGlobalMemoryStatus));
    auto *savedGlobalMemStatus = MemoryReportWriter::sGlobalMemoryStatus;
    MemoryReportWriter::sGlobalMemoryStatus = &FakeGlobalMemoryStatus;
    struct RestoreMemStatus {
        void(__stdcall *mSaved)(_MEMORYSTATUS *);
        ~RestoreMemStatus() { MemoryReportWriter::sGlobalMemoryStatus = mSaved; }
    } restoreMemStatus{savedGlobalMemStatus};
    shape::StandIn standPf(0x1bc274, &rz::cRZProcessMemoryInfo::PagefileBytes, &StandPagefileBytes);
    shape::StandIn standPeakPf(0x1bc289, &rz::cRZProcessMemoryInfo::PeakPagefileBytes, &StandPeakPagefile);
    shape::StandIn standFaults(0x1bc1bd, &rz::cRZProcessMemoryInfo::PageFaultCount, &StandPageFaults);
    shape::StandIn standWs(0x1bc1d2, &rz::cRZProcessMemoryInfo::WorkingSetBytes, &StandWorkingSet);
    shape::StandIn standPeakWs(0x1bc1e7, &rz::cRZProcessMemoryInfo::PeakWorkingSetBytes, &StandPeakWorkingSet);
    shape::StandIn standCollect(0x1bbf88, &CollectModuleSizes, &StandCollectModuleSizes);
    shape::CodePatch patchOfCtor(0x1b4dd2, const_cast<uint8_t *>(&cRZOFStream_ConstructorFromString));
    shape::CodePatch patchOfDtor(0x1b52d8, const_cast<uint8_t *>(&cRZOFStream_Destructor));
    shape::CodePatch patchOfFlush(0x1b5939, shape::OurVirtualBody<cRZOFStream>(&cRZOFStream::Flush));

    auto standFmt = [](CountFromOne *, void *, cRZString *out, const uint32_t *frame, uint32_t incSrc) {
        char buf[96];
        if (incSrc) {
            std::snprintf(buf, sizeof(buf), "mod.cpp(%u): Fn_%x\n  src_%u();", *frame & 0xffu, *frame, *frame);
        } else {
            std::snprintf(buf, sizeof(buf), "mod.cpp(%u): Fn_%x", *frame & 0xffu, *frame);
        }
        out->FromChar(buf);
    };
    void(__fastcall *fmtFn)(CountFromOne *, void *, cRZString *, const uint32_t *, uint32_t) = standFmt;
    shape::StandIn standAddr(0x1bacbd, &CountFromOne::FormatAddress, fmtFn);

    auto origEnsure = ctx.Original<uint32_t(__thiscall *)(MemoryReportWriter *)>(0xc6a7d2);
    auto origSummary = ctx.Original<void(__thiscall *)(MemoryReportWriter *, cRZOFStream *, ExternalHeapEntry *, int32_t)>(0xc6ae7d);
    auto origMachine = ctx.Original<void(__thiscall *)(MemoryReportWriter *, cRZOFStream *)>(0xc6b4a7);
    auto origSym = ctx.Original<void(__thiscall *)(MemoryReportWriter *, cRZOFStream *, const CallstackRecord *, bool)>(0xc6b802);
    auto origStats = ctx.Original<void(__thiscall *)(MemoryReportWriter *, cRZOFStream *, const CallstackRecord *, uint32_t)>(0xc6bcd9);
    auto origList = ctx.Original<void(__thiscall *)(MemoryReportWriter *, cRZOFStream *, const CallstackList *, uint32_t, bool)>(0xc6b893);
    auto origDetailed = ctx.Original<void(__thiscall *)(MemoryReportWriter *, cRZOFStream *, const cRZFileName *, uint32_t, const std::vector<cRZString> *)>(0xc6ba27);

    CountFromOne cnt;
    CountFromOne *savedCount = *ctx.image.At<CountFromOne *>(cRZMemoryReport::kCountRva);
    *ctx.image.At<CountFromOne *>(cRZMemoryReport::kCountRva) = &cnt;

    gFakeModules = {{"app.exe", 0x200000}, {"sim.dll", 0x100000}};
    gFakePagefile = 4000000;
    gFakePeakPagefile = 5000000;
    gFakePageFaults = 1234;
    gFakeWorkingSet = 3000000;
    gFakePeakWorkingSet = 3500000;

    // 1. EnsureModuleSizes (0xc6a7d2).
    {
        ++ctx.cases;
        MemoryReportWriter wa, wb;
        wa.mReportFlags = wb.mReportFlags = 0;
        if (origEnsure(&wa) != wb.EnsureModuleSizes() || wb.mModuleSizeSum != 0) {
            ctx.Fail("EnsureModuleSizes(flags=0) differs");
        }
        wa.mReportFlags = wb.mReportFlags = 1;
        const uint32_t ra = origEnsure(&wa);
        const uint32_t rb = wb.EnsureModuleSizes();
        if (ra != rb || wa.mModuleSizeSum != wb.mModuleSizeSum || wa.mModules.size() != wb.mModules.size()) {
            ctx.Fail("EnsureModuleSizes(flags=1) differs");
        }
    }

    // 2. WriteHeapSummary (0xc6ae7d) & WriteMachineMemory (0xc6b4a7).
    // Narrowed: heaps passed to WriteDetailedReports (0xc6ba27) with kFlagObjects always have a non-null mObjectDumper
    // (original 0xc6ba27 dereferences mObjectDumper without a null check), and RegisteredHeaps() is non-empty for
    // WriteAppCallstackReport (0xc6ad49, which indexes heaps[0] unconditionally).
    {
        ++ctx.cases;
        FakeObjectDumper dumperA, dumperB, dumperA2, dumperB2;
        MemoryReportHeap h1(0, "Core", true, true, 8, &dumperA);
        h1.mCurrent.mCurrentBytes = 262144;
        h1.mCurrent.mAllocCount = 20;
        h1.mCurrent.mFreeCount = 4;
        h1.mCurrent.mTotalAllocBytes = 524288;
        h1.mCurrent.mOverheadBytes = 4096;
        h1.mDelta.mCurrentBytes = 65536;
        h1.mDelta.mAllocCount = 8;
        h1.mDelta.mFreeCount = 2;
        h1.mDelta.mTotalAllocBytes = 131072;

        CallstackRecord rec;
        rec.mStack.mFrameCount = 2;
        rec.mStack.mFrames[0] = 0x1001;
        rec.mStack.mFrames[1] = 0x2002;
        rec.mCurrent.mId = 1;
        rec.mCurrent.mAllocCount = 10;
        rec.mCurrent.mFreeCount = 2;
        rec.mCurrent.mCurrentBytes = 65536;
        rec.mCurrent.mTotalAllocBytes = 393216;
        rec.mCurrent.mMinBytes = 64;
        rec.mCurrent.mMaxBytes = 16384;
        rec.mDelta.mId = 1;
        rec.mDelta.mAllocCount = 4;
        rec.mDelta.mFreeCount = 1;
        rec.mDelta.mCurrentBytes = 16384;
        rec.mDelta.mTotalAllocBytes = 98304;
        rec.mHeap = &h1;
        h1.mCallstacks.push_back(rec);

        MemoryReportHeap h2(1, "Render", true, false, 8, &dumperA2);
        h2.mCurrent.mCurrentBytes = 32768;
        h2.mCurrent.mAllocCount = 5;
        h2.mCurrent.mFreeCount = 1;
        h2.mCurrent.mTotalAllocBytes = 65536;
        h2.mDelta.mCurrentBytes = 8192;
        h2.mDelta.mAllocCount = 2;
        h2.mDelta.mFreeCount = 0;
        h2.mDelta.mTotalAllocBytes = 16384;

        CallstackRecord rec2;
        rec2.mStack.mFrameCount = 2;
        rec2.mStack.mFrames[0] = 0x3003;
        rec2.mStack.mFrames[1] = 0x4004;
        rec2.mCurrent.mId = 2;
        rec2.mCurrent.mAllocCount = 5;
        rec2.mCurrent.mFreeCount = 1;
        rec2.mCurrent.mCurrentBytes = 32768;
        rec2.mCurrent.mTotalAllocBytes = 65536;
        rec2.mCurrent.mMinBytes = 128;
        rec2.mCurrent.mMaxBytes = 8192;
        rec2.mDelta.mId = 2;
        rec2.mDelta.mAllocCount = 2;
        rec2.mDelta.mFreeCount = 0;
        rec2.mDelta.mCurrentBytes = 8192;
        rec2.mDelta.mTotalAllocBytes = 16384;
        rec2.mHeap = &h2;
        h2.mCallstacks.push_back(rec2);

        heaps.mVec->push_back(&h1);
        heaps.mVec->push_back(&h2);

        std::string text[2];
        ExternalHeapEntry ext[2][2] = {
            {{"ExtA", 4096, 4, 1024}, {"ExtZero", 0, 0, 0}},
            {{"ExtA", 4096, 4, 1024}, {"ExtZero", 0, 0, 0}},
        };

        for (int side = 0; side < 2; ++side) {
            MemoryReportWriter w;
            w.mReportFlags = 1;
            w.mMaxEntries = 5;
            w.mMinBytes = 0;
            w.mMinAllocs = 0;
            w.mIncludeDetails = 1;
            w.mSymbolMemOverhead = 8192;
            w.mModuleSizeSum = 0x300000;

            const std::string p = SandboxPathA(side == 0 ? L"wr_sum_a.txt" : L"wr_sum_b.txt");
            cRZString ps(p.c_str());
            {
                cRZOFStream stream(ps, false, 0, false, false);
                if (side == 0) {
                    origSummary(&w, &stream, ext[side], 2);
                    origMachine(&w, &stream);
                    origSym(&w, &stream, &h1.mCallstacks.front(), false);
                    origSym(&w, &stream, &h1.mCallstacks.front(), true);
                    for (uint32_t m : {1u, 2u, 4u, 8u, 0x10u, 0x20u}) {
                        origStats(&w, &stream, &h1.mCallstacks.front(), m);
                    }
                    CallstackList list;
                    list.push_back(&h1.mCallstacks.front());
                    for (uint32_t m : {1u, 2u, 4u, 8u, 0x10u, 0x20u}) {
                        origList(&w, &stream, &list, m, m == 1u);
                    }
                } else {
                    w.WriteHeapSummary(&stream, ext[side], 2);
                    w.WriteMachineMemory(&stream);
                    w.WriteCallstackSymbols(&stream, &h1.mCallstacks.front(), false);
                    w.WriteCallstackSymbols(&stream, &h1.mCallstacks.front(), true);
                    for (uint32_t m : {1u, 2u, 4u, 8u, 0x10u, 0x20u}) {
                        w.WriteCallstackStats(&stream, &h1.mCallstacks.front(), m);
                    }
                    CallstackList list;
                    list.push_back(&h1.mCallstacks.front());
                    for (uint32_t m : {1u, 2u, 4u, 8u, 0x10u, 0x20u}) {
                        w.WriteCallstackList(&stream, &list, m, m == 1u);
                    }
                }
                stream.Flush();
            }
            text[side] = ReadWholeFile(p);
        }
        if (text[0] != text[1] || text[0].empty() || ext[0][0].mPrevBytes != ext[1][0].mPrevBytes) {
            ctx.Fail("WriteHeapSummary/WriteMachineMemory/Callstack writers differ");
        }

        // 3. WriteDetailedReports (0xc6ba27) -> WriteHeapCallstackReport (0xc6b242) + WriteAppCallstackReport (0xc6ad49).
        ++ctx.cases;
        std::string detSummary[2], detCab[2], detAppCab[2];
        for (int side = 0; side < 2; ++side) {
            h1.mObjectDumper = (side == 0) ? &dumperA : &dumperB;
            h2.mObjectDumper = (side == 0) ? &dumperA2 : &dumperB2;
            MemoryReportWriter w;
            w.mMaxEntries = 5;
            w.mMinBytes = 0;
            w.mMinAllocs = 0;
            w.mIncludeDetails = 1;

            const std::wstring dirW = difftest::SandboxPath(side == 0 ? L"wr_det_a" : L"wr_det_b");
            CreateDirectoryW(dirW.c_str(), nullptr);
            const std::string basePath = SandboxPathA(side == 0 ? L"wr_det_a\\Rep.txt" : L"wr_det_b\\Rep.txt");
            cRZString baseStr(basePath.c_str());
            cRZFileName baseFile(baseStr);
            std::vector<cRZString> emptyFilters;

            {
                cRZOFStream stream(baseStr, false, 0, false, false);
                const uint32_t allFlags = 0x10000u | 0x3fu | 0xfc00u;
                if (side == 0) {
                    origDetailed(&w, &stream, &baseFile, allFlags, &emptyFilters);
                } else {
                    w.WriteDetailedReports(&stream, &baseFile, allFlags, &emptyFilters);
                }
                stream.Flush();
            }
            detSummary[side] = ReadWholeFile(basePath);
            detCab[side] = ReadWholeFile(
                SandboxPathA(side == 0 ? L"wr_det_a\\Rep_Core_CurrentAllocBytes.txt"
                                       : L"wr_det_b\\Rep_Core_CurrentAllocBytes.txt"));
            detAppCab[side] = ReadWholeFile(
                SandboxPathA(side == 0 ? L"wr_det_a\\Rep_Core_App_CurrentAllocBytes.txt"
                                       : L"wr_det_b\\Rep_Core_App_CurrentAllocBytes.txt"));
        }
        if (dumperA.mCalls != dumperB.mCalls || dumperA.mCalls != 1 ||
            dumperA2.mCalls != dumperB2.mCalls || dumperA2.mCalls != 1) {
            ctx.Fail("WriteDetailedReports Objects dumper calls differ (%d vs %d)", dumperA.mCalls, dumperB.mCalls);
        }
        if (detSummary[0] != detSummary[1] || detCab[0] != detCab[1] || detAppCab[0] != detAppCab[1] ||
            detCab[0].empty() || detAppCab[0].empty() || detCab[0] == detAppCab[0]) {
            ctx.Fail("WriteDetailedReports output files differ");
        }

        // 4. Direct ABI test of WriteAppCallstackReport (0xc6ad49, by-value CallstackList + ret 0x1c).
        ++ctx.cases;
        auto origAppRep =
            ctx.Original<void(__fastcall *)(MemoryReportWriter *, void *, cRZOFStream *, const cRZFileName *,
                                            CallstackList, uint32_t, const std::vector<cRZString> *)>(0xc6ad49);
        std::string abiSummary[2], abiAppCab[2];
        for (int side = 0; side < 2; ++side) {
            MemoryReportWriter w;
            w.mMaxEntries = 5;
            w.mMinBytes = 0;
            w.mMinAllocs = 0;
            w.mIncludeDetails = 1;

            const std::wstring dirW = difftest::SandboxPath(side == 0 ? L"wr_abi_a" : L"wr_abi_b");
            CreateDirectoryW(dirW.c_str(), nullptr);
            const std::string basePath = SandboxPathA(side == 0 ? L"wr_abi_a\\Abi.txt" : L"wr_abi_b\\Abi.txt");
            cRZString baseStr(basePath.c_str());
            cRZFileName baseFile(baseStr);
            std::vector<cRZString> emptyFilters;
            CallstackList scratch;
            scratch.push_back(&h1.mCallstacks.front());

            {
                cRZOFStream stream(baseStr, false, 0, false, false);
                if (side == 0) {
                    origAppRep(&w, nullptr, &stream, &baseFile, scratch, 1u, &emptyFilters);
                } else {
                    cRZMemoryReportAdapters::WriteAppCallstackReport(&w, nullptr, &stream, &baseFile, scratch, 1u,
                                                                     &emptyFilters);
                }
                stream.Flush();
            }
            abiSummary[side] = ReadWholeFile(basePath);
            abiAppCab[side] = ReadWholeFile(
                SandboxPathA(side == 0 ? L"wr_abi_a\\Abi_Core_App_CurrentAllocBytes.txt"
                                       : L"wr_abi_b\\Abi_Core_App_CurrentAllocBytes.txt"));
        }
        if (abiSummary[0] != abiSummary[1] || abiAppCab[0] != abiAppCab[1] || abiAppCab[0].empty()) {
            ctx.Fail("WriteAppCallstackReport direct ABI output differs");
        }
    }

    *ctx.image.At<CountFromOne *>(cRZMemoryReport::kCountRva) = savedCount;
    difftest::EmptySandbox();
}
