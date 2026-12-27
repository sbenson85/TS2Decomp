// The neighbourhood panel's page of decorations (src/ui/cTSWinProcNeighborhoodUCPSubPanelCANHObjects.h). Built /O1 as the
// game's.
#include "ui/cTSWinProcNeighborhoodUCPSubPanelCANHObjects.h"

#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZWin.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZVariant.h"
#include "sg/cCameraEffectsSupport.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSProductCatalogObjects.h"
#include "ts/cTSUserToolNHoodEyedropper.h"
#include "ts/cTSUserToolPlopNeighborhoodObject.h"
#include "ts/cTSUserToolUndoManager.h"
#include "ui/ChildWindows.h"
#include "ui/NeighborhoodPanelParts.h"
#include "ui/SetRadioButton.h"

#pragma comment(linker, "/alternatename:_cTSWinProcNeighborhoodUCPSubPanelCANHObjects_Constructor=??0cTSWinProcNeighborhoodUCPSubPanelCANHObjects@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcNeighborhoodUCPSubPanelCANHObjects_Destructor=??1cTSWinProcNeighborhoodUCPSubPanelCANHObjects@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodUCPSubPanelCANHObjects_vftable=??_7cTSWinProcNeighborhoodUCPSubPanelCANHObjects@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodUCPSubPanelCANHObjects_panel_vftable=??_7cTSWinProcNeighborhoodUCPSubPanelCANHObjects@@6BcITSWinProcNeighborhoodSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodUCPSubPanelCANHObjects_face_vftable=??_7cTSWinProcNeighborhoodUCPSubPanelCANHObjects@@6BcITSWinProcNeighborhoodUCPSubPanelCANHObjects@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodUCPSubPanelCANHObjects_msgtarget_vftable=??_7cTSWinProcNeighborhoodUCPSubPanelCANHObjects@@6BcIGZMessageTarget2@@@")

using Window = ifaces::cIGZWin;
using Page = cTSWinProcNeighborhoodUCPSubPanelCANHObjects;
using nhood_panel::Toolbar;

namespace {

constexpr uint32_t kKindButtons[] = {Page::kFloraButton, Page::kStoneButton, Page::kLandmarksButton, Page::kEffectsButton,
                                     Page::kMiscButton};

void EnableButton(cIGZWinBtn *button, bool enabled)
{
    As<Window>(button->GetWindow())->SetFlag(cGZWin::kFlagEnabled, enabled);
}

// Moves `window` sideways only.
void MoveToX(Window *window, int32_t x) { window->MoveTo(x, window->GetTop()); }

} // namespace

// ---- life ------------------------------------------------------------------------------------------------------------

cTSWinProcNeighborhoodUCPSubPanelCANHObjects::cTSWinProcNeighborhoodUCPSubPanelCANHObjects()
{
    mMessageIds.insert({nhood_panel::kMsgPickTool, kMsgUndoChanged, kMsgPlacingToolKey, kMsgEyedropperKey});
}

cTSWinProcNeighborhoodUCPSubPanelCANHObjects::~cTSWinProcNeighborhoodUCPSubPanelCANHObjects() noexcept {}

cITSWinProcNeighborhoodUCPSubPanelCANHObjects *__cdecl cTSWinProcNeighborhoodUCPSubPanelCANHObjects::Create()
{
    return new cTSWinProcNeighborhoodUCPSubPanelCANHObjects;
}

bool cTSWinProcNeighborhoodUCPSubPanelCANHObjects::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != cITSWinProcNeighborhoodUCPSubPanelCANHObjects::kIid)
        return cTSWinProcNeighborhoodSubPanel::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcNeighborhoodUCPSubPanelCANHObjects *>(this);
    AddRef();
    return true;
}

bool cTSWinProcNeighborhoodUCPSubPanelCANHObjects::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mMessageIds.AddNotifications(this, nullptr);
    mCatalog = new cTSWinProcCatalog;
    AttachChildWinProc(As<cIGZWin>(window), kGridWindow, mCatalog.Get());
    if (cITSMainToolbar *const toolbar = Toolbar()) mUndoManager = toolbar->GetUndoManager();
    mWindow->GetChildInterface(kUndoButton, cIGZWinBtn::kIID, mUndoButton.AsPPVoid());
    mWindow->GetChildInterface(kRedoButton, cIGZWinBtn::kIID, mRedoButton.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kFiller, cIGZWin::kIid, mFiller.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kEndCap, cIGZWin::kIid, mEndCap.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kControls, cIGZWin::kIid, mControls.AsPPVoid());
    mKind = kNoKind;
    LayOut();
    Refresh();
    return true;
}

bool cTSWinProcNeighborhoodUCPSubPanelCANHObjects::OnGenMessage6(Window *, WindowMessage *)
{
    mCatalog = nullptr;
    mWindow = nullptr;
    mMessageIds.RemoveNotifications(this, nullptr);
    return true;
}

// ---- commands and messages -------------------------------------------------------------------------------------------

bool cTSWinProcNeighborhoodUCPSubPanelCANHObjects::OnCommand(Window *window, WindowMessage *message)
{
    switch (message->param1) {
    case cTSWinProcCatalog::kCommandProductSelected: return OnProductSelected(window, message);
    case nhood_panel::kCommandButtonClick: return OnButtonClick(window, message);
    case nhood_panel::kCommandButtonToggled: return true;
    case cTSWinProcCatalog::kCommandSizeChanged: FitWidth(); return true;
    default: return false;
    }
}

bool cTSWinProcNeighborhoodUCPSubPanelCANHObjects::OnProductSelected(Window *, WindowMessage *message)
{
    if (auto *const product = reinterpret_cast<cITSProduct *>(message->param2)) {
        if (mCatalog) PickProduct(product);
        else SelectTool(kPlacingTool);
    }
    return true;
}

bool cTSWinProcNeighborhoodUCPSubPanelCANHObjects::OnButtonClick(Window *, WindowMessage *message)
{
    const uint32_t button = static_cast<uint32_t>(message->param2);
    CatalogKind kind;
    switch (button) {
    case kUndoButton:
        if (mUndoManager && mUndoManager->CanUndo()) mUndoManager->Undo();
        return true;
    case kRedoButton:
        if (mUndoManager && mUndoManager->CanRedo()) mUndoManager->Redo();
        return true;
    case kEyedropperButton: SelectTool(kEyedropper); return true;
    case kPlacingToolButton: SelectTool(kPlacingTool); return true;
    case kFloraButton: kind = CatalogKind::NeighborhoodFlora; break;
    case kStoneButton: kind = CatalogKind::NeighborhoodStone; break;
    case kLandmarksButton: kind = CatalogKind::NeighborhoodLandmarks; break;
    case kEffectsButton: kind = CatalogKind::NeighborhoodEffects; break;
    case kMiscButton: kind = CatalogKind::NeighborhoodMisc; break;
    default: return true;
    }
    ShowKind(kind);
    CheckKindButton(button);
    return true;
}

bool cTSWinProcNeighborhoodUCPSubPanelCANHObjects::DoMessage(void *message)
{
    auto *const unknown = static_cast<cIGZUnknown *>(message);
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (unknown == nullptr || !unknown->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid())) return false;
    switch (standard->GetType()) {
    case kMsgUndoChanged:
        Refresh();
        return true;
    case kMsgEyedropperKey:
        if (mWindow->IsVisible()) SelectTool(kEyedropper);
        return false;
    case kMsgPlacingToolKey:
        if (mWindow->IsVisible()) SelectTool(kPlacingTool);
        return false;
    default:
        return false;
    }
}

// ---- tools -----------------------------------------------------------------------------------------------------------

void cTSWinProcNeighborhoodUCPSubPanelCANHObjects::Refresh()
{
    if (mUndoManager == nullptr) return;
    if (mUndoButton) EnableButton(mUndoButton.Get(), mUndoManager->CanUndo());
    if (mRedoButton) EnableButton(mRedoButton.Get(), mUndoManager->CanRedo());
}

void cTSWinProcNeighborhoodUCPSubPanelCANHObjects::SelectTool(DecorationTool tool)
{
    cITSMainToolbar *const toolbar = Toolbar();
    if (toolbar == nullptr || toolbar->PanelMode() != cITSMainToolbar::kNeighborhoodMode) return;
    SetRadioButton(mWindow.Get(), kPlacingToolButton, tool == kPlacingTool);
    SetRadioButton(mWindow.Get(), kEyedropperButton, tool == kEyedropper);
    if (tool == kPlacingTool) toolbar->SelectTool(cTSUserToolPlopNeighborhoodObject::kClassId, nullptr);
    else if (tool == kEyedropper) toolbar->SelectTool(cTSUserToolNHoodEyedropper::kClassId, nullptr);
}

void cTSWinProcNeighborhoodUCPSubPanelCANHObjects::PickProduct(cITSProduct *product)
{
    if (product == nullptr) {
        SelectTool(kPlacingTool);
        return;
    }
    SetRadioButton(mWindow.Get(), kPlacingToolButton, false);
    SetRadioButton(mWindow.Get(), kEyedropperButton, false);
    cITSMainToolbar *const toolbar = Toolbar();
    if (toolbar == nullptr || mKind < CatalogKind::NeighborhoodFlora || mKind > CatalogKind::NeighborhoodMisc) return;
    cRZAutoRefCount<nTSCatalogProducts::cITSProductNeighborhoodObject> decoration;
    if (!product->QueryInterface(nTSCatalogProducts::cITSProductNeighborhoodObject::kIid, decoration.AsPPVoid())) return;
    const cRZAutoRefCount<cRZVariant> guid(new cRZVariant);
    guid->SetValUint32(decoration->GetGuid());
    toolbar->SelectTool(cTSUserToolPlopNeighborhoodObject::kClassId, guid.Get());
}

// ---- the grid --------------------------------------------------------------------------------------------------------

void cTSWinProcNeighborhoodUCPSubPanelCANHObjects::ShowKind(CatalogKind kind)
{
    mKind = kind;
    if (mCatalog) {
        if (kind == kNoKind) {
            mCatalog->Hide();
        } else {
            mCatalog->Show();
            mCatalog->ShowKind(kind);
            if (mCatalog->GetProductAt(0)) {
                PickProduct(nullptr);
                mCatalog->SelectProduct(nullptr);
            }
        }
    }
    FitWidth();
}

void cTSWinProcNeighborhoodUCPSubPanelCANHObjects::CheckKindButton(uint32_t button)
{
    for (const uint32_t each : kKindButtons) SetRadioButton(mWindow.Get(), each, each == button);
}

void cTSWinProcNeighborhoodUCPSubPanelCANHObjects::SetShown(bool shown)
{
    if (!mWindow) return;
    if (cITSGlobals *const globals = TSGlobals()) {
        if (auto *const camera = As<nTSSG::cICameraEffectsSupport>(globals->GetCameraEffectsSupport()))
            camera->SetSuppressDrift(shown);
    }
    if (shown) {
        mWindow->SetVisible(true);
        SelectTool(kPlacingTool);
        Refresh();
    } else {
        mWindow->Hide();
    }
}

void cTSWinProcNeighborhoodUCPSubPanelCANHObjects::LayOut()
{
    nhood_panel::ShowChild(mWindow.Get(), kControls, true);
    nhood_panel::ShowChild(mWindow.Get(), kGridPlace, true);
    if (GridWindow()) nhood_panel::ShowChild(GridWindow(), kGridContents, true);

    auto *const gridPlace = As<Window>(mWindow->GetChildWindowFromIDRecursive(kGridPlace));
    if (gridPlace && mFiller) {
        if (mControls) MoveToX(mFiller.Get(), mControls->GetRight());
        const int32_t left = mFiller->GetLeft();
        if (left < gridPlace->GetRight()) {
            mFiller->SetVisible(true);
            mFiller->SetWidth(gridPlace->GetRight() - left);
        } else {
            mFiller->Hide();
        }
    }
    if (Window *const grid = GridWindow()) MoveToX(grid, gridPlace->GetRight());
    if (mCatalog) mCatalog->Hide();
    FitWidth();
}

void cTSWinProcNeighborhoodUCPSubPanelCANHObjects::FitWidth()
{
    if (!mWindow || !mCatalog) return;
    if (mEndCap && mFiller) MoveToX(mEndCap.Get(), mFiller->IsVisible() ? mFiller->GetRight() : mFiller->GetLeft());
    const bool hasGrid = mCatalog->IsVisible();
    if (Window *const last = hasGrid ? GridWindow() : mEndCap.Get()) mWindow->SetWidth(last->GetRight());
    if (mEndCap) mEndCap->SetFlag(cGZWin::kFlagVisible, !hasGrid);
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcNeighborhoodUCPSubPanelCANHObjectsAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnCommand(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
bool __fastcall Adapters::OnButtonClick(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}
void __fastcall Adapters::Refresh(Self *self) { self->Self::Refresh(); }
void __fastcall Adapters::SetShown(Panel *face, void *, bool shown) { static_cast<Self *>(face)->Self::SetShown(shown); }
bool __fastcall Adapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<Self *>(face)->Self::DoMessage(message);
}
