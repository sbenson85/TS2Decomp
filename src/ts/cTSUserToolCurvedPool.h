#pragma once
// The tool that builds and removes the round corners of pools. RVAs are 1.18.0.187.
#include "gz/cRZAutoRefCount.h"
#include "ts/cTSUserToolGroundCursor.h"
#include "ts/cTSUserToolUndoableDeckFoundation.h"
#include "world/SnapState.h"
#include "world/WallPlacementShapes.h"
#include "world/WorldIterators.h"

#include <cstddef>
#include <cstdint>

namespace nTSWorld {
class cIWorldCurvedPool;
}

// cTSUserToolCurvedPool (vtable 0xdeaa74, 63 slots; 0x88 bytes). A curved pool is a quarter circle in a square of 2x2 tiles.
// It is shown at the corner nearest to the cursor; moving with the button down turns it, and it is built when the button
// goes up. The rules are in cTSUserToolCurvedPoolRules.size.cpp.
class cTSUserToolCurvedPool : public cTSUserToolGroundCursor {
public:
    static constexpr uint32_t kClassId = 0x716b1084;
    static constexpr uint32_t kVTable = 0xdeaa74;

    using SnapState = ObjectPlacement::SnapState;
    using TileCoord = worlditer::TileCoord;
    using WallSegment = worldstructure::WallSegment;

    enum class Mode : uint32_t { kBuild, kRemove };

    cTSUserToolCurvedPool();                    // 0x6a895d
    ~cTSUserToolCurvedPool() noexcept override; // 0x6a89b5 (deleting 0x6a89f4)

    static cIGZUnknown *__cdecl Create(); // 0x6a964d: the COM director's factory: new, uncounted

    // 4 (0x6a9688): `argument` is a cIGZVariant with the product's catalogue id.
    bool Init(uint32_t argument) override;
    bool Shutdown() override; // 5: 0x6a9ebe
    // 10 (0x6a96e4): a message (cIGZMessage2Standard *): turns the pool; the delete key gives it up.
    uint32_t UnidentifiedSlot10(uint32_t message, uint32_t isHandled) override;
    // 11 (0x6a9ee5): the low half is the mode, counted from 1; another number asks for no change.
    void UnidentifiedSlot11(uint32_t command) override;
    uint32_t UnidentifiedSlot15() override; // 15: 0x6a9682: the class id
    void OnDeactivateTool() override;       // 49: 0x6a93d8
    void UnidentifiedSlot50() override;     // 50: 0x6a8a16: the drag is given up
    void UnidentifiedSlot55(GroundCursorPos *pos) override; // 55: 0x6a9c8a: the cursor moves, no button down
    void UnidentifiedSlot56(GroundCursorPos *pos) override; // 56: 0x6a9b96: the button goes down
    void UnidentifiedSlot57(void *pos) override;            // 57: 0x6a9cf3: and up
    void UnidentifiedSlot58(GroundCursorPos *pos) override; // 58: 0x6a9ba0: the cursor moves with the button down

    void Build();                            // 0x6a8a29
    void Remove(const GroundCursorPos *pos); // 0x6a93f1 (ret 4): the pool at the position
    void MoveCursorEffect();                 // 0x6aacfe: the effect stands at the centre, turned as the pool will be

    // ---- the rules ----

    bool CanBuild(); // 0x6a9008: nothing is reported
    // 0x6a8d63 (ret 0x1c): no wall is in the way of a pool from `from` up to, not including, `to`. `report` may be null.
    bool IsClearOfWalls(TileCoord from, TileCoord to, SnapState *report);
    // 0x6a9dbb (ret 0x24; does not use its this): the wall is not inside the area. `onEdge` tells which of the two it is; it
    // may be null, and is left alone for a wall inside.
    bool IsWallOutsideOrOnEdge(const WallSegment *wall, bool anyLevel, TileCoord from, TileCoord to, bool *onEdge);
    // 0x6a9888 (ret 0x20; does not use its this): the vertex is on one of the area's four sides, carried on beyond its corners.
    bool IsOnSide(const nTSWorld::LayerVertex *vertex, int32_t side, TileCoord from, TileCoord to);

    GroundCursorPos mCentre{-1.0f, -1.0f, 0};                       // +0x68
    uint32_t mDirection = 2;                                        // +0x74: 0, 2, 4 or 6
    uint32_t mProduct = 0;                                          // +0x78: its catalogue id
    Mode mMode = Mode::kBuild;                                      // +0x7c
    bool mMayBuild = true;                                          // +0x80
    cRZAutoRefCount<cTSUserToolUndoableDeckFoundation> mDeckRecord; // +0x84

private:
    // The tiles of a pool at the centre, and how high the ground round it is to be.
    void GetArea(TileCoord *from, TileCoord *to) const;
    float Elevation() const;
    // What Build and CanBuild ask alike. The walls round the pool are put into `outline`.
    bool MayStandAt(const TileCoord &from, const TileCoord &to, float elevation, wallplacement::WallList *outline,
                    SnapState *report);
    void UpdateMayBuild(); // and the cursor effect after it
    void ShowMode();       // the cursor effect of the mode; when building, UpdateMayBuild's
    // The pool counts as one quarter circle, not as the square of deck it is made of.
    void SetPrice() { mDeckRecord->SetCost(mDeckRecord->UnidentifiedFlooredValue() / 4); }
};
static_assert(offsetof(cTSUserToolCurvedPool, mCentre) == 0x68, "mCentre offset");
static_assert(offsetof(cTSUserToolCurvedPool, mDirection) == 0x74, "mDirection offset");
static_assert(offsetof(cTSUserToolCurvedPool, mProduct) == 0x78, "mProduct offset");
static_assert(offsetof(cTSUserToolCurvedPool, mMode) == 0x7c, "mMode offset");
static_assert(offsetof(cTSUserToolCurvedPool, mMayBuild) == 0x80, "mMayBuild offset");
static_assert(offsetof(cTSUserToolCurvedPool, mDeckRecord) == 0x84, "mDeckRecord offset");
static_assert(sizeof(cTSUserToolCurvedPool) == 0x88, "cTSUserToolCurvedPool size");

// The tool's rules that are no members of it, __cdecl. An area goes from the tile `from` up to, not including, `to`.
namespace curvedpool {

using ObjectPlacement::SnapState;
using worlditer::TileCoord;
using worldstructure::WallSegment;

// 0x6aadfb: the ground takes a pool that is turned that way: every quarter of a tile is on the lot, not under or on another
// deck, and clear, and the pools beside it go with it. The report may not be null.
bool __cdecl CanDigPool(const TileCoord *from, const TileCoord *to, uint32_t direction, SnapState *report);
// 0x6a928a: cTSUserToolDeckFoundation::CanDigPool, without its look at the pools beside the tile and only for the first
// object. The report may be null.
bool __cdecl CanDigTile(const nTSWorld::WorldTile *tile, SnapState *report);
// 0x6a98e0: all the walls round the pool may be put up, or are there. The report may be null.
bool __cdecl CanPlaceOutline(const wallplacement::WallList *outline, SnapState *report);
// 0x6a9adc: cTSUserToolDeckFoundation::CanPlaceDeckWall for a pool's wall.
bool __cdecl CanPlacePoolWall(const WallSegment *wall, SnapState *report);

// 0x6aa293, 0x6aa8c8, 0x6aa590 and 0x6a9f96: the pools beside a quarter circle with the direction (0, 2, 4 and 6) go with
// it. The corners are on the level of the pools' decks.
bool __cdecl FitsBeside0(const TileCoord *from, const TileCoord *to, nTSWorld::cIWorldCurvedPool *pools);
bool __cdecl FitsBeside2(const TileCoord *from, const TileCoord *to, nTSWorld::cIWorldCurvedPool *pools);
bool __cdecl FitsBeside4(const TileCoord *from, const TileCoord *to, nTSWorld::cIWorldCurvedPool *pools);
bool __cdecl FitsBeside6(const TileCoord *from, const TileCoord *to, nTSWorld::cIWorldCurvedPool *pools);
// 0x6aac0a: the two tiles beside each side of an area two tiles wide and deep.
void __cdecl TilesBeside(TileCoord (*rowAfter)[2], TileCoord (*columnBefore)[2], TileCoord (*rowBefore)[2],
                         TileCoord (*columnAfter)[2], const TileCoord *from, const TileCoord *to);

} // namespace curvedpool
