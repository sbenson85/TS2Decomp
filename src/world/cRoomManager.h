#pragma once
// nTSWorld::cRoomManager (lane 261207e, world-lot WL-2a): the rooms of one partition of the lot. Every quarter tile
// (a tile's segment: quadrant bit 1, 2, 4 or 8) carries a room id; the walls the wall graph places split them, and
// the manager floods a new id across the quarters a wall change separated. It keeps the ids in a grid over the lot
// (nTSWorld::c3DArray<cRoomIDTile>), and for each id the tiles holding it with the mask of its quarters there.
// Framework class 0x2a68e1ef, interface id 0x4a68e1ff; the partition manager (WL-2b) owns one per partition kind.
//
//   +0x00 the cIRoomManager vtable (0xe04904, 21 slots), +0x04 the count, +0x08 the partition kind (-1 until set)
//   +0x0c / +0x10 / +0x14 the grid's origin (x, y, level)
//   +0x18 the grid, counted
//   +0x1c the queued wall changes (by quarter tile), +0x24 the quarters of each room id
//   +0x44 the ids changed since the last broadcast
//
// Standalone shape (docs/standalone-shape.md): the factory 0x80b820 is the constructor's only caller, and the vtable
// is referenced only by the constructor and the destructor. Both are hooked, so every manager carries our vtable and
// its slots and helpers are in effect through callers. AddRef (0x148fb0), Release (0x80bed0), SetKind (0x14a260) and
// GetKind (0x46390) are bodies folded across unrelated classes: ours only in our vtable.
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/GameAllocator.h"
#include "world/WorldTileMath.h"
#include "world/c3DArray.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <unordered_map>
#include <vector>

namespace nTSWorld {

using worldmath::TileQuadrant;

// The list slot 15 fills and the sets slots 17 and 18 fill: the caller's containers, through the allocator service.
using QuadrantList = std::vector<TileQuadrant, GZServiceAllocator<TileQuadrant>>;
using RoomIdSet = std::set<int16_t, std::less<int16_t>, GZServiceAllocator<int16_t>>;

// nTSWorld::cIRoomManager (interface id 0x4a68e1ff; names ours). Read, Write, Reset, ShiftLevels, QueueSegment,
// ApplyChanges and SetRoom use the grid unchecked, as the original does: Init comes first (the game's lot load does
// both). RoomAt checks it; the room-list slots never touch it.
class cIRoomManager : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4a68e1ff;

    // 3 (0x80bb50): the grid loaded from a lot file's record (persist system slot 73), then the room lists rebuilt;
    // false (nothing rebuilt) when the load failed.
    virtual bool Read(void *fileRef, uint32_t instance) = 0;
    // 4 (0x80c000): the grid saved as a lot file's record (persist system slot 72).
    virtual void Write(void *fileRef, uint32_t instance) = 0;
    // 5 (0x80b890): every quarter back to room 0, the queue, lists and changed ids dropped, the lists rebuilt. True.
    virtual bool Reset() = 0;
    virtual void SetKind(int32_t kind) = 0; // 6 (folded 0x14a260): the partition kind
    // 7 (0x80c030): a new grid over the box (x0, y0, level0)..(x1, y1, level1), every quarter room 0, and room 0's list
    // every tile of the box whole (mask 0xf), level by level, x then y.
    virtual void Init(int32_t x0, int32_t y0, int32_t level0, int32_t x1, int32_t y1, int32_t level1) = 0;
    // 8 (0x80a960): the grid's levels moved as c3DArray::ShiftLevels. Dropped levels leave every list; added ones are
    // room 0, whole, at the end of its list.
    virtual void ShiftLevels(int32_t delta, bool top) = 0;
    // 9 (0x80ab60): a wall segment changed: its quarter tile queued with the room id to flood from it (see the body).
    virtual void QueueSegment(const float *segment, uint16_t id) = 0;
    // 10 (0x80bde0): every queued quarter given its id, the rooms behind the unmerged ones flooded, the queue emptied.
    virtual void ApplyChanges() = 0;
    // 11 (0x80b690): for each changed id that still has quarters, a message (by kind) carrying it; the changed ids dropped.
    virtual void BroadcastDirty() = 0;
    // 12 (0x80c2a0): the quarters of q's mask given room `id`, and the tile moved between the lists.
    virtual void SetRoom(uint16_t id, const TileQuadrant *q) = 0;
    virtual int32_t GetKind() = 0; // 13 (folded 0x46390)
    // 14 (0x80bef0): the room of q's first quarter (-1 for an empty mask); off the grid -1 or 0 (`outsideIsMinusOne`).
    virtual int16_t RoomAt(const TileQuadrant *q, bool outsideIsMinusOne) = 0;
    // 15 (0x80b5a0): room `id`'s tiles copied into `out`; `out` untouched when the id has no list.
    virtual void QuadrantsOf(int16_t id, QuadrantList *out) = 0;
    // 16 (0x80b4f0): room `id`'s first tile, or (-1, -1, 0, 0xff) when it has none.
    virtual TileQuadrant FirstQuadrant(int16_t id) = 0;
    // 17 (0x80b980): every id with a list but 0 and -1.
    virtual void RoomIds(RoomIdSet *out) = 0; // eax-ignored: no caller reads it
    // 18 (0x80bac0): likewise, those whose first tile is on `level`.
    virtual void RoomIdsOnLevel(int32_t level, RoomIdSet *out) = 0;
    // 19 (0x80bbf0): one of room `id`'s tiles picked with the library's rand(), or (-1, -1, 0, 0xff).
    virtual TileQuadrant RandomQuadrant(int16_t id) = 0;
    virtual ~cIRoomManager() = default; // 20 (deleting destructor 0x80a770)
};

class cRoomManager : public cIRoomManager {
public:
    static constexpr size_t kSize = 0x4c;
    static constexpr uint32_t kClassId = 0x2a68e1ef;
    // BroadcastDirty's message by partition kind (0, 1, 2); another kind sends an untyped message.
    static constexpr uint32_t kRoomMessage[3] = {0x2b4d18fb, 0xac2a4f4e, 0x2b4d18f6};

    // The order of the queue: level, then x, then y, then the quadrant byte (signed).
    struct QuadrantOrder {
        bool operator()(const TileQuadrant &a, const TileQuadrant &b) const
        {
            if (a.level != b.level) return a.level < b.level;
            if (a.x != b.x) return a.x < b.x;
            if (a.y != b.y) return a.y < b.y;
            return int8_t(a.quadrant) < int8_t(b.quadrant);
        }
    };
    // A queued wall change: the room id to give the quarter, and whether it met a queued neighbour (then it is not
    // flooded from).
    struct RoomChange {
        uint16_t id;
        bool merged;
    };

    cRoomManager();                     // 0x80a2d0
    ~cRoomManager() noexcept override;  // 0x80a550 (deleting 0x80a770)
    cRoomManager(const cRoomManager &) = delete;
    cRoomManager &operator=(const cRoomManager &) = delete;

    // 0x80b820 (__cdecl): the factory: a new manager, uncounted.
    static cRoomManager *__cdecl Create();

    // ---- cIGZUnknown ----
    bool QueryInterface(uint32_t iid, void **out) override; // 0x80bbc0: 1 and kIid
    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override;

    // ---- cIRoomManager ----
    bool Read(void *fileRef, uint32_t instance) override;
    void Write(void *fileRef, uint32_t instance) override;
    bool Reset() override;
    void SetKind(int32_t kind) override { mKind = kind; }
    void Init(int32_t x0, int32_t y0, int32_t level0, int32_t x1, int32_t y1, int32_t level1) override;
    void ShiftLevels(int32_t delta, bool top) override;
    void QueueSegment(const float *segment, uint16_t id) override;
    void ApplyChanges() override;
    void BroadcastDirty() override;
    void SetRoom(uint16_t id, const TileQuadrant *q) override;
    int32_t GetKind() override { return mKind; }
    int16_t RoomAt(const TileQuadrant *q, bool outsideIsMinusOne) override;
    void QuadrantsOf(int16_t id, QuadrantList *out) override;
    TileQuadrant FirstQuadrant(int16_t id) override;
    void RoomIds(RoomIdSet *out) override; // eax-ignored: no caller reads it
    void RoomIdsOnLevel(int32_t level, RoomIdSet *out) override;
    TileQuadrant RandomQuadrant(int16_t id) override;

    // ---- helpers (thiscall, no slots; every caller is ours) ----
    // 0x80af30: every id's list rebuilt from the grid over the world's lot (its lowest level the new origin level).
    void Rebuild();
    // 0x80bf90: RoomAt without the bounds check.
    int16_t RoomAtUnchecked(const TileQuadrant *q) const;
    // 0x80c340: the quarters of q's mask taken from room `from`'s entry of the tile and added to room `to`'s.
    void MoveQuadrant(const TileQuadrant *q, int16_t from, int16_t to);
    // 0x80b3b0: when the ids differ, room `from` flooded to `to` from the two quarters beside q.
    void FloodNeighbours(int16_t from, int16_t to, const TileQuadrant *q);
    // 0x80b410: when q is room `from`, it and every quarter of `from` reachable from it inside the world become `to`.
    void FloodFill(int16_t from, int16_t to, const TileQuadrant *q);
    // 0x80bb90: `id` (but -1) noted for the next broadcast.
    void MarkDirty(int16_t id);

    uint32_t mRefCount = 0;                                                  // +0x04
    int32_t mKind = -1;                                                      // +0x08
    int32_t mOriginX = 0;                                                    // +0x0c
    int32_t mOriginY = 0;                                                    // +0x10
    int32_t mOriginZ = 0;                                                    // +0x14
    cRZAutoRefCount<RoomIDGrid> mGrid;                                       // +0x18
    std::map<TileQuadrant, RoomChange, QuadrantOrder> mPending;              // +0x1c
    std::unordered_map<int16_t, std::vector<TileQuadrant>> mQuadrants;       // +0x24
    std::set<int16_t, std::less<int16_t>, GZServiceAllocator<int16_t>> mDirty; // +0x44

private:
    RoomIDTile &TileAt(const TileQuadrant *q) const
    {
        return mGrid->At(q->x - mOriginX, q->y - mOriginY, q->level - mOriginZ);
    }
};

static_assert(sizeof(cRoomManager) == cRoomManager::kSize, "cRoomManager: new 0x4c in 0x80b820");
static_assert(offsetof(cRoomManager, mGrid) == 0x18 && offsetof(cRoomManager, mPending) == 0x1c);
static_assert(offsetof(cRoomManager, mQuadrants) == 0x24 && offsetof(cRoomManager, mDirty) == 0x44);
static_assert(sizeof(cRoomManager::RoomChange) == 4);

struct cRoomManagerAdapters {
    static cRoomManager *__fastcall Construct(void *memory, void *); // 0x80a2d0
};

} // namespace nTSWorld
