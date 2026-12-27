#include "hook/hooks.h"
#include "ui/cGZWinToolTipMgr.h"

namespace {

const HookSpec kHooks[] = {
    {"cGZWinToolTipMgr_Create", 0x960ce0, 22, 0xf628d1a0,
     reinterpret_cast<void *>(&cGZWinToolTipMgr::Create)},
    {"cGZWinToolTipMgr_Construct", 0x960b98, 32, 0x431263ca,
     reinterpret_cast<void *>(&cGZWinToolTipMgrAdapters::Construct)},
};
REGISTER_HOOKS(kHooks);

} // namespace
