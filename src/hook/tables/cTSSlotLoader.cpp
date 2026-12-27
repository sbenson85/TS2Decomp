#include "hook/hooks.h"
#include "ts/cTSSlotLoader.h"

namespace {
const HookSpec kHooks[] = {
    {"cTSSlotLoader_Create", 0x4db2e0, 32, 0xfc466467, reinterpret_cast<void *>(&cTSSlotLoader::Create)},
};
REGISTER_HOOKS(kHooks);
}
