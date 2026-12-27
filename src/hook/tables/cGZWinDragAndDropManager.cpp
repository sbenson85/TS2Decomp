#include "hook/hooks.h"
#include "ui/cGZWinDragAndDropManager.h"

namespace {

const HookSpec kHooks[] = {
    {"cGZWinDragAndDropManager_Create", 0x92f74b, 32, 0x361354dc,
     reinterpret_cast<void *>(&cGZWinDragAndDropManager::Create)},
    {"cGZWinDragAndDropManager_Construct", 0x96f35b, 32, 0x6c57fe4b,
     reinterpret_cast<void *>(&cGZWinDragAndDropManagerAdapters::Construct)},
};
REGISTER_HOOKS(kHooks);

} // namespace
