#include "ts/UserTools.h"

#include "compgeom/Rigid.h"
#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "gz/cGZAny.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZString.h"
#include "gz/cIGZWin.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/RZCOMDllDirectorShape.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSVisualEffectFull.h"
#include "ts/cTSCommonSystem.h"
#include "ts/cTSEffectsManager.h"
#include "ts/cTSUserToolUndoManager.h"
#include "ts/cTSUserToolUndoable.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSWinSceneGraph.h"
#include "world/WorldService.h"

#include <cstring>
#include <new>

extern "C" int __cdecl _purecall(void);

// ---- cTSUserToolBase --------------------------------------------------------------------------------------------

// 0x78d57f
cTSUserToolBase::cTSUserToolBase()
    : mSceneGraphWin(nullptr),
      mRefCount(0),
      mUnidentified0C(0),
      mMouseCaptured(false),
      mLastMouseX(-1),
      mLastMouseY(-1)
{
}

// 0x78d5a3
cTSUserToolBase::~cTSUserToolBase()
{
    if (mSceneGraphWin != nullptr) {
        mSceneGraphWin->Release();
    }
}

// 0x78d8be
bool cTSUserToolBase::QueryInterface(uint32_t iid, void **out)
{
    if (iid == 1u || iid == cITSUserTool::kIid || iid == cITSUserTool::kMessageTargetIid) {
        *out = this;
        AddRef();
        return true;
    }
    return false;
}

// 0x78d60a
uint32_t cTSUserToolBase::AddRef()
{
    ++mRefCount;
    As<cIGZUnknown>(GetCOMDirector())->AddRef();
    return mRefCount;
}

// 0x78d8e9
uint32_t cTSUserToolBase::Release()
{
    if (mRefCount != 0) {
        As<cIGZCOMDirector>(GetCOMDirector())->RemoveRef();
        --mRefCount;
        if (mRefCount != 0) return mRefCount;
    }
    delete this;
    return 0;
}

// shared 0x78db1c
bool cTSUserToolBase::Shutdown()
{
    reinterpret_cast<RZUnknownSlot *>(&mSceneGraphWin)->Assign(nullptr);
    return true;
}

// shared 0x78d9a2
bool cTSUserToolBase::SetSceneGraphWin(cIGZUnknown *win)
{
    if (mSceneGraphWin != nullptr) {
        cITSWinSceneGraph *old = mSceneGraphWin;
        mSceneGraphWin = nullptr;
        old->Release();
    }
    // Original passes &mSceneGraphWin directly to QueryInterface (writes unconditionally); a local void * avoids a
    // void ** strict-aliasing pun while preserving behavior for well-behaved COM QueryInterface implementations.
    void *out = nullptr;
    const bool ok = win->QueryInterface(cITSWinSceneGraph::kIid, &out);
    if (ok) mSceneGraphWin = static_cast<cITSWinSceneGraph *>(out);
    return ok;
}

// 0x78d5f3
bool cTSUserToolBase::SetActive(uint32_t active)
{
    if (static_cast<uint8_t>(active) == 0 && mMouseCaptured) {
        ReleaseMouse();
    }
    return true;
}

// 0x78d769
uint32_t cTSUserToolBase::OnMouseEvent(uint32_t flags, uint32_t eventType, const int32_t *pos, uint32_t)
{
    mLastMouseX = pos[0];
    mLastMouseY = pos[1];
    return OnMouseEventInternal(flags, eventType, pos);
}

// 0x78d755
uint32_t cTSUserToolBase::OnKeyEvent(uint32_t a1, uint32_t eventType, uint32_t key, uint32_t)
{
    return OnKeyEventInternal(a1, eventType, key);
}

// 0x8261ba
uint32_t cTSUserToolBase::UnidentifiedSlot15()
{
    _purecall();
    return 0;
}

// 0x78d9cb
void cTSUserToolBase::ShowTooltipAt(const cIGZString *text, const float *worldPos, uint32_t, int32_t style,
                                    const char *titleStr, uint32_t iconResId)
{
    if (!const_cast<cIGZString *>(text)->IsEmpty()) {
        mSceneGraphWin->AddTooltip(worldPos, text, 3000u, style, titleStr, iconResId);
    }
}

// 0x78dac5
void cTSUserToolBase::ShowTooltipAtLastMouse(const cIGZString *text, int32_t style)
{
    float worldPos[3];
    if (PickPoint(mLastMouseX, mLastMouseY, worldPos) != nullptr) {
        const float copy[3] = {worldPos[0], worldPos[1], worldPos[2]};
        ShowTooltipAt(text, copy, static_cast<uint32_t>(style), 0, nullptr, 0);
    }
}

// 0x78da03
void cTSUserToolBase::ShowTooltipAtCenter(const cIGZString *text, int32_t style)
{
    auto *const winL = As<cIGZWin>(mSceneGraphWin->AsIGZWin());
    auto *const winW = As<cIGZWin>(mSceneGraphWin->AsIGZWin());
    const int32_t width = winW->GetWidth();
    const int32_t left = winL->GetLeft();
    auto *const winT = As<cIGZWin>(mSceneGraphWin->AsIGZWin());
    auto *const winH = As<cIGZWin>(mSceneGraphWin->AsIGZWin());
    const int32_t height = winH->GetHeight();
    const int32_t top = winT->GetTop();

    float worldPos[3];
    if (PickPoint(left + width / 2, top + height / 2, worldPos) != nullptr) {
        const float copy[3] = {worldPos[0], worldPos[1], worldPos[2]};
        ShowTooltipAt(text, copy, static_cast<uint32_t>(style), 0, nullptr, 0);
    }
}

// 0x78d745
void cTSUserToolBase::RemoveAllTooltips()
{
    if (mSceneGraphWin != nullptr) {
        mSceneGraphWin->RemoveAllTooltips();
    }
}

// 0x78d916
void cTSUserToolBase::SetCursor(uint32_t cursorId)
{
    // Original tail-jumps to cITSWinSceneGraph::SetCursor (slot 17, void) or returns early when mSceneGraphWin is null;
    // eax is untouched on both paths and unused by callers.
    if (mSceneGraphWin != nullptr) {
        mSceneGraphWin->SetCursor(cursorId);
    }
}

// 0x78d854
void cTSUserToolBase::SpawnOneShotEffect(const char *name, const fx::Vector3 *pos)
{
    if (name == nullptr || name[0] == '\0') return;
    cRZAutoRefCount<cITSVisualEffect> effect;
    CreateAndStartEffect(name, effect.AsOut());
    SetEffectPosition(pos, effect.Get());
}

// 0x78d65e
void cTSUserToolBase::CreateAndStartEffect(const char *name, cITSVisualEffect **outEffect)
{
    auto *const mgr = As<cITSEffectsManager>(GetCachedCommonSystem()->GetEffectsManager());
    void *raw = nullptr;
    if (mgr != nullptr && mgr->CreateVisualEffect(name, &raw)) {
        *outEffect = static_cast<cITSVisualEffect *>(raw);
        (*outEffect)->StartEffect(0);
    }
}

// 0x78d80e
void cTSUserToolBase::SetEffectPosition(const fx::Vector3 *pos, cITSVisualEffect *effect)
{
    if (effect == nullptr) return;
    fx::EffectsTransform xf;
    xf.Reset();
    As<nTSSG::cITSVisualEffectFull>(effect)->GetBlockB(&xf);
    xf.translation = *pos;
    xf.flags |= fx::EffectsTransform::kTranslated;
    ++xf.Version();
    effect->UpdateFrom(&xf);
}

// 0x78d7b8
void cTSUserToolBase::SetEffectRotation(const float *quat, cITSVisualEffect *effect)
{
    if (effect == nullptr) return;
    fx::EffectsTransform xf;
    xf.Reset();
    As<nTSSG::cITSVisualEffectFull>(effect)->GetBlockB(&xf);
    float mat[9];
    nGZCompGeom::QuaternionToMatrix(mat, quat);
    std::memcpy(xf.m, mat, sizeof(mat));
    xf.flags |= fx::EffectsTransform::kRotated;
    ++xf.Version();
    effect->UpdateFrom(&xf);
}

// 0x78d925
void cTSUserToolBase::ReplaceEffect(const char *name, cITSVisualEffect **effectSlot)
{
    if (*effectSlot == nullptr) {
        CreateAndStartEffect(name, effectSlot);
        return;
    }
    if ((*effectSlot)->IsEffectRunning()) {
        (*effectSlot)->StopEffect(0);
    }
    fx::EffectsTransform xf;
    xf.Reset();
    As<nTSSG::cITSVisualEffectFull>(*effectSlot)->GetBlockB(&xf);
    *effectSlot = nullptr;
    const fx::Vector3 savedPos = xf.translation;
    CreateAndStartEffect(name, effectSlot);
    SetEffectPosition(&savedPos, *effectSlot);
}

// 0x78d789
nTSSG::cIObject *cTSUserToolBase::PickObject(int32_t x, int32_t y, bool allowStructureNear, float *outPoint,
                                             float *outHitDist)
{
    if (mSceneGraphWin == nullptr) return nullptr;
    return mSceneGraphWin->PickObject(x, y, allowStructureNear, outPoint, outHitDist);
}

// 0x78d64d
nGZSceneGraph::cICompositionTreeNode *cTSUserToolBase::PickPoint(int32_t x, int32_t y, float *outPoint)
{
    if (mSceneGraphWin == nullptr) return nullptr;
    return mSceneGraphWin->PickPoint(x, y, outPoint);
}

// 0x78d6c3
bool cTSUserToolBase::PickFloorOrTerrain(int32_t x, int32_t y, float *outPoint, bool includeUnderground)
{
    if (mSceneGraphWin == nullptr) return false;
    return mSceneGraphWin->PickFloorOrTerrain(x, y, reinterpret_cast<nTSWorld::WorldPoint *>(outPoint),
                                              /*checkDeckBelow=*/true, includeUnderground);
}

// 0x78d6f0
bool cTSUserToolBase::PickFloorAtLevel(int32_t x, int32_t y, int32_t targetLevel, float *outPoint)
{
    if (mSceneGraphWin == nullptr) return false;
    return mSceneGraphWin->PickFloorAtLevel(x, y, targetLevel, reinterpret_cast<nTSWorld::WorldPoint *>(outPoint),
                                            /*checkDeckBelow=*/true);
}

// 0x78d621
bool cTSUserToolBase::PickCeiling(int32_t x, int32_t y, float *outPoint)
{
    if (mSceneGraphWin == nullptr) return false;
    return mSceneGraphWin->PickCeiling(x, y, /*allowStructure=*/false, /*skipVisibility=*/false,
                                       /*filterLevel=*/false, /*targetLevel=*/0,
                                       reinterpret_cast<nTSWorld::WorldPoint *>(outPoint), /*outHitDist=*/nullptr);
}

// 0x78db93
bool cTSUserToolBase::PickWall(int32_t x, int32_t y, void *outSeg, uint32_t *outWallId)
{
    if (mSceneGraphWin == nullptr) return false;
    return mSceneGraphWin->PickWall(x, y, static_cast<nTSSG::WallSegment *>(outSeg), outWallId);
}

// 0x78d71d
bool cTSUserToolBase::PickSurfaceOrWall(int32_t x, int32_t y, float *outPoint)
{
    if (mSceneGraphWin == nullptr) return false;
    return mSceneGraphWin->PickSurfaceOrWall(x, y, reinterpret_cast<nTSWorld::WorldPoint *>(outPoint));
}

// 0x78d6b2
uint32_t cTSUserToolBase::PickFloorOrCeiling(int32_t x, int32_t y, float *outPoint)
{
    if (mSceneGraphWin == nullptr) return 0;
    return mSceneGraphWin->PickFloorOrCeiling(x, y, reinterpret_cast<nTSWorld::WorldPoint *>(outPoint));
}

// 0x78d79f
uint32_t cTSUserToolBase::PickElement(int32_t x, int32_t y, float *outPoint, void *outSeg,
                                      worlditer::TileCoord *outAwning, nTSSG::cIObject **outObj, uint32_t *outWallId,
                                      float *outHitDist)
{
    if (mSceneGraphWin == nullptr) return 0;
    return mSceneGraphWin->PickElement(x, y, reinterpret_cast<nTSWorld::WorldPoint *>(outPoint),
                                       static_cast<nTSSG::WallSegment *>(outSeg), outAwning, outObj, outWallId,
                                       outHitDist);
}

// 0x78db29
void cTSUserToolBase::CaptureMouse()
{
    if (!mMouseCaptured) {
        mMouseCaptured = true;
        auto *const win1 = As<cIGZWin>(mSceneGraphWin->AsIGZWin());
        auto *const mgr = As<cIGZWinMgr>(win1->GetWinMgr());
        auto *const win2 = As<cIGZUnknown>(mSceneGraphWin->AsIGZWin());
        mgr->SetCapture(win2);
    }
}

// 0x78db5c
void cTSUserToolBase::ReleaseMouse()
{
    if (mMouseCaptured) {
        auto *const win1 = As<cIGZWin>(mSceneGraphWin->AsIGZWin());
        auto *const mgr = As<cIGZWinMgr>(win1->GetWinMgr());
        auto *const win2 = As<cIGZUnknown>(mSceneGraphWin->AsIGZWin());
        mgr->ReleaseCapture(win2);
        mMouseCaptured = false;
    }
}

// ---- cTSUserToolOneButton ---------------------------------------------------------------------------------------

// 0x78dbbc
cTSUserToolOneButton::cTSUserToolOneButton()
    : mButtonDown(false), mButtonMask(0), mBlockedEvents(), mHandleEvent10(true)
{
}

// 0x78dc0d
cTSUserToolOneButton::~cTSUserToolOneButton() = default;

// 0x78dc46
bool cTSUserToolOneButton::SetActive(uint32_t active)
{
    if (static_cast<uint8_t>(active) != 0) {
        OnActivateTool();
    } else {
        OnDeactivateTool();
    }
    return true;
}

// 0x78dc91
uint32_t cTSUserToolOneButton::OnMouseEvent(uint32_t flags, uint32_t eventType, const int32_t *pos, uint32_t modifiers)
{
    cTSUserToolBase::OnMouseEvent(flags, eventType, pos, modifiers);
    const bool blocked =
        (static_cast<uint8_t>(modifiers) != 0) &&
        (mBlockedEvents.find(static_cast<int32_t>(eventType)) != mBlockedEvents.end());
    switch (eventType) {
    case 10:
        if (blocked || !mHandleEvent10) return 0;
        OnButtonEvent(10, pos);
        OnEventMove(pos);
        return 1;
    case 3:
        if (blocked) return 0;
        OnButtonEvent(3, pos);
        OnEventMove(pos);
        return 1;
    case 4:
        if ((mButtonMask & flags) == 0) return 0;
        mButtonDown = true;
        if (!blocked) {
            OnButtonEvent(4, pos);
            OnEventDown(pos);
            CaptureMouse();
        }
        return blocked ? 0u : 1u;
    case 5:
        if ((mButtonMask & flags) == 0) return 0;
        if (!blocked) {
            ReleaseMouse();
            OnButtonEvent(5, pos);
            OnEventUp(pos);
        }
        mButtonDown = false;
        return blocked ? 0u : 1u;
    case 6:
        if (!blocked) {
            OnButtonEvent(6, pos);
            OnEventCancel();
        }
        return blocked ? 0u : 1u;
    case 7:
        return 0;
    default:
        return blocked ? 0u : 1u;
    }
}

// 0x78dc62
uint32_t cTSUserToolOneButton::OnKeyEvent(uint32_t, uint32_t eventType, uint32_t key, uint32_t)
{
    if (eventType == 1) return OnKeyDown(key) ? 1u : 0u;
    if (eventType == 2) return OnKeyUp(key) ? 1u : 0u;
    return 0;
}

// 0x78ddc9
void cTSUserToolOneButton::BlockEvent(int32_t eventType)
{
    mBlockedEvents.insert(eventType);
}

// 0x78ddbf
void cTSUserToolOneButton::SetHandleEvent10(uint32_t allow)
{
    mHandleEvent10 = static_cast<uint8_t>(allow) != 0;
}

namespace {

constexpr uint32_t kMsgActivateBuyBuildTool = 0x8ca297e2u;
constexpr uint32_t kAptDoorGuid = 0xd4b48aa2u;
constexpr uint32_t kToolErrorStringId = 0x16u;

class cISettingsGetPropertyView : public vtable_detail::Pad<9> {
public:
    virtual bool GetProperty(const GZString *key, cIGZAny *out) = 0; // slot 9 (0x24)
};

class cIMainToolbarUndoMgrView : public vtable_detail::Pad<47> {
public:
    virtual cITSUserToolUndoManager *GetUndoManager() = 0; // slot 47 (0xbc)
};

class cIObjectTableLookupView : public vtable_detail::Pad<29> {
public:
    virtual cIGZUnknown *FindObject(int32_t objectId) = 0; // slot 29 (0x74)
};
class cIObjectTableGuidView : public padslots::PurePadAfter<cIObjectTableLookupView, 12> {
public:
    virtual cIGZUnknown *FindObjectWithGuid(uint32_t guid) = 0; // slot 42 (0xa8)
};

class cIGameStateActiveFamilyView : public vtable_detail::Pad<14> {
public:
    virtual void *GetActiveFamily() = 0; // slot 14 (0x38)
};

class cIUIBridgeSandboxView : public vtable_detail::Pad<9> {
public:
    virtual uint32_t IsSandboxBuildAllowed() = 0; // slot 9 (0x24)
};

class cISingletonCStringView : public vtable_detail::Pad<32> {
public:
    virtual bool GetToolString(uint32_t id, void **out) = 0; // slot 32 (0x80)
};

class cIDoorObjBase : public vtable_detail::Pad<6> {
public:
    virtual cIGZUnknown *GetStackContext() = 0; // slot 6 (0x18)
};
class cIDoorObjMainId : public padslots::PurePadAfter<cIDoorObjBase, 12> {
public:
    virtual uint16_t GetMainObjectId(uint32_t unused) = 0; // slot 19 (0x4c)
};
class cIDoorObjId : public padslots::PurePadAfter<cIDoorObjMainId, 27> {
public:
    virtual uint16_t GetObjectId() = 0; // slot 47 (0xbc)
};
class cIDoorObjBhav : public padslots::PurePadAfter<cIDoorObjId, 41> {
public:
    virtual cIGZUnknown *GetBhavOwner() = 0; // slot 89 (0x164)
};

class cIBhavOwnerView : public vtable_detail::Pad<31> {
public:
    virtual uint16_t FindTreeByName(const cRZString *name, uint32_t a2, uint32_t a3) = 0; // slot 31 (0x7c)
};

class cIStackContextView : public vtable_detail::Pad<15> {
public:
    virtual bool RunTree(cIGZUnknown *bhavOwner, uint32_t a2, uint32_t treeId, uint32_t objId, uint32_t argCount,
                         int32_t *stack, uint32_t a7, uint32_t a8) = 0; // slot 15 (0x3c)
};

class cIMainDoorVecView : public vtable_detail::Pad<265> {
public:
    virtual const std::vector<int16_t> *GetDisabledObjectIds(uint32_t unused) = 0; // slot 265 (0x424)
};

class cIWorldDBInWorldView : public vtable_detail::Pad<69> {
public:
    virtual bool IsInWorld(const float *pos) = 0; // slot 69 (0x114)
};

} // namespace

// ---- cTSUserToolBuyBuild ----------------------------------------------------------------------------------------

// 0x78dfab
cTSUserToolBuyBuild::cTSUserToolBuyBuild()
    : mDisabledObjectIds(),
      mAptSubLotToolsDisabled(false),
      mAptBaseLotToolsDisabled(false),
      mAptToolsDisabled(false),
      mAptDoorObjectId(0xffffu),
      mWorldDB(nullptr),
      mUndoManager(nullptr),
      mUnidentified4C(0),
      mSuppressUndoCost(false)
{
}

// 0x78dff9
cTSUserToolBuyBuild::~cTSUserToolBuyBuild()
{
    reinterpret_cast<RZUnknownSlot *>(&mWorldDB)->Assign(nullptr);
    mUndoManager = nullptr;
    mDisabledObjectIds.clear();
}

// 0x78e15f
bool cTSUserToolBuyBuild::Init(uint32_t)
{
    reinterpret_cast<RZUnknownSlot *>(&mWorldDB)->Assign(worldsvc::GetWorldDB());
    mUndoManager = As<cIMainToolbarUndoMgrView>(GetCachedSingletonB())->GetUndoManager();

    ScopedRef settingsRef;
    AcquireSettingsService(&settingsRef);
    gz::AnyBoolean subDisabled(0);
    gz::AnyBoolean baseDisabled(0);
    if (settingsRef.mObject != nullptr) {
        auto *const settings = As<cISettingsGetPropertyView>(settingsRef.mObject);
        const GZString subKey("aptSubLotSpecificToolsDisabled");
        settings->GetProperty(&subKey, &subDisabled);
        const GZString baseKey("aptBaseLotSpecificToolsDisabled");
        settings->GetProperty(&baseKey, &baseDisabled);
    }

    mAptSubLotToolsDisabled = subDisabled.mValue != 0;
    mAptBaseLotToolsDisabled = baseDisabled.mValue != 0;
    mAptToolsDisabled = mAptSubLotToolsDisabled || mAptBaseLotToolsDisabled;
    mDisabledObjectIds.clear();

    if (mAptToolsDisabled) {
        auto *const objTable = As<cIObjectTableGuidView>(TSGlobals()->GetObjectTable());
        auto *const doorObj = As<cIDoorObjBhav>(objTable->FindObjectWithGuid(kAptDoorGuid));
        if (doorObj != nullptr) {
            const uint16_t doorId = doorObj->GetObjectId();
            auto *const bhavOwner = As<cIBhavOwnerView>(doorObj->GetBhavOwner());
            int32_t stack[2] = {0, 0};
            const cRZString treeName(ts2_rva_1047b18);
            const uint16_t treeId = bhavOwner->FindTreeByName(&treeName, 0, 0);
            if (treeId != 0) {
                auto *const ctx = As<cIStackContextView>(doorObj->GetStackContext());
                if (ctx->RunTree(As<cIGZUnknown>(bhavOwner), 0, treeId, doorId, 3, stack, 0, 0)) {
                    mAptDoorObjectId = doorObj->GetMainObjectId(0);
                    auto *const mainDoor =
                        As<cIMainDoorVecView>(objTable->FindObject(static_cast<int16_t>(mAptDoorObjectId)));
                    if (mainDoor != nullptr) {
                        const auto *const ids = mainDoor->GetDisabledObjectIds(0);
                        if (ids != nullptr) {
                            for (int16_t id : *ids) {
                                mDisabledObjectIds.push_back(static_cast<int32_t>(id));
                            }
                        }
                    }
                }
            }
        }
    }

    auto *const gsc = As<cIGameStateActiveFamilyView>(GetGameStateController());
    mSuppressUndoCost = (gsc == nullptr || gsc->GetActiveFamily() == nullptr);
    if (mSuppressUndoCost) {
        auto *const uiBridge = As<cIUIBridgeSandboxView>(TSGlobals()->GetUIBridge());
        if (uiBridge != nullptr && uiBridge->IsSandboxBuildAllowed() != 0) {
            mSuppressUndoCost = false;
        }
    }
    settingsRef.ReleaseObject();
    return true;
}

// 0x78e56c
uint32_t cTSUserToolBuyBuild::UnidentifiedSlot10(uint32_t a1, uint32_t)
{
    auto *const msg = reinterpret_cast<cIGZMessage2 *>(a1);
    if (msg->GetType() != kMsgActivateBuyBuildTool) {
        return 0;
    }
    UnidentifiedSlot50();
    if (mButtonDown) {
        mUnidentified4C = 1;
    }
    return 1;
}

// 0x78e747
void cTSUserToolBuyBuild::OnEventUp(const int32_t *)
{
    mUnidentified4C = 0;
}

// 0x78e67b
nTSSG::cIObject *cTSUserToolBuyBuild::PickObjectNear(int32_t x, int32_t y, float *outPoint, float *outHitDist)
{
    return cTSUserToolBase::PickObject(x, y, true, outPoint, outHitDist);
}

// 0x78e9e6
void cTSUserToolBuyBuild::PushUndoable(cITSUserToolUndoable *undoable)
{
    if (!IsUndoCostSuppressed()) {
        const int32_t totalCost = undoable->GetTotalCost();
        if (totalCost != 0 && mSceneGraphWin != nullptr) {
            mSceneGraphWin->FloatCostAtCursor(-totalCost);
        }
    }
    mUndoManager->PushAndDo(undoable);
}

// 0x78e766
void cTSUserToolBuyBuild::ShowErrorTooltip(bool atCenter)
{
    cRZAutoRefCount<cIGZString> text;
    auto *const svcC = As<cISingletonCStringView>(GetCachedSingletonC());
    if (svcC != nullptr && svcC->GetToolString(kToolErrorStringId, text.AsPPVoid())) {
        const int32_t style = static_cast<int32_t>(ts2_rva_10dec68);
        if (atCenter) {
            ShowTooltipAtCenter(text.Get(), style);
        } else {
            ShowTooltipAtLastMouse(text.Get(), style);
        }
    }
}

// ---- cTSUserToolGroundBased -------------------------------------------------------------------------------------

// 0x78eabd (body 0x78eac8)
cTSUserToolGroundBased::cTSUserToolGroundBased()
    : mCursorOnLot(0),
      mCursorPos{-1.0f, -1.0f, 0},
      mHasValidPos(false),
      mLockFloorLevel(0)
{
    cTSUserToolOneButton::SetButtonMask(1u);
}

// 0x78eb0e
cTSUserToolGroundBased::~cTSUserToolGroundBased()
{
    mCursorOnLot = 0;
}

// 0x78eb3c
void cTSUserToolGroundBased::OnActivateTool()
{
    if (!mCursorOnLot) UnidentifiedSlot59();
}

// 0x78eb62
void cTSUserToolGroundBased::OnButtonEvent(uint32_t, const int32_t *pos)
{
    float hit[3] = {-1.0f, -1.0f, 0.0f};
    bool ok = false;
    if (mButtonDown && mLockFloorLevel != 0 && mHasValidPos) {
        ok = PickFloorAtLevel(pos[0], pos[1], mCursorPos.level, hit);
    } else {
        ok = PickFloorOrTerrain(pos[0], pos[1], hit, false);
    }
    if (!ok && mCursorOnLot) {
        UnidentifiedSlot60();
    }
    if (As<cIWorldDBInWorldView>(mWorldDB)->IsInWorld(hit)) {
        if (!mCursorOnLot) {
            UnidentifiedSlot59();
        }
        mHasValidPos = true;
        mCursorPos.x = hit[0];
        mCursorPos.y = hit[1];
        std::memcpy(&mCursorPos.level, &hit[2], sizeof(mCursorPos.level));
    } else if (mCursorOnLot) {
        UnidentifiedSlot60();
    }
}

// 0x78ec25
void cTSUserToolGroundBased::OnEventDown(const int32_t *pos)
{
    cTSUserToolOneButton::OnEventDown(pos);
    if (mHasValidPos) {
        UnidentifiedSlot56(&mCursorPos);
    }
}

// 0x78ec49
void cTSUserToolGroundBased::OnEventUp(const int32_t *pos)
{
    // The original calls BuyBuild's slot 44 directly, not through the vtable.
    cTSUserToolBuyBuild::OnEventUp(pos);
    if (mHasValidPos) {
        UnidentifiedSlot57(&mCursorPos);
    }
}

// 0x78ec75
void cTSUserToolGroundBased::OnEventMove(const int32_t *)
{
    if (mHasValidPos) {
        if (mButtonDown) {
            UnidentifiedSlot58(&mCursorPos);
        } else {
            UnidentifiedSlot55(&mCursorPos);
        }
    }
}

// 0x78ec6d
void cTSUserToolGroundBased::OnEventCancel()
{
    UnidentifiedSlot60();
}

// 0x78eb4b
void cTSUserToolGroundBased::OnDeactivateTool()
{
    if (mCursorOnLot) UnidentifiedSlot60();
    mHasValidPos = false;
}

// 0x67d331
void cTSUserToolGroundBased::UnidentifiedSlot59()
{
    mCursorOnLot = 1;
}

// 0x67d336
void cTSUserToolGroundBased::UnidentifiedSlot60()
{
    mCursorOnLot = 0;
}

// 0x67ebca
void cTSUserToolGroundBased::SetCursorPos(const GroundCursorPos *pos)
{
    mCursorPos = *pos;
    mHasValidPos = true;
}

// 0x78eca1
void cTSUserToolGroundBased::SetLockFloorLevel(uint32_t a1)
{
    mLockFloorLevel = static_cast<uint8_t>(a1);
}

// ---- Adapters ---------------------------------------------------------------------------------------------------

cTSUserToolBase *__fastcall cTSUserToolBaseAdapters::Construct(cTSUserToolBase *self, void *)
{
    return new (self) cTSUserToolBase();
}

void __fastcall cTSUserToolBaseAdapters::Destruct(cTSUserToolBase *self, void *)
{
    self->cTSUserToolBase::~cTSUserToolBase();
}

cTSUserToolBase *__fastcall cTSUserToolBaseAdapters::DeletingDestructor(cTSUserToolBase *self, void *, uint32_t flags)
{
    self->cTSUserToolBase::~cTSUserToolBase();
    if (flags & 1) ::operator delete(self, sizeof(cTSUserToolBase));
    return self;
}

bool __fastcall cTSUserToolBaseAdapters::QueryInterface(cTSUserToolBase *self, void *, uint32_t iid, void **out)
{
    return self->cTSUserToolBase::QueryInterface(iid, out);
}

uint32_t __fastcall cTSUserToolBaseAdapters::AddRef(cTSUserToolBase *self, void *)
{
    return self->cTSUserToolBase::AddRef();
}

uint32_t __fastcall cTSUserToolBaseAdapters::Release(cTSUserToolBase *self, void *)
{
    return self->cTSUserToolBase::Release();
}

bool __fastcall cTSUserToolBaseAdapters::SetActive(cTSUserToolBase *self, void *, uint32_t active)
{
    return self->cTSUserToolBase::SetActive(active);
}

uint32_t __fastcall cTSUserToolBaseAdapters::OnMouseEvent(cTSUserToolBase *self, void *, uint32_t flags,
                                                          uint32_t eventType, const int32_t *pos, uint32_t modifiers)
{
    return self->cTSUserToolBase::OnMouseEvent(flags, eventType, pos, modifiers);
}

uint32_t __fastcall cTSUserToolBaseAdapters::OnKeyEvent(cTSUserToolBase *self, void *, uint32_t a1,
                                                        uint32_t eventType, uint32_t key, uint32_t a4)
{
    return self->cTSUserToolBase::OnKeyEvent(a1, eventType, key, a4);
}

void __fastcall cTSUserToolBaseAdapters::ShowTooltipAt(cTSUserToolBase *self, void *, const cIGZString *text,
                                                       const float *worldPos, uint32_t unusedDuration, int32_t style,
                                                       const char *titleStr, uint32_t iconResId)
{
    self->cTSUserToolBase::ShowTooltipAt(text, worldPos, unusedDuration, style, titleStr, iconResId);
}

void __fastcall cTSUserToolBaseAdapters::ShowTooltipAtLastMouse(cTSUserToolBase *self, void *, const cIGZString *text,
                                                                int32_t style)
{
    self->cTSUserToolBase::ShowTooltipAtLastMouse(text, style);
}

void __fastcall cTSUserToolBaseAdapters::ShowTooltipAtCenter(cTSUserToolBase *self, void *, const cIGZString *text,
                                                             int32_t style)
{
    self->cTSUserToolBase::ShowTooltipAtCenter(text, style);
}

void __fastcall cTSUserToolBaseAdapters::RemoveAllTooltips(cTSUserToolBase *self, void *)
{
    self->cTSUserToolBase::RemoveAllTooltips();
}

void __fastcall cTSUserToolBaseAdapters::SetCursor(cTSUserToolBase *self, void *, uint32_t cursorId)
{
    self->cTSUserToolBase::SetCursor(cursorId);
}

void __fastcall cTSUserToolBaseAdapters::SpawnOneShotEffect(cTSUserToolBase *self, void *, const char *name,
                                                            const fx::Vector3 *pos)
{
    self->cTSUserToolBase::SpawnOneShotEffect(name, pos);
}

void __fastcall cTSUserToolBaseAdapters::CreateAndStartEffect(cTSUserToolBase *self, void *, const char *name,
                                                              cITSVisualEffect **outEffect)
{
    self->cTSUserToolBase::CreateAndStartEffect(name, outEffect);
}

void __fastcall cTSUserToolBaseAdapters::SetEffectPosition(cTSUserToolBase *self, void *, const fx::Vector3 *pos,
                                                           cITSVisualEffect *effect)
{
    self->cTSUserToolBase::SetEffectPosition(pos, effect);
}

void __fastcall cTSUserToolBaseAdapters::SetEffectRotation(cTSUserToolBase *self, void *, const float *quat,
                                                           cITSVisualEffect *effect)
{
    self->cTSUserToolBase::SetEffectRotation(quat, effect);
}

void __fastcall cTSUserToolBaseAdapters::ReplaceEffect(cTSUserToolBase *self, void *, const char *name,
                                                       cITSVisualEffect **effectSlot)
{
    self->cTSUserToolBase::ReplaceEffect(name, effectSlot);
}

nTSSG::cIObject *__fastcall cTSUserToolBaseAdapters::PickObject(cTSUserToolBase *self, void *, int32_t x, int32_t y,
                                                                bool allowStructureNear, float *outPoint,
                                                                float *outHitDist)
{
    return self->cTSUserToolBase::PickObject(x, y, allowStructureNear, outPoint, outHitDist);
}

nGZSceneGraph::cICompositionTreeNode *__fastcall cTSUserToolBaseAdapters::PickPoint(cTSUserToolBase *self, void *,
                                                                                    int32_t x, int32_t y,
                                                                                    float *outPoint)
{
    return self->cTSUserToolBase::PickPoint(x, y, outPoint);
}

bool __fastcall cTSUserToolBaseAdapters::PickFloorOrTerrain(cTSUserToolBase *self, void *, int32_t x, int32_t y,
                                                            float *outPoint, bool includeUnderground)
{
    return self->cTSUserToolBase::PickFloorOrTerrain(x, y, outPoint, includeUnderground);
}

bool __fastcall cTSUserToolBaseAdapters::PickFloorAtLevel(cTSUserToolBase *self, void *, int32_t x, int32_t y,
                                                          int32_t targetLevel, float *outPoint)
{
    return self->cTSUserToolBase::PickFloorAtLevel(x, y, targetLevel, outPoint);
}

bool __fastcall cTSUserToolBaseAdapters::PickCeiling(cTSUserToolBase *self, void *, int32_t x, int32_t y,
                                                     float *outPoint)
{
    return self->cTSUserToolBase::PickCeiling(x, y, outPoint);
}

bool __fastcall cTSUserToolBaseAdapters::PickWall(cTSUserToolBase *self, void *, int32_t x, int32_t y,
                                                  void *outSeg, uint32_t *outWallId)
{
    return self->cTSUserToolBase::PickWall(x, y, outSeg, outWallId);
}

bool __fastcall cTSUserToolBaseAdapters::PickSurfaceOrWall(cTSUserToolBase *self, void *, int32_t x, int32_t y,
                                                           float *outPoint)
{
    return self->cTSUserToolBase::PickSurfaceOrWall(x, y, outPoint);
}

uint32_t __fastcall cTSUserToolBaseAdapters::PickFloorOrCeiling(cTSUserToolBase *self, void *, int32_t x, int32_t y,
                                                                float *outPoint)
{
    return self->cTSUserToolBase::PickFloorOrCeiling(x, y, outPoint);
}

uint32_t __fastcall cTSUserToolBaseAdapters::PickElement(cTSUserToolBase *self, void *, int32_t x, int32_t y,
                                                         float *outPoint, void *outSeg,
                                                         worlditer::TileCoord *outAwning, nTSSG::cIObject **outObj,
                                                         uint32_t *outWallId, float *outHitDist)
{
    return self->cTSUserToolBase::PickElement(x, y, outPoint, outSeg, outAwning, outObj, outWallId, outHitDist);
}

cTSUserToolOneButton *__fastcall cTSUserToolOneButtonAdapters::Construct(cTSUserToolOneButton *self, void *)
{
    return new (self) cTSUserToolOneButton();
}

void __fastcall cTSUserToolOneButtonAdapters::Destruct(cTSUserToolOneButton *self, void *)
{
    self->cTSUserToolOneButton::~cTSUserToolOneButton();
}

cTSUserToolOneButton *__fastcall cTSUserToolOneButtonAdapters::DeletingDestructor(cTSUserToolOneButton *self, void *,
                                                                                    uint32_t flags)
{
    self->cTSUserToolOneButton::~cTSUserToolOneButton();
    if (flags & 1) ::operator delete(self, sizeof(cTSUserToolOneButton));
    return self;
}

bool __fastcall cTSUserToolOneButtonAdapters::SetActive(cTSUserToolOneButton *self, void *, uint32_t active)
{
    return self->cTSUserToolOneButton::SetActive(active);
}

uint32_t __fastcall cTSUserToolOneButtonAdapters::OnMouseEvent(cTSUserToolOneButton *self, void *, uint32_t flags,
                                                               uint32_t eventType, const int32_t *pos,
                                                               uint32_t modifiers)
{
    return self->cTSUserToolOneButton::OnMouseEvent(flags, eventType, pos, modifiers);
}

uint32_t __fastcall cTSUserToolOneButtonAdapters::OnKeyEvent(cTSUserToolOneButton *self, void *, uint32_t a1,
                                                             uint32_t eventType, uint32_t key, uint32_t a4)
{
    return self->cTSUserToolOneButton::OnKeyEvent(a1, eventType, key, a4);
}

void __fastcall cTSUserToolOneButtonAdapters::BlockEvent(cTSUserToolOneButton *self, void *, int32_t eventType)
{
    self->cTSUserToolOneButton::BlockEvent(eventType);
}

void __fastcall cTSUserToolOneButtonAdapters::SetHandleEvent10(cTSUserToolOneButton *self, void *, uint32_t allow)
{
    self->cTSUserToolOneButton::SetHandleEvent10(allow);
}

cTSUserToolBuyBuild *__fastcall cTSUserToolBuyBuildAdapters::Construct(cTSUserToolBuyBuild *self, void *)
{
    return new (self) cTSUserToolBuyBuild();
}

void __fastcall cTSUserToolBuyBuildAdapters::Destruct(cTSUserToolBuyBuild *self, void *)
{
    self->cTSUserToolBuyBuild::~cTSUserToolBuyBuild();
}

cTSUserToolBuyBuild *__fastcall cTSUserToolBuyBuildAdapters::DeletingDestructor(cTSUserToolBuyBuild *self, void *,
                                                                                  uint32_t flags)
{
    self->cTSUserToolBuyBuild::~cTSUserToolBuyBuild();
    if (flags & 1) ::operator delete(self, sizeof(cTSUserToolBuyBuild));
    return self;
}

bool __fastcall cTSUserToolBuyBuildAdapters::Init(cTSUserToolBuyBuild *self, void *, uint32_t a1)
{
    return self->cTSUserToolBuyBuild::Init(a1);
}

uint32_t __fastcall cTSUserToolBuyBuildAdapters::UnidentifiedSlot10(cTSUserToolBuyBuild *self, void *, uint32_t a1,
                                                                    uint32_t a2)
{
    return self->cTSUserToolBuyBuild::UnidentifiedSlot10(a1, a2);
}

void __fastcall cTSUserToolBuyBuildAdapters::OnEventUp(cTSUserToolBuyBuild *self, void *, const int32_t *pos)
{
    self->cTSUserToolBuyBuild::OnEventUp(pos);
}

nTSSG::cIObject *__fastcall cTSUserToolBuyBuildAdapters::PickObjectNear(cTSUserToolBuyBuild *self, void *, int32_t x,
                                                                        int32_t y, float *outPoint, float *outHitDist)
{
    return self->cTSUserToolBuyBuild::PickObjectNear(x, y, outPoint, outHitDist);
}

void __fastcall cTSUserToolBuyBuildAdapters::PushUndoable(cTSUserToolBuyBuild *self, void *,
                                                          cITSUserToolUndoable *undoable)
{
    self->cTSUserToolBuyBuild::PushUndoable(undoable);
}

void __fastcall cTSUserToolBuyBuildAdapters::ShowErrorTooltip(cTSUserToolBuyBuild *self, void *, bool atCenter)
{
    self->cTSUserToolBuyBuild::ShowErrorTooltip(atCenter);
}

cTSUserToolGroundBased *__fastcall cTSUserToolGroundBasedAdapters::Construct(cTSUserToolGroundBased *self, void *)
{
    return new (self) cTSUserToolGroundBased();
}

void __fastcall cTSUserToolGroundBasedAdapters::Destruct(cTSUserToolGroundBased *self, void *)
{
    self->cTSUserToolGroundBased::~cTSUserToolGroundBased();
}

cTSUserToolGroundBased *__fastcall cTSUserToolGroundBasedAdapters::DeletingDestructor(cTSUserToolGroundBased *self,
                                                                                        void *, uint32_t flags)
{
    self->cTSUserToolGroundBased::~cTSUserToolGroundBased();
    if (flags & 1) ::operator delete(self, sizeof(cTSUserToolGroundBased));
    return self;
}

void __fastcall cTSUserToolGroundBasedAdapters::OnActivateTool(cTSUserToolGroundBased *self, void *)
{
    self->cTSUserToolGroundBased::OnActivateTool();
}

void __fastcall cTSUserToolGroundBasedAdapters::OnButtonEvent(cTSUserToolGroundBased *self, void *, uint32_t eventType,
                                                              const int32_t *pos)
{
    self->cTSUserToolGroundBased::OnButtonEvent(eventType, pos);
}

void __fastcall cTSUserToolGroundBasedAdapters::OnEventDown(cTSUserToolGroundBased *self, void *, const int32_t *pos)
{
    self->cTSUserToolGroundBased::OnEventDown(pos);
}

void __fastcall cTSUserToolGroundBasedAdapters::OnEventUp(cTSUserToolGroundBased *self, void *, const int32_t *pos)
{
    self->cTSUserToolGroundBased::OnEventUp(pos);
}

void __fastcall cTSUserToolGroundBasedAdapters::OnEventMove(cTSUserToolGroundBased *self, void *, const int32_t *pos)
{
    self->cTSUserToolGroundBased::OnEventMove(pos);
}

void __fastcall cTSUserToolGroundBasedAdapters::OnEventCancel(cTSUserToolGroundBased *self, void *)
{
    self->cTSUserToolGroundBased::OnEventCancel();
}

void __fastcall cTSUserToolGroundBasedAdapters::OnDeactivateTool(cTSUserToolGroundBased *self, void *)
{
    self->cTSUserToolGroundBased::OnDeactivateTool();
}

void __fastcall cTSUserToolGroundBasedAdapters::UnidentifiedSlot59(cTSUserToolGroundBased *self, void *)
{
    self->cTSUserToolGroundBased::UnidentifiedSlot59();
}

void __fastcall cTSUserToolGroundBasedAdapters::UnidentifiedSlot60(cTSUserToolGroundBased *self, void *)
{
    self->cTSUserToolGroundBased::UnidentifiedSlot60();
}

void __fastcall cTSUserToolGroundBasedAdapters::SetCursorPos(cTSUserToolGroundBased *self, void *,
                                                             const GroundCursorPos *pos)
{
    self->cTSUserToolGroundBased::SetCursorPos(pos);
}

void __fastcall cTSUserToolGroundBasedAdapters::SetLockFloorLevel(cTSUserToolGroundBased *self, void *, uint32_t a1)
{
    self->cTSUserToolGroundBased::SetLockFloorLevel(a1);
}
