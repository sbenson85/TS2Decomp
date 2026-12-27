#pragma once
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZSerializable.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/GameAllocator.h" // GZServiceAllocator
#include "rz/cRZRefCount.h"
#include "rz/cRZString.h"
#include "ts/cTSExpenseReport.h"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <vector>

// cTSBusinessInfo: per-lot business persistence record (Open For Business; resource type / CLSID 0x104f6a6e, IID
// 0x104f6a72). Stores business summary data, two int16-keyed per-sim/per-item maps (0x60-byte records and 8-byte
// pairs), and a rolling 7-day deque of nTSBusiness::cIExpenseReport entries.
//
// RTTI bases (3-face MI, 0x80 bytes, RVAs 1.18.0.187):
//   +0x00 cITSBusinessInfo (> cITSPersistResource > cIGZPersistResource > cIGZUnknown), 40 slots, vtable 0xdca32c
//   +0x04 cIGZSerializable (> cIGZUnknown), 6 slots, vtable 0xdca3d0
//   +0x08 cRZUnknown (> cIGZUnknown), 6 slots, vtable 0xdca3ec
//
// Standalone shape (docs/standalone-shape.md): every instance comes from the COM factory 0x47c1f0 (hooked), so all
// live objects carry our compiler-emitted vtables. All other non-folded methods are unreachable in the original binary
// and trapped under Hooks.cTSBusinessInfo_Create=1.

namespace nTSBusiness {

// Daily business expense report interface (CLSID 0x50aa5f56, IID 0x30aa5f4d; implemented by nTSBusiness::cExpenseReport
// face +0x30, vtable 0xdce908).
class cIExpenseReport : public cITSExpenseReport { // slots 3-9: 0x50cfab, 0x50cdd5, 0x50cf7b, 0x50cbe4, 0x50cb65, 0x50cdf5, 0x50cde5
public:
    static constexpr uint32_t kClassId = 0x50aa5f56;
    static constexpr uint32_t kInterfaceId = 0x30aa5f4d;

    virtual bool IsEmpty() = 0;                                    // slot 10 (0x50ce00): nothing was entered since it was cleared
    virtual int32_t GetMetric(uint32_t metric) = 0;                // slot 11 (0x50cd40, ret 4): 0=income, 1=expense, 2=profit
    virtual int32_t GetMinMetric(uint32_t metric) = 0;             // slot 12 (0x50cdb0, ret 4)
    virtual int32_t GetMaxMetric(uint32_t metric) = 0;             // slot 13 (0x50cd90, ret 4)
    // The compiler puts overloads in the vtable last one first.
    virtual void Merge(cIExpenseReport &other) = 0;                // slot 15 (0x50cbf0, ret 4)
    virtual void Merge(cIExpenseReport *other) = 0;                // slot 14 (0x50cc60, ret 4): the same, nothing for null
};

} // namespace nTSBusiness

// The fields are named as the simulator's scripts name them (nTSSimulatorLua::cTSLuaBusinessInfo and the classes with it).
struct BusinessSummary {
    int32_t mRank = 0;                  // +0x00 (object +0x44; read by ComputeBusinessLotValue 0x54ca20)
    int32_t mHighestRank = 0;           // +0x04
    int32_t mRemoteIncomeDecay = 0;     // +0x08
    float mWholesaleMultiplier = 1.0f;  // +0x0c
    uint32_t mFlags = 0;                // +0x10
};
static_assert(sizeof(BusinessSummary) == 0x14);

// What a business knows of a customer.
struct BusinessRecord {
    static constexpr int32_t kUsedCount = 10;

    int32_t mLoyalty = 0;                      // +0x00
    // The last things the customer used, each list a ring: the next one goes where the index says, over the oldest.
    int32_t mUsedObjectGuids[kUsedCount] = {}; // +0x04
    int32_t mUsedServiceIds[kUsedCount] = {};  // +0x2c
    int32_t mNextObjectGuid = 0;               // +0x54: index in mUsedObjectGuids
    int32_t mNextServiceId = 0;                // +0x58: index in mUsedServiceIds
    int32_t mLoyaltyStars = 0;                 // +0x5c
};
static_assert(sizeof(BusinessRecord) == 0x60);

// What it knows of an employee.
struct BusinessPair {
    int32_t mWageLevel = 0; // +0x00
    int32_t mFairWage = 0;  // +0x04: counts towards the value of the lot (ComputeBusinessLotValue 0x54ca20)
};
static_assert(sizeof(BusinessPair) == 0x08);

struct BusinessDayEntry {
    cRZAutoRefCount<nTSBusiness::cIExpenseReport> mReport; // +0x00
    uint32_t mDaySpan = 1;                                 // +0x04: days represented by this entry (1, or rolled-up sum); the scripts call them hours
};
static_assert(sizeof(BusinessDayEntry) == 0x08);

using BusinessPersonIdVector = std::vector<int16_t, GZServiceAllocator<int16_t>>;

// cITSBusinessInfo (IID 0x104f6a72). Slots 12-15 come from cITSPersistResource (0x456b8543) in the original; declared
// here (matching cTSWeatherInfo.h) because src/ts/cITSPersistResource.h does not yet type GetName/SetName.
class cITSBusinessInfo : public cIGZPersistResource {
public:
    static constexpr uint32_t kInterfaceId = 0x104f6a72;

    // cITSPersistResource slots 12-15
    virtual bool GetName(cIGZString &out) = 0;        // slot 12
    virtual void SetName(const cIGZString &name) = 0; // slot 13
    virtual uint8_t IsDirty() = 0;                    // slot 14
    virtual void SetDirty(uint32_t dirty) = 0;        // slot 15

    // cITSBusinessInfo slots 16-39
    virtual const BusinessSummary *GetSummary() const = 0;                    // slot 16
    virtual BusinessSummary *GetSummaryMutable() = 0;                         // slot 17
    virtual BusinessDayEntry *GetCurrentDay() = 0;                            // slot 18
    virtual const BusinessDayEntry *GetDay(int32_t daysAgo) const = 0;        // slot 19
    virtual BusinessDayEntry *GetDayMutable(int32_t daysAgo) = 0;             // slot 20
    virtual uint32_t GetDayCount() const = 0;                                 // slot 21
    virtual void StartNewDay() = 0;                                           // slot 22
    virtual void GetRecordIds(BusinessPersonIdVector *out) = 0;               // slot 23
    virtual const BusinessRecord *FindRecord(int16_t id) const = 0;           // slot 24
    virtual BusinessRecord *FindRecordMutable(int16_t id) = 0;                // slot 25
    virtual bool HasRecord(int16_t id) const = 0;                             // slot 26
    virtual BusinessRecord *GetOrAddRecord(int16_t id) = 0;                   // slot 27
    virtual bool RemoveRecord(int16_t id) = 0;                                // slot 28
    virtual void GetPairIds(BusinessPersonIdVector *out) = 0;                 // slot 29
    virtual const BusinessPair *FindPair(int16_t id) const = 0;               // slot 30
    virtual BusinessPair *FindPairMutable(int16_t id) = 0;                    // slot 31
    virtual bool HasPair(int16_t id) const = 0;                               // slot 32
    virtual BusinessPair *GetOrAddPair(int16_t id) = 0;                       // slot 33
    virtual bool RemovePair(int16_t id) = 0;                                  // slot 34
    virtual int32_t GetMinMetric(uint32_t metric, uint32_t maxDays) = 0;      // slot 35
    virtual int32_t GetMaxMetric(uint32_t metric, uint32_t maxDays) = 0;      // slot 36
    virtual int32_t GetSumMetric(uint32_t metric, uint32_t maxDays) = 0;      // slot 37
    virtual uint32_t GetTotalDays(uint32_t maxDays) = 0;                      // slot 38
    virtual void PruneUnknownIds(const std::vector<uint32_t> *knownIds) = 0;  // slot 39
};

class cTSBusinessInfo : public cITSBusinessInfo,  // +0x00
                        public cIGZSerializable,  // +0x04
                        public cRZUnknown {       // +0x08
public:
    static constexpr uint32_t kVTable = 0xdca32c;
    static constexpr uint32_t kSerialVTable = 0xdca3d0;
    static constexpr uint32_t kUnknownVTable = 0xdca3ec;
    static constexpr uint32_t kClassId = 0x104f6a6e;
    static constexpr uint32_t kWriteVersion = 4;
    static constexpr uint32_t kMaxUnrolledDays = 7;
    static constexpr uint32_t kAllDays = 0xffffffffu;
    static constexpr uint32_t kSize = 0x80;

    cTSBusinessInfo();                // inlined in original Create (0x47c1f0); out-of-line here
    ~cTSBusinessInfo() override;      // 0x47bdc0 (+8 thunk 0x47bdb6)
    static cTSBusinessInfo *Create(); // 0x47c1f0 (cdecl COM factory)

    // cIGZUnknown (secondary-face thunks 0x47c88a, 0x47c892, 0x1c04c0/c8/d0, 0x2c7e80/88/90)
    bool QueryInterface(uint32_t riid, void **out) override; // 0x47c820
    uint32_t AddRef() override;                              // -> cRZUnknown::AddRef (0x148fb0)
    uint32_t Release() override;                             // -> cRZUnknown::Release (0x1b94e9)

    // cIGZPersistResource
    cGZPersistResourceKey GetKey() override;                // folded 0x147790
    bool SetKey(const cGZPersistResourceKey &key) override; // folded 0x47d420
    uint32_t GetType() override;                            // folded 0x149cf0
    uint32_t GetGroup() override;                           // folded 0x149d00
    uint32_t GetInstance() override;                        // folded 0x148ba0
    bool SetType(uint32_t type) override;                   // folded 0x1eec40
    bool SetGroup(uint32_t group) override;                 // folded 0x47d410
    bool SetInstance(uint32_t instance) override;           // folded 0x1f5270
    uint32_t GetRefCount() override;                        // thunk 0x47c6e0 -> 0x147a30

    // cITSPersistResource
    bool GetName(cIGZString &out) override;        // 0x47c680
    void SetName(const cIGZString &name) override; // folded 0x47d430 (tail-calls mName's assignment slot; ret 4 in callee)
    uint8_t IsDirty() override;                    // folded 0x44c530
    void SetDirty(uint32_t dirty) override;        // folded 0x44cfc0

    // cITSBusinessInfo
    const BusinessSummary *GetSummary() const override;                   // folded 0x474200 (<5B)
    BusinessSummary *GetSummaryMutable() override;                        // folded 0x474200 (<5B)
    BusinessDayEntry *GetCurrentDay() override;                           // 0x47c3c0
    const BusinessDayEntry *GetDay(int32_t daysAgo) const override;       // 0x47c6a0
    BusinessDayEntry *GetDayMutable(int32_t daysAgo) override;            // 0x47c6a0
    uint32_t GetDayCount() const override;                                // folded 0x24bdc0 (<5B)
    void StartNewDay() override;                                          // 0x47d440
    void GetRecordIds(BusinessPersonIdVector *out) override;              // 0x47c440
    const BusinessRecord *FindRecord(int16_t id) const override;          // 0x47c3f0
    BusinessRecord *FindRecordMutable(int16_t id) override;               // 0x47c3f0
    bool HasRecord(int16_t id) const override;                            // 0x47c7a0
    BusinessRecord *GetOrAddRecord(int16_t id) override;                  // 0x47be70
    bool RemoveRecord(int16_t id) override;                               // 0x47d350
    void GetPairIds(BusinessPersonIdVector *out) override;                // 0x47c520
    const BusinessPair *FindPair(int16_t id) const override;              // 0x47c4d0
    BusinessPair *FindPairMutable(int16_t id) override;                   // 0x47c4d0
    bool HasPair(int16_t id) const override;                              // 0x47c7e0
    BusinessPair *GetOrAddPair(int16_t id) override;                      // 0x47be90
    bool RemovePair(int16_t id) override;                                 // 0x47d3b0
    int32_t GetMinMetric(uint32_t metric, uint32_t maxDays) override;     // 0x47c610
    int32_t GetMaxMetric(uint32_t metric, uint32_t maxDays) override;     // 0x47c5b0
    int32_t GetSumMetric(uint32_t metric, uint32_t maxDays) override;     // 0x47c6f0
    uint32_t GetTotalDays(uint32_t maxDays) override;                     // 0x47c750
    void PruneUnknownIds(const std::vector<uint32_t> *knownIds) override; // 0x47bfd0

    // cIGZSerializable
    bool Write(ifaces::cIGZOStream *stream) override; // 0x47d560
    bool Read(ifaces::cIGZIStream *stream) override;  // 0x47c8a0
    uint32_t GetGZCLSID() override;                   // 0x47c3b0

private:
    friend struct cTSBusinessInfoLayout;
    friend struct cTSBusinessInfoTestAccess;

    void PushNewDay();                                              // 0x47beb0
    bool ReadLegacy(uint32_t version, ifaces::cIGZIStream *stream); // 0x47cdf0
    uint32_t ComputeMetricDayLimit(uint32_t maxDays) const;         // inlined under /O2 into 0x47c610/0x47c5b0/0x47c6f0/0x47c750

    // +0x00..+0x0f: three vtable pointers (+0, +4, +8) and cRZUnknown::mRefCount (+0x0c)
    cGZPersistResourceKey mKey{};                 // +0x10
    cRZString mName{"BusinessInfo"};              // +0x20
    uint8_t mDirty = 1;                           // +0x40
    BusinessSummary mSummary{};                   // +0x44
    std::map<int16_t, BusinessRecord> mRecords;   // +0x58 (original node size 0x74)
    std::map<int16_t, BusinessPair> mPairs;       // +0x60 (original node size 0x1c)
    std::deque<BusinessDayEntry> mHistory;        // +0x68 (original block size 2, 20 bytes)
    uint32_t mRollupCount = 0;                    // +0x7c: days rolled into oldest history entry
};
static_assert(sizeof(cTSBusinessInfo) == cTSBusinessInfo::kSize, "cTSBusinessInfo size");

struct cTSBusinessInfoLayout {
    static_assert(offsetof(cTSBusinessInfo, mRefCount) == 0x0c);
    static_assert(offsetof(cTSBusinessInfo, mKey) == 0x10);
    static_assert(offsetof(cTSBusinessInfo, mName) == 0x20);
    static_assert(offsetof(cTSBusinessInfo, mDirty) == 0x40);
    static_assert(offsetof(cTSBusinessInfo, mSummary) == 0x44);
    static_assert(offsetof(cTSBusinessInfo, mRecords) == 0x58);
    static_assert(offsetof(cTSBusinessInfo, mPairs) == 0x60);
    static_assert(offsetof(cTSBusinessInfo, mHistory) == 0x68);
    static_assert(offsetof(cTSBusinessInfo, mRollupCount) == 0x7c);
};
