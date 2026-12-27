#include "simantics/SnapReport.h"

#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/SimServiceC.h"
#include "ifaces/cTSObject.h"
#include "rz/StaticGetters2.h"

#include <cstring>

namespace {

constexpr size_t kNodeValueOffset = 0x10;

enum Kind : uint32_t { kKindService = 0, kKindObjectWithCode = 1, kKindObjectOnly = 2 };

} // namespace

uint8_t SnapErrorReport::LookupMessage(void **message)
{
    switch (mKind) {
    case kKindService: {
        void *service = GetCachedSingletonC();
        return As<ifaces::SimServiceC>(service)->LookupSnapMessageByCode(mCode, message);
    }
    case kKindObjectWithCode:
        if (!mObject) return 0;
        return As<ifaces::cTSObject>(mObject)->LookupSnapMessageByCode(mCode, message);
    case kKindObjectOnly:
        if (!mObject) return 0;
        return As<ifaces::cTSObject>(mObject)->LookupSnapMessage(message);
    default:
        return 0;
    }
}

SnapErrorReport *SnapStateReports::BuildReport(SnapErrorReport *out) const
{
    if (mReportCount == 0) {
        // The empty report: only the code, the object and the kind are written.
        out->mCode = 0;
        out->mObject = nullptr;
        out->mKind = 0;
        return out;
    }
    const uint8_t *const head = static_cast<const uint8_t *>(mReportsHead);
    const uint8_t *const first = *reinterpret_cast<const uint8_t *const *>(head); // the head's left link: the first node
    const SnapErrorReport *const value = reinterpret_cast<const SnapErrorReport *>(first + kNodeValueOffset);
    out->mCode = value->mCode;
    std::memcpy(out->mDetail, value->mDetail, sizeof(out->mDetail));
    out->mObject = value->mObject;
    if (out->mObject) As<cIGZUnknown>(out->mObject)->AddRef();
    out->mKind = value->mKind;
    return out;
}
