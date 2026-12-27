// nTSSG::cLotSkirt's sea (lane 261112s, row LT1a3; see sg/cLotSkirt.h): the sea mesh 0x2f8d60.
#include "sg/cLotSkirt.h"

#include "sg/cLotSkirtParts.h"

#include "sg/cLotSkirtFloat.h"

#include "compgeom/ConvexMath.h" // X87Pick
#include "gz/cGZAny.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZPropertySet.h" // GZServiceString
#include "ifaces/cIGZFrameWork.h"
#include "ifaces/cILotSkirt.h"
#include "misc/X87.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals, RZFramework, ScopedRef
#include "rz/StaticGetters.h"    // GZCOM
#include "sg/SGUtilities.h"      // BindNamedBuilderItems
#include "ts/cITSGlobals.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNHoodTerrain.h"
#include "ts/cTSNeighborhood.h"
#include "world/WorldHeights.h"

#include <cstdint>
#include <cstring>

namespace nTSSG {

namespace {

using namespace skirtparts;
namespace convex = nGZCompGeom::convex;

constexpr char kSeaSubsetText[] = "subset-LotSkirtWater";          // verified 0xdb74c0
constexpr char kSeaPlainText[] = "lotSkirtSeaNoReflection";        // verified 0xdb74d8
constexpr char kWaterReflectionText[] = "nhoodWaterReflection";    // verified 0xdb30dc
// Sits in .data (0xffebc8..0xffebd0); verified read-only via xrefs (5 read sites, 0 writers).
constexpr float kUpNormal[3] = {0.0f, 0.0f, 1.0f};

constexpr uint32_t kGeometryNodeIid = 0x5ba38381;
constexpr uint32_t kSettingsId = 0x0ac1887e;        // the property manager service
constexpr uint32_t kReflectionMessage = 0xcf74f75d; // the type of the settings' messages to the skirt
constexpr uint32_t kMessageTargetOffset = 0xc;      // the skirt's cIGZMessageTarget2 face

constexpr uint32_t kWorldPointFlags = 7;

constexpr float kTileSize = 10.0f;   // 0xda8658
constexpr float kOne = 1.0f;         // 0xd9c698
constexpr float kHalf = 0.5f;        // 0xd9c694
constexpr float kRoundBias = 12582912.0f; // 0xd9ff00 (1.5 * 2^23)
constexpr uint32_t kRoundBiasBits = 0x4b400000u;

// The number of whole tiles over `extent`: a = ((extent + 10) - 1) / 10 rounded to the nearest int below a half (by the
// 1.5 * 2^23 bias, its bits less the bias's, wrapping), then one more when that plus one is a exactly (ordered).
int32_t TileCount(float extent)
{
    const float a = (skirt_float::Add(extent, kTileSize) - kOne) / kTileSize;
    const float biased = skirt_float::Add(a - kHalf, kRoundBias);
    uint32_t bits;
    std::memcpy(&bits, &biased, 4);
    int32_t n = static_cast<int32_t>(bits - kRoundBiasBits);
    const int32_t next = static_cast<int32_t>(static_cast<uint32_t>(n) + 1);
    if (static_cast<float>(next) == a) n = next;
    return n;
}

// `at` clamped to [lo, hi] (lo first; neither is read past the one that applies), then to at most `extent` (a NaN
// extent leaves it).
float Clamp(int32_t at, const int32_t &lo, const int32_t &hi, float extent)
{
    float v = static_cast<float>(at);
    const float low = static_cast<float>(lo);
    if (low > v) {
        v = low;
    } else {
        const float high = static_cast<float>(hi);
        if (v > high) v = high;
    }
    if (v > extent) v = extent;
    return v;
}

// The world point (x * 10, z * 10, 0) of a world tile, as 0x7e1420 takes it (12 bytes, p[2] read).
bool WorldPointInSea(int32_t x, int32_t z)
{
    const nTSWorld::WorldPoint point{static_cast<float>(x) * kTileSize, static_cast<float>(z) * kTileSize, 0};
    return worldheights::IsPointInLotRoadZone(&point, kWorldPointFlags);
}

} // namespace

// 0x2f8d60.
bool cLotSkirt::BuildSea()
{
    cITSNeighborhood *const area = TSGlobals()->GetNeighborhood();
    if (area) area->AddRef();
    // ORIGINAL-BUG: the area object is not checked (0x2f8dab): a null one faults here.
    const float scale = area->GetTerrainCellSize();

    // The sea's height: the skirt terrain's height stored as a float, the lot terrain's (x87) subtracted from it, the
    // difference stored as a float. The lot terrain is read before the skirt terrain's call.
    auto *const lotTerrain = static_cast<cITSLotInfo *>(mLotTerrain);
    const float skirtHeight = static_cast<cITSNHoodTerrain *>(mSkirtTerrain)->GetWaterLevel();
    const double lotHeight = lotTerrain->GetElevation();
    const float seaLevel = static_cast<float>((skirtHeight != skirtHeight && lotHeight != lotHeight)
                                                  ? convex::X87Pick(skirtHeight, lotHeight)
                                                  : x87::Rounded(double(skirtHeight) - lotHeight));

    bool result = false;
    cIIndexedMeshBuilder *mesh = nullptr;
    cIBoundingVolumeBuilder *bounds = nullptr;
    cIShape *shape = nullptr;
    {
        // The geometry node, in +0x130 (the old one released first, after the framework is asked for).
        cIGZCOM *com = GZCOM();
        if (auto *const old = static_cast<cIGZUnknown *>(mSeaBuilder)) {
            mSeaBuilder = nullptr;
            old->Release();
        }
        com->GetClassObject(kGeometryNodeClass, kGeometryNodeIid, &mSeaBuilder);
        if (!mSeaBuilder) goto released;
        MakeObject(kIndexedMeshBuilderClass, &mesh);
        if (!mesh) goto released;
        static_cast<cIGeometryNode *>(mSeaBuilder)->AddPart(mesh); // by its cIGeometryBuilder face
        MakeObject(kBoundingVolumeBuilderClass, &bounds);
        static_cast<cIGeometryNode *>(mSeaBuilder)->AddPart(bounds); // its cIGeometryBuilder face, or null

        // The grid: one vertex per 10 units of the area, the extents as doubles rounded to floats, times the scale.
        const uint32_t width = area->GetWidth();
        const uint32_t depth = area->GetHeight();
        const float extentX = skirt_float::Mul(static_cast<float>(static_cast<double>(width)), scale);
        const float extentZ = skirt_float::Mul(static_cast<float>(static_cast<double>(depth)), scale);
        const int32_t tilesX = TileCount(extentX), tilesZ = TileCount(extentZ);
        const int32_t columns = static_cast<int32_t>(static_cast<uint32_t>(tilesX) + 1);
        const int32_t rows = static_cast<int32_t>(static_cast<uint32_t>(tilesZ) + 1);

        mesh->Reset(false);
        mesh->AddNormal(kUpNormal);
        const float colour[4] = {0.0f, 0.0f, 0.0f, 0.5f}; // 0xdb7530
        // The vertex lives across the grid (Sample writes nothing without a lot terrain, leaving the previous one's
        // with the sea's height; the lot terrain was just used, so only a callee clearing it can show that).
        Position position;
        for (int32_t row = 0; row < rows; ++row) {
            const float v = Clamp(row, mSkirtRect[1], mSkirtRect[3], extentZ);
            if (columns <= 0) continue;
            const int32_t sampleZ = static_cast<int32_t>(v);
            const float texV = v / scale;
            for (int32_t column = 0; column < columns; ++column) {
                const float u = Clamp(column, mSkirtRect[0], mSkirtRect[2], extentX);
                Sample(static_cast<int32_t>(u), sampleZ, &position.x);
                float weights[2];
                DepthWeights(position, weights, column, row);
                mesh->AddTexCoord(weights, 1);
                position.z = seaLevel;
                mesh->AddPosition(&position.x);
                mesh->AddColour(colour, 0);
                const float coord[2] = {u / scale, texV};
                mesh->AddTexCoord(coord, 0);
            }
        }

        // Two triangles per quad, a quad where the sea is.
        mHasSea = 0;
        const uint32_t stride = static_cast<uint32_t>(columns);
        const uint32_t corners[6] = {0, stride + 1, stride, 0, 1, stride + 1};
        mesh->SetGroupName(kSeaSubsetText);
        // ORIGINAL-BUG: the corners' world tiles live across the quads, and the first quad's are uninitialised: slot 14
        // writes nothing without a lot size (vf8_14 0x2fc310), leaving the previous quad's (0x2f9270-0x2f92c1).
        int32_t worldX[4], worldZ[4];
        for (int32_t r = 0; r < tilesZ; ++r) {
            uint32_t base = static_cast<uint32_t>(r) * stride;
            for (int32_t c = 0; c < tilesX; ++c, ++base) {
                // Wet: a corner tile the skirt terrain says is water, inside the skirt's rectangle (the first hit ends
                // that x's two z only).
                bool wet = false;
                for (int32_t i = 0; i < 2; ++i) {
                    const int32_t x = c + i;
                    for (int32_t j = 0; j < 2; ++j) {
                        const int32_t z = r + j;
                        if (static_cast<cITSNHoodTerrain *>(mSkirtTerrain)
                                ->IsVertexUnderWater(static_cast<uint32_t>(x), static_cast<uint32_t>(z)) &&
                            x >= mSkirtRect[0] && z >= mSkirtRect[1] && x <= mSkirtRect[2] && z <= mSkirtRect[3]) {
                            wet = true;
                            break;
                        }
                    }
                }
                using LotToWorld = void(__thiscall *)(void *, int32_t, int32_t, int32_t *, int32_t *);
                // The skirt's own cILotSkirt face (+8), vf8_14 0x2fc310 (ret 0x10).
                const void *const face = static_cast<cILotSkirt *>(this); // receiver: nTSSG::cILotSkirt
                As<ifaces::cILotSkirt>(face)->LotToWorldTile(c, r, &worldX[0], &worldZ[0]);
                As<ifaces::cILotSkirt>(face)->LotToWorldTile(c + 1, r, &worldX[1], &worldZ[1]);
                As<ifaces::cILotSkirt>(face)->LotToWorldTile(c + 1, r + 1, &worldX[2], &worldZ[2]);
                As<ifaces::cILotSkirt>(face)->LotToWorldTile(c, r + 1, &worldX[3], &worldZ[3]);
                const bool inSea = WorldPointInSea(worldX[0], worldZ[0]) && WorldPointInSea(worldX[1], worldZ[1]) &&
                                   WorldPointInSea(worldX[2], worldZ[2]) && WorldPointInSea(worldX[3], worldZ[3]);
                if (!inSea && !wet) continue;
                for (int32_t t = 0; t < 2; ++t) {
                    const uint32_t a = corners[3 * t] + base, b = corners[3 * t + 1] + base,
                                   d = corners[3 * t + 2] + base;
                    mesh->MarkUnknown();
                    mesh->AddPositionIndex(a);
                    mesh->AddPositionIndex(b);
                    mesh->AddPositionIndex(d);
                    mesh->AddNormalIndex(0);
                    mesh->AddNormalIndex(0);
                    mesh->AddNormalIndex(0);
                    mesh->AddTexCoordIndex(a, 0);
                    mesh->AddTexCoordIndex(b, 0);
                    mesh->AddTexCoordIndex(d, 0);
                    mesh->AddTexCoordIndex(a, 1);
                    mesh->AddTexCoordIndex(b, 1);
                    mesh->AddTexCoordIndex(d, 1);
                    mesh->CommitGroup();
                }
                mHasSea = 1;
            }
        }
        mesh->Finish();

        MakeObject(kShapeClass, &shape);
        if (!shape) goto released;
        shape->AddPart(static_cast<cIGZUnknown *>(mSeaBuilder), 0);
        com = GZCOM();
        if (auto *const old = mSeaShapes.Get()) {
            mSeaShapes = nullptr;
            old->Release();
        }
        com->GetClassObject(kShapeRefNodeClass, kShapeRefIid, mSeaShapes.Out());
        nGZSceneGraph::BindNamedBuilderItems(kSeaPlainText, static_cast<cIGZUnknown *>(mSeaBuilder),
                                             reinterpret_cast<cIGZUnknown *>(shape));
        // ORIGINAL-BUG: the shape-reference node is not checked (0x2f95ff): a refused create faults here.
        mSeaShapes->AddShape(shape);
        mRenderGroup->AddChild(mSeaShapes);

        // Told of the water reflection setting.
        ScopedRef notifier{nullptr};
        if (cIGZFrameWork *const framework = RZFramework())
            framework->GetSystemService(kSettingsId, cIGZPropertyManagerString::kIid,
                                                                   &notifier.mObject);
        {
            GZServiceString key(kWaterReflectionText);
            gz::AnyBoolean value(1);
            // ORIGINAL-BUG: the property manager is not checked (0x2f9678): without one this faults.
            As<cIGZPropertyManagerString>(notifier.mObject)
                ->AddNotification(reinterpret_cast<cIGZMessageTarget2 *>(reinterpret_cast<uint8_t *>(this) +
                                                                          kMessageTargetOffset),
                                  kReflectionMessage, &key, static_cast<cIGZAny *>(&value));
        }
        mWatchingReflection = 1;
        ConfigureOceanReflection();
        result = true;
        notifier.ReleaseObject();
    }
released:
    if (shape) shape->Release();
    if (bounds) bounds->Release();
    if (mesh) mesh->Release();
    if (area) area->Release();
    return result;
}

} // namespace nTSSG
