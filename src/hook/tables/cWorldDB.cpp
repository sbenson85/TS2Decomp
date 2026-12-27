#include "hook/hooks.h"
#include "world/cWorldDB.h"

namespace {

using nTSWorld::cWorldDBAdapters;

// The constructor is the class's switch: its only caller is cTSAppFW::AddApplicationServicesHere (ours, which builds ours
// directly), so with it on every database carries our vtables. The slots, the destructor, the deleting destructor and the
// helpers have no entry: only the game's vtables and the replaced members reach their originals, trapped under
// Hooks.cWorldDB_Construct=1 ("in_effect": "callers").
const HookSpec kHooks[] = {
    {"cWorldDB_Construct", 0xd0b6c0, 32, 0xc081883f, reinterpret_cast<void *>(&cWorldDBAdapters::Construct)},
};
REGISTER_HOOKS(kHooks);

} // namespace
