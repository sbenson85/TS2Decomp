// The catalogue's rewards (src/ui/RewardProducts.h). Built /O1 as the game's.
#include "ui/RewardProducts.h"

#include "game/vtable.h"
#include "gz/cGZMessageServer2.h"
#include "ifaces/cITSObjectDefinition.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/cRZMessage2Standard.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSProduct.h"
#include "ts/cTSCustomContentSupportProducts.h" // cIObjectProduct
#include "ts/cTSInventory.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ts/cTSWantSimulator.h"
#include "ui/ObjectRewards.h"
#include "ui/RelationshipParts.h" // SelectedPerson

namespace {

constexpr uint32_t kFunctionSortField = 0x28; // of an object definition: the catalogue sorts it is listed in
constexpr int32_t kSortCareerRewards = 0x800;
constexpr uint16_t kCareerRewardTokens = 7; // of a Sim's inventory entries
constexpr uint32_t kCareerRewardMovedMessage = 0x2d2fa4ea; // the object: the Sim

// The definition the object was made from, null without one.
cITSObjectSelector *MasterOf(cITSObject *item)
{
    cITSObjectSelector *const info = item->GetObjectInfo();
    return info ? info->GetMaster() : nullptr;
}

// Takes the reward's price from the selected Sim's aspiration points (`sign` 1), or gives it back (-1).
bool SpendPoints(cITSObject *reward, int32_t sign)
{
    if (!reward || !TSGlobals()) return false;
    cITSWantSimulator *const wants = TSGlobals()->GetWantFearService();
    cITSPerson *const person = wants ? relationship_ui::SelectedPerson() : nullptr;
    if (!person) return false;
    wants->SpendRewardPoints(As<ifaces::cITSPerson>(person), sign * reward->GetScaledAttribute29Or69());
    return true;
}

} // namespace

cRZAutoRefCount<cIObjectProduct> ObjectProductOf(cITSProduct *product)
{
    cRZAutoRefCount<cIObjectProduct> object;
    if (product) product->QueryInterface(cIObjectProduct::kInterfaceId, object.AsPPVoid());
    return object;
}

bool __cdecl IsAspirationReward(cITSProduct *product)
{
    const cRZAutoRefCount<cIObjectProduct> object = ObjectProductOf(product);
    return object && IsAspirationReward(object->GetSelector());
}

bool __cdecl IsCareerReward(cITSObjectSelector *selector)
{
    if (!selector) return false;
    ifaces::cITSObjectDefinition *const definition = selector->GetDefinition();
    return definition && (definition->GetField(kFunctionSortField) & kSortCareerRewards) != 0;
}

bool __cdecl IsCareerReward(cITSObject *item)
{
    return item && IsCareerReward(MasterOf(item));
}

bool __cdecl IsCareerReward(cITSProduct *product)
{
    const cRZAutoRefCount<cIObjectProduct> object = ObjectProductOf(product);
    return object && IsCareerReward(object->GetSelector());
}

bool __cdecl IsCareerRewardUnlocked(cITSObjectSelector *selector)
{
    if (!selector) return false;
    const cRZAutoRefCount<cITSPerson> person(relationship_ui::SelectedPerson());
    if (!person) return false;
    auto *const inventory = As<cITSInventory>(person->GetSimInventory());
    if (!inventory) return false;
    const auto end = inventory->EntriesEnd();
    return inventory->FindEntry(static_cast<uint32_t>(selector->GetGUID()), kCareerRewardTokens) != end;
}

bool __cdecl IsCareerRewardUnlocked(cITSProduct *product)
{
    const cRZAutoRefCount<cIObjectProduct> object = ObjectProductOf(product);
    return object && IsCareerRewardUnlocked(object->GetSelector());
}

bool __cdecl SpendAspirationPoints(cITSObject *reward) { return SpendPoints(reward, 1); }
bool __cdecl RefundAspirationPoints(cITSObject *reward) { return SpendPoints(reward, -1); }

bool __cdecl MoveCareerRewardToken(cITSObjectSelector *selector, bool giveBack)
{
    if (!selector) return false;
    const cRZAutoRefCount<cITSPerson> person(relationship_ui::SelectedPerson());
    auto *const inventory = person ? As<cITSInventory>(person->GetSimInventory()) : nullptr;
    if (!inventory) return false;

    const auto guid = static_cast<uint32_t>(selector->GetGUID());
    const bool moved = giveBack ? inventory->AddEntryCount(guid, kCareerRewardTokens, 0, 1)
                                : inventory->RemoveEntry(guid, kCareerRewardTokens);
    if (moved) {
        const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
        message->SetType(kCareerRewardMovedMessage);
        message->SetIGZUnknown(As<cIGZUnknown>(person.Get()));
        As<cIGZMessageServer2>(GetCachedMessageServer())->MessagePost(message.Get(), false);
    }
    return moved;
}

bool __cdecl MoveCareerRewardToken(cITSObject *reward, bool giveBack)
{
    return reward && MoveCareerRewardToken(MasterOf(reward), giveBack);
}
