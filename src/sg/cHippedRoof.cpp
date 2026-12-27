// The scene graph's plain hipped, half hipped, mansard and pagoda hipped roofs (src/sg/cHippedRoof.h; lane 261212p,
// row WL-RF2a of docs/subsystems/world-lot.md). Built for speed (/O2), as the original; the floats in the image's SSE
// operand order (world/RoofMath.h). Slot 14 is in src/sg/cGableRoof.cpp.
#include "sg/cHippedRoof.h"
#include "sg/RoofGlobals.h"

#include "game/vtable.h"
#include "ifaces/cIIndexedMeshBuilder.h"
#include "ifaces/tRoofObject.h"
#include "misc/ClassesRound3.h"
#include "world/RoofMath.h"
#include "world/cBaseDiagonalRoof.h"
#include "world/cBaseRoofType.h"

#include <cstddef>
#include <cstdint>

namespace nTSSG {

static_assert(sizeof(cHippedRoof) == 0x64 && sizeof(cHippedRoof) == cHippedRoof::kSize);
static_assert(sizeof(cHalfHippedRoof) == 0x64 && sizeof(cHalfHippedRoof) == cHalfHippedRoof::kSize);
static_assert(sizeof(cMansardRoof) == 0x64 && sizeof(cMansardRoof) == cMansardRoof::kSize);
static_assert(sizeof(cPagodaHippedRoof) == 0x64);

namespace {

using nGZSceneGraph::cIIndexedMeshBuilder;
using nTSWorld::tRoofObject;
using nTSWorld::roof::SubS;

constexpr float s = 0.70710677f; // 0x3f3504f3

// The top's slope normals, then the under side's (as many again): the lower subset's normals start at the half.
constexpr float kHippedSlopes[8][3] = {
    {0, -s, s}, {0, s, s}, {-s, 0, s}, {s, 0, s}, {0, s, -s}, {0, -s, -s}, {s, 0, -s}, {-s, 0, -s},
};
// The mansard's four sides as MansardNormalSlopeIndex numbers them, then its flat top.
constexpr float kMansardSlopes[10][3] = {
    {0, -s, s}, {-s, 0, s}, {0, s, s}, {s, 0, s}, {0, 0, 1}, {0, s, -s}, {s, 0, -s}, {0, -s, -s}, {-s, 0, -s}, {0, 0, -1},
};

// 0x3eb770 (hipped, half hipped, pagoda hipped) and 0x3eba80 (mansard): three layers of grid positions, the slope
// normals, the four sides' (-x, -y, +x, +y), the texture coordinates, then the top, the under side and the two edge
// strips in their subsets.
template <class Roof, size_t kSlopes>
void BuildSlopedMesh(Roof &roof, cIIndexedMeshBuilder *mesh, const float (&slopes)[kSlopes][3])
{
    auto *builder = As<ifaces::cIIndexedMeshBuilder>(mesh);
    const tRoofObject *object = roof.GetRoofObject();
    const uint32_t xs = static_cast<uint32_t>(As<ifaces::tRoofObject>(object)->XVertexCount()); // receiver: nTSWorld::tRoofObject (its own vtable)
    const uint32_t ys = static_cast<uint32_t>(As<ifaces::tRoofObject>(object)->YVertexCount()); // receiver: nTSWorld::tRoofObject
    roof.GetHeights(); // the answer unused
    const float base = roof.mBaseElevation;

    // receiver (mesh calls): nGZSceneGraph::cIIndexedMeshBuilder (the mesh handed in), through its own vtable.
    builder->Reset(false);
    roof.AddGridPositions(mesh, 0.0f, 0.0f, SubS(0.42f, base));        // 0xdb1dc4
    roof.AddGridPositions(mesh, 0.0f, 0.0f, SubS(0.5075f, base));      // 0xdc1f30
    roof.AddGridPositions(mesh, 0.0f, 0.0f, SubS(0.669999957f, base)); // 0xdc1f34

    for (const auto &n : slopes) {
        const float copy[3] = {n[0], n[1], n[2]};
        builder->AddNormal(copy);
    }
    static constexpr float kSides[4][3] = {{-1, 0, 0}, {0, -1, 0}, {1, 0, 0}, {0, 1, 0}};
    for (const auto &n : kSides) {
        const float copy[3] = {n[0], n[1], n[2]};
        builder->AddNormal(copy);
    }
    roof.AddGridTexCoords(mesh);

    const uint32_t n = xs * ys;
    builder->SetGroupName(roofdata::kFirstSubset);
    roof.AddTopFaces(mesh, 0u, 0u);
    builder->SetGroupName(roofdata::kLowerSubset);
    roof.AddTopFaces(mesh, 2 * n, uint32_t{kSlopes / 2});
    builder->SetGroupName(roofdata::kRoofUpperStripSubset);
    roof.AddEdgeFaces(mesh, n, uint32_t{kSlopes}, 0u);
    builder->SetGroupName(roofdata::kRoofStripSubset);
    roof.AddEdgeFaces(mesh, n, uint32_t{kSlopes}, n);
    builder->Finish();
}

// 0x3ef6e0 / 0x3ef850: the parts cleared, new builders, the mesh written, then the level's subsets attached.
template <class Roof> void RebuildSloped(Roof &roof)
{
    roof.ClearParts();
    roof.AddBuilders();
    roof.BuildMesh(roof.mMeshBuilder); // called directly
    roof.AttachGableSubsets();
}

} // namespace

uint32_t MansardNormalSlopeIndex(const float *normal)
{
    if (-0.1f > normal[1]) return 0; // 0xdbe750
    if (-0.1f > normal[0]) return 1;
    if (normal[1] > 0.1f) return 2;  // 0xda74f0
    return normal[0] > 0.1f ? 3 : 4;
}

// --- cHippedRoof ---

cHippedRoof::cHippedRoof(uint32_t id, const nTSWorld::tRoofCorner &first, const nTSWorld::tRoofCorner &second,
                         uint8_t hasEaves, int32_t type)
    : cSceneRoof(id, first, second, type)
{
    BuildRoof(id, hasEaves);
}

cHippedRoof::~cHippedRoof() { ClearParts(); }

void cHippedRoof::Rebuild() { RebuildSloped(*this); }

void cHippedRoof::BuildMesh(cIIndexedMeshBuilder *mesh) { BuildSlopedMesh(*this, mesh, kHippedSlopes); }

// --- cHalfHippedRoof ---

cHalfHippedRoof::cHalfHippedRoof(uint32_t id, const nTSWorld::tRoofCorner &first,
                                 const nTSWorld::tRoofCorner &second, uint8_t hasEaves)
    : cSceneRoof(id, first, second)
{
    BuildRoof(id, hasEaves);
}

cHalfHippedRoof::~cHalfHippedRoof() { ClearParts(); }

void cHalfHippedRoof::Rebuild() { RebuildSloped(*this); }

void cHalfHippedRoof::BuildMesh(cIIndexedMeshBuilder *mesh) { BuildSlopedMesh(*this, mesh, kHippedSlopes); }

// --- cMansardRoof ---

cMansardRoof::cMansardRoof(uint32_t id, const nTSWorld::tRoofCorner &first, const nTSWorld::tRoofCorner &second,
                           uint8_t hasEaves)
    : cSceneRoof(id, first, second)
{
    // Unlike its siblings the mansard does not fetch its roof's pitch from the world: the type's own stays.
    mHasEaves = hasEaves;
    cBaseSGRoof::CreateParts();
    ResizeHeights();
    BuildHeights();
}

cMansardRoof::~cMansardRoof() { ClearParts(); }

void cMansardRoof::Rebuild() { RebuildSloped(*this); }

void cMansardRoof::BuildMesh(cIIndexedMeshBuilder *mesh) { BuildSlopedMesh(*this, mesh, kMansardSlopes); }

// --- cPagodaHippedRoof ---

cPagodaHippedRoof::cPagodaHippedRoof(uint32_t id, const nTSWorld::tRoofCorner &first,
                                     const nTSWorld::tRoofCorner &second, uint8_t hasEaves)
    : cHippedRoof(id, first, second, hasEaves, 0x10) {}

cPagodaHippedRoof::~cPagodaHippedRoof() { ClearParts(); }

} // namespace nTSSG
