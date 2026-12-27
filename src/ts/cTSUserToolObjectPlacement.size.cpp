// The structures cTSUserToolObject (src/ts/cTSUserToolObject.h) places along with an object: walls round its footprint, and
// the decks and stairs of the pirate ship. All of it goes through undo records of the tool's. Built for size, as the
// original is.
#include "ts/cTSUserToolObject.h"

#include "ifaces/cTSObject.h"
#include "rz/StaticGetters.h"
#include "ts/ObjectToolQueries.h"
#include "ts/PirateShipParts.h"
#include "ts/UndoRecords.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cITSProductPartition.h" // DeleteTools
#include "world/StairsPlacement.h"
#include "world/WallPlacement.h"
#include "world/WorldHeights.h"

#include <cmath>

using Object = ifaces::cTSObject;
using nTSWorld::cIWorldDB;
using nTSWorld::LayerVertex;
using nTSWorld::WorldPoint;
using nTSWorld::WorldTile;
using wallplacement::RemovedKind;
using wallplacement::WallShape;

namespace {

constexpr uint32_t kPlainWallId = 1;

constexpr float kStorey = 3.0f; // between the ship's decks
constexpr uint32_t kShipStairs = 0x16; // the catalogue's id of the modular stairs
constexpr const char *kDeckPattern = "floor_wood_pirateship";

constexpr uint32_t kDirectionAttribute = 1;
constexpr int8_t kWholeTile = 0xf;
// The sides of a tile, as its quadrants.
constexpr uint8_t kNoSide = 0;
constexpr uint8_t kWest = 1, kSouth = 2, kEast = 4, kNorth = 8;

// The side the ship's stairs go down on.
uint8_t StairsSideOf(Object *ship)
{
    switch (ship->GetAttribute(kDirectionAttribute)) {
    case 0: return kSouth;
    case 2: return kEast;
    case 4: return kNorth;
    case 6: return kWest;
    }
    return kNoSide;
}

// The edge of the point's tile that a flight by the side comes to first.
GroundCursorPos AtNearEdge(GroundCursorPos position, uint8_t side)
{
    switch (side) {
    case kWest: position.x = std::ceil(position.x); break;
    case kSouth: position.y = std::floor(position.y); break;
    case kEast: position.x = std::floor(position.x); break;
    case kNorth: position.y = std::ceil(position.y); break;
    }
    return position;
}

// The corners of the footprint of the object as it would stand at the position.
struct Footprint {
    LayerVertex smallest, largest;

    Footprint(Object *object, const GroundCursorPos &position)
    {
        const int32_t facing = object->GetFacingNotch();
        const WorldPoint at{position.x, position.y, position.level};
        WorldPoint low{-1.0f, -1.0f, 0}, high{-1.0f, -1.0f, 0};
        objecttool::FootprintBounds(object, &facing, &at, &low, &high);
        smallest = {low.x, low.y, low.level};
        largest = {high.x, high.y, high.level};
    }
};

} // namespace

// ---- walls round it ----

// 0x681de2
void cTSUserToolObject::PlaceFootprintRun(const GroundCursorPos *position)
{
    if (!HasActivePlacement()) return;
    const Footprint footprint(ActiveObject(), *position);
    LayerVertex end;
    wallplacement::PlaceWalls(&footprint.smallest, &footprint.largest, &kPlainWallId, WallShape::Run, &end,
                              mFoundationUndoable.Get(), mHeightUndoable.Get(), nullptr, &mSnapState);
}

// 0x6822de
void cTSUserToolObject::PlaceFootprintRoom(const GroundCursorPos *position)
{
    if (!HasActivePlacement()) return;
    const Footprint footprint(ActiveObject(), *position);
    LayerVertex end;
    wallplacement::PlaceWalls(&footprint.smallest, &footprint.largest, &kPlainWallId, WallShape::Room, &end,
                              mWallUndoable.Get(), mHeightUndoable.Get(), nullptr, &mSnapState);
}

// 0x6801ae
void cTSUserToolObject::RemoveFootprintWalls(const GroundCursorPos *position)
{
    if (!HasActivePlacement()) return;
    const Footprint footprint(ActiveObject(), *position);
    const LayerVertex upperLeft{footprint.smallest.x, footprint.largest.y, 0};
    const LayerVertex lowerRight{footprint.largest.x, footprint.smallest.y, 0};

    mFoundationUndoable->mRefundsFullPrice = true;
    for (const LayerVertex *const from : {&footprint.smallest, &footprint.largest}) {
        for (const LayerVertex *const to : {&upperLeft, &lowerRight}) {
            LayerVertex end;
            wallplacement::RemoveWalls(from, to, RemovedKind::Walls, &end, mFoundationUndoable.Get(), nullptr, &mSnapState,
                                       DeleteTools::kPartition);
        }
    }
    mFoundationUndoable->mRefundsFullPrice = false;
    UserToolBuyBuildHelpers::AddPostChild(mUndoable.Get(), mFoundationUndoable.Get());
    undorecords::Renew(mFoundationUndoable, mUndoManager);
}

// ---- the pirate ship ----

void cTSUserToolObject::BuildFlight(const GroundCursorPos &top, uint8_t side, const GroundCursorPos &bottom)
{
    worldmath::TileQuadrant start;
    worldmath::PositionToTileQuadrant(&start, &top.x);
    start.quadrant = side;
    const WorldPoint end{bottom.x, bottom.y, bottom.level};
    stairsplacement::PlaceFlight(kShipStairs, &start, false, false, &end, mHeightUndoable.Get(), mStairsUndoable.Get(),
                                 &mSnapState);
}

void cTSUserToolObject::KeepStairs()
{
    if (static_cast<int32_t>(mStairsUndoable->GetObjectCount()) <= 0) return;
    UserToolBuyBuildHelpers::AddPostChild(mUndoable.Get(), mStairsUndoable.Get());
    undorecords::Renew(mStairsUndoable, mUndoManager);
}

// 0x6804c1
void cTSUserToolObject::BuildStairsAndLandings(const GroundCursorPos *position)
{
    Object *const ship = ActiveObject();
    if (!ship) return;

    const WorldPoint ground{position->x, position->y, position->level};
    const float lowerHeight = static_cast<float>(worldheights::GroundHeightAt(&ground) + static_cast<double>(kStorey));
    const auto layDeck = [this, ship](const pirateship::Deck &deck, float height) {
        const GroundCursorPos first = PartPosition(ship, deck.first);
        const GroundCursorPos last = PartPosition(ship, deck.last);
        if (!IsFound(first) || !IsFound(last)) return;
        const nTSWorld::WorldName pattern{kDeckPattern};
        SetFloorBetween(height, first, last, last.level, &pattern, true);
    };
    for (const pirateship::Deck &deck : pirateship::kLowerDecks) layDeck(deck, lowerHeight);
    for (const pirateship::Deck &deck : pirateship::kUpperDecks) layDeck(deck, lowerHeight + kStorey);
    layDeck(pirateship::kLastUpperDeck, lowerHeight + kStorey);

    const uint8_t side = StairsSideOf(ship);
    if (side == kNoSide) return;

    GroundCursorPos top = PartPosition(ship, pirateship::kLandingFlight.top);
    GroundCursorPos bottom = PartPosition(ship, pirateship::kLandingFlight.bottom);
    if (IsFound(top) && IsFound(bottom)) {
        if (auto *const world = static_cast<cIWorldDB *>(::GetWorldDB())) {
            // The flight wants a floor it can see at its top.
            WorldTile landing{};
            worldmath::PositionToTile(&landing.x, &top.x);
            landing.segments = kWholeTile;
            const bool visible = world->GetFloorVisibility(&landing, nullptr);
            if (!visible) world->SetFloorVisibility(true, &landing);
            BuildFlight(top, side, AtNearEdge(bottom, side));
            world->SetFloorVisibility(visible, &landing);
        }
        KeepStairs();
    }

    top = PartPosition(ship, pirateship::kUpperFlight.top);
    bottom = PartPosition(ship, pirateship::kUpperFlight.bottom);
    if (IsFound(top) && IsFound(bottom)) {
        BuildFlight(top, side, bottom);
        KeepStairs();
    }

    top = PartPosition(ship, pirateship::kLowerFlight.top);
    bottom = PartPosition(ship, pirateship::kLowerFlight.bottom);
    if (IsFound(top) && IsFound(bottom)) BuildFlight(top, side, bottom);
}
