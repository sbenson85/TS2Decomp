#pragma once
// What the awning, garden plot and modular stairs tools share: the main window's cost and size displays, the sounds and
// effects of laying something out, and the area two of them are dragged over. RVAs are 1.18.0.187.
#include "game/owned.h"
#include "game/vtable.h"
#include "gz/cRZAutoRefCount.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "ts/UserTools.h"
#include "ts/cTSUserToolWallFloorIndicators.h"
#include "world/SnapState.h"
#include "world/WorldIterators.h"
#include "world/cWorldDB.h"

#include <cstddef>
#include <cstdint>

// The keys of the sounds (.bss; the image's static initialisers hash the names into them).
TS2_OWNED_STATIC(uint32_t, 10de5ec); // ui_build_deck_mdown
TS2_OWNED_STATIC(uint32_t, 10de5f0); // ui_build_deck_mup
TS2_OWNED_STATIC(uint32_t, 10de5f4); // ui_build_deck_section

namespace toolparts {

using nTSWorld::WorldCell;

// What a catalogue tool's Init is handed.
// A cIGZVariant (rz/cIGZVariant.h), of which 0x69834d, 0x69a516 and 0x6b43c5 call AsUint32Ref: the id of what was
// chosen in the catalogue.
class cIToolChoice : public vtable_detail::Pad<78> {
public:
    virtual const uint32_t *GetChosenId() = 0; // 78
};
uint32_t ChosenId(uint32_t choice);

// ---- the window's displays ----

// The tooltips, the cost and the size (delegates cost/size to toolindicators::).
void HideDisplays(cTSUserToolBuyBuild *tool);

// ---- sounds and effects ----

void PlayToolSound(uint32_t key);
// The puff of dust where the button went down or up.
void SpawnPoof(cTSUserToolBase *tool, const GroundCursorPos &position);

// ---- the cursor's positions ----

// At the nearest corner of the grid.
GroundCursorPos RoundedPosition(const GroundCursorPos *position);
bool IsSamePlace(const GroundCursorPos &a, const GroundCursorPos &b);

// ---- the area ----

enum class AreaMode : int32_t {
    kCreate = 0,
    kDemolish = 1,
};
// What the tool window sends to slot 11 (the low word).
enum AreaCommand : uint16_t {
    kCommandCreate = 1,
    kCommandDemolish = 2,
};

// Two opposite corners, `low` having the smaller coordinates.
struct AreaCorners {
    GroundCursorPos low, high;
};
AreaCorners CornersOf(const GroundCursorPos &start, const GroundCursorPos &end);

inline nTSWorld::WorldTile TileOf(const WorldCell &cell) { return {cell.x, cell.y, cell.level}; }

// The tiles from `first` to `last`, in the box iterator's order.
class TileBox {
public:
    TileBox(const WorldCell &first, const WorldCell &last) { mTiles.Construct(&first, &last); }
    bool Done() const { return mTiles.Done(); }
    void Next() { mTiles.Next(); }
    WorldCell Get() const
    {
        WorldCell cell;
        mTiles.Get(&cell);
        return cell;
    }

private:
    worlditer::TileBoxIterator mTiles;
};

// The tiles of the area: from mFirst up to, but without, mEnd's column and row.
struct AreaTiles {
    WorldCell mFirst{-1, -1, 0};
    WorldCell mEnd{-1, -1, 0};

    void SetFrom(const AreaCorners &corners);
    // The last tile in it. An area without a row or a column counts as its first tile.
    WorldCell Last() const;
    bool IsSingleCorner() const;
    bool HasNoTiles() const { return mEnd.x == mFirst.x || mEnd.y == mFirst.y; }
};
static_assert(sizeof(AreaTiles) == 0x18, "AreaTiles size");

// The see-through box that shows the area while the button is down.
class AreaBox {
public:
    // Its (empty) shape goes into the scene; nothing when it is there.
    void AddToScene();
    void RemoveFromScene();
    void Clear();
    // Shows the box over the area. It is green or red by `allowed`. On the ground level it reaches from the world's bottom to
    // `groundTop`, on the others it is `thickness` high from the floor at `start`.
    void Show(const AreaCorners &corners, const GroundCursorPos &start, bool allowed, float groundTop, float thickness);

    cRZAutoRefCount<nGZSceneGraph::cIShape> mShape;       // +0
    cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> mNode; // +4
};
static_assert(offsetof(AreaBox, mNode) == 4, "mNode offset");
static_assert(sizeof(AreaBox) == 8, "AreaBox size");

} // namespace toolparts
