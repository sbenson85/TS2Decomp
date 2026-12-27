#include "hook/hooks.h"
#include "ts/cTSUserToolEyedropper.h"
#include "ts/cTSUserToolFloorPattern.h"
#include "ts/cTSUserToolFloorPatternLaying.h"
#include "ts/cTSUserToolWall.h"
#include "ts/cTSUserToolWallFloorIndicators.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSUserToolFloorPattern_Create", 0x684f0a, 32, 0xa9fe65b6,
     reinterpret_cast<void *>(&cTSUserToolFloorPattern::Create)},
    {"cTSUserToolWall_Create", 0x691f0a, 32, 0x527333fb,
     reinterpret_cast<void *>(&cTSUserToolWall::Create)},
    {"cTSUserToolEyedropper_Create", 0x6aebe4, 32, 0xaca7fd40,
     reinterpret_cast<void *>(&cTSUserToolEyedropper::Create)},
    // cTSUserToolSledgeHammer and cTSUserToolRoofAngle derive from the eyedropper and are still the original's.
    {"cTSUserToolEyedropper_Constructor", 0x6ae04a, 32, 0x741592d8,
     reinterpret_cast<void *>(&cTSUserToolEyedropperAdapters::Construct)},
    {"cTSUserToolEyedropper_Destructor", 0x6ae0eb, 32, 0xbe70f27d,
     reinterpret_cast<void *>(&cTSUserToolEyedropperAdapters::Destruct)},
    {"cTSUserToolEyedropper_UnidentifiedSlot11", 0x6af303, 32, 0xfacbf445,
     reinterpret_cast<void *>(&cTSUserToolEyedropperAdapters::UnidentifiedSlot11)},
    {"cTSUserToolEyedropper_OnActivateTool", 0x6ae1d4, 32, 0x4116ab22,
     reinterpret_cast<void *>(&cTSUserToolEyedropperAdapters::OnActivateTool)},
    {"cTSUserToolEyedropper_OnEventDown", 0x6aeec3, 32, 0xb4c69107,
     reinterpret_cast<void *>(&cTSUserToolEyedropperAdapters::OnEventDown)},
    {"cTSUserToolEyedropper_OnEventMove", 0x6af103, 32, 0x57bed786,
     reinterpret_cast<void *>(&cTSUserToolEyedropperAdapters::OnEventMove)},
    {"cTSUserToolEyedropper_OnDeactivateTool", 0x6ae3ed, 32, 0x263d8808,
     reinterpret_cast<void *>(&cTSUserToolEyedropperAdapters::OnDeactivateTool)},
    {"cTSUserToolEyedropper_UpdateTarget", 0x6af32c, 32, 0xc156a88a,
     reinterpret_cast<void *>(&cTSUserToolEyedropperAdapters::UpdateTarget)},
    {"cTSUserToolEyedropper_Unhighlight", 0x6ae1f9, 32, 0xed506174,
     MemberAddress<&cTSUserToolEyedropper::Unhighlight>()},
    {"cTSUserToolEyedropper_FindTarget", 0x6ae55e, 32, 0x3cbc020e,
     MemberAddress<&cTSUserToolEyedropper::FindTarget>()},
    // Of other tools too.
    {"FloorLaying_TryLayFloor", 0x799219, 32, 0x358163c5,
     reinterpret_cast<void *>(&floorlaying::TryLayFloor)},
    {"cTSUserToolUndoableFloorPattern_CountQuarters", 0x6b7c36, 13, 0xc7529233,
     reinterpret_cast<void *>(&floorlaying::Adapters::CountQuarters)},
    {"ToolIndicators_HideCost", 0x78e149, 11, 0xcb57862f,
     reinterpret_cast<void *>(&toolindicators::Adapters::HideCost)},
    {"ToolIndicators_HideDimensions", 0x78e154, 11, 0xb41ee9d9,
     reinterpret_cast<void *>(&toolindicators::Adapters::HideDimensions)},
    {"ToolIndicators_ShowCost", 0x78e7c8, 32, 0x9486e11f,
     reinterpret_cast<void *>(&toolindicators::Adapters::ShowCost)},
    {"ToolIndicators_ShowRectangle", 0x78e7ee, 15, 0x1b5c2b6e,
     reinterpret_cast<void *>(&toolindicators::Adapters::ShowRectangle)},
    {"ToolIndicators_ShowLength", 0x78e7fd, 26, 0x2d87b99c,
     reinterpret_cast<void *>(&toolindicators::Adapters::ShowLength)},
};
REGISTER_HOOKS(kHooks);

} // namespace
