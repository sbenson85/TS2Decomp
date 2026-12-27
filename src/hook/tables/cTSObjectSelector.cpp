#include "hook/hooks.h"
#include "ts/cTSObjectSelector.h"

// Standalone shape (docs/standalone-shape.md): the game creates every selector through the factory 0x4d9870, so that hook
// gives every selector our vtables; the other slots have no entry ("in_effect": "callers"). Slot 65 keeps an RVA hook (an
// adapter) for its direct callers in the build-mode tools.
namespace {

using A = cTSObjectSelectorAdapters;

const HookSpec kHooks[] = {
    {"cTSObjectSelector_Create", 0x4d9870, 32, 0xf918a527, reinterpret_cast<void *>(&cTSObjectSelector::Create)},
    {"cTSObjectSelector_IsPlacementFlagSet", 0x4d9860, 11, 0x7c648d58, reinterpret_cast<void *>(&A::IsPlacementFlagSet)},
};
REGISTER_HOOKS(kHooks);

} // namespace
