#include "hook/hooks.h"
#include "misc/StartupObjects.h"

namespace {

const HookSpec kHooks[] = {
    {"ZeroedVector20_Construct", 0xc0a664, 21, 0xa572969a, MemberAddress(&startupobj::ZeroedVector20::Construct)},
    {"ZeroedVector20_Evaluate", 0xc0a6a1, 32, 0x3a738e5f, MemberAddress(&startupobj::ZeroedVector20::Evaluate)},
    {"ZeroedVector20_SetPoints", 0xc0a77a, 32, 0x9774b965, MemberAddress(&startupobj::ZeroedVector20::SetPoints)},
    {"ZeroedVector20_ParseFromString", 0xc0a86a, 32, 0x6cb854e9, MemberAddress(&startupobj::ZeroedVector20::ParseFromString)},
    {"FixedPool_Construct", 0x945bd6, 32, 0x4b5a1392, MemberAddress(&startupobj::FixedPool::Construct)},
    {"ListAndLock_Construct", 0x1ce3f3, 32, 0x3f8e031e, MemberAddress(&startupobj::ListAndLock::Construct)},
    {"NamedWordHashSet_Construct", 0x97df6d, 32, 0xc11a300e, MemberAddress(&startupobj::NamedWordHashSet::Construct)},
    {"RecordPoolReset_Construct", 0x26bbb0, 32, 0x3c089c97, MemberAddress(&startupobj::RecordPoolReset::Construct)},
};
REGISTER_HOOKS(kHooks);

} // namespace
