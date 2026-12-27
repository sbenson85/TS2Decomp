#include "hook/hooks.h"
#include "ts/CornerObjectWalls.h"
#include "ts/cTSUserToolRoofAngle.h"
#include "ts/cTSUserToolSledgeHammer.h"
#include "ts/cTSUserToolUndoableCurvedPool.h"
#include "ts/cTSUserToolUndoableObjectDesign.h"
#include "ts/cTSUserToolUndoableObjectModelSwap.h"
#include "ts/cTSUserToolUndoablePool.h"
#include "ts/cTSUserToolUndoableRoof.h"
#include "ts/cTSUserToolUndoableRoofAngle.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSUserToolSledgeHammer_Create", 0x6b0a0e, 32, 0x11ca7c08,
     reinterpret_cast<void *>(&cTSUserToolSledgeHammer::Create)},
    {"cTSUserToolRoofAngle_Create", 0x6b53f8, 32, 0xfb74c7f1,
     reinterpret_cast<void *>(&cTSUserToolRoofAngle::Create)},
    {"cTSUserToolUndoableObjectDesign_Create", 0x6b7116, 32, 0x72a5ffcd,
     reinterpret_cast<void *>(&cTSUserToolUndoableObjectDesign::Create)},
    {"cTSUserToolUndoableObjectModelSwap_Create", 0x6bfbd6, 32, 0xd3072fc7,
     reinterpret_cast<void *>(&cTSUserToolUndoableObjectModelSwap::Create)},
    {"cTSUserToolUndoablePool_Create", 0x6bf2d1, 32, 0xd6c2e471,
     reinterpret_cast<void *>(&cTSUserToolUndoablePool::Create)},
    {"cTSUserToolUndoableCurvedPool_Create", 0x6bf63a, 32, 0x5483074c,
     reinterpret_cast<void *>(&cTSUserToolUndoableCurvedPool::Create)},
    {"cTSUserToolUndoableRoof_Create", 0x6be237, 32, 0xf894373e,
     reinterpret_cast<void *>(&cTSUserToolUndoableRoof::Create)},
    // still called by the roof tool, the elevator tool and the object tools
    {"cTSUserToolUndoableRoof_PriceOf", 0x6be303, 32, 0xf7ea9794,
     reinterpret_cast<void *>(&cTSUserToolUndoableRoof::PriceOf)},
    {"cornerwalls_ListWallsOf", 0x6a010d, 32, 0xd7562d28,
     reinterpret_cast<void *>(&cornerwalls::ListWallsOf)},
    {"cornerwalls_HasObjectWithWalls", 0x7ddae0, 32, 0x9c1bcf44,
     reinterpret_cast<void *>(&cornerwalls::HasObjectWithWalls)},
    {"cornerwalls_RemoveBareWall", 0x6bb7ae, 32, 0x94d30fdb,
     reinterpret_cast<void *>(&cornerwalls::Adapters::RemoveBareWall)},
    {"cTSUserToolUndoableObjectModelSwap_GetModel", 0x6bfc18, 32, 0xabe8cd9a,
     reinterpret_cast<void *>(&cTSUserToolUndoableObjectModelSwap::GetModel)},
    {"cTSUserToolUndoableRoofAngle_Create", 0x6c0ce8, 32, 0x1fefcfe8,
     reinterpret_cast<void *>(&cTSUserToolUndoableRoofAngle::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
