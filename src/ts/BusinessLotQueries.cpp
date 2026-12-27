#include "ts/BusinessLotQueries.h"

#include "gz/cRZAutoRefCount.h"
#include "rz/Singleton_20ddfb.h"
#include "simantics/cTSBehavior.h"
#include "simantics/cTSBehaviorConstants.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighborhoodGroupData.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ui/UIQueries.h"

namespace {

constexpr uint32_t kWageConstants = 0x15f;

} // namespace

int32_t __cdecl OwnerOfLot(int32_t lotNumber)
{
    cITSGlobals *const globals = TSGlobals();
    if (!globals) return 0;
    auto *const lots = static_cast<cITSNeighborhoodGroupData *>(globals->GetUnidentified34());
    if (!lots) return 0;
    auto *const lot = static_cast<cITSLotInfo *>(lots->QueryByKey(lotNumber));
    return lot ? lot->GetUnidentified4C() : 0;
}

bool __cdecl GetWageFactors(WageFactors *out)
{
    cITSObject *const global = FindGlobalSimulationObject();
    if (!global) return false;
    cITSObjectSelector *const definition = global->GetObjectInfo();
    if (!definition) return false;
    cITSBehavior *const behavior = definition->GetBehavior();
    if (!behavior) return false;
    cRZAutoRefCount<cITSBehaviorConstants> constants;
    if (!static_cast<uint8_t>(behavior->GetConstants(kWageConstants, cITSBehaviorConstants::kIid, constants.AsPPVoid())))
        return false;

    const uint32_t count = constants->GetCount();
    out->resize(count);
    for (uint32_t i = 0; i < count; ++i)
        (*out)[i] = static_cast<float>(constants->GetConstant(static_cast<int32_t>(i))) * 0.01f;
    return true;
}
