#include "hook/hooks.h"
#include "sg/cChoreoRequestAnim.h"

namespace {

using nGZSceneDBAnim::cChoreoRequestAnimAdapters;
#define CRA_ADAPTER(name) reinterpret_cast<void *>(&cChoreoRequestAnimAdapters::name)

// cChoreoRequestAnim (lane 261124s). The constructor is the compiler's (named by /alternatename in
// src/sg/cChoreoRequestAnim.cpp); the face bodies run after the image's vtordisp thunks, so each row takes the adapter
// that finds the object from its face. SetUnidentifiedE0, SetPhase and Kind are folded bodies, and the three 4-byte getters are
// too small to hook.
const HookSpec kHooks[] = {
    {"cChoreoRequestAnim_Construct", 0x9d7600, 32, 0x28429458, const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cChoreoRequestAnim_Constructor)},
    {"cChoreoRequestAnim_Create", 0x9d83c0, 32, 0x52e08aaa, reinterpret_cast<void *>(&nGZSceneDBAnim::cChoreoRequestAnim::Create)},
    {"cChoreoRequestAnim_Destruct",0x9d7750, 32, 0x47273b92, CRA_ADAPTER(Destruct)},
    {"cChoreoRequestAnim_DeletingDestructor", 0x9d7810, 32, 0x09332927, CRA_ADAPTER(DeletingDestructor)},
    {"cChoreoRequestAnimUnknown_QueryInterface", 0x9d84f0, 32, 0x277e167e, CRA_ADAPTER(QueryInterface)},
    {"cChoreoRequestAnimFace_Read", 0x9d8450, 32, 0xf2a47363, CRA_ADAPTER(Read)},
    {"cChoreoRequestAnimFace_Write", 0x9d8bf0, 32, 0xc2a8ad31, CRA_ADAPTER(Write)},
    {"cChoreoRequestAnimFace_Update", 0x9d7980, 32, 0x1763a025, CRA_ADAPTER(Update)},
    {"cChoreoRequestAnimFace_EndTickEstimate", 0x9d8290, 32, 0x1e4fb09c, CRA_ADAPTER(EndTickEstimate)},
    {"cChoreoRequestAnimFace_TicksToTime", 0x9d8550, 32, 0x9392c52f, CRA_ADAPTER(TicksToTime)},
    {"cChoreoRequestAnimFace_DurationTicks", 0x9d87d0, 32, 0x891ac8e8, CRA_ADAPTER(DurationTicks)},
    {"cChoreoRequestAnimAnim_AddTarget", 0x9d7840, 32, 0xd781f4b2, CRA_ADAPTER(AddTarget)},
    {"cChoreoRequestAnimAnim_RemoveTarget", 0x9d8b10, 32, 0x71d201dc, CRA_ADAPTER(RemoveTarget)},
    {"cChoreoRequestAnimAnim_SetHoldTime", 0x9d8c40, 10, 0xafe8ca54, CRA_ADAPTER(SetHoldTime)},
    {"cChoreoRequestAnimAnim_Target", 0x9d84d0, 13, 0xc2d0f248, CRA_ADAPTER(Target)},
    {"cChoreoRequestAnimAnim_TargetTransform", 0x9d84b0, 22, 0x412cca63, CRA_ADAPTER(TargetTransform)},
    {"cChoreoRequestAnimAnim_TargetCount", 0x9d84a0, 10, 0xcd937171, CRA_ADAPTER(TargetCount)},
};
REGISTER_HOOKS(kHooks);

} // namespace
