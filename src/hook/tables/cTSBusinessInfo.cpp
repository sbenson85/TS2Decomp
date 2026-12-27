#include "hook/hooks.h"
#include "ts/cTSBusinessInfo.h"

// Standalone shape (docs/standalone-shape.md): every cTSBusinessInfo instance comes from the COM factory 0x47c1f0
// (operator new and constructor inline), so hooking 0x47c1f0 gives all live objects our compiler-emitted vtables.
// All other non-folded methods are reachable only through the original vtables or 0x47c1f0 and are trapped under
// Hooks.cTSBusinessInfo_Create=1 ("in_effect": "callers").
namespace {

const HookSpec kHooks[] = {
    {"cTSBusinessInfo_Create", 0x47c1f0, 32, 0xcfea80a3, reinterpret_cast<void *>(&cTSBusinessInfo::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
