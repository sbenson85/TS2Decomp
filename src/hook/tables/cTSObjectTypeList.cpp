#include "hook/hooks.h"
#include "ts/cTSObjectTypeList.h"

// Standalone shape (docs/standalone-shape.md): the game makes every list through the factory 0x4cc960, so that hook
// puts our vtables in every one of them; the other bodies have no entry of their own ("in_effect": "callers").
namespace {

const HookSpec kHooks[] = {
    {"cTSObjectTypeList_Create", 0x4cc960, 32, 0x92499d87, reinterpret_cast<void *>(&cTSObjectTypeList::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
