#include "hook/hooks.h"
#include "ts/cTSUserToolUndoableAwning.h"
#include "ts/cTSUserToolUndoableWall.h"
#include "world/WallPlacement.h"
#include "world/WallPlacementGround.h"
#include "world/WallPlacementRules.h"
#include "world/WallPlacementShapes.h"
#include "world/WorldWallEdits.h"

#include <new>

namespace {

// The constructor the game calls out of line.
struct WallConstructorAdapter {
    using Wall = cTSUserToolUndoableWall::Wall;
    static Wall *__fastcall Construct(void *memory, void *, const cTSUserToolUndoableWall::WallSegment *segment,
                                      const uint32_t *wallId, const nTSWorld::WorldName *pattern,
                                      const nTSWorld::WorldName *otherPattern)
    {
        return ::new (memory) Wall(segment, wallId, pattern, otherPattern);
    }
};

const HookSpec kHooks[] = {
    {"cTSUserToolUndoableWall_Wall_ctor", 0x6baf7e, 32, 0x79b0d32b,
     reinterpret_cast<void *>(&WallConstructorAdapter::Construct)},
    {"cTSUserToolUndoableWall_RemoveObjectOnPost", 0x6baffa, 32, 0xf6dc7561,
     MemberAddress<&cTSUserToolUndoableWall::RemoveObjectOnPost>()},
    {"cTSUserToolUndoableWall_RemoveObject", 0x6bb03f, 32, 0xa9be332f,
     MemberAddress<&cTSUserToolUndoableWall::RemoveObject>()},
    {"cTSUserToolUndoableWall_RemoveObjectsOnWall", 0x6bb108, 32, 0x3f7bc286,
     MemberAddress<&cTSUserToolUndoableWall::RemoveObjectsOnWall>()},
    {"cTSUserToolUndoableWall_RecordRemoval", 0x6bb251, 32, 0xe985e791,
     MemberAddress<&cTSUserToolUndoableWall::RecordRemoval>()},
    {"cTSUserToolUndoableWall_PlacePostBetweenWalls", 0x6bb4b4, 32, 0xc8bc06fb,
     MemberAddress<&cTSUserToolUndoableWall::PlacePostBetweenWalls>()},
    {"cTSUserToolUndoableWall_SetPost", 0x6bb519, 32, 0x923bc6c3, MemberAddress<&cTSUserToolUndoableWall::SetPost>()},
    {"cTSUserToolUndoableWall_BuildWall", 0x6bb57b, 32, 0xcdc881c7, MemberAddress<&cTSUserToolUndoableWall::BuildWall>()},
    {"cTSUserToolUndoableWall_RemoveFenceArch", 0x6bb6c7, 32, 0x760a7f69,
     MemberAddress<&cTSUserToolUndoableWall::RemoveFenceArch>()},
    {"cTSUserToolUndoableWall_RemovePost", 0x6bb822, 32, 0xea3298fa, MemberAddress<&cTSUserToolUndoableWall::RemovePost>()},
    {"cTSUserToolUndoableWall_RemoveFence", 0x6bb870, 32, 0xbe7c145a, MemberAddress<&cTSUserToolUndoableWall::RemoveFence>()},
    {"cTSUserToolUndoableWall_RemoveWall", 0x6bb975, 32, 0x56135ccf, MemberAddress<&cTSUserToolUndoableWall::RemoveWall>()},
    {"cTSUserToolUndoableWall_UpdatePost", 0x6bbb09, 32, 0x84ef3cca, MemberAddress<&cTSUserToolUndoableWall::UpdatePost>()},
    {"cTSUserToolUndoableAwning_PriceOf", 0x6bcd29, 32, 0x6959e84b,
     reinterpret_cast<void *>(&cTSUserToolUndoableAwningAdapters::PriceOf)},
    {"cTSUserToolUndoableAwning_ListTiles", 0x6bce20, 32, 0x7a20924f, MemberAddress<&cTSUserToolUndoableAwning::ListTiles>()},
    {"cTSUserToolUndoableAwning_SetAwning", 0x6bcea6, 32, 0x04601b10, MemberAddress<&cTSUserToolUndoableAwning::SetAwning>()},
    {"wallplacement_OutlineOctagon", 0x791255, 32, 0x27f806f9, reinterpret_cast<void *>(&wallplacement::OutlineOctagon)},
    {"wallplacement_MeasureRun", 0x79144e, 32, 0xd5f49b2e, reinterpret_cast<void *>(&wallplacement::MeasureRun)},
    {"wallplacement_RemoveRun", 0x7915ef, 32, 0xfdfc1aeb, reinterpret_cast<void *>(&wallplacement::RemoveRun)},
    {"wallplacement_IsWallSideFree", 0x79195e, 32, 0x48132546, reinterpret_cast<void *>(&wallplacement::IsWallSideFree)},
    {"wallplacement_HasRoomForArchPosts", 0x791b4b, 32, 0xdfb891e3,
     reinterpret_cast<void *>(&wallplacement::HasRoomForArchPosts)},
    {"wallplacement_IsInUse", 0x7923ce, 32, 0x73523108, reinterpret_cast<void *>(&wallplacement::IsInUse)},
    {"wallplacement_PlaceRun", 0x792716, 32, 0xec0f236a, reinterpret_cast<void *>(&wallplacement::PlaceRun)},
    {"wallplacement_IsPostOutdated", 0x792b75, 32, 0x0e68c04b, reinterpret_cast<void *>(&wallplacement::IsPostOutdated)},
    {"wallplacement_LevelCornerForWall", 0x792c7d, 32, 0xd3e34419,
     reinterpret_cast<void *>(&wallplacement::LevelCornerForWall)},
    {"wallplacement_LevelGroundForWall", 0x792d3b, 32, 0x680aa2a6,
     reinterpret_cast<void *>(&wallplacement::LevelGroundForWall)},
    {"wallplacement_RemoveWall", 0x792e98, 32, 0x25997d80, reinterpret_cast<void *>(&wallplacement::RemoveWall)},
    {"wallplacement_LevelDiamond", 0x792f82, 32, 0x6adae9c2, reinterpret_cast<void *>(&wallplacement::LevelDiamond)},
    {"wallplacement_LevelRooms", 0x7930ba, 32, 0x42ed0758, reinterpret_cast<void *>(&wallplacement::LevelRooms)},
    {"wallplacement_LevelRectangle", 0x79338a, 32, 0xf4a16688, reinterpret_cast<void *>(&wallplacement::LevelRectangle)},
    {"wallplacement_PlaceWall", 0x793455, 32, 0x1feb28e4, reinterpret_cast<void *>(&wallplacement::PlaceWall)},
    {"wallplacement_ResetAwningFrom", 0x7934f7, 32, 0xd299878f, reinterpret_cast<void *>(&wallplacement::ResetAwningFrom)},
    {"wallplacement_LevelCorner", 0x7937cb, 32, 0xca1b4fec, reinterpret_cast<void *>(&wallplacement::LevelCorner)},
    {"wallplacement_DoAwningsFit", 0x793881, 32, 0xbae43568, reinterpret_cast<void *>(&wallplacement::DoAwningsFit)},
    {"wallplacement_PlaceWalls", 0x793962, 32, 0xd163cbd6, reinterpret_cast<void *>(&wallplacement::PlaceWalls)},
    {"wallplacement_CanRemoveFenceArch", 0x79425a, 32, 0x06fcf4bd,
     reinterpret_cast<void *>(&wallplacement::CanRemoveFenceArch)},
    {"wallplacement_CanRemoveWall", 0x7942c4, 32, 0x19c77829, reinterpret_cast<void *>(&wallplacement::CanRemoveWall)},
    {"wallplacement_CanPlaceFenceArch", 0x79460d, 32, 0xc767e98b,
     reinterpret_cast<void *>(&wallplacement::CanPlaceFenceArch)},
    {"wallplacement_CanPlaceWall", 0x79479e, 32, 0xc80582e9, reinterpret_cast<void *>(&wallplacement::CanPlaceWall)},
    {"wallplacement_IsOffLotEdge", 0x794c3b, 32, 0xc076e22d, reinterpret_cast<void *>(&wallplacement::IsOffLotEdge)},
    {"wallplacement_RemoveWalls", 0x794d6c, 32, 0x2ea0bb6c, reinterpret_cast<void *>(&wallplacement::RemoveWalls)},
    {"wallplacement_IsDeletableWith", 0x794e95, 32, 0x880ddc49, reinterpret_cast<void *>(&wallplacement::IsDeletableWith)},
    {"wallplacement_OutlineDiamond", 0x79cb7e, 32, 0x530072ae, reinterpret_cast<void *>(&wallplacement::OutlineDiamond)},
    {"wallplacement_OutlineArea", 0x79d003, 32, 0xd29dddbf, reinterpret_cast<void *>(&wallplacement::OutlineArea)},
    {"wallplacement_OutlineRectangle", 0x79d029, 32, 0xd105372a, reinterpret_cast<void *>(&wallplacement::OutlineRectangle)},
    {"wallplacement_WidenDiamond", 0x79e5d9, 32, 0x65d4716e, reinterpret_cast<void *>(&wallplacement::WidenDiamond)},
    {"wallplacement_SnapToDiagonal", 0x79ecef, 32, 0xd049ce9e, reinterpret_cast<void *>(&wallplacement::SnapToDiagonal)},
    {"worldwalls_NeedsPost", 0x7f2410, 32, 0xc1c9d643, reinterpret_cast<void *>(&worldwalls::NeedsPost)},
    {"wallplacement_SuitsGround", 0x79438f, 32, 0xb32a094f, reinterpret_cast<void *>(&wallplacement::SuitsGround)},
    {"wallplacement_FitsSite", 0x79484c, 32, 0xd23bb9ef, reinterpret_cast<void *>(&wallplacement::FitsSite)},
    {"wallplacement_IsClearOfObjects", 0x794cf4, 32, 0x69e2df46, reinterpret_cast<void *>(&wallplacement::IsClearOfObjects)},
    {"wallplacement_IsWallSideClear", 0x7920cf, 32, 0xc2077e52, reinterpret_cast<void *>(&wallplacement::IsWallSideClear)},
    {"wallplacement_ConflictsWithWalls", 0x792539, 32, 0x22fc2c78, reinterpret_cast<void *>(&wallplacement::ConflictsWithWalls)},
    {"wallplacement_CrossesDiagonal", 0x794ecd, 32, 0xf8dbffa5, reinterpret_cast<void *>(&wallplacement::CrossesDiagonal)},
    {"wallplacement_HasKindOnSegment", 0x7926af, 32, 0xcf90ad32, reinterpret_cast<void *>(&wallplacement::HasKindOnSegment)},
    {"wallplacement_HasKindAtVertex", 0x791393, 32, 0x5820a337, reinterpret_cast<void *>(&wallplacement::HasKindAtVertex)},
    {"wallplacement_IsClearOfAwnings", 0x79207a, 32, 0xd8c1d319, reinterpret_cast<void *>(&wallplacement::IsClearOfAwnings)},
    {"wallplacement_CutsThroughObject", 0x791537, 32, 0x6c5b6d43, reinterpret_cast<void *>(&wallplacement::CutsThroughObject)},
    {"wallplacement_FindTileLine", 0x792c22, 32, 0xeffcb327, reinterpret_cast<void *>(&wallplacement::FindTileLine)},
    {"wallplacement_CoversTileLine", 0x791057, 32, 0x238e6528, reinterpret_cast<void *>(&wallplacement::CoversTileLine)},
    {"cTSUserToolUndoableWall_Create", 0x6bb219, 32, 0xec3975a1,
     reinterpret_cast<void *>(&cTSUserToolUndoableWall::Create)},
    {"cTSUserToolUndoableAwning_Create", 0x6bcde8, 32, 0x506fc9c7,
     reinterpret_cast<void *>(&cTSUserToolUndoableAwning::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
