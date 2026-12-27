// nTSSG::cLotSkirt's build stages (lane 261112p, row LT1a2): what the build vf8_5 (0x2fc5f0) runs before the mesh. See
// sg/cLotSkirt.h.
#include "sg/cLotSkirt.h"

#include "compgeom/ConvexMath.h" // X87Pick, Stored, BitsOf
#include "game/vtable.h"
#include "misc/X87.h"
#include "rz/GameAllocator.h" // GZServiceAllocator
#include "rz/cRZRandom.h"
#include "simantics/ServiceRefVector.h"
#include "world/WorldService.h" // worldsvc::CachedWorldDB

#include <algorithm>
#include <cfloat>
#include <vector>
#include "ifaces/cILotSkirt.h"
#include "ifaces/cITSNHoodOccupant.h"
#include "ifaces/cITSNHoodRoadOccupant.h"
#include "ifaces/cILotSkirtHeights.h"
#include "ifaces/cILotSkirtTerrain.h"
#include "ifaces/cILotSkirtTileSource.h"
#include "ifaces/cITSNHoodOccupantManager.h"
#include "ifaces/cIWorldOutsideSupport.h"

namespace nTSSG {

namespace {

constexpr float kTileSize = 10.0f;  // 0xda8658
constexpr float kBlendWeight = 0.5f; // 0xd9c694

constexpr int kLotToWorldSlot = 14;  // cILotSkirt vf8_14 0x2fc310: (x, z, &wx, &wz), integer tiles

constexpr float kUnsampledHeight = FLT_MAX; // 0xdb731c: the heights vector's fill
constexpr int32_t kSupportPointCount = 20000;
constexpr float kSupportMargin = 25.0f;     // 0xdb13f0
constexpr double kSupportMin = -25.0;       // 0xdb7528
constexpr uint32_t kRandomSite = 0x2fb6dc;  // the original's cRZRandom(-1) call returns here (seed control's key)

constexpr uint32_t kRoadFaceIid = 0xabd4c3f4;
constexpr uint32_t kRoadOccupantType = 2;

struct SupportPoint {
    float x, z, height;
};
static_assert(sizeof(SupportPoint) == 12, "SupportPoint size");

// A height slot's x87 result less the level, as the original's `fsub dword [level]; fstp dword`: the slot's result is
// taken whole (declared double: what st0 held), the subtraction at the precision control, then stored as a float. Of two
// NaNs, a signalling level loses to the (quiet) register, else the larger significand wins (X87Pick).
using nGZCompGeom::convex::BitsOf;
using nGZCompGeom::convex::Stored;
using nGZCompGeom::convex::X87Pick;

float LessLevel(double height, float level)
{
    const double l = static_cast<double>(level);
    if (height != height && level != level && !(BitsOf(level) & 0x00400000u)) return Stored(x87::Rounded(height));
    return Stored(x87::Rounded(height != height && l != l ? X87Pick(height, l) : height - l));
}

} // namespace

float cLotSkirt::EdgeWeight(int32_t x, int32_t z)
{
    if (x == mSkirtRect[0] || x == mSkirtRect[2] || z == mSkirtRect[1] || z == mSkirtRect[3]) return 0.0f;
    if (x == mBlendRect[0] || x == mBlendRect[2] || z == mBlendRect[1] || z == mBlendRect[3]) return kBlendWeight;
    return 1.0f;
}

void cLotSkirt::LotPointToWorld(float x, float z, float *outX, float *outZ)
{
    if (!mLotTerrain) return;
    float wx, wz;
    // ORIGINAL-BUG: not quarter turns, as the integer vf8_14 (0x2fc310) uses for the same field: 1 gives (-x, z), 2
    // (-z, z), 3 (x, -z), and any other value (z, z).
    switch (mOrientation) {
    case 0: wx = x, wz = z; break;
    case 1: wx = -x, wz = z; break;
    case 2: wx = -z, wz = z; break;
    case 3: wx = x, wz = -z; break;
    default: wx = z, wz = z; break;
    }
    // The origin's product comes first; it is finite, so a NaN coordinate's payload passes whichever side it is on.
    *outX = static_cast<float>(mOffsetX) * kTileSize + wx;
    *outZ = static_cast<float>(mOffsetZ) * kTileSize + wz; // read after the x store (outX may point into the object)
}

void cLotSkirt::BuildHeights()
{
    using ToWorld = void(__thiscall *)(void *, int32_t, int32_t, int32_t *, int32_t *);
    // The skirt rectangle's corners in world tiles; the outs start at 0 (the slot may leave them).
    int32_t ax = 0, az = 0, bx = 0, bz = 0;
    As<ifaces::cILotSkirt>(static_cast<cILotSkirt *>(this))->LotToWorldTile(mSkirtRect[0], mSkirtRect[1], &ax, &az);
    As<ifaces::cILotSkirt>(static_cast<cILotSkirt *>(this))->LotToWorldTile(mSkirtRect[2], mSkirtRect[3], &bx, &bz);
    int32_t minX, maxX, minZ, maxZ;
    if (ax < bx) minX = ax, maxX = bx;
    else minX = bx, maxX = ax;
    if (az < bz) minZ = az, maxZ = bz;
    else minZ = bz, maxZ = az;
    mMinX = minX, mMaxX = maxX;
    mMinZ = minZ, mMaxZ = maxZ;
    const int32_t width = maxX - minX + 1;
    const int32_t count = (maxZ - minZ + 1) * width;

    auto &heights = *reinterpret_cast<std::vector<float> *>(&mHeightsBegin);
    heights.clear();
    heights.resize(static_cast<uint32_t>(count), kUnsampledHeight);

    const float level = As<ifaces::cILotSkirtTerrain>(mLotTerrain)->Level();
    // The outs of the loop's slot 14 calls are not reset per call (the original's are not set before the first: vf8_14
    // writes both whenever there is a lot terrain, and the level read above needs one).
    int32_t wx = 0, wz = 0;
    for (int32_t z = mSkirtRect[1]; z <= mSkirtRect[3]; ++z) {
        for (int32_t x = mSkirtRect[0]; x <= mSkirtRect[2]; ++x) {
            As<ifaces::cILotSkirt>(static_cast<cILotSkirt *>(this))->LotToWorldTile(x, z, &wx, &wz);
            const int32_t index = (wz - mMinZ) * width + (wx - mMinX);
            float *const base = mHeightsBegin; // read before the height call, as the original does
            const double h = As<ifaces::cILotSkirtHeights>(mSkirtTerrain)->TileHeight(x, z);
            base[index] = LessLevel(h, level);
        }
    }

    // 20000 random points over the world and 25 beyond its far edges, each with the skirt terrain's height there (less the
    // level) when the world does not cover it, handed to the world's outside support.
    cRZRandom random;
    random.ConstructAt(0xffffffffu, kRandomSite);
    nTSWorld::cIWorldDB *db = worldsvc::CachedWorldDB();
    // The world's far edges land in the locals LotPointToWorld writes below: without a lot terrain it writes nothing, and
    // the height slot reads them as they are (z's edge as x, x's as z).
    float edgeX = db->GetMaxXF();
    float edgeZ = db->GetMaxYF();
    const double rangeX = static_cast<double>(edgeX + kSupportMargin);
    const double rangeZ = static_cast<double>(edgeZ + kSupportMargin);
    float *const worldX = &edgeZ;
    float *const worldZ = &edgeX;
    std::vector<SupportPoint, GZServiceAllocator<SupportPoint>> points;
    // ORIGINAL-BUG: a point the world covers keeps the previous point's height; the first such point (when it is the
    // first drawn) reads an uninitialised local. Ours starts at 0.
    float height = 0.0f;
    for (int32_t i = 0; i < kSupportPointCount; ++i) {
        const float px = static_cast<float>(random.RandomDoubleRangeUniform(kSupportMin, rangeX));
        const float pz = static_cast<float>(random.RandomDoubleRangeUniform(kSupportMin, rangeZ));
        if (!db->IsInWorld(px, pz)) {
            LotPointToWorld(px, pz, worldX, worldZ);
            const double h = As<ifaces::cILotSkirtHeights>(mSkirtTerrain)->PointHeight(*worldX, *worldZ);
            height = LessLevel(h, level);
        }
        points.push_back({px, pz, height});
    }
    db = worldsvc::CachedWorldDB();
    As<ifaces::cIWorldOutsideSupport>(db->GetOutsideSupport())->CopySupportPoints(&points);
}

void cLotSkirt::AddRoadTile(const int32_t xz[2], void *occupant)
{
    void *face = nullptr;
    if (As<ifaces::cITSNHoodOccupant>(occupant)->QueryInterface(kRoadFaceIid, &face)) {
        RoadTile tile;
        tile.x = xz[0];
        tile.z = xz[1];
        tile.key = As<ifaces::cITSNHoodRoadOccupant>(face)->GetRoadType();
        // The quad's four corners: {position[3], uv[2]} each; only the texture coordinates are kept.
        float quad[4][5];
        As<ifaces::cITSNHoodRoadOccupant>(face)->GetQuad(&quad[0][0]);
        for (int corner = 0; corner < 4; ++corner) {
            tile.uv[corner * 2] = quad[corner][3];
            tile.uv[corner * 2 + 1] = quad[corner][4];
        }
        reinterpret_cast<std::vector<RoadTile> *>(&mRoadTiles)->push_back(tile);
    }
    if (face) As<ifaces::cITSNHoodRoadOccupant>(face)->Release();
}

void cLotSkirt::ClassifyTiles()
{
    ServiceRefVector found{};
    auto &plain = *reinterpret_cast<std::vector<Tile> *>(&mPlainTiles);
    auto &flagged = *reinterpret_cast<std::vector<Tile> *>(&mFlaggedTiles);
    auto &roads = *reinterpret_cast<std::vector<RoadTile> *>(&mRoadTiles);
    plain.clear();
    flagged.clear();
    roads.clear();
    // The bounds are read again each pass (the callees could move them).
    for (int32_t z = mSkirtRect[1]; z < mSkirtRect[3]; ++z) {
        for (int32_t x = mSkirtRect[0]; x < mSkirtRect[2]; ++x) {
            const int32_t rect[4] = {x, z, x + 1, z + 1};
            if (mLotRect[2] > x && mLotRect[0] < x + 1 && mLotRect[3] > z && mLotRect[1] < z + 1) continue;
            const Tile at{x, z};
            if (As<ifaces::cITSNHoodOccupantManager>(mOccupants)->FindOccupantsInRect(const_cast<int32_t *>(rect), kRoadOccupantType,
                                                                                 &found)) {
                AddRoadTile(&at.x, found.mFirst[0]);
            } else if (As<ifaces::cILotSkirtTileSource>(mTileSource)->TileFlag(rect)) {
                flagged.push_back(at);
            } else {
                plain.push_back(at);
            }
        }
    }
    // The toolchain's std::sort, the original's instance (0x2f6680) in its MSVC form: equal keys end up in the same order.
    std::sort(roads.begin(), roads.end(), [](const RoadTile &a, const RoadTile &b) { return a.key < b.key; });
    found.ReleaseAndFree(); // the original's 0x1f1f70, a copy of 0x38f140
}

} // namespace nTSSG
