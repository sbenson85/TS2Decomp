#include "hook/hooks.h"
#include "ts/cTSUserToolTerrainPaint.h"
#include "ts/cTSUserToolTerrainSculpt.h"
#include "ts/cTSUserToolUndoableFloorElevation.h"
#include "ts/cTSUserToolUndoableTerrainPaint.h"
#include "ts/cTSUserToolUndoableTerrainSculpt.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSUserToolTerrainSculpt_Create", 0x68f1e1, 32, 0x9868ed37, reinterpret_cast<void *>(&cTSUserToolTerrainSculpt::Create)},
    {"cTSUserToolTerrainPaint_Create", 0x6903b0, 32, 0x56284d57, reinterpret_cast<void *>(&cTSUserToolTerrainPaint::Create)},
    {"cTSUserToolUndoableTerrainSculpt_Create", 0x6b934e, 32, 0x439b6ae5, reinterpret_cast<void *>(&cTSUserToolUndoableTerrainSculpt::Create)},
    {"cTSUserToolUndoableTerrainSculpt_ClassId", 0x6b9383, 6, 0xf39261fb, reinterpret_cast<void *>(&cTSUserToolUndoableTerrainSculpt::ClassId)},
    {"cTSUserToolUndoableTerrainPaint_Create", 0x6b9e09, 32, 0x3079684b, reinterpret_cast<void *>(&cTSUserToolUndoableTerrainPaint::Create)},
    {"cTSUserToolUndoableTerrainPaint_ClassId", 0x6b9e3e, 6, 0xb580b5a4, reinterpret_cast<void *>(&cTSUserToolUndoableTerrainPaint::ClassId)},
    {"cTSUserToolUndoableFloorElevation_Create", 0x6b87d1, 32, 0x182734cb, reinterpret_cast<void *>(&cTSUserToolUndoableFloorElevation::Create)},
    {"cTSUserToolUndoableFloorElevation_ClassId", 0x6b8803, 6, 0x3998bc29, reinterpret_cast<void *>(&cTSUserToolUndoableFloorElevation::ClassId)},
    {"cTSUserToolUndoableFloorElevation_Construct", 0x6b82e6, 32, 0xa3c9320b, reinterpret_cast<void *>(&cTSUserToolUndoableFloorElevationAdapters::Construct)},
    {"cTSUserToolUndoableFloorElevation_Destruct", 0x6b835b, 32, 0xdc52d89c, reinterpret_cast<void *>(&cTSUserToolUndoableFloorElevationAdapters::Destruct)},
    {"cTSUserToolUndoableFloorElevation_DoSelf", 0x6b87c1, 16, 0x68777967, reinterpret_cast<void *>(&cTSUserToolUndoableFloorElevationAdapters::DoSelf)},
    {"cTSUserToolTerrainBrush_Construct", 0x79bc7c, 32, 0x90d542b1, reinterpret_cast<void *>(&cTSUserToolTerrainBrushAdapters::Construct)},
    {"cTSUserToolTerrainBrush_Destruct", 0x79bcb0, 32, 0x9022aa5b, reinterpret_cast<void *>(&cTSUserToolTerrainBrushAdapters::Destruct)},
    {"cTSUserToolTerrainBrush_ApplyAt", 0x79bd09, 32, 0x84219587, MemberAddress(&cTSUserToolTerrainBrush::ApplyAt)},
    {"cTSUserToolTerrainBrush_InitBrush", 0x79c45b, 32, 0xa3895c1d, MemberAddress(&cTSUserToolTerrainBrush::InitBrush)},
    {"cTSUserToolTerrainSculpt_IsInnerCorner", 0x68f3c9, 32, 0x89a33e4e, MemberAddress<&cTSUserToolTerrainSculpt::IsInnerCorner>()},
    {"LoadBrushImage", 0x79c548, 32, 0x48678651, reinterpret_cast<void *>(&LoadBrushImage)},
};
REGISTER_HOOKS(kHooks);

} // namespace
