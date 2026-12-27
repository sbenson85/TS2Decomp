#pragma once
// The undo record of floors shown and hidden. RVAs are 1.18.0.187.
#include "ts/cTSUserToolUndoable.h"
#include "world/cWorldDB.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// cTSUserToolUndoableFloorVisibility (vtables 0xdec1ac +0, 25 slots, and 0xdec214 +4; 0x60 bytes).
class cTSUserToolUndoableFloorVisibility : public cTSUserToolUndoable {
public:
    static constexpr uint32_t kClassId = 0x4c16786f;
    static constexpr uint32_t kVTable = 0xdec1ac;
    static constexpr uint32_t kMessageVTable = 0xdec214;

    // One quarter of a tile whose floor was shown or hidden.
    struct Change {
        nTSWorld::WorldTile mQuarter; // +0x00: with one segment
        bool mVisible;                // +0x10: what it is now
    };

    cTSUserToolUndoableFloorVisibility();           // 0x6bd2d6
    ~cTSUserToolUndoableFloorVisibility() override; // 0x6bd300 (deleting 0x6bd320)

    static cIGZUnknown *__cdecl Create(); // 0x6bd3f1: the COM director's factory: new, uncounted
    static uint32_t __cdecl ClassId();    // 0x6bd423

    uint32_t UndoSelf() override;   // 21: 0x6bd429
    uint32_t RedoSelf() override;   // 22: 0x6bd429, the same function: each turns the changes round
    uint32_t CommitSelf() override; // 23: 0x6bd431: takes them back and forgets them

    // 0x6bd33f (ret 8), for the tools: shows or hides the floor of the tile's segments that are not so already.
    void SetVisibility(const nTSWorld::WorldTile *tile, bool visible);

    std::vector<Change> mChanges; // +0x54

private:
    void ReverseAll();            // 0x6bd448
    void Reverse(Change *change); // 0x6bd47b (ret 4)
};
static_assert(offsetof(cTSUserToolUndoableFloorVisibility::Change, mVisible) == 0x10, "mVisible offset");
static_assert(sizeof(cTSUserToolUndoableFloorVisibility::Change) == 0x14, "Change size");
static_assert(offsetof(cTSUserToolUndoableFloorVisibility, mChanges) == 0x54, "mChanges offset");
static_assert(sizeof(cTSUserToolUndoableFloorVisibility) == 0x60, "cTSUserToolUndoableFloorVisibility size");
