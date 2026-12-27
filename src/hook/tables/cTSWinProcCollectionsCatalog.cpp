#include "cas/CollectionNames.h"
#include "hook/hooks.h"
#include "ui/cTSWinProcCollectionThumbnail.h"
#include "ui/cTSWinProcCollectionsCatalog.h"

#pragma comment(linker, "/include:??0cTSWinProcCollectionsCatalog@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSWinProcCollectionThumbnail@@QAE@XZ")

// The grid of the player's collections: with the constructors hooked every object carries our tables. Classes that are
// still the game's use the rest: cTSWinProcCollectionsGrid (of the dialog that sorts the collections) makes thumbnails and
// gives them their collection, and the dialogs ask for a collection's name.
namespace {

const HookSpec kHooks[] = {
    {"cTSWinProcCollectionsCatalog_ctor", 0x776d7e, 32, 0x2133bf23,
     const_cast<uint8_t *>(&cTSWinProcCollectionsCatalog_Constructor)},
    {"cTSWinProcCollectionThumbnail_ctor", 0x7d40d9, 32, 0x9c0d2caa,
     const_cast<uint8_t *>(&cTSWinProcCollectionThumbnail_Constructor)},
    {"cTSWinProcCollectionThumbnail_SetCollection", 0x7d4392, 32, 0xeb3accc8,
     MemberAddress(&cTSWinProcCollectionThumbnail::SetCollection)},
    {"GetCollectionName", 0xb60b80, 32, 0x2bd97ed1, reinterpret_cast<void *>(&nTSCASCore::GetCollectionName)},
};
REGISTER_HOOKS(kHooks);

} // namespace
