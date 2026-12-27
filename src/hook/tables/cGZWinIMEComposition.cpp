#include "hook/hooks.h"
#include "ui/cGZWinIMEComposition.h"

namespace {

const HookSpec kHooks[] = {
    {"cGZWinIMEComposition_Create", 0x92f691, 25, 0xce809f81, reinterpret_cast<void *>(&cGZWinIMEComposition::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
