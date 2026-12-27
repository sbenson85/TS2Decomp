#include "hook/hooks.h"
#include "ui/UIWinProcs.h"

namespace {

const HookSpec kHooks[] = {
    {"cGZWinMsgBox_vf252_6", 0x9529e5, 11, 0xf8f5e5eb, MemberAddress(&cGZWinMsgBoxAt252::ForwardToTeardown)},
};
REGISTER_HOOKS(kHooks);

} // namespace
