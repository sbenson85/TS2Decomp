#include "hook/hooks.h"
#include "ts/cTSUserToolGroundCursor.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSUserToolGroundCursor_Construct", 0x79b883, 32, 0xc4db90b1,
     reinterpret_cast<void *>(&cTSUserToolGroundCursorAdapters::Construct)},
    {"cTSUserToolGroundCursor_Destruct", 0x79b8b2, 32, 0x8c117d1b,
     reinterpret_cast<void *>(&cTSUserToolGroundCursorAdapters::Destruct)},
    {"cTSUserToolGroundCursor_Shutdown", 0x79ba72, 32, 0x8de7b96e,
     reinterpret_cast<void *>(&cTSUserToolGroundCursorAdapters::Shutdown)},
    {"cTSUserToolGroundCursor_ReplaceCursorEffect", 0x79ba03, 16, 0x29c8e3a8,
     MemberAddress<&cTSUserToolGroundCursor::ReplaceCursorEffect>()},
    {"cTSUserToolGroundCursor_ShowCursorEffect", 0x79ba55, 29, 0x52d7c573,
     MemberAddress<&cTSUserToolGroundCursor::ShowCursorEffect>()},
    {"cTSUserToolGroundCursor_HideCursorEffect", 0x79b90d, 29, 0x80a71c5c,
     MemberAddress<&cTSUserToolGroundCursor::HideCursorEffect>()},
    {"cTSUserToolGroundCursor_IsCursorEffectHidden", 0x79b92a, 15, 0xbe270d64,
     MemberAddress<&cTSUserToolGroundCursor::IsCursorEffectHidden>()},
    {"cTSUserToolGroundCursor_SetCursorEffectPosition", 0x79b948, 15, 0x74a8477f,
     MemberAddress<&cTSUserToolGroundCursor::SetCursorEffectPosition>()},
    {"cTSUserToolGroundCursor_SetCursorEffectRotation", 0x79b939, 15, 0xfbcad028,
     MemberAddress<&cTSUserToolGroundCursor::SetCursorEffectRotation>()},
    {"cTSUserToolGroundCursor_SetCursorEffectScale", 0x79ba13, 32, 0x34c6ec7e,
     MemberAddress<&cTSUserToolGroundCursor::SetCursorEffectScale>()},
    {"cTSUserToolGroundCursor_PlaceCursorEffect", 0x79b957, 32, 0x94ba79fd,
     MemberAddress<&cTSUserToolGroundCursor::PlaceCursorEffect>()},
};
REGISTER_HOOKS(kHooks);

} // namespace
