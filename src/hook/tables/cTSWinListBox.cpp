#include "hook/hooks.h"
#include "ui/cTSWinListBox.h"

namespace {

// cTSWinListBox is created only by COM factory 0xb689b0 (registered by cTSUICOMDirector). Hooking
// Create ensures every live instance carries our compiler-emitted vtables (0xe88730 / 0xe88830),
// putting the constructor, destructor, all virtual slots, and all internal/row helpers in effect
// through callers (trapped in src/hook/trap_table.cpp).
const HookSpec kHooks[] = {
    {"cTSWinListBox_Create", 0xb689b0, 32, 0x43622385, reinterpret_cast<void *>(&cTSWinListBox::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
