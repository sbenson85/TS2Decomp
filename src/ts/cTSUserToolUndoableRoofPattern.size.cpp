// Changing the roof pattern with undo (src/ts/cTSUserToolUndoableRoofPattern.h). Built for size, as the original is.
#include "ts/cTSUserToolUndoableRoofPattern.h"

#include "misc/UtilitiesE.h"     // GetCachedQueriedObject
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters.h"    // GetWorldDB
#include "sg/DetailObject.h"
#include "sg/RoofGlobals.h"
#include "sg/cDisplayListCensorRenderStrategy.h"
#include "sg/cIDisplayList.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "ts/cITSProductCatalogObjects.h"
#include "ts/cTSCatalog.h"
#include "world/cWorldDB.h"
#include "world/cWorldRoof.h"

namespace {

using RoofsRef = cRZAutoRefCount<nTSWorld::cIWorldRoof>;

RoofsRef Roofs()
{
    auto *const world = static_cast<nTSWorld::cIWorldDB *>(GetWorldDB());
    return RoofsRef(static_cast<nTSWorld::cIWorldRoof *>(world->GetRoofs()));
}

} // namespace

// 0x6bed05
cTSUserToolUndoableRoofPattern::cTSUserToolUndoableRoofPattern() : mState(kNoChange) {}

// 0x6bed32
cTSUserToolUndoableRoofPattern::~cTSUserToolUndoableRoofPattern() = default;

// 0x6bed71
cIGZUnknown *__cdecl cTSUserToolUndoableRoofPattern::Create()
{
    return static_cast<cITSUserToolUndoable *>(new cTSUserToolUndoableRoofPattern);
}

// 0x6beda9
uint32_t cTSUserToolUndoableRoofPattern::UndoSelf()
{
    ReverseAll();
    return 0;
}

uint32_t cTSUserToolUndoableRoofPattern::RedoSelf()
{
    ReverseAll();
    return 0;
}

// 0x6bedb1
uint32_t cTSUserToolUndoableRoofPattern::CommitSelf()
{
    ReverseAll();
    mChanges.clear();
    mState = kNoChange;
    return 0;
}

// 0x6bf02f
bool cTSUserToolUndoableRoofPattern::SetPattern(uint32_t pattern)
{
    const RoofsRef roofs = Roofs();
    const uint32_t previous = roofs->GetRoofPattern();
    if (previous == pattern || !ShowPattern(pattern)) return false;
    roofs->SetRoofPattern(pattern);
    mChanges.push_back({pattern, previous});
    mState = kInEffect;
    return true;
}

// 0x6bef68
void cTSUserToolUndoableRoofPattern::ReverseAll()
{
    const RoofsRef roofs = Roofs();
    // ORIGINAL-BUG: oldest first also when they are taken back, which leaves the last change's previous pattern. The roof
    // tool puts only one change in a record.
    for (const Change &change : mChanges) {
        const uint32_t pattern = mState == kInEffect ? change.mPreviousPattern : change.mPattern;
        roofs->SetRoofPattern(pattern);
        ShowPattern(pattern);
    }
    if (mState == kTakenBack) {
        mState = kInEffect;
    } else if (mState == kInEffect) {
        mState = kTakenBack;
    }
}

// 0x6bee50
bool __stdcall cTSUserToolUndoableRoofPattern::ShowPattern(uint32_t pattern)
{
    using namespace nTSSG::roofdata;
    auto *const product =
        static_cast<cITSProductRoofPattern *>(TSGlobals()->GetCatalog()->FindRoofPattern(pattern, true));
    if (!product) return false;
    ReplaceTextures(kRoofTopMaterial, product->GetTopTexture(), product->GetTopBumpTexture(), product->MayUseBump());
    ReplaceTextures(kRoofUnderMaterial, product->GetUnderTexture(), nullptr, false);
    ReplaceTextures(kRoofTrimMaterial, product->GetTrimTexture(), nullptr, false);
    ReplaceTextures(kRoofEdgesMaterial, product->GetEdgesTexture(), nullptr, false);
    ReplaceTextures(kRoofStripsMaterial, product->GetTopTexture(), nullptr, false);

    if (auto *const displayList = static_cast<nGZSceneGraph::cIDisplayList *>(nGZSceneGraph::GetDetailObject())) {
        cRZAutoRefCount<nTSSG::cITSDisplayListRenderStrategy> strategy;
        nGZSceneGraph::cIDisplayListRenderStrategy *const current = displayList->GetRenderStrategy();
        if (current && current->QueryInterface(nTSSG::cITSDisplayListRenderStrategy::kIid, strategy.AsPPVoid())) {
            strategy->Invalidate();
        }
    }
    return true;
}

// 0x6bedcc
void __stdcall cTSUserToolUndoableRoofPattern::ReplaceTextures(const char *material, const char *texture,
                                                               const char *bumpTexture, bool bumpEnabled)
{
    nGZSceneGraph::cIMaterialManager *const materials = GetCachedQueriedObject();
    const nGZSceneGraph::MaterialInfo info = materials->GetInfo(materials->FindOrLoad(material));
    auto *const changed = static_cast<nGZSceneGraph::cIMaterialDefinition *>(info.material)->Clone();
    changed->SetProperty("stdMatBaseTextureName", texture);
    if (bumpTexture) {
        changed->SetProperty("stdMatNormalMapTextureName", bumpTexture);
        changed->SetProperty("stdMatNormalMapTextureEnabled", bumpEnabled ? "true" : "false");
    }
    materials->AddMaterial(changed, 0);
}
