#include "hook/hooks.h"
#include "ui/cGZWinListBox.h"

namespace {

const HookSpec kHooks[] = {
    {"cGZWinListBox_Create", 0x92f7c2, 28, 0xadf7804e, reinterpret_cast<void *>(&cGZWinListBox::Create)},
    {"cGZWinListBox_Construct", 0x953f2f, 32, 0x0850c210, reinterpret_cast<void *>(&cGZWinListBoxAdapters::Construct)},
    {"cGZWinListBox_UpdateLineMetrics", 0x9541e1, 32, 0x8d253b73, reinterpret_cast<void *>(&cGZWinListBoxAdapters::UpdateLineMetrics)},
};
REGISTER_HOOKS(kHooks);

} // namespace
