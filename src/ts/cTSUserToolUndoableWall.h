#pragma once
// The undo record of walls, fences and posts built and taken down. RVAs are 1.18.0.187.
#include "ts/cTSUserToolUndoable.h"
#include "world/WorldStructureQueries.h"
#include "world/cWorldDB.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ifaces {
class cTSObject;
}
namespace ObjectPlacement {
class SnapState;
}

// cTSUserToolUndoableWall (vtables 0xdebf5c +0, 25 slots, and 0xdebfc4 +4; 0x74 bytes).
class cTSUserToolUndoableWall : public cTSUserToolUndoable {
public:
    static constexpr uint32_t kClassId = 0xec167825;
    static constexpr uint32_t kVTable = 0xdebf5c;
    static constexpr uint32_t kMessageVTable = 0xdebfc4;

    using WallSegment = worldstructure::WallSegment;

    // What the record did last: undoing and redoing turn it round.
    enum Mode : uint32_t {
        kModeNone = 0,
        kModeBuild = 1,
        kModeRemove = 2,
    };

    // A wall built or taken down.
    struct Wall {
        // 0x6baf7e (ret 0x10)
        Wall(const WallSegment *segment, const uint32_t *wallId, const nTSWorld::WorldName *pattern,
             const nTSWorld::WorldName *otherPattern);

        WallSegment mSegment;              // +0x00
        uint32_t mWallId;                  // +0x18: its catalogue id
        nTSWorld::WorldName mPattern;      // +0x1c
        nTSWorld::WorldName mOtherPattern; // +0x20: of the segment turned round
    };

    // What happened to a post on a wall end.
    enum PostChange : uint32_t {
        kPostSet = 1,
        kPostPlacedBetweenWalls = 2, // one the walls left standing need
        kPostRemoved = 3,
        kPostUpdated = 4,
    };
    struct Post {
        nTSWorld::LayerVertex mVertex; // +0x00
        uint32_t mWallId;              // +0x0c: the post's catalogue id, 0 for one updated
        PostChange mChange;            // +0x10
    };

    cTSUserToolUndoableWall();                    // 0x6baf1e
    ~cTSUserToolUndoableWall() noexcept override; // 0x6bafab (deleting 0x6bafd3)

    static cIGZUnknown *__cdecl Create(); // 0x6bb219: the COM director's factory: new, uncounted

    uint32_t DoSelf() override;     // 20: 0x6baff2: the tools change the world themselves; only tells the game
    uint32_t UndoSelf() override;   // 21: 0x6bb2a4
    uint32_t RedoSelf() override;   // 22: 0x6bb2a4, the same function
    uint32_t CommitSelf() override; // 23: 0x6bb2b7: takes the changes back and forgets them

    // ---- building ----

    // 0x6bb57b (ret 8): builds the wall with its product's default pattern on both sides, and pays for it. False when it
    // may not stand there or the catalogue does not have it.
    bool BuildWall(const WallSegment *segment, const uint32_t *wallId);
    // 0x6bb444 (ret 8): puts the post at the vertex.
    void PlacePost(const nTSWorld::LayerVertex *vertex, const uint32_t *wallId);
    // 0x6bb519 (ret 8): the same through the partition manager's SetPost.
    void SetPost(const nTSWorld::LayerVertex *vertex, const uint32_t *wallId);

    // ---- taking down ----

    // 0x6bb975 (ret 8): takes the wall down with what hangs on it, and gives back what it is still worth. False when it may
    // not go.
    bool RemoveWall(const WallSegment *segment, ObjectPlacement::SnapState *report);
    // 0x6bb870 (ret 4) and 0x6bb6c7 (ret 4): likewise a fence and a fence arch.
    bool RemoveFence(const WallSegment *segment);
    bool RemoveFenceArch(const WallSegment *segment);
    // 0x6bb4b4 (ret 8): puts up a post that walls left standing need.
    void PlacePostBetweenWalls(const nTSWorld::LayerVertex *vertex, const uint32_t *wallId);
    // 0x6bb822 (ret 8)
    void RemovePost(const nTSWorld::LayerVertex *vertex, const uint32_t *wallId);
    // 0x6bbb09 (ret 4): has the partition manager choose the post again.
    void UpdatePost(const nTSWorld::LayerVertex *vertex);

    // ---- the steps of those ----

    // 0x6bb251 (ret 0x14): records a wall taken down and what is paid back for it.
    void RecordRemoval(const WallSegment *segment, const uint32_t *wallId, const nTSWorld::WorldName *pattern,
                       const nTSWorld::WorldName *otherPattern, int32_t refund);
    // 0x6bb108 (ret 4): sells the objects on the segment's side of the wall that need it.
    void RemoveObjectsOnWall(const WallSegment *segment);
    // 0x6baffa (ret 4): sells the object on the post unless more than one wall still ends there.
    void RemoveObjectOnPost(const nTSWorld::LayerVertex *vertex);
    // 0x6bb03f (ret 4): sells the object, all its parts, with a record that is undone and redone before this one's own.
    void RemoveObject(ifaces::cTSObject *object);
    // 0x6bb2dd: takes down what was built, the last first, or puts up what was taken down, and turns the mode round.
    void ReverseChanges();
    // 0x6bbb66: tells the game that walls changed.
    void AnnounceChanges();

    Mode mMode;               // +0x54
    std::vector<Wall> mWalls; // +0x58
    std::vector<Post> mPosts; // +0x64
    bool mRefundsFullPrice;   // +0x70: for walls, not fences: false in the constructor (0x6baf1e)
};
static_assert(sizeof(cTSUserToolUndoableWall::Wall) == 0x24, "Wall size");
static_assert(sizeof(cTSUserToolUndoableWall::Post) == 0x14, "Post size");
static_assert(offsetof(cTSUserToolUndoableWall, mMode) == 0x54, "mMode offset");
static_assert(offsetof(cTSUserToolUndoableWall, mWalls) == 0x58, "mWalls offset");
static_assert(offsetof(cTSUserToolUndoableWall, mPosts) == 0x64, "mPosts offset");
static_assert(offsetof(cTSUserToolUndoableWall, mRefundsFullPrice) == 0x70, "mRefundsFullPrice offset");
static_assert(sizeof(cTSUserToolUndoableWall) == 0x74, "cTSUserToolUndoableWall size");
