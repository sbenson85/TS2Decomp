// nTSSG::cLightingManager, the two rebuild drivers (lane 261110a, scenegraph LG4h): RebuildStep 0x2d3a50 (one phase at a
// time under a 10 ms budget) and RebuildAll 0x2d4010 (every phase at once). See sg/cLightingManager.h.
//
// The scene flag setter 0xaeeea0 is ours (nGZSceneGraph::RebuildLightBounds: the light bound shapes rebuilt under the
// scene).
#include "sg/cLightingManager.h"
#include "sg/cLightingManagerDetail.h"
#include "sg/cSceneManager.h"
#include "sg/cDiffusionManager.h"
#include "sg/cLightMapManager.h"

#include "compgeom/ConvexMath.h"
#include "sg/SGUtilities.h"

#include <vector>

namespace nTSSG {

namespace {

using nGZCompGeom::convex::MulS;

} // namespace
// The debug bounce colour (g_FixedBounceColor0, the game's 0xffd9a0). Named so a test can tell it from the game's.
extern const float kRebuildFixedColour[3];
const float kRebuildFixedColour[3] = {1.0f, 0.0f, 0.0f};
namespace {
constexpr float kThousand = 1000.0f;
constexpr uint32_t kSceneFlags = 0xc;        // what the scene gets with mSceneFlagWanted set

constexpr uint32_t kStepBudget = 10; // RebuildStep's milliseconds (mode 4 stopwatch units)
constexpr int32_t kStepRounds = 100; // RebuildStep's phases at most per call

// A stopwatch on the stack, built as the original builds it (0x1c9030; its destructor 0x140fe0 does nothing).
struct LocalStopwatch {
    union {
        cRZStopwatch value;
    };
    explicit LocalStopwatch(int32_t mode) { value.Construct(mode); }
    LocalStopwatch(const LocalStopwatch &) = delete;
    LocalStopwatch &operator=(const LocalStopwatch &) = delete;
    ~LocalStopwatch() {}
};

// 0xaeeea0 (ours): the scene's light bound shapes rebuilt for the flags.
void SetSceneFlags(void *scene, uint32_t flags)
{
    nGZSceneGraph::RebuildLightBounds(static_cast<nGZSceneGraph::cICompositionTreeNode *>(scene), flags);
}

// LightRoomsBySky, LightListedBySky and SendSkyLight take portal lights as (begin, count: a signed division of the byte
// span), or (0, 0) when the vector is empty.
using PortalLightPass = void (cLightingManager::*)(const uint8_t *lights, int32_t count);
void PassPortalLights(cLightingManager *manager, PortalLightPass pass, const std::vector<cPortalLight> &lights)
{
    if (lights.empty()) {
        (manager->*pass)(nullptr, 0);
        return;
    }
    const auto *const begin = reinterpret_cast<const uint8_t *>(lights.data());
    const auto *const end = reinterpret_cast<const uint8_t *>(lights.data() + lights.size());
    (manager->*pass)(begin, static_cast<int32_t>(end - begin) / static_cast<int32_t>(sizeof(cPortalLight)));
}

} // namespace

// The current set's bounce colour (+0x19c) to mLightMaps's slot 8, unless both g_Switch88 and the byte 0xffde34 are set:
// then the fixed colour, and only when 0xffde94 is set.
void cLightingManager::PassBounceColour()
{
    if (!LightingSwitchOn(LightingOption::kUseDirtyTiles) || !DiffusionLighting())
        mLightMaps->SetColor(&CurrentSet().mFlatShade.x);
    else if (LightingSwitchOn(LightingOption::kDebugDirtyTiles))
        mLightMaps->SetColor(kRebuildFixedColour);
}

// mUpdateLitObject from g_Switch88 and mLightingChanged (then cleared); the scene's flags given or taken back; under g_RefreshSwitch
// (`refresh`) mRefreshWatch restarted, mFadeElapsed cleared and, when mFadeDuration is 0, mFadeDuration raised to the current
// set's mRefreshDelay * 1000.
void cLightingManager::SettleScene()
{
    mUpdateLitObject = LightingSwitchOn(LightingOption::kUseDirtyTiles) && !mLightingChanged;
    mLightingChanged = 0;
    if (mSceneFlagWanted) {
        // receiver: nTSSG::cSceneManager (mSceneManager), slot 17 (the scene)
        SetSceneFlags(mSceneManager->GetScene(), kSceneFlags);
        mSceneFlagSet = 1;
    } else if (mSceneFlagSet) {
        SetSceneFlags(mSceneManager->GetScene(), 0); // receiver: nTSSG::cSceneManager, slot 17 (the scene)
        mSceneFlagSet = 0;
    }
}

void cLightingManager::RestartRefresh()
{
    mRefreshWatch.Restart();
    const float last = mFadeDuration;
    mFadeElapsed = 0;
    if (last == 0.0f) {
        const float wanted = MulS(CurrentSet().mRefreshDelay, kThousand);
        mFadeDuration = wanted > last ? wanted : last; // maxss: a NaN keeps the old value
    }
}

void cLightingManager::RebuildStep()
{
    LocalStopwatch phase(4);
    LocalStopwatch budget(4);
    budget.value.Start();
    int32_t rounds = kStepRounds;
    // the rooms' lights go to the lerp sets: read where used (after the phase's builder, in phase 20)
    const auto LerpRooms = [this] { return LightingSwitchOn(LightingOption::kUseDirtyTiles) && !mLightingChanged; };
    for (;;) {
        --rounds;
        if (budget.value.Elapsed() >= kStepBudget) break;
        phase.value.Restart();
        switch (mRebuildStep) {
        case 0:
            return;
        case 1:
            mRebuildStep = (mSunMode != 2) + 2;
            break;
        case 2: // the sun mode 2 rebuild
            RemoveBuiltLights();
            BuildSunHeightMapLights();
            BuildSunShadowTexture();
            EvaluateLerpLights(1.0f);
            mRebuildStep = 0;
            break;
        case 3:
            RelightSceneObjects();
            ++mRebuildStep;
            break;
        case 4:
            PassBounceColour();
            mPortalLights.clear();
            ++mRebuildStep;
            break;
        case 5:
            RemoveBuiltLights();
            RemoveSampleLights();
            ++mRebuildStep;
            break;
        case 6:
            BuildFlatOutdoorLights(1);
            if (DiffusionLighting()) {
                ++mRebuildStep;
            } else {
                mLightingChanged = 1;
                mRebuildStep = 22;
            }
            break;
        case 7:
            BuildSunHeightMapLights();
            ++mRebuildStep;
            break;
        case 8:
            BuildRoomPortals();
            ++mRebuildStep;
            break;
        case 9:
            RefreshPortalObjects();
            ++mRebuildStep;
            break;
        case 10:
            mLitObject->PortalLightsOfScenePublicLots(&mPortalLights);
            ++mRebuildStep;
            break;
        case 11:
            mLitObject->DiffuseUnlit(&mPortalLights);
            if (LightingSwitchOn(LightingOption::kPortalLighting)) ++mRebuildStep;
            else mRebuildStep = 15;
            break;
        case 12:
            if (RefreshSwitch()) BuildPortalLights(&mPortalLights);
            else ApplyPortalLights();
            ++mRebuildStep;
            break;
        case 13:
            if (!RefreshSwitch())
                mLitObject->PortalLightsOfScene(&mPortalLights);
            ++mRebuildStep;
            break;
        case 14:
            mLitObject->DiffuseUnlit(&mPortalLights);
            ++mRebuildStep;
            break;
        case 15:
            SamplePortals();
            ++mRebuildStep;
            break;
        case 16:
            mRebuildStep = 17;
            PassPortalLights(this, &cLightingManager::SendSkyLight, mPortalLights);
            break;
        case 17:
            BuildRoomLights();
            ++mRebuildStep;
            break;
        case 18:
            if (LerpRooms()) mLitObject->ReadLightMapsAndCollect();
            else mLitObject->ReadLightMaps();
            ++mRebuildStep;
            break;
        case 19:
            mRebuildStep = 20;
            if (LightingSwitchOn(LightingOption::kNormalMapping)) mLightMaps->UpdateIncidence();
            break;
        case 20:
            RebuildSunHeights();
            if (LerpRooms()) { // read after RebuildSunHeights
                LightTiles();
                LightListedWalls();
            } else {
                LightOutdoorTiles();
                LightWalls();
            }
            ++mRebuildStep;
            break;
        case 21:
            BlendLotEdges();
            ++mRebuildStep;
            break;
        case 22:
            if (!RefreshSwitch()) mLightMaps->SetTransition(true);
            ++mRebuildStep;
            break;
        case 23:
            SettleScene();
            mRebuildStep = 0;
            mBuilt = 1;
            mLightSetChanged = 0;
            if (RefreshSwitch()) RestartRefresh();
            break;
        default:
            break;
        }
        if (rounds <= 0) {
            --rounds;
            break;
        }
    }
    if (rounds > 0) budget.value.Elapsed();
    else mRebuildStep = 0;
}

void cLightingManager::RebuildAll(uint32_t lerp)
{
    if (!mSceneManager) return;
    const bool refresh = RefreshSwitch() && static_cast<uint8_t>(lerp);
    LocalStopwatch total(5);
    total.value.Start();
    LocalStopwatch phase(5);
    phase.value.Restart();
    RelightSceneObjects();
    phase.value.Restart();
    std::vector<cPortalLight> portals;
    PassBounceColour();
    RemoveSampleLights();
    RemoveBuiltLights();
    if (mSunMode == 2) {
        BuildSunHeightMapLights();
        BuildSunShadowTexture();
        mDirty = 0;
        return;
    }
    if (DiffusionLighting()) {
        BuildSunHeightMapLights();
        if (DiffusionLighting()) {
            phase.value.Restart();
            BuildRoomPortals();
            RefreshPortalObjects();
            phase.value.Restart();
            mLitObject->PortalLightsOfScenePublicLots(&portals);
            mLitObject->DiffuseUnlit(&portals);
            if (LightingSwitchOn(LightingOption::kPortalLighting)) {
                phase.value.Restart();
                if (RefreshSwitch()) BuildPortalLights(&portals);
                else ApplyPortalLights();
                phase.value.Restart();
                if (!RefreshSwitch())
                    mLitObject->PortalLightsOfScene(&portals);
                mLitObject->DiffuseUnlit(&portals);
            }
            phase.value.Restart();
            if (LightingSwitchOn(LightingOption::kUseDirtyTiles) && !mLightingChanged) mLitObject->ReadLightMapsAndCollect();
            else mLitObject->ReadLightMaps();
            if (!refresh && LightingSwitchOn(LightingOption::kNormalMapping)) mLightMaps->UpdateIncidence();
            phase.value.Restart();
            RebuildSunHeights();
            if (LightingSwitchOn(LightingOption::kUseDirtyTiles) && !mLightingChanged) {
                LightTiles();
                LightListedWalls();
            } else {
                LightOutdoorTiles();
                LightWalls();
            }
            phase.value.Restart();
            SamplePortals();
            if (LightingSwitchOn(LightingOption::kUseDirtyTiles) && !mLightingChanged) {
                phase.value.Restart();
                PassPortalLights(this, &cLightingManager::LightListedBySky, portals);
            } else {
                phase.value.Restart();
                PassPortalLights(this, &cLightingManager::LightRoomsBySky, portals);
            }
            phase.value.Restart();
            BuildRoomLights();
        }
    }
    BuildFlatOutdoorLights(static_cast<uint8_t>(lerp));
    BlendLotEdges();
    phase.value.Restart();
    if (!refresh) mLightMaps->SetTransition(static_cast<uint8_t>(lerp) != 0);
    if (!LightingSwitchOn(LightingOption::kTestLightingUpdates)) mDirty = 0;
    mLightSetChanged = 0;
    if (refresh) RestartRefresh();
    else if (LightingSwitchOn(LightingOption::kUseDirtyTiles) && DiffusionLighting())
        mLitObject->Reset();
    SettleScene();
}

} // namespace nTSSG
