#pragma once
// The undo record of the wallpaper tool: the patterns of walls and fences changed. RVAs are 1.18.0.187.
#include "ts/cTSUserToolUndoable.h"
#include "world/WorldStructureQueries.h"
#include "world/cWallGraph.h"
#include "world/cWorldDB.h"

#include <cstddef>
#include <cstdint>
#include <map>

// cTSUserToolUndoableWallpaper (vtables 0xdebfec +0, 25 slots, and 0xdec054 +4; 0x60 bytes). While the tool is dragged the
// patterns are only shown in the scene; Do puts them in the world.
class cTSUserToolUndoableWallpaper : public cTSUserToolUndoable {
public:
    static constexpr uint32_t kClassId = 0xec167813;
    static constexpr uint32_t kVTable = 0xdebfec;
    static constexpr uint32_t kMessageVTable = 0xdec054;

    using WallSegment = worldstructure::WallSegment;

    // One side of a wall or fence. The side is the segment's direction.
    struct Change {
        nTSWorld::WorldName mBefore;
        nTSWorld::WorldName mAfter;
        bool mIsFence;
    };
    using ChangeMap = std::map<WallSegment, Change, nTSWorld::WallSegmentLess>;

    cTSUserToolUndoableWallpaper();                    // 0x6bbebc
    ~cTSUserToolUndoableWallpaper() noexcept override; // 0x6bbf0f (deleting 0x6bbf30)

    static cIGZUnknown *__cdecl Create(); // 0x6bc1fe: the COM director's factory: new, uncounted

    uint32_t DoSelf() override;     // 20: 0x6bc190: puts the patterns in the world, where they stay from then on
    uint32_t UndoSelf() override;   // 21: 0x6bc38f
    uint32_t RedoSelf() override;   // 22: 0x6bc2f7
    uint32_t CommitSelf() override; // 23: 0x6bc30c: takes the changes back and forgets them

    // 0x6bc024 (ret 0xc), for the tool: covers the side with the pattern, for its price. Nothing when this record gave it
    // that pattern already.
    void SetPattern(const WallSegment *side, const nTSWorld::WorldName *pattern, bool isFence);

    // 0x6bc236, for the tool when the world has changed under it: what every side had before is read from the world again.
    void RereadPatternsBefore();

    // ---- the steps of those ----

    // 0x6bbfa3 (ret 0xc): gives the side the pattern, in the world after Do and in the scene alone before.
    void ApplyPattern(const nTSWorld::WorldName *pattern, const WallSegment *side, bool isFence);
    // 0x6bc34f and 0x6bc2c6: every side gets its other pattern, the last or the first of the map first.
    void ExchangeAllBackwards();
    void ExchangeAll();
    // 0x6bc320 (ret 4): one side.
    void ExchangePatterns(ChangeMap::value_type &change);

    ChangeMap mChanges; // +0x54
    bool mIsInWorld;    // +0x5c: Do has been
};
static_assert(sizeof(cTSUserToolUndoableWallpaper::ChangeMap::value_type) == 0x24, "ChangeMap element size");
static_assert(offsetof(cTSUserToolUndoableWallpaper::Change, mAfter) == 0x04, "mAfter offset");
static_assert(offsetof(cTSUserToolUndoableWallpaper::Change, mIsFence) == 0x08, "mIsFence offset");
static_assert(offsetof(cTSUserToolUndoableWallpaper, mChanges) == 0x54, "mChanges offset");
static_assert(offsetof(cTSUserToolUndoableWallpaper, mIsInWorld) == 0x5c, "mIsInWorld offset");
static_assert(sizeof(cTSUserToolUndoableWallpaper) == 0x60, "cTSUserToolUndoableWallpaper size");

struct cTSUserToolUndoableWallpaperAdapters {
    static void __fastcall SetPattern(cTSUserToolUndoableWallpaper *self, void *,
                                      const worldstructure::WallSegment *side, const nTSWorld::WorldName *pattern,
                                      bool isFence);
};
