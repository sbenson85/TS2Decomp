// nTSSG::cDiffusionManager (lane 261109f, scenegraph LD1; src/sg/cDiffusionManager.h).
//
// The diffusion engine (row LD2) is all ours: the floor colour grids' passes (cFloorColorGrid) and the wall diffusion
// manager (cWallDiffusionManager); slots 10 and 11's bodies are row LD1b's (slots 8 and 9 are in
// cDiffusionManagerPortals.cpp).
#include "sg/RoofFaces.h"
#include "sg/cDiffusionManager.h"
#include "sg/cLightingManager.h" // nTSSG::cPortalLight
#include "sg/cFloor.h"
#include "sg/cFloorManager.h"

#include "game/original.h"
#include "game/owned.h"
#include "game/vtable.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessage2Standard.h"
#include "misc/UtilitiesC.h" // MessageIdSet
#include "rz/MiscHelpersB.h" // MessageIdSet
#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZMessage2Standard.h"
#include "sg/cLightMapManager.h" // cILightMapManager, LightMapStopwatch
#include "sg/SGUtilities.h" // the settings readers 0xaf7190 / 0xaf7210 / 0xaf7290
#include "sg/cWallDiffusionManager.h"
#include "world/WorldTileMath.h"
#include "world/cWorldDB.h"
#include "rz/StaticGetters.h"

#include <cstring>
#include <new>
#include <vector>
#include "ifaces/cRZRefCount.h"
#include "ifaces/cITSSGSystem.h"
#include "ifaces/cIWallManager.h"

// The passes' debug switches (bytes nothing in the image writes): .data 1, 1, 1, 1 and .bss 0, 0, 0, 0.
TS2_OWNED_STATIC(uint8_t, 100eb20); // slot 12: the blob pass (0x40edb0, 0x40fa40, the grids' 0x4065b0)
TS2_OWNED_STATIC(uint8_t, 100eb21); // slot 12: the walls' 0x40f0f0
TS2_OWNED_STATIC(uint8_t, 100eb22); // slot 13: the blob pass
TS2_OWNED_STATIC(uint8_t, 100eb23); // slot 13: 0x40f0f0
TS2_OWNED_STATIC(uint8_t, 10da3dc); // slot 12: the short pass (0x411c60, 0x40f5a0) instead of the full one
TS2_OWNED_STATIC(uint8_t, 10da3dd); // slot 12: the walls' 0x411c20 at the end
TS2_OWNED_STATIC(uint8_t, 10da3de); // slot 13: the short pass
TS2_OWNED_STATIC(uint8_t, 10da3df); // slot 13: 0x411c20

namespace nTSSG {

namespace {

constexpr uint32_t kHolderIid = 0xab7cc174; // the world-loaded message's object: the command parser's properties

// ---- the engine (row LD2, the original's) ----

// The blob records as cFloorColorGrid::TakeBlobs reads them (the same 44 bytes: DiffusionBlob44's words as FloorBlob).
const std::vector<FloorBlob> *AsFloorBlobs(const std::vector<DiffusionBlob44> *blobs)
{
    static_assert(sizeof(FloorBlob) == sizeof(DiffusionBlob44), "FloorBlob layout");
    return reinterpret_cast<const std::vector<FloorBlob> *>(blobs);
}

// The portal lights as the record type a step reads them as (the floors' FloorLight, the walls' WallLight): the same 0x6c
// bytes, so the same list (the steps only read them), as AsFloorBlobs does for the blobs.
template <class Light> const std::vector<Light> *LightsAs(const std::vector<cPortalLight> *portalLights)
{
    static_assert(sizeof(Light) == sizeof(cPortalLight), "the light records are one layout");
    return reinterpret_cast<const std::vector<Light> *>(portalLights);
}

void *System() { return nTSSG::GetCachedSgSystem(); }

nTSWorld::cIWorldDB *World()
{
    return static_cast<nTSWorld::cIWorldDB *>(GetWorldDB());
}

// The scene graph system's light map manager (its slot 48).
cILightMapManager *LightMaps()
{
    return static_cast<cILightMapManager *>(As<ifaces::cITSSGSystem>(System())->GetLightMapManager());
}

} // namespace

// ---- the references --------------------------------------------------------------------------------------------------

void DiffusionRef::Assign(cIGZUnknown *object)
{
    if (object == mObject) return;
    if (object) object->AddRef(); // receiver: cIGZUnknown (slot 1)
    cIGZUnknown *const old = mObject;
    mObject = object;
    if (old) old->Release(); // receiver: cIGZUnknown (slot 2)
}

void DiffusionRef::Clear()
{
    if (cIGZUnknown *const old = mObject) {
        mObject = nullptr;
        old->Release(); // receiver: cIGZUnknown (slot 2)
    }
}

void DiffusionWallRef::Assign(cWallDiffusionManager *object)
{
    if (object == mObject) return;
    if (object) object->AddRef();
    cWallDiffusionManager *const old = mObject;
    mObject = object;
    if (old) old->Release();
}

void DiffusionWallRef::Clear()
{
    if (cWallDiffusionManager *const old = mObject) {
        mObject = nullptr;
        old->Release();
    }
}

// ---- life ------------------------------------------------------------------------------------------------------------

cDiffusionManager::cDiffusionManager()
{
    mMessageIds.insert(kWorldLoaded);
    mMessageIds.insert(kChanged);
    mMessageIds.insert(kLevels);
}

// The members go in reverse: the lists, the grids, the walls, the partitions, the world, the message ids.
cDiffusionManager::~cDiffusionManager() = default;

__declspec(noinline) cDiffusionManager *__fastcall cDiffusionManager::Construct(void *memory, void *)
{
    return ::new (memory) cDiffusionManager;
}

bool cDiffusionManager::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid == cIDiffusionManager::kIid || riid == kClass) {
        *out = static_cast<cIDiffusionManager *>(this);
        AddRef();
        return true;
    }
    return rz::cRZUnknown::QueryInterface(riid, out);
}

uint32_t cDiffusionManager::AddRef() { return rz::cRZUnknown::AddRef(); }
uint32_t cDiffusionManager::Release() { return rz::cRZUnknown::Release(); }

// ---- the settings ----------------------------------------------------------------------------------------------------

void cDiffusionManager::ApplySettings()
{
    if (cWallDiffusionManager *const walls = mWalls.mObject) {
        // The wall setters (ours, sg/cWallDiffusionManager.h; the original calls the folded setters 0x20c6f0, 0x229f60,
        // 0x4099f0 and 0x411b70 for four of them, and 0x411b60 / 0x411b30).
        walls->SetPropagationSteps(mWallPropagationSteps);
        walls->SetInsideWallAmbient(mInsideWallAmbient);
        walls->SetOutsideWallAmbient(mOutsideWallAmbient);
        walls->SetThreshold(mWallDiffusionThreshold);
        walls->SetInsideAmbientColor(mInsideAmbientColor);
        walls->SetOutsideAmbientColor(mOutsideAmbientColor);
    }
    for (uint32_t i = 0; i < mGrids.size(); ++i) {
        cFloorColorGrid &grid = mGrids[i];
        // ORIGINAL-BUG: the grids are given the wall propagation steps; floorPropagationSteps (+0x64) is read from the
        // settings but never used.
        grid.SetSteps(mWallPropagationSteps);
        grid.SetInsideAmbient(mInsideFloorAmbient);
        grid.SetOutsideAmbient(mOutsideFloorAmbient);
        grid.SetThreshold(mFloorDiffusionThreshold);
        grid.SetInsideAmbientColor(mInsideAmbientColor);
        grid.SetOutsideAmbientColor(mOutsideAmbientColor);
    }
}

void cDiffusionManager::ResizeGrids()
{
    auto *const floors = static_cast<cIFloorManager *>(As<ifaces::cITSSGSystem>(System())->GetFloorManager());
    nTSWorld::cIWorldDB *const world = World();
    const int32_t count = world->GetLevelCount(); // receiver: nTSWorld::cWorldDB
    mBaseLevel = world->GetMinLevel();            // receiver: nTSWorld::cWorldDB
    mGrids.resize(static_cast<uint32_t>(count));
    for (uint32_t i = 0; i < mGrids.size(); ++i) {
        cIFloor *const levelFloor = floors->GetFloor(mBaseLevel + static_cast<int32_t>(i));
        if (!levelFloor) continue;
        cFloorColorGrid &grid = mGrids[i];
        const int32_t height = levelFloor->GetHeight();
        const int32_t width = levelFloor->GetWidth();
        const int32_t level = levelFloor->GetLevel();
        grid.SetSize(level, width, height);
    }
}

void cDiffusionManager::ReadSettings(void *properties)
{
    if (!properties) return;
    // Each reader sets `changed` when it changed its value; what an earlier reader said is carried past a later one that
    // clears it.
    uint8_t changed = 0;
    nGZSceneGraph::ReadFloatProperty(properties, "brightWallFloorContribution", &mBrightWallFloorContribution,
                                            &changed);
    bool any = changed != 0;
    changed = any;
    nGZSceneGraph::ReadFloatProperty(properties, "darkWallFloorContribution", &mDarkWallFloorContribution,
                                            &changed);
    any = changed != 0 || any;
    changed = any;
    nGZSceneGraph::ReadFloatProperty(properties, "insideFloorAmbient", &mInsideFloorAmbient, &changed);
    any = changed != 0 || any;
    changed = any;
    nGZSceneGraph::ReadFloatProperty(properties, "outsideFloorAmbient", &mOutsideFloorAmbient, &changed);
    any = changed != 0 || any;
    changed = any;
    nGZSceneGraph::ReadFloatProperty(properties, "floorDiffusionThreshold", &mFloorDiffusionThreshold, &changed);
    any = changed != 0 || any;
    changed = any;
    nGZSceneGraph::ReadFloatProperty(properties, "insideWallAmbient", &mInsideWallAmbient, &changed);
    any = changed != 0 || any;
    changed = any;
    nGZSceneGraph::ReadFloatProperty(properties, "outsideWallAmbient", &mOutsideWallAmbient, &changed);
    any = changed != 0 || any;
    changed = any;
    nGZSceneGraph::ReadFloatProperty(properties, "wallDiffusionThreshold", &mWallDiffusionThreshold, &changed);
    any = changed != 0 || any;
    changed = any;
    nGZSceneGraph::ReadVector3Property(properties, "insideDiffusionAmbientColor", mInsideAmbientColor, &changed);
    any = changed != 0 || any;
    changed = any;
    nGZSceneGraph::ReadVector3Property(properties, "outsideDiffusionAmbientColor", mOutsideAmbientColor,
                                             &changed);
    any = changed != 0 || any;
    changed = any;
    nGZSceneGraph::ReadIntProperty(properties, "floorPropagationSteps", &mFloorPropagationSteps, &changed);
    any = changed != 0 || any;
    changed = any;
    nGZSceneGraph::ReadIntProperty(properties, "wallPropagationSteps", &mWallPropagationSteps, &changed);
    if (changed == 0 && !any) return;
    if (!mStarted) return;
    ApplySettings();
    auto *const message = reinterpret_cast<cIGZMessage2Standard *>(new cRZMessage2Standard);
    if (message) message->AddRef();
    // ORIGINAL-BUG: a failed allocation is used anyway.
    cIGZMessage2Standard *volatile posted = message;
    posted->SetType(kChanged); // receiver: cRZMessage2Standard
    posted->SetData1(0);       // receiver: cRZMessage2Standard
    auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
    server->MessagePost(message, false); // receiver: cIGZMessageServer2
    if (message) message->Release(); // receiver: cRZMessage2Standard
}

bool cDiffusionManager::DoMessage(void *data)
{
    auto *const message = static_cast<cIGZMessage2Standard *>(data);
    const uint32_t type = message->GetType(); // receiver: cIGZMessage2Standard (the server's messages)
    if (type == kLevels) {
        mDirty = 1;
        ResizeGrids();
        return true;
    }
    if (type == kWorldLoaded) {
        // ORIGINAL-BUG: a message without its object is read through a null pointer.
        cIGZUnknown *const object = message->GetIGZUnknown(); // receiver: cIGZMessage2Standard
        void *raw = nullptr;
        uint8_t *holder = nullptr;
        bool result = false;
        // The message's object (its cIGZUnknown face).
        const bool found = object->QueryInterface(kHolderIid, &raw); // receiver: cIGZUnknown
        holder = static_cast<uint8_t *>(raw); // set even when the query says no: it is released below
        if (found) {
            // The holder's virtual bases through the vbtable at +8: [2] the property set the readers take.
            void *properties = nullptr;
            if (holder) properties = holder + 8 + reinterpret_cast<const int32_t *const *>(holder + 8)[0][2];
            ReadSettings(properties);
            result = true;
        }
        if (holder) {
            // The holder's cIGZUnknown virtual base (vbtable [1]).
            const int32_t *const vbtable = reinterpret_cast<const int32_t *const *>(holder + 8)[0];
            auto *const unknown = reinterpret_cast<cIGZUnknown *>(holder + 8 + vbtable[1]);
            unknown->Release(); // receiver: cIGZUnknown
        }
        return result;
    }
    if (type == kChanged) {
        const uint32_t what = message->GetData1(); // receiver: cIGZMessage2Standard
        if (what == 1 || what == 4) mDirty = 1;
        return true;
    }
    return false;
}

// ---- the director's slots -------------------------------------------------------------------------------------------

bool cDiffusionManager::Init()
{
    if (!mInitialized) {
        mInitialized = 1;
        mWorld.Assign(World());
        // Slot 39, the partitions (the world isn't checked).
        auto *const world = static_cast<nTSWorld::cIWorldDB *>(mWorld.mObject);
        mPartitions.Assign(As<cIGZUnknown>(world->GetPartitions())); // receiver: nTSWorld::cWorldDB
        cIGZMessageTarget2 *const target = this;
        mMessageIds.AddNotifications(target, nullptr);
        mStarted = 0;
    }
    return true;
}

bool cDiffusionManager::Shutdown()
{
    if (mInitialized) {
        mInitialized = 0;
        cIGZMessageTarget2 *const target = this;
        mMessageIds.RemoveNotifications(target, nullptr);
        mWorld.Clear();
        mPartitions.Clear();
        mGrids.clear();
        mBaseLevel = 0;
        mWalls.Clear();
    }
    return true;
}

void cDiffusionManager::Start()
{
    void *const memory = ::operator new(0x60, std::nothrow);
    cWallDiffusionManager *const walls = memory ? cWallDiffusionManager::Construct(memory, nullptr) : nullptr; // 0x40be50 (ours)
    mWalls.Assign(walls);
    // (The original then runs 0x140fe0 on a temporary: an empty shared body.)
    mDirty = 1;
    ResizeGrids();
    ApplySettings();
    mStarted = 1;
}

void cDiffusionManager::Stop()
{
    mGrids.clear();
    mBaseLevel = 0;
    mWalls.Clear();
    mStarted = 0;
}

void cDiffusionManager::SetSettings(const float *values)
{
    std::memcpy(&mInsideFloorAmbient, &values[0], 4);
    std::memcpy(&mInsideWallAmbient, &values[1], 4);
    std::memcpy(mInsideAmbientColor, &values[2], 12);
    std::memcpy(&mWallDiffusionThreshold, &values[10], 4);
    std::memcpy(&mFloorDiffusionThreshold, &values[11], 4);
    ApplySettings();
}

// The passes. The stopwatches are timed (Restart) around each step but only A is stopped (its destructor 0x140fe0 is
// empty); the grids are counted once, and the wall manager re-read at each call.
void cDiffusionManager::Diffuse(const std::vector<cPortalLight> *portalLights)
{
    cILightMapManager *const lights = LightMaps();
    const float floorScale = lights->GetScale(1); // receiver: nTSSG::cLightMapManager
    const float wallScale = lights->GetScale(0);  // receiver: nTSSG::cLightMapManager
    LightMapStopwatch total;
    total.value.Restart();
    const int32_t count = static_cast<int32_t>(mGrids.size());
    const std::vector<FloorLight> *const floorLights = LightsAs<FloorLight>(portalLights);
    LightMapStopwatch step;
    for (int32_t i = 0; i < count; ++i) {
        if (mDirty) {
            step.value.Restart();
            mGrids[i].Rebuild();
        }
        step.value.Restart();
        mGrids[i].Step(floorLights);
    }
    total.value.Restart();
    for (int32_t i = 0; i < count; ++i)
        mGrids[i].ShadeLights(lights, floorScale);
    if (mDirty) {
        total.value.Restart();
        // ORIGINAL-BUG: 0x3c5470 (Diffuse): the wall manager is not checked for null (before Start or after Stop it is).
        mWalls.mObject->Rebuild();
    }
    if (ts2_rva_10da3dc) {
        mWalls.mObject->GradientPass();
        mWalls.mObject->BorderPass();
    } else {
        total.value.Restart();
        mWalls.mObject->AmbientPass();
        const std::vector<WallLight> *const wallLights = LightsAs<WallLight>(portalLights);
        mWalls.mObject->Step(wallLights);
        total.value.Restart();
        mWalls.mObject->Blend(mBrightWallFloorContribution, mDarkWallFloorContribution);
        if (ts2_rva_100eb21) {
            total.value.Restart();
            mWalls.mObject->DiffuseMarked();
        }
        total.value.Restart();
        mWalls.mObject->BorderPass();
        if (ts2_rva_100eb20) {
            total.value.Restart();
            mWalls.mObject->BlobPass();
            total.value.Restart();
            std::vector<DiffusionBlob44> blobs;
            mWalls.mObject->CollectBlobs(&blobs);
            for (int32_t i = 0; i < count; ++i)
                mGrids[i].TakeBlobs(AsFloorBlobs(&blobs));
        }
    }
    total.value.Restart();
    if (ts2_rva_10da3dd) mWalls.mObject->TestColorPass();
    mWalls.mObject->ApplyAllLights(lights, wallScale);
    total.value.Stop();
    mDirty = 0;
}

void cDiffusionManager::DiffuseUnlit(const std::vector<cPortalLight> *portalLights)
{
    LightMapStopwatch total;
    total.value.Restart();
    const int32_t count = static_cast<int32_t>(mGrids.size());
    const std::vector<FloorLight> *const floorLights = LightsAs<FloorLight>(portalLights);
    LightMapStopwatch step;
    for (int32_t i = 0; i < count; ++i) {
        if (mDirty) {
            step.value.Restart();
            mGrids[i].Rebuild();
        }
        step.value.Restart();
        mGrids[i].Step(floorLights);
    }
    if (mDirty) {
        total.value.Restart();
        // ORIGINAL-BUG: 0x3c5710 (DiffuseUnlit): the wall manager is not checked for null (before Start or after Stop it is).
        mWalls.mObject->Rebuild();
    }
    if (ts2_rva_10da3de) {
        mWalls.mObject->GradientPass();
        mWalls.mObject->BorderPass();
    } else {
        total.value.Restart();
        mWalls.mObject->AmbientPass();
        const std::vector<WallLight> *const wallLights = LightsAs<WallLight>(portalLights);
        mWalls.mObject->Step(wallLights);
        total.value.Restart();
        // `this` as the floors: cIDiffusionManager is our first base, so the pointer is the original's own.
        mWalls.mObject
            ->BlendUnlit(mBrightWallFloorContribution, mDarkWallFloorContribution, this);
        if (ts2_rva_100eb23) {
            total.value.Restart();
            mWalls.mObject->DiffuseMarked();
        }
        total.value.Restart();
        mWalls.mObject->BorderPass();
        if (ts2_rva_100eb22) {
            total.value.Restart();
            mWalls.mObject->BlobPass();
            total.value.Restart();
            std::vector<DiffusionBlob44> blobs;
            mWalls.mObject->CollectBlobs(&blobs);
            for (int32_t i = 0; i < count; ++i)
                mGrids[i].TakeBlobs(AsFloorBlobs(&blobs));
        }
    }
    if (ts2_rva_10da3df) mWalls.mObject->TestColorPass();
    mDirty = 0;
}

void cDiffusionManager::ReadLightMaps()
{
    cILightMapManager *const lights = LightMaps();
    const float floorScale = lights->GetScale(1); // receiver: nTSSG::cLightMapManager
    const float wallScale = lights->GetScale(0);  // receiver: nTSSG::cLightMapManager
    LightMapStopwatch total;
    total.value.Restart();
    const int32_t count = static_cast<int32_t>(mGrids.size());
    for (int32_t i = 0; i < count; ++i)
        mGrids[i].ShadeLights(lights, floorScale);
    total.value.Restart();
    // ORIGINAL-BUG: 0x3c51b0 (ReadLightMaps): the wall manager is not checked for null (before Start or after Stop it is).
    mWalls.mObject->ApplyAllLights(lights, wallScale);
    total.value.Stop();
}

void cDiffusionManager::ReadLightMapsAndCollect()
{
    cILightMapManager *const lights = LightMaps();
    const float floorScale = lights->GetScale(1); // receiver: nTSSG::cLightMapManager
    const float wallScale = lights->GetScale(0);  // receiver: nTSSG::cLightMapManager
    LightMapStopwatch total;
    total.value.Restart();
    const int32_t count = static_cast<int32_t>(mGrids.size());
    for (int32_t i = 0; i < count; ++i)
        mGrids[i].ShadeChangedLights(lights, floorScale);
    total.value.Restart();
    // ORIGINAL-BUG: 0x3c52a0 (ReadLightMapsAndCollect): the wall manager is not checked for null (before Start or after Stop it is).
    mWalls.mObject->ApplyChangedLights(lights, wallScale);
    total.value.Stop();
    mTiles.clear();
    for (int32_t i = 0; i < count; ++i)
        mGrids[i].CollectTiles(&mTiles);
    mWallList.clear();
    mWalls.mObject->CollectWalls(&mWallList);
    mWalls.mObject->CollectWalls2(&mWallList);
}

void cDiffusionManager::CollectTiles(std::vector<DiffusionTile> *out)
{
    out->clear();
    for (uint32_t i = 0; i < mGrids.size(); ++i)
        mGrids[i].CollectTilesA(out);
}

void cDiffusionManager::CollectWalls(std::vector<DiffusionWall> *out)
{
    out->clear();
    // ORIGINAL-BUG: 0x3c5c10 (CollectWalls): the wall manager is not checked for null (before Start or after Stop it is).
    mWalls.mObject->CollectWalls(out);
}

void cDiffusionManager::CollectTiles2(std::vector<DiffusionTile> *out)
{
    out->clear();
    for (uint32_t i = 0; i < mGrids.size(); ++i)
        mGrids[i].CollectTilesB(out);
}

void cDiffusionManager::CollectWalls2(std::vector<DiffusionWall> *out)
{
    out->clear();
    // ORIGINAL-BUG: 0x3c5b80 (CollectWalls2): the wall manager is not checked for null (before Start or after Stop it is).
    mWalls.mObject->CollectWalls2(out);
}

void cDiffusionManager::PassChanges()
{
    void *const system = System();
    static_cast<cIFloorManager *>(As<ifaces::cITSSGSystem>(system)->GetFloorManager())->MarkTilesChanged(&mTiles);
    // ORIGINAL-BUG: 0x3c5d20 (PassChanges): the wall manager is not checked for null (before Start or after Stop it is).
    As<ifaces::cITSSGSystem>(system)->GetWallManager()->PassWallChanges(&mWallList);
}

void cDiffusionManager::Reset()
{
    for (uint32_t i = 0; i < mGrids.size(); ++i)
        mGrids[i].Reset();
    // ORIGINAL-BUG: 0x3c5410 (Reset): the wall manager is not checked for null (before Start or after Stop it is).
    mWalls.mObject->Reset();
}

void cDiffusionManager::Mark(uint32_t level, const float *amount)
{
    for (uint32_t i = 0; i < mGrids.size(); ++i)
        mGrids[i].Mark(level, amount);
    // ORIGINAL-BUG: 0x3c4ab0 (Mark): the wall manager is not checked for null (before Start or after Stop it is).
    mWalls.mObject->Mark(static_cast<int32_t>(level), amount);
}

float *cDiffusionManager::GetFloorColor(float *out, const float *position)
{
    // The position's tile is worked out and dropped; the level is the position's third word taken as an integer.
    worldmath::TileQuadrant unused;
    worldmath::PositionToTileQuadrant(&unused, position);
    int32_t level;
    std::memcpy(&level, &position[2], 4);
    mGrids[level - mBaseLevel].GetColor(out, position);
    return out;
}

float *cDiffusionManager::GetWallColor(float *out, const float *wall)
{
    // ORIGINAL-BUG: 0x3c5da0 (GetWallColor): the wall manager is not checked for null (before Start or after Stop it is).
    mWalls.mObject->GetColor(out, wall);
    return out;
}

} // namespace nTSSG
