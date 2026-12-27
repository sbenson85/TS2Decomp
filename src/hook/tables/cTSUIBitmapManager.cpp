#include "hook/hooks.h"
#include "ui/cTSUIBitmapManager.h"
#include "ui/cTSUIScriptServiceRefs.h"

// cTSUIBitmapManager (standalone shape): the factory 0x724926 is hooked, so every manager the game makes carries our
// vtables. The constructor 0x7246ce (its only caller is the factory), the destructor 0x724789, the deleting destructor
// 0x724812 and every slot are reached only through the game's vtables 0xdf367c / 0xdf369c, which no object carries now, and
// are trapped under this hook. 0x5c7444 and 0x6754b3 keep original callers (the pie menu, the 0x98* UI windows) and are
// hooked; the loader's constructor, destructor and slots hang from the same factory hook through GetBuffer.
namespace {
const HookSpec kHooks[] = {
    {"cTSUIBitmapManager_Create", 0x724926, 32, 0x0c5f8ba8,
     reinterpret_cast<void *>(&cTSUIBitmapManagerAdapters::Create)},
    {"AcquireUIScriptService", 0x5c7444, 32, 0x62292d75,
     reinterpret_cast<void *>(&cTSUIScriptServiceRefsAdapters::AcquireUIScriptService)},
    {"AcquireDrawSystem", 0x6754b3, 32, 0x4f16ea44,
     reinterpret_cast<void *>(&cTSUIScriptServiceRefsAdapters::AcquireDrawSystem)},
};
REGISTER_HOOKS(kHooks);
} // namespace
