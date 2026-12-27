#include "ts/cTSBusinessInfo.h"

#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "rz/StaticGetters.h"

#include <climits>
#include <cstring>
#include <unordered_set>
#include <vector>

namespace {

constexpr uint32_t kTSPersistResourceId = 0x456b8543; // cITSPersistResource
constexpr uint32_t kPersistResourceId = 0x456b8f1d;   // cIGZPersistResource
constexpr uint32_t kSerializableId = 0xe4fda3d4;      // cIGZSerializable

// Reads `fileSize` bytes from `stream` (skipping non-positive sizes, whereas the original passed negative sizes as
// large uint32_t counts), copying at most `dstSize` bytes into `dst` so a malformed save cannot overflow the buffer.
void ReadClampedVoid(ifaces::cIGZIStream *stream, void *dst, size_t dstSize, int32_t fileSize)
{
    if (fileSize <= 0) return;
    const uint32_t n = static_cast<uint32_t>(fileSize);
    if (n <= dstSize) {
        stream->GetVoid(dst, n);
        return;
    }
    std::vector<uint8_t> scratch(n);
    stream->GetVoid(scratch.data(), n);
    std::memcpy(dst, scratch.data(), dstSize);
}

} // namespace

// ---- construction and destruction ----

cTSBusinessInfo::cTSBusinessInfo()
{
    PushNewDay();
}

cTSBusinessInfo::~cTSBusinessInfo() = default;

cTSBusinessInfo *cTSBusinessInfo::Create()
{
    return new cTSBusinessInfo;
}

// ---- cIGZUnknown ----

bool cTSBusinessInfo::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    switch (riid) {
    case kInterfaceId:
    case kTSPersistResourceId:
    case kPersistResourceId:
        *out = static_cast<cITSBusinessInfo *>(this);
        break;
    case kSerializableId:
        *out = static_cast<cIGZSerializable *>(this);
        break;
    default:
        return cRZUnknown::QueryInterface(riid, out);
    }
    cRZUnknown::AddRef();
    return true;
}

uint32_t cTSBusinessInfo::AddRef()
{
    return cRZUnknown::AddRef();
}

uint32_t cTSBusinessInfo::Release()
{
    return cRZUnknown::Release();
}

// ---- cIGZPersistResource ----

cGZPersistResourceKey cTSBusinessInfo::GetKey()
{
    return mKey;
}

bool cTSBusinessInfo::SetKey(const cGZPersistResourceKey &key)
{
    mKey = key;
    return true;
}

uint32_t cTSBusinessInfo::GetType()
{
    return mKey.type;
}

uint32_t cTSBusinessInfo::GetGroup()
{
    return mKey.group;
}

uint32_t cTSBusinessInfo::GetInstance()
{
    return mKey.instance;
}

bool cTSBusinessInfo::SetType(uint32_t type)
{
    mKey.type = type;
    return true;
}

bool cTSBusinessInfo::SetGroup(uint32_t group)
{
    mKey.group = group;
    return true;
}

bool cTSBusinessInfo::SetInstance(uint32_t instance)
{
    mKey.instance = instance;
    return true;
}

uint32_t cTSBusinessInfo::GetRefCount()
{
    return cRZUnknown::RefCount();
}

// ---- cITSPersistResource ----

bool cTSBusinessInfo::GetName(cIGZString &out)
{
    out = mName;
    return true;
}

void cTSBusinessInfo::SetName(const cIGZString &name)
{
    mName = name;
}

uint8_t cTSBusinessInfo::IsDirty()
{
    return mDirty;
}

void cTSBusinessInfo::SetDirty(uint32_t dirty)
{
    mDirty = static_cast<uint8_t>(dirty);
}

// ---- cITSBusinessInfo ----

const BusinessSummary *cTSBusinessInfo::GetSummary() const
{
    return &mSummary;
}

BusinessSummary *cTSBusinessInfo::GetSummaryMutable()
{
    return &mSummary;
}

BusinessDayEntry *cTSBusinessInfo::GetCurrentDay()
{
    return &mHistory.back();
}

const BusinessDayEntry *cTSBusinessInfo::GetDay(int32_t daysAgo) const
{
    if (daysAgo < 0 || static_cast<uint32_t>(daysAgo) >= mHistory.size()) return nullptr;
    return &mHistory[mHistory.size() - 1 - static_cast<uint32_t>(daysAgo)];
}

BusinessDayEntry *cTSBusinessInfo::GetDayMutable(int32_t daysAgo)
{
    if (daysAgo < 0 || static_cast<uint32_t>(daysAgo) >= mHistory.size()) return nullptr;
    return &mHistory[mHistory.size() - 1 - static_cast<uint32_t>(daysAgo)];
}

uint32_t cTSBusinessInfo::GetDayCount() const
{
    return static_cast<uint32_t>(mHistory.size());
}

void cTSBusinessInfo::PushNewDay()
{
    BusinessDayEntry entry;
    cIGZCOM *com = GZCOM();
    com->GetClassObject(nTSBusiness::cIExpenseReport::kClassId, nTSBusiness::cIExpenseReport::kInterfaceId,
                        entry.mReport.AsPPVoid());
    mHistory.push_back(entry);
}

void cTSBusinessInfo::StartNewDay()
{
    PushNewDay();
    while (mHistory.size() > kMaxUnrolledDays) {
        ++mRollupCount;
        BusinessDayEntry oldest = mHistory.front();
        mHistory.pop_front();
        mHistory.front().mDaySpan += oldest.mDaySpan;
        if (mHistory.front().mReport && oldest.mReport) {
            mHistory.front().mReport->Merge(oldest.mReport.Get());
        }
    }
    mDirty = 1;
}

void cTSBusinessInfo::GetRecordIds(BusinessPersonIdVector *out)
{
    out->reserve(mRecords.size());
    for (const auto &entry : mRecords) {
        out->push_back(entry.first);
    }
}

const BusinessRecord *cTSBusinessInfo::FindRecord(int16_t id) const
{
    const auto it = mRecords.find(id);
    return it != mRecords.end() ? &it->second : nullptr;
}

BusinessRecord *cTSBusinessInfo::FindRecordMutable(int16_t id)
{
    const auto it = mRecords.find(id);
    return it != mRecords.end() ? &it->second : nullptr;
}

bool cTSBusinessInfo::HasRecord(int16_t id) const
{
    return mRecords.find(id) != mRecords.end();
}

BusinessRecord *cTSBusinessInfo::GetOrAddRecord(int16_t id)
{
    BusinessRecord &record = mRecords[id];
    mDirty = 1;
    return &record;
}

bool cTSBusinessInfo::RemoveRecord(int16_t id)
{
    const auto it = mRecords.find(id);
    if (it != mRecords.end()) {
        mRecords.erase(it);
        mDirty = 1;
        return true;
    }
    return false;
}

void cTSBusinessInfo::GetPairIds(BusinessPersonIdVector *out)
{
    out->reserve(mPairs.size());
    for (const auto &entry : mPairs) {
        out->push_back(entry.first);
    }
}

const BusinessPair *cTSBusinessInfo::FindPair(int16_t id) const
{
    const auto it = mPairs.find(id);
    return it != mPairs.end() ? &it->second : nullptr;
}

BusinessPair *cTSBusinessInfo::FindPairMutable(int16_t id)
{
    const auto it = mPairs.find(id);
    return it != mPairs.end() ? &it->second : nullptr;
}

bool cTSBusinessInfo::HasPair(int16_t id) const
{
    return mPairs.find(id) != mPairs.end();
}

BusinessPair *cTSBusinessInfo::GetOrAddPair(int16_t id)
{
    BusinessPair &pair = mPairs[id];
    mDirty = 1;
    return &pair;
}

bool cTSBusinessInfo::RemovePair(int16_t id)
{
    const auto it = mPairs.find(id);
    if (it != mPairs.end()) {
        mPairs.erase(it);
        mDirty = 1;
        return true;
    }
    return false;
}

uint32_t cTSBusinessInfo::ComputeMetricDayLimit(uint32_t maxDays) const
{
    uint32_t limit = static_cast<uint32_t>(mHistory.size());
    if (maxDays != kAllDays) {
        // ORIGINAL-BUG: 0x47c610/0x47c5b0/0x47c6f0/0x47c750 subtract 1 without checking limit > 0, which underflows
        // and dereferences null GetDay(i) on a malformed save with empty mHistory and mRollupCount > 0; guarded here.
        const uint32_t unrolled = (mRollupCount > 0 && limit > 0) ? (limit - 1) : limit;
        limit = (maxDays < unrolled) ? maxDays : unrolled;
    }
    return limit;
}

int32_t cTSBusinessInfo::GetMinMetric(uint32_t metric, uint32_t maxDays)
{
    int32_t best = INT_MAX;
    const uint32_t limit = ComputeMetricDayLimit(maxDays);
    for (uint32_t i = 0; i < limit; ++i) {
        const BusinessDayEntry *day = GetDay(static_cast<int32_t>(i));
        const int32_t value = day->mReport->GetMinMetric(metric);
        if (value < best) best = value;
    }
    return best;
}

int32_t cTSBusinessInfo::GetMaxMetric(uint32_t metric, uint32_t maxDays)
{
    int32_t best = INT_MIN;
    const uint32_t limit = ComputeMetricDayLimit(maxDays);
    for (uint32_t i = 0; i < limit; ++i) {
        const BusinessDayEntry *day = GetDay(static_cast<int32_t>(i));
        const int32_t value = day->mReport->GetMaxMetric(metric);
        if (value > best) best = value;
    }
    return best;
}

int32_t cTSBusinessInfo::GetSumMetric(uint32_t metric, uint32_t maxDays)
{
    int32_t sum = 0;
    const uint32_t limit = ComputeMetricDayLimit(maxDays);
    for (uint32_t i = 0; i < limit; ++i) {
        const BusinessDayEntry *day = GetDay(static_cast<int32_t>(i));
        sum += day->mReport->GetMetric(metric);
    }
    return sum;
}

uint32_t cTSBusinessInfo::GetTotalDays(uint32_t maxDays)
{
    uint32_t total = 0;
    const uint32_t limit = ComputeMetricDayLimit(maxDays);
    for (uint32_t i = 0; i < limit; ++i) {
        const BusinessDayEntry *day = GetDay(static_cast<int32_t>(i));
        total += day->mDaySpan;
    }
    return total;
}

void cTSBusinessInfo::PruneUnknownIds(const std::vector<uint32_t> *knownIds)
{
    std::unordered_set<uint32_t> known(knownIds->begin(), knownIds->end());
    for (auto it = mRecords.begin(); it != mRecords.end();) {
        const uint32_t widened = static_cast<uint32_t>(static_cast<int32_t>(it->first));
        if (known.find(widened) == known.end()) {
            it = mRecords.erase(it);
            mDirty = 1;
        } else {
            ++it;
        }
    }
    for (auto it = mPairs.begin(); it != mPairs.end();) {
        const uint32_t widened = static_cast<uint32_t>(static_cast<int32_t>(it->first));
        if (known.find(widened) == known.end()) {
            it = mPairs.erase(it);
            mDirty = 1;
        } else {
            ++it;
        }
    }
}

// ---- cIGZSerializable ----

bool cTSBusinessInfo::Write(ifaces::cIGZOStream *stream)
{
    stream->SetUint32(kWriteVersion);
    stream->SetSint32(mSummary.mRank);
    stream->SetSint32(mSummary.mHighestRank);
    stream->SetSint32(mSummary.mRemoteIncomeDecay);
    stream->SetFloat32(mSummary.mWholesaleMultiplier);
    stream->SetUint32(mSummary.mFlags);

    stream->SetSint32(static_cast<int32_t>(mRecords.size()));
    for (const auto &[id, rec] : mRecords) {
        stream->SetSint16(id);
        stream->SetSint32(rec.mLoyalty);
        stream->SetSint32(BusinessRecord::kUsedCount);
        for (int32_t value : rec.mUsedObjectGuids) {
            stream->SetSint32(value);
        }
        stream->SetSint32(BusinessRecord::kUsedCount);
        for (int32_t value : rec.mUsedServiceIds) {
            stream->SetSint32(value);
        }
        stream->SetSint32(rec.mNextObjectGuid);
        stream->SetSint32(rec.mNextServiceId);
        stream->SetSint32(rec.mLoyaltyStars);
    }

    stream->SetSint32(static_cast<int32_t>(mPairs.size()));
    for (const auto &[id, pair] : mPairs) {
        stream->SetSint16(id);
        stream->SetSint32(pair.mWageLevel);
        stream->SetSint32(pair.mFairWage);
    }

    stream->SetSint32(static_cast<int32_t>(mHistory.size()));
    for (const BusinessDayEntry &day : mHistory) {
        stream->SetUint32(day.mDaySpan);
        cRZAutoRefCount<cIGZSerializable> serial;
        day.mReport->QueryInterface(kSerializableId, serial.AsPPVoid());
        if (serial) {
            serial->Write(stream);
        }
    }

    stream->SetUint32(mRollupCount);
    return stream->GetError() == 0;
}

bool cTSBusinessInfo::Read(ifaces::cIGZIStream *stream)
{
    uint32_t version = 0;
    stream->GetUint32(&version);
    if (version < 3) {
        return ReadLegacy(version, stream);
    }

    stream->GetSint32(&mSummary.mRank);
    stream->GetSint32(&mSummary.mHighestRank);
    stream->GetSint32(&mSummary.mRemoteIncomeDecay);
    stream->GetFloat32(&mSummary.mWholesaleMultiplier);
    stream->GetUint32(&mSummary.mFlags);

    int32_t recordCount = 0;
    stream->GetSint32(&recordCount);
    for (int32_t i = 0; i < recordCount; ++i) {
        BusinessRecord rec{};
        int16_t key = 0;
        stream->GetSint16(&key);
        stream->GetSint32(&rec.mLoyalty);

        // ORIGINAL-BUG: 0x47c8a0 writes countA/countB entries directly into the 10-element stack arrays without
        // bounds checks; consume the stream count verbatim but store only within BusinessRecord::kUsedCount.
        int32_t countA = 0;
        stream->GetSint32(&countA);
        for (int32_t j = 0; j < countA; ++j) {
            int32_t value = 0;
            stream->GetSint32(&value);
            if (j < BusinessRecord::kUsedCount) rec.mUsedObjectGuids[j] = value;
        }

        int32_t countB = 0;
        stream->GetSint32(&countB);
        for (int32_t j = 0; j < countB; ++j) {
            int32_t value = 0;
            stream->GetSint32(&value);
            if (j < BusinessRecord::kUsedCount) rec.mUsedServiceIds[j] = value;
        }

        stream->GetSint32(&rec.mNextObjectGuid);
        stream->GetSint32(&rec.mNextServiceId);
        stream->GetSint32(&rec.mLoyaltyStars);
        mRecords[key] = rec;
    }

    int32_t pairCount = 0;
    stream->GetSint32(&pairCount);
    for (int32_t i = 0; i < pairCount; ++i) {
        int16_t key = 0;
        BusinessPair pair{};
        stream->GetSint16(&key);
        stream->GetSint32(&pair.mWageLevel);
        stream->GetSint32(&pair.mFairWage);
        mPairs[key] = pair;
    }

    int32_t historyCount = 0;
    stream->GetSint32(&historyCount);
    mHistory.resize(static_cast<size_t>(historyCount));
    for (int32_t i = 0; i < historyCount; ++i) {
        BusinessDayEntry &day = mHistory[static_cast<size_t>(i)];
        stream->GetUint32(&day.mDaySpan);
        cIGZCOM *com = GZCOM();
        com->GetClassObject(nTSBusiness::cIExpenseReport::kClassId, nTSBusiness::cIExpenseReport::kInterfaceId,
                            day.mReport.AsPPVoid());
        cRZAutoRefCount<cIGZSerializable> serial;
        day.mReport->QueryInterface(kSerializableId, serial.AsPPVoid());
        if (serial) {
            serial->Read(stream);
        }
    }

    if (version > 3) {
        stream->GetUint32(&mRollupCount);
    }

    mDirty = 0;
    return stream->GetError() == 0;
}

bool cTSBusinessInfo::ReadLegacy(uint32_t version, ifaces::cIGZIStream *stream)
{
    // ORIGINAL-BUG: 0x47cdf0 passes file-supplied summarySize/recordSize/pairSize straight to GetVoid without
    // clamping to sizeof(BusinessSummary)/sizeof(BusinessRecord)/sizeof(BusinessPair); ReadClampedVoid preserves
    // stream position while preventing buffer overflow on malformed saves.
    int32_t summarySize = 0;
    stream->GetSint32(&summarySize);
    ReadClampedVoid(stream, &mSummary, sizeof(mSummary), summarySize);

    int32_t recordCount = 0;
    int32_t recordSize = 0;
    stream->GetSint32(&recordCount);
    stream->GetSint32(&recordSize);
    BusinessRecord rec{};
    for (int32_t i = 0; i < recordCount; ++i) {
        int16_t key = 0;
        stream->GetSint16(&key);
        ReadClampedVoid(stream, &rec, sizeof(rec), recordSize);
        mRecords[key] = rec;
    }

    int32_t pairCount = 0;
    int32_t pairSize = 0;
    stream->GetSint32(&pairCount);
    stream->GetSint32(&pairSize);
    BusinessPair pair{};
    for (int32_t i = 0; i < pairCount; ++i) {
        int16_t key = 0;
        stream->GetSint16(&key);
        ReadClampedVoid(stream, &pair, sizeof(pair), pairSize);
        mPairs[key] = pair;
    }

    int32_t historyCount = 0;
    stream->GetSint32(&historyCount);
    mHistory.resize(static_cast<size_t>(historyCount));

    if (version < 2) {
        int32_t metricCount = 0;
        stream->GetSint32(&metricCount);
        for (int32_t i = 0; i < historyCount; ++i) {
            BusinessDayEntry &day = mHistory[static_cast<size_t>(i)];
            stream->GetUint32(&day.mDaySpan);
            cIGZCOM *com = GZCOM();
            com->GetClassObject(nTSBusiness::cIExpenseReport::kClassId, nTSBusiness::cIExpenseReport::kInterfaceId,
                                day.mReport.AsPPVoid());
            for (int32_t j = 0; j < metricCount; ++j) {
                int32_t value = 0;
                stream->GetSint32(&value);
                day.mReport->Set(static_cast<uint32_t>(j), value);
            }
        }
    } else {
        for (int32_t i = 0; i < historyCount; ++i) {
            BusinessDayEntry &day = mHistory[static_cast<size_t>(i)];
            stream->GetUint32(&day.mDaySpan);
            cIGZCOM *com = GZCOM();
            com->GetClassObject(nTSBusiness::cIExpenseReport::kClassId, nTSBusiness::cIExpenseReport::kInterfaceId,
                                day.mReport.AsPPVoid());
            cRZAutoRefCount<cIGZSerializable> serial;
            day.mReport->QueryInterface(kSerializableId, serial.AsPPVoid());
            if (serial) {
                serial->Read(stream);
            }
        }
    }

    mDirty = 0;
    return stream->GetError() == 0;
}

uint32_t cTSBusinessInfo::GetGZCLSID()
{
    return kClassId;
}
