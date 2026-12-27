#pragma once
// cTSUserToolFloorElevation (vtable 0xdfe698, 63 slots; 0x70 bytes): the part of a tool that raises and lowers corners of
// the floor: the undo record and the rules a change has to keep. Only cTSUserToolFloorLevel derives from it. RVAs are 1.18.0.187.
#include "gz/cRZAutoRefCount.h"
#include "ts/cTSUserToolGroundCursor.h"
#include "ts/cTSUserToolUndoableFloorElevation.h"
#include "world/SnapState.h"

#include <cstddef>
#include <cstdint>

class cTSUserToolFloorElevation : public cTSUserToolGroundCursor {
public:
    static constexpr uint32_t kVTable = 0xdfe698;

    cTSUserToolFloorElevation();                    // 0x79baa3
    ~cTSUserToolFloorElevation() noexcept override; // 0x79bad8 (deleting 0x79bb14)

    bool Init(uint32_t a1) override;             // 4: 0x79bb49
    bool Shutdown() override;                    // 5: 0x79bbf9
    void OnDeactivateTool() override;            // 49: 0x79bb33
    void UnidentifiedSlot57(void *pos) override; // 57: 0x79bbae: the change is done; the next one gets a record of its own

    // 0x79bb89 (ret 0xc; does not use its this): the corner may get the elevation. Why not goes to `report`, if there is one.
    static bool AllowsElevation(const nTSWorld::WorldTile *corner, float elevation, ObjectPlacement::SnapState *report);
    // 0x79bc1c (ret 0x10): gives it the elevation, for the cost. False when that is not allowed.
    bool ChangeCorner(const nTSWorld::WorldTile *corner, float elevation, int32_t cost, ObjectPlacement::SnapState *report);

    cRZAutoRefCount<cTSUserToolUndoableFloorElevation> mRecord; // +0x68
    bool mChanged;                                              // +0x6c: the record has a change
    bool mMovesLevelsAbove;                                     // +0x6d: a corner takes those above it along
};
static_assert(offsetof(cTSUserToolFloorElevation, mRecord) == 0x68, "mRecord offset");
static_assert(offsetof(cTSUserToolFloorElevation, mChanged) == 0x6c, "mChanged offset");
static_assert(offsetof(cTSUserToolFloorElevation, mMovesLevelsAbove) == 0x6d, "mMovesLevelsAbove offset");
static_assert(sizeof(cTSUserToolFloorElevation) == 0x70, "cTSUserToolFloorElevation size");
