#pragma once
// The undo record of floor patterns laid. RVAs are 1.18.0.187.
#include "ts/cTSUserToolUndoable.h"
#include "world/cWorldDB.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// cTSUserToolUndoableFloorPattern (vtables 0xdebc7c +0, 25 slots, and 0xdebce4 +4; 0x64 bytes).
class cTSUserToolUndoableFloorPattern : public cTSUserToolUndoable {
public:
    static constexpr uint32_t kClassId = 0x4c16787b;
    static constexpr uint32_t kVTable = 0xdebc7c;
    static constexpr uint32_t kMessageVTable = 0xdebce4;

    // What a pattern laid does to the family's money.
    enum Dealing : int32_t {
        kPay = 0,      // it costs its price
        kGiveBack = 1, // it is free, and what lay there is paid back
        kUnidentified2 = 2, // UNKNOWN: what 0x6b7d82 asks for; the same as kGiveBack here
    };

    // One quarter of a tile that was changed, on the floor or on its underside (the ceiling of the room below).
    struct Change {
        // 0x6b74b0 (ret 0x18)
        Change(const nTSWorld::WorldTile *quarter, const nTSWorld::WorldName *before, const nTSWorld::WorldName *after,
               uint16_t rotationBefore, uint16_t rotationAfter, bool onFloor);

        bool mOnFloor;                // +0x00
        nTSWorld::WorldTile mQuarter; // +0x04: with one segment
        nTSWorld::WorldName mBefore;  // +0x14
        nTSWorld::WorldName mAfter;   // +0x18
        uint16_t mRotationBefore;     // +0x1c
        uint16_t mRotationAfter;      // +0x1e
        uint32_t mUnidentified20;     // +0x20 // UNKNOWN: 0x6b74b0 leaves it unset and nothing read so far uses it
    };

    cTSUserToolUndoableFloorPattern();                    // 0x6b74f8
    ~cTSUserToolUndoableFloorPattern() noexcept override; // 0x6b7525 (deleting 0x6b7545)

    static cIGZUnknown *__cdecl Create(); // 0x6b7bf4: the COM director's factory: new, uncounted

    uint32_t DoSelf() override;     // 20: 0x6b7b5f: lays in the world what was a preview
    uint32_t UndoSelf() override;   // 21: 0x6b7d40
    uint32_t RedoSelf() override;   // 22: 0x6b7d40, the same function
    uint32_t CommitSelf() override; // 23: 0x6b7d6b: takes the changes back and forgets them

    // ---- for the tools ----

    // 0x6b7bc9 (ret 8): the tile's segments get the pattern on both sides; what lay there is given back.
    void ReplaceBothSides(const nTSWorld::WorldTile *tile, const nTSWorld::WorldName *pattern);
    // 0x6b7d2c (ret 8): they get it on the floor, for its price.
    void LayFloor(const nTSWorld::WorldTile *tile, const nTSWorld::WorldName *pattern);

    // ---- the steps of those ----

    // 0x6b7707 and 0x6b7564 (ret 0x10): the tile's segments that have another pattern or rotation get this one, turned as the
    // toolbar says; prices are for a whole tile. `quiet`: it is neither paid nor recorded, for what comes with another
    // change. The ground has no ceiling.
    void SetFloor(const nTSWorld::WorldTile *tile, const nTSWorld::WorldName *pattern, Dealing dealing, bool quiet);
    void SetCeiling(const nTSWorld::WorldTile *tile, const nTSWorld::WorldName *pattern, Dealing dealing, bool quiet);
    // 0x6b7b18 and 0x6b7ad1 (ret 0x18): one quarter, recorded unless `quiet`.
    void ChangeFloor(const nTSWorld::WorldTile *quarter, const nTSWorld::WorldName *before,
                     const nTSWorld::WorldName *after, uint16_t rotationBefore, uint16_t rotationAfter, bool quiet);
    void ChangeCeiling(const nTSWorld::WorldTile *quarter, const nTSWorld::WorldName *before,
                       const nTSWorld::WorldName *after, uint16_t rotationBefore, uint16_t rotationAfter, bool quiet);
    // 0x6b79b7 and 0x6b78aa (ret 0xc): puts the pattern in the world (a preview only in the scene). A floor laid where the
    // other side has none gets the plain pattern there.
    void ApplyFloor(const nTSWorld::WorldTile *quarter, const nTSWorld::WorldName *pattern, uint16_t rotation);
    void ApplyCeiling(const nTSWorld::WorldTile *quarter, const nTSWorld::WorldName *pattern, uint16_t rotation);
    // 0x6b7e74: every quarter gets the pattern and rotation it had, in the order of the changes.
    void ExchangePatterns();
    // 0x6b7e0f and 0x6b7daa (ret 4): one quarter, whose pattern and rotation now become the change's `before`.
    void ExchangeFloor(Change &change);
    void ExchangeCeiling(Change &change);

    bool mIsPreview;              // +0x54
    std::vector<Change> mChanges; // +0x58
};
static_assert(offsetof(cTSUserToolUndoableFloorPattern::Change, mQuarter) == 0x04, "mQuarter offset");
static_assert(offsetof(cTSUserToolUndoableFloorPattern::Change, mBefore) == 0x14, "mBefore offset");
static_assert(offsetof(cTSUserToolUndoableFloorPattern::Change, mAfter) == 0x18, "mAfter offset");
static_assert(offsetof(cTSUserToolUndoableFloorPattern::Change, mRotationBefore) == 0x1c, "mRotationBefore offset");
static_assert(offsetof(cTSUserToolUndoableFloorPattern::Change, mRotationAfter) == 0x1e, "mRotationAfter offset");
static_assert(sizeof(cTSUserToolUndoableFloorPattern::Change) == 0x24, "Change size");
static_assert(offsetof(cTSUserToolUndoableFloorPattern, mIsPreview) == 0x54, "mIsPreview offset");
static_assert(offsetof(cTSUserToolUndoableFloorPattern, mChanges) == 0x58, "mChanges offset");
static_assert(sizeof(cTSUserToolUndoableFloorPattern) == 0x64, "cTSUserToolUndoableFloorPattern size");
