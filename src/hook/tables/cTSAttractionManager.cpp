// cTSAttractionManager (src/ts/cTSAttractionManager.h, the game's vtables 0xdc8848 and 0xdc8878). The COM factory is the
// class's only builder, so every object carries our vtables and the slots are reached only through them.
#include "hook/hooks.h"
#include "ts/cTSAttractionManager.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSAttractionManager_Create", 0x458dc0, 32, 0xfe4f3f37, reinterpret_cast<void *>(&cTSAttractionManager::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
