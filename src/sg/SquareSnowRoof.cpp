// The square snow roofs' slot 14, 19 and 24 bodies (lane 261117l, scenegraph row LT3g; src/sg/SnowRoofFaces.h). Built
// for speed (/O2), as the originals; the floats in the image's SSE operand order (world/RoofMath.h). Slot 14's walk and
// the world and triangle helpers are shared with the other square snow classes' slot 14 (src/sg/SquareSnowTopFaces.h,
// src/sg/RoofFaceHelpers.h; lane 261117p).
#include "sg/SnowRoofFaces.h"

#include "sg/SgSystemService.h"
#include "sg/RoofGlobals.h"
#include "sg/cShape.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cBaseSGRoof.h"
#include "ifaces/cIIndexedMeshBuilder.h"
#include "ifaces/cIShape.h"
#include "ifaces/cIShapeRefNode.h"
#include "ifaces/cRoofManager.h"
#include "ifaces/cTSSGSystem.h"
#include "sg/SquareSnowTopFaces.h"

#include "game/game.h"
#include "game/vtable.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "world/RoofMath.h"
#include "world/cBaseRoofType.h"
#include "world/cWorldDB.h"

#include <cstdint>

namespace nTSSG {

namespace {

using nGZSceneGraph::cIIndexedMeshBuilder;
using nTSWorld::tRoofObject;
using nTSWorld::roof::AddS;
using nTSWorld::roof::MulS;
using nTSWorld::roof::SubS;
using snowtop::BuildArgs;
using snowtop::BuildTriangle;
using snowtop::Cell;
using snowtop::kHalf;
using snowtop::Kept;
using snowtop::Third;

constexpr float kTopOffset = 0.42f; // 0xdb1dc4

// The gable's cell: SnowGridSide asked; off the grid the middles are the kept edge's middle.
void GableCell(const tRoofObject &roof, const Cell &cell, const BuildArgs &build)
{
    const float x0 = cell.x0, y0 = cell.y0, x1 = cell.x1, y1 = cell.y1;
    const uint32_t side = SnowGridSide(static_cast<float>(cell.column), static_cast<float>(cell.row),
                                       static_cast<float>(build.xs), static_cast<float>(build.ys), snowtop::kSnowInset);
    // The cell's corners: c00 the near one, c10 one column on, c01 one row on, c11 both.
    const float c00[2] = {x0, y0};
    const float c01[2] = {x0, y1};
    const float c11[2] = {x1, y1};
    float c10[2] = {x1, y0};
    // Off the grid's x sides the kept edge runs to c01 instead (c10 itself takes its place, as in the image).
    if (side == 1 || side == 3) c10[0] = x0, c10[1] = y1;
    const float edgeMid[2] = {MulS(AddS(c10[0], x0), kHalf), MulS(AddS(y0, c10[1]), kHalf)};
    float heightFirst, heightSecond; // the cover tests' heights, written and never read

    if (cell.even) {
        // Split along c00 - c11: the triangle on the c01 side first, then the one on the c10 side.
        float first[2] = {Third(AddS(AddS(x1, x0), x0)), Third(AddS(AddS(y0, y1), y1))};
        float second[2] = {Third(AddS(AddS(c10[0], x0), x1)), Third(AddS(y1, AddS(y0, c10[1])))};
        if (side != 0) first[0] = second[0] = edgeMid[0], first[1] = second[1] = edgeMid[1];
        const bool keepFirst = Kept(roof, first, &heightFirst, side, c00, c11, c01, c00, c10);
        const bool keepSecond = Kept(roof, second, &heightSecond, side, c00, c10, c11, c00, c10);
        if (keepFirst) BuildTriangle<cSnowEvenTriangleFirst>(build, cell.column, cell.row);
        if (keepSecond) BuildTriangle<cSnowEvenTriangleSecond>(build, cell.column, cell.row);
    } else {
        // Split along c10 - c01: the triangle at c00 first, then the one at c11.
        float first[2] = {Third(AddS(AddS(c10[0], x0), x0)), Third(AddS(y1, AddS(y0, c10[1])))};
        float second[2] = {Third(AddS(AddS(x1, c10[0]), x0)), Third(AddS(y1, AddS(c10[1], y1)))};
        if (side != 0) first[0] = second[0] = edgeMid[0], first[1] = second[1] = edgeMid[1];
        const bool keepFirst = Kept(roof, first, &heightFirst, side, c00, c10, c01, c00, c10);
        const bool keepSecond = Kept(roof, second, &heightSecond, side, c10, c11, c01, c00, c10);
        if (keepFirst) BuildTriangle<cSnowOddTriangleFirst>(build, cell.column, cell.row);
        if (keepSecond) BuildTriangle<cSnowOddTriangleSecond>(build, cell.column, cell.row);
    }
}

} // namespace

void cGridSnowRoof::AddGableSnowFaces(const tRoofObject &roof, cIIndexedMeshBuilder *mesh,
                                       uint32_t positionBase, uint32_t normalIndex)
{
    WalkSnowGrid(roof, mesh, positionBase, normalIndex, GableCell);
}

void cGridSnowRoof::BuildGableSnowMesh(cIIndexedMeshBuilder *mesh, const float &elevation)
{
    ifaces::cIIndexedMeshBuilder *builder = As<ifaces::cIIndexedMeshBuilder>(mesh);
    builder->Reset(false);
    const float base = elevation; // after the reset
    AddGridPositions(mesh, 0.0f, 0.0f, SubS(kTopOffset, base));
    builder->SetGroupName(roofdata::kFirstSubset);
    AddTopFaces(mesh, 0u, 0u);
    builder->Finish();
}

void cGridSnowRoof::Rebuild()
{
    ClearParts();
    AddBuilders();
    BuildSnowMesh(mMeshBuilder); // the builder read after AddBuilders
    const tRoofObject *object = GetRoofObject();
    void *manager = As<ifaces::cTSSGSystem>(GetCachedStateService())->GetRoofManager();
    void *node = As<ifaces::cRoofManager>(manager)->GetLevelNode(object->mLevel);
    if (node) As<cIGZUnknown>(node)->AddRef();
    // ORIGINAL-BUG: 0x3eea4f hands the shape over without testing the node it has just tested for its AddRef.
    As<ifaces::cIShapeRefNode>(node)->HookAddShape(As<ifaces::cIShape>(mShape));
    // The shape (mShape, read again for each call): its 32-byte state copied out, its flag cleared when the copy's
    // +0x10 is set, the geometry node set, the snow's material bound to the top's subset.
    auto shape = [this] { return As<ifaces::cIShape>(mShape); };
    nGZSceneGraph::cShapeLodInfo state;
    const auto *info = static_cast<const nGZSceneGraph::cShapeLodInfo *>(shape()->GetRenderInfo(&state));
    if (info->mPartCount) shape()->RemovePart(0);
    shape()->AddPart(mGeometryNode, 0);
    shape()->BindMaterial(roofdata::kRoofSnowMaterial, roofdata::kFirstSubset);
    if (node) As<cIGZUnknown>(node)->Release();
}

} // namespace nTSSG
