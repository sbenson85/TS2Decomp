// nTSSG::cLightingManager, the lifecycle's leaves (lane 261110o, scenegraph LG3b part 1): slots 7, 8, 9 and 22 and
// ApplyLightSet 0x2d0730. See sg/cLightingManager.h.
//
// The scene graph system's getter 0x20defb is ours (sg/RoofFaces.h).
#include "sg/RoofFaces.h"
#include "sg/cLightingManager.h"
#include "sg/cLightingManagerDetail.h"

#include "app/AppDebugger.h"
#include "app/AppInit.h"
#include "game/original.h"
#include "gz/cFileParser.h"
#include "gz/cGZAny.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessage2Standard.h"
#include "misc/X87.h"
#include "rz/RZMemory.h" // 0x1c03b7, the messages' allocation, is a tail call to RZMemory::Malloc 0x1be3b0
#include "rz/RZMessageServer.h"
#include "rz/cGZAllocatorService.h"
#include "rz/cRZFile.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "rz/cRZStringSub.h"
#include "sg/cDiffusionManager.h"
#include "sg/cLerpLightSet.h"
#include "sg/cLightMapManager.h"
#include "sg/cSceneManager.h"
#include "world/cPartitionManager.h"
#include "world/cWorldDB.h"

#include <cmath>
#include <cstring>
#include <new>
#include <string>

namespace nTSSG {

namespace {

constexpr uint32_t kLightingPaths = 0x6c9f7a1f; // the app option slot 22 lists the lighting directories of
constexpr double kEpsilon = 1e-6;               // ApplyLightSet's "above zero" (a double)
constexpr uint32_t kLightSetChanged = 0xcbc20880; // ApplyLightSet's first message
constexpr uint32_t kLightSetIndoor = 0x8a;        // and its second (data 1: the current set is set 1)

// A node of the list of strings the app's option lists fill (0x20 bytes; AllocateListNodes' nodes, the texts' buffers
// the allocator service's: DestroyStringListNodes frees them through 0x152b80).
struct PathNode {
    PathNode *mNext;
    PathNode *mPrev;
    GZString mText;
};
static_assert(sizeof(PathNode) == 0x20, "PathNode: a std::list<std::string> node");

// The x87's fistp qword (under a truncating control word) of `v`, the low word kept: the integer part, or the
// indefinite 0x8000000000000000 (low word 0) for NaNs and values out of the int64 range.
uint32_t TruncatedLow(float v)
{
    if (!(std::fabs(v) < 9223372036854775808.0f)) return 0;
    return static_cast<uint32_t>(static_cast<int64_t>(v));
}

uint32_t Bits(float v)
{
    uint32_t bits;
    std::memcpy(&bits, &v, sizeof bits);
    return bits;
}
float FromBits(uint32_t bits)
{
    float v;
    std::memcpy(&v, &bits, sizeof v);
    return v;
}

// SSE's mulss / addss of two floats where the first operand's NaN wins (quieted): for one NaN, either way gives it.
float MulFirst(float a, float b) { return std::isnan(a) ? FromBits(Bits(a) | 0x400000u) : a * b; }

// g(v) = |v| + v as the original adds it (andps then addss onto |v|): a NaN gives |v|, quieted.
float AbsPlus(float v) { return std::isnan(v) ? FromBits((Bits(v) & 0x7fffffffu) | 0x400000u) : std::fabs(v) + v; }

// ApplyLightSet's f(v) = 1 - g(0.5 - g(v) * 0.25) (the constants 0xda03e0 0.25, 0xd9c694 0.5, 0xd9c698 1.0).
float Shape(float v) { return 1.0f - AbsPlus(0.5f - AbsPlus(v) * 0.25f); }

// The scene graph system's lightmaps (its slot 48).
cILightMapManager *SystemLightMaps()
{
    return static_cast<cITSSGSystemLightMapSlot *>(GetCachedSgSystem())->GetLightMapManager();
}

// A new cRZMessage2Standard counted once (null when the allocation failed).
cIGZMessage2Standard *NewMessage()
{
    auto *const message = reinterpret_cast<cIGZMessage2Standard *>(new cRZMessage2Standard);
    if (message) message->AddRef(); // receiver: cRZMessage2Standard
    return message;
}

void Post(cIGZMessage2Standard *message)
{
    auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
    server->MessagePost(message, false); // receiver: cIGZMessageServer2
}

} // namespace

void cLightingManager::ReleaseWorld(cISceneManager *)
{
    if (DiffusionLighting()) mLitObject->Stop();
    mSunShadows = 0;
    mDirty = 0;
    mSamples.clear();
    Drop(mWorld);
    Drop(mLightMaps);
    mLightingPath.mString.clear();
    if (mFileParser) mFileParser->SetDirty(true); // receiver: nGZCommandParser::cIFileParser
    if (mSceneManager) {
        RemoveSampleLights();
        RemoveBuiltLights();
        mSkySamples.clear();
        Drop(mSceneManager);
    }
    Drop(mSunLerp);
    mSunMode = 0;
}

void cLightingManager::ReleaseLot(cISceneManager *)
{
    mSunShadows = 0;
    mDirty = 0;
    Drop(mShadeImage);
    Drop(mAmbientImage);
    mSamples.clear();
    Drop(mWorld);
    Drop(mLightMaps);
    if (mSceneManager) {
        RemoveBuiltLights();
        mSkySamples.clear();
        Drop(mSceneManager);
    }
    Drop(mSunLerp);
    mSunMode = 0;
}

void cLightingManager::SetupNeighborhood(cISceneManager *sceneManager)
{
    mTerrainScale = x87::ReciprocalStored(mTerrain->GetTileSize()); // fld1, fdivrp, fstp dword (lane 261121c)
    mGridWidth = TruncatedLow(mTerrain->GetMaxXF());
    mGridHeight = TruncatedLow(mTerrain->GetMaxYF());
    mTerrainWidth = mTerrain->GetMaxX();
    mTerrainHeight = mTerrain->GetMaxY();
    Assign(mLightMaps, SystemLightMaps());
    mSunMode = 2;
    mSunShadows = 0;
    Assign(mSceneManager, sceneManager);
    Assign(mSunLerp, NewLerpSet());
    mSunLerp->SetKeys(SampleKey(0), 2);
    BuildSunHeightMapLights();
    mBuilt = 0;
    BuildSunShadowTexture();
}

void cLightingManager::SetupLot(cISceneManager *sceneManager)
{
    // The terrain re-read before each call.
    mTerrainScale = x87::ReciprocalStored(mTerrain->GetTileSize()); // fld1, fdivrp, fstp dword (lane 261121c)
    mTerrainWidth = mTerrain->GetMaxX();
    mTerrainHeight = mTerrain->GetMaxY();
    mGridWidth = static_cast<uint32_t>(mTerrainWidth) + 1;
    mGridHeight = static_cast<uint32_t>(mTerrainHeight) + 1;
    Assign(mWorld, static_cast<nTSWorld::cIPartitionManager *>(mTerrain->GetPartitions()));
    Assign(mLightMaps, SystemLightMaps());
    if (DiffusionLighting()) mLitObject->Start();
    mSunMode = 1;
    mSunShadows = 0;
    mSunMapDirty = 1;
    Assign(mSceneManager, sceneManager);
    Assign(mSunLerp, NewLerpSet());
    mSunLerp->SetKeys(SampleKey(0), 0);
    BuildSunHeightMapLights();
    mDirty = 1;
    mBuilt = 0;
    mLightingChanged = 1;
    SelectTimeOfDayLightSet();
    cRZString text;
    // The world's name, if it has one.
    if (mTerrain->GetName(text.AsInterface()))
        FindLightingFile(text.mString.c_str());
}

bool cLightingManager::FindLightingFile(const char *name)
{
    bool found = false;
    appdebugger::ListHeader list{nullptr, 0};
    auto *const sentinel = static_cast<PathNode *>(appdebugger::AllocateListNodes(1, 0));
    sentinel->mNext = sentinel;
    sentinel->mPrev = sentinel;
    list.mHead = sentinel;
    appinit::GetAppOptionList(kLightingPaths, &list, 1, 0, 0xffffffffu);
    if (sentinel->mNext != sentinel) {
        // From the last path to the first (the loop stops once the first node has been read).
        PathNode *cursor = sentinel;
        do {
            PathNode *const node = cursor->mPrev;
            cRZString path(node->mText.c_str());
            const int32_t cut = path.RFind("/", path.Strlen() - 1, true);
            if (cut != -1) {
                {
                    // The path cut after its last separator (the cut copy destroyed before the name is appended).
                    cRZString directory;
                    Sub(path).Mid(&directory, 0, static_cast<uint32_t>(cut + 1));
                    path.mString.assign(directory.mString.c_str(), directory.mString.size());
                }
                path.mString.append(name, std::strlen(name));
                if (cRZFile::PathExists(*path.AsInterface())) {
                    mLightingPath.mString.assign(path.mString.c_str(), path.mString.size());
                    mFileParser->SetDirty(true); // receiver: nGZCommandParser::cIFileParser
                    found = true;
                }
            }
            cursor = node;
        } while (cursor != sentinel->mNext);
    }
    if (!found) {
        mLightingPath.mString.clear();
        mFileParser->SetDirty(true); // receiver: nGZCommandParser::cIFileParser
    }
    appdebugger::DestroyStringListNodes(&list, list.mHead);
    FreeThroughAllocatorService(list.mHead, 1);
    return found;
}

void cLightingManager::ApplyLightSet()
{
    const cLightSet &set = CurrentSet();
    if (mSkyLightEnabled && mLitObject) {
        mLitObject->SetSettings(set.mDiffusion);
    }
    const float shade = MulFirst(set.mProjectiveShadowStrength, mShadowStrengthScale);
    float plain[3] = {0, 0, 0};
    float shaded[3] = {0, 0, 0};
    const float *const up = UpNormal();
    EvaluateAmbient(up, plain);
    if (static_cast<double>(mSunFalloff) > kEpsilon) {
        EvaluateAmbientShaded(up, shade, shaded);
    } else {
        std::memcpy(shaded, plain, sizeof shaded);
    }
    mShadowTint = {1.0f, 1.0f, 1.0f};
    float *const out = &mShadowTint.x;
    for (int c = 0; c < 3; ++c) {
        const float below = Shape(plain[c]);
        const float above = Shape(shaded[c]);
        if (static_cast<double>(below) > kEpsilon) out[c] = above / below;
    }
    mLightSetChanged = 1;

    // ORIGINAL-BUG: a failed allocation is used anyway (SetType, SetData1 and the post are not null-checked).
    cIGZMessage2Standard *const first = NewMessage();
    cIGZMessage2Standard *volatile firstUsed = first;
    firstUsed->SetType(kLightSetChanged); // receiver: cRZMessage2Standard
    Post(first);
    cIGZMessage2Standard *const second = NewMessage();
    cIGZMessage2Standard *volatile secondUsed = second;
    secondUsed->SetType(kLightSetIndoor);  // receiver: cRZMessage2Standard
    secondUsed->SetData1(mCurrentSet == 1); // receiver: cRZMessage2Standard
    Post(second);
    if (second) second->Release(); // receiver: cRZMessage2Standard
    if (first) first->Release();   // receiver: cRZMessage2Standard
}

} // namespace nTSSG
