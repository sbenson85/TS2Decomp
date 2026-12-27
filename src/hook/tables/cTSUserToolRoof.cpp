#include "hook/hooks.h"
#include "ts/cTSUserToolAutoRoof.h"
#include "ts/cTSUserToolRoof.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSUserToolRoof_Create", 0x6a273b, 32, 0xf70f6d2b, reinterpret_cast<void *>(&cTSUserToolRoof::Create)},
    {"cTSUserToolAutoRoof_Create", 0x6ab701, 32, 0xffa2a4a3, reinterpret_cast<void *>(&cTSUserToolAutoRoof::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
