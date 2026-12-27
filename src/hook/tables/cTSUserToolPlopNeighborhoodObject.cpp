#include "hook/hooks.h"
#include "ts/cTSUserToolPlopNeighborhoodObject.h"

namespace {

const HookSpec kHooks[] = {
    // cTSUserToolPlopNeighborhoodObject (0xdeb5d4, 0xf0 bytes)
    // Folded/inherited base bodies (0x60e708, 0x78d9a2, 0x145260, 0x140fe0, 0x147480, 0x1474a0, 0x300a0)
    // and STL helper 0x22589e are NOT hooked.
    {"cTSUserToolPlopNeighborhoodObject_ctor", 0x6b1887, 32, 0x7a566ff8,
     reinterpret_cast<void *>(&cTSUserToolPlopNeighborhoodObjectAdapters::Construct)},
    {"cTSUserToolPlopNeighborhoodObject_Create", 0x6b1a95, 32, 0xcfa84522,
     reinterpret_cast<void *>(&cTSUserToolPlopNeighborhoodObject::Create)},
    {"cTSUserToolPlopNeighborhoodObject_dtor", 0x6b1920, 32, 0x85552253,
     reinterpret_cast<void *>(&cTSUserToolPlopNeighborhoodObjectAdapters::Destruct)},
    {"cTSUserToolPlopNeighborhoodObject_vf16", 0x6b19ee, 32, 0xcf1c3cb6,
     reinterpret_cast<void *>(&cTSUserToolPlopNeighborhoodObjectAdapters::DeletingDestructor)},
    {"cTSUserToolPlopNeighborhoodObject_vf3", 0x6b1a10, 32, 0x644e1824,
     reinterpret_cast<void *>(&cTSUserToolPlopNeighborhoodObjectAdapters::DoMessage)},
    {"cTSUserToolPlopNeighborhoodObject_vf4", 0x6b1ad0, 32, 0xc943548e,
     reinterpret_cast<void *>(&cTSUserToolPlopNeighborhoodObjectAdapters::Init)},
    {"cTSUserToolPlopNeighborhoodObject_vf5", 0x6b2ad1, 32, 0x0c41453f,
     reinterpret_cast<void *>(&cTSUserToolPlopNeighborhoodObjectAdapters::Shutdown)},
    {"cTSUserToolPlopNeighborhoodObject_vf10", 0x6b1f9a, 32, 0x96129cd2,
     reinterpret_cast<void *>(&cTSUserToolPlopNeighborhoodObjectAdapters::UnidentifiedSlot10)},
    {"cTSUserToolPlopNeighborhoodObject_vf11", 0x6b2b78, 28, 0x9d63aea0,
     reinterpret_cast<void *>(&cTSUserToolPlopNeighborhoodObjectAdapters::UnidentifiedSlot11)},
    {"cTSUserToolPlopNeighborhoodObject_vf15", 0x6b1aca, 6, 0x28792fb4,
     reinterpret_cast<void *>(&cTSUserToolPlopNeighborhoodObjectAdapters::UnidentifiedSlot15)},
    {"cTSUserToolPlopNeighborhoodObject_vf17", 0x6b2145, 32, 0x2a811f94,
     reinterpret_cast<void *>(&cTSUserToolPlopNeighborhoodObjectAdapters::OnMouseEventInternal)},

    // Private helpers (0x6b1c05..0x6b2b94)
    {"cTSUserToolPlopNeighborhoodObject_CreatePreviewFromProduct", 0x6b1c05, 32, 0x382878c5,
     reinterpret_cast<void *>(&cTSUserToolPlopNeighborhoodObjectAdapters::CreatePreviewFromProduct)},
    {"cTSUserToolPlopNeighborhoodObject_CanPlaceOccupant", 0x6b1d5f, 32, 0x57baee6a,
     reinterpret_cast<void *>(&cTSUserToolPlopNeighborhoodObjectAdapters::CanPlaceOccupant)},
    {"cTSUserToolPlopNeighborhoodObject_RecordUndoAction", 0x6b20ae, 32, 0x8992fa98,
     reinterpret_cast<void *>(&cTSUserToolPlopNeighborhoodObjectAdapters::RecordUndoAction)},
    {"cTSUserToolPlopNeighborhoodObject_NotifyOccupantChanged", 0x6b21a9, 32, 0x1f100050,
     reinterpret_cast<void *>(&cTSUserToolPlopNeighborhoodObjectAdapters::NotifyOccupantChanged)},
    {"cTSUserToolPlopNeighborhoodObject_CommitPlacement", 0x6b2256, 32, 0x5324c8ac,
     reinterpret_cast<void *>(&cTSUserToolPlopNeighborhoodObjectAdapters::CommitPlacement)},
    {"cTSUserToolPlopNeighborhoodObject_OnMouseDown", 0x6b22ab, 32, 0x4f9c98c8,
     reinterpret_cast<void *>(&cTSUserToolPlopNeighborhoodObjectAdapters::OnMouseDown)},
    {"cTSUserToolPlopNeighborhoodObject_OnMouseMove", 0x6b22fd, 32, 0x60ac4c83,
     reinterpret_cast<void *>(&cTSUserToolPlopNeighborhoodObjectAdapters::OnMouseMove)},
    {"cTSUserToolPlopNeighborhoodObject_OnMouseUp", 0x6b2464, 32, 0x5b06d04f,
     reinterpret_cast<void *>(&cTSUserToolPlopNeighborhoodObjectAdapters::OnMouseUp)},
    {"cTSUserToolPlopNeighborhoodObject_CancelPlacement", 0x6b25da, 32, 0xa8971809,
     reinterpret_cast<void *>(&cTSUserToolPlopNeighborhoodObjectAdapters::CancelPlacement)},
    {"cTSUserToolPlopNeighborhoodObject_RestoreMovingOccupant", 0x6b263c, 32, 0x0ff02a0a,
     reinterpret_cast<void *>(&cTSUserToolPlopNeighborhoodObjectAdapters::RestoreMovingOccupant)},
    {"cTSUserToolPlopNeighborhoodObject_SaveMovingOccupantState", 0x6b272e, 32, 0x30f339b1,
     reinterpret_cast<void *>(&cTSUserToolPlopNeighborhoodObjectAdapters::SaveMovingOccupantState)},
    {"cTSUserToolPlopNeighborhoodObject_SelectProduct", 0x6b27f9, 32, 0xe998d705,
     reinterpret_cast<void *>(&cTSUserToolPlopNeighborhoodObjectAdapters::SelectProduct)},
    {"cTSUserToolPlopNeighborhoodObject_UpdatePreviewPosition", 0x6b2826, 32, 0xdb12cce1,
     reinterpret_cast<void *>(&cTSUserToolPlopNeighborhoodObjectAdapters::UpdatePreviewPosition)},
    {"cTSUserToolPlopNeighborhoodObject_ApplyRotation", 0x6b29ff, 32, 0x332c92a7,
     reinterpret_cast<void *>(&cTSUserToolPlopNeighborhoodObjectAdapters::ApplyRotation)},
    {"cTSUserToolPlopNeighborhoodObject_UpdatePlacementHighlight", 0x6b2b94, 32, 0x2fb1ea0f,
     reinterpret_cast<void *>(&cTSUserToolPlopNeighborhoodObjectAdapters::UpdatePlacementHighlight)},

    // cTSUserToolUndoableNHoodObject helpers (0x6bff78..0x6c0225)
    {"cTSUserToolUndoableNHoodObject_CancelMove", 0x6bff78, 32, 0x07ce15df,
     reinterpret_cast<void *>(&cTSUserToolUndoableNHoodObjectAdapters::CancelMove)},
    {"cTSUserToolUndoableNHoodObject_RecordPlace", 0x6bffd3, 32, 0x3f1e79e4,
     reinterpret_cast<void *>(&cTSUserToolUndoableNHoodObjectAdapters::RecordPlace)},
    {"cTSUserToolUndoableNHoodObject_RecordMoveStart", 0x6c0099, 32, 0xb508b029,
     reinterpret_cast<void *>(&cTSUserToolUndoableNHoodObjectAdapters::RecordMoveStart)},
    {"cTSUserToolUndoableNHoodObject_RecordMoveEnd", 0x6c015f, 32, 0x08e337cc,
     reinterpret_cast<void *>(&cTSUserToolUndoableNHoodObjectAdapters::RecordMoveEnd)},
    {"cTSUserToolUndoableNHoodObject_RecordDelete", 0x6c0225, 32, 0x73831cf5,
     reinterpret_cast<void *>(&cTSUserToolUndoableNHoodObjectAdapters::RecordDelete)},
    {"cTSUserToolUndoableNHoodObject_Create", 0x6bff98, 32, 0x1ef17090,
     reinterpret_cast<void *>(&cTSUserToolUndoableNHoodObject::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
