#include "hook/hooks.h"
#include "ui/cGZWinOptGrp.h"

namespace {

bool __fastcall cGZWinOptGrp_SetFlag(cGZWinOptGrp *self, void *, uint32_t mask, bool on)
{
    return self->cGZWinOptGrp::SetFlag(mask, on);
}

const HookSpec kHooks[] = {
    {"cGZWinOptGrp_Create", 0x95b2b2, 32, 0x1b5786de, reinterpret_cast<void *>(&cGZWinOptGrp::Create)},
    // Breaks the mutual-call cycle 0x95be7e -> 0x95c5d7 -> 0x95c4d1 -> 0x95be7e for callers.py trap verification.
    {"cGZWinOptGrp_SetFlag", 0x95c4d1, 32, 0x80b1c8f6, reinterpret_cast<void *>(&cGZWinOptGrp_SetFlag)},
};
REGISTER_HOOKS(kHooks);

} // namespace
