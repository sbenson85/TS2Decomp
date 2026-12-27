#include "hook/hooks.h"
#include "ui/cTSWinProcCollectionDialog.h"
#include "ui/cTSWinProcCollectionsSortDialog.h"
#include "ui/cTSWinProcProductSortDialog.h"
#include "ui/cTSWinProcSelectCollectionDialog.h"

#pragma comment(linker, "/include:??0cTSWinProcCollectionDialog@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSWinProcProductSortDialog@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSWinProcCollectionsSortDialog@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSWinProcSelectCollectionDialog@@QAE@XZ")

// The dialogs about the player's collections: cTSUIDialogManager, still the game's, makes them. With the constructors
// hooked every object carries our tables, and only our dialogs make the grids and thumbnails in them.
namespace {

const HookSpec kHooks[] = {
    {"cTSWinProcCollectionDialog_ctor", 0x7b9b20, 32, 0x98a4e0a1,
     const_cast<uint8_t *>(&cTSWinProcCollectionDialog_Constructor)},
    {"cTSWinProcProductSortDialog_ctor", 0x7bac31, 32, 0x64e5e075,
     const_cast<uint8_t *>(&cTSWinProcProductSortDialog_Constructor)},
    {"cTSWinProcCollectionsSortDialog_ctor", 0x7bb274, 32, 0xfe3779ac,
     const_cast<uint8_t *>(&cTSWinProcCollectionsSortDialog_Constructor)},
    {"cTSWinProcSelectCollectionDialog_ctor", 0x7bb687, 32, 0x76c60db7,
     const_cast<uint8_t *>(&cTSWinProcSelectCollectionDialog_Constructor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
