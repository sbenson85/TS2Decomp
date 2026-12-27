#include "ts/cTSUserToolNHoodEyedropper.h"

#include "game/vtable.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNHoodOccupant.h"
#include "ts/cTSNHoodTerrain.h"
#include "ui/cTSWinSceneGraph.h"

#include <new>

namespace {

constexpr uint32_t kMsgCancelToolTrigger = 0x8ca297e2u;
constexpr uint32_t kMsgCancelTool = 0xac4dffc4u;
constexpr uint32_t kMsgEyedropperData1 = 0x8c6582d2u;
constexpr uint32_t kMsgOccupantHighlight = 0x4d501e65u;
constexpr uint32_t kMsgOccupantUnhighlight = 0x6d501e6eu;
constexpr uint32_t kHighlightColor = 0xff00c040u;

constexpr uint32_t kCursorDefault = 1u;
constexpr uint32_t kCursorEyedropper = 0x38u;
constexpr uint32_t kTooltipDurationMs = 3000u;

// Local typed view of cIProductMaterial for slots 18 (+0x48) and 23 (+0x5c).
class cIProductMaterialEyedropperView : public vtable_detail::Pad<18> {
public:
    virtual const char *GetDisplayName() = 0;  // slot 18 (+0x48)
    virtual void Unidentified19() = 0;         // slot 19
    virtual void Unidentified20() = 0;         // slot 20
    virtual void Unidentified21() = 0;         // slot 21
    virtual void Unidentified22() = 0;         // slot 22
    virtual bool IsEyedropperSelectable() = 0; // slot 23 (+0x5c)
};

template <class T> void AssignSlot(T *&slot, T *next)
{
    if (next != nullptr) {
        next->AddRef();
    }
    T *const old = slot;
    slot = next;
    if (old != nullptr) {
        old->Release();
    }
}

struct UnknownReleaseGuard {
    cIGZUnknown *mObj;
    ~UnknownReleaseGuard() noexcept
    {
        if (mObj != nullptr) {
            mObj->Release();
        }
    }
};

void SetSceneCursor(cITSWinSceneGraph *win, uint32_t cursorId)
{
    if (win != nullptr) {
        win->SetCursor(cursorId);
    }
}

void ClearSceneTooltips(cITSWinSceneGraph *win)
{
    if (win != nullptr) {
        win->RemoveAllTooltips();
    }
}

} // namespace

// 0x6c0638
cTSUserToolNHoodEyedropper::cTSUserToolNHoodEyedropper()
    : mActive(false),
      mHasTarget(false),
      mShowTooltip(true),
      mMouseDown(false),
      mTargetOccupant(nullptr),
      mEyedropperTerrain(nullptr)
{
}

// 0x6c0675
cTSUserToolNHoodEyedropper::~cTSUserToolNHoodEyedropper()
{
    if (mEyedropperTerrain != nullptr) {
        mEyedropperTerrain->Release();
    }
    if (mTargetOccupant != nullptr) {
        mTargetOccupant->Release();
    }
}

// 0x6c083e
cTSUserToolNHoodEyedropper *__cdecl cTSUserToolNHoodEyedropper::Create()
{
    return new cTSUserToolNHoodEyedropper();
}

// 0x6c0879
bool cTSUserToolNHoodEyedropper::Init(uint32_t a1)
{
    cTSNHoodUserToolBase::Init(a1);
    AssignSlot(mEyedropperTerrain, TSGlobals()->GetNeighborhoodTerrain());
    SetSceneCursor(mSceneGraphWin, kCursorEyedropper);
    mActive = true;
    mMouseDown = false;
    return true;
}

// 0x6c0afc
bool cTSUserToolNHoodEyedropper::Shutdown()
{
    if (!mActive) {
        return true;
    }
    mActive = false;
    UnhighlightTarget();
    AssignSlot(mTargetOccupant, static_cast<cITSNHoodOccupant *>(nullptr));
    mHasTarget = false;
    AssignSlot(mEyedropperTerrain, static_cast<cITSNHoodTerrain *>(nullptr));
    SetSceneCursor(mSceneGraphWin, kCursorDefault);
    return cTSNHoodUserToolBase::Shutdown();
}

// 0x6c08b4
uint32_t cTSUserToolNHoodEyedropper::UnidentifiedSlot10(uint32_t a1, uint32_t)
{
    auto *const msg = reinterpret_cast<cIGZMessage2 *>(a1);
    if (msg->GetType() != kMsgCancelToolTrigger) {
        return 0;
    }
    CancelTool();
    return 1;
}

// 0x6c0873
uint32_t cTSUserToolNHoodEyedropper::UnidentifiedSlot15()
{
    return kClassId;
}

// 0x6c08d8
uint32_t cTSUserToolNHoodEyedropper::OnMouseEventInternal(uint32_t, uint32_t eventType, const int32_t *pos)
{
    if (eventType == 3) {
        OnMouseMove(pos);
    } else if (eventType == 4) {
        OnMouseDown(pos);
    } else if (eventType == 5) {
        OnMouseUp(pos);
    } else {
        return 0;
    }
    return 1;
}

// 0x6c06e9
void cTSUserToolNHoodEyedropper::CancelTool()
{
    UnhighlightTarget();
    AssignSlot(mTargetOccupant, static_cast<cITSNHoodOccupant *>(nullptr));
    mHasTarget = false;
    SetSceneCursor(mSceneGraphWin, kCursorDefault);
    cRZAutoRefCount<cIGZMessage2Standard> msg;
    if (auto *const raw = new cRZMessage2Standard()) {
        msg.Assign(static_cast<cIGZMessage2Standard *>(raw));
    }
    if (msg) {
        msg->SetType(kMsgCancelTool);
        msg->SetData1(kMsgEyedropperData1);
        msg->SetData2(0);
        auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
        server->MessagePost(msg.Get(), false);
    }
}

// 0x6c079e
void cTSUserToolNHoodEyedropper::UnhighlightTarget()
{
    if (!mHasTarget || mTargetOccupant == nullptr) {
        return;
    }
    auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
    cRZAutoRefCount<cIGZMessage2Standard> msg;
    if (auto *const raw = new cRZMessage2Standard()) {
        msg.Assign(static_cast<cIGZMessage2Standard *>(raw));
    }
    if (msg) {
        msg->SetType(kMsgOccupantUnhighlight);
        msg->SetIGZUnknown(mTargetOccupant);
        server->MessagePost(msg.Get(), false);
    }
}

// 0x6c0a48
void cTSUserToolNHoodEyedropper::HighlightTarget()
{
    if (!mHasTarget || mTargetOccupant == nullptr) {
        return;
    }
    auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
    cRZAutoRefCount<cIGZMessage2Standard> msg;
    if (auto *const raw = new cRZMessage2Standard()) {
        msg.Assign(static_cast<cIGZMessage2Standard *>(raw));
    }
    if (msg) {
        msg->SetType(kMsgOccupantHighlight);
        msg->SetData1(kHighlightColor);
        msg->SetIGZUnknown(mTargetOccupant);
        server->MessagePost(msg.Get(), false);
    }
}

// 0x6c0913
void cTSUserToolNHoodEyedropper::OnMouseDown(const int32_t *pos)
{
    mMouseDown = true;
    UpdateTarget(pos);
    if (mHasTarget) {
        SetSceneCursor(mSceneGraphWin, kCursorEyedropper);
    }
}

// 0x6c0936
void cTSUserToolNHoodEyedropper::OnMouseMove(const int32_t *pos)
{
    UpdateTarget(pos);
    if (!mHasTarget || !mMouseDown) {
        SetSceneCursor(mSceneGraphWin, kCursorEyedropper);
    }
}

// 0x6c095b
void cTSUserToolNHoodEyedropper::OnMouseUp(const int32_t *pos)
{
    mMouseDown = false;
    UpdateTarget(pos);
    if (!mHasTarget) {
        return;
    }
    cITSProductNeighborhoodObject *const product = mTargetOccupant->GetCatalogResource();
    if (product != nullptr) {
        cRZAutoRefCount<cIGZMessage2Standard> msg;
        if (auto *const raw = new cRZMessage2Standard()) {
            msg.Assign(static_cast<cIGZMessage2Standard *>(raw));
        }
        if (msg) {
            msg->SetType(kMsgCancelTool);
            msg->SetData1(kMsgEyedropperData1);
            msg->SetData2(product->GetKey());
            auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
            server->MessagePost(msg.Get(), false);
        }
    }
    UnhighlightTarget();
    SetSceneCursor(mSceneGraphWin, kCursorEyedropper);
    mHasTarget = false;
}

// 0x6c0b3e
void cTSUserToolNHoodEyedropper::UpdateTarget(const int32_t *pos)
{
    UnhighlightTarget();
    float worldXY[2] = {};
    if (!PickGround(pos[0], pos[1], worldXY)) {
        return;
    }
    cIGZUnknown *rawPicked = nullptr;
    mHasTarget = PickOccupant(pos, &rawPicked);
    UnknownReleaseGuard pickedGuard{rawPicked};
    auto *const picked = static_cast<cITSNHoodOccupant *>(rawPicked);
    if (mHasTarget) {
        cITSProductNeighborhoodObject *const product = picked->GetCatalogResource();
        if (product == nullptr ||
            !As<cIProductMaterialEyedropperView>(static_cast<cIProductMaterial *>(product))->IsEyedropperSelectable()) {
            mHasTarget = false;
        }
    }
    if (mHasTarget) {
        if (mTargetOccupant != picked) {
            AssignSlot(mTargetOccupant, picked);
        }
        HighlightTarget();
    }
    if (mShowTooltip) {
        ClearSceneTooltips(mSceneGraphWin);
        if (mHasTarget) {
            cRZString label;
            cITSProductNeighborhoodObject *const product = mTargetOccupant->GetCatalogResource();
            auto *const matView = As<cIProductMaterialEyedropperView>(static_cast<cIProductMaterial *>(product));
            label.FromChar(matView->GetDisplayName());
            const float worldPos[3] = {
                worldXY[0],
                worldXY[1],
                mEyedropperTerrain->GetInterpolatedHeight(worldXY[0], worldXY[1]),
            };
            // Matches cTSNHoodUserToolBase::ShowWorldTooltip (0x79ab7d).
            if (mSceneGraphWin != nullptr && !label.mString.empty()) {
                mSceneGraphWin->AddTooltip(worldPos, label.AsInterface(), kTooltipDurationMs, 0, nullptr, 0);
            }
        }
    }
}

// ---- Adapters ---------------------------------------------------------------------------------------------------

cTSUserToolNHoodEyedropper *__fastcall cTSUserToolNHoodEyedropperAdapters::Construct(
    cTSUserToolNHoodEyedropper *self, void *)
{
    return new (self) cTSUserToolNHoodEyedropper();
}

void __fastcall cTSUserToolNHoodEyedropperAdapters::Destruct(cTSUserToolNHoodEyedropper *self, void *)
{
    self->cTSUserToolNHoodEyedropper::~cTSUserToolNHoodEyedropper();
}

cTSUserToolNHoodEyedropper *__fastcall cTSUserToolNHoodEyedropperAdapters::DeletingDestructor(
    cTSUserToolNHoodEyedropper *self, void *, uint32_t flags)
{
    self->cTSUserToolNHoodEyedropper::~cTSUserToolNHoodEyedropper();
    if (flags & 1) ::operator delete(self, sizeof(cTSUserToolNHoodEyedropper));
    return self;
}

bool __fastcall cTSUserToolNHoodEyedropperAdapters::Init(cTSUserToolNHoodEyedropper *self, void *, uint32_t a1)
{
    return self->cTSUserToolNHoodEyedropper::Init(a1);
}

bool __fastcall cTSUserToolNHoodEyedropperAdapters::Shutdown(cTSUserToolNHoodEyedropper *self, void *)
{
    return self->cTSUserToolNHoodEyedropper::Shutdown();
}

uint32_t __fastcall cTSUserToolNHoodEyedropperAdapters::UnidentifiedSlot10(cTSUserToolNHoodEyedropper *self, void *,
                                                                           uint32_t a1, uint32_t a2)
{
    return self->cTSUserToolNHoodEyedropper::UnidentifiedSlot10(a1, a2);
}

uint32_t __fastcall cTSUserToolNHoodEyedropperAdapters::UnidentifiedSlot15(cTSUserToolNHoodEyedropper *self, void *)
{
    return self->cTSUserToolNHoodEyedropper::UnidentifiedSlot15();
}

uint32_t __fastcall cTSUserToolNHoodEyedropperAdapters::OnMouseEventInternal(cTSUserToolNHoodEyedropper *self, void *,
                                                                             uint32_t flags, uint32_t eventType,
                                                                             const int32_t *pos)
{
    return self->cTSUserToolNHoodEyedropper::OnMouseEventInternal(flags, eventType, pos);
}

void __fastcall cTSUserToolNHoodEyedropperAdapters::CancelTool(cTSUserToolNHoodEyedropper *self, void *)
{
    self->cTSUserToolNHoodEyedropper::CancelTool();
}

void __fastcall cTSUserToolNHoodEyedropperAdapters::UnhighlightTarget(cTSUserToolNHoodEyedropper *self, void *)
{
    self->cTSUserToolNHoodEyedropper::UnhighlightTarget();
}

void __fastcall cTSUserToolNHoodEyedropperAdapters::HighlightTarget(cTSUserToolNHoodEyedropper *self, void *)
{
    self->cTSUserToolNHoodEyedropper::HighlightTarget();
}

void __fastcall cTSUserToolNHoodEyedropperAdapters::OnMouseDown(cTSUserToolNHoodEyedropper *self, void *,
                                                                const int32_t *pos)
{
    self->cTSUserToolNHoodEyedropper::OnMouseDown(pos);
}

void __fastcall cTSUserToolNHoodEyedropperAdapters::OnMouseMove(cTSUserToolNHoodEyedropper *self, void *,
                                                                const int32_t *pos)
{
    self->cTSUserToolNHoodEyedropper::OnMouseMove(pos);
}

void __fastcall cTSUserToolNHoodEyedropperAdapters::OnMouseUp(cTSUserToolNHoodEyedropper *self, void *,
                                                              const int32_t *pos)
{
    self->cTSUserToolNHoodEyedropper::OnMouseUp(pos);
}

void __fastcall cTSUserToolNHoodEyedropperAdapters::UpdateTarget(cTSUserToolNHoodEyedropper *self, void *,
                                                                 const int32_t *pos)
{
    self->cTSUserToolNHoodEyedropper::UpdateTarget(pos);
}
