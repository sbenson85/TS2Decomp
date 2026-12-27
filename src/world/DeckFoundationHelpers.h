#pragma once
// What building or removing a deck, foundation, pool or stage does to the lot between two corners: the walls round it, the
// floor, the ground made level and the objects that hold it up (0x79cdd2-0x79f674 of the world module; RVAs 1.18.0.187).
// Free __cdecl functions unless the comment says otherwise.
//
// The area goes from the tile `from` up to, not including, the tile `to`; a diagonal one is the diamond of that box. It is on
// the level the deck is built from: a pool's deck foundation and walls are on the level below. Everything goes on undo
// records that become children of `parent`.
#include "ts/cITSProductBuildStructures.h" // DeckKind
#include "world/SnapState.h"
#include "world/WallPlacementShapes.h"
#include "world/WorldIterators.h"
#include "world/WorldTileMath.h"
#include "world/cWorldDB.h"

#include <cstdint>

class cTSUserToolUndoable;
class cTSUserToolUndoableDeckFoundation;
class cTSUserToolUndoableFloorElevation;

namespace deckfoundation {

using nTSWorld::LayerVertex;
using nTSWorld::WorldName;
using nTSWorld::WorldTile;
using ObjectPlacement::SnapState;
using wallplacement::WallList;
using worlditer::TileCoord;
using worldstructure::WallSegment;

// ---- for the tools ----

// 0x79f4b8: builds the deck of the catalogue. False without it.
bool __cdecl BuildDeck(uint32_t product, const TileCoord *from, const TileCoord *to, float elevation,
                       cTSUserToolUndoableDeckFoundation *record);
// 0x79f674: removes such decks. False without the product, or when a wall may not go: then the record is committed, and why is
// in the report.
bool __cdecl RemoveDeck(uint32_t product, const TileCoord *from, const TileCoord *to, float elevation,
                        cTSUserToolUndoableDeckFoundation *record, SnapState *report);
// 0x79d2a0: how high the top of a deck built from the position is: a level above the ground there, or as high as the
// floor or the deck it continues. A stage's is the ground.
float __cdecl DeckElevation(const LayerVertex *position, DeckKind kind);
// 0x79d401: the stage may go from the tile's quarters: nothing stands on it, and no fence or half wall on their edges.
bool __cdecl CanRemoveStage(const worldmath::TileQuadrant *tile, SnapState *report);

// ---- the steps of those ----

// 0x79f1f2: the area's quarters get the deck (kNoDeck: none).
constexpr uint32_t kNoDeck = 0xffffffff;
void __cdecl SetDecks(const uint32_t *deckId, DeckKind kind, bool diagonal, const TileCoord *from, const TileCoord *to,
                      cTSUserToolUndoableDeckFoundation *record);
// 0x79d658: the floor on top (a pool's: the bottom) gets the pattern, or is taken away. Where a stage is removed the floor
// below it comes back.
void __cdecl LayFloors(DeckKind kind, bool diagonal, const TileCoord *from, const TileCoord *to, bool build,
                       WorldName pattern, cTSUserToolUndoableDeckFoundation *parent);
// 0x79e8ea: the area's own floor is hidden or shown again.
void __cdecl HideFloors(bool diagonal, const TileCoord *from, const TileCoord *to, bool hide,
                        cTSUserToolUndoable *parent);

// ---- walls ----

// 0x79ef36: takes down the walls in the area and round it that the change makes useless: between tiles of the same deck when
// building, and between tiles without one when removing. False when one may not go.
bool __cdecl RemoveWalls(DeckKind kind, bool diagonal, const TileCoord *from, const TileCoord *to, bool build,
                         cTSUserToolUndoable *parent, SnapState *report);
// 0x79cdd2: puts up those of the walls that stand between tiles with different decks: a foundation's own style next to one,
// else `wallId`; when removing, the style of the deck that is left.
void __cdecl BuildWalls(bool build, uint32_t wallId, const WallList *walls, cTSUserToolUndoable *parent);
// 0x79e4f9: decks with the same key are one: 5 counts as a pool (3).
uint32_t __cdecl DeckKey(uint32_t deckId);
// 0x79e801: the deck tools may take the wall down.
bool __cdecl IsDeckWall(const uint32_t *wallId);
// 0x79edb6: an end of the wall is outside the area, or it is on another level (`anyLevel`: no matter).
bool __cdecl IsOutsideArea(DeckKind kind, bool diagonal, const TileCoord *from, const TileCoord *to,
                           const WallSegment *wall, bool anyLevel);
// 0x79e840: the vertex is in the diamond of the box, or on its edge.
bool __cdecl IsInDiamond(const TileCoord *from, const TileCoord *to, const LayerVertex *vertex);

// ---- the objects that hold it up ----

// 0x79e381: takes them away from the area's tiles, and when building puts new ones where the layout has them (every
// `spacing` tiles with kFloodFill).
void __cdecl PlaceSupportsInArea(bool diagonal, const TileCoord *from, const TileCoord *to, bool build, int32_t spacing,
                                 uint32_t layout, uint32_t guid, uint32_t upperGuid, cTSUserToolUndoable *parent);
// 0x79daaa: the same for one tile.
void __cdecl PlaceSupportOnTile(bool build, int32_t spacing, uint32_t layout, uint32_t guid, uint32_t upperGuid,
                                const TileCoord *tile, cTSUserToolUndoable *parent);
// 0x79db15: puts new ones along the walls of every deck that has one of the walls.
void __cdecl PlaceSupportsAtWalls(const WallList *walls, cTSUserToolUndoable *parent);
// 0x79dc51: along the walls that hang together with this one, on the side it has the deck on: every so many walls
// (kEdgeFill) and at the corners (kCorners), as the deck's product says.
void __cdecl PlaceSupportsAlong(const WallSegment *wall, const uint32_t *deckId, cTSUserToolUndoable *parent);
// 0x79f337: the object for the level: above the ground it may be another one.
uint32_t __cdecl SupportGuid(cITSProductDeckFoundation *product, int32_t level);
// 0x79ee92: a new object at the position, if it may stand there.
void __cdecl PlaceSupport(const LayerVertex *position, uint32_t guid, cTSUserToolUndoable *parent);
// 0x79e507: the first one on the position's tile goes.
void __cdecl RemoveSupport(const LayerVertex *position, cTSUserToolUndoable *parent);

// ---- the ground ----

// 0x79ea72: the corners of the floor on top and one round them go to the elevation, or when removing to a wall's height
// above the level below. Those that may not move stay.
void __cdecl LevelGround(DeckKind kind, bool diagonal, const TileCoord *from, const TileCoord *to, bool build,
                         float elevation, cTSUserToolUndoable *parent);
// 0x79f35e: one corner; not one on the lot's first column or row.
void __cdecl LevelCorner(const WorldTile *corner, DeckKind kind, bool build, float elevation,
                         cTSUserToolUndoableFloorElevation *record);
// 0x79d9eb: moves the corner, and the one below out of its way.
void __cdecl MoveCorner(const WorldTile *corner, float elevation, DeckKind kind,
                        cTSUserToolUndoableFloorElevation *record);
// 0x79e6e7: a deck is on the level below at a corner of one of the four tiles round the corner.
bool __cdecl IsNearDeckBelow(const WorldTile *corner);
// 0x6b83c8 (__thiscall, `record` is this; ret 0xc): SetCorner and the water after it, unless the corner has the elevation.
void AdjustCorner(cTSUserToolUndoableFloorElevation *record, const WorldTile *corner, float elevation, int32_t cost);

// ---- the tiles of an area ----

inline TileCoord OnLevel(const TileCoord &tile, int32_t levels) { return {tile.x, tile.y, tile.level + levels}; }
// The last tile of an area that goes up to, not including, `to`.
inline TileCoord LastTile(const TileCoord &to) { return {to.x - 1, to.y - 1, to.level}; }

inline WorldTile QuarterOf(const worlditer::TileCoordQuadrant &tile)
{
    return {tile.x, tile.y, tile.level, static_cast<int8_t>(tile.quadrant)};
}
inline WorldTile QuarterOf(const worldmath::TileQuadrant &tile)
{
    return {tile.x, tile.y, tile.level, static_cast<int8_t>(tile.quadrant)};
}

// Every tile of the box, `last` included.
template <class Visit> void ForEachTile(const TileCoord &first, const TileCoord &last, Visit visit)
{
    worlditer::TileBoxIterator box;
    for (box.Construct(&first, &last); !box.Done(); box.Next()) {
        TileCoord tile;
        visit(*box.Get(&tile));
    }
}

// The corners in the diamond or on its edge, each as the tile it belongs to; and the tiles that lie in it at least by half.
template <class Visit> void ForEachTileInDiamond(const TileCoord &from, const TileCoord &to, Visit visit)
{
    worlditer::TileDiamondIterator diamond;
    for (diamond.Construct(&from, &to); !diamond.Done(); diamond.Next()) {
        TileCoord tile;
        visit(*diamond.Get(&tile));
    }
}
template <class Visit> void ForEachTileInsideDiamond(const TileCoord &from, const TileCoord &to, Visit visit)
{
    worlditer::InnerDiamondIterator diamond;
    for (diamond.Construct(&from, &to); diamond.level <= diamond.lastLevel; diamond.Next()) {
        visit(TileCoord{diamond.x, diamond.y, diamond.level});
    }
}

template <class Visit> void ForEachQuarterInBox(const TileCoord &from, const TileCoord &to, Visit visit)
{
    const TileCoord last = LastTile(to);
    worlditer::TileBoxIterator box;
    for (box.ConstructQuadrants(&from, &last); !box.Done(); box.NextQuadrant()) {
        worlditer::TileCoordQuadrant tile;
        visit(QuarterOf(*box.GetQuadrant(&tile)));
    }
}

template <class Visit> void ForEachQuarterInDiamond(const TileCoord &from, const TileCoord &to, Visit visit)
{
    worlditer::QuadDiamondIterator diamond;
    for (diamond.Construct(&from, &to); !diamond.Done(); diamond.Next()) {
        worlditer::TileCoordQuadrant tile;
        visit(QuarterOf(*diamond.Get(&tile)));
    }
}

// The edges of the triangles that are the tile's quarters: each one's outer side and the two to the middle.
template <class Visit> void ForEachQuarterEdge(const worldmath::TileQuadrant &tile, Visit visit)
{
    for (const uint8_t bit : {1, 2, 4, 8}) {
        if (!(tile.quadrant & bit)) continue;
        const worlditer::TileCoordQuadrant quarter{tile.x, tile.y, tile.level, bit};
        worlditer::TileTriangle triangle;
        for (triangle.Construct(&quarter); !triangle.Done(); ++triangle.index) {
            worlditer::PointCoord ends[2];
            triangle.Edge(ends);
            visit(WallSegment{{ends[0].x, ends[0].y, ends[0].level}, {ends[1].x, ends[1].y, ends[1].level}});
        }
    }
}

// What a rule has found wrong. The report may be null: then only the answer counts.
class Faults {
public:
    explicit Faults(SnapState *report) : mReport(report) {}

    // `where` is what one of SnapErrorReport's constructors takes after the code.
    template <class... Where> void Add(int32_t code, const Where &...where)
    {
        if (mReport) mReport->Add(ObjectPlacement::SnapErrorReport(code, where...));
        mFound = true;
    }
    // One that is not reported, or was already.
    void Add() { mFound = true; }
    bool None() const { return !mFound; }

private:
    SnapState *mReport;
    bool mFound = false;
};

struct Adapters {
    static void __fastcall AdjustCorner(cTSUserToolUndoableFloorElevation *record, void *, const WorldTile *corner,
                                        float elevation, int32_t cost);
};

} // namespace deckfoundation
