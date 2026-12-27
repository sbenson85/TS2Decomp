// The roof under the mouse (src/ts/RoofPicking.h). Built for size, as the original is.
#include "ts/RoofPicking.h"

#include "ifaces/cTSObject.h"
#include "sg/cObject.h"
#include "ui/cTSWinSceneGraph.h"
#include "world/WorldLotQueries.h"

#include <cfloat>

using nTSWorld::WorldPoint;
using Kind = cTSUserToolEyedropper::TargetKind;

namespace {

constexpr int32_t kNoRoof = -1;

// What is at the point belongs to the building, or to another apartment.
bool IsRoofHidden(cTSUserToolBuyBuild *tool, const int32_t *point)
{
    WorldPoint position{-1.0f, -1.0f, 0};
    worldstructure::WallSegment segment;
    worlditer::TileCoord awningTile{-1, -1, 0};
    nTSSG::cIObject *node = nullptr;
    uint32_t wallId = 0;
    float distance = FLT_MAX;
    const uint32_t kind = tool->PickElement(point[0], point[1], &position.x, &segment, &awningTile, &node, &wallId,
                                            &distance);

    if (tool->mAptSubLotToolsDisabled) {
        if (kind == Kind::kObject) {
            ifaces::cTSObject *const object = node ? node->GetOwner() : nullptr;
            float place[3];
            if (object && !worldlot::PositionRoomIsListed(static_cast<const float *>(object->GetDefinitionKey(place)),
                                                          &tool->mDisabledObjectIds)) {
                return true;
            }
        } else if (kind == Kind::kFloor || kind == Kind::kCeiling || kind == Kind::kWallPattern) {
            return true;
        }
    }
    return tool->mAptBaseLotToolsDisabled && (kind == Kind::kWallPattern || kind == Kind::kFloor);
}

} // namespace

bool PickRoofAt(cTSUserToolBuyBuild *tool, const int32_t *point, float distance, int32_t *roofId, WorldPoint *roofPoint,
                uint32_t *kind)
{
    if (!tool->mSceneGraphWin) return false;
    if (tool->mAptToolsDisabled && IsRoofHidden(tool, point)) {
        *kind = Kind::kNothing;
        return true;
    }

    WorldPoint hit;
    float hitDistance = FLT_MAX;
    const int32_t id = tool->mSceneGraphWin->PickRoof(point[0], point[1], &hit.x, &hitDistance);
    if (id == kNoRoof || !(distance > hitDistance)) return false;
    *roofId = id;
    *roofPoint = hit;
    *kind = Kind::kRoof;
    return true;
}
