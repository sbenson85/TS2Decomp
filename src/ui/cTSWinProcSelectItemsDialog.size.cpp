// cTSWinProcSelectItemsDialog (src/ui/cTSWinProcSelectItemsDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcSelectItemsDialog.h"

#include "app/AppInit.h"
#include "game/vtable.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cIGZWin.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "rz/MiscHelpersA.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZLanguageManager.h"
#include "rz/cRZLanguageUtility.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSProduct.h"
#include "ts/cTSSimulator.h"
#include "ui/DialogPrimitiveParameters.h"
#include "ui/GridThumbnails.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSWinProcObjectThumbnail.h"

#pragma comment(linker, "/alternatename:_cTSWinProcSelectItemsDialog_Constructor=??0cTSWinProcSelectItemsDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcSelectItemsDialog_Destructor=??1cTSWinProcSelectItemsDialog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSelectItemsDialog_vftable=??_7cTSWinProcSelectItemsDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSelectItemsDialog_grid_vftable=??_7cTSWinProcSelectItemsDialog@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSelectItemsDialog_msgtarget_vftable=??_7cTSWinProcSelectItemsDialog@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSelectItemsDialog_face_vftable=??_7cTSWinProcSelectItemsDialog@@6BcITSWinProcSelectItemsDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSelectItemsDialog_object_dialog_vftable=??_7cTSWinProcSelectItemsDialog@@6BcITSObjectDialog@@@")

namespace {

constexpr uint32_t kFlagEnabled = 2;     // the window's flag for SetFlag
constexpr uint32_t kBarIid = 0x8cb60e2d; // the stock fill bar's own interface: cITSWinProcFillBar's slots
constexpr int16_t kItemList = 0;         // of the list owner's object arrays

// The types of the dialog primitive (DialogPrimitiveParameters::mType) that sell the objects of a business.
constexpr uint8_t kFirstBusinessType = 0x2b;
constexpr uint8_t kLastBusinessType = 0x2d;

cITSObject *FindObject(int32_t id)
{
    cITSGlobals *const globals = TSGlobals();
    ifaces::GscObjectTable *const objects = globals ? globals->GetObjectTable() : nullptr;
    return objects ? static_cast<cITSObject *>(objects->FindObject(id)) : nullptr;
}

} // namespace

cITSWinProcSelectItemsDialog *__cdecl cTSWinProcSelectItemsDialog::Create() { return new cTSWinProcSelectItemsDialog; }

cTSWinProcSelectItemsDialog::cTSWinProcSelectItemsDialog() {}

cTSWinProcSelectItemsDialog::~cTSWinProcSelectItemsDialog() noexcept {}

bool cTSWinProcSelectItemsDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    switch (riid) {
    case cITSObjectDialog::kIID: *ppv = static_cast<cITSObjectDialog *>(this); break;
    case cITSWinProcSelectItemsDialog::kIid: *ppv = static_cast<cITSWinProcSelectItemsDialog *>(this); break;
    default: return cTSWinProcGrid::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

bool cTSWinProcSelectItemsDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    const bool attached = cTSWinProcGrid::OnGenMessage5(window, message);
    if (!mWindow) return attached;
    mWindow->GetChildInterfaceRecursive(kAcceptButton, cIGZWinBtn::kIID, mAcceptBtn.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kCancelButton, cIGZWinBtn::kIID, mCancelBtn.AsPPVoid());
    cRZAutoRefCount<cIGZWinGen> barHost;
    if (mWindow->GetChildInterfaceRecursive(kRemainingBar, cIGZWinGen::kIID, barHost.AsPPVoid())) {
        MakeRemainingBar(barHost.Get());
        ShowRemaining();
    }

    SetFlags(kFlagAllowHorizontalResizing | kFlagAllowVerticalResizing, false);
    mProperties.mProperties.clear();
    mProperties.LoadFromChild(As<cIGZWin>(mWindow.Get()), mWindow->GetID());
    SetFlags(kFlagRowMajor, mProperties.GetBool("kFillByRow"));
    mRows[0] = mProperties.GetNumber("kRowCount", false);
    mMaxCells[0] = mProperties.GetNumber("kMinItemCount", false);
    mThumbMarginX[0] = static_cast<int32_t>(mProperties.GetNumber("kItemMarginX", false));
    // ORIGINAL-BUG: the vertical margin is read from the horizontal one's property.
    mThumbMarginY[0] = static_cast<int32_t>(mProperties.GetNumber("kItemMarginX", false));
    return attached;
}

void cTSWinProcSelectItemsDialog::MakeRemainingBar(cIGZWinGen *host)
{
    if (!static_cast<uint8_t>(
            GZCOM()->GetClassObject(cITSWinProcFillBar::kClassId, kBarIid, mRemainingBar.AsPPVoid())))
        return;
    mRemainingBar->SetOrientation(0);
    mRemainingBar->SetMin(0);
    mRemainingBar->SetMax(mBarMaximum);
    mRemainingBar->SetLowerLimit(0);
    mRemainingBar->SetUpperLimit(mMaxPicked);
    mRemainingBar->SetEditable(false);
    mRemainingBar->SetHostWindow(mWindow.Get());
    host->SetWinProc(mRemainingBar->AsWinProc());
    mRemainingBar->SetValue(mMaxPicked, false, false);
    mRemainingBar->SetChanged(false);
}

bool cTSWinProcSelectItemsDialog::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mAcceptBtn = nullptr;
    mCancelBtn = nullptr;
    mRemainingBar = nullptr;
    if (mDescription) mDescription->GetPopup()->DestroyWindow();
    mDescription = nullptr;
    mPicked.clear();
    mThumbnails.clear();
    mProperties.mProperties.clear();
    return true;
}

bool cTSWinProcSelectItemsDialog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 != cTSWinProcObjectThumbnail::kCommandToggled) return cTSWinProcGrid::OnCommand(window, message);

    const auto id = static_cast<int32_t>(message->param2);
    bool releasesOthers = false;
    if (message->param3 == 1) {
        if (!mMultiSelect) {
            if (mSpendsFunds) {
                for (const int32_t other : mPicked) {
                    if (other != id) UpdateFunds(other, false);
                }
            }
            mPicked.clear();
            releasesOthers = true;
        }
        if (mRemainingBar && mPicked.size() >= static_cast<uint32_t>(mMaxPicked)) {
            releasesOthers = true; // one too many: its button goes up again
        } else {
            mPicked.insert(id);
            ShowDescription(id, true);
            if (mSpendsFunds) UpdateFunds(id, true);
        }
    } else if (mPicked.erase(id) != 0 && mSpendsFunds) {
        UpdateFunds(id, false);
    }

    SetAcceptEnabled(!mPicked.empty());
    if (mPicked.empty()) ShowDescription(id, false);
    if (releasesOthers) {
        for (const auto &entry : mThumbnails) {
            cITSWinProcObjectThumbnail *const thumbnail = entry.second;
            if (thumbnail && thumbnail->IsSelected() && !mPicked.contains(thumbnail->GetObjectId()))
                thumbnail->SetSelected(false);
        }
    }
    ShowRemaining();
    return true;
}

TSObjectWordArray *cTSWinProcSelectItemsDialog::GetItemIds() const
{
    return mListOwner ? mListOwner->GetCinematicTarget(kItemList) : nullptr;
}

uint32_t cTSWinProcSelectItemsDialog::GetItemCount()
{
    const TSObjectWordArray *const ids = GetItemIds();
    return ids ? static_cast<uint32_t>(ids->size()) : 0;
}

void cTSWinProcSelectItemsDialog::SetPage(uint32_t page)
{
    cTSWinProcGrid::SetPage(page);
    UpdateFunds(kNoObject, false);
}

bool cTSWinProcSelectItemsDialog::PopulateCell(GridCell *cell, uint32_t index)
{
    if (!cell->mWinProc || index >= GetItemCount()) return false;
    const auto thumbnail = ThumbnailIn<cITSWinProcObjectThumbnail>(*cell, cITSWinProcObjectThumbnail::kIid);
    if (!thumbnail) return false;
    thumbnail->SetIndex(index);
    thumbnail->SetObjectId((*GetItemIds())[index]);
    mThumbnails[thumbnail->GetObjectId()] = thumbnail.Get();
    thumbnail->SetSelected(mPicked.contains(thumbnail->GetObjectId()));
    return true;
}

bool cTSWinProcSelectItemsDialog::CreateCell(ifaces::cIGZWin *parent, GridCell *cell)
{
    const cRZAutoRefCount<cTSWinProcObjectThumbnail> thumbnail(new cTSWinProcObjectThumbnail);
    thumbnail->SetPriceOptions(mSpendsFunds, mBusinessPrices);
    return FillCell(cell, parent, kCellScript, thumbnail.Get());
}

bool cTSWinProcSelectItemsDialog::OnGridCommand(ifaces::cIGZWin *window, const WindowMessage *message)
{
    if (window && message->param2 == kAcceptButton) return AcceptChoice();
    if (window && message->param2 == kCancelButton) return CancelChoice();
    return cTSWinProcGrid::OnGridCommand(window, message);
}

bool cTSWinProcSelectItemsDialog::LoadDialog()
{
    if (mWindow) return false;
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    if (!LoadUIScript(mScriptInstance, nullptr, nullptr, controls.AsOut(), true)) return false;
    if (!controls) return false;
    controls->SetOwnsWindows(false);
    auto *const window = As<ifaces::cIGZWin>(controls->GetWindowAt(0));
    if (!window) return false;
    if (auto *const parent = static_cast<ifaces::cIGZWin *>(window->GetParent())) parent->RemoveChild(window);
    cRZAutoRefCount<cIGZWinGen> host;
    return window->QueryInterface(cIGZWinGen::kIID, host.AsPPVoid()) && host->SetWinProc(this);
}

bool cTSWinProcSelectItemsDialog::CanAfford(int32_t price) const
{
    // With one choice only, what is picked now is given back for the next.
    return price <= mFunds - (mMultiSelect ? mSpent : 0);
}

void cTSWinProcSelectItemsDialog::UpdateFunds(int32_t id, bool picked)
{
    if (id != kNoObject && mSpendsFunds) {
        if (cITSObject *const object = FindObject(id)) {
            const int32_t price = GetObjectPrice(object, mBusinessPrices);
            mSpent += picked ? price : -price;
        }
    }
    for (const auto &entry : mThumbnails) {
        cITSWinProcObjectThumbnail *const thumbnail = entry.second;
        cITSObject *const object = thumbnail ? FindObject(thumbnail->GetObjectId()) : nullptr;
        if (!object || thumbnail->IsSelected()) continue;
        thumbnail->SetEnabled(!mSpendsFunds || CanAfford(GetObjectPrice(object, mBusinessPrices)));
    }
}

void cTSWinProcSelectItemsDialog::ShowDescription(int32_t id, bool show)
{
    if (!show) {
        if (!mDescription) return;
        mDescription->GetPopup()->Hide();
        mDescription->GetPopup()->DestroyWindow();
        mDescription = nullptr;
        return;
    }
    if (!mDescription) {
        mDescription = new cTSWinProcProductDescriptionPopup(kDescriptionScript);
        if (!mDescription->GetPopup()->LoadWindow()) mDescription = nullptr;
    }
    if (!mDescription) return;
    cITSObject *const object = FindObject(id);
    if (!object || !object->GetObjectInfo()) return;
    cITSProduct *const product = FindCatalogProduct(object);
    if (!product) return;

    const bool isCommunityLot = As<cITSGameStateController>(TSGlobals()->GetGameStateController())->IsCommunityLot();
    const int32_t price = GetObjectPrice(object, mBusinessPrices);
    const int32_t *const area = mWindow->GetScreenAreaPtr();
    cITSWinProcPopup *const popup = mDescription->GetPopup();
    popup->SetAnchorPosition(area[0], area[1], static_cast<uint32_t>(area[2] - area[0]));
    popup->SetAvoidRect(area);
    popup->SetParentWindow(As<cIGZUnknown>(mWindow.Get()));
    mDescription->SetIsForCommunityLot(isCommunityLot);
    mDescription->SetProduct(product, !mSpendsFunds || CanAfford(price));
    mDescription->SetPrice(price);
    popup->Show();
}

bool cTSWinProcSelectItemsDialog::AcceptChoice()
{
    if (!mWindow) return false;
    if (TSObjectWordArray *const ids = GetItemIds()) {
        for (int16_t &id : *ids) {
            if (!mPicked.contains(id)) id = kNoObject;
        }
    }
    ServiceCallWithHeld(mWindow.Get(), 1);
    mState = kCommandA;
    return true;
}

bool cTSWinProcSelectItemsDialog::CancelChoice()
{
    if (!mWindow) return false;
    ServiceCallWithHeld(mWindow.Get(), 0);
    mState = kCommandB;
    return true;
}

void cTSWinProcSelectItemsDialog::SetAcceptEnabled(bool enabled)
{
    if (mAcceptBtn) mAcceptBtn->GetWindow()->SetFlag(kFlagEnabled, enabled);
}

void cTSWinProcSelectItemsDialog::ShowRemaining()
{
    if (!mTarget || !mRemainingBar) return;
    const int32_t remaining = mMaxPicked - static_cast<int32_t>(mPicked.size());
    if (auto *const text = static_cast<ifaces::cIGZWin *>(mWindow->GetChildWindowFromIDRecursive(kRemainingText))) {
        if (cIGZLanguageUtility *const language = appinit::LanguageManager()->GetLanguageUtility(0)) {
            cRZString number;
            language->FormatInteger(remaining, &number);
            text->SetCaption(&number);
        }
    }
    mRemainingBar->SetValue(remaining, true, false);
}

void cTSWinProcSelectItemsDialog::SetTarget(cTSObject *target)
{
    mState = kIdle;
    mTarget = As<cITSObject>(target);
}

cTSObject *cTSWinProcSelectItemsDialog::GetTarget() { return As<cTSObject>(mTarget); }

void cTSWinProcSelectItemsDialog::Bind(cITSObjectHandle *object, const void *parameters)
{
    mState = kIdle;
    mBusinessPrices = false;
    if (!mTarget || !object) return;
    cITSGlobals *const globals = TSGlobals();
    ifaces::GscObjectTable *const objects = globals ? globals->GetObjectTable() : nullptr;
    if (objects) mListOwner = static_cast<cITSObject *>(objects->FindObject(object->GetObjectId()));
    mSpendsFunds = mTarget->GetArgument(0) == 1;
    mMultiSelect = mTarget->GetArgument(1) == 1;
    mMaxPicked = mTarget->GetArgument(2);
    mBarMaximum = mTarget->GetArgument(3);

    const uint8_t type = static_cast<const DialogPrimitiveParameters *>(parameters)->mType;
    mBusinessPrices = type >= kFirstBusinessType && type <= kLastBusinessType;
    mScriptInstance = mBusinessPrices ? kBusinessScript : kScript;
}

// In the middle from left to right, with the window's upper quarter above the middle.
void cTSWinProcSelectItemsDialog::MoveIntoMainWindow(ifaces::cIGZWin *main)
{
    mWindow->MoveTo((main->GetWidth() - mWindow->GetWidth()) / 2, main->GetHeight() / 2 - mWindow->GetHeight() / 4);
}

bool cTSWinProcSelectItemsDialog::Show()
{
    LoadDialog();
    if (!mWindow || mShowing) {
        mShowing = false;
        return false;
    }
    ServiceQueryHolder windows{};
    windows.QueryWithIdsA();
    auto *const manager = static_cast<ifaces::cIGZWinMgr *>(windows.mObject);
    if (!manager) {
        mShowing = false;
        return false;
    }
    mShowing = true;
    mState = kOpen;
    if (void *const main = manager->GetMainWindow()) MoveIntoMainWindow(static_cast<ifaces::cIGZWin *>(main));

    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (toolbar) toolbar->PushPause();
    cITSGlobals *const globals = TSGlobals();
    auto *const simulator = globals ? static_cast<cITSSimulator *>(globals->GetSimulator()) : nullptr;
    mFunds = simulator ? simulator->GetFamilyFunds() : 0;
    UpdateLayout();
    SetAcceptEnabled(!mPicked.empty());
    mWindow->SetVisible(1);
    manager->DoModal(mWindow.Get());
    mWindow->Teardown();
    if (toolbar) toolbar->PopPause();
    mShowing = false;
    windows.ReleaseObject();
    return true;
}

void cTSWinProcSelectItemsDialog::Accept()
{
    CancelChoice();
    mState = kClosed;
}

void cTSWinProcSelectItemsDialog::MarkClosed() { mState = kClosed; }

cRZString &cTSWinProcSelectItemsDialog::GetName()
{
    static cRZString name;
    return name;
}

// ---- the hooks' adapters ---------------------------------------------------------------------------------------------

using Adapters = cTSWinProcSelectItemsDialogAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
cTSWinProcSelectItemsDialog *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcSelectItemsDialog::~cTSWinProcSelectItemsDialog(); // not through the table: its slot 5
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
uint32_t __fastcall Adapters::GetItemCount(Self *self) { return self->Self::GetItemCount(); }
void __fastcall Adapters::SetPage(Self *self, void *, uint32_t page) { self->Self::SetPage(page); }
bool __fastcall Adapters::PopulateCell(Self *self, void *, GridCell *cell, uint32_t index)
{
    return self->Self::PopulateCell(cell, index);
}
bool __fastcall Adapters::CreateCell(Self *self, void *, ifaces::cIGZWin *parent, GridCell *cell)
{
    return self->Self::CreateCell(parent, cell);
}
bool __fastcall Adapters::OnGridCommand(Self *self, void *, ifaces::cIGZWin *window, const WindowMessage *message)
{
    return self->Self::OnGridCommand(window, message);
}
bool __fastcall Adapters::LoadDialog(Self *self) { return self->Self::LoadDialog(); }
void __fastcall Adapters::UpdateFunds(Self *self, void *, int32_t id, bool picked) { self->Self::UpdateFunds(id, picked); }
void __fastcall Adapters::ShowDescription(Self *self, void *, int32_t id, bool show)
{
    self->Self::ShowDescription(id, show);
}
bool __fastcall Adapters::AcceptChoice(Self *self) { return self->Self::AcceptChoice(); }
bool __fastcall Adapters::CancelChoice(Self *self) { return self->Self::CancelChoice(); }
void __fastcall Adapters::SetAcceptEnabled(Self *self, void *, bool enabled) { self->Self::SetAcceptEnabled(enabled); }
void __fastcall Adapters::Bind(cITSObjectDialog *face, void *, cITSObjectHandle *object, const void *parameters)
{
    static_cast<Self *>(face)->Self::Bind(object, parameters);
}
bool __fastcall Adapters::Show(cITSObjectDialog *face) { return static_cast<Self *>(face)->Self::Show(); }
void __fastcall Adapters::Accept(cITSObjectDialog *face) { static_cast<Self *>(face)->Self::Accept(); }
cRZString *__fastcall Adapters::GetName(cITSObjectDialog *face) { return &static_cast<Self *>(face)->Self::GetName(); }
