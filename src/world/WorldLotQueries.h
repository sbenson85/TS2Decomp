#pragma once
// Lot, tile, wall, and awning query helpers of nTSWorld's helper module (RVAs 1.18.0.187). Built for speed (/O2).
#include "gz/cGZDBSegmentPackedFile.h" // GZServiceAllocator
#include "world/WorldTileMath.h"
#include "world/cWallGraph.h"
#include "world/cWorldDB.h"

#include <cstdint>
#include <vector>

namespace worldstructure {
struct WallSegment;
}

namespace worldlot {

// An allocator-service vector of LayerVertex points (12 bytes each; same layout as ServiceBlockVector).
using LayerVertexVector = std::vector<nTSWorld::LayerVertex, GZServiceAllocator<nTSWorld::LayerVertex>>;
static_assert(sizeof(LayerVertexVector) == 12, "LayerVertexVector layout");

// 0x7ddeb0: total architectural cost of the lot: walls/fences (plus wall coverings on both sides when
// worldcatalog::UnidentifiedQueryA holds) on non-excluded lot tiles, plus (floor pattern + deck foundation
// costs summed across quadrants) / 4.
int32_t __cdecl ComputeArchitectureValue();

// 0x7de700: true when the tile one level above is inside the lot (and has a floor when requireFloorAbove is set)
// and any corner present on both levels has elevation gap + 0.001f strictly less than the world's wall height.
bool __cdecl IsTileCeilingTooLow(const nTSWorld::WorldTile *tile, bool requireFloorAbove);

// 0x7df240: when tile is inside the lot and its floor pattern exists in the catalog, writes the pattern's
// RouteCost() to *outCost and returns true; otherwise returns false.
bool __cdecl GetTileRouteCost(const nTSWorld::WorldTile *tile, float *outCost);

// 0x7df300: true when a tile quadrant is supported (inside lot if checkInside; has floor/ground via HasFloorOrGround
// or HasAnyFloorOrGround, or has a flagged object if allowFlaggedObject; and not over a deck foundation on level - 1
// when excludeOverDeckFoundation is set).
bool __cdecl IsTileSupported(const worldmath::TileQuadrant *tile, bool checkInside, bool anyFloor, bool checkVisible,
                             bool allowFlaggedObject, bool excludeOverDeckFoundation);

// 0x7df930: true when the lot has any partition segment, or any non-excluded tile with a visible floor or
// deck foundation (kind 3 or 5).
bool __cdecl HasLotArchitecture();

// 0x7e1750 / 0x7e1d30: thin wrappers around worldcatalog::DeckFoundationHasKind for kind 1 / kind 2.
bool __cdecl IsDeckFoundationKind1(const uint32_t *key);
bool __cdecl IsDeckFoundationKind2(const uint32_t *key);

// 0x7e2340: true when any quadrant bit set in tile->quadrant has a deck foundation of kind 3 or 5.
bool __cdecl AnyQuadrantIsDeckFoundation(const worldmath::TileQuadrant *tile);

// 0x7e2c80: lot land value from inner width and depth (in tenths): round(width * 6.5f * depth / 100.0f) * 100 - 1000.
int32_t __cdecl ComputeLandValue(int32_t width, int32_t depth);

// 0x7f1fa0: true when partition graph 5 (room-dividing walls/fences) contains a wall matching segment.
bool __cdecl HasRoomDividingWall(const float *segment);

// 0x7f2880: reads tile's awning pair; if index >= 40, recomputes via ComputeAwningIndex and stores back when < 40.
uint32_t __cdecl GetOrComputeAwningIndex(const nTSWorld::WorldTile *tile, nTSWorld::cIWorldDB *world);

// 0x7f28d0: computes the awning shape index (0..39, or 0xffffffff if none) from surrounding walls and neighbor awnings.
uint32_t __cdecl ComputeAwningIndex(const nTSWorld::WorldTile *tile, nTSWorld::cIWorldDB *world);

// 0x7f2bb0: builds the 8-direction wall bitmask around tile from partition wall IDs (1 or 3).
uint32_t __cdecl ComputeAwningWallMask(const nTSWorld::WorldTile *tile, nTSWorld::cIPartitionManager *partitions);

// 0x7f29a0: queries the awning pair at tile on world, computes pole/edge vertices for its awning kind, and appends
// them to *out. Returns true when at least one vertex was appended.
bool __cdecl TileEdgeQuery(const nTSWorld::WorldTile *tile, nTSWorld::cIWorldDB *world, LayerVertexVector *out);

// 0x7f2b50: maps an awning index (< 40) to its awning shape kind and quarter-turn count; leaves outputs untouched
// when index >= 40.
void __cdecl AwningKindAndTurns(uint32_t index, int32_t *outKind, int32_t *outTurns);

// 0x7f3830 / 0x7f4120 / 0x7f4200: awning pole corner builders returning 4, 1, or 2 inset (1/16 tile) LayerVertex
// points in out.
int32_t __cdecl AwningInsetAllCorners(const int32_t *tile, const uint32_t *turns, nTSWorld::LayerVertex *out);
int32_t __cdecl AwningInsetOneCorner(const int32_t *tile, const uint32_t *turns, nTSWorld::LayerVertex *out);
int32_t __cdecl AwningInsetTwoCorners(const int32_t *tile, const uint32_t *turns, nTSWorld::LayerVertex *out);

// 0x7f2df0: true when tile has an awning whose shape kind is 7.
bool __cdecl TileHasAwningKind7(const nTSWorld::WorldTile *tile, nTSWorld::cIWorldDB *world);
// 0x7f2e40: true when tile has an awning and has 2 adjacent kind-8 awnings (via CountAdjacentKind8Awnings).
bool __cdecl TileHasTwoAdjacentKind8Awnings(const nTSWorld::WorldTile *tile, nTSWorld::cIWorldDB *world);
// 0x7f2ea0: counts how many of the two side-adjacent tiles (turns+2, turns+4 mod 8) have a kind-8 awning.
int32_t __cdecl CountAdjacentKind8Awnings(const int32_t *tile, const uint32_t *turns, nTSWorld::cIWorldDB *world);
// 0x7f2f50: awning kind-9 pole builder; checks the opposite wall and returns 0 if blocked, else 2 inset points.
__declspec(noinline) int32_t __cdecl AwningEdgeCase9(const int32_t *tile, const uint32_t *turns,
                                                     nTSWorld::cIWorldDB *world, nTSWorld::LayerVertex *out);
// 0x7f3340: awning kind-8 pole builder; resolves shared poles with adjacent kind-7/8 awnings and returns 0..3 points.
__declspec(noinline) int32_t __cdecl AwningEdgeCase8(const int32_t *tile, const uint32_t *turns,
                                                     nTSWorld::LayerVertex *out);
// 0x7f3950: awning kind-5 pole builder; builds 2 candidate corners and 3 wall segments and delegates to 0x7f4300.
__declspec(noinline) int32_t __cdecl AwningEdgeCase5(const int32_t *tile, const uint32_t *turns,
                                                     nTSWorld::LayerVertex *out);
// 0x7f4300: filters kind-5 candidate poles against 3 wall segments and neighboring kind-5 awnings (returns 0..2).
int32_t __cdecl FilterAwningCase5Corners(const int32_t *tile, const uint8_t *dirs,
                                         const worldstructure::WallSegment *segments, nTSWorld::cIWorldDB *world,
                                         nTSWorld::LayerVertex *out);

// 0x7dd770: true when the room of tile (cIPartitionManager::GetRoomAtTile, kind 2, exact) is in rooms.
bool __cdecl TileRoomIsListed(const worldmath::TileQuadrant *tile, const std::vector<int32_t> *rooms);
// 0x7ddcf0: TileRoomIsListed for the whole tile (all four quadrants) holding position.
bool __cdecl PositionRoomIsListed(const float *position, const std::vector<int32_t> *rooms);

// 0x7decd0: the room (of roomKind) at the centre of room's first tile (of tileKind) when that tile is inside the
// lot; -1 when room is -1 or the tile is outside. Callers read the low 16 bits.
__declspec(noinline) int16_t __cdecl RoomAtFirstTileCentre(int16_t room, int32_t tileKind, int32_t roomKind);

// 0x7df140: when tile is inside the lot and its floor pattern exists in the catalog, writes the pattern's
// SortKey() * ScoreScale() to *outScaled and its ScoreBase() to *outBase and returns true; otherwise false.
bool __cdecl GetTileFloorScore(const nTSWorld::WorldTile *tile, float *outScaled, float *outBase);

// 0x7df630 / 0x7df740 / 0x7df850: true when any quadrant set in tile->quadrant has a deck foundation of kind 1 /
// kind 2 / kind 4. The kind-4 test (0x7df850) asks for the whole tile's foundation at each set quadrant.
bool __cdecl AnyQuadrantIsDeckFoundationKind1(const worldmath::TileQuadrant *tile);
bool __cdecl AnyQuadrantIsDeckFoundationKind2(const worldmath::TileQuadrant *tile);
bool __cdecl AnyQuadrantIsDeckFoundationKind4(const worldmath::TileQuadrant *tile);

// 0x7e0f70: the world's minimum grade (cIWorldDB::GetMinGrade), or 4 when there is no world.
int32_t __cdecl MinGradeOrDefault();

// 0x7e3f70: picks a random room on any level (kind 2) and a random tile of it; when that tile is a deck
// foundation, writes the ground-level centre of the tile one level up, lowered by 0.25, to out and returns true.
__declspec(noinline) bool __cdecl RandomDeckPoint(float *out);

} // namespace worldlot
