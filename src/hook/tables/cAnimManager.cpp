#include "hook/hooks.h"
#include "sg/cAnimManager.h"

namespace {

// The COM director's factory for class 0x5afeef66: every anim manager is ours from here (its other bodies are reached
// only through the vtables our objects replace; db/status/cAnimManager.jsonl).
const HookSpec kHooks[] = {
    {"nGZSceneDBAnim_cAnimManager_Create", 0xa25970, 32, 0x42acb91d,
     reinterpret_cast<void *>(&nGZSceneDBAnim::cAnimManager::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
