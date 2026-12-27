// cTSWinProcProductCustomizationDialog (src/ui/cTSWinProcProductCustomizationDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcProductCustomizationDialog.h"

#include "cas/cTSMaterialCatalog.h"
#include "gz/cGZWin.h" // SetChildFlagNotify
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "rz/MiscHelpersA.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/TopCallersA.h"
#include "rz/cRZString.h"
#include "sg/DesignMode.h"
#include "ts/DataTableValue.h"
#include "ts/cITSDataTables.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObjectSelector.h"
#include "ui/NeighborhoodPreviewParts.h"
#include "ui/ScriptDialogParts.h"
#include "ui/VacationDialogParts.h"
#include "ui/WindowCollector.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSMainToolbar.h"

#include <bit>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcProductCustomizationDialog_vftable=??_7cTSWinProcProductCustomizationDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcProductCustomizationDialog_face_vftable=??_7cTSWinProcProductCustomizationDialog@@6BcITSWinProcProductCustomizationDialog@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcProductCustomizationDialog_Constructor=??0cTSWinProcProductCustomizationDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcProductCustomizationDialog_Destructor=??1cTSWinProcProductCustomizationDialog@@UAE@XZ")

namespace {

constexpr uint32_t kTimerWindowFlag = 0x2000;        // cGZWin::kFlagTimerWindow

constexpr uint32_t kMsgKeyEvent = 0x1a; // param3 a KeyEvent
struct KeyEvent {
    static constexpr uint32_t kDown = 5;
    uint32_t mType;
    uint32_t mKey;
    uint32_t mModifiers;
};

// The object's data table that holds what the player wrote about it.
constexpr int32_t kSalesInfoTable = 1;
constexpr const char kSalesInfoTableName[] = "Sales Info";
constexpr int32_t kSalesInfoName = 3;
constexpr int32_t kSalesInfoDescription = 4;

// What SetPhaseState gets once an object's materials have changed (as from cTSObject::CopyMaterialOverridesFrom).
constexpr uint32_t kMaterialsChanged = 1;

ifaces::cIGZWinMgr *WindowManager() { return static_cast<ifaces::cIGZWinMgr *>(GetCachedServiceObjectD()); }

cITSMaterialCatalog *MaterialService()
{
    return CachedService<cITSMaterialCatalog, ts2_rva_10faf7c, cTSMaterialCatalog::kServiceId, cTSMaterialCatalog::kIid>();
}

void SelectAll(cIGZWinTextEdit *edit) { edit->SetSelection(0, edit->GetTextLength()); }

void SetSalesInfo(cITSDataTables *tables, int32_t entry, cIGZWinTextEdit *edit)
{
    cRZString text;
    edit->GetText(text);
    tables->SetValue(kSalesInfoTable, DataTableValue(entry), DataTableValue(text.ToChar()));
}

cITSModelMaterialEntry *SelectedIn(cITSWinProcMaterialCatalog *catalog)
{
    if (!catalog || !catalog->GetWindow() || !catalog->GetWindow()->IsVisible()) return nullptr;
    return catalog->GetSelectedMaterial();
}

} // namespace

cITSWinProcProductCustomizationDialog *__cdecl cTSWinProcProductCustomizationDialog::Create()
{
    return new cTSWinProcProductCustomizationDialog;
}

cTSWinProcProductCustomizationDialog::cTSWinProcProductCustomizationDialog() {}

cTSWinProcProductCustomizationDialog::~cTSWinProcProductCustomizationDialog() noexcept {}

bool cTSWinProcProductCustomizationDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSObjectDialog::kIID && riid != cITSWinProcProductCustomizationDialog::kIid)
        return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcProductCustomizationDialog *>(this);
    AddRef();
    return true;
}

// ---- the script's side -----------------------------------------------------------------------------------------------

void cTSWinProcProductCustomizationDialog::SetTarget(cTSObject *target)
{
    mState = kIdle;
    mTarget = target;
}

void cTSWinProcProductCustomizationDialog::Bind(cITSObjectHandle *object, const void *)
{
    if (!mTarget || !object) return;
    cITSGlobals *const globals = TSGlobals();
    if (ifaces::GscObjectTable *const objects = globals ? globals->GetObjectTable() : nullptr)
        mObject = As<cTSObject>(objects->FindObject(object->GetObjectId()));
}

cRZString &cTSWinProcProductCustomizationDialog::GetName()
{
    static cRZString name;
    return name;
}

bool cTSWinProcProductCustomizationDialog::Show()
{
    if (!mShowing) {
        if (!mWindow) LoadWindow();
        const nhood_preview::WindowManagerRef manager;
        if (mWindow && manager) {
            mShowing = true;
            mState = kOpen;
            vacation_ui::CenterInMainWindow(manager.Get(), mWindow.Get());
            auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
            if (toolbar) toolbar->PushPause();
            mWindow->SetVisible(true);
            manager->DoModal(mWindow.Get());
            mWindow->Teardown();
            if (toolbar) toolbar->PopPause();
            mShowing = false;
            return true;
        }
    }
    mShowing = false;
    return false;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcProductCustomizationDialog::LoadWindow()
{
    return mWindow || script_dialog::LoadWindow(kScriptId, this);
}

bool cTSWinProcProductCustomizationDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow || !mObject) return false;
    mWindow->SetFlag(kTimerWindowFlag, 1);
    mFirstCatalog = new cTSWinProcMaterialCatalog;
    mSecondCatalog = new cTSWinProcMaterialCatalog;
    FillTexts();
    SetWindowEnabled(mWindow.Get(), kAcceptButton, false);
    mComplete = true;

    bool hasFirst = false;
    bool hasSecond = false;
    ListMaterials(hasFirst, hasSecond);
    ShowPanel(hasFirst && hasSecond);
    SelectOriginalMaterials();
    SetChildFlagNotify(mWindow.Get(), kNoMaterialsText, !hasFirst && !hasSecond, 0);
    return true;
}

bool cTSWinProcProductCustomizationDialog::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mPanel = nullptr;
    mNameEdit = nullptr;
    mDescriptionEdit = nullptr;
    return true;
}

void cTSWinProcProductCustomizationDialog::FillTexts()
{
    mWindow->GetChildInterfaceRecursive(kNameEdit, cIGZWinTextEdit::kIID, mNameEdit.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kDescriptionEdit, cIGZWinTextEdit::kIID, mDescriptionEdit.AsPPVoid());
    if (mNameEdit) {
        cRZString name;
        mObject->GetNameInto(&name, false);
        mNameEdit->SetText(&name, false);
    }
    if (mDescriptionEdit) {
        cRZString description;
        mObject->GetDescriptionInto(&description, false);
        mDescriptionEdit->SetText(&description, false);
    }
}

// Lists the materials for the two parts of the object that can have others. The materials of the second go to the first
// catalogue when there are none for the first.
void cTSWinProcProductCustomizationDialog::ListMaterials(bool &hasFirst, bool &hasSecond)
{
    cITSObjectSelector *const definition = mObject->GetObjectInfo();
    if (!definition || !definition->GetMaster() || !MaterialService()) return;
    cITSObject *const object = mObject.Get();
    cRZString first, firstModel, second, secondModel;
    DesignMode::GetPortalDesignModeNames(object, &first, &firstModel, &second, &secondModel);
    hasFirst = mFirstCatalog->SetObject(object, &firstModel, &first);
    if (hasFirst) {
        hasSecond = mSecondCatalog->SetObject(object, &secondModel, &second);
    } else {
        hasFirst = mFirstCatalog->SetObject(object, &secondModel, &second);
    }
}

void cTSWinProcProductCustomizationDialog::ShowPanel(bool forTwo)
{
    auto *const one = As<ifaces::cIGZWin>(mWindow->GetChildWindowFromID(kPanelForOne));
    auto *const two = As<ifaces::cIGZWin>(mWindow->GetChildWindowFromID(kPanelForTwo));
    mPanel = forTwo ? two : one;
    for (ifaces::cIGZWin *const panel : {one, two}) {
        if (!panel) continue;
        if (panel == mPanel.Get()) {
            panel->SetVisible(true);
        } else {
            panel->Hide();
        }
    }
    if (!mPanel) return;
    mWindow->SetSize(mPanel->GetWidth(), mPanel->GetHeight());
    AttachCatalog(kFirstMaterials, mFirstCatalog.Get());
    AttachCatalog(kSecondMaterials, mSecondCatalog.Get());
}

void cTSWinProcProductCustomizationDialog::AttachCatalog(uint32_t hostId, cITSWinProcMaterialCatalog *catalog)
{
    cRZAutoRefCount<cIGZWinGen> host;
    if (!mPanel->GetChildInterface(hostId, cIGZWinGen::kIID, host.AsPPVoid())) return;
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (catalog->QueryInterface(cIGZWinProc::kIid, procedure.AsPPVoid())) host->SetWinProc(procedure.Get());
    cRZAutoRefCount<cITSWinProcGrid> grid;
    if (catalog->QueryInterface(cITSWinProcGrid::kIID, grid.AsPPVoid())) grid->UpdateLayout();
}

// Keeps the materials the object has now, and selects them in the catalogues that have no selection yet.
void cTSWinProcProductCustomizationDialog::SelectOriginalMaterials()
{
    mOriginalMaterials.clear();
    for (uint32_t i = 0; i < mObject->GetMaterialOverrideCount(); ++i) {
        cITSModelMaterialEntry *const material = mObject->GetMaterialOverrideAt(i);
        if (!material) continue;
        if (mPanel) {
            for (cITSWinProcMaterialCatalog *const catalog : {mFirstCatalog.Get(), mSecondCatalog.Get()}) {
                if (catalog->IsVisible() && !catalog->GetSelectedMaterial() && catalog->SelectMaterial(material))
                    SetWindowEnabled(mPanel.Get(), kAcceptButton, true);
            }
        }
        mOriginalMaterials.emplace_back(material);
    }
}

bool cTSWinProcProductCustomizationDialog::OnTick(ifaces::cIGZWin *)
{
    if (!mWindow || !mWindow->IsVisible() || !mDragging) return true;
    ifaces::cIGZWinMgr *const manager = WindowManager();
    if (!manager) return true;
    int32_t x = 0;
    int32_t y = 0;
    manager->GetCursorPos(&x, &y);
    x -= mDragOffsetX;
    y -= mDragOffsetY;
    if (x == mWindow->GetLeft() && y == mWindow->GetTop()) return true;

    mWindow->MoveTo(x, y);
    auto *const main = As<ifaces::cIGZWin>(manager->GetMainWindow());
    if (!main) return true;
    if (mWindow->GetLeft() < 0) {
        mWindow->MoveTo(main->GetLeft(), mWindow->GetTop());
    } else if (mWindow->GetRight() > main->GetRight()) {
        mWindow->MoveTo(main->GetRight() - mWindow->GetWidth(), mWindow->GetTop());
    }
    if (mWindow->GetTop() < 0) {
        mWindow->MoveTo(mWindow->GetLeft(), main->GetTop());
    } else if (mWindow->GetBottom() > main->GetBottom()) {
        mWindow->MoveTo(mWindow->GetLeft(), main->GetBottom() - mWindow->GetHeight());
    }
    return true;
}

// ---- the player's side -----------------------------------------------------------------------------------------------

bool cTSWinProcProductCustomizationDialog::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    switch (message->id) {
    case WindowMessage::kFocusGained:
        if (mNameEdit && window == mWindow.Get()) {
            WindowManager()->SetFocus(mNameEdit->GetWindow());
            SelectAll(mNameEdit.Get());
            return true;
        }
        [[fallthrough]]; // ORIGINAL-BUG: 0x6eaf99 takes the window that had the focus for a material; it never is one
    case cTSWinProcMaterialCatalog::kMsgMaterialRemoved:
        ForgetMaterial(std::bit_cast<cIGZUnknown *>(message->param1));
        return true;
    case kMsgKeyEvent: {
        const auto *const key = std::bit_cast<const KeyEvent *>(message->param3);
        const bool isTab = key && key->mType == KeyEvent::kDown && key->mKey == nhood_preview::kKeyTab &&
                           key->mModifiers == 0;
        if (isTab && FocusNextEdit()) return true;
        break;
    }
    default: break;
    }
    return cRZWinProc4::DoWinProcMessage(window, message);
}

// The player has deleted a custom material: one the object had cannot be put back.
void cTSWinProcProductCustomizationDialog::ForgetMaterial(cIGZUnknown *material)
{
    cRZAutoRefCount<cITSModelMaterialEntry> removed;
    if (!material || !material->QueryInterface(cITSModelMaterialEntry::kIid, removed.AsPPVoid())) return;
    const size_t count = std::erase_if(
        mOriginalMaterials, [&removed](const auto &original) { return removed->MatchesMaterial(original.Get()); });
    if (count != 0) mComplete = false;
}

// The windows of a script are in the reverse of the order the player goes through them, so the next one is the one before.
bool cTSWinProcProductCustomizationDialog::FocusNextEdit()
{
    ifaces::cIGZWinMgr *const manager = WindowManager();
    WindowCollector edits;
    edits.mIid = cIGZWinTextEdit::kIID;
    edits.mWanted = As<ifaces::cIGZWin>(manager->GetFocus());
    if (mWindow) edits.CollectBelow(mWindow.Get());
    if (edits.mWantedIndex < 0) return false;
    ifaces::cIGZWin *const next = edits.mWantedIndex == 0 ? edits.mFound.back() : edits.mFound[edits.mWantedIndex - 1];
    manager->SetFocus(next);
    cRZAutoRefCount<cIGZWinTextEdit> edit;
    if (next->QueryInterface(cIGZWinTextEdit::kIID, edit.AsPPVoid())) SelectAll(edit.Get());
    return true;
}

bool cTSWinProcProductCustomizationDialog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 == nhood_preview::kCommandButtonClick) return OnButtonClick(window, message);
    if (message->param1 != cTSWinProcMaterialCatalog::kCommandSelectionChanged) return false;
    SetWindowEnabled(window, kAcceptButton, true);
    ApplyMaterials();
    return true;
}

bool cTSWinProcProductCustomizationDialog::OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!window) return false;
    switch (static_cast<uint32_t>(message->param2)) {
    case kAcceptButton:
        Commit();
        mState = kCommandA;
        ServiceCallWithHeld(mWindow.Get(), mComplete);
        return true;
    case kCancelButton:
        RestoreMaterials();
        mState = kCommandB;
        ServiceCallWithHeld(mWindow.Get(), 0);
        return true;
    default: return false;
    }
}

cITSModelMaterialEntry *cTSWinProcProductCustomizationDialog::GetFirstMaterial() { return SelectedIn(mFirstCatalog.Get()); }

cITSModelMaterialEntry *cTSWinProcProductCustomizationDialog::GetSecondMaterial()
{
    return SelectedIn(mSecondCatalog.Get());
}

void cTSWinProcProductCustomizationDialog::ApplyMaterials()
{
    if (!mObject) return;
    mObject->ApplyMaterialOverride(GetFirstMaterial());
    mObject->ApplyMaterialOverride(GetSecondMaterial());
    mObject->SetPhaseState(kMaterialsChanged);
}

void cTSWinProcProductCustomizationDialog::RestoreMaterials()
{
    if (!mObject) return;
    for (const auto &material : mOriginalMaterials) mObject->ApplyMaterialOverride(material.Get());
    mObject->SetPhaseState(kMaterialsChanged);
}

void cTSWinProcProductCustomizationDialog::Commit()
{
    if (!mObject) return;
    ApplyMaterials();
    const cRZAutoRefCount<cITSDataTables> tables(mObject->GetDataTables());
    if (!tables->HasTable(kSalesInfoTable)) {
        cRZString name(kSalesInfoTableName);
        tables->AddTable(kSalesInfoTable, &name);
    }
    if (mNameEdit) SetSalesInfo(tables.Get(), kSalesInfoName, mNameEdit.Get());
    if (mDescriptionEdit) SetSalesInfo(tables.Get(), kSalesInfoDescription, mDescriptionEdit.Get());
}
