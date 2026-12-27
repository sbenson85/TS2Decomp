#include "ts/cTSBusinessExpenseReport.h"

#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"

#include <algorithm>
#include <iterator>
#include <limits>

namespace nTSBusiness {
namespace {

constexpr uint32_t kSerializableIid = 0xe4fda3d4;

// The extremes of a report that nothing was entered in.
constexpr int32_t kNoMin = std::numeric_limits<int32_t>::max();
constexpr int32_t kNoMax = std::numeric_limits<int32_t>::min();

} // namespace

cIExpenseReport *__cdecl cExpenseReport::Create() { return new cExpenseReport; }

cExpenseReport::cExpenseReport() { cExpenseReport::Clear(); }

bool cExpenseReport::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid == kInterfaceId) {
        *out = static_cast<cIExpenseReport *>(this);
    } else if (riid == kSerializableIid) {
        *out = static_cast<cIGZSerializable *>(this);
    } else {
        return cTSExpenseReport::QueryInterface(riid, out);
    }
    AddRef();
    return true;
}

void cExpenseReport::Add(uint32_t category, int32_t amount)
{
    cTSExpenseReport::Add(category, amount);
    UpdateExtremes();
}

void cExpenseReport::Set(uint32_t category, int32_t amount)
{
    cTSExpenseReport::Set(category, amount);
    UpdateExtremes();
}

void cExpenseReport::Clear()
{
    cTSExpenseReport::Clear();
    std::fill(std::begin(mMin), std::end(mMin), kNoMin);
    std::fill(std::begin(mMax), std::end(mMax), kNoMax);
}

void cExpenseReport::UpdateExtremes()
{
    for (uint32_t metric = 0; metric < kMetricCount; ++metric) {
        const int32_t value = GetMetric(metric);
        mMin[metric] = std::min(mMin[metric], value);
        mMax[metric] = std::max(mMax[metric], value);
    }
}

int32_t cExpenseReport::GetMetric(uint32_t metric)
{
    switch (metric) {
    case kIncome: return GetIncome();
    case kExpense: return GetExpense();
    case kProfit: {
        const int32_t expense = GetExpense();
        return GetIncome() - expense;
    }
    default: return 0;
    }
}

int32_t cExpenseReport::GetMinMetric(uint32_t metric) { return metric < kMetricCount ? mMin[metric] : kNoMin; }

int32_t cExpenseReport::GetMaxMetric(uint32_t metric) { return metric < kMetricCount ? mMax[metric] : kNoMax; }

void cExpenseReport::Merge(cIExpenseReport *other)
{
    if (other) Merge(*other);
}

void cExpenseReport::Merge(cIExpenseReport &other)
{
    for (uint32_t category = 0; category < kCategoryCount; ++category) Add(category, other.Get(category));
    for (uint32_t metric = 0; metric < kMetricCount; ++metric) {
        mMin[metric] = std::min(mMin[metric], other.GetMinMetric(metric));
        mMax[metric] = std::max(mMax[metric], other.GetMaxMetric(metric));
    }
}

bool cExpenseReport::Write(ifaces::cIGZOStream *stream)
{
    stream->SetUint16(kWriteVersion);
    stream->SetUint8(kCategoryCount);
    for (uint32_t category = 0; category < kCategoryCount; ++category) stream->SetSint32(Get(category));
    stream->SetUint8(kMetricCount);
    for (uint32_t metric = 0; metric < kMetricCount; ++metric) {
        stream->SetSint32(mMin[metric]);
        stream->SetSint32(mMax[metric]);
    }
    return !stream->GetError();
}

bool cExpenseReport::Read(ifaces::cIGZIStream *stream)
{
    uint16_t version = 0; // read, but there is only the one
    stream->GetUint16(&version);

    // ORIGINAL-BUG: both counts are taken as the file has them; more than kCategoryCount or kMetricCount write past the
    // arrays.
    int32_t amount = 0;
    uint8_t categories = 0;
    stream->GetUint8(&categories);
    for (uint8_t category = 0; category < categories; ++category) {
        stream->GetSint32(&amount);
        Set(category, amount);
    }
    uint8_t metrics = 0;
    stream->GetUint8(&metrics);
    for (uint8_t metric = 0; metric < metrics; ++metric) {
        stream->GetSint32(&mMin[metric]);
        stream->GetSint32(&mMax[metric]);
    }
    return !stream->GetError();
}

} // namespace nTSBusiness
