// nTSSG::cTSSGSystem: clearing the lot (lane IR). See src/sg/cTSSGSystem.h.
#include "sg/cTSSGSystem.h"

#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "ifaces/cIGZPersistResourceManager.h"
#include "sg/cIAnimManager.h"
#include "ts/cTSEffectsManager.h"
#include "sg/cAwningManager.h"
#include "sg/cCurvedPoolManager.h"
#include "sg/cFenceManager.h"
#include "sg/cFloorManager.h"
#include "sg/cLightMapManager.h"
#include "sg/cLightRigManager.h"
#include "sg/cILightingManager.h"
#include "sg/cSceneManager.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cMaterialManager.h"
#include "sg/cNHoodTerrain.h"
#include "ifaces/cINHoodAutomata.h"
#include "ifaces/cINHoodOccupantManager.h"
#include "ifaces/cILotImposterDisplay.h"
#include "sg/cPoolManager.h"
#include "sg/cRoofManager.h"
#include "sg/cRugManager.h"
#include "sg/cTerrain.h"
#include "sg/cTerrainCutoutObjectManager.h"
#include "sg/cTerrainOverlayGeometry.h"
#include "sg/cTerrainSnowManager.h"
#include "sg/cWallManager.h"
#include "rz/StaticGetters2.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "ts/cITSEffectsExtension.h"
#include "rz/ServiceGetters.h" // GetCachedEffectsManager (0xb39000)

namespace {

using nTSSG::cTSSGSystem;
using nTSSG::SGRef;
using nTSSG::cILightRigManager;
using nTSSG::cILightingManager;
using nTSSG::cISceneManager;

void *ResourceManager() { return GetCachedPersistResourceManager(); } // 0x20deb5
// Cached getters and helpers nobody has replaced yet.
void *SceneCache() { return GetCachedMaterialManager(); }
void *CarManager() { return GetCachedEffectsManager(); }

void Drop(SGRef &ref)
{
    if (void *old = ref.mObject) {
        ref.mObject = nullptr;
        As<cIGZUnknown>(old)->Release();
    }
}

template <class Manager> void ShutDownAndDrop(SGRef &ref)
{
    if (!ref.mObject) return;
    As<Manager>(ref.mObject)->Shutdown();
    Drop(ref);
}

void StopAndDrop(SGRef &ref)
{
    if (!ref.mObject) return;
    As<cITSVisualEffect>(ref.mObject)->StopEffect(1);
    Drop(ref);
}

// The part ClearLot and ClearLotForLoad share (up to the manager drops).
void ClearShared(cTSSGSystem &self, bool forLoad)
{
    if (const char *rig = As<cILightRigManager>(self.mLightRigManager.mObject)->GetCurrentRigName())
        As<cILightRigManager>(self.mLightRigManager.mObject)->RemoveRigFromScene(rig, self.mSceneManager.mObject);
    auto *lighting = As<cILightingManager>(self.mLightingManager.mObject);
    auto *scene = As<cISceneManager>(self.mSceneManager.mObject);
    if (forLoad) lighting->ReleaseWorld(scene);
    else lighting->ReleaseLot(scene);
    if (As<cISceneManager>(self.mSceneManager.mObject)->GetViewer())
        nGZSceneGraph::DetachChoreoQueue(As<cISceneManager>(self.mSceneManager.mObject)->GetViewer());
    if (self.mAnimManager.mObject) {
        As<nGZSceneDBAnim::cIAnimManager>(self.mAnimManager.mObject)->Flush();
        const int32_t count = As<nGZSceneDBAnim::cIAnimManager>(self.mAnimManager.mObject)->QueueCount();
        for (int32_t index = 0; index < count; ++index) {
            auto *items = As<nGZSceneDBAnim::cIAnimManager>(self.mAnimManager.mObject);
            items->RemoveQueue(items->GetQueue(index));
        }
        As<nGZSceneDBAnim::cIAnimManager>(self.mAnimManager.mObject)->Flush();
    }
    StopAndDrop(self.mNhoodEffects);
    StopAndDrop(self.mNhoodLocalEffects);
    if (forLoad) StopAndDrop(self.mLotEffects);
}

void ResetCars()
{
    auto *cars = As<cITSEffectsManager>(CarManager());
    nTSSG::RemoveEffectsExtension(As<nGZSceneGraph::cIObjectGraphNode>(cars->GetCamera()));
    cars->SetScene(nullptr);
    cars->SetCamera(nullptr);
}

void FinishClear()
{
    As<ifaces::cIGZPersistResourceManager>(ResourceManager())->AdvanceCacheGenerations();
    As<nGZSceneGraph::cIMaterialManager>(SceneCache())->Reset(nullptr, 1);
}

} // namespace

namespace nTSSG {

void __cdecl RemoveEffectsExtension(nGZSceneGraph::cIObjectGraphNode *node)
{
    using nGZSceneGraph::cIExtension;
    using nGZSceneGraph::cITSEffectsExtension;
    if (!node) return;
    void *extension = nullptr;
    const bool found = node->FindExtension(cITSEffectsExtension::kIid, &extension, nullptr);
    auto *effects = static_cast<cITSEffectsExtension *>(extension);
    if (found) {
        effects->Unbind();
        node->RemoveExtension(effects); // its cIExtension base (null stays null)
    }
    if (effects) static_cast<cIExtension *>(effects)->Release();
}

void cTSSGSystem::ClearLot()
{
    mWorldLoaded = 0;
    GetGameStateController();
    ClearShared(*this, false);
    ResetCars();
    ShutDownAndDrop<cINHoodTerrain>(mNHoodTerrain);
    ShutDownAndDrop<ifaces::cINHoodOccupantManager>(mNHoodOccupants);
    ShutDownAndDrop<ifaces::cINHoodAutomata>(mNHoodAutomata);
    ShutDownAndDrop<ifaces::cILotImposterDisplay>(mLotImposterDisplay);
    FinishClear();
}

void cTSSGSystem::ClearLotForLoad()
{
    mWorldLoaded = 0;
    ClearShared(*this, true);
    ShutDownAndDrop<ifaces::cILotImposterDisplay>(mLotImposterDisplay);
    ShutDownAndDrop<ifaces::cINHoodOccupantManager>(mNHoodOccupants);
    ResetCars();
    As<cILotSkirt>(mLotSkirt.mObject)->TearDown();
    As<cIFenceManager>(mFenceManager.mObject)->Clear();
    As<cIFloorManager>(mFloorManager.mObject)->Clear();
    As<cIWallManager>(mWallManager.mObject)->Clear();
    As<cITerrain>(mTerrain.mObject)->Unload();
    As<cIRoofManager>(mRoofManager.mObject)->Clear();
    As<cIPoolManager>(mPoolManager.mObject)->Clear();
    As<cIRugManager>(mRugManager.mObject)->Clear();
    As<cICurvedPoolManager>(mCurvedPoolManager.mObject)->Clear();
    As<cITerrainSnowManager>(mTerrainSnowManager.mObject)->Clear();
    As<cITerrainCutoutObjectManager>(mTerrainCutoutManager.mObject)->Clear();
    As<cIAwningManager>(mAwningManager.mObject)->Clear();
    FinishClear();
    As<cILightMapManager>(mLightMapManager.mObject)->Stop();
}

} // namespace nTSSG
