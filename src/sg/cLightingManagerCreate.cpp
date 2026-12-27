// nTSSG::cLightingManager's construction and destruction (lane 261110t, scenegraph LG3f; a real constructor and
// destructor since lane 261209i): Create 0x2d83a0, the constructor 0x2ca6f0, the destructor 0x2cb800, and the small
// pieces they build: the room settings blocks (0xb3d240 / 0x2cbbb0) and the sun height map's destructor (0x2cb6c0).
// See sg/cLightingManager.h. The lighting states' defaults (0xb3cfb0) are in gz/LightingCommands.cpp.
//
// Library code the members' types bring (not ours, never hooked; the test checks their shapes): the std::set
// constructors, inserts and destructors (0x1c02fb, 0x1c0366, 0x15d790, 0x2c9bd0), the vectors' destructors and growth
// (0x177770, 0x2cb550, 0x2cb5d0, 0x2cb650, 0x2c9590) and std::string::assign (0x144402).
#include "sg/cLightingManager.h"
#include "sg/cLightingManagerDetail.h"

#include "gz/LightingCommands.h"
#include "gz/cFileParser.h"
#include "sg/SGLightInterfaces.h"
#include "sg/cDiffusionManager.h"
#include "sg/cImageData.h"
#include "sg/cLerpLightSet.h"
#include "sg/cLightMapManager.h"
#include "sg/cLightRefNode.h"
#include "sg/cLightingParserState.h"
#include "sg/cSceneManager.h"
#include "simantics/cTSBehaviorTree.h" // RefPtrVector
#include "world/cPartitionManager.h"
#include "world/cWorldDB.h"

#include <algorithm>
#include <cstring>
#include <iterator>

namespace nTSSG {

namespace {

// The counted vectors (one reference per element) as the behaviour tree's vector of references, whose Destroy
// releases each element and frees the block.
template <class T> RefPtrVector &AsRefs(std::vector<T> &v)
{
    static_assert(sizeof(T) == 4 && sizeof(std::vector<T>) == sizeof(RefPtrVector));
    return reinterpret_cast<RefPtrVector &>(v);
}

// A counted pointer the destructor lets go of when it is not null (the member is left as it is).
template <class T> void LetGo(T *held)
{
    if (held) held->Release();
}

} // namespace

// ---- the room settings blocks ----------------------------------------------------------------------------------------

cLightSettingsBlock::cLightSettingsBlock()
{
    mConfig.mType = 4;
    mConfig.mBrightness = 1.0f;
    mConfig.mVerticalScale = 3.0f;
    mConfig.mSideSum = 0.2f;
    mConfig.mSideScale = 3.0f;
    mConfig.mUpToSides = 0.2f;
    mConfig.mTilt = 0.5f;
    mConfig.mFactor = 0.0f;
    mConfig.mLightMapWeight = 0.0f;
    mConfig.mLightMapScale = 1.0f;
    mConfig.mDeltaIntensity = 1.0f;
    mConfig.mAdjust = 0.0f;
}

cLightSettingsBlock::~cLightSettingsBlock() = default;

// ---- the light sets ------------------------------------------------------------------------------------------------

cLightSet::cLightSet(const LightingState &state)
    : mName(state.mName.mString.data(), static_cast<uint32_t>(state.mName.mString.size()))
{
    // The script's values under the manager's names, member by member (the layouts match from +0x20 on).
    const LightingValues &v = state.mValues;
    const auto vector = [](const float(&f)[3]) { return cLightVector{f[0], f[1], f[2]}; };
    mEnabled = static_cast<uint32_t>(v.mEnabled.to_ulong());
    for (size_t i = 0; i < std::size(mLights); ++i) {
        mLights[i].mColour = vector(v.mLights[i].color);
        mLights[i].mIntensity = v.mLights[i].intensity;
        mLights[i].mDirection = vector(v.mLights[i].direction);
    }
    mAmbientInstance = v.mLightMap;
    mTint = vector(v.mLightMapTint);
    for (size_t i = 0; i < std::size(mModifiers); ++i)
        mModifiers[i] = {v.mModifiers[i].a, v.mModifiers[i].b, v.mModifiers[i].c, v.mModifiers[i].d};
    mSkyColour = vector(v.mUnlitRoomColor);
    mSkyReach = v.mUnlitRoomThreshold;
    mAmbient = vector(v.mSkylight);
    mEnvironment = vector(v.mEnvironment);
    mParticles = vector(v.mParticles);
    mUIShade = vector(v.mUIShade);
    mProjectiveShadowStrength = v.mProjectiveShadowStrength;
    mFlatShade = vector(v.mFlatShade);
    mSimsScale = v.mFlatShadeSims;
    mObjectsScale = v.mFlatShadeObjects;
    mIndoorScale = v.mFlatShadeIndoors;
    mPortalSaturation = v.mPortalSaturation;
    mObjectLightThreshold = v.mObjectLightThreshold;
    mFogColour = vector(v.mFogColor);
    mFogNear = v.mFogA;
    mFogFar = v.mFogB;
    const LightingValues::Diffusion &d = v.mDiffusion;
    const float diffusion[12] = {d.insideFloorAmbient,    d.insideWallAmbient,      d.insideAmbientColor[0],
                                 d.insideAmbientColor[1], d.insideAmbientColor[2],  d.outsideFloorAmbient,
                                 d.outsideWallAmbient,    d.outsideAmbientColor[0], d.outsideAmbientColor[1],
                                 d.outsideAmbientColor[2], d.wallThreshold,         d.floorThreshold};
    std::copy(std::begin(diffusion), std::end(diffusion), mDiffusion);
    mRefreshDelay = v.mTransitionA;
    mTransitionB = v.mTransitionB;
    std::copy(std::begin(v.mUnidentified208), std::end(v.mUnidentified208), mUnidentified208);
}

// ---- the manager -----------------------------------------------------------------------------------------------------

cLightingManager *__cdecl cLightingManager::Create() { return new cLightingManager; }

cLightingManager::cLightingManager()
    : mRefCount(0), mInitialised(0), mLitObject(nullptr), mTerrain(nullptr), mWorld(nullptr), mLightMaps(nullptr),
      mSceneManager(nullptr), mParserState(nullptr), mFileParser(nullptr), mShadeImage(nullptr),
      mAmbientImage(nullptr), mSunMode(0), mSkyLightEnabled(0), mPortalSky(1), mFixedBounce(0), mDebugPortals(0),
      mSkyMode(3), mUseDefaultName(1), mKeepStrength(1), mObjectLightScale(1.0f), mPortalDirectScale(0.0f),
      mFlatSunFraction(0.0f), mShadeTiles(0), mShadeWalls(1), mSunHMLight(1), mSunLightValue(0.12f),
      mUnidentified64(0.9f), mDrawSunHeights(0), mSunShadows(0), mSunMapDirty(1), mWallDrivenPortals(0),
      mMorningEvening(1), mObjectLightJitter(0.0f), mPortalJitter(0.0f), mPortalLightOffset(0.3f),
      mShadowStrengthScale(1.0f), mDirty(0), mBuilt(0), mLightSetChanged(0), mLightingChanged(1),
      mUpdateLitObject(0), mSceneFlagWanted(0), mSceneFlagSet(0), mIncrementalUpdates(0), mRebuildStep(0),
      mCurrentSet(0xffffffff), mTileToCeiling(0.25f), mPortalScale(1.0f), mSampleSaturation(1.0f),
      mThresholdLightsByArea(0), mPortalReach(1.0f), mPortalShadeAligned(0.0f), mPortalShadeCrossed(0.0f),
      mShadePortalColors(1), mPortalAmbientScale(1.0f), mTileAmbientScale(1.0f), mTerrainScale(1.0f),
      mGridWidth(0x41), mGridHeight(0x41), mTerrainWidth(0x40), mTerrainHeight(0x40), mSunLerp(nullptr),
      mOutdoorFlatLerp(nullptr), mIndoorFlatLerp(nullptr), mUnidentified234(0), mFogNode(nullptr), mFogLight(nullptr),
      mSunBlendScale(1.0f), mShadowBlendScale(1.0f), mSunFalloff(1.0f), mSampleScale(1.0f), mSampleMargin(1.0f),
      mShadowTint{1.0f, 1.0f, 1.0f}, mDefaultSet(LightingState()), mFadeDuration(0.0f), mFadeElapsed(0.0f), mStrengthFadeDelay(0.5f),
      mPortalGroups{0, 0, 0}, mShadeGroup(0), mEnvironmentGroup(0)
{
    // The refresh clock (the stopwatch's initialiser, 0x1c9030; it has no constructor of its own) comes after the
    // members (the original's between mDefaultSet and mFadeDuration); nothing between reads them.
    mRefreshWatch.Construct(4);

    // The message types DoMessage answers.
    static constexpr uint32_t kMessageTypes[] = {0x4b3bc675, 0xeb425393, 0x8d,       0x2df90c05, 0xfb96149,
                                                 0xfb96150,  0xfe3cf23,  0xb23b7d66, 0xd23b7d7c};
    for (uint32_t type : kMessageTypes) mMessageTypes.insert(type);

    // One light set, the defaults named "test"; the current set is -1 while it is appended.
    LightingState defaults;
    defaults.mName.mString.assign("test", 4);
    mLightSets.push_back(cLightSet(defaults));
    mCurrentSet = 0;
}

cLightingManager::~cLightingManager()
{
    // mRefreshWatch: its destructor (0x140fe0) does nothing.
    LetGo(mFogLight);
    LetGo(mFogNode);
    LetGo(mIndoorFlatLerp); // cRZRefCount's release
    LetGo(mOutdoorFlatLerp);
    LetGo(mSunLerp);
    AsRefs(mBuiltLights).Destroy();
    AsRefs(mAmbientMaps).Destroy();
    LetGo(mAmbientImage);
    LetGo(mShadeImage);
    LetGo(mFileParser);
    if (mParserState) static_cast<cIGZUnknown *>(mParserState)->Release(); // through its virtual base
    LetGo(mSceneManager);
    LetGo(mLightMaps);
    LetGo(mWorld);
    LetGo(mTerrain);
    LetGo(mLitObject);
    // The other members (the strings, the vectors of plain values, the sets, the settings blocks, the height map, the
    // texture handle and mMessageTypes) go by their own destructors, from the last to the first.
}

} // namespace nTSSG
