#include "hook/hooks.h"
#include "ui/CustomPaintingHelpers.h"
#include "ui/cTSWinProcBusinessDialogs.h"
#include "ui/cTSWinProcCustomPaintingDialogs.h"

// The scripts' dialogs for a business and for a painting of the player's own. The five COM factories make every one of them
// (and the painting dialogs their grid and its cells), so all of their own bodies are in effect through them and trapped.
// The three helpers that load and save a picture are called by another dialog of the game's too (0x709943, 0x70999e).
namespace {

const HookSpec kHooks[] = {
    {"cTSWinProcManageBusinessDialog_Create", 0x6f510f, 32, 0xf27a76a8,
     reinterpret_cast<void *>(&cTSWinProcManageBusinessDialog::Create)},
    {"cTSWinProcSetWageDialog_Create", 0x6f5350, 32, 0x882344a7,
     reinterpret_cast<void *>(&cTSWinProcSetWageDialog::Create)},
    {"cTSWinProcOfferJobDialog_Create", 0x6f56ce, 32, 0x8f8edeff,
     reinterpret_cast<void *>(&cTSWinProcOfferJobDialog::Create)},
    {"cTSWinProcCustomPaintingDialog_Create", 0x6f888d, 32, 0x047ddbd3,
     reinterpret_cast<void *>(&cTSWinProcCustomPaintingDialog::Create)},
    {"cTSWinProcCustomDraftDialog_Create", 0x6f95bc, 32, 0xc01a2774,
     reinterpret_cast<void *>(&cTSWinProcCustomDraftDialog::Create)},
    {"custom_painting_LoadPictureFile", 0xb71740, 32, 0x1ea6349d,
     reinterpret_cast<void *>(&custom_painting::LoadPictureFile)},
    {"custom_painting_SaveMaterial", 0xc24f90, 32, 0xd7e14caf, reinterpret_cast<void *>(&custom_painting::SaveMaterial)},
    {"custom_painting_SaveTexture", 0xc251a0, 32, 0x62007647, reinterpret_cast<void *>(&custom_painting::SaveTexture)},
};
REGISTER_HOOKS(kHooks);

} // namespace
