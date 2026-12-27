// The scene graph's half gable roofs (src/sg/cHalfGableRoof.h; lane 261116k, row LT3f of docs/subsystems/scenegraph.md).
// Built for speed (/O2), as the original; the floats in the image's SSE operand order (world/RoofMath.h). Slot 14 is in
// src/sg/cGableRoof.cpp.
#include "sg/cHalfGableRoof.h"
#include "sg/RoofGlobals.h"

#include "game/vtable.h"
#include "ifaces/cIIndexedMeshBuilder.h"
#include "ifaces/tRoofObject.h"
#include "misc/ClassesRound3.h"
#include "world/RoofMath.h"
#include "world/cBaseRoofType.h"

#include <cstdint>

namespace nTSSG {

static_assert(sizeof(cHalfGableRoof) == cGableRoof::kSize);
static_assert(sizeof(cPagodaHalfGableRoof) == cGableRoof::kSize);

namespace {

using nGZSceneGraph::cIIndexedMeshBuilder;
using nTSWorld::tRoofObject;
using nTSWorld::roof::SubS;

} // namespace

cHalfGableRoof::cHalfGableRoof(uint32_t id, const nTSWorld::tRoofCorner &first, const nTSWorld::tRoofCorner &second,
                               uint8_t hasEaves, int32_t type)
    : cSceneRoof(id, first, second, type)
{
    BuildRoof(id, hasEaves);
}

cHalfGableRoof::~cHalfGableRoof() { ClearParts(); }

void cHalfGableRoof::Rebuild()
{
    ClearParts();
    AddBuilders();
    BuildMesh(mMeshBuilder); // 0x3eb440, called directly
    AttachGableSubsets();
}

void cHalfGableRoof::BuildMesh(cIIndexedMeshBuilder *mesh)
{
    auto *builder = As<ifaces::cIIndexedMeshBuilder>(mesh);
    const auto *object = GetRoofObject();
    const uint32_t xs = static_cast<uint32_t>(As<ifaces::tRoofObject>(object)->XVertexCount());
    const uint32_t ys = static_cast<uint32_t>(As<ifaces::tRoofObject>(object)->YVertexCount());
    GetHeights(); // the answer unused
    const bool risesY = object->mNoEavesY != 0;
    const bool risesX = object->mNoEavesX != 0;
    const bool alongY = object->mRidgeAlongX != 0;
    const float base = mBaseElevation;

    builder->Reset(false);
    AddGridPositions(mesh, 0.0f, 0.0f, SubS(0.42f, base));        // 0xdb1dc4
    AddGridPositions(mesh, 0.0f, 0.0f, SubS(0.5075f, base));      // 0xdc1f30
    AddGridPositions(mesh, 0.0f, 0.0f, SubS(0.669999957f, base)); // 0xdc1f34

    // The slope's normals (0 the top, 1 the under side): along y by noEavesY, else along x by noEavesX.
    constexpr float s = 0.70710677f; // 0x3f3504f3
    float top[3], under[3];
    if (alongY) {
        const float y = risesY ? -s : s;
        top[0] = 0, top[1] = y, top[2] = s;
        under[0] = 0, under[1] = -y, under[2] = -s;
    } else {
        const float x = risesX ? -s : s;
        top[0] = x, top[1] = 0, top[2] = s;
        under[0] = -x, under[1] = 0, under[2] = -s;
    }
    builder->AddNormal(top);
    builder->AddNormal(under);
    // Then the four sides' (-x, -y, +x, +y).
    static constexpr float kSides[4][3] = {{-1, 0, 0}, {0, -1, 0}, {1, 0, 0}, {0, 1, 0}};
    for (const auto &n : kSides) {
        const float copy[3] = {n[0], n[1], n[2]};
        builder->AddNormal(copy);
    }
    AddGridTexCoords(mesh);

    const uint32_t n = xs * ys;
    builder->SetGroupName(roofdata::kFirstSubset);
    AddTopFaces(mesh, 0u, 0u);
    builder->SetGroupName(roofdata::kLowerSubset);
    AddTopFaces(mesh, 2 * n, 1u);
    builder->SetGroupName(roofdata::kRoofUpperStripSubset);
    AddEdgeFaces(mesh, n, 2u, 0u);
    builder->SetGroupName(roofdata::kRoofStripSubset);
    AddEdgeFaces(mesh, n, 2u, n);
    builder->Finish();
}

cPagodaHalfGableRoof::cPagodaHalfGableRoof(uint32_t id, const nTSWorld::tRoofCorner &first,
                                           const nTSWorld::tRoofCorner &second, uint8_t)
    : cHalfGableRoof(id, first, second, 1, 0x12) {}

cPagodaHalfGableRoof::~cPagodaHalfGableRoof() { ClearParts(); }

} // namespace nTSSG
