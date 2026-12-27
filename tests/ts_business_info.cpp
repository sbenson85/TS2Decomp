// Differential tests for cTSBusinessInfo (src/ts/cTSBusinessInfo.*): per-lot business persistence record.
//
// Standalone shape (docs/standalone-shape.md): the original side's object is built by the original COM factory 0x47c1f0
// (installing the game's 3 vtables), ours by cTSBusinessInfo::Create (our compiler-emitted vtables), and every virtual
// slot on all 3 faces (+0 cITSBusinessInfo, +4 cIGZSerializable, +8 cRZUnknown) is called through each side's own vtable.
//
// Fakes:
//   - GZCOM() (0x1ae18d on original, ::GZCOM on ours via shape::StandIn) returning a FakeCOM whose GetClassObject logs
//     (clsid, iid) and hands out scripted FakeExpenseReport instances (or fails with nullptr).
//   - FakeExpenseReport implementing nTSBusiness::cIExpenseReport (+0) and cIGZSerializable (+4) with refcount tracking,
//     optional QI(cIGZSerializable) failure, scripted GetMetric/GetMinMetric/GetMaxMetric, and recording SetMetric/Merge/
//     Write/Read.
//   - FakeOStream / FakeIStream recording all writes and replaying scripted reads (versions 0..4, error flags).
//   - svcfx::AllocatorScope for BusinessPersonIdVector (GetRecordIds / GetPairIds).
#include "code_patch.h"
#include "difftest.h"
#include "game/game.h"
#include "game_allocator.h"
#include "rz/StaticGetters.h"
#include "shape.h"
#include "ts/cTSBusinessInfo.h"
#include "ts_services_fixture.h"

#include <climits>
#include <cstring>
#include <deque>
#include <map>
#include <random>
#include <string>
#include <vector>

namespace {

using Blob = std::vector<uint32_t>;
using Info = cTSBusinessInfo;

constexpr uint32_t kSerialFace = 4;
constexpr uint32_t kUnknownFace = 8;
constexpr uint32_t kFaces[3] = {0, kSerialFace, kUnknownFace};
constexpr uint32_t kGameTables[3] = {Info::kVTable, Info::kSerialVTable, Info::kUnknownVTable};

enum : uint32_t {
    evGetClassObject = 1,
    evReportAddRef,
    evReportRelease,
    evReportQI,
    evReportSetMetric,
    evReportGetMetric,
    evReportGetMin,
    evReportGetMax,
    evReportMerge,
    evReportWrite,
    evReportRead,
    evWriteU32,
    evWriteI32,
    evWriteI16,
    evWriteF32,
    evWriteError,
    evReadU32,
    evReadI32,
    evReadI16,
    evReadF32,
    evReadVoid,
    evReadError,
};

Blob gEv;
void Ev(std::initializer_list<uint32_t> words)
{
    gEv.insert(gEv.end(), words);
}

template <class R, class... A> R CallSlot(const void *face, unsigned slot, A... args)
{
    using Fn = R(__thiscall *)(const void *, A...);
    return (*static_cast<Fn *const *>(face))[slot](face, args...);
}

void PushBytes(Blob &out, const void *ptr, size_t n)
{
    const auto *p = static_cast<const uint8_t *>(ptr);
    for (size_t i = 0; i < n; ++i) out.push_back(p[i]);
}

// ---- FakeExpenseReport (nTSBusiness::cIExpenseReport + cIGZSerializable) ----

struct FakeExpenseReport : public nTSBusiness::cIExpenseReport, public cIGZSerializable {
    uint32_t id = 0;
    uint32_t refCount = 0;
    bool allowSerializable = true;
    int32_t metricVal[4] = {0, 0, 0, 0};
    int32_t minVal[4] = {0, 0, 0, 0};
    int32_t maxVal[4] = {0, 0, 0, 0};

    bool QueryInterface(uint32_t riid, void **out) override
    {
        Ev({evReportQI, id, riid, uint32_t(allowSerializable)});
        if (!out) return false;
        if (riid == 0xe4fda3d4u && allowSerializable) {
            *out = static_cast<cIGZSerializable *>(this);
            AddRef();
            return true;
        }
        return false;
    }
    uint32_t AddRef() override
    {
        ++refCount;
        Ev({evReportAddRef, id, refCount});
        return refCount;
    }
    uint32_t Release() override
    {
        if (refCount > 0) --refCount;
        Ev({evReportRelease, id, refCount});
        return refCount;
    }
    void Add(uint32_t, int32_t) override {}
    int32_t Get(uint32_t) override { return 0; }
    void Set(uint32_t index, int32_t value) override
    {
        Ev({evReportSetMetric, id, index, static_cast<uint32_t>(value)});
    }
    void Clear() override {}
    cITSExpenseReport *CopyFrom(cITSExpenseReport *) override { return this; }
    int32_t GetIncome() override { return 0; }
    int32_t GetExpense() override { return 0; }
    bool IsEmpty() override { return false; }
    int32_t GetMetric(uint32_t metric) override
    {
        const int32_t v = metricVal[metric & 3u];
        Ev({evReportGetMetric, id, metric, static_cast<uint32_t>(v)});
        return v;
    }
    int32_t GetMinMetric(uint32_t metric) override
    {
        const int32_t v = minVal[metric & 3u];
        Ev({evReportGetMin, id, metric, static_cast<uint32_t>(v)});
        return v;
    }
    int32_t GetMaxMetric(uint32_t metric) override
    {
        const int32_t v = maxVal[metric & 3u];
        Ev({evReportGetMax, id, metric, static_cast<uint32_t>(v)});
        return v;
    }
    void Merge(cIExpenseReport &) override {} // the business info calls the other one
    void Merge(cIExpenseReport *other) override
    {
        const auto *o = static_cast<FakeExpenseReport *>(other);
        Ev({evReportMerge, id, o ? o->id : 0u});
    }
    bool Write(ifaces::cIGZOStream *stream) override
    {
        Ev({evReportWrite, id, uint32_t(stream != nullptr)});
        return true;
    }
    bool Read(ifaces::cIGZIStream *stream) override
    {
        Ev({evReportRead, id, uint32_t(stream != nullptr)});
        return true;
    }
    uint32_t GetGZCLSID() override { return nTSBusiness::cIExpenseReport::kClassId; }
};

constexpr size_t kReportPoolSize = 32;
FakeExpenseReport gReports[kReportPoolSize];
uint32_t gNextReport = 0;
uint32_t gNullReportMask = 0; // bit i => i-th GetClassObject returns null

void ResetReports(uint32_t seed, uint32_t nullMask = 0, uint32_t nonSerialMask = 0)
{
    std::mt19937 rng(seed);
    gNextReport = 0;
    gNullReportMask = nullMask;
    for (size_t i = 0; i < kReportPoolSize; ++i) {
        gReports[i] = FakeExpenseReport{};
        gReports[i].id = static_cast<uint32_t>(i + 1);
        gReports[i].refCount = 0;
        gReports[i].allowSerializable = ((nonSerialMask >> (i & 31)) & 1u) == 0;
        for (int m = 0; m < 4; ++m) {
            gReports[i].metricVal[m] = static_cast<int32_t>(rng() % 2001) - 1000;
            gReports[i].minVal[m] = static_cast<int32_t>(rng() % 2001) - 1000;
            gReports[i].maxVal[m] = static_cast<int32_t>(rng() % 2001) - 1000;
        }
    }
}

struct FakeCOM {
    void **vt;
};
void *gComVT[16];
FakeCOM gCom{gComVT};

bool __fastcall FakeGetClassObject(FakeCOM *, void *, uint32_t clsid, uint32_t iid, void **out)
{
    const uint32_t idx = gNextReport++;
    const bool fail = (idx < 32) && (((gNullReportMask >> idx) & 1u) != 0);
    Ev({evGetClassObject, clsid, iid, idx, uint32_t(!fail)});
    if (fail || idx >= kReportPoolSize) {
        *out = nullptr;
        return false;
    }
    FakeExpenseReport *r = &gReports[idx];
    r->AddRef();
    *out = static_cast<nTSBusiness::cIExpenseReport *>(r);
    return true;
}

cIGZCOM *__cdecl FakeGZCOM()
{
    gComVT[3] = reinterpret_cast<void *>(&FakeGetClassObject);
    return reinterpret_cast<cIGZCOM *>(&gCom);
}

// ---- Fake Streams (cIGZOStream / cIGZIStream) ----

struct FakeStream {
    void **vt;
    uint32_t error = 0;
    std::vector<uint32_t> u32Queue;
    std::vector<int32_t> i32Queue;
    std::vector<int16_t> i16Queue;
    std::vector<float> f32Queue;
    std::vector<std::vector<uint8_t>> voidQueue;
    size_t u32Pos = 0, i32Pos = 0, i16Pos = 0, f32Pos = 0, voidPos = 0;
};
void *gOutVT[24];
void *gInVT[24];

uint8_t __fastcall OutSetSint16(FakeStream *, void *, int16_t v)
{
    Ev({evWriteI16, static_cast<uint32_t>(static_cast<uint16_t>(v))});
    return 1;
}
uint8_t __fastcall OutSetSint32(FakeStream *, void *, int32_t v)
{
    Ev({evWriteI32, static_cast<uint32_t>(v)});
    return 1;
}
uint8_t __fastcall OutSetUint32(FakeStream *, void *, uint32_t v)
{
    Ev({evWriteU32, v});
    return 1;
}
uint8_t __fastcall OutSetFloat32(FakeStream *, void *, float v)
{
    uint32_t bits = 0;
    std::memcpy(&bits, &v, sizeof(bits));
    Ev({evWriteF32, bits});
    return 1;
}
uint8_t __fastcall OutGetError(FakeStream *s, void *)
{
    Ev({evWriteError, s->error});
    return static_cast<uint8_t>(s->error);
}

uint8_t __fastcall InGetSint16(FakeStream *s, void *, int16_t *out)
{
    const int16_t v = s->i16Pos < s->i16Queue.size() ? s->i16Queue[s->i16Pos++] : 0;
    *out = v;
    Ev({evReadI16, static_cast<uint32_t>(static_cast<uint16_t>(v))});
    return 1;
}
uint8_t __fastcall InGetSint32(FakeStream *s, void *, int32_t *out)
{
    const int32_t v = s->i32Pos < s->i32Queue.size() ? s->i32Queue[s->i32Pos++] : 0;
    *out = v;
    Ev({evReadI32, static_cast<uint32_t>(v)});
    return 1;
}
uint8_t __fastcall InGetUint32(FakeStream *s, void *, uint32_t *out)
{
    const uint32_t v = s->u32Pos < s->u32Queue.size() ? s->u32Queue[s->u32Pos++] : 0;
    *out = v;
    Ev({evReadU32, v});
    return 1;
}
uint8_t __fastcall InGetFloat32(FakeStream *s, void *, float *out)
{
    const float v = s->f32Pos < s->f32Queue.size() ? s->f32Queue[s->f32Pos++] : 0.0f;
    *out = v;
    uint32_t bits = 0;
    std::memcpy(&bits, &v, sizeof(bits));
    Ev({evReadF32, bits});
    return 1;
}
bool __fastcall InGetVoid(FakeStream *s, void *, void *dst, uint32_t size)
{
    Ev({evReadVoid, size});
    if (s->voidPos < s->voidQueue.size()) {
        const auto &buf = s->voidQueue[s->voidPos++];
        const size_t n = size < buf.size() ? size : buf.size();
        if (n > 0) std::memcpy(dst, buf.data(), n);
    }
    return true;
}
uint8_t __fastcall InGetError(FakeStream *s, void *)
{
    Ev({evReadError, s->error});
    return static_cast<uint8_t>(s->error);
}

void InitStreamVTables()
{
    std::memset(gOutVT, 0, sizeof(gOutVT));
    std::memset(gInVT, 0, sizeof(gInVT));
    gOutVT[6] = reinterpret_cast<void *>(&OutSetSint16);
    gOutVT[8] = reinterpret_cast<void *>(&OutSetSint32);
    gOutVT[9] = reinterpret_cast<void *>(&OutSetUint32);
    gOutVT[12] = reinterpret_cast<void *>(&OutSetFloat32);
    gOutVT[18] = reinterpret_cast<void *>(&OutGetError);

    gInVT[6] = reinterpret_cast<void *>(&InGetSint16);
    gInVT[8] = reinterpret_cast<void *>(&InGetSint32);
    gInVT[9] = reinterpret_cast<void *>(&InGetUint32);
    gInVT[12] = reinterpret_cast<void *>(&InGetFloat32);
    gInVT[17] = reinterpret_cast<void *>(&InGetVoid);
    gInVT[18] = reinterpret_cast<void *>(&InGetError);
}

// ---- Object creation & full-state snapshot ----

void *CreateSide(difftest::Context &ctx, bool orig)
{
    if (orig) {
        return ctx.Original<void *(__cdecl *)()>(0x47c1f0)();
    }
    return Info::Create();
}

void DestroySide(void *obj)
{
    auto *unkFace = static_cast<uint8_t *>(obj) + kUnknownFace;
    CallSlot<void *>(unkFace, 3, uint32_t(1));
}

// Warm shape::Ours<Info, 3>(kFaces) once outside run() so its static cTSBusinessInfo construction does not perturb gEv/gReports.
const auto &OurTables()
{
    static const auto &tables = []() -> const auto & {
        const uint32_t savedNext = gNextReport;
        const uint32_t savedNull = gNullReportMask;
        const Blob savedEv = gEv;
        gNullReportMask = 0xffffffffu; // construct static specimen with null report so gReports is untouched
        const auto &t = shape::Ours<Info, 3>(kFaces);
        gNextReport = savedNext;
        gNullReportMask = savedNull;
        gEv = savedEv;
        return t;
    }();
    return tables;
}

bool EqualBlobs(difftest::Context &ctx, const Blob &a, const Blob &b, const char *label)
{
    if (a == b) return true;
    size_t i = 0;
    while (i < a.size() && i < b.size() && a[i] == b[i]) ++i;
    ctx.Fail("%s: size orig=%zu ours=%zu first diff at %zu (orig=0x%x ours=0x%x)", label, a.size(), b.size(), i,
             i < a.size() ? a[i] : 0u, i < b.size() ? b[i] : 0u);
    return false;
}

} // namespace

struct cTSBusinessInfoTestAccess {
    static Blob Snapshot(cTSBusinessInfo *info, bool orig)
    {
        Blob out;
        const auto &ours = OurTables();
        for (int f = 0; f < 3; ++f) {
            void **const game = shape::GameVTable(kGameTables[f]);
            out.push_back(uint32_t(shape::VTableAt(info, kFaces[f]) == (orig ? game : ours.face[f]) && ours.face[f] != game));
        }
        out.push_back(info->mRefCount);
        out.push_back(info->mKey.type);
        out.push_back(info->mKey.group);
        out.push_back(info->mKey.instance);
        out.push_back(info->mKey.resource);
        // Read mName text through its own vtable (slot 7 Strlen, slot 5 ToChar).
        const uint32_t len = CallSlot<uint32_t>(&info->mName, 7);
        const char *txt = CallSlot<const char *>(&info->mName, 5);
        out.push_back(len);
        PushBytes(out, txt, len);
        out.push_back(info->mDirty);
        PushBytes(out, &info->mSummary, sizeof(info->mSummary));
        out.push_back(static_cast<uint32_t>(info->mRecords.size()));
        for (const auto &[k, v] : info->mRecords) {
            out.push_back(static_cast<uint32_t>(static_cast<uint16_t>(k)));
            PushBytes(out, &v, sizeof(v));
        }
        out.push_back(static_cast<uint32_t>(info->mPairs.size()));
        for (const auto &[k, v] : info->mPairs) {
            out.push_back(static_cast<uint32_t>(static_cast<uint16_t>(k)));
            PushBytes(out, &v, sizeof(v));
        }
        out.push_back(static_cast<uint32_t>(info->mHistory.size()));
        for (const BusinessDayEntry &day : info->mHistory) {
            const auto *r = static_cast<const FakeExpenseReport *>(day.mReport.Get());
            out.push_back(r ? r->id : 0u);
            out.push_back(r ? r->refCount : 0u);
            out.push_back(day.mDaySpan);
        }
        out.push_back(info->mRollupCount);
        for (size_t i = 0; i < gNextReport && i < kReportPoolSize; ++i) {
            out.push_back(gReports[i].refCount);
        }
        return out;
    }
};

namespace {

// Snapshot the complete logical state of a cTSBusinessInfo (either original or ours, identical ABI layout).
Blob Snapshot(void *raw, bool orig)
{
    return cTSBusinessInfoTestAccess::Snapshot(static_cast<cTSBusinessInfo *>(raw), orig);
}

} // namespace

// ---- 1. Create (0x47c1f0) & PushNewDay (0x47beb0) ----
DIFF_TEST(BusinessInfo_Create, 0x47c1f0)
{
    shape::StandIn comPatch{0x1ae18d, &GZCOM, &FakeGZCOM};
    for (uint32_t nullMask : {0u, 1u}) {
        auto run = [&](bool orig) {
            gEv.clear();
            ResetReports(100 + nullMask, nullMask);
            void *obj = CreateSide(ctx, orig);
            Blob out = Snapshot(obj, orig);
            out.insert(out.end(), gEv.begin(), gEv.end());
            // Release when refCount==0 deletes the object (cRZUnknown::Release <= 1).
            CallSlot<uint32_t>(obj, 2);
            for (size_t i = 0; i < gNextReport && i < kReportPoolSize; ++i) {
                out.push_back(gReports[i].refCount);
            }
            return out;
        };
        if (!EqualBlobs(ctx, run(true), run(false), "Create")) return;
    }
}

// ---- 2. QueryInterface across all 3 faces (0x47c820, 0x47c88a, 0x47c892) ----
DIFF_TEST(BusinessInfo_QueryInterface, 0x47c820)
{
    shape::StandIn comPatch{0x1ae18d, &GZCOM, &FakeGZCOM};
    const uint32_t iids[] = {
        0x00000000u, 0x00000001u, 0x00000002u,
        0x104f6a71u, 0x104f6a72u, 0x104f6a73u,
        0x456b8542u, 0x456b8543u, 0x456b8544u,
        0x456b8f1cu, 0x456b8f1du, 0x456b8f1eu,
        0xe4fda3d3u, 0xe4fda3d4u, 0xe4fda3d5u,
        0xffffffffu,
    };
    auto run = [&](bool orig) {
        gEv.clear();
        ResetReports(200);
        void *obj = CreateSide(ctx, orig);
        Blob out;
        for (int f = 0; f < 3; ++f) {
            void *face = static_cast<uint8_t *>(obj) + kFaces[f];
            // Null out parameter
            out.push_back(CallSlot<uint8_t>(face, 0, uint32_t(0x104f6a72u), static_cast<void **>(nullptr)));
            for (uint32_t iid : iids) {
                void *res = reinterpret_cast<void *>(0xdeadbeefu);
                const uint8_t ok = CallSlot<uint8_t>(face, 0, iid, &res);
                out.push_back(ok);
                if (ok) {
                    out.push_back(static_cast<uint32_t>(static_cast<uint8_t *>(res) - static_cast<uint8_t *>(obj)));
                } else {
                    out.push_back(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(res)));
                }
                out.push_back(CallSlot<uint32_t>(obj, 11)); // GetRefCount
            }
        }
        Blob snap = Snapshot(obj, orig);
        out.insert(out.end(), snap.begin(), snap.end());
        DestroySide(obj);
        return out;
    };
    if (!EqualBlobs(ctx, run(true), run(false), "QueryInterface")) return;
}

// ---- 3. Persist/Ref/Name/Dirty/Summary/CLSID slots (0x47c680, 0x47c3b0, 0x47c6e0, folded 0x47d420, 0x47d410, 0x1f5270, 0x47d430, 0x44cfc0) ----
DIFF_TEST(BusinessInfo_PersistAndRefSlots, 0x47c680)
{
    shape::StandIn comPatch{0x1ae18d, &GZCOM, &FakeGZCOM};
    auto run = [&](bool orig) {
        gEv.clear();
        ResetReports(300);
        void *obj = CreateSide(ctx, orig);
        void *serialFace = static_cast<uint8_t *>(obj) + kSerialFace;
        void *unkFace = static_cast<uint8_t *>(obj) + kUnknownFace;
        Blob out;

        // AddRef / Release / RemoveRef / RefCount / GetRefCount across all 3 faces
        out.push_back(CallSlot<uint32_t>(obj, 1));        // +0 AddRef -> 1
        out.push_back(CallSlot<uint32_t>(serialFace, 1)); // +4 AddRef -> 2
        out.push_back(CallSlot<uint32_t>(unkFace, 1));    // +8 AddRef -> 3
        out.push_back(CallSlot<uint32_t>(obj, 11));       // +0 GetRefCount -> 3
        out.push_back(CallSlot<uint32_t>(unkFace, 5));    // +8 RefCount -> 3
        out.push_back(CallSlot<uint32_t>(serialFace, 2)); // +4 Release -> 2
        out.push_back(CallSlot<uint32_t>(unkFace, 4));    // +8 RemoveRef -> 1
        out.push_back(CallSlot<uint32_t>(obj, 11));       // +0 GetRefCount -> 1

        // GetKey / SetKey / GetType / GetGroup / GetInstance / SetType / SetGroup / SetInstance
        const cGZPersistResourceKey k1{0x11223344u, 0x55667788u, 0x99aabbccu, 0xddeeff00u};
        out.push_back(CallSlot<uint8_t>(obj, 4, &k1));
        cGZPersistResourceKey got{};
        // MSVC __thiscall struct return: slot 3 takes a hidden pointer to the destination struct and returns it in eax.
        CallSlot<cGZPersistResourceKey *>(obj, 3, &got);
        out.push_back(got.type);
        out.push_back(got.group);
        out.push_back(got.instance);
        out.push_back(got.resource);
        out.push_back(CallSlot<uint32_t>(obj, 5));
        out.push_back(CallSlot<uint32_t>(obj, 6));
        out.push_back(CallSlot<uint32_t>(obj, 7));
        out.push_back(CallSlot<uint8_t>(obj, 8, uint32_t(0xaaaa1111u)));
        out.push_back(CallSlot<uint8_t>(obj, 9, uint32_t(0xbbbb2222u)));
        out.push_back(CallSlot<uint8_t>(obj, 10, uint32_t(0xcccc3333u)));
        out.push_back(CallSlot<uint32_t>(obj, 5));
        out.push_back(CallSlot<uint32_t>(obj, 6));
        out.push_back(CallSlot<uint32_t>(obj, 7));

        // GetName / SetName (short, empty, long heap string)
        cRZString tmp;
        out.push_back(CallSlot<uint8_t>(obj, 12, static_cast<cIGZString *>(&tmp)));
        out.push_back(tmp.Strlen());
        PushBytes(out, tmp.ToChar(), tmp.Strlen());

        for (const char *s : {"", "Short", "A much longer business resource name exceeding SSO"}) {
            cRZString in(s);
            CallSlot<void>(obj, 13, static_cast<const cIGZString *>(&in));
            cRZString back;
            out.push_back(CallSlot<uint8_t>(obj, 12, static_cast<cIGZString *>(&back)));
            out.push_back(back.Strlen());
            PushBytes(out, back.ToChar(), back.Strlen());
        }

        // IsDirty / SetDirty (including upper-byte junk)
        out.push_back(CallSlot<uint8_t>(obj, 14));
        CallSlot<void>(obj, 15, uint32_t(0x12345600u));
        out.push_back(CallSlot<uint8_t>(obj, 14));
        CallSlot<void>(obj, 15, uint32_t(0xdeadbe01u));
        out.push_back(CallSlot<uint8_t>(obj, 14));

        // GetSummary (16) / GetSummaryMutable (17)
        auto *s16 = CallSlot<const BusinessSummary *>(obj, 16);
        auto *s17 = CallSlot<BusinessSummary *>(obj, 17);
        out.push_back(static_cast<uint32_t>(reinterpret_cast<const uint8_t *>(s16) - static_cast<uint8_t *>(obj)));
        out.push_back(static_cast<uint32_t>(reinterpret_cast<const uint8_t *>(s17) - static_cast<uint8_t *>(obj)));

        // GetDayCount (21) & GetGZCLSID (+4 slot 5)
        out.push_back(CallSlot<uint32_t>(obj, 21));
        out.push_back(CallSlot<uint32_t>(serialFace, 5));

        Blob snap = Snapshot(obj, orig);
        out.insert(out.end(), snap.begin(), snap.end());
        // Release to 0 on +8 face destroys the object
        out.push_back(CallSlot<uint32_t>(unkFace, 2));
        return out;
    };
    if (!EqualBlobs(ctx, run(true), run(false), "PersistAndRefSlots")) return;
}

// ---- 4. History & StartNewDay (0x47c3c0, 0x47c6a0, 0x47d440, 0x47beb0) ----
DIFF_TEST(BusinessInfo_HistoryAndDays, 0x47d440)
{
    shape::StandIn comPatch{0x1ae18d, &GZCOM, &FakeGZCOM};
    // Test both normal reports and null-report rollups (bit 0 = first day null, bit 1 = second day null)
    for (uint32_t nullMask : {0u, 1u, 2u, 3u}) {
        auto run = [&](bool orig) {
            gEv.clear();
            ResetReports(400 + nullMask, nullMask);
            void *obj = CreateSide(ctx, orig);
            Blob out;

            for (int step = 0; step < 10; ++step) {
                CallSlot<void>(obj, 15, uint32_t(0)); // clear dirty before StartNewDay
                CallSlot<void>(obj, 22);              // StartNewDay
                const uint32_t count = CallSlot<uint32_t>(obj, 21);
                out.push_back(count);
                out.push_back(CallSlot<uint8_t>(obj, 14)); // dirty should be 1

                auto *cur = CallSlot<BusinessDayEntry *>(obj, 18); // GetCurrentDay
                out.push_back(cur->mDaySpan);
                const auto *curRep = static_cast<const FakeExpenseReport *>(cur->mReport.Get());
                out.push_back(curRep ? curRep->id : 0u);

                // Query GetDay (slot 19) & GetDayMutable (slot 20) for in-range & out-of-range indices
                for (int32_t d : {INT_MIN, -1, 0, 1, 6, 7, 8, INT_MAX}) {
                    const auto *d19 = CallSlot<const BusinessDayEntry *>(obj, 19, d);
                    auto *d20 = CallSlot<BusinessDayEntry *>(obj, 20, d);
                    out.push_back(uint32_t(d19 != nullptr));
                    out.push_back(uint32_t(d19 == d20));
                    if (d19) {
                        const auto *rep = static_cast<const FakeExpenseReport *>(d19->mReport.Get());
                        out.push_back(rep ? rep->id : 0u);
                        out.push_back(d19->mDaySpan);
                    }
                }
            }
            Blob snap = Snapshot(obj, orig);
            out.insert(out.end(), snap.begin(), snap.end());
            out.insert(out.end(), gEv.begin(), gEv.end());
            DestroySide(obj);
            return out;
        };
        if (!EqualBlobs(ctx, run(true), run(false), "HistoryAndDays")) return;
    }
}

// ---- 5. Record & Pair maps (0x47c440, 0x47c3f0, 0x47c7a0, 0x47be70, 0x47d350, 0x47c520, 0x47c4d0, 0x47c7e0, 0x47be90, 0x47d3b0) ----
DIFF_TEST(BusinessInfo_RecordAndPairMaps, 0x47c440)
{
    svcfx::AllocatorScope allocScope;
    shape::StandIn comPatch{0x1ae18d, &GZCOM, &FakeGZCOM};

    auto run = [&](bool orig) {
        gEv.clear();
        ResetReports(500);
        void *obj = CreateSide(ctx, orig);
        Blob out;

        // Pass widened uint32_t with junk upper 16 bits to verify only int16_t low bits are used.
        const uint32_t keys[] = {0x12340000u, 0xabcd0005u, 0x5678ffffu, 0x00008000u, 0x99997fffu, 0xbeef0005u};
        const uint32_t absentKeys[] = {0x11110001u, 0x2222fffeu, 0x3333000au};

        // Empty map queries
        {
            BusinessPersonIdVector ids;
            CallSlot<void>(obj, 23, &ids);
            out.push_back(static_cast<uint32_t>(ids.size()));
            CallSlot<void>(obj, 29, &ids);
            out.push_back(static_cast<uint32_t>(ids.size()));
        }

        // Absent checks & removals (must NOT set dirty)
        CallSlot<void>(obj, 15, uint32_t(0));
        for (uint32_t k : absentKeys) {
            out.push_back(CallSlot<uint8_t>(obj, 26, k)); // HasRecord
            out.push_back(uint32_t(CallSlot<const BusinessRecord *>(obj, 24, k) != nullptr));
            out.push_back(uint32_t(CallSlot<BusinessRecord *>(obj, 25, k) != nullptr));
            out.push_back(CallSlot<uint8_t>(obj, 28, k)); // RemoveRecord (absent -> false)
            out.push_back(CallSlot<uint8_t>(obj, 14));

            out.push_back(CallSlot<uint8_t>(obj, 32, k)); // HasPair
            out.push_back(uint32_t(CallSlot<const BusinessPair *>(obj, 30, k) != nullptr));
            out.push_back(uint32_t(CallSlot<BusinessPair *>(obj, 31, k) != nullptr));
            out.push_back(CallSlot<uint8_t>(obj, 34, k)); // RemovePair (absent -> false)
            out.push_back(CallSlot<uint8_t>(obj, 14));
        }

        // Insert & mutate records and pairs
        int32_t seq = 10;
        for (uint32_t k : keys) {
            CallSlot<void>(obj, 15, uint32_t(0));
            auto *rec = CallSlot<BusinessRecord *>(obj, 27, k); // GetOrAddRecord
            out.push_back(CallSlot<uint8_t>(obj, 14));          // dirty == 1
            if (rec->mLoyalty == 0) {
                rec->mLoyalty = seq++;
                rec->mUsedObjectGuids[0] = seq++;
                rec->mUsedServiceIds[9] = seq++;
                rec->mLoyaltyStars = seq++;
            } else {
                out.push_back(static_cast<uint32_t>(rec->mLoyalty)); // existing entry preserved
            }

            CallSlot<void>(obj, 15, uint32_t(0));
            auto *pair = CallSlot<BusinessPair *>(obj, 33, k); // GetOrAddPair
            out.push_back(CallSlot<uint8_t>(obj, 14));         // dirty == 1
            if (pair->mFairWage == 0) {
                pair->mWageLevel = seq++;
                pair->mFairWage = seq++;
            } else {
                out.push_back(static_cast<uint32_t>(pair->mFairWage));
            }
        }

        // Present queries
        for (uint32_t k : keys) {
            out.push_back(CallSlot<uint8_t>(obj, 26, k));
            const auto *r24 = CallSlot<const BusinessRecord *>(obj, 24, k);
            auto *r25 = CallSlot<BusinessRecord *>(obj, 25, k);
            out.push_back(uint32_t(r24 != nullptr && r24 == r25));
            if (r24) out.push_back(static_cast<uint32_t>(r24->mLoyalty));

            out.push_back(CallSlot<uint8_t>(obj, 32, k));
            const auto *p30 = CallSlot<const BusinessPair *>(obj, 30, k);
            auto *p31 = CallSlot<BusinessPair *>(obj, 31, k);
            out.push_back(uint32_t(p30 != nullptr && p30 == p31));
            if (p30) out.push_back(static_cast<uint32_t>(p30->mFairWage));
        }

        // GetRecordIds / GetPairIds (with pre-existing element to verify append + reserve + grow)
        {
            BusinessPersonIdVector rids;
            rids.push_back(42);
            CallSlot<void>(obj, 23, &rids);
            out.push_back(static_cast<uint32_t>(rids.size()));
            for (int16_t id : rids) out.push_back(static_cast<uint32_t>(static_cast<uint16_t>(id)));

            BusinessPersonIdVector pids;
            pids.push_back(-7);
            CallSlot<void>(obj, 29, &pids);
            out.push_back(static_cast<uint32_t>(pids.size()));
            for (int16_t id : pids) out.push_back(static_cast<uint32_t>(static_cast<uint16_t>(id)));
        }

        // Remove present keys (must return true and set dirty)
        CallSlot<void>(obj, 15, uint32_t(0));
        out.push_back(CallSlot<uint8_t>(obj, 28, keys[1]));
        out.push_back(CallSlot<uint8_t>(obj, 14));
        out.push_back(CallSlot<uint8_t>(obj, 26, keys[1]));

        CallSlot<void>(obj, 15, uint32_t(0));
        out.push_back(CallSlot<uint8_t>(obj, 34, keys[2]));
        out.push_back(CallSlot<uint8_t>(obj, 14));
        out.push_back(CallSlot<uint8_t>(obj, 32, keys[2]));

        Blob snap = Snapshot(obj, orig);
        out.insert(out.end(), snap.begin(), snap.end());
        DestroySide(obj);
        return out;
    };
    if (!EqualBlobs(ctx, run(true), run(false), "RecordAndPairMaps")) return;
}

// ---- 6. Metrics & GetTotalDays (0x47c610, 0x47c5b0, 0x47c6f0, 0x47c750) ----
DIFF_TEST(BusinessInfo_Metrics, 0x47c610)
{
    shape::StandIn comPatch{0x1ae18d, &GZCOM, &FakeGZCOM};
    InitStreamVTables();

    for (int daysToAdvance : {0, 4, 8}) {
        auto run = [&](bool orig) {
            gEv.clear();
            ResetReports(600 + daysToAdvance);
            void *obj = CreateSide(ctx, orig);
            for (int i = 0; i < daysToAdvance; ++i) {
                CallSlot<void>(obj, 22);
            }
            Blob out;
            const uint32_t maxDaysCases[] = {0u, 1u, 3u, 6u, 7u, 10u, Info::kAllDays};
            for (uint32_t maxDays : maxDaysCases) {
                for (uint32_t metric = 0; metric < 3; ++metric) {
                    out.push_back(static_cast<uint32_t>(CallSlot<int32_t>(obj, 35, metric, maxDays)));
                    out.push_back(static_cast<uint32_t>(CallSlot<int32_t>(obj, 36, metric, maxDays)));
                    out.push_back(static_cast<uint32_t>(CallSlot<int32_t>(obj, 37, metric, maxDays)));
                }
                out.push_back(CallSlot<uint32_t>(obj, 38, maxDays));
            }
            out.insert(out.end(), gEv.begin(), gEv.end());
            DestroySide(obj);
            return out;
        };
        if (!EqualBlobs(ctx, run(true), run(false), "Metrics")) return;
    }
}

// ---- 7. PruneUnknownIds (0x47bfd0) ----
DIFF_TEST(BusinessInfo_PruneUnknownIds, 0x47bfd0)
{
    shape::StandIn comPatch{0x1ae18d, &GZCOM, &FakeGZCOM};

    const std::vector<std::vector<uint32_t>> knownCases = {
        {},
        {1u, 3u, 0xfffffffeu},              // keeps 1, 3, -2 (sign-extended); drops -1, 2, 4
        {0x0000ffffu},                      // zero-extended 0xffff must NOT match int16_t(-1) -> sign-extended 0xffffffff
        {1u, 2u, 3u, 4u, 0xffffffffu, 0xfffffffeu}, // keeps all -> mDirty must remain 0
    };
    for (size_t c = 0; c < knownCases.size(); ++c) {
        auto run = [&](bool orig) {
            gEv.clear();
            ResetReports(700 + static_cast<uint32_t>(c));
            void *obj = CreateSide(ctx, orig);
            for (int16_t id : {int16_t(-2), int16_t(-1), int16_t(1), int16_t(2), int16_t(3), int16_t(4)}) {
                CallSlot<BusinessRecord *>(obj, 27, uint32_t(static_cast<uint16_t>(id)))->mLoyalty = id * 10;
                CallSlot<BusinessPair *>(obj, 33, uint32_t(static_cast<uint16_t>(id)))->mFairWage = id * 20;
            }
            CallSlot<void>(obj, 15, uint32_t(0)); // clear dirty
            CallSlot<void>(obj, 39, &knownCases[c]);
            Blob out = Snapshot(obj, orig);
            DestroySide(obj);
            return out;
        };
        if (!EqualBlobs(ctx, run(true), run(false), "PruneUnknownIds")) return;
    }
}

// ---- 8. Write (0x47d560), Read (0x47c8a0), ReadLegacy (0x47cdf0) ----
DIFF_TEST(BusinessInfo_Write, 0x47d560)
{
    shape::StandIn comPatch{0x1ae18d, &GZCOM, &FakeGZCOM};
    InitStreamVTables();

    for (uint32_t err : {0u, 1u}) {
        auto run = [&](bool orig) {
            gEv.clear();
            ResetReports(800 + err, 0u, 0x2u); // report #2 refuses cIGZSerializable QI
            void *obj = CreateSide(ctx, orig);
            void *serialFace = static_cast<uint8_t *>(obj) + kSerialFace;

            auto *sum = CallSlot<BusinessSummary *>(obj, 17);
            sum->mRank = 1234;
            sum->mHighestRank = -56;
            sum->mRemoteIncomeDecay = 789;
            sum->mWholesaleMultiplier = 2.5f;
            sum->mFlags = 0xfeedfaceu;

            auto *r1 = CallSlot<BusinessRecord *>(obj, 27, uint32_t(10));
            r1->mLoyalty = 11;
            for (int i = 0; i < 10; ++i) {
                r1->mUsedObjectGuids[i] = 100 + i;
                r1->mUsedServiceIds[i] = 200 + i;
            }
            r1->mNextObjectGuid = 301;
            r1->mNextServiceId = 302;
            r1->mLoyaltyStars = 303;

            auto *p1 = CallSlot<BusinessPair *>(obj, 33, uint32_t(static_cast<uint16_t>(-3)));
            p1->mWageLevel = 77;
            p1->mFairWage = 88;

            CallSlot<void>(obj, 22); // 2nd day (non-serializable)
            CallSlot<void>(obj, 22); // 3rd day (serializable)

            FakeStream s{gOutVT};
            s.error = err;
            const uint8_t ok = CallSlot<uint8_t>(serialFace, 3, &s);
            Blob out;
            out.push_back(ok);
            out.insert(out.end(), gEv.begin(), gEv.end());
            DestroySide(obj);
            return out;
        };
        if (!EqualBlobs(ctx, run(true), run(false), "Write")) return;
    }
}

DIFF_TEST(BusinessInfo_Read, 0x47c8a0)
{
    shape::StandIn comPatch{0x1ae18d, &GZCOM, &FakeGZCOM};
    InitStreamVTables();

    // Test versions 3 and 4, with growing/shrinking history, non-serializable report, and stream error 0/1.
    for (uint32_t version : {3u, 4u}) {
        for (uint32_t err : {0u, 1u}) {
            auto run = [&](bool orig) {
                gEv.clear();
                ResetReports(900 + version * 10 + err, 0u, 0x4u);
                void *obj = CreateSide(ctx, orig);
                void *serialFace = static_cast<uint8_t *>(obj) + kSerialFace;
                // Pre-populate key 5 (overwritten by stream) and key 77 (untouched; proves Read does not clear maps),
                // plus an extra day to test history resize/release.
                CallSlot<BusinessRecord *>(obj, 27, uint32_t(5))->mLoyalty = 999;
                CallSlot<BusinessPair *>(obj, 33, uint32_t(5))->mFairWage = 888;
                CallSlot<BusinessRecord *>(obj, 27, uint32_t(77))->mLoyalty = 771;
                CallSlot<BusinessPair *>(obj, 33, uint32_t(77))->mFairWage = 772;
                CallSlot<void>(obj, 22);

                FakeStream s{gInVT};
                s.error = err;
                // u32: version, summary.mFlags, day0 span, day1 span, day2 span, (v4: rollupCount)
                s.u32Queue = {version, 0xabcdef01u, 2u, 1u, 3u, 9u};
                s.f32Queue = {1.75f};
                // i16: rec keys (5, -4), pair keys (5, 12)
                s.i16Queue = {5, -4, 5, 12};
                // i32: summary(3), recCount(2), rec0(u00, countA=3, 3 vals, countB=2, 2 vals, 54/58/5c),
                //      rec1(u00, countA=0, countB=0, 54/58/5c), pairCount(2), pair0(2), pair1(2), histCount(3)
                s.i32Queue = {
                    500, -10, 20,
                    2,
                    11, 3, 1, 2, 3, 2, 4, 5, 6, 7, 8,
                    22, 0, 0, 9, 10, 11,
                    2,
                    100, 200,
                    300, 400,
                    3,
                };

                const uint8_t ok = CallSlot<uint8_t>(serialFace, 4, &s);
                Blob out;
                out.push_back(ok);
                Blob snap = Snapshot(obj, orig);
                out.insert(out.end(), snap.begin(), snap.end());
                out.insert(out.end(), gEv.begin(), gEv.end());
                DestroySide(obj);
                return out;
            };
            if (!EqualBlobs(ctx, run(true), run(false), "Read")) return;
        }
    }
}

DIFF_TEST(BusinessInfo_ReadLegacy, 0x47cdf0)
{
    shape::StandIn comPatch{0x1ae18d, &GZCOM, &FakeGZCOM};
    InitStreamVTables();

    // Test versions 0, 1 (metricCount loop calling SetMetric) and 2 (QI cIGZSerializable -> Read), plus shrinking history.
    for (uint32_t version : {0u, 1u, 2u}) {
        for (uint32_t err : {0u, 1u}) {
            auto run = [&](bool orig) {
                gEv.clear();
                ResetReports(1000 + version * 10 + err, 0u, 0x2u);
                void *obj = CreateSide(ctx, orig);
                void *serialFace = static_cast<uint8_t *>(obj) + kSerialFace;
                // Pre-populate unrelated key 77 to prove ReadLegacy does not clear existing map entries.
                CallSlot<BusinessRecord *>(obj, 27, uint32_t(77))->mLoyalty = 773;
                CallSlot<BusinessPair *>(obj, 33, uint32_t(77))->mFairWage = 774;
                CallSlot<void>(obj, 22); // 2 days initially; will resize to 2 or 1

                FakeStream s{gInVT};
                s.error = err;
                s.u32Queue = {version, 4u, 2u}; // version, day0 span, day1 span
                s.i16Queue = {7, -2, 7};        // 2 record keys, 1 pair key

                BusinessSummary sumData{42, 43, 44, 3.25f, 45u};
                BusinessRecord rec1{}, rec2{};
                rec1.mLoyalty = 101;
                rec1.mLoyaltyStars = 199;
                rec2.mLoyalty = 202;
                BusinessPair pair1{55, 66};

                auto toBytes = [](const void *p, size_t n) {
                    const auto *b = static_cast<const uint8_t *>(p);
                    return std::vector<uint8_t>(b, b + n);
                };
                s.voidQueue = {
                    toBytes(&sumData, sizeof(sumData)),
                    toBytes(&rec1, sizeof(rec1)),
                    toBytes(&rec2, sizeof(rec2)),
                    toBytes(&pair1, sizeof(pair1)),
                };

                if (version < 2) {
                    // summarySize, recCount, recSize, pairCount, pairSize, histCount, metricCount, metrics...
                    s.i32Queue = {
                        int32_t(sizeof(BusinessSummary)),
                        2, int32_t(sizeof(BusinessRecord)),
                        1, int32_t(sizeof(BusinessPair)),
                        2,
                        3, // metricCount
                        10, 20, 30,
                        40, 50, 60,
                    };
                } else {
                    s.i32Queue = {
                        int32_t(sizeof(BusinessSummary)),
                        2, int32_t(sizeof(BusinessRecord)),
                        1, int32_t(sizeof(BusinessPair)),
                        2,
                    };
                }

                const uint8_t ok = CallSlot<uint8_t>(serialFace, 4, &s);
                Blob out;
                out.push_back(ok);
                Blob snap = Snapshot(obj, orig);
                out.insert(out.end(), snap.begin(), snap.end());
                out.insert(out.end(), gEv.begin(), gEv.end());
                DestroySide(obj);
                return out;
            };
            if (!EqualBlobs(ctx, run(true), run(false), "ReadLegacy")) return;
        }
    }
}

// ---- 9. DeletingDestructor (0x47bdc0, +8 thunk 0x47bdb6) ----
DIFF_TEST(BusinessInfo_DeletingDestructor, 0x47bdc0)
{
    shape::StandIn comPatch{0x1ae18d, &GZCOM, &FakeGZCOM};

    auto run = [&](bool orig) {
        gEv.clear();
        ResetReports(1100);
        void *obj = CreateSide(ctx, orig);
        // Populate heap string, both maps, and multiple days to exercise every container destructor path.
        cRZString longName("Long heap-allocated business info name for destructor test");
        CallSlot<void>(obj, 13, static_cast<const cIGZString *>(&longName));
        for (int16_t i = -3; i <= 3; ++i) {
            CallSlot<BusinessRecord *>(obj, 27, uint32_t(static_cast<uint16_t>(i)))->mLoyalty = i;
            CallSlot<BusinessPair *>(obj, 33, uint32_t(static_cast<uint16_t>(i)))->mFairWage = i * 5;
        }
        CallSlot<void>(obj, 22);
        CallSlot<void>(obj, 22);

        gEv.clear();
        DestroySide(obj); // calls +8 face slot 3 (0x47bdb6 -> 0x47bdc0) with flags=1
        Blob out = gEv;
        for (size_t i = 0; i < gNextReport && i < kReportPoolSize; ++i) {
            out.push_back(gReports[i].refCount);
        }
        return out;
    };
    if (!EqualBlobs(ctx, run(true), run(false), "DeletingDestructor")) return;
}

// ---- 10. Standalone malformed-save UB guards (ours only; original overflows/underflows) ----
DIFF_TEST(BusinessInfo_MalformedSaveGuards, 0x47c8a0)
{
    shape::StandIn comPatch{0x1ae18d, &GZCOM, &FakeGZCOM};
    InitStreamVTables();

    // 1. Read with countA = 12, countB = 12 (> kUsedCount = 10): consumes all 12+12 values without overwriting
    //    the three words after them, and leaves mHistory empty with mRollupCount = 3 to test ComputeMetricDayLimit guard.
    {
        gEv.clear();
        ResetReports(1200);
        auto *info = Info::Create();
        void *serialFace = static_cast<uint8_t *>(static_cast<void *>(info)) + kSerialFace;

        FakeStream s{gInVT};
        s.u32Queue = {4u, 0x11112222u, 3u}; // version=4, summary.u10, rollupCount=3
        s.f32Queue = {1.5f};
        s.i16Queue = {9};
        s.i32Queue = {
            10, 20, 30,                                                  // summary
            1,                                                           // recCount=1
            100,                                                         // u00
            12, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 991, 992,                 // countA=12 (last 2 discarded)
            12, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 993, 994,        // countB=12 (last 2 discarded)
            540, 580, 590,                                               // u54, u58, u5c
            0,                                                           // pairCount=0
            0,                                                           // histCount=0 (empty history!)
        };
        if (!CallSlot<uint8_t>(serialFace, 4, &s)) {
            ctx.Fail("Malformed Read returned false");
            DestroySide(info);
            return;
        }
        if (s.i32Pos != s.i32Queue.size()) {
            ctx.Fail("Malformed Read did not consume exact stream i32 count (%zu != %zu)", s.i32Pos, s.i32Queue.size());
            DestroySide(info);
            return;
        }
        const BusinessRecord *rec = info->FindRecord(9);
        if (!rec || rec->mUsedObjectGuids[0] != 1 || rec->mUsedObjectGuids[9] != 10 ||
            rec->mUsedServiceIds[0] != 11 || rec->mUsedServiceIds[9] != 20 ||
            rec->mNextObjectGuid != 540 || rec->mNextServiceId != 580 || rec->mLoyaltyStars != 590) {
            ctx.Fail("Malformed Read corrupted BusinessRecord fields");
            DestroySide(info);
            return;
        }
        // Empty history + mRollupCount=3 with maxDays=5 must return defaults (no underflow / null deref).
        if (info->GetMinMetric(0, 5) != INT_MAX || info->GetMaxMetric(0, 5) != INT_MIN ||
            info->GetSumMetric(0, 5) != 0 || info->GetTotalDays(5) != 0) {
            ctx.Fail("Empty-history + rollup metric guard failed");
            DestroySide(info);
            return;
        }
        DestroySide(info);
    }

    // 2. ReadLegacy with oversized summarySize/recordSize/pairSize (> sizeof): consumes full sizes without overflow.
    {
        gEv.clear();
        ResetReports(1201);
        auto *info = Info::Create();
        void *serialFace = static_cast<uint8_t *>(static_cast<void *>(info)) + kSerialFace;

        constexpr size_t kExtra = 16;
        BusinessSummary sumData{71, 72, 73, 2.25f, 74u};
        BusinessRecord recData{};
        recData.mLoyalty = 81;
        recData.mLoyaltyStars = 89;
        BusinessPair pairData{91, 92};

        auto padBytes = [](const void *p, size_t n, uint8_t fill) {
            std::vector<uint8_t> buf(n + kExtra, fill);
            std::memcpy(buf.data(), p, n);
            return buf;
        };

        FakeStream s{gInVT};
        s.u32Queue = {2u}; // version=2 (ReadLegacy)
        s.i16Queue = {15, 16};
        s.voidQueue = {
            padBytes(&sumData, sizeof(sumData), 0xaa),
            padBytes(&recData, sizeof(recData), 0xbb),
            padBytes(&pairData, sizeof(pairData), 0xcc),
        };
        s.i32Queue = {
            int32_t(sizeof(BusinessSummary) + kExtra),
            1, int32_t(sizeof(BusinessRecord) + kExtra),
            1, int32_t(sizeof(BusinessPair) + kExtra),
            0, // histCount=0
        };
        if (!CallSlot<uint8_t>(serialFace, 4, &s)) {
            ctx.Fail("Malformed ReadLegacy returned false");
            DestroySide(info);
            return;
        }
        if (s.voidPos != 3 || info->GetSummary()->mRank != 71 || info->GetSummary()->mFlags != 74u ||
            !info->FindRecord(15) || info->FindRecord(15)->mLoyalty != 81 ||
            info->FindRecord(15)->mLoyaltyStars != 89 ||
            !info->FindPair(16) || info->FindPair(16)->mFairWage != 92) {
            ctx.Fail("Malformed ReadLegacy clamped copy mismatch");
            DestroySide(info);
            return;
        }
        DestroySide(info);
    }
}
