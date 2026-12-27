// The standard action tool's questions (src/ts/StandardActionQueries.h) that are built for speed (/O2), as the original is.
#include "ts/StandardActionQueries.h"

#include "gz/cRZAutoRefCount.h"
#include "sg/SgSystemService.h"
#include "sg/cITSCameraControllerManager.h"
#include "sg/cITSSGSystem.h"
#include "sg/cTSCameraSmoothFirstPersonController.h"
#include "world/ObjectPlacementChecks.h"
#include "world/WorldHeights.h"
#include "world/WorldService.h"
#include "world/cWorldDB.h"

namespace standardaction {

// 0xc24eb0
bool __cdecl IsFirstPersonCamera()
{
    auto *const scene = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService());
    if (!scene) return false;
    auto *const cameras = static_cast<cITSCameraControllerManager *>(scene->GetViewService());
    if (!cameras) return false;
    cITSCameraGenericController *const active = cameras->GetActiveController();
    if (!active) return false;
    cRZAutoRefCount<cIGZUnknown> firstPerson;
    return active->QueryInterface(cITSCameraSmoothFirstPersonController::kIid, firstPerson.AsPPVoid());
}

// 0x7e1850
bool __cdecl IsOpenAirTile(const nTSWorld::WorldTile *tile)
{
    return worldsvc::CachedWorldDB()->IsInside(tile) && !worldheights::TileHasStructure(tile) &&
           ObjectPlacement::AllCornersAboveGround(&tile->x);
}

} // namespace standardaction
