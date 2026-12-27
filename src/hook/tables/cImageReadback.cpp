#include "hook/hooks.h"
#include "sg/cImageReadback.h"

namespace {

using nTSSG::cImageReadback;

// The constructor and every function reached from outside the class (the animation recorder);
// the rest are reached only from these.
const HookSpec kHooks[] = {
    {"nTSSG_cImageReadback_Construct", 0x401f10, 32, 0xaf4561ab,
     reinterpret_cast<void *>(&nTSSG::cImageReadbackAdapters::Construct)},
    {"nTSSG_cImageReadback_Begin", 0x402360, 32, 0xd20e86d0, MemberAddress(&cImageReadback::Begin)},
    {"nTSSG_cImageReadback_IsMode1", 0x402ca0, 8, 0x74e32d27, MemberAddress(&cImageReadback::IsMode1)},
    {"nTSSG_cImageReadback_ReadFrame", 0x402ce0, 32, 0x9f647640, MemberAddress(&cImageReadback::ReadFrame)},
    {"nTSSG_cImageReadback_ReadYuv", 0x403340, 32, 0xbbd062fa, MemberAddress(&cImageReadback::ReadYuv)},
    {"nTSSG_cImageReadback_ReleaseAll", 0x404080, 32, 0xcfa7b4eb, MemberAddress(&cImageReadback::ReleaseAll)},
    {"nTSSG_cImageReadback_IsReady", 0x404150, 32, 0xd808f20a, MemberAddress(&cImageReadback::IsReady)},
    {"nTSSG_cImageReadback_AddRef", 0x4020e0, 8, 0x16ce2733, MemberAddress(&cImageReadback::AddRef)},
    {"nTSSG_cImageReadback_QueryInterface", 0x402cb0, 28, 0x4f4a9ca4, MemberAddress(&cImageReadback::QueryInterface)},
    {"nTSSG_cImageReadback_Release", 0x403e70, 32, 0xb8f04879, MemberAddress(&cImageReadback::Release)},
};
REGISTER_HOOKS(kHooks);

} // namespace
