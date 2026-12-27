// cTSWinProcNeighborhoodImportNameAndDescr (src/ui/cTSWinProcNeighborhoodImportNameAndDescr.h). Built /O1 as the game's.
#include "ui/cTSWinProcNeighborhoodImportNameAndDescr.h"

#include "gz/cIGZWinBtn.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "rz/MiscHelpersA.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/TopCallersA.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSNeighborhoodManager.h"
#include "ui/GZWinHelpers.h"
#include "ui/NeighborhoodPreviewParts.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSWinProcPlaceLotDialog.h" // IsValidLotName

#include <cstring>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodImportNameAndDescr_vftable=??_7cTSWinProcNeighborhoodImportNameAndDescr@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodImportNameAndDescr_face_vftable=??_7cTSWinProcNeighborhoodImportNameAndDescr@@6BcITSWinProcNeighborhoodImportNameAndDescr@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodImportNameAndDescr_filter_vftable=??_7cTSWinProcNeighborhoodImportNameAndDescr@@6BcIGZWinMessageFilter@@@")

using namespace nhood_preview;
using vacation_ui::TableText;
using Window = ifaces::cIGZWin;

namespace {

constexpr uint32_t kMessageBeforeChild = 0x1a;       // param1 the child, param3 the message it is about to get
constexpr uint32_t kMessageEditKey = 0x9b1552d5;     // param2 the key
constexpr uint32_t kMessageTextChanged = 0x9b1552d8; // param1 the text edit
constexpr uint32_t kMessageEditFocusLost = 0x9b1552d9;

constexpr uint32_t kNameFlags = 0x20000; // cIGZWinTextEdit::SetFlagBits
constexpr int32_t kToEnd = -1;           // of SetSelection and SetInsertIndex

constexpr uint16_t kPromptTable = 0x86;
constexpr uint16_t kNamePrompt = 0x21; // what the texts hold until the player writes something
constexpr uint16_t kDescriptionPrompt = 0x34;

// The message a child is about to get (kMessageBeforeChild).
const WindowMessage &ChildMessage(const WindowMessage *message)
{
    return *reinterpret_cast<const WindowMessage *>(message->param3);
}

ifaces::cIGZWinMgr *CachedWindowManager() { return static_cast<ifaces::cIGZWinMgr *>(GetCachedServiceObjectD()); }
cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

Window *WindowOf(const cRZAutoRefCount<cIGZWinTextEdit> &edit) { return static_cast<Window *>(edit->GetWindow()); }

bool HasFocus(const cRZAutoRefCount<cIGZWinTextEdit> &edit)
{
    return edit && WindowManagerRef()->GetFocus() == WindowOf(edit);
}

void ShowPrompt(cIGZWinTextEdit *edit, uint16_t prompt)
{
    edit->SetText(TableText(kPromptTable, prompt, kStringGroup).AsInterface(), false);
}

void ClearPrompt(const cRZAutoRefCount<cIGZWinTextEdit> &edit, uint16_t prompt)
{
    cRZString text;
    edit->GetText(text);
    if (std::strcmp(text.ToChar(), TableText(kPromptTable, prompt, kStringGroup).ToChar()) != 0) return;
    cRZString empty;
    WindowOf(edit)->SetCaption(empty.AsInterface());
}

} // namespace

cTSWinProcNeighborhoodImportNameAndDescr::cTSWinProcNeighborhoodImportNameAndDescr() {}

cTSWinProcNeighborhoodImportNameAndDescr::~cTSWinProcNeighborhoodImportNameAndDescr() noexcept {}

bool cTSWinProcNeighborhoodImportNameAndDescr::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == kIID) {
        *ppv = static_cast<cITSWinProcNeighborhoodImportNameAndDescr *>(this);
        AddRef();
        return true;
    }
    return cRZWinProc4::QueryInterface(riid, ppv);
}

// ---- Messages -------------------------------------------------------------------------------------------------------

bool cTSWinProcNeighborhoodImportNameAndDescr::DoWinProcMessage(Window *window, WindowMessage *message)
{
    switch (message->id) {
    case WindowMessage::kFocusGained:
        if (mNameEdit && mSelectName) {
            mNameEdit->SetSelection(0, kToEnd);
            CachedWindowManager()->SetFocus(WindowOf(mNameEdit));
            mSelectName = false;
        }
        break;
    case kMessageBeforeChild:
        if (ChildMessage(message).id == WindowMessage::kKeyDown) return OnKeyDownBefore(window, message);
        break;
    case kMessageEditKey:
        if (message->param2 == kKeyEnter) WindowManagerRef()->SetFocus(mWindow.Get());
        return true;
    case kMessageTextChanged:
        if (message->object == mNameEdit.Get()) OnNameChanged();
        return true;
    case kMessageEditFocusLost:
        if (message->object == mDescriptionEdit.Get()) {
            CommitDescription();
        } else if (message->object == mNameEdit.Get()) {
            CommitName();
        }
        return true;
    }
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcNeighborhoodImportNameAndDescr::OnKeyDownBefore(Window *window, const WindowMessage *message)
{
    switch (ChildMessage(message).param1) {
    case kKeyEscape:
        ServiceCallWithHeld(window, kCancelled);
        return true;
    case kKeyEnter: {
        if (!IsChildEnabled(mWindow.Get(), kAcceptButton)) return false;
        WindowMessage accept = ButtonClick(kAcceptButton);
        return OnButtonClick(window, &accept);
    }
    case kKeyTab: {
        ifaces::cIGZWinMgr *const winMgr = CachedWindowManager();
        if (message->object != WindowOf(mNameEdit)) return false;
        CommitName();
        if (ValidateName() && mDescriptionEdit && winMgr != nullptr) {
            winMgr->SetFocus(WindowOf(mDescriptionEdit));
            mDescriptionEdit->SetSelection(0, kToEnd);
            mDescriptionEdit->ScrollToBottom();
        }
        return true;
    }
    default:
        return false;
    }
}

void cTSWinProcNeighborhoodImportNameAndDescr::OnNameChanged()
{
    if (!mNameEdit) return;
    cRZString name;
    mNameEdit->GetText(name);
    EnableAcceptButton(!name.IsEmpty());
}

void cTSWinProcNeighborhoodImportNameAndDescr::EnableAcceptButton(bool enable)
{
    if (mAcceptButton) As<Window>(mAcceptButton->GetWindow())->SetFlag(kFlagEnabled, enable);
}

bool cTSWinProcNeighborhoodImportNameAndDescr::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mWindow->GetChildInterfaceRecursive(kName, cIGZWinTextEdit::kIID, mNameEdit.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kDescription, cIGZWinTextEdit::kIID, mDescriptionEdit.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kAcceptButton, cIGZWinBtn::kIID, mAcceptButton.AsPPVoid());
    if (mDescriptionEdit) {
        mDescriptionEdit->SetFlagBits(kEditFlags);
        WindowOf(mDescriptionEdit)->AddMessageHook(static_cast<cIGZWinMessageFilter *>(this));
    }
    if (mNameEdit) {
        mNameEdit->SetFlagBits(kEditFlags);
        mNameEdit->SetFlagBits(kNameFlags);
        WindowOf(mNameEdit)->AddMessageHook(static_cast<cIGZWinMessageFilter *>(this));
    }
    return true;
}

bool cTSWinProcNeighborhoodImportNameAndDescr::OnGenMessage6(Window *window, WindowMessage *message)
{
    if (mNameEdit) WindowOf(mNameEdit)->RemoveMessageHook(static_cast<cIGZWinMessageFilter *>(this));
    if (mDescriptionEdit) WindowOf(mDescriptionEdit)->RemoveMessageHook(static_cast<cIGZWinMessageFilter *>(this));
    mWindow = nullptr;
    mNameEdit = nullptr;
    mDescriptionEdit = nullptr;
    mAcceptButton = nullptr;
    return cRZWinProc4::OnGenMessage6(window, message);
}

bool cTSWinProcNeighborhoodImportNameAndDescr::OnCommand(Window *window, WindowMessage *message)
{
    return message->param1 == kCommandButtonClick && OnButtonClick(window, message);
}

bool cTSWinProcNeighborhoodImportNameAndDescr::OnButtonClick(Window *window, WindowMessage *message)
{
    if (window == nullptr) return false;
    const auto button = static_cast<uint32_t>(message->param2);
    if (const TerrainType *const terrain = FindTerrainType(button)) {
        GZWinEnableOnlyInRange(mWindow.Get(), kFirstTerrainButton, kTerrainButtonCount, button);
        mTerrainType = *terrain->mName->AsInterface();
        return true;
    }
    if (button == kCancelButton) {
        ServiceCallWithHeld(window, kCancelled);
        return true;
    }
    if (button != kAcceptButton) return false;

    if (mNameEdit) {
        cRZString name;
        mNameEdit->GetText(name);
        if (name.IsEmpty()) {
            ServiceCallWithHeld(window, kCancelled);
            return true;
        }
        cITSMainToolbar *const toolbar = IsNameTaken(name) ? Toolbar() : nullptr;
        if (toolbar != nullptr) {
            const TableText text(0x82, 0xc, kStringGroup);
            const TableText title(0x82, 0xb, kStringGroup);
            toolbar->ShowDialog(text.AsInterface(), title.AsInterface(), 0, 0, nullptr);
            EnableAcceptButton(false);
            return true;
        }
    }
    CommitDescription();
    CommitName();
    if (ValidateName()) ServiceCallWithHeld(window, kAccepted);
    return true;
}

bool cTSWinProcNeighborhoodImportNameAndDescr::IsNameTaken(const cRZString &name)
{
    auto *const manager = TSGlobals() != nullptr ? As<cITSNeighborhoodManager>(TSGlobals()->GetNeighborhoodManager()) : nullptr;
    if (manager == nullptr) return false;
    bool taken = false;
    for (void *next = manager->First(); next != nullptr; next = manager->Next()) {
        if (std::strcmp(name.ToChar(), static_cast<cITSNeighborhoodInfo *>(next)->GetName()->ToChar()) == 0) taken = true;
    }
    return taken;
}

bool cTSWinProcNeighborhoodImportNameAndDescr::FilterMessage(Window *, WindowMessage *message)
{
    if (message->id == WindowMessage::kMouseDown) {
        if (HasFocus(mNameEdit)) {
            ClearPrompt(mNameEdit, kNamePrompt);
        } else if (HasFocus(mDescriptionEdit)) {
            ClearPrompt(mDescriptionEdit, kDescriptionPrompt);
        }
    }
    return false;
}

void cTSWinProcNeighborhoodImportNameAndDescr::CommitDescription()
{
    if (!mDescriptionEdit) return;
    mDescriptionEdit->SetSelection(0, 0);
    mDescriptionEdit->GetText(mDescription);
}

void cTSWinProcNeighborhoodImportNameAndDescr::CommitName()
{
    if (!mNameEdit) return;
    mNameEdit->SetSelection(0, 0);
    mNameEdit->GetText(mName);
}

bool cTSWinProcNeighborhoodImportNameAndDescr::ValidateName()
{
    constexpr uint32_t kNameRulesGroup = 0x7fa7dc7c;
    if (IsValidLotName(&mName)) return true;
    if (cITSMainToolbar *const toolbar = Toolbar()) {
        cRZString text(TableText(kPromptTable, 0x36, kStringGroup).ToChar());
        text.Append("\n");
        text.Append(TableText(0x99, 0xa, kNameRulesGroup).ToChar());
        const TableText title(kPromptTable, 0x35, kStringGroup);
        toolbar->ShowDialog(&text, title.AsInterface(), 0, 0, nullptr);
    }
    SetWindowEnabled(mWindow.Get(), kAcceptButton, 0);
    return false;
}

// ---- cITSWinProcNeighborhoodImportNameAndDescr ----------------------------------------------------------------------

bool cTSWinProcNeighborhoodImportNameAndDescr::Init(cIGZScriptableControlSet **controls)
{
    return controls != nullptr && LoadDialogWindow(kScript, this, controls);
}

uint32_t cTSWinProcNeighborhoodImportNameAndDescr::Run(const cIGZString *terrainFile)
{
    uint32_t choice = kCancelled;
    if (mWindow && !mRunning) {
        const WindowManagerRef winMgr;
        if (winMgr) {
            mRunning = true;
            mSelectName = true;
            vacation_ui::CenterInMainWindow(winMgr.Get(), mWindow.Get());
            if (mNameEdit) {
                ShowPrompt(mNameEdit.Get(), kNamePrompt);
                mNameEdit->SetSelection(0, kToEnd);
                mNameEdit->ScrollToBottom();
                mNameEdit->SetInsertIndex(kToEnd);
            }
            if (mDescriptionEdit) {
                ShowPrompt(mDescriptionEdit.Get(), kDescriptionPrompt);
                mDescriptionEdit->ScrollToBottom();
                mDescriptionEdit->SetInsertIndex(kToEnd);
            }
            EnableAcceptButton(false);
            if (!ChooseTerrainType(*terrainFile)) mTerrainType = *TemperateTerrain().mName->AsInterface();
            GZWinEnableOnlyInRange(mWindow.Get(), kFirstTerrainButton, kTerrainButtonCount,
                                   FindTerrainType(mTerrainType)->mButton);
            choice = winMgr->DoModal(mWindow.Get());
        }
    }
    mRunning = false; // even for a second call while the dialog is up
    return choice;
}

bool cTSWinProcNeighborhoodImportNameAndDescr::ChooseTerrainType(const cIGZString &terrainFile)
{
    // ORIGINAL-BUG: a slip in one of the names (0x7d239b). Run takes that terrain's type, the temperate one, for any file
    // that is not found here.
    const TerrainType *const terrain = TerrainTypeOfFile(terrainFile, "Abordale.sc4");
    if (terrain == nullptr) return false;
    mTerrainType = *terrain->mName->AsInterface();
    return true;
}

void cTSWinProcNeighborhoodImportNameAndDescr::GetName(cIGZString *name) { *name = mName; }

void cTSWinProcNeighborhoodImportNameAndDescr::GetDescription(cIGZString *description) { *description = mDescription; }

void cTSWinProcNeighborhoodImportNameAndDescr::GetTerrainType(cIGZString *type) { *type = mTerrainType; }

void cTSWinProcNeighborhoodImportNameAndDescr::Center()
{
    if (!mRunning) return;
    const WindowManagerRef winMgr;
    vacation_ui::CenterInMainWindow(winMgr.Get(), mWindow.Get());
}
