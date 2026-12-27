// What the food dialogs list (src/ui/FoodTokenFilters.h). Built /O1 as the game's.
#include "ui/FoodTokenFilters.h"

#include "game/vtable.h"
#include "ifaces/GscObjectTable.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/FoodStorage.h"
#include "ts/ObjectQueries.h"
#include "ts/cEdithObjectDefinition.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"

namespace {

enum TokenFlag : uint16_t { kOwned = 1, kUnidentified2 = 2, kPurged = 4 };

bool IsOwned(uint16_t flags) { return (flags & (kOwned | kUnidentified2 | kPurged)) == kOwned; }

cITSObjectSelector *SelectorOf(ifaces::GscObjectDefTable *definitions, cITSInventoryToken *token)
{
    return static_cast<cITSObjectSelector *>(definitions->FindRecord(token->GetGuid()));
}

cITSObjectDefinition *DefinitionOf(cITSObjectSelector *selector) { return As<cITSObjectDefinition>(selector->GetDefinition()); }

// The plates a dish for the judges can be on, by their token's guid.
constexpr uint32_t kPlateGuid = 0xc1ea2d1, kOtherPlateGuid = 0x4c32dfe0;

// Of the food on a plate.
constexpr uint32_t kQualityWord = 2;
// UNKNOWN: the dish counts when it is above 4 (0x714e8e); the food objects' label lists don't name attribute 13
constexpr uint32_t kUnidentifiedWord13 = 0xd;
constexpr uint32_t kSpoiledWord = 0x11;       // its low two bits make the dish the worst one (0x714eb0)
constexpr int16_t kSpoiledMask = 3;
constexpr auto kNotForJudges = static_cast<int32_t>(0xafd872a2); // "Food - Drink - Instant Meal" (0x714ed2)
constexpr int16_t kWorstQuality = -1;

} // namespace

bool cTSFridgeTokenFilter::Accept(cITSInventoryToken *token)
{
    if (!token || !IsOwned(token->GetFlags())) return false;
    cITSObjectSelector *const selector = SelectorOf(mDefinitions, token);
    return selector && DefinitionOf(selector)->GetField(food::kKindField) == food::kFreshFood;
}

bool cTSJuicerTokenFilter::Accept(cITSInventoryToken *token)
{
    if (!token || !IsOwned(token->GetFlags())) return false;
    cITSObjectSelector *const selector = SelectorOf(mDefinitions, token);
    if (!selector) return false;
    cITSObjectDefinition *const definition = DefinitionOf(selector);
    if (definition->GetField(food::kKindField) == food::kFreshFood && definition->GetField(food::kCountedField) == 0)
        return true;
    return definition->GetField(food::kKindField) == food::kJuicerFood;
}

bool cTSLeftoverTokenFilter::Accept(cITSInventoryToken *token)
{
    constexpr int16_t kObjectCategory = 1;
    if (!token) return false;
    const int16_t category = token->GetCategory();
    if (!IsOwned(token->GetFlags()) || category != kObjectCategory) return false;
    cITSObjectSelector *const selector = SelectorOf(mDefinitions.Get(), token);
    // The original reads the definition's kind, and more of it for the kind 0x25, but does not use either.
    return selector && DefinitionOf(selector) != nullptr;
}

cTSFoodJudgingTokenFilter::cTSFoodJudgingTokenFilter(cITSPerson *person) : mDefinitions(TSGlobals()->GetObjectDefTable())
{
    if (!person) return;
    if (auto *const inventory = As<cITSInventory>(person->GetSimInventory())) {
        const auto count = static_cast<int16_t>(inventory->TokenCount());
        for (int16_t i = 0; i < count; ++i) {
            cITSInventoryToken *const token = inventory->GetTokenAt(i);
            if (!token) continue;
            const uint32_t guid = token->GetGuid();
            if (guid != kPlateGuid && guid != kOtherPlateGuid) continue;
            if ((token->GetFlags() & (kOwned | kPurged)) == kOwned) Look(person, token);
        }
    }
    for (const auto &[guid, dish] : mBest) mPending[dish.mToken] = true;
}

cTSFoodJudgingTokenFilter::~cTSFoodJudgingTokenFilter() = default;

void cTSFoodJudgingTokenFilter::Look(cITSPerson *person, cITSInventoryToken *plateToken)
{
    cITSObject *const plate = ObjectOf(person->LoadFromSimInventory(static_cast<int32_t>(plateToken->GetObjectId())));
    if (!plate) return;
    auto *const dish = As<cITSObject>(plate->GetSlotObject(0));
    if (dish && dish->GetOwner2Word(kUnidentifiedWord13) > 4) {
        const bool isSpoiled = (dish->GetOwner2Word(kSpoiledWord) & kSpoiledMask) != 0;
        const int16_t quality = isSpoiled ? kWorstQuality : dish->GetOwner2Word(kQualityWord);
        const int32_t guid = dish->GetObjectInfo()->GetGUID();
        if (guid != kNotForJudges) {
            const auto best = mBest.find(guid);
            if (best == mBest.end() || quality > best->second.mQuality) mBest[guid] = {quality, plateToken};
        }
    }
    TSGlobals()->GetObjectTable()->DeleteObject(plate->GetObjectId());
}

bool cTSFoodJudgingTokenFilter::Accept(cITSInventoryToken *token) { return token && mPending.erase(token) != 0; }
