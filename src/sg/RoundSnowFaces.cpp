// Slot 19 of the round snow roofs (cOctogonalRoofSnow 0x3efc50, cConicalRoofSnow 0x3ee320, cDomeRoofSnow 0x3ef070;
// src/sg/SquareSnowRoofTypes.h; lane 261118f, scenegraph row LT3g3): the snow rebuilt. The roof's slots 8, 7 and 18
// as cBaseSGRoofSnow::RebuildSnow's (src/sg/SquareSnowRoof.cpp); then the footprint's radius (half the diagonal of the
// roof object's extent), the pitch, the centre on the ground (0.42 under GroundHeightAt at the object's first corner)
// and, for the conical and dome, a segment count (the turn's length rounded, at least 48), handed to the class's own
// mesh writer (src/sg/RoundSnowMesh.cpp, lane 261118h); then the level node takes the shape, the shape's state is
// read, its geometry node set and the snow subset bound to it. Built for speed (/O2), as the originals; the
// SSE floats in the image's operand order (world/RoofMath.h), the x87 parts at the thread's precision (misc/X87.h).
#include "sg/SquareSnowRoofTypes.h"

#include "sg/RoofFaceHelpers.h"
#include "sg/RoofGlobals.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cBaseSGRoof.h"
#include "ifaces/cIShape.h"
#include "ifaces/cIShapeRefNode.h"
#include "ifaces/cRoofManager.h"
#include "ifaces/cTSSGSystem.h"
#include "sg/SGUtilities.h"
#include "sg/cShape.h"
#include "sg/SgSystemService.h"

#include "compgeom/ConvexMath.h"
#include "game/game.h"
#include "game/vtable.h"
#include "misc/ClassesRound3.h"
#include "misc/X87.h"
#include "world/RoofMath.h"
#include "world/WorldHeights.h"
#include "world/cWorldDB.h"

#include <cmath>
#include <cstdint>
#include <cstring>

namespace nTSSG {

namespace {

using nGZSceneGraph::cIIndexedMeshBuilder;
using nTSWorld::tRoofObject;
using nTSWorld::roof::AddS;
using nTSWorld::roof::MulS;
using nTSWorld::roof::SubS;

constexpr float kHalf = 0.5f;               // 0xd9c694
constexpr float kOne = 1.0f;                // 0xd9c698
constexpr float kTurn = 6.2831855f;         // 0xda20f0 (0x40c90fdb)
constexpr float kRoundBias = 12582912.0f;   // 0xd9ff00 (1.5 * 2^23: the float's low bits then hold the integer)
constexpr uint32_t kBiasBits = 0xb4c00000u; // minus the bias's bits (0x4b400000), as a wrapped add
constexpr uint32_t kMinSegments = 48;
constexpr double kGroundOffset = static_cast<double>(0.42f); // 0xdb1dc4 (fsub dword: the float widened)

// The centre the mesh writers take by value (12 bytes on the stack): the footprint's middle and the ground under it.
using SnowCentre = RoundSnowCentre;

// One span of the footprint: max - min on the x87 (fsubr of the stored max), stored as a float. Both are floats, so
// the x87's result is the double's at the thread's precision; of two NaNs the x87's pick.
float Span(float max, float min)
{
    const double a = static_cast<double>(max), b = static_cast<double>(min);
    return static_cast<float>(x87::Rounded((a != a && b != b) ? nGZCompGeom::convex::X87Pick(a, b) : a - b));
}

// The footprint's half diagonal, from the first round of getters: MaxX, MinX, MaxY, MinY.
struct Radius {
    float dx; // the x span (the octagonal's writer takes it less one)
    float r0; // the full diagonal
};
Radius Diagonal(const tRoofObject &object)
{
    const float maxX = object.GetMaxX();
    const float dx = Span(maxX, object.GetMinX());
    const float maxY = object.GetMaxY();
    const float dy = Span(maxY, object.GetMinY());
    const float sum = AddS(MulS(dy, dy), MulS(dx, dx));
    // A sum of squares is never below zero (the original's call for negatives is never taken); NaN stays NaN.
    return {dx, static_cast<float>(std::sqrt(static_cast<double>(sum)))};
}

// The centre, from the second round of getters (MinX, MinY, MaxX, MaxY) and the ground at the object's first corner
// (x, y, level: +8), less 0.42 on the x87.
SnowCentre Centre(const tRoofObject &object)
{
    const float minX = object.GetMinX();
    const float minY = object.GetMinY();
    const float maxX = object.GetMaxX();
    const float maxY = object.GetMaxY();
    const nTSWorld::WorldPoint corner{object.mX0, object.mY0, static_cast<int32_t>(object.mLevel)};
    const double ground = worldheights::GroundHeightAt(&corner);
    const float z = static_cast<float>(x87::Rounded(ground - kGroundOffset));
    return {MulS(AddS(maxX, minX), kHalf), MulS(AddS(maxY, minY), kHalf), z};
}

// The segments round the turn of radius r: r * 2pi rounded by the bias trick (the float's bits less the bias's,
// wrapped), one less when that one less is the turn exactly; at least 48 (unsigned compare).
uint32_t SegmentCount(float r)
{
    const float turn = MulS(r, kTurn);
    const float biased = AddS(AddS(turn, kHalf), kRoundBias);
    uint32_t n;
    std::memcpy(&n, &biased, sizeof n);
    n += kBiasBits;
    if (static_cast<float>(static_cast<int32_t>(n - 1)) == turn) n = n - 1;
    return n > kMinSegments ? n : kMinSegments;
}

// The level node held while it takes the shape: added before, released at the end and when the call unwinds (a
// release that throws ends the program: the image's frame marks it so).
struct NodeHold {
    void *node;
    explicit NodeHold(void *n) : node(n)
    {
        if (node) As<cIGZUnknown>(node)->AddRef(); // the roof manager's level node
    }
    ~NodeHold()
    {
        if (node) As<cIGZUnknown>(node)->Release();
    }
    NodeHold(const NodeHold &) = delete;
    NodeHold &operator=(const NodeHold &) = delete;
};

// The common tail: the level's node takes the shape, the shape's state and geometry node, the snow subset bound.
void AttachSnow(cBaseSGRoofSnow *gable, const tRoofObject &object)
{
    void *manager = As<ifaces::cTSSGSystem>(GetCachedStateService())->GetRoofManager();
    const NodeHold hold(As<ifaces::cRoofManager>(manager)->GetLevelNode(object.mLevel));
    // ORIGINAL-BUG: 0x3ee52d / 0x3ef266 / 0x3efe0a hand the shape over without testing the node it has just tested for its AddRef.
    As<ifaces::cIShapeRefNode>(hold.node)->HookAddShape(As<ifaces::cIShape>(gable->mShape));
    // The shape (mShape, read again for each call): its state copied out, its flag cleared when the copy's part count
    // is set, the geometry node set.
    auto shape = [gable] { return As<ifaces::cIShape>(gable->mShape); };
    nGZSceneGraph::cShapeLodInfo state;
    const auto *info = static_cast<const nGZSceneGraph::cShapeLodInfo *>(shape()->GetRenderInfo(&state));
    if (info->mPartCount) shape()->RemovePart(0);
    shape()->AddPart(gable->mGeometryNode, 0);
    nGZSceneGraph::BindNamedBuilderItems(roofdata::kRoofSnowMaterial,
                                         As<cIGZUnknown>(gable->mGeometryNode), As<cIGZUnknown>(gable->mShape));
}

// The head every body shares: the parts cleared, the builders added, then the roof object.
const tRoofObject &Begin(cBaseSGRoofSnow *gable)
{
    ifaces::cBaseSGRoof *roof = As<ifaces::cBaseSGRoof>(gable);
    roof->ClearParts();
    roof->AddBuilders();
    return *static_cast<const tRoofObject *>(roof->GetRoofObject());
}

} // namespace

void cConicalRoofSnow::Rebuild()
{
    const tRoofObject &object = Begin(this);
    const float r = MulS(Diagonal(object).r0, kHalf);
    const float rise = MulS(r, mPitch);
    const SnowCentre centre = Centre(object);
    const uint32_t count = SegmentCount(r);
    WriteConeSnowMesh(r, rise, mMeshBuilder, centre, count);
    AttachSnow(this, object);
}

void cOctogonalRoofSnow::Rebuild()
{
    const tRoofObject &object = Begin(this);
    const Radius radius = Diagonal(object);
    const float rise = MulS(MulS(radius.r0, kHalf), mPitch);
    const SnowCentre centre = Centre(object);
    WriteOctagonSnowMesh(rise, SubS(radius.dx, kOne), mMeshBuilder, centre);
    AttachSnow(this, object);
}

void cDomeRoofSnow::Rebuild()
{
    const tRoofObject &object = Begin(this);
    const float r = MulS(Diagonal(object).r0, kHalf);
    const SnowCentre centre = Centre(object);
    const uint32_t count = SegmentCount(r);
    WriteDomeSnowMesh(r, mMeshBuilder, centre, count);
    AttachSnow(this, object);
}

} // namespace nTSSG
