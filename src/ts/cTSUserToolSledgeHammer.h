#pragma once
// The sledgehammer: a click takes away whatever the mouse is over. RVAs are 1.18.0.187.
#include "ts/cTSUserToolEyedropper.h"
#include "world/SnapState.h"
#include "world/WorldIterators.h" // TileCoord
#include "world/WorldTileMath.h"  // TileQuadrant
#include "world/cVertexLayer.h"   // LayerVertex
#include "world/cWorldCurvedPool.h" // CurvedPoolRecord

#include <cstddef>
#include <cstdint>

class cTSUserToolUndoable;
class cTSUserToolUndoableDeckFoundation;

// cTSUserToolSledgeHammer (vtable 0xdeb3d0, 61 slots; 0xb8 bytes): an eyedropper that takes everything the building tools and
// the object tool make, roofs too, and does not name it.
class cTSUserToolSledgeHammer : public cTSUserToolEyedropper {
public:
    static constexpr uint32_t kClassId = kSledgehammerClassId;
    static constexpr uint32_t kVTable = 0xdeb3d0;

    using SnapState = ObjectPlacement::SnapState;
    using TileCoord = worlditer::TileCoord;
    using WallSegment = worldstructure::WallSegment;

    cTSUserToolSledgeHammer();                    // 0x6af361
    ~cTSUserToolSledgeHammer() noexcept override; // 0x6af380 (deleting 0x6af38b)

    static cIGZUnknown *__cdecl Create(); // 0x6b0a0e: the COM director's factory: new, uncounted

    uint32_t UnidentifiedSlot15() override;                                        // 15: 0x6b0a43: the class id
    void OnEventUp(const int32_t *pos) override;                                   // 44: 0x6b0b73
    void ShowTargetName() override {}                                              // 56: folded 0x140fe0
    bool TakesUnlistedPatterns() override { return true; }                         // 57: folded 0x144910
    bool PickOther(const int32_t *point, float distance, uint32_t *kind) override; // 58: 0x6b0dd5
    uint32_t ToolCursor() override { return kSledgehammerCursor; }                 // 59: 0x6b0a49 (4 bytes)
    bool TakesUnsoldObjects() override { return true; }                            // 60: folded 0x144910

    // ---- one kind of target each: taken away on an undo record, or the errors are shown ----

    void DemolishAwning();        // 0x6af3ad
    void DemolishFloor();         // 0x6af51d: or the deck, foundation, stage or pool on mTile
    void DemolishElevator();      // 0x6afb4c
    void DemolishLinkedObjects(); // 0x6afc16: a fireplace with its chimney
    void DemolishStairs();        // 0x6afd3e
    void DemolishObject();        // 0x6afe24
    void DemolishRoof();          // 0x6afeee
    void DemolishWall();          // 0x6b02bc: or what the wall under the pattern belongs to

    // ---- a pool's walls ----

    // 0x6b0c88 (ret 0xc): round the area that is no pool any more, a pool's walls may stand where they are next to a pool, a
    // deck or a foundation. With a state every reason against is filed; without one (null) the first ends the check.
    bool CanPlacePoolWalls(const TileCoord *from, const TileCoord *to, SnapState *state);
    // 0x6b0ab1 (ret 8): the same for one wall.
    bool CanPlacePoolWall(const WallSegment *wall, SnapState *state);

private:
    static constexpr uint32_t kSledgehammerCursor = 0x3c;

    // The end of each: the record is done, or dropped and the errors shown.
    void Finish(bool removed, cTSUserToolUndoable *record, const SnapState &report);
    template <class Sell> void DemolishObjectBy(Sell sell);

    void DemolishCurvedPool(const nTSWorld::CurvedPoolRecord &pool, const nTSWorld::LayerVertex &centre,
                            cTSUserToolUndoableDeckFoundation *decks, SnapState *report);
    bool RemovePool(uint32_t product, const TileCoord &from, const TileCoord &to, const nTSWorld::LayerVertex &centre,
                    cTSUserToolUndoableDeckFoundation *decks, SnapState *report);
    void DemolishFloorPattern(SnapState *report);
    void DemolishFloorAt(const worldmath::TileQuadrant &tile);

public:
    int32_t mRoofId;                 // +0xa8: the target's
    nTSWorld::WorldPoint mRoofPoint; // +0xac: where the mouse is on it
};
static_assert(offsetof(cTSUserToolSledgeHammer, mRoofId) == 0xa8, "mRoofId offset");
static_assert(offsetof(cTSUserToolSledgeHammer, mRoofPoint) == 0xac, "mRoofPoint offset");
static_assert(sizeof(cTSUserToolSledgeHammer) == 0xb8, "cTSUserToolSledgeHammer size");

namespace sledgehammer {

// 0x7ef740 (__cdecl): the wall's catalogue id is 0x10 or 0x17: a wall that comes with the deck or foundation above it.
bool __cdecl IsWallUnderDeck(const uint32_t *wallId);

} // namespace sledgehammer
