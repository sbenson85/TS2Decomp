#include "hook/hooks.h"
#include "ts/cTSUserToolCamera.h"
#include "ts/cTSUserToolDebug.h"
#include "ts/cTSUserToolFlattenLot.h"
#include "ts/cTSUserToolFloorLevel.h"
#include "ts/cTSUserToolSelectSim.h"
#include "ts/cTSUserToolStairsRailing.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSUserToolCameraHandDrag_Create", 0x683616, 32, 0xb0b21f3d,
     reinterpret_cast<void *>(&cTSUserToolCameraHandDrag::Create)},
    {"cTSUserToolCameraMiddleClick_Create", 0x683657, 32, 0xeb9743c8,
     reinterpret_cast<void *>(&cTSUserToolCameraMiddleClick::Create)},
    {"cTSUserToolCameraRightClick_Create", 0x683689, 32, 0x94b29c5b,
     reinterpret_cast<void *>(&cTSUserToolCameraRightClick::Create)},
    {"cTSUserToolDebug_Create", 0x68465b, 32, 0x5ed3cc4f,
     reinterpret_cast<void *>(&cTSUserToolDebug::Create)},
    {"cTSUserToolSelectSim_Create", 0x68b4f9, 32, 0xbf903eab,
     reinterpret_cast<void *>(&cTSUserToolSelectSim::Create)},
    {"cTSUserToolFloorLevel_Create", 0x68e530, 32, 0xb4d2b1a4,
     reinterpret_cast<void *>(&cTSUserToolFloorLevel::Create)},
    {"cTSUserToolFlattenLot_Create", 0x6abcdf, 32, 0x6faa2323,
     reinterpret_cast<void *>(&cTSUserToolFlattenLot::Create)},
    {"cTSUserToolStairsRailing_Create", 0x6b304f, 32, 0xaabe189e,
     reinterpret_cast<void *>(&cTSUserToolStairsRailing::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
