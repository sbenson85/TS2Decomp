#include "hook/hooks.h"
#include "ts/UserTools.h"
#include "ts/cTSUserToolPlaceLotBase.h"

namespace {

// Hook adapters for cTSUserToolPlaceLotHelpers (kept here so src/ts/UserToolsPlaceLotHelpers.cpp has 0 freefn findings).
struct PlaceLotHelperAdapters {
    static bool __fastcall RectContainsPointInclusive(const cGZRect *self, void *, int32_t x, int32_t y)
    {
        return cTSUserToolPlaceLotHelpers::RectContainsPointInclusive(self, x, y);
    }
    static bool __fastcall RectsOverlapStrict(const cGZRect *self, void *, const cGZRect *other)
    {
        return cTSUserToolPlaceLotHelpers::RectsOverlapStrict(self, other);
    }
    static void __fastcall UpdatePreviewScene(cTSUserToolPlaceLotBase *self, void *, const cGZRect *rect, bool valid,
                                              const bool *edgeFlags, bool drawEdges, uint32_t orientation)
    {
        cTSUserToolPlaceLotHelpers::UpdatePreviewScene(self, rect, valid, edgeFlags, drawEdges, orientation);
    }
    static bool __fastcall CheckRoadEdges(cTSUserToolPlaceLotBase *self, void *, const std::vector<uint8_t> *edgeFlags)
    {
        return cTSUserToolPlaceLotHelpers::CheckRoadEdges(self, edgeFlags);
    }
    static bool __fastcall HasBlockingOccupant(cTSUserToolPlaceLotBase *self, void *, const int32_t *rect)
    {
        return cTSUserToolPlaceLotHelpers::HasBlockingOccupant(self, rect);
    }
    static void __fastcall CreatePreviewArrow(cTSUserToolPlaceLotBase *self, void *)
    {
        cTSUserToolPlaceLotHelpers::CreatePreviewArrow(self);
    }
    static float __fastcall GetEdgeHeight(const cTSUserToolPlaceLotBase *self, void *, int32_t edge)
    {
        return cTSUserToolPlaceLotHelpers::GetEdgeHeight(self, edge);
    }
    static bool __fastcall HasLotOverlap(cTSUserToolPlaceLotBase *self, void *, const int32_t *rect,
                                         const cITSLotInfo *ignoreLot)
    {
        return cTSUserToolPlaceLotHelpers::HasLotOverlap(self, rect, ignoreLot);
    }
    static bool __fastcall IsSlopeTooSteep(cTSUserToolPlaceLotBase *self, void *, const int32_t *rect)
    {
        return cTSUserToolPlaceLotHelpers::IsSlopeTooSteep(self, rect);
    }
    static bool __fastcall CheckWaterEdge(cTSUserToolPlaceLotBase *self, void *, const int32_t *rect,
                                          cITSBaseLotInfo *baseLotInfo)
    {
        return cTSUserToolPlaceLotHelpers::CheckWaterEdge(self, rect, baseLotInfo);
    }
    static bool __fastcall CanPlaceLot(cTSUserToolPlaceLotBase *self, void *, const int32_t *rect,
                                       cITSLotInfo *existingLot, bool allowWater)
    {
        return cTSUserToolPlaceLotHelpers::CanPlaceLot(self, rect, existingLot, allowWater);
    }
    static void __fastcall FlattenBeachEdge(cTSUserToolPlaceLotBase *self, void *, const int32_t *rect, int32_t edge)
    {
        cTSUserToolPlaceLotHelpers::FlattenBeachEdge(self, rect, edge);
    }
    static void __fastcall UpdatePreviewArrow(cTSUserToolPlaceLotBase *self, void *, const int32_t *rect,
                                              int32_t orientation)
    {
        cTSUserToolPlaceLotHelpers::UpdatePreviewArrow(self, rect, orientation);
    }
    static void __fastcall RemoveRemovableOccupants(cTSUserToolPlaceLotBase *self, void *, const int32_t *rect)
    {
        cTSUserToolPlaceLotHelpers::RemoveRemovableOccupants(self, rect);
    }
    static void __fastcall CancelTool(cTSUserToolPlaceLotBase *self, void *)
    {
        cTSUserToolPlaceLotHelpers::CancelTool(self);
    }
    static void __fastcall UpdateLotTerrainType(cTSUserToolPlaceLotBase *self, void *, cITSLotInfo *lot)
    {
        cTSUserToolPlaceLotHelpers::UpdateLotTerrainType(self, lot);
    }
    static void __fastcall SetRotationCursor(cTSUserToolPlaceLotBase *self, void *, uint32_t orientation)
    {
        cTSUserToolPlaceLotHelpers::SetRotationCursor(self, orientation);
    }
    static void __fastcall ApplyPendingVertexHeights(cTSUserToolPlaceLotBase *self, void *,
                                                     const PlaceLotPendingHeightMap *map)
    {
        cTSUserToolPlaceLotHelpers::ApplyPendingVertexHeights(self, map);
    }
    static void __fastcall SnapRoadsInRect(cTSUserToolPlaceLotBase *self, void *, const int32_t *rect)
    {
        cTSUserToolPlaceLotHelpers::SnapRoadsInRect(self, rect);
    }
    static bool __fastcall CheckAndApplyLotHeights(cTSUserToolPlaceLotBase *self, void *, int32_t lotId,
                                                   cITSBaseLotInfo *lotInfo, int32_t originX, int32_t originY,
                                                   int32_t rotation, bool dryRun)
    {
        return cTSUserToolPlaceLotHelpers::CheckAndApplyLotHeights(self, lotId, lotInfo, originX, originY, rotation,
                                                                   dryRun);
    }
    static void __fastcall AlignSurroundingEdgeOccupants(cTSUserToolPlaceLotBase *self, void *, const int32_t *rect,
                                                         int32_t skipEdge, float targetHeight)
    {
        self->cTSUserToolPlaceLotBase::AlignSurroundingEdgeOccupants(rect, skipEdge, targetHeight);
    }
    static void __fastcall SnapTerrainRectHeights(cTSUserToolPlaceLotBase *self, void *, const int32_t *rect)
    {
        self->cTSUserToolPlaceLotBase::SnapTerrainRectHeights(rect);
    }
};

const HookSpec kHooks[] = {
    // cTSUserToolBase (0xdfde3c, 0x1c bytes)
    {"cTSUserToolBase_ctor", 0x78d57f, 32, 0xdafcfb05,
     reinterpret_cast<void *>(&cTSUserToolBaseAdapters::Construct)},
    {"cTSUserToolBase_dtor", 0x78d5a3, 32, 0xdb15ef49,
     reinterpret_cast<void *>(&cTSUserToolBaseAdapters::Destruct)},
    {"cTSUserToolBase_QueryInterface", 0x78d8be, 32, 0x86af1f8c,
     reinterpret_cast<void *>(&cTSUserToolBaseAdapters::QueryInterface)},
    {"cTSUserToolBase_AddRef", 0x78d60a, 23, 0xd3d21583,
     reinterpret_cast<void *>(&cTSUserToolBaseAdapters::AddRef)},
    {"cTSUserToolBase_Release", 0x78d8e9, 32, 0xe41e34d2,
     reinterpret_cast<void *>(&cTSUserToolBaseAdapters::Release)},
    {"cTSUserToolBase_vf7", 0x78d5f3, 23, 0x1c94fe79,
     reinterpret_cast<void *>(&cTSUserToolBaseAdapters::SetActive)},
    {"cTSUserToolBase_vf8", 0x78d769, 32, 0x685ab111,
     reinterpret_cast<void *>(&cTSUserToolBaseAdapters::OnMouseEvent)},
    {"cTSUserToolBase_vf9", 0x78d755, 20, 0xc216cd16,
     reinterpret_cast<void *>(&cTSUserToolBaseAdapters::OnKeyEvent)},
    {"cTSUserToolBase_vf16", 0x78d5d4, 31, 0x1486a1fb,
     reinterpret_cast<void *>(&cTSUserToolBaseAdapters::DeletingDestructor)},
    {"cTSUserToolBase_vf19", 0x78d9cb, 32, 0xe96ad601,
     reinterpret_cast<void *>(&cTSUserToolBaseAdapters::ShowTooltipAt)},
    {"cTSUserToolBase_vf20", 0x78dac5, 32, 0x06b21b4f,
     reinterpret_cast<void *>(&cTSUserToolBaseAdapters::ShowTooltipAtLastMouse)},
    {"cTSUserToolBase_vf21", 0x78da03, 32, 0xc332de6c,
     reinterpret_cast<void *>(&cTSUserToolBaseAdapters::ShowTooltipAtCenter)},
    {"cTSUserToolBase_vf22", 0x78d745, 16, 0xe7b7ac1d,
     reinterpret_cast<void *>(&cTSUserToolBaseAdapters::RemoveAllTooltips)},
    {"cTSUserToolBase_vf23", 0x78d916, 15, 0xc8a25bd4,
     reinterpret_cast<void *>(&cTSUserToolBaseAdapters::SetCursor)},
    {"cTSUserToolBase_vf24", 0x78d854, 32, 0x3c209de0,
     reinterpret_cast<void *>(&cTSUserToolBaseAdapters::SpawnOneShotEffect)},
    {"cTSUserToolBase_vf25", 0x78d65e, 32, 0xfa444b43,
     reinterpret_cast<void *>(&cTSUserToolBaseAdapters::CreateAndStartEffect)},
    {"cTSUserToolBase_vf26", 0x78d80e, 32, 0xd7a5b1ff,
     reinterpret_cast<void *>(&cTSUserToolBaseAdapters::SetEffectPosition)},
    {"cTSUserToolBase_vf27", 0x78d7b8, 32, 0xc5dd54e5,
     reinterpret_cast<void *>(&cTSUserToolBaseAdapters::SetEffectRotation)},
    {"cTSUserToolBase_vf28", 0x78d925, 32, 0x4b6c60fa,
     reinterpret_cast<void *>(&cTSUserToolBaseAdapters::ReplaceEffect)},
    {"cTSUserToolBase_vf29", 0x78d789, 22, 0xf2901e85,
     reinterpret_cast<void *>(&cTSUserToolBaseAdapters::PickObject)},
    {"cTSUserToolBase_vf30", 0x78d64d, 17, 0x76ec1884,
     reinterpret_cast<void *>(&cTSUserToolBaseAdapters::PickPoint)},
    {"cTSUserToolBase_vf31", 0x78d6c3, 32, 0xedcc7fe5,
     reinterpret_cast<void *>(&cTSUserToolBaseAdapters::PickFloorOrTerrain)},
    {"cTSUserToolBase_vf32", 0x78d6f0, 32, 0x9b990390,
     reinterpret_cast<void *>(&cTSUserToolBaseAdapters::PickFloorAtLevel)},
    {"cTSUserToolBase_vf33", 0x78d621, 32, 0xfb8c5c70,
     reinterpret_cast<void *>(&cTSUserToolBaseAdapters::PickCeiling)},
    {"cTSUserToolBase_vf34", 0x78db93, 32, 0x895c418c,
     reinterpret_cast<void *>(&cTSUserToolBaseAdapters::PickWall)},
    {"cTSUserToolBase_vf35", 0x78d71d, 32, 0x87a7392e,
     reinterpret_cast<void *>(&cTSUserToolBaseAdapters::PickSurfaceOrWall)},
    {"cTSUserToolBase_vf36", 0x78d6b2, 17, 0x02f8da64,
     reinterpret_cast<void *>(&cTSUserToolBaseAdapters::PickFloorOrCeiling)},
    {"cTSUserToolBase_vf37", 0x78d79f, 25, 0xec1fb966,
     reinterpret_cast<void *>(&cTSUserToolBaseAdapters::PickElement)},
    {"cTSUserToolBase_CaptureMouse", 0x78db29, 32, 0x2e08341a, MemberAddress(&cTSUserToolBase::CaptureMouse)},
    {"cTSUserToolBase_ReleaseMouse", 0x78db5c, 32, 0xc8c6ee55, MemberAddress(&cTSUserToolBase::ReleaseMouse)},

    // cTSUserToolOneButton (0xdfdeec, 0x30 bytes)
    {"cTSUserToolOneButton_ctor", 0x78dbbc, 32, 0x2d231f0b,
     reinterpret_cast<void *>(&cTSUserToolOneButtonAdapters::Construct)},
    {"cTSUserToolOneButton_dtor", 0x78dc0d, 26, 0xbd7a2140,
     reinterpret_cast<void *>(&cTSUserToolOneButtonAdapters::Destruct)},
    {"cTSUserToolOneButton_vf7", 0x78dc46, 28, 0x862ff6c3,
     reinterpret_cast<void *>(&cTSUserToolOneButtonAdapters::SetActive)},
    {"cTSUserToolOneButton_vf8", 0x78dc91, 32, 0x4e1444dd,
     reinterpret_cast<void *>(&cTSUserToolOneButtonAdapters::OnMouseEvent)},
    {"cTSUserToolOneButton_vf9", 0x78dc62, 32, 0xa2bbb3c9,
     reinterpret_cast<void *>(&cTSUserToolOneButtonAdapters::OnKeyEvent)},
    {"cTSUserToolOneButton_vf16", 0x78dc27, 31, 0xd05f00cc,
     reinterpret_cast<void *>(&cTSUserToolOneButtonAdapters::DeletingDestructor)},
    {"cTSUserToolOneButton_vf40", 0x78ddc9, 25, 0x78822b93,
     reinterpret_cast<void *>(&cTSUserToolOneButtonAdapters::BlockEvent)},
    {"cTSUserToolOneButton_vf41", 0x78ddbf, 10, 0x93739bea,
     reinterpret_cast<void *>(&cTSUserToolOneButtonAdapters::SetHandleEvent10)},

    // cTSUserToolBuyBuild (0xdfdffc, 0x50 bytes)
    {"cTSUserToolBuyBuild_ctor", 0x78dfab, 32, 0x4336bc36,
     reinterpret_cast<void *>(&cTSUserToolBuyBuildAdapters::Construct)},
    {"cTSUserToolBuyBuild_dtor", 0x78dff9, 32, 0x6f00f649,
     reinterpret_cast<void *>(&cTSUserToolBuyBuildAdapters::Destruct)},
    {"cTSUserToolBuyBuild_vf4", 0x78e15f, 32, 0x84fcda98,
     reinterpret_cast<void *>(&cTSUserToolBuyBuildAdapters::Init)},
    {"cTSUserToolBuyBuild_vf10", 0x78e56c, 32, 0xa93ecbd3,
     reinterpret_cast<void *>(&cTSUserToolBuyBuildAdapters::UnidentifiedSlot10)},
    {"cTSUserToolBuyBuild_vf16", 0x78e102, 31, 0x254d95c7,
     reinterpret_cast<void *>(&cTSUserToolBuyBuildAdapters::DeletingDestructor)},
    {"cTSUserToolBuyBuild_vf44", 0x78e747, 7, 0x9de19e64,
     reinterpret_cast<void *>(&cTSUserToolBuyBuildAdapters::OnEventUp)},
    {"cTSUserToolBuyBuild_vf52", 0x78e67b, 26, 0x1ee28720,
     reinterpret_cast<void *>(&cTSUserToolBuyBuildAdapters::PickObjectNear)},
    {"cTSUserToolBuyBuild_vf53", 0x78e9e6, 32, 0xa02826a6,
     reinterpret_cast<void *>(&cTSUserToolBuyBuildAdapters::PushUndoable)},
    {"cTSUserToolBuyBuild_vf54", 0x78e766, 32, 0x611adea0,
     reinterpret_cast<void *>(&cTSUserToolBuyBuildAdapters::ShowErrorTooltip)},

    // cTSUserToolGroundBased (0xdfe0ec, 0x64 bytes)
    {"cTSUserToolGroundBased_ctor", 0x78eabd, 11, 0xa3733f21,
     reinterpret_cast<void *>(&cTSUserToolGroundBasedAdapters::Construct)},
    {"cTSUserToolGroundBased_dtor", 0x78eb0e, 15, 0x547a0ec1,
     reinterpret_cast<void *>(&cTSUserToolGroundBasedAdapters::Destruct)},
    {"cTSUserToolGroundBased_vf16", 0x78eb1d, 31, 0xb65f5fe5,
     reinterpret_cast<void *>(&cTSUserToolGroundBasedAdapters::DeletingDestructor)},
    {"cTSUserToolGroundBased_vf38", 0x78eb3c, 15, 0x048c4a6b,
     reinterpret_cast<void *>(&cTSUserToolGroundBasedAdapters::OnActivateTool)},
    {"cTSUserToolGroundBased_vf42", 0x78eb62, 32, 0xcb2b61d6,
     reinterpret_cast<void *>(&cTSUserToolGroundBasedAdapters::OnButtonEvent)},
    {"cTSUserToolGroundBased_vf43", 0x78ec25, 32, 0xb96da7ea,
     reinterpret_cast<void *>(&cTSUserToolGroundBasedAdapters::OnEventDown)},
    {"cTSUserToolGroundBased_vf44", 0x78ec49, 32, 0x7f94673d,
     reinterpret_cast<void *>(&cTSUserToolGroundBasedAdapters::OnEventUp)},
    {"cTSUserToolGroundBased_vf45", 0x78ec75, 32, 0xce736297,
     reinterpret_cast<void *>(&cTSUserToolGroundBasedAdapters::OnEventMove)},
    {"cTSUserToolGroundBased_vf48", 0x78ec6d, 8, 0xdf816fac,
     reinterpret_cast<void *>(&cTSUserToolGroundBasedAdapters::OnEventCancel)},
    {"cTSUserToolGroundBased_vf49", 0x78eb4b, 23, 0x988fcc31,
     reinterpret_cast<void *>(&cTSUserToolGroundBasedAdapters::OnDeactivateTool)},
    {"cTSUserToolGroundBased_vf59", 0x67d331, 5, 0xf41559c5,
     reinterpret_cast<void *>(&cTSUserToolGroundBasedAdapters::UnidentifiedSlot59)},
    {"cTSUserToolGroundBased_vf60", 0x67d336, 5, 0xed0e6884,
     reinterpret_cast<void *>(&cTSUserToolGroundBasedAdapters::UnidentifiedSlot60)},
    {"cTSUserToolGroundBased_vf61", 0x67ebca, 21, 0x4e951820,
     reinterpret_cast<void *>(&cTSUserToolGroundBasedAdapters::SetCursorPos)},
    {"cTSUserToolGroundBased_vf62", 0x78eca1, 10, 0xfa0d1b0a,
     reinterpret_cast<void *>(&cTSUserToolGroundBasedAdapters::SetLockFloorLevel)},

    // cTSUserToolPlaceLotHelpers (src/ts/UserToolsPlaceLotHelpers.cpp)
    {"cTSUserToolPlaceLotHelpers_RectContainsPointInclusive", 0x5c8b6d, 32, 0x42122040,
     reinterpret_cast<void *>(&PlaceLotHelperAdapters::RectContainsPointInclusive)},
    {"cTSUserToolPlaceLotHelpers_RectsOverlapStrict", 0x5cff35, 32, 0x53723eae,
     reinterpret_cast<void *>(&PlaceLotHelperAdapters::RectsOverlapStrict)},
    {"cTSUserToolPlaceLotHelpers_UpdatePreviewScene", 0x7aa2ef, 32, 0xabeafa50,
     reinterpret_cast<void *>(&PlaceLotHelperAdapters::UpdatePreviewScene)},
    {"cTSUserToolPlaceLotHelpers_CheckRoadEdges", 0x7aa64e, 32, 0x5efe29a2,
     reinterpret_cast<void *>(&PlaceLotHelperAdapters::CheckRoadEdges)},
    {"cTSUserToolPlaceLotHelpers_HasBlockingOccupant", 0x7aa755, 32, 0x063641b4,
     reinterpret_cast<void *>(&PlaceLotHelperAdapters::HasBlockingOccupant)},
    {"cTSUserToolPlaceLotHelpers_ComputeDragOrientation", 0x7aa86d, 32, 0x8f75521f,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotHelpers::ComputeDragOrientation)},
    {"cTSUserToolPlaceLotHelpers_CreatePreviewArrow", 0x7aa961, 32, 0x7050dffe,
     reinterpret_cast<void *>(&PlaceLotHelperAdapters::CreatePreviewArrow)},
    {"cTSUserToolPlaceLotHelpers_RecordPendingVertexHeight", 0x7aaebc, 32, 0xc34782c9,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotHelpers::RecordPendingVertexHeight)},
    {"cTSUserToolPlaceLotHelpers_GetEdgeHeight", 0x7ab40c, 28, 0xea52062a,
     reinterpret_cast<void *>(&PlaceLotHelperAdapters::GetEdgeHeight)},
    {"cTSUserToolPlaceLotHelpers_HasLotOverlap", 0x7ab54d, 32, 0x75a43683,
     reinterpret_cast<void *>(&PlaceLotHelperAdapters::HasLotOverlap)},
    {"cTSUserToolPlaceLotHelpers_IsSlopeTooSteep", 0x7ab657, 32, 0x5c435915,
     reinterpret_cast<void *>(&PlaceLotHelperAdapters::IsSlopeTooSteep)},
    {"cTSUserToolPlaceLotHelpers_CheckWaterEdge", 0x7ab7cd, 32, 0x83cd378d,
     reinterpret_cast<void *>(&PlaceLotHelperAdapters::CheckWaterEdge)},
    {"cTSUserToolPlaceLotHelpers_CanPlaceLot", 0x7ab975, 32, 0x641ae1ce,
     reinterpret_cast<void *>(&PlaceLotHelperAdapters::CanPlaceLot)},
    {"cTSUserToolPlaceLotHelpers_FlattenBeachEdge", 0x7abce5, 32, 0x034c9f85,
     reinterpret_cast<void *>(&PlaceLotHelperAdapters::FlattenBeachEdge)},
    {"cTSUserToolPlaceLotHelpers_PostLotPlacementMessage", 0x7abf3f, 32, 0xd1637624,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotHelpers::PostLotPlacementMessage)},
    {"cTSUserToolPlaceLotHelpers_UpdatePreviewArrow", 0x7abfed, 32, 0x73d1d4a6,
     reinterpret_cast<void *>(&PlaceLotHelperAdapters::UpdatePreviewArrow)},
    {"cTSUserToolPlaceLotHelpers_RemoveRemovableOccupants", 0x7ac426, 32, 0x96e55ae7,
     reinterpret_cast<void *>(&PlaceLotHelperAdapters::RemoveRemovableOccupants)},
    {"cTSUserToolPlaceLotHelpers_PostMoveLotMessage", 0x7ac5cf, 32, 0x8726e84d,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotHelpers::PostMoveLotMessage)},
    {"cTSUserToolPlaceLotHelpers_CancelTool", 0x7ac66f, 32, 0x0c252cbc,
     reinterpret_cast<void *>(&PlaceLotHelperAdapters::CancelTool)},
    {"cTSUserToolPlaceLotHelpers_UpdateLotTerrainType", 0x7ac78f, 32, 0x96de1174,
     reinterpret_cast<void *>(&PlaceLotHelperAdapters::UpdateLotTerrainType)},
    {"cTSUserToolPlaceLotHelpers_SetRotationCursor", 0x7ac84a, 24, 0x67edc04d,
     reinterpret_cast<void *>(&PlaceLotHelperAdapters::SetRotationCursor)},
    {"cTSUserToolPlaceLotHelpers_ApplyPendingVertexHeights", 0x7ac862, 32, 0x10f3d188,
     reinterpret_cast<void *>(&PlaceLotHelperAdapters::ApplyPendingVertexHeights)},
    {"cTSUserToolPlaceLotHelpers_SnapRoadsInRect", 0x7ac8f2, 18, 0xa3344f56,
     reinterpret_cast<void *>(&PlaceLotHelperAdapters::SnapRoadsInRect)},
    {"cTSUserToolPlaceLotHelpers_CheckAndApplyLotHeights", 0x7ac904, 32, 0x9a4ca700,
     reinterpret_cast<void *>(&PlaceLotHelperAdapters::CheckAndApplyLotHeights)},
    {"cTSUserToolPlaceLotBase_AlignSurroundingEdgeOccupants", 0x7aaf1b, 32, 0xc23802fa,
     reinterpret_cast<void *>(&PlaceLotHelperAdapters::AlignSurroundingEdgeOccupants)},
    {"cTSUserToolPlaceLotBase_SnapTerrainRectHeights", 0x7ac705, 32, 0xd01f6db7,
     reinterpret_cast<void *>(&PlaceLotHelperAdapters::SnapTerrainRectHeights)},
};
REGISTER_HOOKS(kHooks);

} // namespace
