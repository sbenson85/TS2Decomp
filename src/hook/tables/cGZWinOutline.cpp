#include "hook/hooks.h"
#include "ui/cGZWinOutline.h"

namespace {

// cGZWinOutline is created exclusively by the COM class factory 0x92f6d9 (cGZWinCOMDirector).
// Hooking Create ensures no live object carries the original vtables (0xe58760 / 0xe587b0), so
// the constructor, destructor, helpers, and all own virtuals are in effect through Create and
// trapped in src/hook/trap_table.cpp.
const HookSpec kHooks[] = {
    {"cGZWinOutline_Create", 0x92f6d9, 32, 0x34a2cd94, reinterpret_cast<void *>(&cGZWinOutline::Create)},
};

REGISTER_HOOKS(kHooks);

} // namespace
