// nTSSG::cTSSGSystem: the one-line slots (getters and setters of the primary face, the service face's id and priority).
// See src/sg/cTSSGSystem.h.
#include "sg/cTSSGSystem.h"

namespace nTSSG {

// ---- cIGZSystemService ----

uint32_t cTSSGSystem::GetServiceID() { return kServiceId; }

int32_t cTSSGSystem::GetServicePriority() { return kPriority; }

// ---- cITSSGSystem ----

void cTSSGSystem::SetPrerenderFramesLeft(uint32_t value) { mPrerenderFramesLeft = value; }

void cTSSGSystem::RequestNhoodRefresh() { mNhoodRefreshPending = 1; }

void *cTSSGSystem::GetUnidentifiedC0() { return mObjectModule.mObject; }
void *cTSSGSystem::GetSceneManager() { return mSceneManager.mObject; }
void *cTSSGSystem::GetWallManager() { return mWallManager.mObject; }
void *cTSSGSystem::GetFenceManager() { return mFenceManager.mObject; }
void *cTSSGSystem::GetPoolManager() { return mPoolManager.mObject; }
void *cTSSGSystem::GetLotSkirt() { return mLotSkirt.mObject; }
void *cTSSGSystem::GetFloorManager() { return mFloorManager.mObject; }
void *cTSSGSystem::GetTerrain() { return mTerrain.mObject; }
void *cTSSGSystem::GetNHoodTerrain() { return mNHoodTerrain.mObject; }
void *cTSSGSystem::GetNHoodOccupants() { return mNHoodOccupants.mObject; }
void *cTSSGSystem::GetVideoBroadcastManager() { return mVideoBroadcastManager.mObject; }
void *cTSSGSystem::GetLotImposterDisplay() { return mLotImposterDisplay.mObject; }
void *cTSSGSystem::GetNHoodAutomata() { return mNHoodAutomata.mObject; }

void *cTSSGSystem::GetOverlayManager(int32_t index)
{
    // ORIGINAL-BUG: 0x250510 compares the index signed (jge 9), so a negative index reads before mOverlays. Every caller
    // passes 0..8.
    if (index >= 9) return nullptr;
    return mOverlays[index].mObject;
}

void *cTSSGSystem::GetQueryStrategyManager() { return mQueryStrategyManager.mObject; }
void *cTSSGSystem::GetLightRigManager() { return mLightRigManager.mObject; }
void *cTSSGSystem::GetLightMapManager() { return mLightMapManager.mObject; }
void *cTSSGSystem::GetLightingManager() { return mLightingManager.mObject; }
void *cTSSGSystem::GetShadowManager() { return mShadowManager.mObject; }
void *cTSSGSystem::GetAnimManager() { return mAnimManager.mObject; }
void *cTSSGSystem::GetAnimTimer() { return mAnimTimer.mObject; }
void *cTSSGSystem::GetViewService() { return mViewService.mObject; }
void *cTSSGSystem::GetCinematicController() { return mCinematicController.mObject; }

uint8_t cTSSGSystem::IsCinematicHeld() { return mCinematicHeld; }

uint32_t cTSSGSystem::GetPrerenderFramesLeft() { return mPrerenderFramesLeft; }

void *cTSSGSystem::GetRoofManager() { return mRoofManager.mObject; }
void *cTSSGSystem::GetLotImposterManager() { return mLotImposterManager.mObject; }
void *cTSSGSystem::Get3DUIManager() { return m3DUIManager.mObject; }
void *cTSSGSystem::GetRugManager() { return mRugManager.mObject; }
void *cTSSGSystem::GetCurvedPoolManager() { return mCurvedPoolManager.mObject; }
void *cTSSGSystem::GetTerrainCutoutManager() { return mTerrainCutoutManager.mObject; }
void *cTSSGSystem::GetTerrainSnowManager() { return mTerrainSnowManager.mObject; }
void *cTSSGSystem::GetAwningManager() { return mAwningManager.mObject; }
void *cTSSGSystem::GetSeasonManager() { return mSeasonManager.mObject; }

// The render options DoMessage stores, one byte each.
uint8_t cTSSGSystem::DisplayPaths() { return mRenderOptions[2]; }
uint8_t cTSSGSystem::DisplayLookAtBoxes() { return mRenderOptions[3]; }
uint8_t cTSSGSystem::DisplayMissingAnimations() { return mRenderOptions[4]; }
uint8_t cTSSGSystem::AnimationPrediction() { return mRenderOptions[6]; }

float *cTSSGSystem::GetCameraPosition() { return mCameraPosition; }
float *cTSSGSystem::GetCameraDirection() { return mCameraDirection; }
float *cTSSGSystem::GetActorBounds() { return mActorBounds; }

uint32_t cTSSGSystem::GetRenderInsideVisibleObjects() { return mRenderInsideVisibleObjects; }

} // namespace nTSSG
