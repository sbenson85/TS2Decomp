#include "hook/hooks.h"
#include "world/SnapState.h"
#include "world/ObjectPlacement.h"
#include "world/ObjectPlacementChecks.h"
#include "world/ObjectPlacementValidate.h"
#include "world/ObjectPlacementRules.h"

namespace {

using namespace ObjectPlacement;
using A = SnapErrorReportAdapters;
using N = SnapNodeAllocatorAdapters;

const HookSpec kHooks[] = {
    {"SnapErrorReport_Construct", 0x7f02d0, 28, 0x04f62faa, reinterpret_cast<void *>(&A::Construct)},
    {"SnapErrorReport_ConstructCode", 0x7efe60, 30, 0x135e40f3, reinterpret_cast<void *>(&A::ConstructCode)},
    {"SnapErrorReport_ConstructAt", 0x7efe80, 32, 0x5aa887f2, reinterpret_cast<void *>(&A::ConstructAt)},
    {"SnapErrorReport_ConstructOnGround", 0x7eff40, 32, 0xa111d7eb, reinterpret_cast<void *>(&A::ConstructOnGround)},
    {"SnapErrorReport_ConstructOnGroundOfTile", 0x7f0070, 32, 0xd6d31790,
     reinterpret_cast<void *>(&A::ConstructOnGroundOfTile)},
    {"SnapErrorReport_ConstructOnGroundOfQuadrant", 0x7efec0, 32, 0xd6d31790,
     reinterpret_cast<void *>(&A::ConstructOnGroundOfQuadrant)},
    {"SnapErrorReport_ConstructOnGroundAbout", 0x7effb0, 32, 0x24048dc7,
     reinterpret_cast<void *>(&A::ConstructOnGroundAbout)},
    {"SnapErrorReport_ConstructOnGroundOfBox", 0x7f0170, 32, 0xd6d31790,
     reinterpret_cast<void *>(&A::ConstructOnGroundOfBox)},
    {"SnapErrorReport_ConstructAbout", 0x7f0220, 32, 0xa111d7eb, reinterpret_cast<void *>(&A::ConstructAbout)},
    {"SnapErrorReport_Assign", 0x7f05a0, 32, 0xcc767ec2, MemberAddress(&SnapErrorReport::operator=)},
    {"SnapErrorReport_EffectiveCode", 0x7f0c70, 32, 0xbcc89570, reinterpret_cast<void *>(&EffectiveCode)},
    {"PositionLess_Compare", 0x78e05a, 32, 0x4d46b7ba, MemberAddress(&PositionLess::operator())},
    {"ReportLess_Compare", 0x7f0660, 32, 0x47cf40d9, MemberAddress(&ReportLess::operator())},
    {"CodeGreater_Compare", 0x7f0600, 32, 0xddc9a3ff, MemberAddress(&CodeGreater::operator())},
    {"SnapState_Add", 0x7f0720, 32, 0x1816a92f, MemberAddress(&SnapState::Add)},
    {"SnapState_Reset", 0x7f0ad0, 32, 0x48f34d8d, MemberAddress(&SnapState::Reset)},
    {"SnapState_FindPosition", 0x7f0b60, 32, 0x9e392817, MemberAddress(&SnapState::FindPosition)},
    {"AllocateNodes28", 0x2e5870, 32, 0x5c93ffe2, reinterpret_cast<void *>(&N::Allocate28)},
    {"AllocateNodes2C", 0x7f0da0, 32, 0x5c93ffe2, reinterpret_cast<void *>(&N::Allocate2C)},
    {"AllocateNodes34", 0x7f0d00, 32, 0x5c93ffe2, reinterpret_cast<void *>(&N::Allocate34)},
    {"ObjectPlacement_IsHalfTileFromEdge", 0x7e2b00, 32, 0x89a3c178, reinterpret_cast<void *>(&IsHalfTileFromEdge)},
    {"ObjectPlacement_ReportWallHungObject", 0x7e5ce0, 32, 0x79236433, reinterpret_cast<void *>(&ReportWallHungObject)},
    {"ObjectPlacement_ObjectClearOfRoofs", 0x7e69e0, 32, 0xfec982ef, reinterpret_cast<void *>(&ObjectClearOfRoofs)},
    {"ObjectPlacement_FootprintCrossesWall", 0x7e6fa0, 32, 0xbbde5ba2, reinterpret_cast<void *>(&FootprintCrossesWall)},
    {"ObjectPlacement_FootprintTouchesWallVertex", 0x7e6ba0, 32, 0x45a7c868,
     reinterpret_cast<void *>(&FootprintTouchesWallVertex)},
    {"ObjectPlacement_PartOffsetFromLead", 0x7e72b0, 32, 0x14f5798f, reinterpret_cast<void *>(&PartOffsetFromLead)},
    {"ObjectPlacement_ValidateWallMounts", 0x7ee7a0, 32, 0xac306382, reinterpret_cast<void *>(&ValidateWallMounts)},
    {"ObjectPlacement_ValidateWalls", 0x7eeb20, 32, 0x55e4de7a, reinterpret_cast<void *>(&ValidateWalls)},
    {"ObjectPlacement_IsCeilingAboveWallHeight", 0x7de550, 32, 0x6e11476e,
     reinterpret_cast<void *>(&IsCeilingAboveWallHeight)},
    {"ObjectPlacement_IsWholeTileCeilingTooLow", 0x7de8c0, 32, 0x29ecfa1d,
     reinterpret_cast<void *>(&IsWholeTileCeilingTooLow)},
    {"ObjectPlacement_IsWholeTileDeckFoundation", 0x7e0400, 32, 0xaee53893,
     reinterpret_cast<void *>(&IsWholeTileDeckFoundation)},
    {"ObjectPlacement_IsBesideRaisedTile", 0x7e11c0, 32, 0xab09e4d5, reinterpret_cast<void *>(&IsBesideRaisedTile)},
    {"ObjectPlacement_AllCornersAboveGround", 0x7e1330, 32, 0xbed8775e,
     reinterpret_cast<void *>(&AllCornersAboveGround)},
    {"ObjectPlacement_IsDeckFoundationInsideCurvedPool", 0x7e1da0, 32, 0x44ed6666,
     reinterpret_cast<void *>(&IsDeckFoundationInsideCurvedPool)},
    {"ObjectPlacement_IsCeilingTooHighAt", 0x7e8ef0, 32, 0x64c1d1af, reinterpret_cast<void *>(&IsCeilingTooHighAt)},
    {"ObjectPlacement_IsCeilingTooLowAt", 0x7e8f50, 32, 0x2a31ad5e, reinterpret_cast<void *>(&IsCeilingTooLowAt)},
    {"ObjectPlacement_FootprintTouchesAwning", 0x7e9050, 32, 0x51eb8786,
     reinterpret_cast<void *>(&FootprintTouchesAwning)},
    {"ObjectPlacement_IsPlacementType76", 0x67c160, 26, 0xd010acc2, reinterpret_cast<void *>(&ObjectTraits::IsPlacementType76)},
    {"ObjectPlacement_IsKind9DefinitionType93", 0x7e7180, 32, 0xa1316953,
     reinterpret_cast<void *>(&ObjectTraits::IsKind9DefinitionType93)},
    {"ObjectPlacement_ObjectConflictCode", 0x7eb8a0, 32, 0xdceaa738, reinterpret_cast<void *>(&ObjectConflictCode)},
    {"ObjectPlacement_CollectTileEdgeSegments", 0x7e5e20, 32, 0xadd5d844, reinterpret_cast<void *>(&CollectTileEdgeSegments)},
    {"ObjectPlacement_FootprintsOverlapWithin", 0x7e6630, 32, 0x27470db8, reinterpret_cast<void *>(&FootprintsOverlapWithin)},
    {"ObjectPlacement_FootprintTouchesCircle", 0x7e5fd0, 32, 0xaab62ec5, reinterpret_cast<void *>(&FootprintTouchesCircle)},
    {"ObjectPlacement_ReportSharedSegmentEnds", 0x7e73f0, 32, 0xb413a4cd, reinterpret_cast<void *>(&ReportSharedSegmentEnds)},
    {"ObjectPlacement_ValidateGroundAndSite", 0x7ebff0, 32, 0xa8917651, reinterpret_cast<void *>(&ValidateGroundAndSite)},
    {"ObjectPlacement_CollectFootprintRects", 0x7e95b0, 32, 0x57e27a88, reinterpret_cast<void *>(&CollectFootprintRects)},
    {"ObjectPlacement_FootprintsOverlap", 0x7e78a0, 32, 0xa55cd6ec, reinterpret_cast<void *>(&FootprintsOverlap)},
    {"ObjectPlacement_ValidateAgainstNeighbour", 0x7eced0, 32, 0xec3100b4, reinterpret_cast<void *>(&ValidateAgainstNeighbour)},
    {"ObjectPlacement_ValidateNeighbours", 0x7edf60, 32, 0x8c26cf55, reinterpret_cast<void *>(&ValidateNeighbours)},
    {"ObjectPlacement_ValidateSteps", 0x7ebde0, 32, 0x2a44b393, reinterpret_cast<void *>(&ValidateSteps)},
    {"ObjectPlacement_ValidateSingle", 0x7e8d10, 32, 0x7c568292, reinterpret_cast<void *>(&ValidateSingle)},
    {"ObjectPlacement_ValidateMultiTile", 0x7e84b0, 32, 0xfc5d2ece, reinterpret_cast<void *>(&ValidateMultiTile)},
    {"ObjectPlacement_PositionBlocked", 0x7e7e00, 32, 0xc60cb806, reinterpret_cast<void *>(&PositionBlocked)},
    {"ObjectPlacement_PointOnByteTile", 0x7e71c0, 32, 0x5d02fa35, reinterpret_cast<void *>(&PointOnByteTile)},
    {"ObjectPlacement_ObjectOnByteTile", 0x7e9af0, 32, 0x09acc381, reinterpret_cast<void *>(&ObjectOnByteTile)},
    {"SnapState_Construct", 0x7f02f0, 32, 0x0fd0a2c1, reinterpret_cast<void *>(&SnapStateAdapters::Construct)},
    {"SnapState_Destruct", 0x7f04e0, 32, 0xd4e7e677, reinterpret_cast<void *>(&SnapStateAdapters::Destruct)},
    {"ObjectPlacement_ValidateInPlace", 0x7e87a0, 32, 0x9572d8d4, reinterpret_cast<void *>(&ValidateInPlace)},
    {"ObjectPlacement_ValidatePartInPlace", 0x7e88a0, 32, 0xb32c66fe, reinterpret_cast<void *>(&ValidatePartInPlace)},
};
REGISTER_HOOKS(kHooks);

} // namespace
