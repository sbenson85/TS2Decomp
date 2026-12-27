// Decks, foundations, pools and stages built and removed (src/world/DeckFoundationHelpers.h). Built for size, as the
// original is.
#include "world/DeckFoundationHelpers.h"

#include "compgeom/CompGeom.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters2.h"   // GetCachedSingletonB
#include "simantics/SimGeometry.h"
#include "ts/ObjectPlacementPermissions.h"
#include "ts/UndoRecords.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cITSProductPartition.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSUserToolFloorPatternLaying.h"
#include "ts/cTSUserToolUndoableDeckFoundation.h"
#include "ts/cTSUserToolUndoableFloorElevation.h"
#include "ts/cTSUserToolUndoableFloorPattern.h"
#include "ts/cTSUserToolUndoableFloorVisibility.h"
#include "ts/cTSUserToolUndoableObject.h"
#include "ts/cTSUserToolUndoableWall.h"
#include "ui/cTSMainToolbar.h"
#include "world/FloorElevationRules.h"
#include "world/FloorLayingRules.h"
#include "world/TileCorners.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldIterators.h"
#include "world/WorldLotQueries.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldService.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"
#include "world/WorldTileRects.h"
#include "world/cPartitionManager.h"
#include "world/cVertexLayer.h"
#include "world/cWallEdge.h"
#include "world/cWallGraph.h"
#include "world/cWallSection.h"
#include "world/cWallVertex.h"

#include <cmath>
#include <cstdlib>
#include <set>
#include <vector>

using nTSWorld::cIPartitionManager;
using nTSWorld::cIWallEdge;
using nTSWorld::cIWallGraph;
using nTSWorld::cIWorldDB;

namespace deckfoundation {
namespace {

// The deck foundations of cIWorldDB::GetDeckFoundation that are treated apart.
constexpr uint32_t kPool = 3;
constexpr uint32_t kStage = 4;
constexpr uint32_t kUnidentifiedPool5 = 5;

constexpr uint32_t kFenceWallId = 0x12d; // worldcatalog::IsFenceId
constexpr int32_t kNamedWallGraph = 7;   // cIPartitionManager::GraphForKind
constexpr int32_t kFenceGraph = 0xb;
constexpr int8_t kWholeTile = 0xf;
constexpr float kFoundationSteps = 4.0f; // how many times cIWorldDB::GetLevelHeight a deck on the ground is high

// SnapErrorReport codes.
constexpr int32_t kStageHoldsObject = 0x96;
constexpr int32_t kStageHoldsWall = 0x97;
constexpr int32_t kStageHoldsDeck = 0x9c;

constexpr uint32_t kPoolCornerChecks =
    floorelevation::kTilesInLot | floorelevation::kHeightRange | floorelevation::kFloors | floorelevation::kLevelAbove |
    floorelevation::kLevelBelow | floorelevation::kObjects | floorelevation::kFlatWalls | floorelevation::kSteepFences |
    floorelevation::kAwnings;
constexpr uint32_t kCornerChecks = kPoolCornerChecks | floorelevation::kDeckFoundations;

cITSCatalog *Catalog() { return TSGlobals()->GetCatalog(); }

cITSProductDeckFoundation *DeckProduct(uint32_t deckId)
{
    return static_cast<cITSProductDeckFoundation *>(Catalog()->FindDeckFoundationByKey(deckId));
}

template <class Record> cRZAutoRefCount<Record> NewRecord()
{
    cRZAutoRefCount<Record> record;
    undorecords::Renew(record, static_cast<cITSMainToolbar *>(GetCachedSingletonB())->GetUndoManager());
    return record;
}

// The record becomes one of the parent's, or is dropped when there is nothing on it.
template <class Record> void KeepIf(bool used, const cRZAutoRefCount<Record> &record, cTSUserToolUndoable *parent)
{
    if (used) {
        UserToolBuyBuildHelpers::AddPostChild(parent, record.Get());
    } else {
        record->Shutdown();
    }
}

// ---- tiles ----

bool IsSameTile(const TileCoord &a, const TileCoord &b) { return a.x == b.x && a.y == b.y && a.level == b.level; }

// ---- walls ----

// What lies on the two sides of a wall.
struct WallSides {
    explicit WallSides(const WallSegment &wall)
    {
        worldmath::TileQuadrant tile;
        side = QuarterOf(*worldrect::SegmentToQuadrants(&tile, &wall.from.x));
        otherSide = QuarterOf(*worldrect::ReversedSegmentToQuadrants(&tile, &wall.from.x));
    }

    WorldTile side;
    WorldTile otherSide;
};

uint32_t DeckInLot(cIWorldDB *world, const WorldTile &tile)
{
    return world->IsInside(&tile) ? world->GetDeckFoundation(&tile) : kNoDeck;
}

LayerVertex PositionOf(nTSWorld::cIWallVertex *vertex)
{
    return *reinterpret_cast<const LayerVertex *>(vertex->Position());
}

bool IsSameVertex(const LayerVertex &a, const LayerVertex &b)
{
    return a.level == b.level && nGZCompGeom::NearlyEqual(a.x, b.x) && nGZCompGeom::NearlyEqual(a.y, b.y);
}

float ToNearestHalf(float value) { return static_cast<float>(wallplacement::Round(value + value)) * 0.5f; }

// The support positions found along a wall, each once. What stands there goes.
class SupportPositions {
public:
    SupportPositions(uint32_t deckId, cTSUserToolUndoable *parent) : mDeckId(deckId), mParent(parent) {}

    // Only a position on the deck itself counts.
    void Add(float x, float y, int32_t level)
    {
        const LayerVertex position{ToNearestHalf(x), ToNearestHalf(y), level};
        worldmath::TileQuadrant tile;
        const WorldTile quarter = QuarterOf(*worldmath::PositionToTileQuadrant(&tile, &position.x));
        if (worldsvc::GetWorldDB()->GetDeckFoundation(&quarter) != mDeckId) return;
        if (!mSeen.insert(position).second) return;
        mPositions.push_back(position);
        RemoveSupport(&position, mParent);
    }
    const std::vector<LayerVertex> &InOrder() const { return mPositions; }

private:
    uint32_t mDeckId;
    cTSUserToolUndoable *mParent;
    std::set<LayerVertex, nTSWorld::LayerVertexLess> mSeen;
    std::vector<LayerVertex> mPositions;
};

// ---- products ----

struct Deck {
    explicit Deck(cITSProductDeckFoundation *product)
        : id(product->GetDeckFoundationId()),
          kind(product->GetKind()),
          isDiagonal(product->GetVariant() != 0),
          wallStyle(product->GetWallStyleId()),
          floorPattern{product->GetFloorPatternName()},
          supportSpacing(product->GetSupportSpacing()),
          supportLayout(product->GetSupportLayout()),
          supportGuid(product->GetSupportObjectGuid()),
          upperSupportGuid(product->GetUpperSupportObjectGuid())
    {
    }

    uint32_t id;
    DeckKind kind;
    bool isDiagonal;
    uint32_t wallStyle;
    WorldName floorPattern;
    int32_t supportSpacing;
    uint32_t supportLayout;
    uint32_t supportGuid;
    uint32_t upperSupportGuid;
};

} // namespace

// ---- for the tools ----

// 0x79f4b8
bool __cdecl BuildDeck(uint32_t product, const TileCoord *from, const TileCoord *to, float elevation,
                       cTSUserToolUndoableDeckFoundation *record)
{
    auto *const found = static_cast<cITSProductDeckFoundation *>(Catalog()->FindDeckFoundation(product));
    if (!found) return false;
    const Deck deck(found);

    SetDecks(&deck.id, deck.kind, deck.isDiagonal, from, to, record);
    LevelGround(deck.kind, deck.isDiagonal, from, to, true, elevation, record);
    if (deck.id == kPool) HideFloors(deck.isDiagonal, from, to, true, record);
    RemoveWalls(deck.kind, deck.isDiagonal, from, to, true, record, nullptr);
    WallList outline;
    wallplacement::OutlineArea(deck.kind, deck.isDiagonal, from, to, &outline);
    BuildWalls(true, deck.wallStyle, &outline, record);
    LayFloors(deck.kind, deck.isDiagonal, from, to, true, deck.floorPattern, record);
    if (deck.kind != DeckKind::Stage) {
        PlaceSupportsInArea(deck.isDiagonal, from, to, true, deck.supportSpacing, deck.supportLayout, deck.supportGuid,
                            deck.upperSupportGuid, record);
        PlaceSupportsAtWalls(&outline, record);
    }
    return true;
}

// 0x79f674
bool __cdecl RemoveDeck(uint32_t product, const TileCoord *from, const TileCoord *to, float elevation,
                        cTSUserToolUndoableDeckFoundation *record, SnapState *report)
{
    auto *const found = static_cast<cITSProductDeckFoundation *>(Catalog()->FindDeckFoundation(product));
    if (!found) return false;
    const Deck deck(found);

    SetDecks(&kNoDeck, deck.kind, deck.isDiagonal, from, to, record);
    if (deck.kind != DeckKind::Stage) {
        PlaceSupportsInArea(deck.isDiagonal, from, to, false, deck.supportSpacing, deck.supportLayout, deck.supportGuid,
                            deck.upperSupportGuid, record);
    }
    LayFloors(deck.kind, deck.isDiagonal, from, to, false, deck.floorPattern, record);
    if (!RemoveWalls(deck.kind, deck.isDiagonal, from, to, false, record, report)) {
        record->Commit();
        return false;
    }
    WallList outline;
    wallplacement::OutlineArea(deck.kind, deck.isDiagonal, from, to, &outline);
    BuildWalls(false, deck.wallStyle, &outline, record);
    if (deck.id == kPool) HideFloors(deck.isDiagonal, from, to, false, record);
    LevelGround(deck.kind, deck.isDiagonal, from, to, false, elevation, record);
    if (deck.kind != DeckKind::Stage) PlaceSupportsAtWalls(&outline, record);
    return true;
}

// 0x79d2a0
float __cdecl DeckElevation(const LayerVertex *position, DeckKind kind)
{
    const auto groundAt = [position](int32_t level) {
        const nTSWorld::WorldPoint point{position->x, position->y, level};
        return worldheights::GroundHeightAt(&point);
    };
    if (kind == DeckKind::Stage) return static_cast<float>(groundAt(position->level));

    cIWorldDB *const world = worldsvc::GetWorldDB();
    int32_t corner[3];
    worldmath::PositionToTile(corner, &position->x);
    const bool isGround = position->level == 0;
    const bool continuesFloor = !isGround && world->GetPartitions()->HasWallVertex(position);
    const bool continuesDeck = worldstructure::AnyTileAtCornerHasDeckFoundation(corner) &&
                               !worldheights::VertexTouchesDeckFoundation(corner);
    if (continuesFloor || continuesDeck) return static_cast<float>(groundAt(position->level + 1));

    float height = 0.0f;
    if (!isGround) {
        height = world->GetWallHeight();
    } else if (kind != DeckKind::Pool) {
        height = world->GetLevelHeight() * kFoundationSteps;
    }
    return static_cast<float>(groundAt(position->level) + height);
}

// 0x79d401
bool __cdecl CanRemoveStage(const worldmath::TileQuadrant *tile, SnapState *report)
{
    Faults faults(report);
    if (worldlot::AnyQuadrantIsDeckFoundationKind2(tile) || worldlot::AnyQuadrantIsDeckFoundationKind1(tile)) {
        faults.Add(kStageHoldsDeck, ObjectPlacement::kOnGround, *tile);
    }

    if (!worldlot::AnyQuadrantIsDeckFoundationKind4(tile)) return faults.None();

    cIWorldDB *const world = worldsvc::GetWorldDB();
    const WorldTile place = QuarterOf(*tile);
    const int32_t count = world->CountObjects(&place);
    for (int32_t i = 0; i < count; ++i) {
        auto *const object = static_cast<ifaces::cTSObject *>(worldobjects::TileObject(i, &place, 1));
        if (object && !worldheights::IsRaisedObject(object)) {
            faults.Add(kStageHoldsObject, ObjectPlacement::kOnGround, *tile);
        }
    }

    cIPartitionManager *const partitions = world->GetPartitions();
    cIWallGraph *const fences = partitions->GraphForKind(kFenceGraph);
    const auto isStage = [](const WorldTile &side) {
        const worldmath::TileQuadrant quarter{side.x, side.y, side.level, static_cast<uint8_t>(side.segments)};
        return worldheights::IsDeckFoundationKind4Tile(&quarter);
    };
    ForEachQuarterEdge(*tile, [&](const WallSegment &edge) {
        const uint32_t wallId = partitions->GetWallId(&edge);
        const WallSides sides(edge);
        const bool hasFence = fences && fences->FindWall(&edge.from.x);
        const bool hasHalfWall =
            worldcatalog::IsKind1Or3(&wallId) && (isStage(sides.side) || isStage(sides.otherSide));
        if (hasFence || hasHalfWall) faults.Add(kStageHoldsWall, ObjectPlacement::kOnGround, *tile);
    });
    return faults.None();
}

// ---- the steps of those ----

// 0x79f1f2
void __cdecl SetDecks(const uint32_t *deckId, DeckKind kind, bool diagonal, const TileCoord *from, const TileCoord *to,
                      cTSUserToolUndoableDeckFoundation *record)
{
    const int32_t levels = kind == DeckKind::Pool ? -1 : 0;
    const auto setDeck = [=](const WorldTile &quarter) { record->SetDeckFoundation(&quarter, deckId); };
    if (diagonal) {
        ForEachQuarterInDiamond(OnLevel(*from, levels), OnLevel(*to, levels), setDeck);
    } else {
        ForEachQuarterInBox(OnLevel(*from, levels), OnLevel(*to, levels), setDeck);
    }
}

// 0x79d658
void __cdecl LayFloors(DeckKind kind, bool diagonal, const TileCoord *from, const TileCoord *to, bool build,
                       WorldName pattern, cTSUserToolUndoableDeckFoundation *parent)
{
    const auto record = NewRecord<cTSUserToolUndoableFloorPattern>();
    const WorldName laid = build ? pattern : worldsvc::GetWorldDB()->GetEmptyPatternName();

    int32_t levels = 1;
    if (kind == DeckKind::Pool) levels = -1;
    if (kind == DeckKind::Stage) levels = 0;

    const bool isStageRemoved = kind == DeckKind::Stage && !build;
    cTSUserToolUndoableDeckFoundation::TileSet stageQuarters;
    if (isStageRemoved) parent->AddTilesTo(&stageQuarters);

    bool changed = false;
    const auto lay = [&](const WorldTile &quarter) {
        record->LayFloor(&quarter, &laid);
        changed = true;
    };
    const auto takeFromStage = [&](const WorldTile &quarter) {
        if (stageQuarters.find(quarter) == stageQuarters.end()) return;
        floorlaying::TryLayFloor(&laid, &quarter, record.Get(), nullptr, nullptr);
        changed = true;
    };
    const auto take = [&](const WorldTile &quarter) {
        if (!floorrules::CanTakeFloor(&quarter, nullptr, nullptr)) return;
        record->ReplaceBothSides(&quarter, &laid);
        changed = true;
    };

    if (diagonal) {
        ForEachQuarterInDiamond(OnLevel(*from, levels), OnLevel(*to, levels), [&](const WorldTile &quarter) {
            if (build) {
                if (floorrules::CanLayFloor(&quarter, nullptr, nullptr, true)) lay(quarter);
            } else if (isStageRemoved && quarter.level > 0) {
                takeFromStage(quarter);
            } else {
                take(quarter);
            }
        });
    } else {
        if (kind == DeckKind::Pool && from->level < 0) levels = 0;
        ForEachQuarterInBox(OnLevel(*from, levels), OnLevel(*to, levels), [&](const WorldTile &quarter) {
            if (build) {
                SnapState report;
                const bool mayLay = floorrules::CanLayFloor(&quarter, &report, nullptr, true);
                // A pool's bottom lies on the pool itself.
                if (mayLay || (kind == DeckKind::Pool && !report.Reports().empty() &&
                               report.Reports().begin()->Code() == floorrules::kOverDeckFoundation)) {
                    lay(quarter);
                }
            } else if (isStageRemoved) {
                takeFromStage(quarter);
            } else {
                take(quarter);
            }
        });
    }
    KeepIf(changed, record, parent);
}

// 0x79e8ea
void __cdecl HideFloors(bool diagonal, const TileCoord *from, const TileCoord *to, bool hide,
                        cTSUserToolUndoable *parent)
{
    const auto record = NewRecord<cTSUserToolUndoableFloorVisibility>();
    if (diagonal) {
        ForEachQuarterInDiamond(*from, *to,
                                [&](const WorldTile &quarter) { record->SetVisibility(&quarter, !hide); });
    } else {
        ForEachTile(*from, LastTile(*to), [&](const TileCoord &tile) {
            const WorldTile wholeTile{tile.x, tile.y, tile.level, kWholeTile};
            record->SetVisibility(&wholeTile, !hide);
        });
    }
    UserToolBuyBuildHelpers::AddPostChild(parent, record.Get());
}

// ---- walls ----

// 0x79ef36
bool __cdecl RemoveWalls(DeckKind kind, bool diagonal, const TileCoord *from, const TileCoord *to, bool build,
                         cTSUserToolUndoable *parent, SnapState *report)
{
    const auto record = NewRecord<cTSUserToolUndoableWall>();
    cIWorldDB *const world = worldsvc::GetWorldDB();
    cIPartitionManager *const partitions = world->GetPartitions();
    // Stages stand on their own: they and the other kinds do not take each other's walls.
    const auto deckAt = [=](const WorldTile &tile) {
        const uint32_t deckId = DeckInLot(world, tile);
        return (deckId == kStage) == (kind == DeckKind::Stage) ? deckId : kNoDeck;
    };

    bool changed = false;
    // Backwards, as a wall taken down leaves the list.
    for (int32_t index = static_cast<int32_t>(partitions->SegmentCount()) - 1; index >= 0; --index) {
        const WallSegment wall = partitions->GetSegment(static_cast<uint32_t>(index));
        if (IsOutsideArea(kind, diagonal, from, to, &wall, false)) continue;

        const WallSides sides(wall);
        const uint32_t deck = deckAt(sides.side);
        const uint32_t otherDeck = deckAt(sides.otherSide);
        const uint32_t wallId = kind == DeckKind::Stage ? kFenceWallId : partitions->GetWallId(&wall);

        bool isUseless = false;
        if (DeckKey(deck) == DeckKey(otherDeck)) {
            isUseless = !build || deck != kNoDeck;
        } else if (build && (deck == kNoDeck || otherDeck == kNoDeck)) {
            isUseless = wallId != DeckProduct(deck == kNoDeck ? otherDeck : deck)->GetWallStyleId();
        } else if (build && kind == DeckKind::Foundation) {
            isUseless = DeckProduct(deck)->GetKind() == DeckKind::Foundation ||
                        DeckProduct(otherDeck)->GetKind() == DeckKind::Foundation;
        }
        if (!isUseless || !IsDeckWall(&wallId)) continue;

        if (worldcatalog::IsFenceId(&wallId)) {
            record->RemoveFence(&wall);
        } else if (!record->RemoveWall(&wall, report)) {
            record->Commit();
            record->Shutdown();
            return false;
        }
        changed = true;
    }
    KeepIf(changed, record, parent);
    return true;
}

// 0x79cdd2
void __cdecl BuildWalls(bool build, uint32_t wallId, const WallList *walls, cTSUserToolUndoable *parent)
{
    const auto record = NewRecord<cTSUserToolUndoableWall>();
    cIWorldDB *const world = worldsvc::GetWorldDB();
    cIPartitionManager *const partitions = world->GetPartitions();

    bool changed = false;
    for (const WallSegment &wall : *walls) {
        const WallSides sides(wall);
        const uint32_t deck = DeckInLot(world, sides.side);
        const uint32_t otherDeck = DeckInLot(world, sides.otherSide);
        if (DeckKey(deck) == DeckKey(otherDeck)) continue;

        uint32_t style = wallId;
        if (build) {
            for (const uint32_t deckId : {deck, otherDeck}) {
                if (deckId == kNoDeck) continue;
                cITSProductDeckFoundation *const product = DeckProduct(deckId);
                if (product->GetKind() == DeckKind::Foundation) style = product->GetWallStyleId();
            }
        } else {
            style = DeckProduct(deck != kNoDeck ? deck : otherDeck)->GetWallStyleId();
        }
        const bool isBuilt = worldcatalog::IsFenceId(&style) ? partitions->HasFenceSegment(&wall)
                                                             : partitions->HasWallSegment(&wall);
        if (!isBuilt && record->BuildWall(&wall, &style)) changed = true;
    }
    KeepIf(changed, record, parent);
}

// 0x79e4f9
uint32_t __cdecl DeckKey(uint32_t deckId) { return deckId == kUnidentifiedPool5 ? kPool : deckId; }

// 0x79e801
bool __cdecl IsDeckWall(const uint32_t *wallId)
{
    cITSCatalog *const catalog = Catalog();
    if (!catalog) return false;
    auto *const wall = static_cast<cITSProductWall *>(catalog->FindWallByKey(*wallId));
    return wall && wall->HasDeleteTools(DeleteTools::kLevelRoom);
}

// 0x79edb6
bool __cdecl IsOutsideArea(DeckKind kind, bool diagonal, const TileCoord *from, const TileCoord *to,
                           const WallSegment *wall, bool anyLevel)
{
    const int32_t level = kind == DeckKind::Pool ? from->level - 1 : from->level;
    if (!anyLevel && wall->from.level != level) return true;

    const auto isInArea = [=](const LayerVertex &vertex) {
        if (diagonal) return IsInDiamond(from, to, &vertex);
        return vertex.x >= static_cast<float>(from->x) && vertex.x <= static_cast<float>(to->x) &&
               vertex.y >= static_cast<float>(from->y) && vertex.y <= static_cast<float>(to->y);
    };
    return !isInArea(wall->from) || !isInArea(wall->to);
}

// 0x79e840
bool __cdecl IsInDiamond(const TileCoord *from, const TileCoord *to, const LayerVertex *vertex)
{
    // Two of its sides rise with x and two fall. The rising ones go through the box's two corners, and which of them is the
    // upper one depends on the box's shape.
    const bool isWide = std::abs(to->x - from->x) >= std::abs(to->y - from->y);
    const int32_t risingFrom = from->y - from->x;
    const int32_t risingTo = to->y - to->x;
    const auto upperRising = static_cast<float>(isWide ? risingFrom : risingTo);
    const auto lowerRising = static_cast<float>(isWide ? risingTo : risingFrom);
    const auto upperFalling = static_cast<float>(to->x + to->y);
    const auto lowerFalling = static_cast<float>(from->x + from->y);
    return vertex->y <= upperRising + vertex->x && vertex->y <= upperFalling - vertex->x &&
           vertex->y >= lowerFalling - vertex->x && vertex->y >= lowerRising + vertex->x;
}

// ---- the objects that hold it up ----

// 0x79e381
void __cdecl PlaceSupportsInArea(bool diagonal, const TileCoord *from, const TileCoord *to, bool build, int32_t spacing,
                                 uint32_t layout, uint32_t guid, uint32_t upperGuid, cTSUserToolUndoable *parent)
{
    const auto place = [=](const TileCoord &tile) {
        PlaceSupportOnTile(build, spacing, layout, guid, upperGuid, &tile, parent);
    };
    if (!diagonal) {
        ForEachTile(*from, LastTile(*to), place);
    } else if (build) {
        ForEachTileInsideDiamond(*from, *to, place);
    } else {
        // Once for each quarter in it.
        ForEachQuarterInDiamond(*from, *to,
                                [&](const WorldTile &quarter) { place({quarter.x, quarter.y, quarter.level}); });
    }
}

// 0x79daaa
void __cdecl PlaceSupportOnTile(bool build, int32_t spacing, uint32_t layout, uint32_t guid, uint32_t upperGuid,
                                const TileCoord *tile, cTSUserToolUndoable *parent)
{
    LayerVertex centre;
    simgeom::TileCentre(&centre.x, &tile->x);
    RemoveSupport(&centre, parent);
    if (!build || !(layout & SupportLayout::kFloodFill) || spacing == 0) return;
    if (tile->x % spacing != 0 || tile->y % spacing != 0) return;
    PlaceSupport(&centre, upperGuid != 0 && tile->level > 0 ? upperGuid : guid, parent);
}

// 0x79db15
void __cdecl PlaceSupportsAtWalls(const WallList *walls, cTSUserToolUndoable *parent)
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    cIPartitionManager *const partitions = world->GetPartitions();
    cIWallGraph *const graph = partitions->GraphForKind(kNamedWallGraph);
    graph->ClearFlags(); // PlaceSupportsAlong flags the walls it has been at
    for (const WallSegment &wall : *walls) {
        const WallSegment reversed{wall.to, wall.from};
        if (!partitions->HasWallSegment(&wall) && !partitions->HasWallSegment(&reversed)) continue;
        for (const WallSegment *const facing : {&wall, &reversed}) {
            worldmath::TileQuadrant tile;
            const WorldTile side = QuarterOf(*worldrect::SegmentToQuadrants(&tile, &facing->from.x));
            const uint32_t deckId = world->GetDeckFoundation(&side);
            if (deckId != kNoDeck) PlaceSupportsAlong(facing, &deckId, parent);
        }
    }
    graph->ClearFlags();
}

// 0x79dc51
void __cdecl PlaceSupportsAlong(const WallSegment *wall, const uint32_t *deckId, cTSUserToolUndoable *parent)
{
    // Between two walls in one line, as the angle comes out on either side of zero.
    constexpr float kNoTurn = 0.001f;
    constexpr float kFullTurn = 6.2821856f;

    cITSProductDeckFoundation *const product = DeckProduct(*deckId);
    const uint32_t layout = product->GetSupportLayout();
    const int32_t spacing = product->GetSupportSpacing();
    const uint32_t guid = SupportGuid(product, wall->from.level);
    const bool atWalls = (layout & SupportLayout::kEdgeFill) && spacing != 0;
    const bool atCorners = (layout & SupportLayout::kCorners) != 0;
    if (!atWalls && !atCorners) return;

    cIWallGraph *const graph = worldsvc::GetWorldDB()->GetPartitions()->GraphForKind(kNamedWallGraph);
    cIWallEdge *start = graph->FindWall(&wall->from.x)->EdgeAtC(0);
    if (!IsSameVertex(PositionOf(start->Vertex()), wall->from)) start = start->SymC();

    SupportPositions besideWalls(*deckId, parent);
    SupportPositions corners(*deckId, parent);
    cIWallEdge *edge = start;
    do {
        cIWallEdge *const next = edge->RotOnextInvRotC();
        if (!edge->Flag()) {
            edge->SetFlag(1);
            const LayerVertex from = PositionOf(edge->Vertex());
            const LayerVertex to = PositionOf(edge->DestVertex());
            const float dx = to.x - from.x;
            const float dy = to.y - from.y;
            const float scale = 1.0f / std::sqrt(dy * dy + dx * dx);
            // Half a tile from the middle of the wall, to its right.
            besideWalls.Add(dy * scale * 0.5f + (to.x + from.x) * 0.5f, (to.y + from.y) * 0.5f - dx * scale * 0.5f,
                            wall->from.level);

            const float turn = std::fabs(edge->Angle() - next->Angle());
            if (turn > kNoTurn && turn < kFullTurn) {
                const LayerVertex nextFrom = PositionOf(next->Vertex());
                const LayerVertex nextTo = PositionOf(next->DestVertex());
                const float bothX = nextTo.x - nextFrom.x + dx;
                const float bothY = nextTo.y - nextFrom.y + dy;
                const float bothLength = std::sqrt(bothY * bothY + bothX * bothX);
                // Where a wall ends the way goes back along its other side; there is no corner.
                // (The original omits this guard, dividing by 0 and querying GetDeckFoundation off-lot, which returns none.)
                if (bothLength != 0.0f) {
                    const float bothScale = 1.0f / bothLength;
                    corners.Add(bothY * bothScale + from.x, from.y - bothX * bothScale, wall->from.level);
                }
            }
        }
        edge = next;
    } while (edge != start);

    if (atWalls) {
        const std::vector<LayerVertex> &positions = besideWalls.InOrder();
        for (size_t index = 0; index < positions.size(); index += static_cast<size_t>(spacing)) {
            PlaceSupport(&positions[index], guid, parent);
        }
    }
    if (atCorners) {
        for (const LayerVertex &position : corners.InOrder()) PlaceSupport(&position, guid, parent);
    }
}

// 0x79f337
uint32_t __cdecl SupportGuid(cITSProductDeckFoundation *product, int32_t level)
{
    const uint32_t guid = product->GetSupportObjectGuid();
    const uint32_t upperGuid = product->GetUpperSupportObjectGuid();
    return upperGuid != 0 && level > 0 ? upperGuid : guid;
}

// 0x79ee92
void __cdecl PlaceSupport(const LayerVertex *position, uint32_t guid, cTSUserToolUndoable *parent)
{
    const auto record = NewRecord<cTSUserToolUndoableObject>();
    const bool mayStand = record->CreateObject(guid) &&
                          placementrules::CanMoveObjectTo(record->mObject.Get(), &position->x, 0.0f, nullptr);
    if (mayStand) {
        const GroundCursorPos place{position->x, position->y, position->level};
        record->PlaceAt(&place, 0.0f);
    }
    KeepIf(mayStand, record, parent);
}

// 0x79e507
void __cdecl RemoveSupport(const LayerVertex *position, cTSUserToolUndoable *parent)
{
    TileCoord cell;
    worldmath::PositionToTile(&cell.x, &position->x);
    const WorldTile tile{cell.x, cell.y, cell.level};

    const auto record = NewRecord<cTSUserToolUndoableObject>();
    const int32_t count = worldsvc::GetWorldDB()->CountObjects(&tile);
    bool removed = false;
    for (int32_t index = 0; index < count && !removed; ++index) {
        auto *const object = static_cast<ifaces::cTSObject *>(worldobjects::TileObject(index, &tile, 1));
        removed = object && object->IsKind5Object() && record->PickUpObject(object);
    }
    if (removed) record->DeleteObject();
    KeepIf(removed, record, parent);
}

// ---- the ground ----

// 0x79ea72
void __cdecl LevelGround(DeckKind kind, bool diagonal, const TileCoord *from, const TileCoord *to, bool build,
                         float elevation, cTSUserToolUndoable *parent)
{
    const auto record = NewRecord<cTSUserToolUndoableFloorElevation>();
    const int32_t levels = kind == DeckKind::Pool || kind == DeckKind::Stage ? 0 : 1;
    const TileCoord low = OnLevel(*from, levels);
    const TileCoord high = OnLevel(*to, levels);
    const auto levelCorner = [&](const TileCoord &cell) {
        const WorldTile corner{cell.x, cell.y, cell.level};
        LevelCorner(&corner, kind, build, elevation, record.Get());
    };
    if (diagonal) {
        TileCoord first, last, west, east, south, north;
        wallplacement::WidenDiamond(2, &low, &high, &first, &last, &west, &east, &south, &north);
        worlditer::TileDiamondIterator diamond;
        for (diamond.Construct(&first, &last); !diamond.Done(); diamond.Next()) {
            TileCoord corner;
            diamond.Get(&corner);
            const bool isTip = IsSameTile(corner, west) || IsSameTile(corner, east) || IsSameTile(corner, south) ||
                               IsSameTile(corner, north);
            if (!isTip) levelCorner(corner);
        }
    } else {
        ForEachTile({low.x - 1, low.y - 1, low.level}, {high.x + 1, high.y + 1, high.level}, levelCorner);
    }
    UserToolBuyBuildHelpers::AddPostChild(parent, record.Get());
}

// 0x79f35e
void __cdecl LevelCorner(const WorldTile *corner, DeckKind kind, bool build, float elevation,
                         cTSUserToolUndoableFloorElevation *record)
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    if (!world->IsInsideCorners(corner)) return;
    if (corner->x <= world->GetMinX() || corner->x > world->GetMaxX()) return;
    if (corner->y <= world->GetMinY() || corner->y > world->GetMaxY()) return;

    if (!build) {
        const WorldTile below = worldmath::Above(*corner, -1);
        if (world->IsInsideCorners(&below)) elevation = world->GetElevation(&below) + world->GetWallHeight();
    }
    if (world->GetElevation(corner) == elevation && kind != DeckKind::Pool) return;

    uint32_t checks = kind == DeckKind::Pool ? kPoolCornerChecks : kCornerChecks;
    if (!build && (corner->level != 1 || IsNearDeckBelow(corner))) checks |= floorelevation::kStructures;
    if (floorelevation::CanSetElevation(corner, elevation, checks, nullptr)) MoveCorner(corner, elevation, kind, record);
}

// 0x79d9eb
void __cdecl MoveCorner(const WorldTile *corner, float elevation, DeckKind kind,
                        cTSUserToolUndoableFloorElevation *record)
{
    constexpr float kLevelsOfFoundation = 4.0f; // what stays free between the two floors, in level heights

    cIWorldDB *const world = worldsvc::GetWorldDB();
    const WorldTile below = worldmath::Above(*corner, -1);
    if (kind == DeckKind::Pool) {
        AdjustCorner(record, &below, elevation - world->GetWallHeight(), 0);
    } else {
        const float highest = elevation - world->GetLevelHeight() * kLevelsOfFoundation;
        if (world->IsInsideCorners(&below) && world->GetElevation(&below) > highest) {
            AdjustCorner(record, &below, highest, 0);
        }
    }
    record->MoveCorner(corner, elevation, true, 0);
}

// 0x79e6e7
bool __cdecl IsNearDeckBelow(const WorldTile *corner)
{
    std::set<nTSWorld::WorldCell, cTSUserToolUndoableFloorElevation::CornerLess> seen;
    worlditer::TileEdgeIterator around{0, {corner->x, corner->y, corner->level}};
    for (; around.index < 4; ++around.index) {
        worlditer::TileCoordQuadrant tile;
        around.Get(&tile);
        for (const WorldTile &tileCorner : worldmath::CornersOf({tile.x, tile.y, tile.level})) {
            const nTSWorld::WorldCell below{tileCorner.x, tileCorner.y, tileCorner.level - 1};
            if (seen.insert(below).second && worldstructure::AnyTileAtCornerHasDeckFoundation(&below.x)) return true;
        }
    }
    return false;
}

// 0x6b83c8
void AdjustCorner(cTSUserToolUndoableFloorElevation *record, const WorldTile *corner, float elevation, int32_t cost)
{
    if (record->mWorldDB->GetElevation(corner) == elevation) return;
    record->SetCorner(corner, elevation, cost);
    record->SettleWater(corner);
}

void __fastcall Adapters::AdjustCorner(cTSUserToolUndoableFloorElevation *record, void *, const WorldTile *corner,
                                       float elevation, int32_t cost)
{
    deckfoundation::AdjustCorner(record, corner, elevation, cost);
}

} // namespace deckfoundation
