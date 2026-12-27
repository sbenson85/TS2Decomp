#include "hook/hooks.h"
#include "ui/cTSUICollegeMajorInfo.h"

namespace {

using A = cTSUICollegeMajorInfoAdapters;

// cTSUICollegeMajorInfo whole (real class with compiler-emitted vtables). Folded/inherited slots (face +8 slots 5, 6,
// 7, 8, 11) are overridden cleanly on our vtable and never hooked here.
const HookSpec kHooks[] = {
    {"cTSUICollegeMajorInfo_Construct", 0x7221d0, 32, 0xa15173d8, reinterpret_cast<void *>(&A::Construct)},
    {"cTSUICollegeMajorInfo_Destruct", 0x72229a, 32, 0x281fa09d, reinterpret_cast<void *>(&A::Destruct)},
    {"cTSUICollegeMajorInfo_vf3", 0x722331, 31, 0xa7039a6e, reinterpret_cast<void *>(&A::DeletingDestruct)},
    {"cTSUICollegeMajorInfo_QueryInterface", 0x722a3e, 32, 0x9b77d875, reinterpret_cast<void *>(&A::QueryInterface)},
    {"cTSUICollegeMajorInfo_vf8_3", 0x72265b, 32, 0x02b108cf, reinterpret_cast<void *>(&A::LoadFromObject)},
    {"cTSUICollegeMajorInfo_vf8_4", 0x72236f, 32, 0x3538e048, reinterpret_cast<void *>(&A::AddCourse)},
    {"cTSUICollegeMajorInfo_vf8_9", 0x7225d1, 13, 0xadfe7fa8, reinterpret_cast<void *>(&A::GetCourseCount)},
    {"cTSUICollegeMajorInfo_vf8_10", 0x72258c, 32, 0x2b4b8025, reinterpret_cast<void *>(&A::GetCourse)},
    {"cTSUICollegeMajorInfo_vf8_12", 0x7225de, 32, 0x0c824071, reinterpret_cast<void *>(&A::GetSkill)},
};
REGISTER_HOOKS(kHooks);

} // namespace
