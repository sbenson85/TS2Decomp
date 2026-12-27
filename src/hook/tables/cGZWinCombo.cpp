#include "hook/hooks.h"
#include "ui/cGZWinCombo.h"

namespace {

const HookSpec kHooks[] = {
    {"cGZWinCombo_Create", 0x92f716, 28, 0x336101b6, reinterpret_cast<void *>(&cGZWinCombo::Create)},
    {"cGZWinCombo_Construct", 0x9565cb, 32, 0xdde7406e, reinterpret_cast<void *>(&cGZWinComboAdapters::Construct)},
};
REGISTER_HOOKS(kHooks);

} // namespace
