#include "hook/hooks.h"
#include "misc/Quaternion.h"

namespace {

const HookSpec kHooks[] = {
    {"Quaternion_PreMultiplyNormalised", 0x1a7020, 32, 0x09e07db1, MemberAddress(&math::Quaternion::PreMultiplyNormalised)},
    {"math_Quaternion_SetRotationBetween", 0x1a6db0, 32, 0x48c795c4, MemberAddress(&math::Quaternion::SetRotationBetween)},
    {"math_Quaternion_PreMultiplyConjugateNormalised", 0x1a71a0, 32, 0xd5f72f99, MemberAddress(&math::Quaternion::PreMultiplyConjugateNormalised)},
};
REGISTER_HOOKS(kHooks);

} // namespace
