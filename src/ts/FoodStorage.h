#pragma once
#include <cstdint>
#include <vector>

class cITSInventory;
class cITSObject;
class cITSPerson;

// What the fridge's and the juicer's dialogs do with the food a Sim carries (RVAs 1.18.0.187). An item is an object on the
// lot, by its id, and the token of the Sim's inventory it was made from: `objectIds` and `tokens` have one entry each.
namespace food {

// Fields of an object's definition that tell food apart.
enum DefinitionField : uint32_t {
    kKindField = 0x4b,
    // The food's subcategory. Of fresh food it is the kind of fish, with 0 for produce: the lot's inventory keeps
    // count of fish (0x54b5a1), produce becomes food points, and the juicer takes produce alone (0x700698).
    kCountedField = 0x4c,
};
enum Kind : int32_t {
    kFreshFood = 0x7c, // the fridge takes it
    kJuicerFood = 0xaa, // the raw boot a Sim can fish up; only the juicer takes it (0x700698, 0x549cdc)
};

// 0x54b490 (__cdecl): puts fresh food into the fridge: into the lot's inventory, or as points into the fridge's own store.
// The Sim no longer has it.
void __cdecl StoreInFridge(cITSPerson *person, cITSObject *fridge, const std::vector<int16_t> &objectIds,
                           const std::vector<int16_t> &tokens);

// 0x549c30 (__cdecl): has the juicer's tree take the items in. The Sim no longer has the food among them. Without a juicer
// the food is only taken away.
void __cdecl PutInJuicer(cITSPerson *person, cITSObject *juicer, const std::vector<int16_t> &objectIds,
                         const std::vector<int16_t> &tokens);

// 0x549dc0 (__cdecl): has the juicer's tree give the items out. Nothing without a juicer or a person.
void __cdecl TakeOutOfJuicer(cITSObject *juicer, cITSPerson *person, const std::vector<int16_t> &objectIds);

// 0x54a3c0 (__cdecl): the inventory of the lot being played, or of lot 0 without a game; null without a neighbourhood.
cITSInventory *__cdecl CurrentLotInventory();

} // namespace food
