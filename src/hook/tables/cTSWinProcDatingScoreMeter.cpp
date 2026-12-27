#include "hook/hooks.h"
#include "ui/cTSWinProcDatingScoreMeter.h"

#pragma comment(linker, "/include:??0cTSWinProcDatingScoreMeter@@QAE@XZ")

// The meter of a date or an outing: a real class. The slots and helpers folded with other classes' (Show 0x62bb67, Hide
// 0x62b2ea) are its own only in our tables.
namespace {

using Adapters = cTSWinProcDatingScoreMeterAdapters;

const HookSpec kHooks[] = {
    {"cTSWinProcDatingScoreMeter_Constructor", 0x62ad06, 32, 0x25a20f4c,
     const_cast<uint8_t *>(&cTSWinProcDatingScoreMeter_Constructor)},
    {"cTSWinProcDatingScoreMeter_Destructor", 0x62aef8, 32, 0x9bc2f44f,
     const_cast<uint8_t *>(&cTSWinProcDatingScoreMeter_Destructor)},
    {"cTSWinProcDatingScoreMeter_Create", 0x62b2a4, 32, 0xd05eacf4,
     reinterpret_cast<void *>(&cTSWinProcDatingScoreMeter::Create)},
    {"cTSWinProcDatingScoreMeter_QueryInterface", 0x62b3f2, 32, 0xfaf565be,
     reinterpret_cast<void *>(&Adapters::QueryInterface)},
    {"cTSWinProcDatingScoreMeter_DeletingDestructor", 0x62b13e, 32, 0xa1424bf5,
     reinterpret_cast<void *>(&Adapters::DeletingDestructor)},
    {"cTSWinProcDatingScoreMeter_DoWinProcMessage", 0x62b249, 32, 0xa877c967,
     reinterpret_cast<void *>(&Adapters::DoWinProcMessage)},
    {"cTSWinProcDatingScoreMeter_OnGenMessage5", 0x62c6f0, 32, 0x82c1b5ea,
     reinterpret_cast<void *>(&Adapters::OnGenMessage5)},
    {"cTSWinProcDatingScoreMeter_OnGenMessage6", 0x62d028, 32, 0xa7f6e0ad,
     reinterpret_cast<void *>(&Adapters::OnGenMessage6)},
    {"cTSWinProcDatingScoreMeter_OnTick", 0x62d171, 32, 0xf855cec9, reinterpret_cast<void *>(&Adapters::OnTick)},
    {"cTSWinProcDatingScoreMeter_OnButtonClick", 0x62cf52, 32, 0xb5fa2bbe,
     reinterpret_cast<void *>(&Adapters::OnButtonClick)},
    {"cTSWinProcDatingScoreMeter_LoadWindow", 0x62b2fa, 32, 0x1d22bc7e,
     reinterpret_cast<void *>(&Adapters::LoadWindow)},
    {"cTSWinProcDatingScoreMeter_UpdatePosition", 0x62b363, 32, 0x76bc2800,
     reinterpret_cast<void *>(&Adapters::UpdatePosition)},
    {"cTSWinProcDatingScoreMeter_SetAllowed", 0x62b83e, 28, 0x0dcb8709,
     reinterpret_cast<void *>(&Adapters::SetAllowed)},
    {"cTSWinProcDatingScoreMeter_SetShown", 0x62b460, 32, 0x889e89e7, reinterpret_cast<void *>(&Adapters::SetShown)},
    {"cTSWinProcDatingScoreMeter_DoMessage", 0x62b160, 32, 0x476234e9, reinterpret_cast<void *>(&Adapters::DoMessage)},
    {"cTSWinProcDatingScoreMeter_Refresh", 0x62c383, 32, 0xe7d51e5e,
     MemberAddress<&cTSWinProcDatingScoreMeter::Refresh>()},
    {"cTSWinProcDatingScoreMeter_SetPartner", 0x62be46, 32, 0x83c70ad0,
     MemberAddress<&cTSWinProcDatingScoreMeter::SetPartner>()},
    {"cTSWinProcDatingScoreMeter_SetExpanded", 0x62ba0f, 32, 0xd7aead94,
     MemberAddress<&cTSWinProcDatingScoreMeter::SetExpanded>()},
    {"cTSWinProcDatingScoreMeter_UpdateFrames", 0x62bb79, 32, 0x8596b988,
     MemberAddress<&cTSWinProcDatingScoreMeter::UpdateFrames>()},
    {"cTSWinProcDatingScoreMeter_SetScore", 0x62b4af, 32, 0x7e169a0b,
     MemberAddress<&cTSWinProcDatingScoreMeter::SetScore>()},
    {"cTSWinProcDatingScoreMeter_SetTimeLeft", 0x62b7ae, 32, 0x5534cfd6,
     MemberAddress<&cTSWinProcDatingScoreMeter::SetTimeLeft>()},
    {"cTSWinProcDatingScoreMeter_LoadTuning", 0x62b85a, 32, 0xee19553c,
     MemberAddress<&cTSWinProcDatingScoreMeter::LoadTuning>()},
    {"cTSWinProcDatingScoreMeter_Blink", 0x62c309, 32, 0x2c696ed0, MemberAddress<&cTSWinProcDatingScoreMeter::Blink>()},
    {"cTSWinProcDatingScoreMeter_AnimateWants", 0x62c67e, 32, 0xccd2eaf1,
     MemberAddress<&cTSWinProcDatingScoreMeter::AnimateWants>()},
};
REGISTER_HOOKS(kHooks);

} // namespace
