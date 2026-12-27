// Objects bought with aspiration points (src/ui/ObjectRewards.h).
#include "ui/ObjectRewards.h"

#include "ifaces/cITSObjectDefinition.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"

#include <cstdint>

namespace {

constexpr uint32_t kFunctionSortField = 0x28; // of an object definition: the catalogue sorts it is listed in
constexpr int32_t kSortAspirationRewards = 0x400;

} // namespace

bool IsAspirationReward(cITSObject *item)
{
    if (!item) return false;
    cITSObjectSelector *const info = item->GetObjectInfo();
    return IsAspirationReward(info ? info->GetMaster() : nullptr);
}

bool IsAspirationReward(cITSObjectSelector *selector)
{
    if (!selector) return false;
    ifaces::cITSObjectDefinition *const definition = selector->GetDefinition();
    return definition && (definition->GetField(kFunctionSortField) & kSortAspirationRewards) != 0;
}
