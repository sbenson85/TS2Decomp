#include "hook/hooks.h"
#include "ui/cTSWinProcFamilyDetails.h"

namespace {

using A = cTSWinProcFamilyDetailsAdapters;

// The class whole: constructor, destructor, every slot body of its own and its helpers. Not hooked: the bodies folded with
// other classes' that our tables override, and the STL's vectors.
const HookSpec kHooks[] = {
    {"cTSWinProcFamilyDetails_Constructor", 0x7b2816, 32, 0x460e3d43,
     const_cast<uint8_t *>(&cTSWinProcFamilyDetails_Constructor)},
    {"cTSWinProcFamilyDetails_Destructor", 0x7b29f7, 32, 0x8f3d960e,
     const_cast<uint8_t *>(&cTSWinProcFamilyDetails_Destructor)},
    {"cTSWinProcFamilyDetails_vf5", 0x7b2b89, 31, 0xba92cfa1, reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cTSWinProcFamilyDetails_QueryInterface", 0x7b6e92, 32, 0xae086047, reinterpret_cast<void *>(&A::QueryInterface)},
    {"cTSWinProcFamilyDetails_vf6", 0x7b8621, 32, 0xd6f95cad, reinterpret_cast<void *>(&A::OnGenMessage5)},
    {"cTSWinProcFamilyDetails_vf7", 0x7b8c2c, 32, 0x62e71e30, reinterpret_cast<void *>(&A::OnGenMessage6)},
    {"cTSWinProcFamilyDetails_vf25", 0x7b8bec, 32, 0x274c39ff, reinterpret_cast<void *>(&A::OnButtonClick)},
    {"cTSWinProcFamilyDetails_vf8_3", 0x7b767c, 32, 0x21eea689, reinterpret_cast<void *>(&A::SetFamily)},
    {"cTSWinProcFamilyDetails_ShowSelectedMember", 0x7b6f9a, 32, 0x09104ba1,
     MemberAddress<&cTSWinProcFamilyDetails::ShowSelectedMember>()},
    {"cTSWinProcFamilyDetails_UpdateMemberButtons", 0x7b7446, 32, 0xf3af379e,
     MemberAddress<&cTSWinProcFamilyDetails::UpdateMemberButtons>()},
    {"cTSWinProcFamilyDetails_ShowLevel", 0x7b77da, 32, 0x3859fbc6,
     MemberAddress<&cTSWinProcFamilyDetails::ShowLevel>()},
    {"cTSWinProcFamilyDetails_ShowMembers", 0x7b79b5, 32, 0xabf83904,
     MemberAddress<&cTSWinProcFamilyDetails::ShowMembers>()},
};
REGISTER_HOOKS(kHooks);

} // namespace
