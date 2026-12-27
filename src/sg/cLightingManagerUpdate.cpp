// nTSSG::cLightingManager slot 10, the per-frame update 0x2df430 (lane 261110s, scenegraph LG3e). See
// sg/cLightingManager.h.
//
// The stopwatch's running test (cRZStopwatch::IsRunning, 0x1c95cf: its start time is not zero) and the scene flag
// setter 0xaeeea0 (nGZSceneGraph::RebuildLightBounds) are ours.
#include "sg/cLightingManager.h"
#include "sg/cLightingManagerDetail.h"
#include "sg/cDiffusionManager.h"
#include "sg/cLightSettings.h"
#include "sg/SGUtilities.h"

#include "game/original.h"
#include "game/vtable.h"
#include "gz/cFileParser.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZPersistResourceManager.h"
#include "ifaces/cITSPersistSystem.h"
#include "ifaces/cITSDisplayListRenderStrategy.h"
#include "gz/cIGZString.h"
#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZStopwatch.h"
#include "rz/cGZAllocatorService.h"
#include "rz/cRZFile.h"
#include "rz/cRZMessage2Standard.h"

#include <cstdint>

namespace nTSSG {

namespace {

constexpr uint32_t kScriptType = 0xadee8d84; // the resource type of the lighting scripts
constexpr uint32_t kSceneFlags = 0xc;        // what the scene gets with mSceneFlagWanted set

// The persist system's resource manager (the cached service 0xb390c0). The generated interface only knows the result as
// an opaque class, hence the cast.
cIGZPersistResourceManager *ResourceManager()
{
    auto *const system = As<ifaces::cITSPersistSystem>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
    return reinterpret_cast<cIGZPersistResourceManager *>(system->GetResourceManager());
}

// The cRZStopwatch running test (0x1c95cf).
bool IsRunning(cRZStopwatch *watch) { return watch->IsRunning(); }

// 0xaeeea0 (ours): the scene's light bound shapes rebuilt for the flags.
void SetSceneFlags(void *scene, uint32_t flags)
{
    nGZSceneGraph::RebuildLightBounds(static_cast<nGZSceneGraph::cICompositionTreeNode *>(scene), flags);
}

// The posted message's reference, released (its slot 2) when it goes (on an exception too).
struct HeldMessage {
    cRZMessage2Standard *mMessage;
    explicit HeldMessage(cRZMessage2Standard *message) : mMessage(message) {}
    HeldMessage(const HeldMessage &) = delete;
    HeldMessage &operator=(const HeldMessage &) = delete;
    ~HeldMessage()
    {
        if (mMessage) mMessage->Release();
    }
};

// The message server (when there is one) gets the message 0x4b3bc675 carrying the file parser's base parser.
void PostRanMessage(nGZCommandParser::cIFileParser *const *parserSlot)
{
    auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
    if (!server) return;
    cRZMessage2Standard *const message = new cRZMessage2Standard;
    if (message) message->AddRef();
    HeldMessage held(message);
    // ORIGINAL-BUG: a failed allocation is not checked here: the null message is called.
    message->SetType(nGZCommandParser::cFileParser::kRanMessage);
    nGZCommandParser::cIBaseParser *const parser = (*parserSlot)->GetParser(); // receiver: nGZCommandParser::cIFileParser
    message->SetIGZUnknown(parser); // the parser's cIGZUnknown (its virtual base), null for none
    server->MessageSend(message);
}

} // namespace

void cLightingManager::Update()
{
    if (mFileParser && mFileParser->IsDirty()) { // receiver: nGZCommandParser::cIFileParser
        mFileParser->RunFiles();                 // receiver: nGZCommandParser::cIFileParser
        cIGZString *const path = &mLightingPath;
        if (path->Strlen() && cRZFile::PathExists(*path)) { // receiver: cIGZString (a cRZString)
            bool ran = true;
            try {
                nGZCommandParser::cIBaseParser *const parser = mFileParser->GetParser(); // receiver: cIFileParser
                // a null parser is not checked (as the original)
                parser->RunFile(path->ToChar(), 0u);
            } catch (...) {
                ran = false;
            }
            if (ran) PostRanMessage(&mFileParser);
        }
        cLightingKeyList keys;
        ResourceManager()->GetResourceKeyListOfType(&keys, kScriptType);
        ReadLightingResources(&keys);
        if (cISceneManager *const sceneManager = mSceneManager) {
            // the scene manager is read before the settings are asked for (the original's order)
            cILightSettings *const settings = LightSettings();
            settings->Apply(sceneManager->GetScene());
        }
        mDirty = 1;
    }
    if (mDirty) {
        mRefreshWatch.Stop();
        if (!mBuilt) {
            Refresh();
        } else if (mIncrementalUpdates) {
            mRebuildStep = 1;
            mDirty = 0;
        } else {
            RebuildAll(1);
            mBuilt = 1;
        }
    }
    if (mRebuildStep) RebuildStep();
    if (!IsRunning(&mRefreshWatch)) return;
    float elapsed;
    mRefreshWatch.ElapsedAsFloat(&elapsed);
    const float duration = mFadeDuration;
    if (elapsed >= duration) { // comiss: an unordered pair takes the other branch
        EvaluateLerpLights(1.0f);
        mRefreshWatch.Stop();
        if (LightingSwitchOn(LightingOption::kUseDirtyTiles) && DiffusionLighting()) mLitObject->Reset();
        mFadeDuration = 0.0f;
        if (mSceneFlagWanted) {
            SetSceneFlags(mSceneManager->GetScene(), kSceneFlags); // receiver: nTSSG::cSceneManager, slot 17 (the scene)
            mSceneFlagSet = 1;
        }
    } else {
        const float last = mFadeElapsed;
        EvaluateLerpLights((elapsed - last) / (duration - last));
        mFadeElapsed = elapsed;
    }
    if (mUpdateLitObject && DiffusionLighting()) {
        mLitObject->PassChanges();
        return;
    }
    // The configuration change manager's render strategy is told to invalidate.
    void *const changes = TSGlobals()->GetConfigurationChangeManager();
    void *const strategy = As<cITSConfigurationChangeTarget>(changes)->GetRenderStrategy();
    As<ifaces::cITSDisplayListRenderStrategy>(strategy)->Invalidate();
}

} // namespace nTSSG
