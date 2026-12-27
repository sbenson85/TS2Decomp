#include "ts/cTSNHoodUserToolBase.h"

#include "compgeom/Linear3.h"
#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "gz/cGZClipboardManagerClipboard.h"
#include "gz/cGZMessageServer.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZString.h"
#include "gz/cIGZWin.h"
#include "gz/cRZAutoRefCount.h"
#include "misc/UtilitiesC.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "sg/SgSystemService.h"
#include "sg/cDataListExtension.h"
#include "sg/cITSSGSystem.h"
#include "ts/cITSGlobals.h"
#include "ts/cNHoodOccupantExtension.h"
#include "ts/cTSNHoodTerrain.h"
#include "ts/cTSNeighborhood.h"
#include "ui/GZWinHelpers.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSWinSceneGraph.h"

#include <cmath>
#include <cstring>
#include <new>

extern "C" int __cdecl _purecall(void);

namespace {

constexpr uint32_t kMsgShowTooltip = 0x22c010d0u;
constexpr uint32_t kMsgHideTooltip = 0x22c010d2u;
constexpr float kMaxPickDistance = 3.402823466e+38f; // 0x7f7fffff (FLT_MAX)
constexpr float kLotHighlightAlpha = 0.8f;           // 0x3f4ccccd
constexpr float kSlopeStrength = 0.005f;             // 0x3ba3d70a
constexpr uint32_t kLotToolAcceleratorTable = 0x6a9362f6u;

// Minimal local interface views for callees whose full headers don't yet declare these slots.
class cICursorManagerEditView : public vtable_detail::Pad<16> {
public:
    virtual bool IsDefaultCursorMode() = 0; // slot 16 (0x40)
};

class cISGQueryStrategyManagerBase : public vtable_detail::Pad<3> {
public:
    virtual cIGZUnknown *GetOccupantStrategy() = 0; // slot 3 (0x0c)
};
class cISGQueryStrategyManagerView : public padslots::PurePadAfter<cISGQueryStrategyManagerBase, 1> {
public:
    virtual cIGZUnknown *GetTerrainStrategy() = 0;  // slot 5 (0x14)
    virtual cIGZUnknown *GetLotStrategy() = 0;      // slot 6 (0x18)
};

class cISGPickResultBase : public padslots::PurePadAfter<cIGZUnknown, 21> {
public:
    virtual bool QueryExtension(uint32_t iid, void **out, uint32_t unused) = 0; // slot 24 (0x60)
};
class cISGPickResultView : public padslots::PurePadAfter<cISGPickResultBase, 9> {
public:
    virtual cIGZUnknown *GetNext() = 0; // slot 34 (0x88)
};

class cISGSceneRootPickView : public vtable_detail::Pad<92> {
public:
    virtual cIGZUnknown *RayPick(float *inOutDist, cIGZUnknown *strategy,
                                 nGZCompGeom::cRay3 *ray) = 0; // slot 92 (0x170)
};

class cISGNHoodTerrainHighlightView : public vtable_detail::Pad<11> {
public:
    virtual uint32_t AddHighlight(const int32_t *rect, float heightOffset, const cRZString *styleName,
                                  int32_t lotId) = 0; // slot 11 (0x2c)
    virtual void RemoveHighlight(uint32_t handle) = 0; // slot 12 (0x30)
};

class cINHoodLotRecordBase : public vtable_detail::Pad<13> {
public:
    virtual void GetRect(int32_t *outRect) = 0; // slot 13 (0x34)
};
class cINHoodLotRecordView : public padslots::PurePadAfter<cINHoodLotRecordBase, 5> {
public:
    virtual cIGZUnknown *GetLotInfo() = 0; // slot 19 (0x4c)
};

class cINHoodLotNameView : public vtable_detail::Pad<5> {
public:
    virtual const char *GetName() = 0; // slot 5 (0x14)
};

class cINHoodOccupantMgrView : public vtable_detail::Pad<10> {
public:
    virtual bool HasOccupantInRect(const int32_t *rect, uint32_t flags, uint32_t unused) = 0; // slot 10 (0x28)
};

void ReleaseWinCapture(cITSWinSceneGraph *sceneGraphWin)
{
    auto *const win = As<cIGZWin>(sceneGraphWin->AsIGZWin());
    auto *const mgr = As<cIGZWinMgr>(win->GetWinMgr());
    mgr->ReleaseCapture(As<cIGZUnknown>(sceneGraphWin->AsIGZWin()));
}

void SetWinCapture(cITSWinSceneGraph *sceneGraphWin)
{
    auto *const win = As<cIGZWin>(sceneGraphWin->AsIGZWin());
    auto *const mgr = As<cIGZWinMgr>(win->GetWinMgr());
    mgr->SetCapture(As<cIGZUnknown>(sceneGraphWin->AsIGZWin()));
}

} // namespace

// 0x7999ad
cTSNHoodUserToolBase::cTSNHoodUserToolBase()
    : mSceneGraphWin(nullptr),
      mRefCount(0),
      mShowCursor(true),
      mMaxTileX(0),
      mMaxTileY(0),
      mVertexWidth(0),
      mVertexHeight(0),
      mTileSize(0.0f),
      mInitialized(false),
      mSelectionHighlightHandle(0),
      mCursorLocked(false),
      mHasWorldPos(false),
      mLastWorldPos{0.0f, 0.0f},
      mTooltipId(0),
      mNeighborhood(nullptr),
      mSGNHoodTerrain(nullptr),
      mTerrain(nullptr),
      mLotHighlights(),
      mLotDragActive(false),
      mLotToolDisabled(false),
      mLotDragStarted(false),
      mLotRectBlocked(false),
      mLotRect{0, 0, 0, 0},
      mDragStart{0, 0},
      mDragEnd{0, 0},
      mDragStartHeight(0.0f)
{
}

// 0x799a18
cTSNHoodUserToolBase::~cTSNHoodUserToolBase()
{
    cTSNHoodUserToolBase::Shutdown();
    mLotHighlights.clear();
    if (mTerrain != nullptr) mTerrain->Release();
    if (mSGNHoodTerrain != nullptr) mSGNHoodTerrain->Release();
    if (mNeighborhood != nullptr) mNeighborhood->Release();
    if (mSceneGraphWin != nullptr) mSceneGraphWin->Release();
}

// 0x79aa1d
bool cTSNHoodUserToolBase::QueryInterface(uint32_t iid, void **out)
{
    if (iid == cITSUserTool::kIid || iid == cITSUserTool::kMessageTargetIid) {
        *out = this;
        AddRef();
        return true;
    }
    return false;
}

// shared 0x145260
uint32_t cTSNHoodUserToolBase::AddRef()
{
    return ++mRefCount;
}

// shared 0x60e708
uint32_t cTSNHoodUserToolBase::Release()
{
    if (mRefCount < 2) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

// 0x799ebb
bool cTSNHoodUserToolBase::Init(uint32_t)
{
    cITSGlobals *const globals = TSGlobals();
    if (globals != nullptr) {
        reinterpret_cast<RZUnknownSlot *>(&mNeighborhood)->Assign(globals->GetNeighborhood());
    }
    if (mNeighborhood != nullptr) {
        mTileSize = mNeighborhood->GetTerrainCellSize();
        mMaxTileX = mNeighborhood->GetWidth() - 1;
        mVertexHeight = mNeighborhood->GetHeight();
        mMaxTileY = mVertexHeight - 1;
        mVertexWidth = mMaxTileX + 1;
    }
    reinterpret_cast<RZUnknownSlot *>(&mTerrain)->Assign(globals->GetNeighborhoodTerrain());
    auto *const stateSvc = As<nTSSG::cITSSGSystem>(nTSSG::GetCachedStateService());
    if (stateSvc != nullptr) {
        reinterpret_cast<RZUnknownSlot *>(&mSGNHoodTerrain)->Assign(stateSvc->GetNHoodTerrain());
    }
    mInitialized = true;
    return true;
}

// 0x79ac49
bool cTSNHoodUserToolBase::Shutdown()
{
    if (mInitialized) {
        if (mShowCursor && mCursorLocked && mSceneGraphWin != nullptr) {
            ReleaseWinCapture(mSceneGraphWin);
            mCursorLocked = false;
        }
        ClearSelectionHighlight();
        ClearAllLotHighlights();
        reinterpret_cast<RZUnknownSlot *>(&mSceneGraphWin)->Assign(nullptr);
        reinterpret_cast<RZUnknownSlot *>(&mTerrain)->Assign(nullptr);
        reinterpret_cast<RZUnknownSlot *>(&mSGNHoodTerrain)->Assign(nullptr);
        reinterpret_cast<RZUnknownSlot *>(&mNeighborhood)->Assign(nullptr);
        mInitialized = false;
    }
    return true;
}

// shared 0x78d9a2
bool cTSNHoodUserToolBase::SetSceneGraphWin(cIGZUnknown *win)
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

// 0x799ab3
bool cTSNHoodUserToolBase::SetActive(uint32_t active)
{
    if (static_cast<uint8_t>(active) == 0 && mShowCursor && mCursorLocked && mSceneGraphWin != nullptr) {
        ReleaseWinCapture(mSceneGraphWin);
        mCursorLocked = false;
    }
    return true;
}

// 0x79a1d5
uint32_t cTSNHoodUserToolBase::OnMouseEvent(uint32_t flags, uint32_t eventType, const int32_t *pos, uint32_t)
{
    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (toolbar != nullptr && toolbar->IsLotTerrainEditEnabled()) {
        auto *const winMgr = As<cIGZWinMgr>(GetCachedServiceObjectD());
        auto *const cursorMgr = As<cICursorManagerEditView>(winMgr->GetCursorManager());
        if (cursorMgr->IsDefaultCursorMode()) {
            if (eventType == 3) {
                UpdateLotDrag(pos);
            } else if (eventType == 4) {
                BeginLotDrag(pos);
            } else if (eventType == 5) {
                EndLotDrag(pos);
            }
        }
    }
    return OnMouseEventInternal(flags, eventType, pos);
}

// 0x799f69
uint32_t cTSNHoodUserToolBase::OnKeyEvent(uint32_t a1, uint32_t eventType, uint32_t key, uint32_t)
{
    const bool handled = static_cast<uint8_t>(OnKeyEventInternal(a1, eventType, key)) != 0;
    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (toolbar == nullptr || !toolbar->IsLotTerrainEditEnabled()) {
        return handled ? 1u : 0u;
    }
    if (!handled) {
        switch (key) {
        case 0x50:
            SlopeLotRect(mLotRect);
            break;
        case 0xdb:
            RaiseLotRect(mLotRect, 1.0f);
            break;
        case 0xdc:
            FlattenLotRect(mLotRect, mDragStartHeight);
            return 1;
        case 0xdd:
            RaiseLotRect(mLotRect, -1.0f);
            break;
        default:
            return 0;
        }
    }
    return 1;
}

// 0x8261ba
uint32_t cTSNHoodUserToolBase::UnidentifiedSlot15()
{
    _purecall();
    return 0;
}

// 0x79a0d0
uint32_t cTSNHoodUserToolBase::OnMouseEventInternal(uint32_t flags, uint32_t eventType, const int32_t *pos)
{
    if (!mInitialized) return 0;
    float worldXY[2];
    if (PickGround(pos[0], pos[1], worldXY)) {
        mLastWorldPos[0] = worldXY[0];
        mLastWorldPos[1] = worldXY[1];
        mHasWorldPos = true;
    }
    switch (eventType) {
    case 3:
        if (mHasWorldPos) {
            if ((flags & 1u) != 0) {
                OnDragMove(mLastWorldPos);
            } else {
                OnHoverMove(mLastWorldPos);
            }
        }
        return 0;
    case 4:
        if (mHasWorldPos) {
            OnLeftDown(mLastWorldPos);
        }
        if (mShowCursor) {
            SetWinCapture(mSceneGraphWin);
            mCursorLocked = true;
        }
        return 1;
    case 5:
        if (mShowCursor) {
            ReleaseWinCapture(mSceneGraphWin);
            mCursorLocked = false;
        }
        if (mHasWorldPos) {
            OnLeftUp(mLastWorldPos);
        }
        return 1;
    default:
        return 0;
    }
}

// 0x799caf
void cTSNHoodUserToolBase::ExpandAndClampRect(int32_t *rect, int32_t delta)
{
    rect[0] -= delta;
    rect[1] -= delta;
    rect[2] += delta;
    rect[3] += delta;
    if (rect[0] < 0) rect[0] = 0;
    if (rect[1] < 0) rect[1] = 0;
    if (static_cast<uint32_t>(rect[2]) > mVertexWidth) rect[2] = static_cast<int32_t>(mVertexWidth);
    if (static_cast<uint32_t>(rect[3]) > mVertexHeight) rect[3] = static_cast<int32_t>(mVertexHeight);
}

// 0x799b91
void cTSNHoodUserToolBase::WorldToTile(const float *worldPos, int32_t *outX, int32_t *outY)
{
    // Original uses the add-and-subtract-1.5*2^23 floor trick (exact for |worldPos / mTileSize| < 2^22).
    *outX = static_cast<int32_t>(std::floor(worldPos[0] / mTileSize));
    *outY = static_cast<int32_t>(std::floor(worldPos[1] / mTileSize));
}

// 0x799f4e
bool cTSNHoodUserToolBase::IsValidTile(uint32_t tileX, uint32_t tileY)
{
    return tileX <= mMaxTileX && tileY <= mMaxTileY;
}

// 0x799b62
void cTSNHoodUserToolBase::ClampVertex(int32_t *vx, int32_t *vy)
{
    if (*vx < 0) *vx = 0;
    if (*vy < 0) *vy = 0;
    if (static_cast<uint32_t>(*vx) > mVertexWidth) *vx = static_cast<int32_t>(mVertexWidth);
    if (static_cast<uint32_t>(*vy) > mVertexHeight) *vy = static_cast<int32_t>(mVertexHeight);
}

// 0x79a553
bool cTSNHoodUserToolBase::PickLot(const int32_t *screenPos, int32_t *outLotId)
{
    cRZString unusedName;
    return PickLotWithName(screenPos, outLotId, &unusedName);
}

// 0x79a5a4
bool cTSNHoodUserToolBase::PickLotWithName(const int32_t *screenPos, int32_t *outLotId, cIGZString *outName)
{
    if (mSceneGraphWin == nullptr || mSceneGraphWin->GetRootSceneNode() == nullptr) {
        return false;
    }
    nGZCompGeom::Ray3 screenRay{};
    mSceneGraphWin->ScreenToWorldRay(&screenRay, screenPos[0], screenPos[1]);
    nGZCompGeom::cRay3 ray(screenRay);

    auto *const stateSvc = As<nTSSG::cITSSGSystem>(nTSSG::GetCachedStateService());
    auto *const queryMgr = As<cISGQueryStrategyManagerView>(stateSvc->GetQueryStrategyManager());
    if (queryMgr == nullptr) {
        return false;
    }
    cRZAutoRefCount<cIGZUnknown> strategy(queryMgr->GetLotStrategy());

    float dist = kMaxPickDistance;
    cRZAutoRefCount<cIGZUnknown> firstHit;
    auto *const root = As<cISGSceneRootPickView>(mSceneGraphWin->GetRootSceneNode());
    firstHit.Assign(root->RayPick(&dist, strategy.Get(), &ray));

    if (firstHit) {
        cRZAutoRefCount<cIGZUnknown> node(firstHit.Get());
        while (node) {
            cRZAutoRefCount<nGZSceneGraph::cIDataListExtension> ext;
            auto *const hitView = As<cISGPickResultView>(node.Get());
            if (hitView->QueryExtension(nGZSceneGraph::cIDataListExtension::kIid, ext.AsPPVoid(), 0)) {
                int32_t lotId = 0;
                const char *const listName = ext->GetListName();
                if (std::strcmp(listName, "LotData") == 0 && ext->GetSint32("LotId", &lotId)) {
                    auto *const lot = As<cINHoodLotRecordView>(mNeighborhood->GetLot(lotId));
                    if (lot != nullptr) {
                        auto *const info = As<cINHoodLotNameView>(lot->GetLotInfo());
                        outName->FromChar(info->GetName());
                        if (lotId >= 0) {
                            *outLotId = lotId;
                            return true;
                        }
                    }
                }
            }
            node.Assign(hitView->GetNext());
        }
    }
    return false;
}

// 0x79a7d5
bool cTSNHoodUserToolBase::PickOccupant(const int32_t *screenPos, cIGZUnknown **outOccupant)
{
    if (mSceneGraphWin == nullptr || mSceneGraphWin->GetRootSceneNode() == nullptr) {
        return false;
    }
    nGZCompGeom::Ray3 screenRay{};
    mSceneGraphWin->ScreenToWorldRay(&screenRay, screenPos[0], screenPos[1]);
    nGZCompGeom::cRay3 ray(screenRay);

    auto *const stateSvc = As<nTSSG::cITSSGSystem>(nTSSG::GetCachedStateService());
    auto *const queryMgr = As<cISGQueryStrategyManagerView>(stateSvc->GetQueryStrategyManager());
    if (queryMgr == nullptr) {
        return false;
    }
    cRZAutoRefCount<cIGZUnknown> strategy(queryMgr->GetOccupantStrategy());

    float dist = kMaxPickDistance;
    cRZAutoRefCount<cIGZUnknown> firstHit;
    auto *const root = As<cISGSceneRootPickView>(mSceneGraphWin->GetRootSceneNode());
    firstHit.Assign(root->RayPick(&dist, strategy.Get(), &ray));

    if (firstHit) {
        cRZAutoRefCount<cIGZUnknown> node(firstHit.Get());
        while (node) {
            cRZAutoRefCount<nTSSG::cINHoodOccupantExtension> ext;
            auto *const hitView = As<cISGPickResultView>(node.Get());
            if (hitView->QueryExtension(nTSSG::cINHoodOccupantExtension::kIid, ext.AsPPVoid(), 0)) {
                cIGZUnknown *const occupant = ext->GetOccupant();
                *outOccupant = occupant;
                if (occupant != nullptr) {
                    occupant->AddRef();
                    return true;
                }
                return false;
            }
            node.Assign(hitView->GetNext());
        }
    }
    return false;
}

// 0x799c28
void cTSNHoodUserToolBase::ShowTooltip(cIGZString *text, const int32_t *area, uint32_t flags)
{
    GZWinTooltipRequest req;
    req.text = text;
    req.area[0] = area[0];
    req.area[1] = area[1];
    req.area[2] = area[2];
    req.area[3] = area[3];
    req.flags = flags;
    cGZMessage msg{};
    msg.mId = kMsgShowTooltip;
    msg.mData1Ptr = &req;
    GetMessageServer()->MessageSend(&msg);
    mTooltipId = req.id;
}

// 0x79a006
void cTSNHoodUserToolBase::HideTooltip()
{
    if (mTooltipId != 0) {
        cGZMessage msg{kMsgHideTooltip, mTooltipId, 0, 0};
        GetMessageServer()->MessageSend(&msg);
        mTooltipId = 0;
    }
}

// 0x799cfc
bool cTSNHoodUserToolBase::PickGround(int32_t screenX, int32_t screenY, float *outWorldXY)
{
    if (mSceneGraphWin == nullptr || mSceneGraphWin->GetRootSceneNode() == nullptr) {
        return false;
    }
    nGZCompGeom::Ray3 screenRay{};
    mSceneGraphWin->ScreenToWorldRay(&screenRay, screenX, screenY);
    nGZCompGeom::cRay3 ray(screenRay);

    auto *const stateSvc = As<nTSSG::cITSSGSystem>(nTSSG::GetCachedStateService());
    auto *const queryMgr = As<cISGQueryStrategyManagerView>(stateSvc->GetQueryStrategyManager());
    cRZAutoRefCount<cIGZUnknown> strategy(queryMgr->GetTerrainStrategy());

    float dist = kMaxPickDistance;
    auto *const root = As<cISGSceneRootPickView>(mSceneGraphWin->GetRootSceneNode());
    if (root->RayPick(&dist, strategy.Get(), &ray) != nullptr) {
        const nGZCompGeom::Vec3 hit = ray.PointAt(dist);
        outWorldXY[0] = hit.x;
        outWorldXY[1] = hit.y;
        return true;
    }
    return false;
}

// 0x799b01
void cTSNHoodUserToolBase::SetSelectionHighlight(const int32_t *rect, float heightOffset,
                                                 const cRZString *styleName)
{
    ClearSelectionHighlight();
    int32_t clamped[4] = {rect[0], rect[1], rect[2], rect[3]};
    ClampVertex(&clamped[0], &clamped[1]);
    ClampVertex(&clamped[2], &clamped[3]);
    auto *const terrainFx = As<cISGNHoodTerrainHighlightView>(mSGNHoodTerrain);
    mSelectionHighlightHandle = terrainFx->AddHighlight(clamped, heightOffset, styleName, -1);
}

// 0x79ab49
void cTSNHoodUserToolBase::ClearSelectionHighlight()
{
    if (mSelectionHighlightHandle != 0) {
        if (mSGNHoodTerrain != nullptr) {
            As<cISGNHoodTerrainHighlightView>(mSGNHoodTerrain)->RemoveHighlight(mSelectionHighlightHandle);
        }
        mSelectionHighlightHandle = 0;
    }
}

// 0x799e0b
void cTSNHoodUserToolBase::AddLotHighlight(int32_t lotId, const cRZString *styleName)
{
    if (styleName->mString.empty()) return;
    if (mLotHighlights.find(lotId) != mLotHighlights.end()) return;
    if (mNeighborhood == nullptr) return;
    auto *const lot = As<cINHoodLotRecordView>(mNeighborhood->GetLot(lotId));
    if (lot == nullptr) return;
    int32_t rect[4] = {};
    lot->GetRect(rect);
    ClampVertex(&rect[0], &rect[1]);
    ClampVertex(&rect[2], &rect[3]);
    if (mSGNHoodTerrain != nullptr) {
        mLotHighlights[lotId] =
            As<cISGNHoodTerrainHighlightView>(mSGNHoodTerrain)->AddHighlight(rect, kLotHighlightAlpha, styleName, lotId);
    }
}

// 0x79ab12
void cTSNHoodUserToolBase::RemoveLotHighlight(int32_t lotId)
{
    const auto it = mLotHighlights.find(lotId);
    if (it != mLotHighlights.end()) {
        if (mSGNHoodTerrain != nullptr) {
            As<cISGNHoodTerrainHighlightView>(mSGNHoodTerrain)->RemoveHighlight(it->second);
        }
        mLotHighlights.erase(it);
    }
}

// 0x79aad4
void cTSNHoodUserToolBase::ClearAllLotHighlights()
{
    if (mSGNHoodTerrain != nullptr) {
        auto *const terrainFx = As<cISGNHoodTerrainHighlightView>(mSGNHoodTerrain);
        for (const auto &entry : mLotHighlights) {
            terrainFx->RemoveHighlight(entry.second);
        }
    }
    mLotHighlights.clear();
}

// 0x79a255
void cTSNHoodUserToolBase::BeginLotDrag(const int32_t *screenPos)
{
    cRZString unusedName;
    mLotDragActive = true;
    ClearSelectionHighlight();
    mLotDragStarted = false;
    int32_t lotId = 0;
    if (PickLotWithName(screenPos, &lotId, &unusedName)) return;
    if (mLotToolDisabled) return;
    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (toolbar == nullptr || !toolbar->IsLotTerrainEditEnabled()) return;
    float worldXY[2];
    if (!PickGround(screenPos[0], screenPos[1], worldXY)) return;
    mLotDragStarted = true;
    cITSNHoodTerrain *const terrain = TSGlobals()->GetNeighborhoodTerrain();
    int32_t vx = 0;
    int32_t vy = 0;
    terrain->WorldToVertex(worldXY[0], worldXY[1], &vx, &vy);
    mDragStart[0] = vx;
    mDragStart[1] = vy;
    mDragEnd[0] = vx;
    mDragEnd[1] = vy;
    mLotRect[0] = vx;
    mLotRect[1] = vy;
    mLotRect[2] = vx;
    mLotRect[3] = vy;
    mLotRectBlocked = IsLotRectBlocked(mLotRect);
    mDragStartHeight = terrain->GetHeightAt(vx, vy);
    const cRZString style(mLotRectBlocked ? "NotOKLotHighlight" : "DefaultLotHighlight");
    SetSelectionHighlight(mLotRect, 0.0f, &style);
}

// 0x79a3fb
void cTSNHoodUserToolBase::UpdateLotDrag(const int32_t *screenPos)
{
    if (!mLotDragActive || !mLotDragStarted) return;
    float worldXY[2];
    if (!PickGround(screenPos[0], screenPos[1], worldXY)) return;
    cITSNHoodTerrain *const terrain = TSGlobals()->GetNeighborhoodTerrain();
    terrain->WorldToVertex(worldXY[0], worldXY[1], &mDragEnd[0], &mDragEnd[1]);
    mLotRect[0] = (mDragEnd[0] <= mDragStart[0]) ? mDragEnd[0] : mDragStart[0];
    mLotRect[1] = (mDragEnd[1] <= mDragStart[1]) ? mDragEnd[1] : mDragStart[1];
    mLotRect[2] = (mDragEnd[0] <= mDragStart[0]) ? mDragStart[0] : mDragEnd[0];
    mLotRect[3] = (mDragEnd[1] <= mDragStart[1]) ? mDragStart[1] : mDragEnd[1];
    mLotRectBlocked = IsLotRectBlocked(mLotRect);
    const cRZString style(mLotRectBlocked ? "NotOKLotHighlight" : "DefaultLotHighlight");
    SetSelectionHighlight(mLotRect, 0.0f, &style);
}

// 0x79a54c
void cTSNHoodUserToolBase::EndLotDrag(const int32_t *)
{
    mLotDragActive = false;
}

// 0x79a041
void cTSNHoodUserToolBase::FlattenLotRect(const int32_t *rect, float height)
{
    if (!mLotDragStarted || mLotRectBlocked) return;
    cITSNHoodTerrain *const terrain = TSGlobals()->GetNeighborhoodTerrain();
    terrain->SetRectHeight(reinterpret_cast<const uint32_t *>(rect), height);
    const cRZString style("DefaultLotHighlight");
    SetSelectionHighlight(rect, 0.0f, &style);
}

// 0x79aa45
void cTSNHoodUserToolBase::RaiseLotRect(const int32_t *rect, float delta)
{
    if (!mLotDragStarted || mLotRectBlocked) return;
    cITSNHoodTerrain *const terrain = TSGlobals()->GetNeighborhoodTerrain();
    terrain->RaiseRect(reinterpret_cast<const uint32_t *>(rect), delta);
    const cRZString style("DefaultLotHighlight");
    SetSelectionHighlight(rect, 0.0f, &style);
}

// 0x79acd4
void cTSNHoodUserToolBase::SlopeLotRect(const int32_t *rect)
{
    if (!mLotDragStarted || mLotRectBlocked) return;
    cITSNHoodTerrain *const terrain = TSGlobals()->GetNeighborhoodTerrain();
    terrain->SlopeRect(rect, 0.0f, 1, kSlopeStrength, 0);
    const cRZString style("DefaultLotHighlight");
    SetSelectionHighlight(rect, 0.0f, &style);
}

// 0x79ad69
bool cTSNHoodUserToolBase::IsLotRectBlocked(const int32_t *rect)
{
    cITSGlobals *const globals = TSGlobals();
    auto *const occupantMgr = As<cINHoodOccupantMgrView>(globals->GetOccupantManager());
    cITSNeighborhood *const hood = globals->GetNeighborhood();
    if (occupantMgr == nullptr || hood == nullptr) return true;
    const int32_t expanded[4] = {rect[0] - 1, rect[1] - 1, rect[2] + 1, rect[3] + 1};
    return occupantMgr->HasOccupantInRect(expanded, 4, 0) || (hood->FindLotOverlapping(expanded) != nullptr);
}

// 0x799c83
void cTSNHoodUserToolBase::SetLotToolDisabled(bool disabled)
{
    if (mSceneGraphWin == nullptr) {
        return;
    }
    mSceneGraphWin->SetAcceleratorTable(disabled ? kLotToolAcceleratorTable : 0u);
    mLotToolDisabled = disabled;
}

// 0x79ab67
void cTSNHoodUserToolBase::HandleLotDragFlag(bool dragging)
{
    if (dragging) {
        return;
    }
    mLotDragStarted = false;
    ClearSelectionHighlight();
}

// ---- Adapters ---------------------------------------------------------------------------------------------------

cTSNHoodUserToolBase *__fastcall cTSNHoodUserToolBaseAdapters::Construct(cTSNHoodUserToolBase *self, void *)
{
    return new (self) cTSNHoodUserToolBase();
}

void __fastcall cTSNHoodUserToolBaseAdapters::Destruct(cTSNHoodUserToolBase *self, void *)
{
    self->cTSNHoodUserToolBase::~cTSNHoodUserToolBase();
}

cTSNHoodUserToolBase *__fastcall cTSNHoodUserToolBaseAdapters::DeletingDestructor(cTSNHoodUserToolBase *self, void *,
                                                                                    uint32_t flags)
{
    self->cTSNHoodUserToolBase::~cTSNHoodUserToolBase();
    if (flags & 1) ::operator delete(self, sizeof(cTSNHoodUserToolBase));
    return self;
}

bool __fastcall cTSNHoodUserToolBaseAdapters::QueryInterface(cTSNHoodUserToolBase *self, void *, uint32_t iid,
                                                             void **out)
{
    return self->cTSNHoodUserToolBase::QueryInterface(iid, out);
}

bool __fastcall cTSNHoodUserToolBaseAdapters::Init(cTSNHoodUserToolBase *self, void *, uint32_t a1)
{
    return self->cTSNHoodUserToolBase::Init(a1);
}

bool __fastcall cTSNHoodUserToolBaseAdapters::Shutdown(cTSNHoodUserToolBase *self, void *)
{
    return self->cTSNHoodUserToolBase::Shutdown();
}

bool __fastcall cTSNHoodUserToolBaseAdapters::SetActive(cTSNHoodUserToolBase *self, void *, uint32_t active)
{
    return self->cTSNHoodUserToolBase::SetActive(active);
}

uint32_t __fastcall cTSNHoodUserToolBaseAdapters::OnMouseEvent(cTSNHoodUserToolBase *self, void *, uint32_t flags,
                                                               uint32_t eventType, const int32_t *pos,
                                                               uint32_t modifiers)
{
    return self->cTSNHoodUserToolBase::OnMouseEvent(flags, eventType, pos, modifiers);
}

uint32_t __fastcall cTSNHoodUserToolBaseAdapters::OnKeyEvent(cTSNHoodUserToolBase *self, void *, uint32_t a1,
                                                             uint32_t eventType, uint32_t key, uint32_t a4)
{
    return self->cTSNHoodUserToolBase::OnKeyEvent(a1, eventType, key, a4);
}

uint32_t __fastcall cTSNHoodUserToolBaseAdapters::OnMouseEventInternal(cTSNHoodUserToolBase *self, void *,
                                                                       uint32_t flags, uint32_t eventType,
                                                                       const int32_t *pos)
{
    return self->cTSNHoodUserToolBase::OnMouseEventInternal(flags, eventType, pos);
}

void __fastcall cTSNHoodUserToolBaseAdapters::ExpandAndClampRect(cTSNHoodUserToolBase *self, void *, int32_t *rect,
                                                                 int32_t delta)
{
    self->cTSNHoodUserToolBase::ExpandAndClampRect(rect, delta);
}

void __fastcall cTSNHoodUserToolBaseAdapters::WorldToTile(cTSNHoodUserToolBase *self, void *, const float *worldPos,
                                                          int32_t *outX, int32_t *outY)
{
    self->cTSNHoodUserToolBase::WorldToTile(worldPos, outX, outY);
}

bool __fastcall cTSNHoodUserToolBaseAdapters::IsValidTile(cTSNHoodUserToolBase *self, void *, uint32_t tileX,
                                                          uint32_t tileY)
{
    return self->cTSNHoodUserToolBase::IsValidTile(tileX, tileY);
}

void __fastcall cTSNHoodUserToolBaseAdapters::ClampVertex(cTSNHoodUserToolBase *self, void *, int32_t *vx, int32_t *vy)
{
    self->cTSNHoodUserToolBase::ClampVertex(vx, vy);
}

bool __fastcall cTSNHoodUserToolBaseAdapters::PickLot(cTSNHoodUserToolBase *self, void *, const int32_t *screenPos,
                                                      int32_t *outLotId)
{
    return self->cTSNHoodUserToolBase::PickLot(screenPos, outLotId);
}

bool __fastcall cTSNHoodUserToolBaseAdapters::PickLotWithName(cTSNHoodUserToolBase *self, void *,
                                                              const int32_t *screenPos, int32_t *outLotId,
                                                              cIGZString *outName)
{
    return self->cTSNHoodUserToolBase::PickLotWithName(screenPos, outLotId, outName);
}

bool __fastcall cTSNHoodUserToolBaseAdapters::PickOccupant(cTSNHoodUserToolBase *self, void *,
                                                           const int32_t *screenPos, cIGZUnknown **outOccupant)
{
    return self->cTSNHoodUserToolBase::PickOccupant(screenPos, outOccupant);
}

void __fastcall cTSNHoodUserToolBaseAdapters::ShowTooltip(cTSNHoodUserToolBase *self, void *, cIGZString *text,
                                                          const int32_t *area, uint32_t flags)
{
    self->cTSNHoodUserToolBase::ShowTooltip(text, area, flags);
}

void __fastcall cTSNHoodUserToolBaseAdapters::HideTooltip(cTSNHoodUserToolBase *self, void *)
{
    self->cTSNHoodUserToolBase::HideTooltip();
}

bool __fastcall cTSNHoodUserToolBaseAdapters::PickGround(cTSNHoodUserToolBase *self, void *, int32_t screenX,
                                                         int32_t screenY, float *outWorldXY)
{
    return self->cTSNHoodUserToolBase::PickGround(screenX, screenY, outWorldXY);
}

void __fastcall cTSNHoodUserToolBaseAdapters::SetSelectionHighlight(cTSNHoodUserToolBase *self, void *,
                                                                    const int32_t *rect, float heightOffset,
                                                                    const cRZString *styleName)
{
    self->cTSNHoodUserToolBase::SetSelectionHighlight(rect, heightOffset, styleName);
}

void __fastcall cTSNHoodUserToolBaseAdapters::ClearSelectionHighlight(cTSNHoodUserToolBase *self, void *)
{
    self->cTSNHoodUserToolBase::ClearSelectionHighlight();
}

void __fastcall cTSNHoodUserToolBaseAdapters::AddLotHighlight(cTSNHoodUserToolBase *self, void *, int32_t lotId,
                                                              const cRZString *styleName)
{
    self->cTSNHoodUserToolBase::AddLotHighlight(lotId, styleName);
}

void __fastcall cTSNHoodUserToolBaseAdapters::RemoveLotHighlight(cTSNHoodUserToolBase *self, void *, int32_t lotId)
{
    self->cTSNHoodUserToolBase::RemoveLotHighlight(lotId);
}

void __fastcall cTSNHoodUserToolBaseAdapters::ClearAllLotHighlights(cTSNHoodUserToolBase *self, void *)
{
    self->cTSNHoodUserToolBase::ClearAllLotHighlights();
}
