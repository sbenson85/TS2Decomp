// nTSSG::cBaseSGRoof's grid helpers and DetachShape (src/sg/cBaseSGRoof.h): the slots that read the roof object
// (misc/ClassesRound3.h, which the scene-graph node headers in cBaseSGRoof.cpp clash with). Built for speed (/O2), as
// the original.
#include "sg/cBaseSGRoof.h"

#include "game/game.h"
#include "game/vtable.h"
#include "misc/ClassesRound3.h"
#include "misc/X87.h"
#include "sg/SgSystemService.h"
#include "world/RoofMath.h"
#include "world/cBaseDiagonalRoof.h"
#include "world/cBaseRoofType.h"

#include "gz/cIGZUnknown.h"
#include "sg/RoofGlobals.h"

#include <cmath>
#include <cstring>
#include "world/WorldService.h"
#include "world/cWorldDB.h"
#include "world/cWorldRoof.h"
#include "ifaces/cIIndexedMeshBuilder.h"
#include "ifaces/cIShape.h"
#include "ifaces/cIShapeRefNode.h"
#include "ifaces/tRoofObject.h"
#include "ifaces/cRoofManager.h"
#include "ifaces/cTSSGSystem.h"

namespace nTSSG {

static_assert(offsetof(cBaseSGRoof, mMeshBuilder) == 0x8);
static_assert(offsetof(cBaseSGRoof, mShape) == 0xc);
static_assert(offsetof(cBaseSGRoof, mGeometryNode) == 0x10);
static_assert(sizeof(cBaseSGRoof) == 0x14);

namespace {

using nGZSceneGraph::cIIndexedMeshBuilder;
using nGZSceneGraph::cIShape;
using nTSWorld::tRoofObject;
using nTSWorld::roof::AddS;
using nTSWorld::roof::FromUnsigned;
using nTSWorld::roof::MulS;
using nTSWorld::roof::SubS;

constexpr float kHalf = 0.5f;                  // 0xd9c694
constexpr float kRootTwo = 1.4142135f;         // 0xdc1f38 (0x3fb504f3)
constexpr float kTexCoordGrid = 102.4f;        // 0xdc1f50
constexpr float kTexCoordScale = 0.001953125f; // 0xdc1f20: 1 / 512
constexpr float kThree = 3.0f;                 // 0xd9ff30
constexpr float kFour = 4.0f;                  // 0xda03e4
constexpr float kFive = 5.0f;                  // 0xda8654

// The mesh builder's own interface for the face the caller hands in (the class is sg/cIndexedMeshBuilder.h, whose node
// headers clash with misc/ClassesRound3.h, so the generated interface stands in).
ifaces::cIIndexedMeshBuilder *Builder(cIIndexedMeshBuilder *mesh) { return As<ifaces::cIIndexedMeshBuilder>(mesh); }

float PitchOf(const tRoofObject *roofObject)
{
    float pitch;
    std::memcpy(&pitch, &roofObject->mPitch, sizeof(pitch));
    return pitch;
}

} // namespace

void cBaseSGRoof::InitializeRoof(nTSWorld::cBaseRoofType &type, uint32_t id, uint8_t hasEaves)
{
    auto *roofs = static_cast<nTSWorld::cIWorldRoof *>(worldsvc::CachedWorldDB()->GetRoofs());
    type.mPitch = roofs->GetRoof(static_cast<int32_t>(id))->mPitch;
    type.mHasEaves = hasEaves;
    cBaseSGRoof::CreateParts();
}

void cBaseSGRoof::AddGridPositions(cIIndexedMeshBuilder *mesh, float x, float y, float z)
{
    // receiver: nTSSG::cBaseSGRoof (this, through the subclass's own vtable): slot 18 its roof object.
    const tRoofObject *roofObject = GetRoofObject();
    const float minX = roofObject->GetMinX();
    const float minY = roofObject->GetMinY();
    const uint32_t xs = static_cast<uint32_t>(As<ifaces::tRoofObject>(roofObject)->XVertexCount()); // receiver: nTSWorld::tRoofObject (its own vtable, 0xe03cf0)
    const uint32_t ys = static_cast<uint32_t>(As<ifaces::tRoofObject>(roofObject)->YVertexCount()); // receiver: nTSWorld::tRoofObject
    const float pitch = PitchOf(roofObject);
    // receiver: nTSSG::cBaseSGRoof (this, through the subclass's own vtable): slot 17 the heights, a record whose first word is the
    // vertex heights (x fastest), read again for every vertex.
    const auto *heights = GetHeights();

    for (uint32_t row = 0; row < ys; ++row) {
        if (xs == 0) continue;
        const float py = SubS(AddS(MulS(FromUnsigned(row), kHalf), minY), y);
        for (uint32_t column = 0; column < xs; ++column) {
            const float vertexHeight = (*heights)[row * xs + column];
            const double drop = nTSWorld::RoofEavesDrop(pitch);
            const float raised = SubS(MulS(pitch, vertexHeight), z);
            // The x87 sum of the drop (st0) and the float, stored as a float.
            const float pz = static_cast<float>(x87::Rounded(drop + static_cast<double>(raised)));
            float point[3] = {SubS(AddS(MulS(FromUnsigned(column), kHalf), minX), x), py, pz};
            // receiver: nGZSceneGraph::cIIndexedMeshBuilder (the face handed in): slot 9 AddPosition
            Builder(mesh)->AddPosition(point);
        }
    }
}

void cBaseSGRoof::AddDiagonalGridPositions(const nTSWorld::cBaseRoofType *roofType, cIIndexedMeshBuilder *mesh,
                                           float x, float y, float z)
{
    const tRoofObject *roofObject = static_cast<const tRoofObject *>(roofType);
    const auto *diagonal = static_cast<const nTSWorld::cBaseDiagonalRoof *>(roofType);
    const float scale = MulS(MulS(PitchOf(roofObject), kRootTwo), kHalf);
    const uint32_t xs = static_cast<uint32_t>(As<ifaces::tRoofObject>(roofObject)->XVertexCount()); // receiver: nTSWorld::tRoofObject (its own vtable, 0xe03cf0)
    const uint32_t ys = static_cast<uint32_t>(As<ifaces::tRoofObject>(roofObject)->YVertexCount()); // receiver: nTSWorld::tRoofObject
    // receiver: nTSSG::cBaseSGRoof (this, through the subclass's own vtable): slot 17 the heights (as in AddGridPositions).
    const auto *heights = GetHeights();
    const float *matrix = roofdata::kDiagonalStep;

    for (uint32_t row = 0; row < ys; ++row) {
        if (xs == 0) continue;
        const float rowF = FromUnsigned(row);
        for (uint32_t column = 0; column < xs; ++column) {
            const float pz = SubS(MulS(scale, (*heights)[row * xs + column]), z);
            const float columnF = FromUnsigned(column);
            // The matrix and the roof type's origin, read again for every vertex.
            const float px = SubS(AddS(AddS(MulS(columnF, matrix[0]), diagonal->mCorner[1][0]), MulS(rowF, matrix[2])), x);
            const float py = SubS(AddS(AddS(MulS(columnF, matrix[1]), diagonal->mCorner[1][1]), MulS(rowF, matrix[3])), y);
            float point[3] = {px, py, pz};
            // receiver: nGZSceneGraph::cIIndexedMeshBuilder (the face handed in): slot 9 AddPosition
            Builder(mesh)->AddPosition(point);
        }
    }
}

void cBaseSGRoof::AddGridTexCoords(cIIndexedMeshBuilder *mesh)
{
    const float step = static_cast<float>(std::floor(static_cast<double>(kTexCoordGrid)));
    const float twice = (step + step) * kTexCoordScale;
    const float thrice = (step * kThree) * kTexCoordScale;
    const float fourfold = (step * kFour) * kTexCoordScale;
    const float once = step * kTexCoordScale;
    const float coords[10] = {0.0f,  once,     once,     twice, twice, thrice, thrice, fourfold, fourfold,
                              (step * kFive) * kTexCoordScale};
    for (uint32_t row = 0; row < 10; ++row) {
        for (uint32_t column = 0; column < 10; ++column) {
            float coord[2] = {coords[column], coords[row]};
            // receiver: nGZSceneGraph::cIIndexedMeshBuilder (the face handed in): slot 11 AddTexCoord
            Builder(mesh)->AddTexCoord(coord, 0u);
        }
    }
}

void cBaseSGRoof::DetachShape()
{
    // receiver: nTSSG::cBaseSGRoof (this, through the subclass's own vtable): slot 18 its roof object.
    const tRoofObject *roofObject = GetRoofObject();
    void *system = GetCachedStateService();
    // receiver: nTSSG::cTSSGSystem (the cell 0x10cc458's word): slot 58 returns its nTSSG::cRoofManager (+0xb8).
    void *manager = As<ifaces::cTSSGSystem>(system)->GetRoofManager();
    // receiver: nTSSG::cRoofManager (vtable 0xdb7cb8): slot 9 (0x313be0) the node for a level, not counted.
    void *node = As<ifaces::cRoofManager>(manager)->GetLevelNode(roofObject->mLevel);
    // receiver (the three calls below): the roof manager's level node, an uncounted entry of its per-level array (class
    // unknown; a cIGZUnknown, slots 1 and 2 AddRef and Release); slot 95 RemoveShape takes the shape out.
    if (node) As<cIGZUnknown>(node)->AddRef();
    if (node) As<ifaces::cIShapeRefNode>(node)->HookRemoveShape(As<ifaces::cIShape>(mShape));
    if (node) As<cIGZUnknown>(node)->Release();
}

} // namespace nTSSG
