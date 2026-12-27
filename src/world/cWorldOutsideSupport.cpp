#include "world/cWorldOutsideSupport.h"

#include "gz/PadSlots.h"
#include "ifaces/cITSWeatherInfo.h"
#include "ifaces/GscObjectTable.h"
#include "rz/cRZRandom.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cITSGlobals.h"
#include "world/ObjectPlacementChecks.h"
#include "world/WorldHeights.h"
#include "world/WorldIterators.h"
#include "world/WorldLotQueries.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldService.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"

#include <algorithm>
#include <cstring>
#include <new>
#include <set>

namespace nTSWorld {

namespace {

// The partition manager's room queries (the world database's slot 39 object), in three runs of its slots.
class cIRoomTiles : public padslots::PadAfter<cIGZUnknown, 73> {
public:
    using Tiles = std::vector<WorldTile, GZServiceAllocator<WorldTile>>;

    virtual void GetTiles(uint32_t room, Tiles *tiles, uint32_t kind) = 0; // 76
};
class cIRoomAt : public padslots::PadAfter<cIRoomTiles, 2> {
public:
    virtual uint32_t GetRoomAtTile(const WorldTile *tile, uint32_t kind, uint32_t flag) = 0;       // 79
    virtual uint32_t GetRoomAtPosition(const WorldPoint *point, uint32_t kind, uint32_t flag) = 0; // 80
};
class cIRoomQueries : public padslots::PadAfter<cIRoomAt, 1> {
public:
    using Rooms = std::set<uint16_t, std::less<uint16_t>, GZServiceAllocator<uint16_t>>;

    virtual void GetLevelRooms(int32_t level, uint32_t kind, Rooms *rooms) = 0; // 82
};

// The terrain's height query (the database's slot 35 object).
class cITerrainHeight : public padslots::PadAfter<cIGZUnknown, 8> {
public:
    virtual float HeightAt(float x, float y) = 0; // 11
};

// Two of an object's flags (word +0x16a, bits 4 and 5; readers 0x533d50, 0x533d60); either keeps snow from lying
// on its tile.
class cIObjectCover : public padslots::PadAfter<cIGZUnknown, 147> {
public:
    virtual bool KeepsSnowOffByFlag10() = 0; // 150
    virtual bool KeepsSnowOffByFlag20() = 0; // 151
};

constexpr uint32_t kSnow = 1;
constexpr uint32_t kRoomPartition = 1;


bool TakesTerrainHeight(const WorldTile &tile) { return worldheights::AnyCornerAboveGround(&tile); }
bool HasSkyExemptObject(const WorldTile &tile) { return worldobjects::TileHasSkyExemptObject(&tile); }

cIRoomQueries *Rooms(cIWorldDB *world) { return As<cIRoomQueries>(world->GetPartitions()); }

worldmath::TileQuadrant AsQuadrant(const WorldTile &tile)
{
    return {tile.x, tile.y, tile.level, static_cast<uint8_t>(tile.segments)};
}

// The middle of a tile quadrant: x, y and the level (as WorldPoint keeps them).
WorldPoint CentreOf(const WorldTile &tile)
{
    const worldmath::TileQuadrant quadrant = AsQuadrant(tile);
    float centre[3];
    worldmath::QuadrantCentre(centre, &quadrant);
    WorldPoint point;
    static_assert(sizeof(point) == sizeof(centre), "WorldPoint");
    std::memcpy(&point, centre, sizeof(point));
    return point;
}

// Equal to within 32 representable values.
bool NearlyEqual(float a, float b)
{
    const auto ordinal = [](float value) {
        uint32_t bits;
        std::memcpy(&bits, &value, sizeof(bits));
        return bits >> 31 ? (bits ^ 0x7fffffffu) + 1u : bits;
    };
    const auto difference = static_cast<int32_t>(ordinal(a) - ordinal(b));
    return difference >= -32 && difference <= 31;
}

// The floor's height under a quadrant (the terrain where it is higher), and the highest surface over it.
struct QuadrantHeights {
    WorldPoint centre;
    float floor, top;
};

// `terrainTile`: the tile asked whether the terrain counts (a room's entry holds several quadrants).
QuadrantHeights HeightsOf(cIWorldDB *world, const WorldTile &tile, const WorldTile &terrainTile)
{
    QuadrantHeights heights;
    heights.centre = CentreOf(tile);
    const float ground = static_cast<float>(worldheights::GroundHeightAt(&heights.centre));
    heights.top = static_cast<float>(
        worldheights::HighestSurfaceAt(heights.centre.x, heights.centre.y, false, nullptr, nullptr, nullptr));
    heights.floor = ground;
    if (TakesTerrainHeight(terrainTile)) {
        if (auto *const terrain = world->GetTerrain()) {
            const float height = terrain->GetHeightAt(heights.centre.x, heights.centre.y);
            if (height > ground) heights.floor = height;
        }
    }
    return heights;
}

// Whether a quadrant's floor is open to the sky enough to count as outside.
bool IsOpenQuadrant(cIWorldDB *world, const WorldTile &tile)
{
    const QuadrantHeights heights = HeightsOf(world, tile, tile);
    bool flat = true;
    if (worldstructure::IsPositionSupported(&heights.centre, false, false, false) || HasSkyExemptObject(tile))
        flat = NearlyEqual(heights.floor, heights.top);
    const bool underSurface = heights.centre.level > 0 && heights.top > cWorldOutsideSupport::kRoofGap + heights.floor
        && !HasSkyExemptObject(tile);
    if (!underSurface && flat) return true;
    const worldmath::TileQuadrant quadrant{tile.x, tile.y, tile.level, static_cast<uint8_t>(tile.segments)};
    return worldheights::IsLevelBelowDeckFoundation(&quadrant);
}

WorldTile QuadrantAt(const WorldPoint *position)
{
    worldmath::TileQuadrant tile;
    worldmath::PositionToTileQuadrant(&tile, reinterpret_cast<const float *>(position)); // x, y, then the level
    return {tile.x, tile.y, tile.level, static_cast<int8_t>(tile.quadrant)};
}

ifaces::cITSWeatherInfo *Weather() { return static_cast<ifaces::cITSWeatherInfo *>(TSGlobals()->GetWeatherInfo()); }

} // namespace

bool cWorldOutsideSupport::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid != kIID) return cRZUnknown::QueryInterface(riid, out);
    *out = static_cast<cIWorldOutsideSupport *>(this);
    AddRef();
    return true;
}

bool cWorldOutsideSupport::Shutdown()
{
    mSurfacePoints.clear();
    mSurfaceFlags.clear();
    mBasementPoints.clear();
    return true;
}

void cWorldOutsideSupport::Clear()
{
    mGrid.Resize(0, 0, 0);
}

void cWorldOutsideSupport::Rebuild()
{
    Clear();
    SizeGrid();
    for (int32_t level = 0; level < mGrid.mSizeZ; ++level) MarkOpenRooms(level);

    cIWorldDB *const world = worldsvc::CachedWorldDB();
    cIRoomQueries *const rooms = Rooms(world);
    world->GetRoofs(); // the result is not used
    worlditer::TileBoxIterator tiles;
    for (tiles.ConstructAllQuadrants(world); !tiles.Done(); tiles.NextQuadrant()) {
        worlditer::TileCoordQuadrant current;
        tiles.GetQuadrant(&current);
        const WorldTile tile{current.x, current.y, current.level, static_cast<int8_t>(current.quadrant)};
        if (tile.level < 0) continue;
        // Room ids are 16 bits here and in Snow: the original tests only the low half of the answer.
        if (static_cast<int16_t>(rooms->GetRoomAtTile(&tile, kRoomPartition, 1)) != 0) continue;
        uint8_t &cell = mGrid.At(tile.x, tile.y, tile.level);
        if (world->GetAwning(&tile) != 0xffffffffu) {
            cell = kBlocked;
            continue;
        }
        // Four turns over the same quadrant; the one whose bit it is marks it.
        for (int32_t bit = 1; bit < 0x10; bit <<= 1) {
            if (!IsOpenQuadrant(world, tile))
                cell = kBlocked; // the tile's earlier quadrants with it
            else if (bit & tile.segments)
                cell |= static_cast<uint8_t>(bit);
        }
        if (!world->GetByteTile(&tile) && worldobjects::TileHasCoveringObject(&tile))
            cell |= kCovered;
    }
    FindSurfaceHeights();
    ScatterBasementPoints();
}

void cWorldOutsideSupport::SizeGrid()
{
    cIWorldDB *const world = worldsvc::CachedWorldDB();
    const int32_t topLevel = world->GetMaxLevel();
    const int32_t width = static_cast<int32_t>(world->GetMaxXF());
    const int32_t height = static_cast<int32_t>(world->GetMaxYF());
    if (mGrid.mSizeX == 0 || mGrid.mSizeY == 0) mGrid.Resize(width, height, topLevel + 1);
}

void cWorldOutsideSupport::MarkOpenRooms(int32_t level)
{
    cIRoomQueries *const queries = Rooms(worldsvc::CachedWorldDB());
    if (level + 1 >= mGrid.mSizeZ) return;
    cIRoomQueries::Rooms rooms;
    queries->GetLevelRooms(level, kRoomPartition, &rooms);
    for (const uint16_t room : rooms) MarkOpenRoom(room, level);
}

void cWorldOutsideSupport::MarkOpenRoom(uint32_t room, int32_t level)
{
    cIWorldDB *const world = worldsvc::CachedWorldDB();
    world->GetRoofs(); // the result is not used
    cIRoomQueries::Tiles tiles;
    Rooms(world)->GetTiles(room, &tiles, kRoomPartition);
    for (const WorldTile &entry : tiles) {
        for (int32_t bit = 1; bit < 0x10; bit <<= 1) {
            if (!(bit & entry.segments)) continue;
            const WorldTile quadrant{entry.x, entry.y, entry.level, static_cast<int8_t>(bit)};
            const QuadrantHeights heights = HeightsOf(world, quadrant, entry);
            if (NearlyEqual(heights.floor, heights.top))
                mGrid.At(entry.x, entry.y, level) |= static_cast<uint8_t>(bit);
        }
    }
}

void cWorldOutsideSupport::FindSurfaceHeights()
{
    cIWorldDB *const world = worldsvc::CachedWorldDB();
    world->GetMaxXF(); // the results are not used
    world->GetMaxYF();
    if (mSurfacePoints.empty()) {
        mSurfacePoints.resize(kSurfacePoints);
        mSurfaceFlags.resize(kSurfacePoints, 0);
    }
    for (uint32_t i = 0; i < kSurfacePoints; ++i) {
        SamplePoint &point = mSurfacePoints[i];
        if (!world->IsInWorld(point.x, point.y)) continue;
        bool onRoof = false;
        int32_t level = 0;
        point.z = static_cast<float>(worldheights::HighestSurfaceAt(point.x, point.y, true, &onRoof, &level, nullptr));
        mSurfaceFlags[i] = static_cast<uint8_t>(level) | (onRoof ? kOnRoof : 0);
    }
}

void cWorldOutsideSupport::ScatterBasementPoints()
{
    cIWorldDB *const world = worldsvc::CachedWorldDB();
    cRZRandom random;
    // ConstructAt: cRZRandom.h's seed-control seam, keyed by the original's call site.
    random.ConstructAt(0xffffffffu, 0x81d72d);
    mBasementPoints.clear();
    if (world->GetMinLevel() >= 0) return;
    SamplePoint point{};
    for (uint32_t i = 0; i < kBasementPoints; ++i) {
        bool shown = false;
        if (worldlot::RandomDeckPoint(&point.x)) {
            point.x = static_cast<float>(random.RandomDoubleUniform() + static_cast<double>(point.x));
            point.y = static_cast<float>(random.RandomDoubleUniform() + static_cast<double>(point.y));
            const WorldPoint below{point.x, point.y, -1};
            shown = ObjectPlacement::IsDeckFoundationInsideCurvedPool(&below);
        }
        if (!shown) point.z -= kHidden;
        mBasementPoints.push_back(point);
    }
}

// ORIGINAL-BUG: x == mSizeX and y == mSizeY pass (0x81dd20 and 0x81dc60 compare with "greater", the level with "not
// less"). The cell read for such a tile is a neighbouring column's, and past the storage for x == mSizeX on the top
// level.
bool cWorldOutsideSupport::InGrid(const WorldTile &tile) const
{
    return tile.level >= 0 && tile.x <= mGrid.mSizeX && tile.y <= mGrid.mSizeY && tile.level < mGrid.mSizeZ;
}

bool cWorldOutsideSupport::IsOutside(const WorldTile *tile)
{
    if (!InGrid(*tile)) return false;
    if (!worldsvc::GetWorldDB()->IsInside(tile)) return true;
    return (tile->segments & mGrid.At(tile->x, tile->y, tile->level)) != 0;
}

bool cWorldOutsideSupport::IsOpenFloor(const WorldTile *tile, bool *blocked)
{
    if (!InGrid(*tile)) return false;
    if (!worldsvc::GetWorldDB()->IsInside(tile)) return true; // `blocked` is left alone
    const uint8_t cell = mGrid.At(tile->x, tile->y, tile->level);
    if (blocked) *blocked = (cell & (kBlocked | kCovered)) != 0;
    return (tile->segments & cell) != 0 && !(cell & kCovered);
}

bool cWorldOutsideSupport::IsSnowedOn(const WorldTile *tile)
{
    if (!IsOutside(tile)) return false;
    ifaces::cITSWeatherInfo *const weather = Weather();
    return weather && weather->GetPrecipitationKind() == kSnow && weather->GetPrecipitationIntensity() != 0;
}

int32_t cWorldOutsideSupport::Snow(const WorldTile *tile)
{
    if (!IsOutside(tile)) return 0;
    cIWorldDB *const world = worldsvc::CachedWorldDB();
    const bool floored = world->GetByteTile(tile);
    ifaces::cITSWeatherInfo *const weather = Weather();
    cIRoomQueries *const rooms = Rooms(world);
    const WorldPoint centre = CentreOf(*tile);
    if (!weather || weather->GetPrecipitationKind() != kSnow) return 0;
    const int32_t intensity = static_cast<int32_t>(weather->GetPrecipitationIntensity());
    if (intensity != 2) return intensity;
    if (floored || tile->level != 0) return 1;
    if (static_cast<int16_t>(rooms->GetRoomAtPosition(&centre, kRoomPartition, 1)) != 0) return 1;

    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();
    cIWorldDB *const lot = worldsvc::GetWorldDB();
    const int32_t count = lot->CountObjects(tile);
    for (int32_t i = 0; i < count; ++i) {
        const int32_t id = lot->GetObjectAt(i, tile, true);
        auto *const object = static_cast<cIObjectCover *>(objects->FindObject(id));
        if (!object) continue;
        object->AddRef();
        const bool covers = object->KeepsSnowOffByFlag10() || object->KeepsSnowOffByFlag20();
        object->Release();
        if (covers) return 1;
    }
    return 2;
}

bool cWorldOutsideSupport::IsOutsideAt(const WorldPoint *position)
{
    const WorldTile tile = QuadrantAt(position);
    return IsOutside(&tile);
}

bool cWorldOutsideSupport::IsOpenFloorAt(const WorldPoint *position, bool *blocked)
{
    const WorldTile tile = QuadrantAt(position);
    return IsOpenFloor(&tile, blocked);
}

bool cWorldOutsideSupport::IsSnowedOnAt(const WorldPoint *position)
{
    const WorldTile tile = QuadrantAt(position);
    return IsSnowedOn(&tile);
}

int32_t cWorldOutsideSupport::SnowAt(const WorldPoint *position)
{
    const WorldTile tile = QuadrantAt(position);
    return Snow(&tile);
}

void cWorldOutsideSupport::NextSurfacePoint(SamplePoint *out)
{
    const uint32_t next = static_cast<uint32_t>(mNextSurface) < kSurfacePoints ? mNextSurface : 0;
    const uint8_t flags = mSurfaceFlags[next];
    mNextSurface = static_cast<int32_t>(next + 1);
    *out = mSurfacePoints[next];
    if ((flags & kLevelMask) > mShownLevel || ((flags & kOnRoof) && !mRoofsShown)) out->z -= kHidden;
}

void cWorldOutsideSupport::NextBasementPoint(SamplePoint *out)
{
    if (mBasementPoints.empty()) {
        out->z -= kHidden;
        return;
    }
    const uint32_t next = static_cast<uint32_t>(mNextBasement) < kBasementPoints ? mNextBasement : 0;
    mNextBasement = static_cast<int32_t>(next + 1);
    *out = mBasementPoints[next];
}

void cWorldOutsideSupport::SetSurfacePositions(const SamplePoints *positions)
{
    if (mSurfacePoints.empty()) {
        mSurfacePoints.resize(kSurfacePoints);
        mSurfaceFlags.resize(kSurfacePoints, 0);
    }
    // ORIGINAL-BUG: unbounded (0x81d410): more than kSurfacePoints would overrun. The lot skirt hands in exactly that.
    std::copy(positions->begin(), positions->end(), mSurfacePoints.begin());
}

cIWorldOutsideSupport *__cdecl cWorldOutsideSupportAdapters::Create()
{
    return new (std::nothrow) cWorldOutsideSupport;
}

} // namespace nTSWorld
