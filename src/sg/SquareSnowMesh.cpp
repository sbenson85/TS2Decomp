// Slot 24 of six square snow roofs (shared_vf_3eb6e0; src/sg/SquareSnowRoofTypes.h): the snow mesh rebuilt. The gable's
// counterpart (cSquareSnowRoof::BuildSnowMesh, src/sg/SquareSnowRoof.cpp) without the leading queries.
#include "sg/SquareSnowRoofTypes.h"

#include "game/game.h"
#include "game/vtable.h"
#include "world/RoofMath.h"
#include "world/cBaseRoofType.h"
#include "misc/ClassesRound3.h"

#include <cstdint>
#include "ifaces/tRoofObject.h"
#include "ifaces/cBaseSGRoof.h"
#include "ifaces/cIIndexedMeshBuilder.h"
#include "sg/RoofGlobals.h"

namespace nTSSG {

namespace {

using nGZSceneGraph::cIIndexedMeshBuilder;

constexpr float kTopOffset = 0.42f; // 0xdb1dc4

} // namespace

void cGridSnowRoof::BuildSnowMeshAfterCounts(cIIndexedMeshBuilder *mesh, const float &elevation)
{
    // The counts and heights the grid slot will ask for again, asked here first and dropped.
    const nTSWorld::tRoofObject *object = static_cast<const nTSWorld::tRoofObject *>(GetRoofObject());
    static_cast<uint32_t>(As<ifaces::tRoofObject>(object)->XVertexCount());
    static_cast<uint32_t>(As<ifaces::tRoofObject>(object)->YVertexCount());
    GetHeights();

    const float base = elevation;
    ifaces::cIIndexedMeshBuilder *builder = As<ifaces::cIIndexedMeshBuilder>(mesh);
    builder->Reset(false);
    AddGridPositions(mesh, 0.0f, 0.0f, nTSWorld::roof::SubS(kTopOffset, base));
    builder->SetGroupName(roofdata::kFirstSubset);
    AddTopFaces(mesh, 0u, 0u);
    builder->Finish();
}

} // namespace nTSSG
