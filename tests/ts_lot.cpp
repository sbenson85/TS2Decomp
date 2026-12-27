// cTSLot and cTSLotStats (lane 261212z, world-lot WL-P2a) differential tests against the original image.
//
// Five tests covering every cTSLot and cTSLotStats function (17 RVAs, plus folded shared_vf_* overrides through our
// vtables):
//   TSLot_Lifecycle (0x499e60 Create, 0x499aa0 DeletingDestructor, 0x49a0b0 QueryInterface, 0x49a102 +4 QI thunk,
//     0x49a290 Release, 0x49a2a7 +4 Release thunk, 0x499f50 GetGZCLSID, 0x49a090 Init, 0x49a2c0 Shutdown,
//     0x49a2b0 SetName; plus folded 0x145260/0x1448e9 AddRef and 0x158f90 GetName):
//     - Factory Create (0x499e60) verified against our cTSLot::Create(): vtables +0 (0xdcb6bc) and +4 (0xdcb6f4) via
//       vtpair::IsTableOf, mRefCount == 0, mUnidentified0C == 0, mMessageIds == {0x89, 0x8b, 0x8f, 0xcd94c8ee}, empty
//       mName. (The original factory leaves the tail dword +0x38 uninitialised, so those 4 bytes are not compared.)
//     - GetGZCLSID == 0x484f5553.
//     - QueryInterface on both +0 and +4 faces for cIGZUnknown (1), cITSLot (0x1aa137f4), cIGZSerializable (0xe4fda3d4),
//       cIGZMessageTarget2 (0x452294aa), and boundary unknown IIDs; verifies returned face pointer, refcount increment,
//       and untouched out-pointer on failure.
//     - AddRef / Release on both +0 and +4 faces across counts 0..4 and down to 0, verifying FreeRecorder frees.
//     - Deleting destructor flags=0 (destroy in place) and flags=1 (via Release to 0, destroy + free 0x3c) with short
//       SSO and heap names.
//     - GetName / SetName across empty, short, and long (>15-byte heap) strings.
//     - Init / Shutdown message-server notification registration/unregistration of the +4 face for all 4 message IDs.
//   TSLot_Serialize (0x49a2e0 Write, 0x49a140 Read):
//     - Write: verifies SetMetadata receives a cRZVariant(0x55), SetUint32(0x484f5553, 0x55, 0), SetGZStr(&mName), and
//       return value (!GetError() low byte, tested with 0, 1, and 0x5a).
//     - Read: exercises every version and CLSID boundary (0x00, 0x12, 0x13, 0x25, 0x26, 0x3e, 0x3f, 0x47, 0x48, 0x55;
//       matching vs mismatched CLSID; legacy 0x3b2271c0 QI true vs false; 0 vs 12 GetSint32 reads; GetError 0/1).
//   TSLot_GetLotStats (0x499f60 cTSLot::GetLotStats, 0x49a110 cTSLotStats::QueryInterface, 0x499b20
//     cTSLotStats::DeletingDestructor; plus folded AddRef 0x148fb0, Release 0x44cc60, and all 16 getters/setters):
//     - Tests world widths across size-class boundaries (-1, 0, 39, 40, 49, 50, 60), varying level counts, null vs
//       non-null active family (CountMembers(3)), GetFamilyManager call, and AccumulateLotStats mutation of stats.
//     - Verifies returned cTSLotStats vtable (0xdcb708 via vtpair::IsTableOf), refcount == 1, all 8 fields, QI for
//       1 / 0x1aa13888 / unknown IIDs, AddRef/Release teardown, all 16 getter/setter slots, and deleting dtor flags 0/1.
//   TSLot_UpdateLotMetrics (0x499b50 cTSLot::UpdateLotMetrics):
//     - Uses lotfx::Scope with a real planted cWorldDB (at 0x10cc45c) so the three original_calls (0x7ddeb0, 0x7df930,
//       0x7e2c80) run identically on both sides.
//     - Covers deck/flagD combinations, null vs non-null family, IsLotFlagsLocked false vs true with distinct
//       (hasFlagA, hasFlagB, hasFlagC) triples, null vs non-null lotInfo (GetInnerBounds rects), and world width
//       truncation to uint16_t.
//   TSLot_DoMessage (0x499d00 cTSLot::DoMessage):
//     - Covers null message, non-standard message (QI 0x65297976 false), messages 0x89 / 0x8b / 0xcd94c8ee (dispatching
//       UpdateLotMetrics through vtable slot 11), message 0x8f (null object, non-person ObjectKind 1/3, person with
//       QI 0x5a69d3d5 false, person with GetPersonData(0x20, 1) == 0 vs nonzero, RefreshLotFlags before person Release),
//       and unhandled message types (0x00, 0x88, 0x8a, 0x8c, 0x90, 0xcd94c8ed, 0xcd94c8ef, 0xffffffff).
//
// Narrowings (docs/verification.md):
//   - Original Create (0x499e60) does not write offset +0x38 of the 0x3c-byte object; our constructor zero-initialises
//     mUnidentified38, so the lifecycle comparison checks offsets 0x00..0x37.
//   - Original does not null-check out pointers (QueryInterface, GetLotStats), stream (Write, Read), or singleton
//     services (TSGlobals, GetWorldDB, CachedWorldDB, GetObjectTable, GetGameStateController, GetSimulator,
//     GetNeighborhood); tests supply valid non-null pointers for these contracts.
#include "difftest.h"
#include "free_recorder.h"
#include "lotfx.h"
#include "vt_pairs.h"

#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "rz/cRZString.h"
#include "rz/cRZVariant.h"
#include "ts/cITSPersistDBRecord.h"
#include "ts/cTSLot.h"
#include "world/WorldLotQueries.h"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

extern "C" const uint8_t ts2_cTSLot_vftable;
extern "C" const uint8_t ts2_cTSLot_target_vftable;
extern "C" const uint8_t ts2_cTSLotStats_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSLot_vftable=??_7cTSLot@@6BcITSLot@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSLot_target_vftable=??_7cTSLot@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSLotStats_vftable=??_7cTSLotStats@@6B@")

namespace {

const vtpair::Entry kLotPairs[] = {
    {"cTSLot", cTSLot::kVTable, [] { return static_cast<const void *>(&ts2_cTSLot_vftable); }},
    {"cTSLot (message target)", cTSLot::kMessageTargetVTable,
     [] { return static_cast<const void *>(&ts2_cTSLot_target_vftable); }},
    {"cTSLotStats", cTSLotStats::kVTable, [] { return static_cast<const void *>(&ts2_cTSLotStats_vftable); }},
};
REGISTER_VT_PAIRS(kLotPairs);

constexpr uint32_t kWorldDBGetterCell = 0x10cc298; // GetWorldDB() 0x20e0b2
constexpr uint32_t kUnknownIid = 0x00000001;
constexpr uint32_t kSerializableIid = 0xe4fda3d4;
constexpr uint32_t kMessageTarget2Iid = 0x452294aa;
constexpr uint32_t kPersistDBRecordIid = 0x3b2271c0;
constexpr uint32_t kPersonIid = 0x5a69d3d5;
constexpr uint32_t kLotBlockTag = 0x77000000;
constexpr int32_t kInitialFakeRefs = 1000; // svcfx::Obj::Reset initialises refs to 1000

using lotfx::F;
using svcfx::P;

// Four free fake slots past lotfx::kFirstFree (20..23), partitioned per test so no lotfx slot is aliased.
enum : unsigned {
    kFakeGsc = lotfx::kFirstFree,
    kFakeFamily,
    kFakeSim,
    kFakeLotInfo,
    // Disjoint per-test aliases within the same free range 20..23:
    kFakeWorldStats = kFakeSim,      // TSLot_GetLotStats (no kFakeSim/kFakeLotInfo)
    kFakeStdMsg = kFakeFamily,       // TSLot_DoMessage (no kFakeFamily)
    kFakePersonFace = kFakeLotInfo,  // TSLot_DoMessage (no kFakeLotInfo)
};
static_assert(kFakeLotInfo < svcfx::kFakes, "fake indices within svcfx::kFakes");

using CreateLotFn = cTSLot *(__cdecl *)();
using DeletingDtorLotFn = cTSLot *(__fastcall *)(cTSLot *, void *, uint32_t);
using DeletingDtorStatsFn = cTSLotStats *(__fastcall *)(cTSLotStats *, void *, uint32_t);

uint32_t ReadVTableWord(const void *obj)
{
    uint32_t word = 0;
    std::memcpy(&word, obj, sizeof(word));
    return word;
}

std::vector<uint32_t> CollectMessageIds(const cTSLot *lot)
{
    return std::vector<uint32_t>(lot->mMessageIds.begin(), lot->mMessageIds.end());
}

bool CheckLotHeaderAndFields(const cTSLot *orig, const cTSLot *ours, const char *label)
{
    const uint32_t origVt0 = ReadVTableWord(orig);
    const uint32_t oursVt0 = ReadVTableWord(ours);
    const uint32_t origVt4 = ReadVTableWord(static_cast<const cIGZMessageTarget2 *>(orig));
    const uint32_t oursVt4 = ReadVTableWord(static_cast<const cIGZMessageTarget2 *>(ours));

    if (!vtpair::IsTableOf(origVt0, vtpair::Side::Original, cTSLot::kVTable) ||
        !vtpair::IsTableOf(oursVt0, vtpair::Side::Ours, cTSLot::kVTable)) {
        std::printf("%s: +0 vtable mismatch orig=%#x ours=%#x\n", label, origVt0, oursVt0);
        return false;
    }
    if (!vtpair::IsTableOf(origVt4, vtpair::Side::Original, cTSLot::kMessageTargetVTable) ||
        !vtpair::IsTableOf(oursVt4, vtpair::Side::Ours, cTSLot::kMessageTargetVTable)) {
        std::printf("%s: +4 vtable mismatch orig=%#x ours=%#x\n", label, origVt4, oursVt4);
        return false;
    }
    if (orig->mRefCount != ours->mRefCount || orig->mUnidentified0C != ours->mUnidentified0C) {
        std::printf("%s: fields mismatch ref=%u/%u u0c=%u/%u\n", label, orig->mRefCount, ours->mRefCount,
                    orig->mUnidentified0C, ours->mUnidentified0C);
        return false;
    }
    if (CollectMessageIds(orig) != CollectMessageIds(ours)) {
        std::printf("%s: mMessageIds mismatch\n", label);
        return false;
    }
    if (orig->mName.mString != ours->mName.mString || orig->mName.mRefCount != ours->mName.mRefCount) {
        std::printf("%s: mName mismatch '%s'/%u vs '%s'/%u\n", label, orig->mName.mString.c_str(),
                    orig->mName.mRefCount, ours->mName.mString.c_str(), ours->mName.mRefCount);
        return false;
    }
    return true;
}

// ---- Recording fake output stream ----

class FakeOStream final : public ifaces::cIGZOStream {
public:
    uint8_t mError = 0;
    std::vector<std::string> mLog;

    bool QueryInterface(uint32_t, void *) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    void Flush() override {}
    uint8_t SetSint8(int8_t) override { return 1; }
    uint8_t SetUint8(uint8_t) override { return 1; }
    uint8_t SetSint16(int16_t) override { return 1; }
    uint8_t SetUint16(uint16_t) override { return 1; }
    uint8_t SetSint32(int32_t) override { return 1; }
    uint8_t SetUint32(uint32_t value) override
    {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "SetUint32(%#x)", value);
        mLog.push_back(buf);
        return 1;
    }
    uint8_t SetSint64(int64_t) override { return 1; }
    uint8_t SetUint64(uint64_t) override { return 1; }
    uint8_t SetFloat32(float) override { return 1; }
    uint8_t SetFloat64(double) override { return 1; }
    uint8_t SetRZCharStr(const char *) override { return 1; }
    uint8_t SetGZStr(void *value) override
    {
        auto *str = static_cast<cIGZString *>(value);
        mLog.push_back(std::string("SetGZStr(") + (str ? str->ToChar() : "<null>") + ")");
        return 1;
    }
    uint32_t SetGZSerializable(void *) override { return 1; }
    uint32_t SetVoid(const void *, uint32_t) override { return 1; }
    uint8_t GetError() override
    {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "GetError()->%u", mError);
        mLog.push_back(buf);
        return mError;
    }
    void *SetMetadata(void *metadata) override
    {
        uint32_t val = 0;
        if (auto *v = static_cast<cIGZVariant *>(metadata)) {
            v->AddRef();
            val = v->ValUint32();
            v->Release();
        }
        char buf[64];
        std::snprintf(buf, sizeof(buf), "SetMetadata(%#x)", val);
        mLog.push_back(buf);
        return nullptr;
    }
    void *GetMetadata() override { return nullptr; }
    void *DeletingDestructor(uint32_t) override { return this; }
    bool SetByteOrder(uint32_t) override { return true; }
    bool Reset() override { return true; }
};

// ---- Recording fake persist DB record for legacy Read ----

class FakePersistRecord final : public cITSPersistDBRecord {
public:
    uint32_t mRefCount = 0;
    std::string mPaddedText;
    std::vector<std::string> *mLog = nullptr;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        ++mRefCount;
        if (mLog) mLog->push_back("Record::AddRef");
        return mRefCount;
    }
    uint32_t Release() override
    {
        if (mRefCount > 0) --mRefCount;
        if (mLog) mLog->push_back("Record::Release");
        return mRefCount;
    }
    cIGZOStream *GetOStream() override { return nullptr; }
    cIGZIStream *GetIStream() override { return nullptr; }
    cIGZSerializableStream *GetSerializableStream() override { return nullptr; }
    cIGZPersistDBRecord *GetPersistDBRecord() override { return nullptr; }
    bool SetByteOrder(uint32_t) override { return true; }
    bool Reset() override { return true; }
    uint8_t *GetData() override { return nullptr; }
    uint32_t GetDataSize() override { return 0; }
    uint8_t *GetRawData() override { return nullptr; }
    uint32_t GetHeaderSize() override { return 0; }
    void SetHeaderSize(uint32_t) override {}
    void SetDataSize(uint32_t) override {}
    uint32_t GetDataLength() override { return 0; }
    uint32_t SetDataPosition(uint32_t) override { return 0; }
    uint32_t GetDataPosition() override { return 0; }
    uint32_t SetVoid(const void *, uint32_t) override { return 0; }
    bool Fill(uint8_t, uint32_t) override { return true; }
    bool GetPaddedCString(cIGZString *out) override
    {
        if (mLog) mLog->push_back("Record::GetPaddedCString");
        out->FromChar(mPaddedText.c_str());
        return true;
    }
    bool Resize(uint32_t) override { return true; }
    bool SetName(const cIGZString &) override { return true; }
    bool GetName(cIGZString *) override { return true; }
    const cGZPersistResourceKey &GetKey() const override
    {
        static const cGZPersistResourceKey kZero{};
        return kZero;
    }
    void SetKey(const cGZPersistResourceKey &) override {}
    void SetMarker(uint8_t) override {}
    uint8_t GetMarker() override { return 0; }
};

// ---- Recording fake input stream ----

class FakeIStream final : public ifaces::cIGZIStream {
public:
    std::vector<uint32_t> mU32Queue;
    size_t mU32Pos = 0;
    std::string mStrText;
    bool mAllowRecordQI = false;
    FakePersistRecord mRecord;
    uint8_t mError = 0;
    uint32_t mSint32Reads = 0;
    std::vector<std::string> mLog;

    bool QueryInterface(uint32_t riid, void *out) override
    {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "QI(%#x)", riid);
        mLog.push_back(buf);
        if (mAllowRecordQI && riid == kPersistDBRecordIid) {
            mRecord.mLog = &mLog;
            mRecord.AddRef();
            *static_cast<cITSPersistDBRecord **>(out) = &mRecord;
            return true;
        }
        return false;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t Skip(uint32_t) override { return 0; }
    bool GetSint8(void *) override { return true; }
    uint8_t GetUint8(uint8_t *) override { return 1; }
    uint8_t GetSint16(int16_t *) override { return 1; }
    uint8_t GetUint16(uint16_t *) override { return 1; }
    uint8_t GetSint32(int32_t *out) override
    {
        ++mSint32Reads;
        *out = static_cast<int32_t>(mSint32Reads * 17);
        mLog.push_back("GetSint32");
        return 1;
    }
    uint8_t GetUint32(uint32_t *out) override
    {
        const uint32_t v = mU32Pos < mU32Queue.size() ? mU32Queue[mU32Pos++] : 0;
        *out = v;
        char buf[64];
        std::snprintf(buf, sizeof(buf), "GetUint32()->%#x", v);
        mLog.push_back(buf);
        return 1;
    }
    bool GetSint64(void *) override { return true; }
    bool GetUint64(uint64_t *) override { return true; }
    uint8_t GetFloat32(float *) override { return 1; }
    bool GetFloat64(void *) override { return true; }
    uint8_t GetRZCharStr(char *, uint32_t) override { return 1; }
    bool GetGZStr(void *out) override
    {
        mLog.push_back("GetGZStr");
        static_cast<cIGZString *>(out)->FromChar(mStrText.c_str());
        return true;
    }
    uint32_t GetGZSerializable(void *) override { return 1; }
    bool GetVoid(void *, uint32_t) override { return true; }
    uint8_t GetError() override
    {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "GetError()->%u", mError);
        mLog.push_back(buf);
        return mError;
    }
    void SetMetadata(void *metadata) override
    {
        uint32_t val = 0;
        if (auto *v = static_cast<cIGZVariant *>(metadata)) {
            v->AddRef();
            val = v->ValUint32();
            v->Release();
        }
        char buf[64];
        std::snprintf(buf, sizeof(buf), "SetMetadata(%#x)", val);
        mLog.push_back(buf);
    }
    void *GetMetadata() override { return nullptr; }
    void *DeletingDestructor(uint32_t) override { return this; }
    bool SetByteOrder(uint32_t) override { return true; }
    bool Reset() override { return true; }
};

// Minimal fake cTSObject implementing slot 0 (QueryInterface) and slot 98 (ObjectKind) for DoMessage(0x8f).
struct FakePersonObjBase {
    virtual bool QueryInterface(uint32_t riid, void **out) = 0; // slot 0
#define PAD_SLOT(n) virtual void Pad##n() {}
#define PAD_10(b)                                                                                                      \
    PAD_SLOT(b##0) PAD_SLOT(b##1) PAD_SLOT(b##2) PAD_SLOT(b##3) PAD_SLOT(b##4)                                         \
    PAD_SLOT(b##5) PAD_SLOT(b##6) PAD_SLOT(b##7) PAD_SLOT(b##8) PAD_SLOT(b##9)
    PAD_SLOT(1) PAD_SLOT(2) PAD_SLOT(3) PAD_SLOT(4) PAD_SLOT(5) PAD_SLOT(6) PAD_SLOT(7) PAD_SLOT(8) PAD_SLOT(9)
    PAD_10(1) PAD_10(2) PAD_10(3) PAD_10(4) PAD_10(5) PAD_10(6) PAD_10(7) PAD_10(8)
    PAD_SLOT(90) PAD_SLOT(91) PAD_SLOT(92) PAD_SLOT(93) PAD_SLOT(94) PAD_SLOT(95) PAD_SLOT(96) PAD_SLOT(97)
#undef PAD_10
#undef PAD_SLOT
    virtual int32_t ObjectKind() = 0; // slot 98
};

struct FakePersonObj final : public FakePersonObjBase {
    int32_t mKind = 0;
    bool mQiPersonOk = false;

    bool QueryInterface(uint32_t riid, void **out) override
    {
        svcfx::Ev(0x7001);
        svcfx::Ev(riid);
        if (mQiPersonOk && riid == kPersonIid) {
            ++F(kFakePersonFace).refs;
            *out = &F(kFakePersonFace);
            return true;
        }
        return false;
    }
    int32_t ObjectKind() override
    {
        svcfx::Ev(0x7002);
        svcfx::Ev(static_cast<uint32_t>(mKind));
        return mKind;
    }
};

// Custom callback state for non-capturing svcfx::Custom handlers.
struct StatsAccumState {
    uint32_t addScore = 0;
    uint32_t addObjects = 0;
} gStatsAccum;

uint32_t HandleAccumulateLotStats(svcfx::Obj *, uint32_t *a)
{
    auto *st = static_cast<cITSLotStats *>(std::bit_cast<void *>(a[0]));
    st->SetObjectScore(st->GetObjectScore() + gStatsAccum.addScore);
    st->SetObjectCount(st->GetObjectCount() + gStatsAccum.addObjects);
    return 0;
}

struct MetricsCallbackState {
    int32_t furnished = 0;
    int32_t unfurnished = 0;
    uint8_t flagA = 0;
    uint8_t flagB = 0;
    uint8_t flagC = 0;
    uint8_t flagD = 0;
    int32_t rect[4] = {};
    int32_t archValue = 0;
    bool hasDeck = false;
    int32_t landValue = 0;
} gMetricsState;

int32_t __cdecl StandComputeArchValue()
{
    svcfx::Ev(0x7101);
    return gMetricsState.archValue;
}

bool __cdecl StandHasDeckFoundation()
{
    svcfx::Ev(0x7102);
    return gMetricsState.hasDeck;
}

int32_t __cdecl StandComputeLandValue(int32_t dx, int32_t dy)
{
    svcfx::Ev(0x7103);
    svcfx::Ev(static_cast<uint32_t>(dx));
    svcfx::Ev(static_cast<uint32_t>(dy));
    return gMetricsState.landValue;
}

uint32_t HandleComputeLotObjectMetrics(svcfx::Obj *, uint32_t *a)
{
    *static_cast<int32_t *>(std::bit_cast<void *>(a[0])) = gMetricsState.furnished;
    *static_cast<int32_t *>(std::bit_cast<void *>(a[1])) = gMetricsState.unfurnished;
    *static_cast<uint8_t *>(std::bit_cast<void *>(a[2])) = gMetricsState.flagA;
    *static_cast<uint8_t *>(std::bit_cast<void *>(a[3])) = gMetricsState.flagB;
    *static_cast<uint8_t *>(std::bit_cast<void *>(a[4])) = gMetricsState.flagC;
    *static_cast<uint8_t *>(std::bit_cast<void *>(a[5])) = gMetricsState.flagD;
    return 0;
}

uint32_t HandleGetInnerBounds(svcfx::Obj *, uint32_t *a)
{
    std::memcpy(std::bit_cast<void *>(a[0]), gMetricsState.rect, sizeof(gMetricsState.rect));
    return 0;
}

uint32_t HandleFamilyFlagByte(svcfx::Obj *, uint32_t *a)
{
    // cTSFamily::SetFlagBit0/1/3 take uint8_t; the original pushes a stack dword whose upper 24 bits are uninitialised.
    svcfx::Ev(a[0] & 0xffu);
    return 0;
}

struct FakeMessage final : public cIGZUnknown {
    bool mQiStdOk = false;

    bool QueryInterface(uint32_t riid, void **out) override
    {
        svcfx::Ev(0x7003);
        svcfx::Ev(riid);
        if (mQiStdOk && riid == cIGZMessage2Standard::kIid) {
            ++F(kFakeStdMsg).refs;
            *out = &F(kFakeStdMsg);
            return true;
        }
        return false;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
};

} // namespace

// 0x499e60, 0x499aa0, 0x49a0b0, 0x49a102, 0x49a290, 0x49a2a7, 0x499f50, 0x49a090, 0x49a2c0, 0x49a2b0
DIFF_TEST(TSLot_Lifecycle, 0x499e60)
{
    lotfx::Scope scope;
    auto origCreate = ctx.Original<CreateLotFn>(0x499e60);

    cTSLot *orig = nullptr;
    cTSLot *ours = nullptr;
    svcfx::Blob origLog, oursLog;

    for (int side = 0; side < 2; ++side) {
        lotfx::Build();
        cTSLot *lot = (side == 0) ? origCreate() : cTSLot::Create();
        if (side == 0) orig = lot;
        else ours = lot;

        if (!lot) {
            ctx.Fail("Create returned null on side %d", side);
            return;
        }
        svcfx::AddRange(lot, sizeof(cTSLot), kLotBlockTag);

        if (lot->GetGZCLSID() != cTSLot::kCLSID) {
            ctx.Fail("GetGZCLSID=%#x", lot->GetGZCLSID());
            return;
        }

        const bool initOk = lot->Init();
        const bool shutOk = lot->Shutdown();
        if (!initOk || !shutOk) {
            ctx.Fail("Init=%d Shutdown=%d", initOk, shutOk);
            return;
        }
        if (side == 0) origLog = svcfx::gEv;
        else oursLog = svcfx::gEv;
    }

    if (!CheckLotHeaderAndFields(orig, ours, "Create")) {
        ctx.Fail("Create header/fields mismatch");
        return;
    }
    if (origLog != oursLog || origLog.empty()) {
        ctx.Fail("notification log mismatch orig=%zu ours=%zu", origLog.size(), oursLog.size());
        return;
    }

    // QueryInterface on both +0 and +4 faces.
    const uint32_t kTestIids[] = {
        kUnknownIid, cITSLot::kIid, kSerializableIid, kMessageTarget2Iid, 0x00000000, 0x00000002, 0x1aa137f3,
        0x1aa137f5,  0x452294a9,    0x452294ab,       0xe4fda3d3,         0xe4fda3d5, 0xffffffff,
    };
    for (int face = 0; face < 2; ++face) {
        cIGZUnknown *uOrig = (face == 0) ? static_cast<cIGZUnknown *>(static_cast<cITSLot *>(orig))
                                         : static_cast<cIGZUnknown *>(static_cast<cIGZMessageTarget2 *>(orig));
        cIGZUnknown *uOurs = (face == 0) ? static_cast<cIGZUnknown *>(static_cast<cITSLot *>(ours))
                                         : static_cast<cIGZUnknown *>(static_cast<cIGZMessageTarget2 *>(ours));
        for (uint32_t iid : kTestIids) {
            void *outOrig = static_cast<void *>(&orig);
            void *outOurs = static_cast<void *>(&ours);
            const bool rOrig = uOrig->QueryInterface(iid, &outOrig);
            const bool rOurs = uOurs->QueryInterface(iid, &outOurs);
            if (rOrig != rOurs || orig->mRefCount != ours->mRefCount) {
                ctx.Fail("QI(face=%d, %#x) mismatch r=%d/%d ref=%u/%u", face, iid, rOrig, rOurs, orig->mRefCount,
                         ours->mRefCount);
                return;
            }
            if (rOrig) {
                const ptrdiff_t offOrig = static_cast<const uint8_t *>(outOrig) -
                                          static_cast<const uint8_t *>(static_cast<const void *>(orig));
                const ptrdiff_t offOurs = static_cast<const uint8_t *>(outOurs) -
                                          static_cast<const uint8_t *>(static_cast<const void *>(ours));
                if (offOrig != offOurs) {
                    ctx.Fail("QI(face=%d, %#x) offset mismatch %td/%td", face, iid, offOrig, offOurs);
                    return;
                }
            } else if (outOrig != static_cast<void *>(&orig) || outOurs != static_cast<void *>(&ours)) {
                ctx.Fail("QI(face=%d, %#x) overwrote out on false", face, iid);
                return;
            }
        }
    }

    // GetName / SetName across short, heap (>15), and empty strings.
    const char *kNames[] = {"LotA", "A very long lot name exceeding sixteen bytes", "", "Short"};
    for (const char *text : kNames) {
        cRZString src(text);
        orig->SetName(src);
        ours->SetName(src);
        if (std::strcmp(orig->GetName()->ToChar(), ours->GetName()->ToChar()) != 0 ||
            std::strcmp(ours->GetName()->ToChar(), text) != 0) {
            ctx.Fail("SetName('%s') mismatch '%s' vs '%s'", text, orig->GetName()->ToChar(), ours->GetName()->ToChar());
            return;
        }
    }

    // AddRef / Release through both +0 and +4 faces down to 0, verifying frees.
    const uint32_t addOrig0 = orig->AddRef();
    const uint32_t addOurs0 = ours->AddRef();
    const uint32_t addOrig4 = static_cast<cIGZMessageTarget2 *>(orig)->AddRef();
    const uint32_t addOurs4 = static_cast<cIGZMessageTarget2 *>(ours)->AddRef();
    if (addOrig0 != addOurs0 || addOrig4 != addOurs4 || orig->mRefCount != ours->mRefCount) {
        ctx.Fail("AddRef mismatch");
        return;
    }

    cRZString longName("LongLotNameThatAllocatesHeapBufferForDestructor");
    orig->SetName(longName);
    ours->SetName(longName);

    while (orig->mRefCount > 1) {
        const bool useTarget = (orig->mRefCount & 1) != 0;
        const uint32_t rOrig = useTarget ? static_cast<cIGZMessageTarget2 *>(orig)->Release() : orig->Release();
        const uint32_t rOurs = useTarget ? static_cast<cIGZMessageTarget2 *>(ours)->Release() : ours->Release();
        if (rOrig != rOurs || orig->mRefCount != ours->mRefCount) {
            ctx.Fail("Release step mismatch %u/%u", rOrig, rOurs);
            return;
        }
    }
    {
        size_t freesOrig = 0, freesOurs = 0;
        {
            difftest::FreeRecorder rec;
            const uint32_t rOrig = static_cast<cIGZMessageTarget2 *>(orig)->Release();
            freesOrig = rec.Count();
            if (rOrig != 0) {
                ctx.Fail("final Release orig returned %u", rOrig);
                return;
            }
        }
        {
            difftest::FreeRecorder rec;
            const uint32_t rOurs = static_cast<cIGZMessageTarget2 *>(ours)->Release();
            freesOurs = rec.Count();
            if (rOurs != 0) {
                ctx.Fail("final Release ours returned %u", rOurs);
                return;
            }
        }
        if (freesOrig != freesOurs || freesOrig == 0) {
            ctx.Fail("final Release(+4) free count %zu vs %zu", freesOrig, freesOurs);
            return;
        }
    }

    // Release from mRefCount == 0 on +0 face.
    {
        cTSLot *o0 = origCreate();
        cTSLot *u0 = cTSLot::Create();
        size_t fOrig = 0, fOurs = 0;
        {
            difftest::FreeRecorder rec;
            if (o0->Release() != 0) {
                ctx.Fail("Release(0) orig nonzero");
                return;
            }
            fOrig = rec.Count();
        }
        {
            difftest::FreeRecorder rec;
            if (u0->Release() != 0) {
                ctx.Fail("Release(0) ours nonzero");
                return;
            }
            fOurs = rec.Count();
        }
        if (fOrig != fOurs || fOrig == 0) {
            ctx.Fail("Release(count=0) free count %zu vs %zu", fOrig, fOurs);
            return;
        }
    }

    // Deleting destructor flags=0 (no operator delete on object).
    {
        auto origDtor = ctx.Original<DeletingDtorLotFn>(0x499aa0);
        cTSLot *o1 = origCreate();
        o1->SetName(longName);
        size_t fOrig0 = 0;
        {
            difftest::FreeRecorder rec;
            origDtor(o1, nullptr, 0);
            fOrig0 = rec.Count();
        }
        ::operator delete(o1);

        alignas(cTSLot) uint8_t buf[sizeof(cTSLot)];
        cTSLot *u1 = new (buf) cTSLot();
        u1->SetName(longName);
        size_t fOurs0 = 0;
        {
            difftest::FreeRecorder rec;
            u1->~cTSLot();
            fOurs0 = rec.Count();
        }
        if (fOrig0 != fOurs0 || fOrig0 == 0) {
            ctx.Fail("dtor(flags=0) free count %zu vs %zu", fOrig0, fOurs0);
            return;
        }
    }
}

// 0x49a2e0 Write, 0x49a140 Read
DIFF_TEST(TSLot_Serialize, 0x49a2e0)
{
    lotfx::Scope scope;
    auto origCreate = ctx.Original<CreateLotFn>(0x499e60);

    const char *kWriteNames[] = {"", "Pleasantview", "A much longer lot name exceeding sixteen bytes"};
    const uint8_t kErrors[] = {0, 1, 0x5a};
    for (const char *name : kWriteNames) {
        for (uint8_t err : kErrors) {
            cTSLot *orig = origCreate();
            cTSLot *ours = cTSLot::Create();
            cRZString s(name);
            orig->SetName(s);
            ours->SetName(s);

            FakeOStream origStream, oursStream;
            origStream.mError = err;
            oursStream.mError = err;

            const bool rOrig = orig->Write(&origStream);
            const bool rOurs = ours->Write(&oursStream);
            orig->Release();
            ours->Release();

            if (rOrig != rOurs || origStream.mLog != oursStream.mLog) {
                ctx.Fail("Write('%s', err=%u) mismatch r=%d/%d log=%zu/%zu", name, err, rOrig, rOurs,
                         origStream.mLog.size(), oursStream.mLog.size());
                return;
            }
        }
    }

    struct ReadCase {
        uint32_t clsid;
        uint32_t version;
        uint32_t reserved;
        bool allowRecordQI;
        uint8_t err;
        const char *strText;
        const char *paddedText;
    };
    const ReadCase kReadCases[] = {
        {cTSLot::kCLSID, 0x00, 0, true, 0, "gz0", "pad0"},
        {cTSLot::kCLSID, 0x12, 7, true, 0, "gz12", "pad12"},
        {cTSLot::kCLSID, 0x13, 0, true, 0, "gz13", "LegacyName13"},
        {cTSLot::kCLSID, 0x13, 0, false, 0, "gz13f", "LegacyName13f"},
        {cTSLot::kCLSID, 0x25, 0, true, 1, "gz25", "LegacyName25"},
        {cTSLot::kCLSID, 0x26, 0, true, 0, "gz26", "LegacyName26"},
        {cTSLot::kCLSID, 0x3e, 0, true, 0, "gz3e", "LegacyName3e"},
        {cTSLot::kCLSID, 0x3e, 0, false, 0, "gz3ef", "LegacyName3ef"},
        {cTSLot::kCLSID, 0x3f, 0, true, 0, "ModernName3f", "pad3f"},
        {cTSLot::kCLSID, 0x47, 0, true, 0, "ModernName47_LongHeapStringValue", "pad47"},
        {0x12345678, 0x3f, 0, true, 0, "gzWrong", "WrongClsid3f"},
        {0x12345678, 0x47, 0, false, 1, "gzWrong2", "WrongClsid47"},
        {cTSLot::kCLSID, 0x48, 0, true, 0, "ModernName48", "pad48"},
        {cTSLot::kCLSID, 0x55, 0, true, 0, "ModernName55", "pad55"},
        {cTSLot::kCLSID, 0x55, 0, true, 1, "ModernName55Err", "pad55e"},
        {0xdeadbeef, 0x48, 0, true, 0, "gz48w", "WrongClsid48"},
    };

    for (size_t i = 0; i < sizeof(kReadCases) / sizeof(kReadCases[0]); ++i) {
        const ReadCase &tc = kReadCases[i];
        cTSLot *orig = origCreate();
        cTSLot *ours = cTSLot::Create();
        cRZString initName("InitialLot");
        orig->SetName(initName);
        ours->SetName(initName);

        FakeIStream origIn, oursIn;
        for (FakeIStream *st : {&origIn, &oursIn}) {
            st->mU32Queue = {tc.clsid, tc.version, tc.reserved};
            st->mStrText = tc.strText;
            st->mAllowRecordQI = tc.allowRecordQI;
            st->mRecord.mPaddedText = tc.paddedText;
            st->mError = tc.err;
        }

        const bool rOrig = orig->Read(&origIn);
        const bool rOurs = ours->Read(&oursIn);

        const bool ok = (rOrig == rOurs) && (origIn.mLog == oursIn.mLog) &&
                        (origIn.mSint32Reads == oursIn.mSint32Reads) &&
                        (origIn.mRecord.mRefCount == 0 && oursIn.mRecord.mRefCount == 0) &&
                        (orig->mName.mString == ours->mName.mString);
        orig->Release();
        ours->Release();
        if (!ok) {
            ctx.Fail("Read case %zu (clsid=%#x v=%#x) mismatch r=%d/%d sint32=%u/%u", i, tc.clsid, tc.version, rOrig,
                     rOurs, origIn.mSint32Reads, oursIn.mSint32Reads);
            return;
        }
    }
}

// 0x499f60 cTSLot::GetLotStats, 0x49a110 cTSLotStats::QueryInterface, 0x499b20 cTSLotStats::DeletingDestructor
DIFF_TEST(TSLot_GetLotStats, 0x499f60)
{
    lotfx::Scope scope;
    scope.globals.Set(kWorldDBGetterCell, &F(kFakeWorldStats));
    auto origCreate = ctx.Original<CreateLotFn>(0x499e60);
    auto origStatsDtor = ctx.Original<DeletingDtorStatsFn>(0x499b20);

    struct StatsCase {
        int32_t levelCount;
        int32_t width;
        bool hasFamily;
        uint32_t memberCount;
        uint32_t addScore;
        uint32_t addObjects;
    };
    const StatsCase kCases[] = {
        {1, -1, false, 0, 10, 2},
        {2, 0, true, 4, 25, 5},
        {3, 39, true, 1, 0, 0},
        {4, 40, true, 8, 100, 12},
        {5, 49, false, 0, 50, 3},
        {2, 50, true, 6, 77, 9},
        {6, 60, true, 2, 15, 1},
    };

    for (size_t ci = 0; ci < sizeof(kCases) / sizeof(kCases[0]); ++ci) {
        const StatsCase &tc = kCases[ci];
        cITSLotStats *statsOrig = nullptr;
        cITSLotStats *statsOurs = nullptr;
        svcfx::Blob logOrig, logOurs;

        for (int side = 0; side < 2; ++side) {
            lotfx::Build();

            F(kFakeWorldStats).Set(90, 0, static_cast<uint32_t>(tc.levelCount)); // GetLevelCount
            F(kFakeWorldStats).Set(85, 0, static_cast<uint32_t>(tc.width));      // GetWidth

            F(lotfx::kApp).Set(9, 0, 0u); // GetFamilyManager
            F(lotfx::kApp).Set(23, 0, P(&F(kFakeGsc)));
            F(kFakeGsc).Set(14, 0, tc.hasFamily ? P(&F(kFakeFamily)) : 0u);
            F(kFakeFamily).Set(24, "d", tc.memberCount); // CountMembers(3)

            gStatsAccum = {tc.addScore, tc.addObjects};
            F(lotfx::kObjectTable).Set(66, "x", 0u, &HandleAccumulateLotStats);

            cTSLot *lot = (side == 0) ? origCreate() : cTSLot::Create();
            cITSLotStats *out = nullptr;
            const bool ok = lot->GetLotStats(&out);
            lot->Release();
            if (!ok || out == nullptr) {
                ctx.Fail("GetLotStats case %zu side %d failed", ci, side);
                return;
            }
            if (side == 0) {
                statsOrig = out;
                logOrig = svcfx::gEv;
            } else {
                statsOurs = out;
                logOurs = svcfx::gEv;
            }
        }

        const uint32_t vtOrig = ReadVTableWord(statsOrig);
        const uint32_t vtOurs = ReadVTableWord(statsOurs);
        if (!vtpair::IsTableOf(vtOrig, vtpair::Side::Original, cTSLotStats::kVTable) ||
            !vtpair::IsTableOf(vtOurs, vtpair::Side::Ours, cTSLotStats::kVTable)) {
            ctx.Fail("GetLotStats case %zu vtable mismatch", ci);
            return;
        }
        if (logOrig != logOurs) {
            ctx.Fail("GetLotStats case %zu call log mismatch", ci);
            return;
        }
        if (statsOrig->GetUnidentified08() != statsOurs->GetUnidentified08() ||
            statsOrig->GetUnidentified10() != statsOurs->GetUnidentified10() ||
            statsOrig->GetUnidentified14() != statsOurs->GetUnidentified14() ||
            statsOrig->GetLevelCount() != statsOurs->GetLevelCount() ||
            statsOrig->GetSizeClass() != statsOurs->GetSizeClass() ||
            statsOrig->GetObjectCount() != statsOurs->GetObjectCount() ||
            statsOrig->GetMemberCount() != statsOurs->GetMemberCount() ||
            statsOrig->GetObjectScore() != statsOurs->GetObjectScore()) {
            ctx.Fail("GetLotStats case %zu field mismatch", ci);
            return;
        }

        if (ci == 0) {
            const uint32_t kStatsIids[] = {kUnknownIid, cITSLotStats::kIid, 0, 2, 0x1aa13887, 0x1aa13889, 0xffffffff};
            for (uint32_t iid : kStatsIids) {
                void *oOrig = static_cast<void *>(&statsOrig);
                void *oOurs = static_cast<void *>(&statsOurs);
                const bool rOrig = statsOrig->QueryInterface(iid, &oOrig);
                const bool rOurs = statsOurs->QueryInterface(iid, &oOurs);
                if (rOrig != rOurs) {
                    ctx.Fail("cTSLotStats QI(%#x) mismatch", iid);
                    return;
                }
                if (rOrig && (oOrig != statsOrig || oOurs != statsOurs)) {
                    ctx.Fail("cTSLotStats QI(%#x) pointer mismatch", iid);
                    return;
                }
                if (!rOrig && (oOrig != static_cast<void *>(&statsOrig) || oOurs != static_cast<void *>(&statsOurs))) {
                    ctx.Fail("cTSLotStats QI(%#x) overwrote out", iid);
                    return;
                }
            }
            statsOrig->SetUnidentified08(0x1111u);
            statsOurs->SetUnidentified08(0x1111u);
            statsOrig->SetMemberCount(0x2222u);
            statsOurs->SetMemberCount(0x2222u);
            statsOrig->SetUnidentified10(0x3333u);
            statsOurs->SetUnidentified10(0x3333u);
            statsOrig->SetUnidentified14(0x4444u);
            statsOurs->SetUnidentified14(0x4444u);
            statsOrig->SetLevelCount(0x5555u);
            statsOurs->SetLevelCount(0x5555u);
            statsOrig->SetSizeClass(0x6666u);
            statsOurs->SetSizeClass(0x6666u);
            statsOrig->SetObjectScore(0x7777u);
            statsOurs->SetObjectScore(0x7777u);
            statsOrig->SetObjectCount(0x8888u);
            statsOurs->SetObjectCount(0x8888u);
            if (statsOrig->GetUnidentified08() != 0x1111u || statsOurs->GetUnidentified08() != 0x1111u ||
                statsOrig->GetMemberCount() != 0x2222u || statsOurs->GetMemberCount() != 0x2222u ||
                statsOrig->GetUnidentified10() != 0x3333u || statsOurs->GetUnidentified10() != 0x3333u ||
                statsOrig->GetUnidentified14() != 0x4444u || statsOurs->GetUnidentified14() != 0x4444u ||
                statsOrig->GetLevelCount() != 0x5555u || statsOurs->GetLevelCount() != 0x5555u ||
                statsOrig->GetSizeClass() != 0x6666u || statsOurs->GetSizeClass() != 0x6666u ||
                statsOrig->GetObjectScore() != 0x7777u || statsOurs->GetObjectScore() != 0x7777u ||
                statsOrig->GetObjectCount() != 0x8888u || statsOurs->GetObjectCount() != 0x8888u) {
                ctx.Fail("cTSLotStats setter/getter round-trip failed");
                return;
            }
            if (statsOrig->Release() != statsOurs->Release() || statsOrig->Release() != statsOurs->Release()) {
                ctx.Fail("cTSLotStats Release decrement mismatch");
                return;
            }
        }

        size_t fOrig = 0, fOurs = 0;
        {
            difftest::FreeRecorder rec;
            if (statsOrig->Release() != 0) {
                ctx.Fail("cTSLotStats final Release orig nonzero");
                return;
            }
            fOrig = rec.Count();
        }
        {
            difftest::FreeRecorder rec;
            if (statsOurs->Release() != 0) {
                ctx.Fail("cTSLotStats final Release ours nonzero");
                return;
            }
            fOurs = rec.Count();
        }
        if (fOrig != fOurs || fOrig != 1) {
            ctx.Fail("cTSLotStats case %zu Release free count %zu vs %zu", ci, fOrig, fOurs);
            return;
        }
    }

    // Exercise cTSLotStats deleting destructor with flags=0 on placement-constructed buffers (no double destruction).
    {
        alignas(cTSLotStats) uint8_t origBuf[sizeof(cTSLotStats)];
        alignas(cTSLotStats) uint8_t oursBuf[sizeof(cTSLotStats)];
        cTSLotStats *origObj = new (origBuf) cTSLotStats();
        cTSLotStats *oursObj = new (oursBuf) cTSLotStats();
        size_t fOrig = 0, fOurs = 0;
        {
            difftest::FreeRecorder rec;
            origStatsDtor(origObj, nullptr, 0);
            fOrig = rec.Count();
        }
        {
            difftest::FreeRecorder rec;
            oursObj->~cTSLotStats();
            fOurs = rec.Count();
        }
        if (fOrig != 0 || fOurs != 0) {
            ctx.Fail("cTSLotStats dtor(flags=0) freed memory");
            return;
        }
    }
}

// 0x499b50 cTSLot::UpdateLotMetrics
DIFF_TEST(TSLot_UpdateLotMetrics, 0x499b50)
{
    lotfx::Scope scope;
    shape::StandIn patchArch(0x7ddeb0u, &worldlot::ComputeArchitectureValue, &StandComputeArchValue);
    shape::StandIn patchDeck(0x7df930u, &worldlot::HasLotArchitecture, &StandHasDeckFoundation);
    shape::StandIn patchLand(0x7e2c80u, &worldlot::ComputeLandValue, &StandComputeLandValue);
    auto origCreate = ctx.Original<CreateLotFn>(0x499e60);

    struct MetricsCase {
        int32_t furnished;
        int32_t unfurnished;
        uint8_t flagA;
        uint8_t flagB;
        uint8_t flagC;
        uint8_t flagD;
        int32_t archValue;
        bool hasDeck;
        int32_t landValue;
        bool hasFamily;
        bool flagsLocked;
        bool hasLotInfo;
        int32_t rect[4];
        int32_t worldW;
        int32_t worldD;
    };
    const MetricsCase kCases[] = {
        {1200, 800, 1, 0, 1, 0, 345, false, 900, true, false, true, {1, 2, 5, 8}, 30, 30},
        {500, 300, 0, 1, 0, 1, 777, false, 1500, true, false, true, {0, 0, 3, 4}, 40, 50},
        {0, 0, 1, 1, 1, 0, 0, true, 2200, true, true, true, {2, 1, 6, 7}, 20, 20},
        {9999, 4321, 0, 0, 1, 1, -50, true, 0, false, false, false, {0, 0, 0, 0}, 50, 40},
        {250, 100, 1, 0, 0, 0, 12, false, 400, true, false, false, {0, 0, 0, 0}, 60, 60},
    };

    for (size_t ci = 0; ci < sizeof(kCases) / sizeof(kCases[0]); ++ci) {
        const MetricsCase &tc = kCases[ci];
        svcfx::Blob logOrig, logOurs;

        for (int side = 0; side < 2; ++side) {
            lotfx::Build();
            lotfx::World::Wire();
            lotfx::World world;
            if (!world.Plant({0, 0, tc.worldW, tc.worldD, 0, 1})) {
                ctx.Fail("World::Plant failed");
                return;
            }
            svcfx::gEv.clear();

            gMetricsState.furnished = tc.furnished;
            gMetricsState.unfurnished = tc.unfurnished;
            gMetricsState.flagA = tc.flagA;
            gMetricsState.flagB = tc.flagB;
            gMetricsState.flagC = tc.flagC;
            gMetricsState.flagD = tc.flagD;
            gMetricsState.archValue = tc.archValue;
            gMetricsState.hasDeck = tc.hasDeck;
            gMetricsState.landValue = tc.landValue;
            std::memcpy(gMetricsState.rect, tc.rect, sizeof(tc.rect));

            F(lotfx::kObjectTable).Set(65, "xxxxxx", 0u, &HandleComputeLotObjectMetrics);

            F(lotfx::kApp).Set(3, 0, P(&F(kFakeSim)));
            F(lotfx::kApp).Set(23, 0, P(&F(kFakeGsc)));

            F(kFakeGsc).Set(16, 0, tc.hasFamily ? P(&F(kFakeFamily)) : 0u);
            F(kFakeGsc).Set(26, 0, tc.flagsLocked ? 1u : 0u);
            F(kFakeGsc).Set(9, 0, tc.hasLotInfo ? P(&F(kFakeLotInfo)) : 0u);

            F(kFakeFamily).Set(66, "x", 0u, &HandleFamilyFlagByte); // SetFlagBit0
            F(kFakeFamily).Set(68, "x", 0u, &HandleFamilyFlagByte); // SetFlagBit3
            F(kFakeFamily).Set(70, "x", 0u, &HandleFamilyFlagByte); // SetFlagBit1

            F(kFakeSim).Set(16, "dd", 0u); // SetGlobal
            F(kFakeSim).Set(31, "d", 0u);  // SetValueA4
            F(kFakeSim).Set(32, "d", 0u);  // SetValueA8
            F(kFakeSim).Set(37, "d", 0u);  // SetValueAC
            F(kFakeSim).Set(39, "d", 0u);  // SetValueA0

            F(kFakeLotInfo).Set(13, "x", 0u, &HandleGetInnerBounds);

            cTSLot *lot = (side == 0) ? origCreate() : cTSLot::Create();
            lot->UpdateLotMetrics();
            lot->Release();

            if (side == 0) logOrig = svcfx::gEv;
            else logOurs = svcfx::gEv;
        }

        if (logOrig != logOurs) {
            size_t first = 0;
            while (first < logOrig.size() && first < logOurs.size() && logOrig[first] == logOurs[first]) ++first;
            ctx.Fail("UpdateLotMetrics case %zu log mismatch (%zu vs %zu) at [%zu] %#x vs %#x", ci, logOrig.size(),
                     logOurs.size(), first, first < logOrig.size() ? logOrig[first] : 0u,
                     first < logOurs.size() ? logOurs[first] : 0u);
            return;
        }
    }
}

// 0x499d00 cTSLot::DoMessage
DIFF_TEST(TSLot_DoMessage, 0x499d00)
{
    lotfx::Scope scope;
    shape::StandIn patchArch(0x7ddeb0u, &worldlot::ComputeArchitectureValue, &StandComputeArchValue);
    shape::StandIn patchDeck(0x7df930u, &worldlot::HasLotArchitecture, &StandHasDeckFoundation);
    shape::StandIn patchLand(0x7e2c80u, &worldlot::ComputeLandValue, &StandComputeLandValue);
    auto origCreate = ctx.Original<CreateLotFn>(0x499e60);

    struct MsgCase {
        bool nullMsg;
        bool qiStdOk;
        uint32_t msgType;
        uint32_t data1;
        bool hasObj;
        int32_t objKind;
        bool qiPersonOk;
        uint16_t personData20;
    };
    const MsgCase kCases[] = {
        {true, false, 0, 0, false, 0, false, 0},
        {false, false, 0x89, 0, false, 0, false, 0},
        {false, true, cTSLot::kMsgObjectAdded, 0, false, 0, false, 0},
        {false, true, cTSLot::kMsgObjectRemoved, 0, false, 0, false, 0},
        {false, true, cTSLot::kMsgWorldChanged, 0, false, 0, false, 0},
        {false, true, cTSLot::kMsgObjectCreated, 10, false, 0, false, 0},
        {false, true, cTSLot::kMsgObjectCreated, 11, true, 1, false, 0},
        {false, true, cTSLot::kMsgObjectCreated, 12, true, 3, false, 0},
        {false, true, cTSLot::kMsgObjectCreated, 13, true, 2, false, 0},
        {false, true, cTSLot::kMsgObjectCreated, 14, true, 2, true, 0},
        {false, true, cTSLot::kMsgObjectCreated, 15, true, 2, true, 1},
        {false, true, cTSLot::kMsgObjectCreated, 16, true, 2, true, 0x8000},
        {false, true, 0x00, 0, false, 0, false, 0},
        {false, true, 0x88, 0, false, 0, false, 0},
        {false, true, 0x8a, 0, false, 0, false, 0},
        {false, true, 0x8c, 0, false, 0, false, 0},
        {false, true, 0x90, 0, false, 0, false, 0},
        {false, true, 0xcd94c8ed, 0, false, 0, false, 0},
        {false, true, 0xcd94c8ef, 0, false, 0, false, 0},
        {false, true, 0xffffffff, 0, false, 0, false, 0},
    };

    for (size_t ci = 0; ci < sizeof(kCases) / sizeof(kCases[0]); ++ci) {
        const MsgCase &tc = kCases[ci];
        bool retOrig = false, retOurs = false;
        svcfx::Blob logOrig, logOurs;
        int32_t stdRefsOrig = 0, stdRefsOurs = 0;
        int32_t personRefsOrig = 0, personRefsOurs = 0;

        for (int side = 0; side < 2; ++side) {
            lotfx::Build();
            lotfx::World::Wire();
            lotfx::World world;
            if (!world.Plant({0, 0, 20, 20, 0, 1})) {
                ctx.Fail("World::Plant failed");
                return;
            }
            F(lotfx::kPartitions).Set(37, 0, 0u);
            svcfx::gEv.clear();

            FakePersonObj personObj;
            personObj.mKind = tc.objKind;
            personObj.mQiPersonOk = tc.qiPersonOk;

            gMetricsState = {42, 17, 0, 0, 0, 0, {}, 99, false, 0};
            F(lotfx::kObjectTable).Set(65, "xxxxxx", 0u, &HandleComputeLotObjectMetrics);
            F(lotfx::kObjectTable).Set(29, "d", tc.hasObj ? P(&personObj) : 0u);
            F(lotfx::kApp).Set(3, 0, P(&F(kFakeSim)));
            F(lotfx::kApp).Set(23, 0, P(&F(kFakeGsc)));
            F(lotfx::kHolder).Set(26, 0, 0u); // RefreshLotFlags
            F(kFakeGsc).Set(16, 0, 0u);
            F(kFakeGsc).Set(9, 0, 0u);
            F(kFakeSim).Set(16, "dd", 0u);
            F(kFakeSim).Set(31, "d", 0u);
            F(kFakeSim).Set(32, "d", 0u);
            F(kFakeSim).Set(37, "d", 0u);

            FakeMessage fakeMsg;
            fakeMsg.mQiStdOk = tc.qiStdOk;
            F(kFakePersonFace).Set(10, "dd", tc.personData20);
            F(kFakePersonFace).Set(11, "ddd", 0u);

            F(kFakeStdMsg).Set(4, 0, tc.msgType);
            F(kFakeStdMsg).Set(9, 0, tc.data1);

            cTSLot *lot = (side == 0) ? origCreate() : cTSLot::Create();
            auto *target = static_cast<cIGZMessageTarget2 *>(lot);
            const bool r = target->DoMessage(tc.nullMsg ? nullptr : static_cast<void *>(&fakeMsg));
            lot->Release();

            if (side == 0) {
                retOrig = r;
                logOrig = svcfx::gEv;
                stdRefsOrig = F(kFakeStdMsg).refs;
                personRefsOrig = F(kFakePersonFace).refs;
            } else {
                retOurs = r;
                logOurs = svcfx::gEv;
                stdRefsOurs = F(kFakeStdMsg).refs;
                personRefsOurs = F(kFakePersonFace).refs;
            }
        }

        if (retOrig != retOurs || logOrig != logOurs || stdRefsOrig != kInitialFakeRefs ||
            stdRefsOurs != kInitialFakeRefs || personRefsOrig != kInitialFakeRefs ||
            personRefsOurs != kInitialFakeRefs) {
            ctx.Fail("DoMessage case %zu (type=%#x) mismatch r=%d/%d log=%zu/%zu refs=%d/%d %d/%d", ci, tc.msgType,
                     retOrig, retOurs, logOrig.size(), logOurs.size(), stdRefsOrig, stdRefsOurs, personRefsOrig,
                     personRefsOurs);
            return;
        }
    }
}
