// Lot, tile, wall, and awning query helpers of nTSWorld's helper module (src/world/WorldLotQueries.h). Built for speed (/O2).
#include "world/WorldLotQueries.h"

#include "rz/Singleton_20ddfb.h"
#include "ts/cITSCatalogProduct.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSCatalog.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldIterators.h"
#include "world/WorldService.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileRects.h"
#include "world/cPartitionManager.h"

#include <bit>
#include <cstdlib>
#include <cmath>
#include <cstring>

namespace worldlot {

namespace {

constexpr float kAwningCornerInset = 0.0625f;
constexpr float kCeilingClearanceEpsilon = 0.001f;
constexpr uint32_t kAwningTableSize = 40;
constexpr int32_t kPartitionGraphRoomKind1 = 5;
constexpr int8_t kAllQuadrantsMask = 0x0f;

// Read-only lookup tables at 0xe03a50 and 0xe03af0 (.rdata, referenced only by 0x7f2b50).
constexpr int32_t kAwningKinds[kAwningTableSize] = {
    0, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 6, 6,
    7, 7, 7, 7, 8, 8, 8, 8, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9,
};
constexpr int32_t kAwningTurns[kAwningTableSize] = {
    0, 0, 0, 2, 4, 6, 0, 2, 4, 6, 0, 2, 4, 6, 0, 2, 4, 6, 0, 6,
    0, 2, 4, 6, 0, 2, 4, 6, 0, 2, 4, 6, 0, 2, 4, 6, 0, 2, 4, 6,
};

void WriteInsetCorner(nTSWorld::LayerVertex *out, const int32_t *tile, uint32_t corner)
{
    float pos[3];
    worldmath::CornerPosition(pos, tile, static_cast<int32_t>(corner));
    std::memcpy(out, pos, sizeof(pos));
    switch (corner) {
    case 1:
        out->x += kAwningCornerInset;
        out->y -= kAwningCornerInset;
        break;
    case 3:
        out->x += kAwningCornerInset;
        out->y += kAwningCornerInset;
        break;
    case 5:
        out->x -= kAwningCornerInset;
        out->y += kAwningCornerInset;
        break;
    case 7:
        out->x -= kAwningCornerInset;
        out->y -= kAwningCornerInset;
        break;
    default:
        break;
    }
}

} // namespace

int32_t __cdecl ComputeArchitectureValue()
{
    // ORIGINAL-BUG: 0x7ddeb0 dereferences CachedWorldDB(), GetPartitions(), TSGlobals(), and GetCatalog() unchecked.
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    nTSWorld::cIPartitionManager *const partitions = world->GetPartitions();
    (void)world->GetMinLevel(); // called by 0x7ddf2c, result unused
    cITSCatalog *const catalog = TSGlobals()->GetCatalog();

    int32_t wallTotal = 0;
    const uint32_t fenceCount = partitions->FenceCount();
    const uint32_t segmentCount = partitions->SegmentCount();
    const uint32_t wallCount = segmentCount - fenceCount;

    for (uint32_t i = 0; i < segmentCount; ++i) {
        const worldstructure::WallSegment seg = partitions->GetSegment(i);
        worldmath::TileQuadrant q1{};
        worldmath::TileQuadrant q2{};
        worldrect::SegmentToQuadrants(&q1, &seg.from.x);
        worldrect::ReversedSegmentToQuadrants(&q2, &seg.from.x);
        const nTSWorld::WorldTile t1 = {q1.x, q1.y, q1.level, 0, {}};
        const nTSWorld::WorldTile t2 = {q2.x, q2.y, q2.level, 0, {}};
        const bool onLot = (world->IsInside(&t1) && !world->GetByteTile(&t1)) ||
                           (world->IsInside(&t2) && !world->GetByteTile(&t2));
        if (!onLot) continue;

        const uint32_t wallId = partitions->GetWallId(&seg);
        if (wallId == 0) continue;

        if (auto *const wallPart = static_cast<cIWallPartProduct *>(catalog->FindWallPartByKey(wallId))) {
            wallTotal += static_cast<cIProductMaterial *>(wallPart)->SortKey();
        }
        if (worldcatalog::UnidentifiedQueryA(&wallId) != 0) {
            const worldstructure::WallSegment reversed = {seg.to, seg.from};
            const nTSWorld::WorldName sideA =
                (i < wallCount) ? partitions->GetWallRecord(&seg) : partitions->GetFenceRecord(&seg);
            const nTSWorld::WorldName sideB =
                (i < wallCount) ? partitions->GetWallRecord(&reversed) : partitions->GetFenceRecord(&reversed);
            if (auto *const patA = static_cast<cIPatternProduct *>(catalog->FindPattern(0, sideA.text, true))) {
                wallTotal += static_cast<cIProductMaterial *>(patA)->SortKey();
            }
            if (auto *const patB = static_cast<cIPatternProduct *>(catalog->FindPattern(0, sideB.text, true))) {
                wallTotal += static_cast<cIProductMaterial *>(patB)->SortKey();
            }
        }
    }

    int32_t quarterTotal = 0;
    worlditer::TileBoxIterator it;
    it.ConstructAllQuadrants(world);
    for (; !it.Done(); it.NextQuadrant()) {
        worlditer::TileCoordQuadrant quad{};
        it.GetQuadrant(&quad);
        const nTSWorld::WorldTile tile = {quad.x, quad.y, quad.level, static_cast<int8_t>(quad.quadrant), {}};
        if (world->GetByteTile(&tile)) continue;

        if (world->HasFloor(&tile, static_cast<int8_t>(quad.quadrant), true)) {
            const nTSWorld::WorldName floorName = world->GetFloorPatternName(&tile);
            if (auto *const pat = static_cast<cIPatternProduct *>(catalog->FindPattern(1, floorName.text, true))) {
                quarterTotal += static_cast<cIProductMaterial *>(pat)->SortKey();
            }
        }
        const uint32_t deckId = world->GetDeckFoundation(&tile);
        if (IsDeckFoundationKind1(&deckId) || IsDeckFoundationKind2(&deckId) ||
            worldcatalog::IsDeckFoundation(&deckId)) {
            if (auto *const deck = static_cast<cIDeckFoundationProduct *>(catalog->FindDeckFoundationByKey(deckId))) {
                quarterTotal += static_cast<cIProductMaterial *>(deck)->SortKey();
            }
        }
    }

    return quarterTotal / 4 + wallTotal;
}

bool __cdecl IsTileCeilingTooLow(const nTSWorld::WorldTile *tile, bool requireFloorAbove)
{
    // ORIGINAL-BUG: 0x7de700 dereferences CachedWorldDB() unchecked.
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    const float wallHeight = world->GetWallHeight();
    const nTSWorld::WorldTile above = {tile->x, tile->y, tile->level + 1, tile->segments, {}};
    if (!world->IsInside(&above)) return false;
    if (requireFloorAbove && !world->HasFloor(&above, above.segments, true)) return false;

    worlditer::TileCornerIterator it;
    worldmath::KindedTile init;
    init.Set(&tile->x);
    it.index = init.kind;
    it.tile = {init.tile[0], init.tile[1], init.tile[2]};
    for (; !it.Done(); ++it.index) {
        worlditer::TileCoord cornerCoord{};
        it.Get(&cornerCoord);
        const nTSWorld::WorldTile corner = {cornerCoord.x, cornerCoord.y, cornerCoord.level, 0, {}};
        const nTSWorld::WorldTile cornerAbove = {cornerCoord.x, cornerCoord.y, cornerCoord.level + 1, 0, {}};
        if (world->IsInsideCorners(&corner) && world->IsInsideCorners(&cornerAbove)) {
            const float low = world->GetElevation(&corner);
            const float high = world->GetElevation(&cornerAbove);
            // Use a double intermediate to match the original x87 fsub/fadd/fstp rounding precision.
            const float clearance = static_cast<float>(
                (static_cast<double>(high) - static_cast<double>(low)) + static_cast<double>(kCeilingClearanceEpsilon));
            if (wallHeight > clearance) return true;
        }
    }
    return false;
}

bool __cdecl GetTileRouteCost(const nTSWorld::WorldTile *tile, float *outCost)
{
    // ORIGINAL-BUG: 0x7df240 dereferences CachedWorldDB() and TSGlobals() unchecked.
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    if (!world->IsInside(tile)) return false;

    const nTSWorld::WorldName name = world->GetFloorPatternName(tile);
    cITSCatalog *const catalog = TSGlobals()->GetCatalog();
    if (!catalog) return false;

    auto *const pattern = static_cast<cIPatternProduct *>(catalog->FindPattern(1, name.text, true));
    if (!pattern) return false;

    *outCost = pattern->RouteCost();
    return true;
}

bool __cdecl IsTileSupported(const worldmath::TileQuadrant *tile, bool checkInside, bool anyFloor, bool checkVisible,
                             bool allowFlaggedObject, bool excludeOverDeckFoundation)
{
    // ORIGINAL-BUG: 0x7df300 dereferences CachedWorldDB() unchecked.
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    const nTSWorld::WorldTile worldTile = {tile->x, tile->y, tile->level, static_cast<int8_t>(tile->quadrant), {}};
    if (checkInside && !world->IsInside(&worldTile)) return false;

    const bool hasFloor = anyFloor ? world->HasAnyFloorOrGround(&worldTile, worldTile.segments, checkVisible)
                                   : world->HasFloorOrGround(&worldTile, worldTile.segments, checkVisible);
    if (!hasFloor) {
        if (!allowFlaggedObject) return false;
        if (!worldheights::TileHasFlaggedObject(&worldTile)) return false;
    }

    if (excludeOverDeckFoundation) {
        const worldmath::TileQuadrant below = {tile->x, tile->y, tile->level - 1, tile->quadrant};
        if (AnyQuadrantIsDeckFoundation(&below)) return false;
    }
    return true;
}

bool __cdecl HasLotArchitecture()
{
    // ORIGINAL-BUG: 0x7df930 dereferences CachedWorldDB() and GetPartitions() unchecked.
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    if (world->GetPartitions()->SegmentCount() != 0) return true;

    worlditer::TileBoxIterator it;
    it.ConstructAll(world);
    for (; !it.Done(); it.Next()) {
        worlditer::TileCoord coord{};
        it.Get(&coord);
        const nTSWorld::WorldTile tile = {coord.x, coord.y, coord.level, 0, {}};
        if (world->GetByteTile(&tile)) continue;
        if (world->HasAnyFloor(&tile, kAllQuadrantsMask, true)) return true;

        const worldmath::TileQuadrant quad = {coord.x, coord.y, coord.level, static_cast<uint8_t>(kAllQuadrantsMask)};
        if (worldheights::IsDeckFoundationTile(&quad)) return true;
    }
    return false;
}

bool __cdecl IsDeckFoundationKind1(const uint32_t *key)
{
    return worldcatalog::DeckFoundationHasKind(key, 1);
}

bool __cdecl IsDeckFoundationKind2(const uint32_t *key)
{
    return worldcatalog::DeckFoundationHasKind(key, 2);
}

bool __cdecl AnyQuadrantIsDeckFoundation(const worldmath::TileQuadrant *tile)
{
    // ORIGINAL-BUG: 0x7e2340 dereferences CachedWorldDB() unchecked.
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    nTSWorld::WorldTile probe = {tile->x, tile->y, tile->level, static_cast<int8_t>(tile->quadrant), {}};
    for (int i = 0; i < 4; ++i) {
        const uint8_t bit = static_cast<uint8_t>(1u << i);
        if ((tile->quadrant & bit) != 0) {
            probe.segments = static_cast<int8_t>(bit);
            const uint32_t deckId = world->GetDeckFoundation(&probe);
            if (worldcatalog::IsDeckFoundation(&deckId)) return true;
        }
    }
    return false;
}

int32_t __cdecl ComputeLandValue(int32_t width, int32_t depth)
{
    // Keep the exact IEEE-754 1.5 * 2^23 (0x4b400000) round-to-nearest-even bit-trick used by 0x7e2c80 so half-way
    // tie-breaking matches bit-for-bit: (0x4b400000 * 100 + 1000) mod 2^32 == 0x650003e8.
    constexpr float kRoundBias = 12582912.0f;
    const float scaled = static_cast<float>(width) * 6.5f * static_cast<float>(depth) / 100.0f;
    const uint32_t roundedBits = std::bit_cast<uint32_t>(scaled + kRoundBias);
    return static_cast<int32_t>(roundedBits * 100u - 0x650003e8u);
}

bool __cdecl HasRoomDividingWall(const float *segment)
{
    // ORIGINAL-BUG: 0x7f1fa0 dereferences CachedWorldDB() and GetPartitions() unchecked.
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    nTSWorld::cIWallGraph *const graph = world->GetPartitions()->GraphForKind(kPartitionGraphRoomKind1);
    if (!graph) return false;
    return graph->FindWall(segment) != nullptr;
}

bool __cdecl TileEdgeQuery(const nTSWorld::WorldTile *tile, nTSWorld::cIWorldDB *world, LayerVertexVector *out)
{
    // ORIGINAL-BUG: 0x7f29a0 dereferences world unchecked, and leaves kind/turns uninitialized if pair.second >= 40;
    // zero-initializing kind/turns here is deliberate for that unreachable case.
    const nTSWorld::WorldPair pair = world->GetAwningPair(tile);
    if (pair.first == 0xffffffffu) return false;

    int32_t kind = 0;
    int32_t turnsSigned = 0;
    AwningKindAndTurns(pair.second, &kind, &turnsSigned);
    const uint32_t turns = static_cast<uint32_t>(turnsSigned);

    nTSWorld::LayerVertex points[4] = {};
    int32_t count = 0;
    switch (kind) {
    case 1:
    case 7:
        count = AwningInsetAllCorners(&tile->x, &turns, points);
        break;
    case 2:
        count = AwningInsetOneCorner(&tile->x, &turns, points);
        break;
    case 4:
        count = AwningInsetTwoCorners(&tile->x, &turns, points);
        break;
    case 5:
        count = AwningEdgeCase5(&tile->x, &turns, points);
        break;
    case 8:
        count = AwningEdgeCase8(&tile->x, &turns, points);
        break;
    case 9:
        count = AwningEdgeCase9(&tile->x, &turns, world, points);
        break;
    default:
        return false;
    }

    if (count == 0) return false;
    for (int32_t i = 0; i < count; ++i) {
        out->push_back(points[i]);
    }
    return true;
}

void __cdecl AwningKindAndTurns(uint32_t index, int32_t *outKind, int32_t *outTurns)
{
    if (index < kAwningTableSize) {
        *outKind = kAwningKinds[index];
        *outTurns = kAwningTurns[index];
    }
}

int32_t __cdecl AwningInsetAllCorners(const int32_t *tile, const uint32_t * /*turns*/, nTSWorld::LayerVertex *out)
{
    WriteInsetCorner(&out[0], tile, 1);
    WriteInsetCorner(&out[1], tile, 3);
    WriteInsetCorner(&out[2], tile, 5);
    WriteInsetCorner(&out[3], tile, 7);
    return 4;
}

int32_t __cdecl AwningInsetOneCorner(const int32_t *tile, const uint32_t *turns, nTSWorld::LayerVertex *out)
{
    const uint32_t corner = (*turns + 1u) & 7u;
    WriteInsetCorner(&out[0], tile, corner);
    return 1;
}

int32_t __cdecl AwningInsetTwoCorners(const int32_t *tile, const uint32_t *turns, nTSWorld::LayerVertex *out)
{
    constexpr uint32_t kOffsets[2] = {1u, 7u};
    for (int i = 0; i < 2; ++i) {
        const uint32_t corner = (*turns + kOffsets[i]) & 7u;
        WriteInsetCorner(&out[i], tile, corner);
    }
    return 2;
}

// 0x7f2bb0: builds the 8-direction wall bitmask around tile from partition wall IDs (1 or 3).
uint32_t __cdecl ComputeAwningWallMask(const nTSWorld::WorldTile *tile, nTSWorld::cIPartitionManager *partitions)
{
    static constexpr uint32_t kDirMasks[8] = {
        0x00000004u, 0x00000040u, 0x00000400u, 0x00004000u,
        0x00040000u, 0x00400000u, 0x04000000u, 0x40000000u,
    };
    static constexpr int32_t kCardinalSegs[4][4] = {
        {0, 0, 0, 1},
        {0, 0, 1, 0},
        {1, 0, 1, 1},
        {1, 1, 0, 1},
    };
    static constexpr int32_t kDiagSegs[4][8] = {
        {0, 0, -1, 0, 0, 0, 0, -1},
        {1, 0, 2, 0, 1, 0, 1, -1},
        {1, 1, 2, 1, 1, 1, 1, 2},
        {0, 1, -1, 1, 0, 1, 0, 2},
    };

    auto hasWall = [&](int32_t dx0, int32_t dy0, int32_t dx1, int32_t dy1) -> bool {
        worldstructure::WallSegment seg{
            {static_cast<float>(tile->x + dx0), static_cast<float>(tile->y + dy0), tile->level},
            {static_cast<float>(tile->x + dx1), static_cast<float>(tile->y + dy1), tile->level},
        };
        const uint32_t id = partitions->GetWallId(&seg);
        return id == 1u || id == 3u;
    };

    uint32_t mask = 0;
    for (int i = 0; i < 4; ++i) {
        if (hasWall(kCardinalSegs[i][0], kCardinalSegs[i][1], kCardinalSegs[i][2], kCardinalSegs[i][3])) {
            mask |= kDirMasks[2 * i];
        }
    }

    for (uint32_t k = 0; k < 4; ++k) {
        const bool hasA = (mask & kDirMasks[2 * k]) != 0;
        const bool hasB = (mask & kDirMasks[(2 * k + 2) & 7]) != 0;
        if (hasA && hasB) {
            mask |= kDirMasks[2 * k + 1];
            continue;
        }
        const bool checkA = (k & 1) ? hasB : hasA;
        const bool checkB = (k & 1) ? hasA : hasB;
        const bool wall1 = hasWall(kDiagSegs[k][0], kDiagSegs[k][1], kDiagSegs[k][2], kDiagSegs[k][3]);
        if (wall1 && checkB) {
            mask |= kDirMasks[2 * k + 1];
            continue;
        }
        const bool wall2 = hasWall(kDiagSegs[k][4], kDiagSegs[k][5], kDiagSegs[k][6], kDiagSegs[k][7]);
        if ((wall2 && checkA) || (wall1 && wall2)) {
            mask |= kDirMasks[2 * k + 1];
        }
    }
    return mask;
}

// 0x7f28d0: computes the awning shape index (0..39, or 0xffffffff if none) from surrounding walls and neighbor awnings.
uint32_t __cdecl ComputeAwningIndex(const nTSWorld::WorldTile *tile, nTSWorld::cIWorldDB *world)
{
    static constexpr int32_t kNeighborOffsets[8][2] = {
        {-1, 1}, {0, 1}, {1, 1}, {1, 0}, {1, -1}, {0, -1}, {-1, -1}, {-1, 0},
    };
    static constexpr uint32_t kDirMasks[8] = {
        0x00000004u, 0x00000040u, 0x00000400u, 0x00004000u,
        0x00040000u, 0x00400000u, 0x04000000u, 0x40000000u,
    };
    static constexpr uint32_t kPatterns[40] = {
        0x66666666u, 0x12121212u, 0x12666662u, 0x66666212u, 0x66621266u, 0x62126666u, 0x71766666u, 0x76666671u,
        0x66667176u, 0x66717666u, 0x12126662u, 0x12666212u, 0x66621212u, 0x62121266u, 0x31766671u, 0x76667131u,
        0x66713176u, 0x71317666u, 0x76717671u, 0x71767176u, 0x12123132u, 0x12313212u, 0x31321212u, 0x32121231u,
        0x31313212u, 0x31321231u, 0x32123131u, 0x12313132u, 0x31312221u, 0x31222131u, 0x22213131u, 0x21313122u,
        0x31316661u, 0x31666131u, 0x66613131u, 0x61313166u, 0x31317671u, 0x31767131u, 0x76713131u, 0x71313176u,
    };

    uint32_t mask = ComputeAwningWallMask(tile, world->GetPartitions());
    int shift = 32;
    for (int i = 0; i < 8; ++i) {
        shift -= 4;
        nTSWorld::WorldTile neighbor{tile->x + kNeighborOffsets[i][0], tile->y + kNeighborOffsets[i][1], tile->level, 0, {}};
        const uint32_t awning = world->GetAwning(&neighbor);
        uint32_t bitOffset;
        if (awning != 0xffffffffu) {
            bitOffset = 1u;
        } else {
            bitOffset = ((mask & kDirMasks[7 - i]) != 0) ? 2u : 0u;
        }
        mask |= (1u << (bitOffset + static_cast<uint32_t>(shift)));
    }

    for (uint32_t idx = 0; idx < 40u; ++idx) {
        if ((kPatterns[idx] & mask) == mask) return idx;
    }
    return 0xffffffffu;
}

// 0x7f2880: reads tile's awning pair; if index >= 40, recomputes via ComputeAwningIndex and stores back when < 40.
uint32_t __cdecl GetOrComputeAwningIndex(const nTSWorld::WorldTile *tile, nTSWorld::cIWorldDB *world)
{
    nTSWorld::WorldPair pair = world->GetAwningPair(tile);
    if (pair.second >= 40u) {
        pair.second = ComputeAwningIndex(tile, world);
        if (pair.second < 40u) {
            const nTSWorld::AwningTile updated{pair.first, pair.second};
            world->SetAwningPair(&updated, tile);
        }
    }
    return pair.second;
}

namespace {

bool IsSolidAwningWall(nTSWorld::cIPartitionManager *partitions, const worldstructure::WallSegment &seg)
{
    const uint32_t id = partitions->GetWallId(&seg);
    return id == 1u || id == 3u;
}

nTSWorld::LayerVertex CornerVertex(const int32_t *tile, int32_t corner)
{
    float pos[3];
    worldmath::CornerPosition(pos, tile, corner);
    nTSWorld::LayerVertex pt{};
    std::memcpy(&pt, pos, sizeof(pt));
    return pt;
}

void CopyCornerVertex(nTSWorld::LayerVertex *out, const int32_t *tile, int32_t corner)
{
    float pos[3];
    worldmath::CornerPosition(pos, tile, corner);
    std::memcpy(out, pos, sizeof(pos));
}

} // namespace

// 0x7f2df0: true when tile has an awning whose shape kind is 7.
bool __cdecl TileHasAwningKind7(const nTSWorld::WorldTile *tile, nTSWorld::cIWorldDB *world)
{
    const nTSWorld::WorldPair pair = world->GetAwningPair(tile);
    if (pair.first == 0xffffffffu) return false;
    int32_t kind = 0;
    int32_t turns = 0;
    AwningKindAndTurns(pair.second, &kind, &turns);
    return kind == 7;
}

// 0x7f2ea0: counts how many of the two side-adjacent tiles (turns+2, turns+4 mod 8) have a kind-8 awning.
int32_t __cdecl CountAdjacentKind8Awnings(const int32_t *tile, const uint32_t *turns, nTSWorld::cIWorldDB *world)
{
    int32_t count = 0;
    for (uint32_t offset = 0; offset < 4u; offset += 2u) {
        uint32_t compass = (*turns + 2u + offset) & 7u;
        const uint8_t dir = worldmath::CompassToQuadrant(&compass);
        int32_t neighbor[3];
        worldmath::NeighbourTile(neighbor, tile, dir);
        const nTSWorld::WorldPair pair = world->GetAwningPair(reinterpret_cast<const nTSWorld::WorldTile *>(neighbor));
        if (pair.first != 0xffffffffu) {
            int32_t kind = 0;
            int32_t neighborTurns = 0;
            AwningKindAndTurns(pair.second, &kind, &neighborTurns);
            if (kind == 8) ++count;
        }
    }
    return count;
}

// 0x7f2e40: true when tile has an awning and has 2 adjacent kind-8 awnings.
bool __cdecl TileHasTwoAdjacentKind8Awnings(const nTSWorld::WorldTile *tile, nTSWorld::cIWorldDB *world)
{
    const nTSWorld::WorldPair pair = world->GetAwningPair(tile);
    if (pair.first == 0xffffffffu) return false;
    int32_t kind = 0;
    int32_t turns = 0;
    AwningKindAndTurns(pair.second, &kind, &turns);
    const uint32_t uTurns = static_cast<uint32_t>(turns);
    return CountAdjacentKind8Awnings(&tile->x, &uTurns, world) == 2;
}

// 0x7f2f50: awning kind-9 pole builder; checks the opposite wall and returns 0 if blocked, else 2 inset points.
int32_t __cdecl AwningEdgeCase9(const int32_t *tile, const uint32_t *turns, nTSWorld::cIWorldDB *world,
                                nTSWorld::LayerVertex *out)
{
    constexpr float kOppositeInset = 0.9375f;
    nTSWorld::cIPartitionManager *const partitions = world->GetPartitions();

    auto testEdge = [&](int32_t cornerA, int32_t cornerB) -> bool {
        CopyCornerVertex(&out[0], tile, cornerA);
        CopyCornerVertex(&out[1], tile, cornerB);
        worldstructure::WallSegment seg{out[0], out[1]};
        return IsSolidAwningWall(partitions, seg);
    };

    switch (*turns) {
    case 0:
        if (testEdge(3, 5)) return 0;
        out[0].x += kAwningCornerInset;
        out[0].y += kOppositeInset;
        out[1].x -= kAwningCornerInset;
        out[1].y += kOppositeInset;
        return 2;
    case 2:
        if (testEdge(7, 5)) return 0;
        out[0].x -= kOppositeInset;
        out[0].y -= kAwningCornerInset;
        out[1].x -= kOppositeInset;
        out[1].y += kAwningCornerInset;
        return 2;
    case 4:
        if (testEdge(1, 7)) return 0;
        out[0].x += kAwningCornerInset;
        out[0].y -= kOppositeInset;
        out[1].x -= kAwningCornerInset;
        out[1].y -= kOppositeInset;
        return 2;
    case 6:
        if (testEdge(1, 3)) return 0;
        out[0].x += kOppositeInset;
        out[0].y -= kAwningCornerInset;
        out[1].x += kOppositeInset;
        out[1].y += kAwningCornerInset;
        return 2;
    default:
        return 2;
    }
}

// 0x7f3340: awning kind-8 pole builder; resolves shared poles with adjacent kind-7/8 awnings and returns 0..3 points.
int32_t __cdecl AwningEdgeCase8(const int32_t *tile, const uint32_t *turns, nTSWorld::LayerVertex *out)
{
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    std::vector<bool> active(3, true);
    const int32_t selfAdj = CountAdjacentKind8Awnings(tile, turns, world);

    for (uint32_t offset = 0; offset < 4u; offset += 2u) {
        uint32_t compass = (*turns + 2u + offset) & 7u;
        const uint8_t dir = worldmath::CompassToQuadrant(&compass);
        int32_t neighbor[3];
        worldmath::NeighbourTile(neighbor, tile, dir);
        const nTSWorld::WorldPair pair = world->GetAwningPair(reinterpret_cast<const nTSWorld::WorldTile *>(neighbor));
        int32_t kind = 0;
        int32_t neighborTurns = 0;
        AwningKindAndTurns(pair.second, &kind, &neighborTurns);

        const uint32_t bitA = ((((compass + 7u) & 7u) - *turns + 7u) & 7u) >> 1;
        const uint32_t bitB = ((((compass + 9u) & 7u) - *turns + 7u) & 7u) >> 1;
        if (kind == 7) {
            active[bitA] = active[bitB] = false;
        } else if (kind == 8) {
            const uint32_t uNeighborTurns = static_cast<uint32_t>(neighborTurns);
            const int32_t neighborAdj = CountAdjacentKind8Awnings(neighbor, &uNeighborTurns, world);
            if (neighborAdj == 2) {
                if (selfAdj != 2 || uNeighborTurns < *turns) {
                    active[bitA] = active[bitB] = false;
                }
            } else if (selfAdj != 2 && uNeighborTurns < *turns) {
                active[bitA] = active[bitB] = false;
            }
        }
    }

    int32_t count = 0;
    for (uint32_t i = 0; i < 3u; ++i) {
        if (!active[i]) continue;
        const uint32_t corner = (*turns + 1u + i * 2u) & 7u;
        CopyCornerVertex(&out[count], tile, static_cast<int32_t>(corner));
        nTSWorld::WorldTile diag{tile[0], tile[1], tile[2], 0, {}};
        switch (corner) {
        case 1:
            diag.x -= 1;
            diag.y += 1;
            if (!TileHasAwningKind7(&diag, world) && !TileHasTwoAdjacentKind8Awnings(&diag, world)) {
                out[count].x += kAwningCornerInset;
                out[count].y -= kAwningCornerInset;
                ++count;
            }
            break;
        case 3:
            diag.x -= 1;
            diag.y -= 1;
            if (!TileHasAwningKind7(&diag, world)) {
                out[count].x += kAwningCornerInset;
                out[count].y += kAwningCornerInset;
                ++count;
            }
            break;
        case 5:
            diag.x += 1;
            diag.y -= 1;
            if (!TileHasAwningKind7(&diag, world)) {
                out[count].x -= kAwningCornerInset;
                out[count].y += kAwningCornerInset;
                ++count;
            }
            break;
        case 7:
            diag.x += 1;
            diag.y += 1;
            if (!TileHasAwningKind7(&diag, world) && !TileHasTwoAdjacentKind8Awnings(&diag, world)) {
                out[count].x -= kAwningCornerInset;
                out[count].y -= kAwningCornerInset;
                ++count;
            }
            break;
        default:
            ++count;
            break;
        }
    }
    return count;
}

// 0x7f4300: filters kind-5 candidate poles against 3 wall segments and neighboring kind-5 awnings (returns 0..2).
int32_t __cdecl FilterAwningCase5Corners(const int32_t *tile, const uint8_t *dirs,
                                         const worldstructure::WallSegment *segments, nTSWorld::cIWorldDB *world,
                                         nTSWorld::LayerVertex *out)
{
    nTSWorld::cIPartitionManager *const partitions = world->GetPartitions();
    int32_t neighbors[4][3];
    worldmath::NeighbourTile(neighbors[0], tile, dirs[0]);
    worldmath::NeighbourTile(neighbors[1], tile, dirs[1]);
    worldmath::NeighbourTile(neighbors[2], neighbors[0], dirs[0]);
    worldmath::NeighbourTile(neighbors[3], neighbors[1], dirs[1]);

    uint32_t awningIds[4];
    for (int i = 0; i < 4; ++i) {
        awningIds[i] = world->GetAwningPair(reinterpret_cast<const nTSWorld::WorldTile *>(neighbors[i])).second;
    }

    int32_t kinds[4] = {};
    int32_t unusedTurns = 0;
    for (int i = 0; i < 4; ++i) {
        AwningKindAndTurns(awningIds[i], &kinds[i], &unusedTurns);
    }

    const bool wall0 = IsSolidAwningWall(partitions, segments[0]);
    const bool wall1 = IsSolidAwningWall(partitions, segments[1]);
    const bool wall2 = IsSolidAwningWall(partitions, segments[2]);
    if (wall0 || wall1 || wall2) return 0;

    int32_t count;
    if (kinds[0] == 5 || kinds[2] == 5) {
        count = 0;
        const nTSWorld::LayerVertex tmp = out[0];
        out[0] = out[1];
        out[1] = tmp;
    } else {
        count = 1;
    }

    if (kinds[1] != 5 && kinds[3] != 5) {
        ++count;
    }

    if (count == 0) {
        if (kinds[0] != 5 && (kinds[1] == 5 || dirs[0] == 1u || dirs[0] == 4u)) {
            const nTSWorld::LayerVertex tmp = out[0];
            out[0] = out[1];
            out[1] = tmp;
        }
        count = 1;
    }
    return count;
}

// 0x7f3950: awning kind-5 pole builder; builds 2 candidate corners and 3 wall segments and delegates to 0x7f4300.
int32_t __cdecl AwningEdgeCase5(const int32_t *tile, const uint32_t *turns, nTSWorld::LayerVertex *out)
{
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    uint8_t dirs[2] = {};
    worldstructure::WallSegment segments[3] = {};

    switch (*turns) {
    case 0: {
        CopyCornerVertex(&out[0], tile, 3);
        out[0].x += kAwningCornerInset;
        out[0].y -= kAwningCornerInset;
        CopyCornerVertex(&out[1], tile, 7);
        out[1].x += kAwningCornerInset;
        out[1].y -= kAwningCornerInset;
        dirs[0] = 8u;
        dirs[1] = 4u;
        const nTSWorld::LayerVertex c5 = CornerVertex(tile, 5);
        const nTSWorld::LayerVertex c3 = CornerVertex(tile, 3);
        segments[0] = {c3, c5};
        const nTSWorld::LayerVertex c7 = CornerVertex(tile, 7);
        const nTSWorld::LayerVertex c5b = CornerVertex(tile, 5);
        segments[1] = {c5b, c7};
        segments[2] = {c5, {c5.x + 1.0f, c5.y, tile[2]}};
        break;
    }
    case 2: {
        CopyCornerVertex(&out[0], tile, 5);
        out[0].x += kAwningCornerInset;
        out[0].y += kAwningCornerInset;
        CopyCornerVertex(&out[1], tile, 1);
        out[1].x += kAwningCornerInset;
        out[1].y += kAwningCornerInset;
        dirs[0] = 4u;
        dirs[1] = 2u;
        const nTSWorld::LayerVertex c7 = CornerVertex(tile, 7);
        const nTSWorld::LayerVertex c5 = CornerVertex(tile, 5);
        segments[0] = {c5, c7};
        const nTSWorld::LayerVertex c1 = CornerVertex(tile, 1);
        const nTSWorld::LayerVertex c7b = CornerVertex(tile, 7);
        segments[1] = {c7b, c1};
        segments[2] = {c7, {c7.x, c7.y + 1.0f, tile[2]}};
        break;
    }
    case 4: {
        CopyCornerVertex(&out[0], tile, 7);
        out[0].x -= kAwningCornerInset;
        out[0].y += kAwningCornerInset;
        CopyCornerVertex(&out[1], tile, 3);
        out[1].x -= kAwningCornerInset;
        out[1].y += kAwningCornerInset;
        dirs[0] = 2u;
        dirs[1] = 1u;
        const nTSWorld::LayerVertex c1 = CornerVertex(tile, 1);
        const nTSWorld::LayerVertex c7 = CornerVertex(tile, 7);
        segments[0] = {c7, c1};
        const nTSWorld::LayerVertex c1b = CornerVertex(tile, 1);
        const nTSWorld::LayerVertex c3 = CornerVertex(tile, 3);
        segments[1] = {c3, c1b};
        segments[2] = {c1, {c1.x - 1.0f, c1.y, tile[2]}};
        break;
    }
    case 6: {
        CopyCornerVertex(&out[0], tile, 1);
        out[0].x -= kAwningCornerInset;
        out[0].y -= kAwningCornerInset;
        CopyCornerVertex(&out[1], tile, 5);
        out[1].x -= kAwningCornerInset;
        out[1].y -= kAwningCornerInset;
        dirs[0] = 1u;
        dirs[1] = 8u;
        const nTSWorld::LayerVertex c3 = CornerVertex(tile, 3);
        const nTSWorld::LayerVertex c1 = CornerVertex(tile, 1);
        segments[0] = {c1, c3};
        const nTSWorld::LayerVertex c5 = CornerVertex(tile, 5);
        const nTSWorld::LayerVertex c3b = CornerVertex(tile, 3);
        segments[1] = {c3b, c5};
        segments[2] = {c3, {c3.x, c3.y - 1.0f, tile[2]}};
        break;
    }
    default:
        return 0;
    }

    return FilterAwningCase5Corners(tile, dirs, segments, world, out);
}

namespace {

constexpr int32_t kRoomKind = 2;
constexpr int16_t kNoRoom = -1;
constexpr int32_t kAnyLevel = -1;
constexpr int32_t kNoWorldMinGrade = 4;
constexpr float kDeckPointDrop = 0.25f;

nTSWorld::WorldTile AsWorldTile(const worldmath::TileQuadrant &tile)
{
    return {tile.x, tile.y, tile.level, static_cast<int8_t>(tile.quadrant), {}};
}

// 0x7df630 / 0x7df740: each quadrant set in the tile's mask on its own, the world looked up again for each.
template <class KindTest> bool AnyQuadrantHasDeckKind(const worldmath::TileQuadrant *tile, KindTest isKind)
{
    for (worlditer::QuadrantBitIterator it{1}; !it.Done(); it.Next()) {
        const uint8_t bit = tile->quadrant & static_cast<uint8_t>(it.bit);
        if (bit == 0) continue;
        const nTSWorld::WorldTile quadrant = {tile->x, tile->y, tile->level, static_cast<int8_t>(bit), {}};
        // ORIGINAL-BUG: 0x7df630 / 0x7df740 dereference CachedWorldDB() unchecked.
        const uint32_t deckId = worldsvc::CachedWorldDB()->GetDeckFoundation(&quadrant);
        if (isKind(&deckId)) return true;
    }
    return false;
}

} // namespace

bool __cdecl TileRoomIsListed(const worldmath::TileQuadrant *tile, const std::vector<int32_t> *rooms)
{
    // ORIGINAL-BUG: 0x7dd770 dereferences CachedWorldDB() and GetPartitions() unchecked.
    const int16_t room = worldsvc::CachedWorldDB()->GetPartitions()->GetRoomAtTile(tile, kRoomKind, true);
    for (const int32_t listed : *rooms) {
        if (listed == room) return true;
    }
    return false;
}

bool __cdecl PositionRoomIsListed(const float *position, const std::vector<int32_t> *rooms)
{
    int32_t cell[3];
    worldmath::PositionToTile(cell, position);
    const worldmath::TileQuadrant tile = {cell[0], cell[1], cell[2], static_cast<uint8_t>(kAllQuadrantsMask)};
    return TileRoomIsListed(&tile, rooms);
}

int16_t __cdecl RoomAtFirstTileCentre(int16_t room, int32_t tileKind, int32_t roomKind)
{
    if (room == kNoRoom) return kNoRoom;
    // ORIGINAL-BUG: 0x7decd0 dereferences CachedWorldDB() (fetched twice) and GetPartitions() unchecked.
    nTSWorld::cIPartitionManager *const partitions = worldsvc::CachedWorldDB()->GetPartitions();
    const worldmath::TileQuadrant first = partitions->FirstTile(room, tileKind);
    const nTSWorld::WorldTile firstTile = AsWorldTile(first);
    if (!worldsvc::CachedWorldDB()->IsInside(&firstTile)) return kNoRoom;

    float centre[3];
    worldmath::QuadrantCentre(centre, &first);
    return partitions->GetRoomAtPosition(centre, roomKind, true);
}

bool __cdecl GetTileFloorScore(const nTSWorld::WorldTile *tile, float *outScaled, float *outBase)
{
    // ORIGINAL-BUG: 0x7df140 dereferences CachedWorldDB() and TSGlobals() unchecked.
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    if (!world->IsInside(tile)) return false;

    const nTSWorld::WorldName name = world->GetFloorPatternName(tile);
    cITSCatalog *const catalog = TSGlobals()->GetCatalog();
    if (!catalog) return false;

    auto *const pattern = static_cast<cIPatternProduct *>(catalog->FindPattern(1, name.text, true));
    if (!pattern) return false;

    cIProductMaterial *const material = pattern;
    const float scale = material->ScoreScale();
    *outScaled = static_cast<float>(material->SortKey()) * scale;
    *outBase = material->ScoreBase();
    return true;
}

bool __cdecl AnyQuadrantIsDeckFoundationKind1(const worldmath::TileQuadrant *tile)
{
    return AnyQuadrantHasDeckKind(tile, IsDeckFoundationKind1);
}

bool __cdecl AnyQuadrantIsDeckFoundationKind2(const worldmath::TileQuadrant *tile)
{
    return AnyQuadrantHasDeckKind(tile, IsDeckFoundationKind2);
}

bool __cdecl AnyQuadrantIsDeckFoundationKind4(const worldmath::TileQuadrant *tile)
{
    // ORIGINAL-BUG: 0x7df850 dereferences CachedWorldDB() unchecked, and asks for the foundation of the tile as given
    // (its whole quadrant mask) at every set quadrant rather than of that quadrant alone.
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    const nTSWorld::WorldTile whole = AsWorldTile(*tile);
    for (worlditer::QuadrantBitIterator it{1}; !it.Done(); it.Next()) {
        if ((tile->quadrant & static_cast<uint8_t>(it.bit)) == 0) continue;
        const uint32_t deckId = world->GetDeckFoundation(&whole);
        if (worldcatalog::IsDeckFoundationKind4(&deckId)) return true;
    }
    return false;
}

int32_t __cdecl MinGradeOrDefault()
{
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    if (!world) return kNoWorldMinGrade;
    return world->GetMinGrade();
}

bool __cdecl RandomDeckPoint(float *out)
{
    // ORIGINAL-BUG: 0x7e3f70 dereferences CachedWorldDB() and GetPartitions() unchecked.
    nTSWorld::RoomIdSet roomSet;
    nTSWorld::cIPartitionManager *const partitions = worldsvc::CachedWorldDB()->GetPartitions();
    partitions->GetRoomsOnLevel(kAnyLevel, kRoomKind, &roomSet);
    if (roomSet.empty()) return false;

    const std::vector<int16_t> rooms(roomSet.begin(), roomSet.end());
    const int16_t room = rooms[static_cast<uint32_t>(std::rand()) % static_cast<uint32_t>(rooms.size())];
    worldmath::TileQuadrant tile = partitions->RandomTile(room, kRoomKind);
    if (!worldheights::IsDeckFoundationTile(&tile)) return false;

    ++tile.level;
    float centre[3];
    worldmath::QuadrantCentreOnGround(centre, &tile);
    out[0] = centre[0];
    out[1] = centre[1];
    out[2] = centre[2] - kDeckPointDrop;
    return true;
}

} // namespace worldlot
