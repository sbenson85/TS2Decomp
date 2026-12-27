// nTSSG::cLightingManager's message target (the +4 face, cIGZMessageTarget2) slot 3, DoMessage 0x2d44b0 (lane 261110s,
// scenegraph LG3e; typed in lane 261209i). See sg/cLightingManager.h.
//
// The state service getter 0x211da3 is ours (GetCachedStateService, lane 261112j), as is the ambient map loader 0xb409f0
// (LoadAmbientMapImage, lane 261111n).
#include "sg/cLightingManager.h"
#include "sg/cImageData.h"
#include "sg/cLightingManagerDetail.h"

#include "gz/cGZMessageServer2.h"
#include "gz/cGZPersistResourceKeyFilterByType.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSNeighborhoodInfo.h"
#include "ifaces/cITSNeighborhoodManager.h"
#include "ifaces/cITSSGSystem.h"
#include "misc/SmallVirtuals.h" // cTSSGObjectsFilter
#include "misc/UtilitiesE.h"    // GetMaterialParserCached, GetCachedQueriedObject
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "sg/SgSystemService.h" // GetCachedStateService
#include "sg/cDiffusionManager.h"
#include "sg/cLightingParserState.h"
#include "sg/cMaterialManager.h"
#include "sg/cMaterialParser.h"
#include "sg/cPoolManager.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

namespace nTSSG {

namespace {

// The message ids.
constexpr uint32_t kTimeOfDay = 0x8d;             // and kTimeOfDayB: the pool manager's viewers updated
constexpr uint32_t kTimeOfDayB = 0xb23b7d66;
constexpr uint32_t kTimeOfDayOnly = 0xd23b7d7c;   // the time-of-day set chosen
constexpr uint32_t kSwapHoodSet = 0xfb96149;      // the neighbourhood set swapped with its night one (SelectLightSet)
constexpr uint32_t kSunShadowsOff = 0xfb96150;    // mSunShadows cleared, mDirty set
constexpr uint32_t kToggleHoodNight = 0xfe3cf23;  // the neighbourhood's +0xac word toggled and saved; then kSwapHoodSet
constexpr uint32_t kFirstOptionRow = 0x2bf18d56;  // the option row kLightingEnabled
constexpr uint32_t kOtherOptionRows = 0x2bf18d58; // the rows kPortalLighting.. kIntegratedShadows, in order
constexpr uint32_t kLightingResources = 0x2df90c05; // the message's object's resources of type kScriptType read
constexpr uint32_t kRoomSettings = 0x4b3bc675;    // the lighting script ran (Update posts it): the room settings read
constexpr uint32_t kRefresh = 0xeb425393;         // a world change of the kind in data word 1

constexpr uint32_t kSceneObjectIid = 0xfa1c39ed;  // what the scene's objects are asked (IsKindOf)
constexpr uint32_t kModeNeighborhood = 0xabea28c7; // the game state's mode the night toggle handles
constexpr uint32_t kScriptType = 0xadee8d84;      // the resource type of the lighting scripts
constexpr uint32_t kAmbientMapType = 0x8ba01057;  // what 0xb409f0 loads a light set's ambient map as

// The material parser's three switches and the two values the third takes.
constexpr const char *kFloorNormalMapping = "floorNormalMappingEnabled";
constexpr const char *kWallNormalMapping = "wallNormalMappingEnabled";
constexpr const char *kIntegratedShadows = "lmIntegratedShadows";
constexpr const char *kOn = "1";
constexpr const char *kOff = "0";
constexpr const char *kHoodSet = "neighbourhood";
constexpr const char *kHoodNightSet = "neighborhoodnight";

// The ambient maps resized to `count` as the original's std::vector of counted pointers: a shrink releases the dropped
// maps; a growth within the capacity adds nulls; past it (the library's 0x2941e0) a block of the larger of `count` and
// one and a half times the capacity, the maps copied into it (each counted), then the old ones released.
void ReleaseMap(nGZSceneGraph::cIImageData *map) { map->Release(); }
void AddRefMap(nGZSceneGraph::cIImageData *map) { map->AddRef(); }

void ResizeMaps(std::vector<nGZSceneGraph::cIImageData *> &maps, uint32_t count)
{
    const uint32_t size = static_cast<uint32_t>(maps.size());
    if (count < size) {
        for (uint32_t i = count; i < size; ++i)
            if (maps[i]) ReleaseMap(maps[i]);
        maps.resize(count);
    } else if (count > size) {
        const uint32_t capacity = static_cast<uint32_t>(maps.capacity());
        if (count <= capacity) {
            maps.resize(count);
            return;
        }
        std::vector<nGZSceneGraph::cIImageData *> grown;
        grown.reserve(std::max(count, capacity + capacity / 2));
        for (nGZSceneGraph::cIImageData *map : maps) {
            if (map) AddRefMap(map);
            grown.push_back(map);
        }
        grown.resize(count);
        for (nGZSceneGraph::cIImageData *map : maps)
            if (map) ReleaseMap(map);
        maps.swap(grown);
    }
}

} // namespace

void cLightingManager::OptionsChanged(uint8_t oldLighting)
{
    mShadeTiles = LightingSwitch(LightingOption::kHeightMapShadows).mValue.mValue;
    mIncrementalUpdates = LightingSwitch(LightingOption::kIncrementalLighting).mValue.mValue;
    if (mSceneManager && oldLighting != LightingSwitch(LightingOption::kLightingEnabled).mValue.mValue) {
        if (oldLighting) {
            mKeepStrength = 0;
            if (mSunMode == 1) mLitObject->Stop();
        } else {
            mKeepStrength = 1;
            if (mSunMode == 1) mLitObject->Start();
        }
    }
    mDirty = 1;
    mBuilt = 0;
    mLightingChanged = 1;
}

void cLightingManager::MaterialOptionsChanged()
{
    mDirty = 1;
    mLightingChanged = 1;
    nGZSceneGraph::cIMaterialParser *const parser = GetMaterialParserCached();
    if (!parser) return;
    if (LightingSwitchOn(LightingOption::kNormalMapping)) {
        parser->SetPair(nullptr, kFloorNormalMapping, kOn);
        parser->SetPair(nullptr, kWallNormalMapping, kOn);
    } else {
        parser->RemovePair(nullptr, kFloorNormalMapping);
        parser->RemovePair(nullptr, kWallNormalMapping);
    }
    parser->SetPair(nullptr, kIntegratedShadows, LightingSwitchOn(LightingOption::kIntegratedShadows) ? kOn : kOff);
    // ORIGINAL-BUG: the material manager is not null-checked.
    GetCachedQueriedObject()->ReloadAll(nullptr, 0);
}

void cLightingManager::SetSceneStrengths()
{
    cTSSGObjectsFilter filter;
    // ORIGINAL-BUG: mSceneManager is not null-checked here.
    nGZSceneGraph::cICompositionTreeNode *const scene = mSceneManager->GetScene();
    NodeRange range;
    scene->MakeIterator44(&range, 0, &filter);
    while (!range.AtEnd()) {
        if (range.mCursor->Get()->IsKindOf(kSceneObjectIid))
            SetObjectStrength(range.mCursor->Get(), 0, 1.0f, 0);
        range.mCursor->Next();
    }
}

void cLightingManager::ToggleHoodNight(cIGZMessage2Standard *message)
{
    cITSGlobals *const app = TSGlobals();
    ifaces::cITSGameStateController *const state = app->GetGameStateController();
    if (state->GetModeId() != kModeNeighborhood) return;
    ifaces::cITSNeighborhoodInfo *const hood = state->GetNeighborhoodInfo();
    hood->SetFieldAC(hood->GetFieldAC() == 0 ? 1u : 0u);
    app->GetNeighborhoodManager()->Save();
    message->SetType(kSwapHoodSet);
    // ORIGINAL-BUG: the message server is not null-checked.
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(message, false);
}

void cLightingManager::ReadResourcesOf(cIGZMessage2Standard *message)
{
    cIGZUnknown *const object = message->GetIGZUnknown();
    if (!object) return;
    cRZAutoRefCount<cIGZPersistDBSegment> resources;
    if (!object->QueryInterface(cIGZPersistDBSegment::kIID, resources.AsPPVoid())) return;
    cLightingKeyList keys;
    cRZAutoRefCount<cIGZPersistResourceKeyFilter> filter(new cGZPersistResourceKeyFilterByType(kScriptType));
    resources->GetResourceKeyList(&keys, filter.Get());
    ReadLightingResources(&keys);
}

bool cLightingManager::ReadRoomSettingsOf(cIGZMessage2Standard *message)
{
    cRZAutoRefCount<cTSLightingParserState> state;
    // ORIGINAL-BUG: a message without its object is read through a null pointer.
    cIGZUnknown *const object = message->GetIGZUnknown();
    if (!object->QueryInterface(cTSLightingParserState::kIID, state.AsPPVoid())) return false;
    if (!state->mStates.empty()) {
        AsStates(mLightSets).swap(state->mStates);
        const uint32_t count = static_cast<uint32_t>(mLightSets.size());
        ResizeMaps(mAmbientMaps, count);
        for (uint32_t i = 0; i < count; ++i) {
            const uint32_t instance = mLightSets[i].mAmbientInstance;
            nGZSceneGraph::cIImageData *&map = mAmbientMaps[i];
            if (instance) {
                LoadAmbientMapImage(kAmbientMapType, instance, &map);
            } else if (nGZSceneGraph::cIImageData *const old = map) {
                map = nullptr;
                ReleaseMap(old);
            }
        }
        mCurrentSet = 0;
        SelectHoodLightSet(mName.mString.c_str());
    }
    ReadRoomSettings(static_cast<nGZCommandParser::cIBaseParser *>(state.Get()));
    if (mBuilt) {
        ApplyLightSet();
        mDirty = 1;
        mLightingChanged = 1;
    }
    return true;
}

void cLightingManager::WorldChanged(uint32_t kind)
{
    if (kind == 2) {
        if (!mShadeTiles) return;
        mDirty = 1;
        mSunMapDirty = 1;
        mLightingChanged = 1;
    } else {
        mDirty = 1;
        if (kind == 1 || kind == 4 || kind == 3 || kind == 5 || kind == 6 || kind == 8) {
            mSunMapDirty = 1;
            mLightingChanged = 1;
        }
    }
    const float seconds = kind == 6 ? mStrengthFadeDelay : CurrentSet().mRefreshDelay;
    const float delay = seconds * 1000.0f;
    mFadeDuration = delay > mFadeDuration ? delay : mFadeDuration;
}

bool cLightingManager::DoMessage(void *data)
{
    auto *const message = static_cast<cIGZMessage2Standard *>(data);
    const uint8_t oldLighting = LightingSwitch(LightingOption::kLightingEnabled).mValue.mValue;
    const uint8_t oldNormalMapping = LightingSwitch(LightingOption::kNormalMapping).mValue.mValue;
    const uint32_t type = message->GetType();
    const uint32_t other = type - kOtherOptionRows;
    if (type == kFirstOptionRow || other < LightingOption::kCount - 1) {
        if (!message->HasData2()) return false;
        const auto *const value = static_cast<const gz::AnyBoolean *>(message->GetVoid2());
        if (!value) return false;
        const auto row = type == kFirstOptionRow ? LightingOption::kLightingEnabled
                                                 : static_cast<LightingOption::Row>(LightingOption::kPortalLighting + other);
        LightingSwitch(row).mValue.mValue = value->mValue;
        if (row == LightingOption::kNormalMapping) {
            if (oldNormalMapping == LightingSwitch(row).mValue.mValue) return false;
            MaterialOptionsChanged();
        } else if (row == LightingOption::kIntegratedShadows) {
            MaterialOptionsChanged();
        } else {
            if (row == LightingOption::kAllObjectLightsOn) {
                if (LightingSwitchOn(row)) SetSceneStrengths();
                mKeepStrength = !LightingSwitchOn(row);
            }
            OptionsChanged(oldLighting);
        }
        return true;
    }
    switch (type) {
    case kSwapHoodSet:
        if (mInitialised) SelectLightSet(std::strcmp(mName.mString.c_str(), kHoodSet) == 0 ? kHoodNightSet : kHoodSet);
        return true;
    case kSunShadowsOff:
        mSunShadows = 0;
        mDirty = 1;
        return true;
    case kToggleHoodNight:
        if (mInitialised) ToggleHoodNight(message);
        return true;
    case kTimeOfDay:
    case kTimeOfDayB:
        if (void *const pools = static_cast<ifaces::cITSSGSystem *>(GetCachedStateService())->GetPoolManager())
            static_cast<cIPoolManager *>(pools)->UpdateViewers();
        SelectTimeOfDayLightSet();
        return true;
    case kTimeOfDayOnly:
        SelectTimeOfDayLightSet();
        return true;
    case kLightingResources:
        ReadResourcesOf(message);
        return true;
    case kRoomSettings:
        return ReadRoomSettingsOf(message);
    case kRefresh:
        WorldChanged(message->GetData1());
        return true;
    default:
        return false;
    }
}

} // namespace nTSSG
