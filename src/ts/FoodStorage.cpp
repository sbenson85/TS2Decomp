// What the fridge's and the juicer's dialogs do with food (src/ts/FoodStorage.h).
#include "ts/FoodStorage.h"

#include "game/vtable.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "simantics/TreeSim.h"
#include "ts/ObjectQueries.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ts/cTSSimulator.h"
#include "ts/cEdithObjectDefinition.h"

#include <algorithm>

namespace food {
namespace {

constexpr uint16_t kPurgeFlag = 4;       // marks a token for cITSInventory::PurgeMarkedTokens
constexpr int16_t kStackKeyProperty = 1; // of a token: what the lot's inventory tells its stacks apart by, with the guid
constexpr int32_t kLotNumberGlobal = 10; // of the simulator

constexpr char kFoodPointsTree[] = "CT - Get Fresh Food Points";
constexpr uint32_t kFoodPointsWord = 3; // of the fridge
constexpr int32_t kMostFoodPoints = 30000;

// The juicer's trees. Each is given an item's object id.
constexpr uint32_t kPutInTree = 0x2010;
constexpr uint32_t kTakeOutTree = 0x2011;

// The object's definition record, held while it is looked at.
class HeldDefinition {
public:
    explicit HeldDefinition(cITSObject *object)
        : mSelector(object->GetObjectInfo()), mDefinition(As<cITSObjectDefinition>(mSelector->GetDefinition()))
    {
    }
    int32_t Field(DefinitionField field) const { return mDefinition->GetField(field); }

private:
    cRZAutoRefCount<cITSObjectSelector> mSelector;
    cITSObjectDefinition *mDefinition;
};

void RunJuicerTree(cITSObject *juicer, uint32_t treeId, int16_t itemId)
{
    constexpr uint32_t kUnidentified1c = 3; // as cITSTreeSim::StartTree passes
    auto argument = static_cast<uint16_t>(itemId);
    const uint16_t juicerId = juicer->GetObjectId();
    juicer->GetTreeSim()->CallTree(As<ifaces::TreeOwner>(juicer->GetTreeOwner()), juicerId, treeId, juicerId,
                                   kUnidentified1c, &argument, 0, 0);
}

int16_t FoodPointsOf(cITSObject *item)
{
    if (!item->RunTreeByName(As<ifaces::TreeOwner>(item->GetTreeOwner()), item->GetObjectId(), kFoodPointsTree, nullptr, 0,
                             0, false))
        return 0;
    return item->GetArgument(0);
}

} // namespace

void __cdecl StoreInFridge(cITSPerson *person, cITSObject *fridge, const std::vector<int16_t> &objectIds,
                           const std::vector<int16_t> &tokens)
{
    const cRZAutoRefCount<cITSSimulator> simulator(static_cast<cITSSimulator *>(TSGlobals()->GetSimulator()));
    auto *const lotInventory = As<cITSInventory>(
        TSGlobals()->GetNeighborhood()->GetLotInventory(simulator->GetGlobal(kLotNumberGlobal)));
    auto *const inventory = As<cITSInventory>(person->GetSimInventory());
    for (size_t i = 0; i < objectIds.size(); ++i) {
        cITSObject *const item = ObjectOf(objectIds[i]);
        const HeldDefinition definition(item);
        if (definition.Field(kKindField) != kFreshFood) continue;
        cITSInventoryToken *const token = inventory->GetTokenAt(tokens[i]);
        if (definition.Field(kCountedField) != 0) {
            lotInventory->AddEntryCount(token->GetGuid(), token->GetProperty(kStackKeyProperty), token->GetFlags(), 1);
        } else {
            const int32_t points = FoodPointsOf(item);
            const int32_t total = fridge->GetOwnerWord(kFoodPointsWord) + points;
            fridge->SetOwnerWord(kFoodPointsWord, static_cast<uint32_t>(std::min(total, kMostFoodPoints)));
        }
        token->AddFlags(kPurgeFlag);
    }
    inventory->PurgeMarkedTokens();
}

void __cdecl PutInJuicer(cITSPerson *person, cITSObject *juicer, const std::vector<int16_t> &objectIds,
                         const std::vector<int16_t> &tokens)
{
    auto *const inventory = As<cITSInventory>(person->GetSimInventory());
    for (size_t i = 0; i < objectIds.size(); ++i) {
        const HeldDefinition definition(ObjectOf(objectIds[i]));
        const int32_t kind = definition.Field(kKindField);
        if (kind != kFreshFood && kind != kJuicerFood) continue;
        inventory->GetTokenAt(tokens[i])->AddFlags(kPurgeFlag);
        if (juicer) RunJuicerTree(juicer, kPutInTree, objectIds[i]);
    }
    inventory->PurgeMarkedTokens();
}

void __cdecl TakeOutOfJuicer(cITSObject *juicer, cITSPerson *person, const std::vector<int16_t> &objectIds)
{
    if (!person || !juicer) return;
    for (size_t i = 0; i < objectIds.size(); ++i) RunJuicerTree(juicer, kTakeOutTree, objectIds[i]);
}

cITSInventory *__cdecl CurrentLotInventory()
{
    cITSNeighborhood *const neighborhood = TSGlobals()->GetNeighborhood();
    if (!neighborhood) return nullptr;
    auto *const game = static_cast<cITSGameStateController *>(GetGameStateController());
    return As<cITSInventory>(neighborhood->GetLotInventory(game ? game->GetCurrentLotNumber() : 0));
}

} // namespace food
