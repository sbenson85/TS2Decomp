#pragma once
// The tool that lays awnings over an area and takes them down. RVAs are 1.18.0.187.
#include "gz/cRZAutoRefCount.h"
#include "ts/cTSUserToolAwningParts.h"
#include "ts/cTSUserToolGroundCursor.h"
#include "ts/cTSUserToolUndoableAwning.h"
#include "ts/cTSUserToolUndoableFloorElevation.h"

#include <cstddef>
#include <cstdint>

namespace nTSWorld {
class cIPartitionManager;
}

// cTSUserToolAwning (vtable 0xdea130, 63 slots; 0xc4 bytes). Dragging marks out an area: the awning is laid over it at once,
// on the two records, and taken back (their Commit) when the cursor moves on; letting go of the button hands the records to
// the undo manager. An awning spreads over what it touches: the tiles beside the area that have one get it too, up to the
// next wall.
class cTSUserToolAwning : public cTSUserToolGroundCursor {
public:
    static constexpr uint32_t kClassId = 0xf03ab5b6;
    static constexpr uint32_t kVTable = 0xdea130;
    static constexpr uint32_t kNoAwning = 0xffffffff;

    cTSUserToolAwning();                    // 0x697f69
    ~cTSUserToolAwning() noexcept override; // 0x69802b (deleting 0x6980a6)

    static cIGZUnknown *__cdecl Create(); // 0x6982e6: the COM director's factory: new, uncounted

    // ---- cITSUserTool ----
    bool Init(uint32_t a1) override;                    // 4: 0x698329
    bool Shutdown() override;                           // 5: 0x699721
    void UnidentifiedSlot11(uint32_t command) override; // 11: 0x6997b8
    uint32_t UnidentifiedSlot15() override;             // 15: 0x69831b: the class id

    // ---- cTSUserToolOneButton, cTSUserToolBuyBuild, cTSUserToolGroundBased ----
    void OnActivateTool() override;                         // 38: folded 0x698134
    void OnDeactivateTool() override;                       // 49: 0x6981b5
    void UnidentifiedSlot50() override;                     // 50: 0x6980c8: the drag is broken off
    void UnidentifiedSlot55(GroundCursorPos *pos) override; // 55: folded 0x6968e9: the cursor moves
    void UnidentifiedSlot56(GroundCursorPos *pos) override; // 56: 0x6989ea: the button goes down
    void UnidentifiedSlot57(void *pos) override;            // 57: 0x698c62: and up
    void UnidentifiedSlot58(GroundCursorPos *pos) override; // 58: 0x698a70: the cursor moves with the button down

    // 0x698321: laying awnings, not taking them down.
    bool IsCreating() const { return mMode == toolparts::AreaMode::kCreate; }

    // ---- the steps of those ----

    // 0x699a0d: takes up the mode chosen, and its cursor.
    void ApplyMode();
    // 0x699787 (ret 4): the drag starts here.
    void StartDrag(const GroundCursorPos *position);
    // 0x698dbc (ret 4): lays the awning over the area up to the position, as a preview. True when it may stay.
    bool PreviewArea(const GroundCursorPos *position);
    // 0x698985 and 0x698405 (ret 4): for each mode, the changes themselves. The second does not use the report.
    bool LayAwnings(ObjectPlacement::SnapState *report);
    bool TakeDownAwnings(ObjectPlacement::SnapState *report);
    // 0x698253: hands what was laid to the undo manager, or takes it back when it may not stay; new records.
    void FinishDrag();
    // 0x698d53
    void UpdateCost();

    // 0x6997e2 (ret 8): brings the corners of the area to the height. Only the ground may be moved.
    bool LevelCorners(float height, ObjectPlacement::SnapState *report);
    // 0x6991f3 (ret 4): gives the tiles of the area the awning, and what it touches too. False, with all of it taken back,
    // when another awning is in the way.
    bool SetAwnings(const uint32_t *awningId);
    // 0x699403 (ret 0xc): SetAwnings' step to a tile outside the area and on from there. False at another awning.
    bool SpreadTo(const nTSWorld::WorldCell *tile, nTSWorld::cIWorldDB *world, nTSWorld::cIPartitionManager *partitions);
    // 0x699901: every awning changed has a shape and room for its poles; else all of it is taken back.
    bool CheckAwnings();

    // 0x698439 (__cdecl): nothing is in the way of the poles of the tile's awning.
    static bool __cdecl HasRoomForPoles(const nTSWorld::WorldTile *tile, nTSWorld::cIWorldDB *world);

    toolparts::AreaBox mBox;                                             // +0x68
    bool mMayStay = false;                                               // +0x70: the preview may stay
    bool mDragging = false;                                              // +0x71
    uint32_t mAwningId = kNoAwning;                                      // +0x74
    toolparts::AreaMode mMode = toolparts::AreaMode::kCreate;            // +0x78
    toolparts::AreaMode mChosenMode = toolparts::AreaMode::kCreate;      // +0x7c: taken up when the drag is over
    GroundCursorPos mLast{-1.0f, -1.0f, 0};                              // +0x80: the corner of the grid last dragged to
    GroundCursorPos mStart{-1.0f, -1.0f, 0};                             // +0x8c
    float mWallHeight = 3.0f;                                            // +0x98: the world's, from when the drag starts
    int32_t mSavedView = 2;                                              // +0x9c: the toolbar's walls before Init raised them
    bool mAffordable = true;                                             // +0xa0
    toolparts::AreaTiles mTiles;                                         // +0xa4
    cRZAutoRefCount<cTSUserToolUndoableAwning> mAwnings;                 // +0xbc
    cRZAutoRefCount<cTSUserToolUndoableFloorElevation> mHeights;         // +0xc0
};
static_assert(offsetof(cTSUserToolAwning, mBox) == 0x68, "mBox offset");
static_assert(offsetof(cTSUserToolAwning, mMayStay) == 0x70, "mMayStay offset");
static_assert(offsetof(cTSUserToolAwning, mDragging) == 0x71, "mDragging offset");
static_assert(offsetof(cTSUserToolAwning, mAwningId) == 0x74, "mAwningId offset");
static_assert(offsetof(cTSUserToolAwning, mMode) == 0x78, "mMode offset");
static_assert(offsetof(cTSUserToolAwning, mChosenMode) == 0x7c, "mChosenMode offset");
static_assert(offsetof(cTSUserToolAwning, mLast) == 0x80, "mLast offset");
static_assert(offsetof(cTSUserToolAwning, mStart) == 0x8c, "mStart offset");
static_assert(offsetof(cTSUserToolAwning, mWallHeight) == 0x98, "mWallHeight offset");
static_assert(offsetof(cTSUserToolAwning, mSavedView) == 0x9c, "mSavedView offset");
static_assert(offsetof(cTSUserToolAwning, mAffordable) == 0xa0, "mAffordable offset");
static_assert(offsetof(cTSUserToolAwning, mTiles) == 0xa4, "mTiles offset");
static_assert(offsetof(cTSUserToolAwning, mAwnings) == 0xbc, "mAwnings offset");
static_assert(offsetof(cTSUserToolAwning, mHeights) == 0xc0, "mHeights offset");
static_assert(sizeof(cTSUserToolAwning) == 0xc4, "cTSUserToolAwning size");
