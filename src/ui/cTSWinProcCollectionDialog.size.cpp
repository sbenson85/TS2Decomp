// cTSWinProcCollectionDialog (src/ui/cTSWinProcCollectionDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcCollectionDialog.h"

#include "cas/CollectionNames.h"
#include "cas/cTSBinInfo.h"
#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessageTarget.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h"  // GetCachedServiceObjectD
#include "rz/MiscHelpersA.h"  // ServiceCallWithHeld
#include "rz/StaticGetters.h" // GZCOM
#include "rz/TopCallersA.h"   // SetWindowEnabled
#include "rz/cRZIniFile.h"    // TrimBoth
#include "rz/cRZString.h"
#include "ui/CollectionDialogParts.h"
#include "ui/GridThumbnails.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSWinProcIconThumbnail.h"
#include "ui/cTSWinProcRequiredText.h"

#pragma comment(linker, "/alternatename:_cTSWinProcCollectionDialog_Constructor=??0cTSWinProcCollectionDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCollectionDialog_vftable=??_7cTSWinProcCollectionDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCollectionDialog_grid_vftable=??_7cTSWinProcCollectionDialog@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCollectionDialog_msgtarget_vftable=??_7cTSWinProcCollectionDialog@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCollectionDialog_face_vftable=??_7cTSWinProcCollectionDialog@@6B@")

using nTSCASCore::kBinCollection;
using nTSCASCore::kBinCommunityLotCollection;

namespace {

constexpr uint32_t kCentered = 0x100; // cIGZWin::PlaceRelativeTo

} // namespace

cTSWinProcCollectionDialog::cTSWinProcCollectionDialog() {}

cTSWinProcCollectionDialog::~cTSWinProcCollectionDialog() noexcept {}

bool cTSWinProcCollectionDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcCollectionDialog::kIid) return cTSWinProcGrid::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcCollectionDialog *>(this);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcCollectionDialog::LoadWindow(cIGZScriptableControlSet **controls, bool forLots)
{
    return collection_dialogs::LoadDialogWindow(forLots ? kLotsScript : kObjectsScript, this, controls);
}

bool cTSWinProcCollectionDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcGrid::OnGenMessage5(window, message)) return false;
    for (int32_t &margin : mThumbMarginX) margin = 2;
    for (int32_t &margin : mThumbMarginY) margin = 2;
    for (uint32_t &cells : mMaxCells) cells = 10;
    for (uint32_t &rows : mRows) rows = 2;
    SetFlags(kFlagAllowHorizontalResizing | kFlagAllowVerticalResizing, false);

    cRZAutoRefCount<cIGZWinGen> host;
    // GetClassObject answers in one byte.
    if (mWindow->GetChildInterface(kNameField, cIGZWinGen::kIID, host.AsPPVoid()) &&
        static_cast<uint8_t>(GZCOM()->GetClassObject(cTSWinProcRequiredText::kClassId, cITSWinProcRequiredText::kIid,
                                                     mNameText.AsPPVoid())) &&
        host->SetWinProc(static_cast<cIGZWinProc *>(mNameText->AsWinProc())))
        mNameText->SetTarget(As<cIGZMessageTarget>(mWindow.Get()));
    mWindow->GetChildInterface(kResidentialButton, cIGZWinBtn::kIID, mResidentialType.AsPPVoid());
    mWindow->GetChildInterface(kCommunityButton, cIGZWinBtn::kIID, mCommunityType.AsPPVoid());
    return true;
}

bool cTSWinProcCollectionDialog::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mNameText = nullptr;
    return cTSWinProcGrid::OnGenMessage6(window, message);
}

bool cTSWinProcCollectionDialog::Run()
{
    bool accepted = false;
    if (mWindow && !mIsRunning) {
        collection_dialogs::ShowPartForPanelMode(mWindow.Get());
        if (auto *const windows = As<ifaces::cIGZWinMgr>(GetCachedServiceObjectD())) {
            mIsRunning = true;
            mWindow->PlaceRelativeTo(windows->GetMainWindow(), kCentered, 0, 0);
            ListIcons();
            accepted = windows->DoModal(mWindow.Get()) != 0;
        }
    }
    mIsRunning = false;
    return accepted;
}

bool cTSWinProcCollectionDialog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    switch (static_cast<uint32_t>(message->param1)) {
    case cTSWinProcIconThumbnail::kCommandPicked:
        SelectIcon(static_cast<uint32_t>(message->param2));
        UpdateAcceptButton();
        return true;
    case cITSWinProcRequiredText::kCommandTextChanged:
        UpdateAcceptButton();
        return true;
    default:
        return cTSWinProcGrid::OnCommand(window, message);
    }
}

bool cTSWinProcCollectionDialog::OnGridCommand(ifaces::cIGZWin *window, const WindowMessage *message)
{
    if (!window) return cTSWinProcGrid::OnGridCommand(window, message);
    switch (message->param2) {
    case collection_dialogs::kCancelButton:
        ServiceCallWithHeld(window, false);
        return true;
    case collection_dialogs::kAcceptButton:
        ServiceCallWithHeld(window, UpdateAcceptButton());
        return true;
    case kResidentialButton:
        OnTypeButton(mResidentialType.Get(), mCommunityType.Get(), kBinCollection);
        return true;
    case kCommunityButton:
        OnTypeButton(mCommunityType.Get(), mResidentialType.Get(), kBinCommunityLotCollection);
        return true;
    default:
        return cTSWinProcGrid::OnGridCommand(window, message);
    }
}

// Whether the name and the picture are there; a collection that is changed keeps its picture when none is picked.
bool cTSWinProcCollectionDialog::UpdateAcceptButton()
{
    cRZString name;
    if (GetName(&name)) rzini::TrimBoth(name);
    const bool canAccept = !name.IsEmpty() && (mChangesCollection || mSelectedIcon != kNoIcon);
    SetWindowEnabled(mWindow.Get(), collection_dialogs::kAcceptButton, canAccept);
    return canAccept;
}

// ---- the collection --------------------------------------------------------------------------------------------------

void cTSWinProcCollectionDialog::SetCollection(nTSCASCore::cITSBinInfo *collection)
{
    if (!collection) return;
    mCollectionIcon = collection->GetIconKey();
    if (mNameText) {
        cRZString name;
        if (nTSCASCore::GetCollectionName(collection, &name)) mNameText->SetText(&name);
    }
    SetTypeMask(collection->GetTypeMask());
    mChangesCollection = true;
}

bool cTSWinProcCollectionDialog::GetName(cIGZString *name)
{
    if (!mNameText || !mNameText->HasText()) return false;
    mNameText->GetText(name);
    return true;
}

void cTSWinProcCollectionDialog::SetTypeMask(uint32_t types)
{
    mTypeMask = types;
    if (mResidentialType) mResidentialType->SetOnState((types & kBinCollection) != 0);
    if (mCommunityType) mCommunityType->SetOnState((types & kBinCommunityLotCollection) != 0);
}

// A collection of lots is for one kind of lot at least: when neither button is on any more, the other one goes on.
void cTSWinProcCollectionDialog::OnTypeButton(cIGZWinBtn *clicked, cIGZWinBtn *other, uint32_t type)
{
    const bool isOn = clicked->IsChecked();
    if (!isOn && !other->IsChecked()) other->SetOnState(true);
    if (isOn) mTypeMask |= type;
    else mTypeMask &= ~type;
}

// ---- the pictures ----------------------------------------------------------------------------------------------------

void cTSWinProcCollectionDialog::ListIcons()
{
    mIconCount = 0;
    mSelectedIcon = kNoIcon;
    UpdateAcceptButton();
    cITSUICollectionsSupport *const collections = collection_dialogs::CollectionsSupport();
    if (collections && collections->InitCollections()) mIconCount = collections->GetCollectionKeyCount();
    UpdateLayout();
    if (mNameText && !mNameText->HasText()) {
        mNameText->ShowHint();
        mNameText->TakeFocus();
    }
}

void cTSWinProcCollectionDialog::SelectIcon(uint32_t index)
{
    mSelectedIcon = index < mIconCount ? index : kNoIcon;
    for (uint32_t i = 0; i < mVisibleCellCount; ++i) {
        if (const auto icon = ThumbnailIn<cITSWinProcIconThumbnail>(mCells[i], cITSWinProcIconThumbnail::kIid))
            icon->SetSelected(icon->GetIconIndex() == mSelectedIcon);
    }
}

bool cTSWinProcCollectionDialog::GetIconKey(cGZPersistResourceKey *key)
{
    if (mSelectedIcon == kNoIcon) return false;
    cITSUICollectionsSupport *const collections = collection_dialogs::CollectionsSupport();
    return collections && collections->GetCollectionKeyAt(mSelectedIcon, key);
}

bool cTSWinProcCollectionDialog::PopulateCell(GridCell *cell, uint32_t index)
{
    if (index >= mIconCount) return false;
    const auto icon = ThumbnailIn<cITSWinProcIconThumbnail>(*cell, cITSWinProcIconThumbnail::kIid);
    if (!icon) return false;
    icon->SetIconIndex(index);
    icon->SetSelected(mSelectedIcon == index);
    return true;
}

bool cTSWinProcCollectionDialog::CreateCell(ifaces::cIGZWin *parent, GridCell *cell)
{
    return FillCell(cell, parent, kThumbnailScript, new cTSWinProcIconThumbnail);
}
