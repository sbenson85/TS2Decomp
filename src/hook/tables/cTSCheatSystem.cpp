// cTSCheatSystem (src/ts/cTSCheatSystem.h): its class factory and its constructor. Every live system carries our vtables, so
// its other members' originals are trapped, not hooked (db/status/cTSCheatSystem.jsonl).
#include "hook/hooks.h"
#include "ts/cTSCheatSystem.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSCheatSystem_Create", 0xcbe1c0, 32, 0xb5fff9e8, reinterpret_cast<void *>(&cTSCheatSystem::Create)},
    {"cTSCheatSystem_Construct", 0xcbdfd0, 32, 0xf873edac, const_cast<uint8_t *>(&AN_cTSCheatSystem_Constructor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
