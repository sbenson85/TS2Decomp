#include "hook/hooks.h"
#include "ui/cGZWinMsgBox.h"

namespace {

const HookSpec kHooks[] = {
    {"cGZWinMsgBox_Create", 0x92f7de, 25, 0x26bf06c9, reinterpret_cast<void *>(&cGZWinMsgBox::Create)},
    {"cGZWinMsgBox_Construct", 0x952874, 32, 0x84e73aad, reinterpret_cast<void *>(&cGZWinMsgBoxAdapters::Construct)},
};
REGISTER_HOOKS(kHooks);

} // namespace
