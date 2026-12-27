#include "hook/hooks.h"
#include "ui/cTSWinProcChooseBreedDialog.h"
#include "ui/cTSWinProcMakePetDialog.h"
#include "ui/cTSWinProcPetVanityDialog.h"

// The dialogs that make a pet, dress one and choose a breed. The COM factories make every one, so all of their own bodies
// are in effect through them and trapped.
namespace {

const HookSpec kHooks[] = {
    {"cTSWinProcMakePetDialog_Create", 0x6fbc1f, 32, 0xb2d01281,
     reinterpret_cast<void *>(&cTSWinProcMakePetDialog::Create)},
    {"cTSWinProcPetVanityDialog_Create", 0x6fc4a8, 32, 0xa0c8322c,
     reinterpret_cast<void *>(&cTSWinProcPetVanityDialog::Create)},
    {"cTSWinProcChooseBreedDialog_Create", 0x6fc863, 32, 0x672fb2f7,
     reinterpret_cast<void *>(&cTSWinProcChooseBreedDialog::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
