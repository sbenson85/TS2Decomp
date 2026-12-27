#include "ts/cTSTreeConstant.h"

#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "rz/cIGZVariant.h"
#include "ts/cITSPersistDBRecord.h"

namespace {
constexpr uint32_t kPersistRecordIid = 0x3b2271c0; // cITSPersistDBRecord, which older versions read the strings through
constexpr uint32_t kFirstVersionWithRange = 1;
constexpr uint32_t kFirstVersionWithGZStrings = 0x3f;
constexpr int16_t kDefaultRangeHigh = 100;
} // namespace

bool cTSTreeConstant::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kIid) return false;
    *out = static_cast<cITSTreeConstant *>(this);
    AddRef();
    return true;
}

uint32_t cTSTreeConstant::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

bool cTSTreeConstant::Write(ifaces::cIGZOStream *stream)
{
    stream->SetUint32(mInUse);
    stream->SetUint32(static_cast<uint32_t>(mOrder));
    stream->SetGZStr(&mName);
    stream->SetGZStr(&mDescription);
    stream->SetUint8(mHasRange);
    stream->SetSint16(mRangeLow);
    stream->SetSint16(mRangeHigh);
    return stream->GetError() == 0;
}

bool cTSTreeConstant::Read(ifaces::cIGZIStream *stream)
{
    // cTSTreeConstants::Read left the format version on the stream.
    const uint32_t version = *static_cast<cIGZVariant *>(stream->GetMetadata())->AsUint32Ref();

    uint32_t word = 0;
    stream->GetUint32(&word);
    mInUse = word;
    stream->GetUint32(&word);
    mOrder = static_cast<int32_t>(word);

    if (version >= kFirstVersionWithGZStrings) {
        stream->GetGZStr(&mName);
        stream->GetGZStr(&mDescription);
    } else {
        cRZAutoRefCount<cITSPersistDBRecord> record;
        if (stream->QueryInterface(kPersistRecordIid, record.AsPPVoid())) {
            record->GetPaddedCString(&mName);
            record->GetPaddedCString(&mDescription);
        }
    }

    if (version >= kFirstVersionWithRange) {
        uint8_t hasRange = 0;
        stream->GetUint8(&hasRange);
        mHasRange = hasRange != 0;
        stream->GetSint16(&mRangeLow);
        stream->GetSint16(&mRangeHigh);
    } else {
        mHasRange = false;
        mRangeLow = kDefaultRangeHigh; // ORIGINAL-BUG: 0x44ca71 the default high end is stored in the low one
    }
    return stream->GetError() == 0;
}

bool cTSTreeConstant::GetRange(int16_t *low, int16_t *high)
{
    if (!mHasRange) return false;
    *low = mRangeLow;
    *high = mRangeHigh;
    return true;
}

void cTSTreeConstant::SetRange(int16_t low, int16_t high)
{
    mRangeLow = low;
    mRangeHigh = high;
}

void cTSTreeConstant::CopyFrom(cITSTreeConstant *other)
{
    if (!other) return;
    SetName(other->GetName()->ToChar());
    SetDescription(other->GetDescription()->ToChar());
    SetValue(other->GetValue());
    int16_t low = 0, high = 0;
    if (other->GetRange(&low, &high)) {
        SetRange(low, high);
        SetHasRange(true);
    } else {
        SetHasRange(false);
    }
}
