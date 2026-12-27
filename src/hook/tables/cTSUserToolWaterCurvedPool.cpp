#include "hook/hooks.h"
#include "ts/cTSUserToolCurvedPool.h"
#include "ts/cTSUserToolUndoableWater.h"
#include "ts/cTSUserToolWater.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSUserToolWater_Create", 0x691286, 32, 0x83d7554c, reinterpret_cast<void *>(&cTSUserToolWater::Create)},
    {"cTSUserToolUndoableWater_Create", 0x6ba822, 32, 0xc9235099, reinterpret_cast<void *>(&cTSUserToolUndoableWater::Create)},
    {"cTSUserToolUndoableWater_ClassId", 0x6ba857, 6, 0xc93dc790, reinterpret_cast<void *>(&cTSUserToolUndoableWater::ClassId)},
    {"cTSUserToolCurvedPool_Create", 0x6a964d, 32, 0x59a183c4, reinterpret_cast<void *>(&cTSUserToolCurvedPool::Create)},
    {"worldcatalog_KindsExcludedAtEnds", 0x7ef3d0, 29, 0xb187402b, reinterpret_cast<void *>(&worldcatalog::KindsExcludedAtEnds)},
    {"worldcatalog_RequiresSupportUnderneath", 0x7ef880, 31, 0xee562bcf, reinterpret_cast<void *>(&worldcatalog::RequiresSupportUnderneath)},
    {"worldcatalog_MayPlaceDiagonally", 0x7ef960, 28, 0x05ba2656, reinterpret_cast<void *>(&worldcatalog::MayPlaceDiagonally)},
    {"worldcatalog_KindsExcludedOnEdge", 0x7ef9f0, 32, 0x6b390064, reinterpret_cast<void *>(&worldcatalog::KindsExcludedOnEdge)},
    {"worldheights_IsSegmentInLotRoadZone", 0x7e1560, 32, 0x006b1229, reinterpret_cast<void *>(&worldheights::IsSegmentInLotRoadZone)},
};
REGISTER_HOOKS(kHooks);

} // namespace
