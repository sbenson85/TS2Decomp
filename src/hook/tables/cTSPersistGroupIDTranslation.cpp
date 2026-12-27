// cTSPersistGroupIDTranslation (src/ts/cTSPersistGroupIDTranslation.h, the game's vtables 0xda7188, 0xda71a4 and
// 0xda71c0). The COM factory is the class's only builder, so every object carries our vtables and the slots are reached
// only through them.
#include "hook/hooks.h"
#include "ts/cTSPersistGroupIDTranslation.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSPersistGroupIDTranslation_Create", 0x1f9920, 32, 0x55d57a56,
     reinterpret_cast<void *>(&cTSPersistGroupIDTranslation::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
