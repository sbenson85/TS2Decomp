#include "hook/hooks.h"
#include "ts/cTSSlotDescriptor.h"

namespace {
using A = cTSSlotDescriptorAdapters;
const HookSpec kHooks[] = {
    {"cTSSlotDescriptor_Create", 0x4db230, 32, 0x9e24264f, reinterpret_cast<void *>(&cTSSlotDescriptor::Create)},
    {"cTSSlotDescriptor_SetUnidentified48", 0x4dc9a0, 14, 0x103794c6, reinterpret_cast<void *>(&A::SetUnidentified48)},
};
REGISTER_HOOKS(kHooks);
}
