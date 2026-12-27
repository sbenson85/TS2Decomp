// The object tools' relatives: elevators, objects for sale, the inventory's objects.
#include "hook/hooks.h"
#include "ts/cTSUserToolElevator.h"
#include "ts/cTSUserToolInventoryObject.h"
#include "ts/cTSUserToolObjectForSale.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSUserToolInventoryObject_Create", 0x67b938, 32, 0xfd8b5a15,
     reinterpret_cast<void *>(&cTSUserToolInventoryObject::Create)},
    {"cTSUserToolObjectForSale_Create", 0x6b34eb, 32, 0x8e5d1851,
     reinterpret_cast<void *>(&cTSUserToolObjectForSale::Create)},
    {"cTSUserToolElevator_Create", 0x6a06ef, 32, 0x9852878e,
     reinterpret_cast<void *>(&cTSUserToolElevator::Create)},
    // cTSUserToolStandardAction (0x68bea2) is now ours (hook kept for any remaining original callers).
    {"cTSUserToolObjectForSale_DescribePriceLevel", 0x54cda0, 32, 0xc8091dca,
     reinterpret_cast<void *>(&cTSUserToolObjectForSale::DescribePriceLevel)},
    // So is cTSUserToolFireplace's slot 50 (0x69b9df).
    {"cTSUserToolElevator_PostObjectToolChosen", 0x69ec5e, 32, 0x0209f0e4,
     reinterpret_cast<void *>(&cTSUserToolElevator::PostObjectToolChosen)},
};
REGISTER_HOOKS(kHooks);

} // namespace
