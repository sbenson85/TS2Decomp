// cTSWinProcProductCustomizationLiteDialog (src/ui/cTSWinProcProductCustomizationLiteDialog.h).
// Built /O1 as the game's (slot bodies hooked to it).
#include "ui/cTSWinProcProductCustomizationLiteDialog.h"

#include "gz/LoadUIScript.h"
#include "gz/cGZLegacyControl.h" // cIGZWinProcHost
#include "gz/cGZScriptableControlSet.h"
#include "gz/cIGZWinText.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cTSBehavior.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeStackElem.h"
#include "misc/UtilitiesC.h"
#include "rz/MiscHelpersA.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZIniFile.h"
#include "ts/DataTableValue.h"
#include "ts/cITSDataTables.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSString.h"
#include "ui/DialogPrimitiveParameters.h"
#include "ui/WindowCollector.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSWinProcPlaceLotDialog.h" // IsValidNonEmptyName

#include <new>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcProductCustomizationLiteDialog_vftable=??_7cTSWinProcProductCustomizationLiteDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcProductCustomizationLiteDialog_face_vftable=??_7cTSWinProcProductCustomizationLiteDialog@@6BcITSWinProcProductCustomizationLiteDialog@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcProductCustomizationLiteDialog_Constructor=??0cTSWinProcProductCustomizationLiteDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcProductCustomizationLiteDialog_Destructor=??1cTSWinProcProductCustomizationLiteDialog@@UAE@XZ")

namespace {

constexpr uint16_t kDialogStringTable = 0x12d;

// The object's data table that holds what the player wrote about it, and the entries this dialog sets there.
constexpr int32_t kSalesInfoTable = 1;
constexpr const char kSalesInfoTableName[] = "Sales Info";
constexpr int32_t kSalesInfoName = 3;
constexpr int32_t kSalesInfoDescription = 4;

// Raw key payload passed in WindowMessage::param3 for kMsgKeyEvent (0x1a).
struct RawKeyPayload {
    uint32_t mEventType;
    uint32_t mKey;
    uint32_t mModifiers;
};

bool ValidateTrimmedName(cIGZWinTextEdit *edit)
{
    if (edit == nullptr) return true;
    auto *win = static_cast<ifaces::cIGZWin *>(edit->GetWindow());
    const auto *caption = static_cast<const cIGZString *>(win->GetCaption());
    cRZString trimmed(*caption);
    rzini::TrimBoth(trimmed);
    return IsValidNonEmptyName(&trimmed);
}

void SetSalesInfo(cITSDataTables *tables, int32_t entry, const cRZString &text)
{
    DataTableValue key;
    DataTableValue value;
    key.SetInt(entry);
    value.SetString(text.ToChar());
    tables->SetValue(kSalesInfoTable, key, value);
}

void AssignTableString(cRZString &dst, uint16_t table, uint32_t entry, uint32_t group)
{
    cTSString temp;
    temp.Construct(table, static_cast<uint16_t>(entry), group, cTSString::kStringTableType);
    dst.Copy(*temp.AsInterface());
    temp.Destruct();
}

} // namespace

cTSWinProcProductCustomizationLiteDialog::cTSWinProcProductCustomizationLiteDialog() = default;

cTSWinProcProductCustomizationLiteDialog::~cTSWinProcProductCustomizationLiteDialog() noexcept = default;

cITSWinProcProductCustomizationLiteDialog *__cdecl cTSWinProcProductCustomizationLiteDialog::Create()
{
    auto *obj = new (std::nothrow) cTSWinProcProductCustomizationLiteDialog();
    return obj != nullptr ? static_cast<cITSWinProcProductCustomizationLiteDialog *>(obj) : nullptr;
}

bool cTSWinProcProductCustomizationLiteDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSObjectDialog::kIID || riid == cITSWinProcProductCustomizationLiteDialog::kIID) {
        *ppv = static_cast<cITSWinProcProductCustomizationLiteDialog *>(this);
        AddRef();
        return true;
    }
    return cRZWinProc4::QueryInterface(riid, ppv);
}

bool cTSWinProcProductCustomizationLiteDialog::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id == kMsgFocusGain) {
        if (mNameEdit.Get() != nullptr && window == mWindow.Get()) {
            auto *winMgr = static_cast<ifaces::cIGZWinMgr *>(GetCachedServiceObjectD());
            winMgr->SetFocus(static_cast<ifaces::cIGZWin *>(mNameEdit->GetWindow()));
            mNameEdit->SetSelection(0, mNameEdit->GetTextLength());
            return true;
        }
        bool valid = ValidateTrimmedName(mNameEdit.Get());
        if (mWindow->GetChildWindowFromIDRecursive(kControlOkButton) != nullptr) {
            static_cast<ifaces::cIGZWin *>(mWindow->GetChildWindowFromIDRecursive(kControlOkButton))
                ->SetFlag(kWinFlagEnabled, valid ? 1u : 0u);
        }
        return true;
    }
    if (message->id == kMsgEditTextChanged) {
        bool valid = ValidateTrimmedName(mNameEdit.Get());
        if (mWindow->GetChildWindowFromIDRecursive(kControlOkButton) != nullptr) {
            static_cast<ifaces::cIGZWin *>(mWindow->GetChildWindowFromIDRecursive(kControlOkButton))
                ->SetFlag(kWinFlagEnabled, valid ? 1u : 0u);
        }
        return true;
    }
    if (message->id == kMsgKeyEvent) {
        const auto *key = reinterpret_cast<const RawKeyPayload *>(message->param3);
        if (key != nullptr && key->mEventType == kKeyEventDown && key->mKey == kKeyTab && key->mModifiers == 0) {
            auto *winMgr = static_cast<ifaces::cIGZWinMgr *>(GetCachedServiceObjectD());
            WindowCollector edits;
            edits.mIid = cIGZWinTextEdit::kIID;
            edits.mWanted = static_cast<ifaces::cIGZWin *>(winMgr->GetFocus());
            if (mWindow.Get() != nullptr) edits.CollectBelow(mWindow.Get());
            if (edits.mWantedIndex >= 0) {
                size_t idx = edits.mWantedIndex == 0 ? edits.mFound.size() : static_cast<size_t>(edits.mWantedIndex);
                ifaces::cIGZWin *prev = edits.mFound[idx - 1];
                winMgr->SetFocus(prev);
                cRZAutoRefCount<cIGZWinTextEdit> edit;
                if (prev->QueryInterface(cIGZWinTextEdit::kIID, edit.AsPPVoid())) {
                    edit->SetSelection(0, edit->GetTextLength());
                }
                return true;
            }
        }
    }
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcProductCustomizationLiteDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    if (mWindow.Get() == nullptr || mTargetObject.Get() == nullptr) return false;
    mWindow->SetFlag(kWinFlagCenter, 1);

    mWindow->GetChildInterfaceRecursive(kControlNameEdit, cIGZWinTextEdit::kIID, mNameEdit.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kControlDescEdit, cIGZWinTextEdit::kIID, mDescEdit.AsPPVoid());

    if (mNameEdit.Get() != nullptr) {
        cRZString title;
        if (mTargetObject.Get() != nullptr) {
            mTargetObject->GetNameInto(&title, 0);
        }
        mNameEdit->SetText(&title, false);
    }
    if (mDescEdit.Get() != nullptr) {
        cRZString desc;
        if (mTargetObject.Get() != nullptr) {
            mTargetObject->GetDescriptionInto(&desc, false);
        }
        mDescEdit->SetText(&desc, false);
    }

    mReady = true;
    mTargetObject->ObjectKind(); // asked for, as in the original (0x71ad51), but nothing uses the answer

    auto *inactiveTab = static_cast<ifaces::cIGZWin *>(mWindow->GetChildWindowFromID(kControlTabInactive));
    auto *activeTab = static_cast<ifaces::cIGZWin *>(mWindow->GetChildWindowFromID(kControlTabActive));
    mActiveTabButton = activeTab;
    if (activeTab != nullptr) activeTab->SetVisible(1);
    if (inactiveTab != nullptr) inactiveTab->Hide();
    if (mActiveTabButton.Get() != nullptr) {
        mWindow->SetSize(mActiveTabButton->GetWidth(), mActiveTabButton->GetHeight());
    }

    if (!mTitle.IsEmpty()) {
        mWindow->GetChildInterface(kControlTitleLabel, cIGZWinText::kIID, mLabel.AsPPVoid());
        mLabel->SetCaption(&mTitle);
    }
    return true;
}

bool cTSWinProcProductCustomizationLiteDialog::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mActiveTabButton = nullptr;
    mNameEdit = nullptr;
    mDescEdit = nullptr;
    return true;
}

bool cTSWinProcProductCustomizationLiteDialog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 != kCommandButtonClick) return false;
    if (window == nullptr) return false;
    uint32_t closeFlag = 0;
    if (message->param2 == kControlOkButton) {
        CommitCustomization();
        mState = kCommandA;
        closeFlag = mReady ? 1u : 0u;
    } else if (message->param2 == kControlCancelButton) {
        mState = kCommandB;
        closeFlag = 0;
    } else {
        return false;
    }
    ServiceCallWithHeld(mWindow.Get(), closeFlag);
    return true;
}

void cTSWinProcProductCustomizationLiteDialog::CommitCustomization()
{
    if (mTargetObject.Get() == nullptr) return;
    cRZAutoRefCount<cITSDataTables> tables(static_cast<cITSDataTables *>(mTargetObject->GetDataTables()));
    if (!tables->HasTable(kSalesInfoTable)) {
        cRZString tableName(kSalesInfoTableName);
        tables->AddTable(kSalesInfoTable, &tableName);
    }

    if (mNameEdit.Get() != nullptr) {
        cRZString name;
        mNameEdit->GetText(name);
        if (mTargetObject.Get() != nullptr) {
            // The name of the object that runs the script is asked for, as in the original, but nothing uses it.
            cRZString scriptObjectName;
            mScriptObject->GetNameInto(&scriptObjectName, 0);
            name.Append(mMessage);
        }
        SetSalesInfo(tables.Get(), kSalesInfoName, name);
    }
    if (mDescEdit.Get() != nullptr) {
        cRZString description;
        mDescEdit->GetText(description);
        SetSalesInfo(tables.Get(), kSalesInfoDescription, description);
    }
}

bool cTSWinProcProductCustomizationLiteDialog::OnTick(ifaces::cIGZWin *)
{
    if (mWindow.Get() == nullptr || !mWindow->IsVisible() || !mDragging) return true;
    auto *winMgr = static_cast<ifaces::cIGZWinMgr *>(GetCachedServiceObjectD());
    if (winMgr == nullptr) return true;

    int32_t cx = 0;
    int32_t cy = 0;
    winMgr->GetCursorPos(&cx, &cy);
    const int32_t newX = cx - mDragOffsetX;
    const int32_t newY = cy - mDragOffsetY;
    if (newX == mWindow->GetLeft() && newY == mWindow->GetTop()) return true;

    mWindow->MoveTo(newX, newY);
    auto *mainWin = static_cast<ifaces::cIGZWin *>(winMgr->GetMainWindow());
    if (mainWin == nullptr) return true;

    if (mWindow->GetLeft() < 0) {
        mWindow->MoveTo(mainWin->GetLeft(), mWindow->GetTop());
    } else if (mWindow->GetRight() > mainWin->GetRight()) {
        mWindow->MoveTo(mainWin->GetRight() - mWindow->GetWidth(), mWindow->GetTop());
    }
    if (mWindow->GetTop() < 0) {
        mWindow->MoveTo(mWindow->GetLeft(), mainWin->GetTop());
    } else if (mWindow->GetBottom() > mainWin->GetBottom()) {
        mWindow->MoveTo(mWindow->GetLeft(), mainWin->GetBottom() - mWindow->GetHeight());
    }
    return true;
}

bool cTSWinProcProductCustomizationLiteDialog::LoadWindows()
{
    if (mWindow.Get() != nullptr) return true;
    cIGZScriptableControlSet *ctrlSet = nullptr;
    bool result = true;
    if (!LoadUIScript(kScriptInstance, nullptr, nullptr, &ctrlSet, true)) {
        result = false;
    } else if (ctrlSet != nullptr) {
        ctrlSet->SetOwnsWindows(false);
        cIGZUnknown *rawWin = ctrlSet->GetWindowAt(0);
        if (rawWin != nullptr) {
            auto *win = reinterpret_cast<ifaces::cIGZWin *>(rawWin);
            auto *parent = static_cast<ifaces::cIGZWin *>(win->GetParent());
            if (parent != nullptr) parent->RemoveChild(win);
            cRZAutoRefCount<cIGZWinProcHost> host;
            if (rawWin->QueryInterface(cIGZWinProcHost::kIID, host.AsPPVoid())) {
                result = host->SetWinProc(static_cast<cRZWinProc4 *>(this));
            }
        }
    }
    if (ctrlSet != nullptr) ctrlSet->Release();
    return result;
}

void cTSWinProcProductCustomizationLiteDialog::SetTarget(cTSObject *target)
{
    mState = kIdle;
    mHost = As<ifaces::cTSObject>(target);
}

void cTSWinProcProductCustomizationLiteDialog::Bind(cITSObjectHandle *object, const void *parameters)
{
    if (mHost.Get() == nullptr || object == nullptr) return;
    cITSGlobals *globals = TSGlobals();
    if (globals == nullptr) return;

    auto *const frame = As<ifaces::cTSTreeStackElem>(object);
    ifaces::GscObjectTable *objTable = globals->GetObjectTable();
    if (objTable != nullptr) {
        mTargetObject = static_cast<ifaces::cTSObject *>(objTable->FindObject(object->GetObjectId()));
        // The frame's word at +0x18 is the id of the object that runs the script.
        const auto scriptObjectId = static_cast<int16_t>(frame->GetWord18());
        mScriptObject = static_cast<ifaces::cTSObject *>(objTable->FindObject(scriptObjectId));
    }

    cRZString empty;
    mTitle.Copy(empty);
    mMessage.Copy(empty);

    ifaces::GscObjectDefTable *defTable = globals->GetObjectDefTable();
    if (defTable == nullptr) return;
    auto *const behavior = As<ifaces::cTSBehavior>(frame->GetOwner());
    auto *const selector = static_cast<cITSObjectSelector *>(defTable->FindRecord(behavior->GetOwner()));
    if (selector == nullptr) return;

    using Parameters = DialogPrimitiveParameters;
    const auto &dialog = *static_cast<const Parameters *>(parameters);
    cITSObjectFileRef *textFile = selector->GetSourceFileRef();
    if (dialog.HasFlag(Parameters::kTextsFromObjectFile)) {
        textFile = selector->GetFileRef();
    } else if (dialog.HasFlag(Parameters::kTextsFromGlobals)) {
        textFile = static_cast<cITSObjectFileRef *>(defTable->GetConstantsSegment());
    }
    if (textFile == nullptr) return;

    AssignTableString(mTitle, kDialogStringTable, dialog.mTitle, textFile->GetGroup());
    AssignTableString(mMessage, kDialogStringTable, dialog.mMessage, textFile->GetGroup());

    // At 0x71aa10-0x71aa26 and 0x71aa31-0x71aa49, MSVC interleaves the 3 trailing args (object, 0, 0) for
    // cTSObject::ExpandStringTokens (slot 262 / +0x418, 0x535130, ret 0x14) before object->GetObjectId()
    // (slot 12 / +0x30, ret 0 — called with zero pushes at 0x71a858).
    const int32_t objId = static_cast<int32_t>(static_cast<uint16_t>(object->GetObjectId()));
    mHost->ExpandStringTokens(&mTitle, objId, object, nullptr, nullptr);
    mHost->ExpandStringTokens(&mMessage, objId, object, nullptr, nullptr);
}

bool cTSWinProcProductCustomizationLiteDialog::Show()
{
    if (mBusy) {
        mBusy = false;
        return false;
    }
    if (mWindow.Get() == nullptr) {
        LoadWindows();
        if (mWindow.Get() == nullptr) {
            mBusy = false;
            return false;
        }
    }
    ServiceQueryHolder winMgrHolder;
    winMgrHolder.QueryWithIdsA();
    auto *winMgr = static_cast<ifaces::cIGZWinMgr *>(winMgrHolder.mObject);
    if (winMgr == nullptr) {
        winMgrHolder.ReleaseObject();
        mBusy = false;
        return false;
    }
    mBusy = true;
    mState = kOpen;
    auto *mainWin = static_cast<ifaces::cIGZWin *>(winMgr->GetMainWindow());
    if (mainWin != nullptr) {
        const int32_t y = (mainWin->GetHeight() - mWindow->GetHeight()) / 2;
        const int32_t x = (mainWin->GetWidth() - mWindow->GetWidth()) / 2;
        mWindow->MoveTo(x, y);
    }
    auto *toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (toolbar != nullptr) toolbar->PushPause();
    mWindow->SetVisible(1);
    winMgr->DoModal(mWindow.Get());
    mWindow->Teardown();
    if (toolbar != nullptr) toolbar->PopPause();
    mBusy = false;
    winMgrHolder.ReleaseObject();
    return true;
}

cRZString &cTSWinProcProductCustomizationLiteDialog::GetName()
{
    static cRZString sName;
    return sName;
}

using Adapters = cTSWinProcProductCustomizationLiteDialogAdapters;
cITSWinProcProductCustomizationLiteDialog *__cdecl Adapters::Create() { return Self::Create(); }
bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
}
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
bool __fastcall Adapters::LoadWindows(Self *self) { return self->Self::LoadWindows(); }
void __fastcall Adapters::CommitCustomization(Self *self) { self->CommitCustomization(); }
void __fastcall Adapters::SetTarget(Face *face, void *, cTSObject *target)
{
    static_cast<Self *>(face)->Self::SetTarget(target);
}
void __fastcall Adapters::Bind(Face *face, void *, cITSObjectHandle *object, const void *parameters)
{
    static_cast<Self *>(face)->Self::Bind(object, parameters);
}
bool __fastcall Adapters::Show(Face *face) { return static_cast<Self *>(face)->Self::Show(); }
cRZString *__fastcall Adapters::GetName(Face *face) { return &static_cast<Self *>(face)->Self::GetName(); }
