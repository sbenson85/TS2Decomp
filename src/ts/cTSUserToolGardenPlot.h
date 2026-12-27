#pragma once
// The tool that lays out garden plots over an area and takes them away. RVAs are 1.18.0.187.
#include "gz/cRZAutoRefCount.h"
#include "ts/cTSUserToolAwningParts.h"
#include "ts/cTSUserToolGroundCursor.h"
#include "ts/cTSUserToolUndoableObject.h"

#include <cstddef>
#include <cstdint>

namespace ifaces {
class cTSObject;
}

// cTSUserToolGardenPlot (vtable 0xdeb8dc, 63 slots; 0xc0 bytes). A plot is an object of one tile. Dragging marks out an area,
// which is only asked about; letting go of the button puts a plot on every tile of it, or takes away the empty ones. Each
// is a child of one record.
class cTSUserToolGardenPlot : public cTSUserToolGroundCursor {
public:
    static constexpr uint32_t kClassId = 0xb2377532;
    static constexpr uint32_t kVTable = 0xdeb8dc;

    cTSUserToolGardenPlot();                    // 0x6b3edd
    ~cTSUserToolGardenPlot() noexcept override; // 0x6b3f92 (deleting 0x6b3ff7)

    static cIGZUnknown *__cdecl Create(); // 0x6b431d: the COM director's factory: new, uncounted

    // ---- cITSUserTool ----
    bool Init(uint32_t a1) override;                    // 4: 0x6b43b2
    bool Shutdown() override;                           // 5: 0x6b527e
    void UnidentifiedSlot11(uint32_t command) override; // 11: 0x6b52bd
    uint32_t UnidentifiedSlot15() override;             // 15: 0x6b4352: the class id

    // ---- cTSUserToolOneButton, cTSUserToolBuyBuild, cTSUserToolGroundBased ----
    void OnActivateTool() override;                         // 38: folded 0x698134
    void OnDeactivateTool() override;                       // 49: 0x6b4237
    void UnidentifiedSlot50() override;                     // 50: 0x6b4019: the drag is broken off
    void UnidentifiedSlot55(GroundCursorPos *pos) override; // 55: folded 0x6968e9: the cursor moves
    void UnidentifiedSlot56(GroundCursorPos *pos) override; // 56: 0x6b4612: the button goes down
    void UnidentifiedSlot57(void *pos) override;            // 57: 0x6b487b: and up
    void UnidentifiedSlot58(GroundCursorPos *pos) override; // 58: 0x6b4698: the cursor moves with the button down

    // 0x698321: placing plots, not taking them away.
    bool IsCreating() const { return mMode == toolparts::AreaMode::kCreate; }

    // ---- the steps of those ----

    // 0x6b52e7: takes up the mode chosen, and its cursor.
    void ApplyMode();
    // 0x6b52a5 (ret 4): the drag starts here.
    void StartDrag(const GroundCursorPos *position);
    // 0x6b4ca9 (ret 4): shows the area up to the position. True when its plots may be placed, or taken away.
    bool PreviewArea(const GroundCursorPos *position);
    // 0x6b45e8 and 0x6b4423 (ret 4): for each mode. The report is not used.
    bool CheckPlacing(ObjectPlacement::SnapState *report);
    bool CheckRemoving(ObjectPlacement::SnapState *report);
    // 0x6b42c6: hands what was done to the undo manager, or takes it back; a new record.
    void FinishDrag();
    // 0x6b4c42
    void UpdateCost();

    // 0x6b4076: a plot may stand on every tile of the area; counts the ones that would be new.
    bool CanPlacePlots();
    // 0x6b49b9 (ret 4): places them, from the drag's start to the position. Always true.
    bool PlacePlots(const GroundCursorPos *position);
    // 0x6b50c4 (ret 4): takes away the empty plots of the area. The argument is not used.
    bool RemovePlots(const GroundCursorPos *position);
    // 0x6b4358 (ret 0xc): the plot on the tile, or null.
    ifaces::cTSObject *FindPlot(nTSWorld::WorldCell cell);

    toolparts::AreaBox mBox;                                        // +0x68
    bool mMayStay = false;                                          // +0x70: the plots may be placed, or taken away
    bool mDragging = false;                                         // +0x71
    uint32_t mPlotGuid;                                             // +0x74: of the plot's definition (set by Init)
    toolparts::AreaMode mMode = toolparts::AreaMode::kCreate;       // +0x78
    toolparts::AreaMode mChosenMode = toolparts::AreaMode::kCreate; // +0x7c: taken up when the drag is over
    GroundCursorPos mLast{-1.0f, -1.0f, 0};                         // +0x80: the corner of the grid last dragged to
    GroundCursorPos mStart{-1.0f, -1.0f, 0};                        // +0x8c
    float mPlotHeight = 0.25f;                                      // +0x98: of the preview, on the ground level
    int32_t mNewPlots = 0;                                          // +0x9c: what CanPlacePlots counted
    bool mAffordable = true;                                        // +0xa0
    toolparts::AreaTiles mTiles;                                    // +0xa4
    cRZAutoRefCount<cTSUserToolUndoableObject> mPlots;              // +0xbc: the record the plots' own are children of

private:
    // The plot on the tile when it may be taken away: nothing is on it, and it plays no animation.
    ifaces::cTSObject *FindEmptyPlot(const nTSWorld::WorldCell &cell);
    // Takes the plot away, on a record of its own.
    void RemovePlot(ifaces::cTSObject *plot);
};
static_assert(offsetof(cTSUserToolGardenPlot, mBox) == 0x68, "mBox offset");
static_assert(offsetof(cTSUserToolGardenPlot, mMayStay) == 0x70, "mMayStay offset");
static_assert(offsetof(cTSUserToolGardenPlot, mDragging) == 0x71, "mDragging offset");
static_assert(offsetof(cTSUserToolGardenPlot, mPlotGuid) == 0x74, "mPlotGuid offset");
static_assert(offsetof(cTSUserToolGardenPlot, mMode) == 0x78, "mMode offset");
static_assert(offsetof(cTSUserToolGardenPlot, mChosenMode) == 0x7c, "mChosenMode offset");
static_assert(offsetof(cTSUserToolGardenPlot, mLast) == 0x80, "mLast offset");
static_assert(offsetof(cTSUserToolGardenPlot, mStart) == 0x8c, "mStart offset");
static_assert(offsetof(cTSUserToolGardenPlot, mPlotHeight) == 0x98, "mPlotHeight offset");
static_assert(offsetof(cTSUserToolGardenPlot, mNewPlots) == 0x9c, "mNewPlots offset");
static_assert(offsetof(cTSUserToolGardenPlot, mAffordable) == 0xa0, "mAffordable offset");
static_assert(offsetof(cTSUserToolGardenPlot, mTiles) == 0xa4, "mTiles offset");
static_assert(offsetof(cTSUserToolGardenPlot, mPlots) == 0xbc, "mPlots offset");
static_assert(sizeof(cTSUserToolGardenPlot) == 0xc0, "cTSUserToolGardenPlot size");
