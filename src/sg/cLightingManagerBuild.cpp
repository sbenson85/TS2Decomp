// nTSSG::cLightingManager, the light builders' leaves (lane 261109j, scenegraph LG4a): the largest / smallest vector
// predicates, the light removal and lerp evaluation the Rebuild functions and the lifecycle slots call, the sun height
// map rebuild and the portal sampler. See sg/cLightingManager.h.
#include "sg/cLightingManager.h"
#include "sg/cLightingManagerDetail.h"

#include "compgeom/ConvexMath.h"
#include "misc/SmallVirtuals.h" // cTSSGObjectsFilter
#include "rz/cRZStopwatch.h"
#include "sg/cIDiffusionLightExtension.h"
#include "sg/cLerpLightSet.h"
#include "sg/cLightMapManager.h" // LightMapStopwatch

#include <algorithm>
#include <cmath>

namespace nTSSG {

namespace {

constexpr uint32_t kSceneObjectIid = 0xfa1c39ed; // what the scene's objects are asked (IsKindOf) in 0x2e4b50

using nGZCompGeom::convex::AddS;
using nGZCompGeom::convex::DivS;
using nGZCompGeom::convex::MulS;
using nGZCompGeom::convex::Negated;
using nGZCompGeom::convex::SubS;

} // namespace

// The built lights and the portal records' objects are scene nodes (cILightRefNode and the like), held as words.
cIGZUnknown *cBuiltRef::Unknown() const { return static_cast<cIGZUnknown *>(mObject); }
nGZSceneGraph::cICompositionTreeNode *cBuiltRef::Node() const
{
    return static_cast<nGZSceneGraph::cICompositionTreeNode *>(mObject);
}

cBuiltRef::cBuiltRef(const cBuiltRef &other) : mObject(other.mObject)
{
    if (mObject) Unknown()->AddRef();
}

cBuiltRef::~cBuiltRef()
{
    if (mObject) Unknown()->Release();
}

cLerpRef::cLerpRef(const cLerpRef &other) : mSet(other.mSet)
{
    if (mSet) mSet->AddRef();
}

cLerpRef::~cLerpRef()
{
    if (mSet) mSet->Release();
}

cSkySample::cSkySample() : mWeights{}, mTileCount(0), mWallCount(0), mPortalCount(0)
{
    const float *const zero = ZeroVector();
    for (int32_t i = 0; i < 6; ++i) {
        mVectors[i][0] = zero[0];
        mVectors[i][1] = zero[1];
        mVectors[i][2] = zero[2];
    }
}

int32_t __cdecl cLightingManager::LargestOfSix(const float *vectors)
{
    const float n0 = SizeOf(vectors);
    const float n1 = SizeOf(vectors + 3);
    float best = n0;
    if (n1 > n0) best = n1;
    int32_t index = n1 > n0;
    for (int32_t i = 2; i < 6; ++i) {
        const float n = SizeOf(vectors + 3 * i);
        if (n > best) {
            index = i;
            best = n;
        }
    }
    return index;
}

int32_t __cdecl cLightingManager::LargestOfFour(const float *vectors)
{
    const float n0 = SizeOf(vectors);
    const float n1 = SizeOf(vectors + 3);
    float best = n0;
    if (n1 > n0) best = n1;
    int32_t index = n1 > n0;
    for (int32_t i = 2; i < 4; ++i) {
        const float n = SizeOf(vectors + 3 * i);
        if (n > best) {
            index = i;
            best = n;
        }
    }
    return index;
}

int32_t __cdecl cLightingManager::SmallestOfSix(const float *vectors)
{
    const float n0 = SizeOf(vectors);
    const float n1 = SizeOf(vectors + 3);
    float best = n0;
    if (best > n1) best = n1;
    int32_t index = n0 > n1;
    for (int32_t i = 2; i < 6; ++i) {
        const float n = SizeOf(vectors + 3 * i);
        if (best > n) {
            index = i;
            best = n;
        }
    }
    return index;
}

void cLightingManager::RemoveBuiltLights()
{
    for (uint32_t i = 0; i < mBuiltLights.size(); ++i) mSceneManager->RemoveNode(mBuiltLights[i].Node());
    mBuiltLights.clear();
    if (!RefreshSwitch() || !DiffusionLighting()) mSunLerp->Clear();
}

void cLightingManager::RemoveSampleLights()
{
    for (uint32_t s = 0; s < SkySampleCount(); ++s) {
        cSkySample &sample = SkySample(s);
        for (uint32_t i = 0; i < sample.mLights.size(); ++i) mSceneManager->RemoveNode(sample.mLights[i].Node());
        if (!DiffusionLighting()) {
            if (sample.mLightLerp) {
                sample.mLightLerp->ClearActive();
                sample.mLightLerp->FadeOutUnused();
            }
            if (sample.mPortalLerp) {
                sample.mPortalLerp->ClearActive();
                sample.mPortalLerp->FadeOutUnused();
            }
        } else if (!RefreshSwitch()) {
            if (sample.mLightLerp) sample.mLightLerp->Clear();
            if (sample.mPortalLerp) sample.mPortalLerp->Clear();
        }
        for (uint32_t i = 0; i < sample.mPortals.size(); ++i) {
            nGZSceneGraph::cICompositionTreeNode *const other = sample.mPortals[i].mOther.Node();
            if (other) other->GetParent()->RemoveChild(other);
        }
        sample.mLights.clear();
        sample.mPortals.clear();
    }
}

void cLightingManager::EvaluateLerpLights(float t)
{
    mSunLerp->Evaluate(t);
    mOutdoorFlatLerp->Evaluate(t);
    mIndoorFlatLerp->Evaluate(t);
    for (uint32_t s = 0; s < SkySampleCount(); ++s) {
        cSkySample &sample = SkySample(s);
        if (sample.mLightLerp) sample.mLightLerp->Evaluate(t);
        if (sample.mPortalLerp) sample.mPortalLerp->Evaluate(t);
    }
    mLightMaps->Advance(t);
}

void cLightingManager::RefreshPortalObjects()
{
    if (RefreshSwitch()) return;
    // The portal objects' diffusion faces are switched off (intensity 0); one reference is held between them.
    cIDiffusionLightExtension *held = nullptr;
    auto refresh = [&held](nGZSceneGraph::cICompositionTreeNode *node) {
        Drop(held);
        if (node->FindExtension(cIDiffusionLightExtension::kIid, reinterpret_cast<void **>(&held), nullptr))
            held->SetSourceIntensity(0.0f);
    };
    for (uint32_t s = 0; s < SkySampleCount(); ++s) {
        cSkySample &sample = SkySample(s);
        for (uint32_t i = 0; i < sample.mPortals.size(); ++i) {
            nGZSceneGraph::cICompositionTreeNode *const first = sample.mPortals[i].mObject.Node();
            nGZSceneGraph::cICompositionTreeNode *const second = sample.mPortals[i].mOther.Node();
            if (first) refresh(first);
            if (second) refresh(second);
        }
    }
    if (held) held->Release();
}

void cLightingManager::RelightSceneObjects()
{
    cTSSGObjectsFilter filter;
    nGZSceneGraph::cICompositionTreeNode *const scene = mSceneManager->GetScene();
    NodeRange range;
    scene->MakeIterator44(&range, 0, &filter);
    while (!range.AtEnd()) {
        if (range.mCursor->Get()->IsKindOf(kSceneObjectIid)) ApplyObjectLighting(range.mCursor->Get(), nullptr);
        range.mCursor->Next();
    }
}

void cLightingManager::RebuildSunHeights()
{
    const cLightVector sun = CurrentSet().mLights[0].mDirection;
    if (mShadeTiles || mDrawSunHeights) {
        LightMapStopwatch watch;
        if (mSunMapDirty || mLightSetChanged) {
            watch.value.Restart();
            nTSWorld::cIWorldDB *const db = mTerrain;
            mSunHeights.mBlendScale = mSunBlendScale;
            cSunHeightMap::BuildGround(&mSunHeights, db, 8);
            if (mShadeWalls) {
                cSunHeightMap::AddWalls(&mSunHeights, db, 8, &sun.x);
                cSunHeightMap::AddRoofs(&mSunHeights, db, 8);
                const float away[3] = {Negated(sun.x), Negated(sun.y), Negated(sun.z)};
                cSunHeightMap::AddAwnings(&mSunHeights, db, 8, away);
            }
            mSunMapDirty = 0;
            watch.value.Stop();
        }
        watch.value.Restart();
        mSunHeights.BuildShadow(&sun.x);
        watch.value.Stop();
    }
    mSunShadows = mShadeTiles;
}

void cSkySample::Clear()
{
    const float *const zero = ZeroVector();
    mTileCount = 0;
    mWallCount = 0;
    mPortalCount = 0;
    for (int32_t i = 0; i < 6; ++i) {
        mVectors[i][0] = zero[0];
        mVectors[i][1] = zero[1];
        mVectors[i][2] = zero[2];
        mWeights[i] = 0.0f;
    }
}

void cLightingManager::SamplePortals()
{
    for (uint32_t s = 0; s < SkySampleCount(); ++s) SkySample(s).Clear();
    LightMapStopwatch watch;
    watch.value.Restart();
    SampleRoomTiles();
    watch.value.Restart();
    SampleWallPortals();
    watch.value.Restart();
    AddPortalRecords();
    if (mSkySamples.empty()) return;
    for (uint32_t s = 0; s < SkySampleCount(); ++s) {
        cSkySample &sample = SkySample(s);
        for (int32_t i = 0; i < 6; ++i) {
            const float w = sample.mWeights[i];
            if (w != 0.0f) {
                sample.mVectors[i][0] = DivS(sample.mVectors[i][0], w);
                sample.mVectors[i][1] = DivS(sample.mVectors[i][1], w);
                sample.mVectors[i][2] = DivS(sample.mVectors[i][2], w);
            }
        }
    }
}

void cLightingManager::AddPortalRecords()
{
    for (uint32_t s = 0; s < SkySampleCount(); ++s) {
        for (uint32_t i = 0; i < SkySample(s).mPortals.size(); ++i) {
            const cPortalRecord &record = SkySample(s).mPortals[i];
            const int32_t index = record.mSample;
            if (index == -1 || index == 0 || static_cast<uint32_t>(index) >= SkySampleCount()) continue;
            cSkySample &target = SkySample(static_cast<uint32_t>(index));
            const float scale = mPortalScale;
            const float c0 = MulS(record.mColor[0], scale);
            const float c1 = MulS(record.mColor[1], scale);
            const float c2 = MulS(record.mColor[2], scale);
            const float front = record.mNormal[0]; // the normal's x weighs the front side by its sign
            const float back = record.mNormal[1]; // and its y the back
            const float f0 = MulS(front, c0), f1 = MulS(front, c1), f2 = MulS(front, c2);
            if (front > 0.0f) {
                target.mVectors[0][0] = AddS(f0, target.mVectors[0][0]);
                target.mVectors[0][1] = AddS(f1, target.mVectors[0][1]);
                target.mVectors[0][2] = AddS(f2, target.mVectors[0][2]);
                target.mWeights[0] = AddS(front, target.mWeights[0]);
            } else {
                target.mVectors[1][0] = SubS(target.mVectors[1][0], f0);
                target.mVectors[1][1] = SubS(target.mVectors[1][1], f1);
                target.mVectors[1][2] = SubS(target.mVectors[1][2], f2);
                target.mWeights[1] = SubS(target.mWeights[1], front);
            }
            const float b0 = MulS(back, c0), b1 = MulS(c1, back), b2 = MulS(c2, back);
            if (back > 0.0f) {
                target.mVectors[2][0] = AddS(b0, target.mVectors[2][0]);
                target.mVectors[2][1] = AddS(b1, target.mVectors[2][1]);
                target.mVectors[2][2] = AddS(b2, target.mVectors[2][2]);
                target.mWeights[2] = AddS(back, target.mWeights[2]);
            } else {
                target.mVectors[3][0] = SubS(target.mVectors[3][0], b0);
                target.mVectors[3][1] = SubS(target.mVectors[3][1], b1);
                target.mVectors[3][2] = SubS(target.mVectors[3][2], b2);
                target.mWeights[3] = SubS(target.mWeights[3], back);
            }
            ++target.mPortalCount;
        }
    }
}

} // namespace nTSSG
