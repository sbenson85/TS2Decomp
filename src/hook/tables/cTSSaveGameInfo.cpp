#include "hook/hooks.h"
#include "ts/cTSSaveGameInfo.h"

namespace {

// cTSSaveGameInfo (lane DV; Describe 0xcd8140, slot 9: lane DY; standalone shape: lane 261214y).
// Only Create (0xcd7aa0) stays hooked: every slot, constructor, destructor and helper is in effect through our
// compiler-emitted vtable (callers.py --vtable-only).
const HookSpec kHooks[] = {
    {"cTSSaveGameInfo_Create", 0xcd7aa0, 32, 0x693981ca, reinterpret_cast<void *>(&cTSSaveGameInfo::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
