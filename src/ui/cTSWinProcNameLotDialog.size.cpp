// The dialog that renames a lot (src/ui/cTSWinProcNameLotDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcNameLotDialog.h"

#include "gz/GZCOM.h"
#include "gz/cIGZWin.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSLotInfo.h"
#include "rz/MiscHelpersA.h"
#include "rz/RZStringConvert.h"
#include "rz/RZTextChars.h"
#include "rz/RZTextConvert.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/StaticGetters2.h"
#include "rz/cRZIniFile.h" // rzini::TrimBoth
#include "ts/cITSGlobals.h"
#include "ts/cTSNeighborhood.h"
#include "ui/NeighborhoodDialogParts.h"
#include "ui/NeighborhoodPreviewParts.h"
#include "ui/VacationDialogParts.h"
#include "ui/cGZWinTextEdit.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUICommandManager.h"
#include "ui/cTSUICommandTargetWindow.h"
#include "ui/cTSUIServiceManager.h"

#include <algorithm>
#include <string>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNameLotDialog_vftable=??_7cTSWinProcNameLotDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNameLotDialog_face_vftable=??_7cTSWinProcNameLotDialog@@6BcITSWinProcNameLotDialog@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcNameLotDialog_Constructor=??0cTSWinProcNameLotDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcNameLotDialog_Destructor=??1cTSWinProcNameLotDialog@@UAE@XZ")

using Window = ifaces::cIGZWin;
using nhood_ui::TableText;
using nhood_ui::UIServicesRef;
using nhood_ui::WindowManagerRef;

namespace lot_name {

uint32_t __cdecl CountCharacters(const char *text, uint32_t length, int32_t encoding)
{
    if (length == 0) return 0;
    if (encoding == RZText::kDefault) {
        encoding = RZText::DefaultEncoding();
    } else if (encoding == RZText::kSystemCodePage) {
        encoding = RZText::SystemCodePage();
    }
    if (encoding == RZText::kAscii || encoding == RZText::kUtf16) return length;

    const auto *byte = reinterpret_cast<const uint8_t *>(text);
    const uint8_t *const end = byte + length;
    if (encoding == RZText::kUtf8) {
        return static_cast<uint32_t>(std::count_if(byte, end, [](uint8_t b) { return b < 0x80 || b > 0xbf; }));
    }
    uint32_t count = 0;
    for (; byte < end; ++byte, ++count) {
        if (RZText::IsLeadByte(*byte, encoding)) ++byte;
    }
    return count;
}

bool __cdecl IsFileNameCharacter(uint32_t character, uint32_t)
{
    switch (static_cast<char>(character)) {
    case '<':
    case '>':
    case ':':
    case '\\':
    case '/':
    case '"':
    case '|':
    case '*':
    case '?':
        return false;
    default:
        return true;
    }
}

bool __cdecl IsLotNameCharacter(uint32_t character)
{
    const auto c = static_cast<char16_t>(character);
    if (c >= 0x80) return true;
    return IsFileNameCharacter(c, 0) && c != u'\\' && c != u'[' && c != u']' && c != u';';
}

} // namespace lot_name

namespace {

constexpr uint16_t kNameTakenTexts = 0x82; // the string table
constexpr uint16_t kNameTakenBody = 8;
constexpr uint16_t kNameTakenTitle = 9;

void AnnounceNaming(bool isUp)
{
    const auto message = nhood_ui::NewMessage(cTSWinProcNameLotDialog::kMsgNamingLot);
    message->SetData1(isUp);
    nhood_ui::PostMessage(message);
}

cITSUICommandManager *CommandManager(const UIServicesRef &services)
{
    return services.Get() ? static_cast<cITSUICommandManager *>(services.Get()->GetService4()) : nullptr;
}

} // namespace

cTSWinProcNameLotDialog::cTSWinProcNameLotDialog() {}

cTSWinProcNameLotDialog::~cTSWinProcNameLotDialog() noexcept {}

bool cTSWinProcNameLotDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != cITSWinProcNameLotDialog::kIID) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcNameLotDialog *>(this);
    AddRef();
    return true;
}

// ---- Messages -------------------------------------------------------------------------------------------------------

bool cTSWinProcNameLotDialog::DoWinProcMessage(Window *window, WindowMessage *message)
{
    // ORIGINAL-BUG: a change of the text is then looked at as a key of the edit, and any key of the edit but Enter and Escape
    // as a key of the window; what is not such a key then does nothing. (0x7b1925)
    switch (message->id) {
    case cGZWinTextEdit::kNotifyTextChanged:
        if (mNameEdit && mOkBtn) EnableOk(IsTextValid());
        [[fallthrough]];
    case cGZWinTextEdit::kNotifyKey:
        if (message->param2 == nhood_preview::kKeyEnter) {
            return mOkBtn && mOkBtn->GetWindow()->IsEnabled() ? ClickButton(window, kOkButton) : true;
        }
        if (message->param2 == nhood_preview::kKeyEscape) {
            ServiceCallWithHeld(window, 0);
            return true;
        }
        [[fallthrough]];
    case WindowMessage::kKeyDown:
        if (message->param1 == nhood_preview::kKeyEscape) return ClickButton(window, kCancelButton);
        if (message->param1 == nhood_preview::kKeyEnter) return ClickButton(window, kOkButton);
        return true;
    case cGZWinTextEdit::kNotifyFocusGained:
        if (mNameEdit && !mNameRestored) {
            mNameRestored = true;
            mNameEdit->SetText(&mLotName, false);
        }
        return true;
    default:
        return cRZWinProc4::DoWinProcMessage(window, message);
    }
}

bool cTSWinProcNameLotDialog::ClickButton(Window *window, uint32_t button)
{
    WindowMessage click = nhood_preview::ButtonClick(button);
    return OnButtonClick(window, &click);
}

bool cTSWinProcNameLotDialog::IsTextValid()
{
    cRZString text;
    mNameEdit->GetText(text);
    rzini::TrimBoth(text);
    std::u16string characters;
    rzstring::CopyWidened(&text, &characters);
    return !characters.empty() && std::all_of(characters.begin(), characters.end(), lot_name::IsLotNameCharacter);
}

void cTSWinProcNameLotDialog::EnableOk(bool enabled)
{
    if (mOkBtn) mOkBtn->GetWindow()->SetFlag(nhood_preview::kFlagEnabled, enabled);
}

bool cTSWinProcNameLotDialog::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    mWindow->GetChildInterfaceRecursive(kOkButton, cIGZWinBtn::kIID, mOkBtn.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kNameEdit, cIGZWinTextEdit::kIID, mNameEdit.AsPPVoid());
    if (mNameEdit) {
        mNameEdit->SetFlagBits(cGZWinTextEdit::kStyleNotifyFocusGained);
        mNameEdit->SetFlagBits(cGZWinTextEdit::kStyleNotifyReturn);
        mMaxLength = mNameEdit->GetMaxGlyphs();
    }
    RegisterCommands();
    return true;
}

void cTSWinProcNameLotDialog::RegisterCommands()
{
    using Commands = cTSUICommandTargetWindow;
    cRZAutoRefCount<cITSUICommandTargetWindow> commands;
    GZCOM()->GetClassObject(Commands::kClassId, cITSUICommandTargetWindow::kIID, commands.AsPPVoid());
    if (!commands || !commands->SetWindow(As<cIGZWin>(mWindow), false)) return;
    mCommandTarget = commands->AsCommandTarget();
    if (!mCommandTarget) return;
    // ORIGINAL-BUG: the texts of the dialog that places a lot (cTSWinProcPlaceLotDialog). (0x7b1eb3)
    mCommandTarget->SetName(cRZString("Place Lot Dialog"));
    // DEVIATION(prose): 0x7b1eb3 our wording
    mCommandTarget->SetDescription(
        cRZString("Dialog for placing a new lot: asks its name, with Ok and Cancel."));
    mCommandTarget->CreateCommand(Commands::kCmdClickWindow, kOkButton, nullptr, cRZString("Ok"),
                                  cRZString("Presses Ok"));
    mCommandTarget->CreateCommand(Commands::kCmdClickWindow, kCancelButton, nullptr, cRZString("Cancel"),
                                  cRZString("Presses Cancel"));
    mCommandTarget->CreateCommand(Commands::kCmdSetText, kNameEdit, nullptr, cRZString("String"),
                                  cRZString("Types the lot's name"));
}

bool cTSWinProcNameLotDialog::OnGenMessage6(Window *, WindowMessage *)
{
    mWindow = nullptr;
    if (mCommandTarget) {
        const UIServicesRef services;
        if (auto *const commands = CommandManager(services)) commands->UnregisterTarget(mCommandTarget.Get());
        mCommandTarget = nullptr;
    }
    return true;
}

bool cTSWinProcNameLotDialog::OnCommand(Window *window, WindowMessage *message)
{
    return message->param1 == nhood_preview::kCommandButtonClick && OnButtonClick(window, message);
}

bool cTSWinProcNameLotDialog::OnButtonClick(Window *window, WindowMessage *message)
{
    if (window == nullptr) return false;
    switch (message->param2) {
    case kOkButton:
        if (mNameEdit) AcceptName(window);
        return true;
    case kCancelButton:
        AnnounceNaming(false);
        ServiceCallWithHeld(window, 0);
        return true;
    default:
        return false;
    }
}

// Closes the dialog, unless the name is another lot's. With an empty text that is as Cancel does.
void cTSWinProcNameLotDialog::AcceptName(Window *window)
{
    cRZString name;
    mNameEdit->GetText(name);
    if (name.IsEmpty()) {
        AnnounceNaming(false);
        ServiceCallWithHeld(window, 0);
        return;
    }
    cITSNeighborhood *const neighborhood = TSGlobals()->GetNeighborhood();
    if (name.mString != mLotName.mString && neighborhood && neighborhood->FindLotByName(&name)) {
        ShowNameTaken();
        EnableOk(false);
        return;
    }
    // ORIGINAL-BUG: kMsgNamingLot is not sent, so the lot catalog still thinks the dialog is up. (0x7b217d)
    ServiceCallWithHeld(window, 1);
}

void cTSWinProcNameLotDialog::ShowNameTaken()
{
    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (toolbar == nullptr) return;
    const TableText body(kNameTakenTexts, kNameTakenBody);
    const TableText title(kNameTakenTexts, kNameTakenTitle);
    toolbar->ShowDialog(&body.mString, &title.mString, 0, 0, nullptr);
}

// ---- cITSWinProcNameLotDialog ---------------------------------------------------------------------------------------

bool cTSWinProcNameLotDialog::Create(cIGZScriptableControlSet **controls)
{
    return controls && nhood_preview::LoadDialogWindow(kScriptInstance, this, controls);
}

bool cTSWinProcNameLotDialog::ShowModal()
{
    if (mWindow == nullptr || mShowing) {
        // ORIGINAL-BUG: a second call while the dialog is up makes it look closed, so a third would run it again. (0x7b1e9f)
        mShowing = false;
        return false;
    }
    AnnounceNaming(true);
    const WindowManagerRef windowManager;
    if (!windowManager) return false;

    mShowing = true;
    if (mNameEdit) {
        mNameRestored = false;
        const uint32_t length = lot_name::CountCharacters(mLotName.ToChar(), mLotName.Strlen(), RZText::kUtf8);
        mNameEdit->SetMaxGlyphs(std::max(length, mMaxLength));
        mNameEdit->SetText(&mLotName, false);
        mNameEdit->ScrollToTop();
    }
    EnableOk(true);
    vacation_ui::CenterInMainWindow(windowManager.Get(), mWindow);

    const UIServicesRef services;
    cITSUICommandManager *const commands = mCommandTarget ? CommandManager(services) : nullptr;
    if (commands) commands->RegisterTarget(mCommandTarget.Get());
    const bool accepted = windowManager->DoModal(mWindow) != 0;
    if (commands) commands->UnregisterTarget(mCommandTarget.Get());
    mShowing = false;
    return accepted;
}

void cTSWinProcNameLotDialog::GetLotName(cIGZString *name)
{
    if (mNameEdit) mNameEdit->GetText(*name);
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcNameLotDialogAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}

cTSWinProcNameLotDialog *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcNameLotDialog::~cTSWinProcNameLotDialog();
    if ((flags & 1) != 0) ::operator delete(self, sizeof(Self));
    return self;
}

bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
}

bool __fastcall Adapters::OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}

bool __fastcall Adapters::OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}

bool __fastcall Adapters::OnButtonClick(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}

bool __fastcall Adapters::Create(Face *face, void *, cIGZScriptableControlSet **controls)
{
    return static_cast<Self *>(face)->Self::Create(controls);
}

bool __fastcall Adapters::ShowModal(Face *face) { return static_cast<Self *>(face)->Self::ShowModal(); }

void __fastcall Adapters::GetLotName(Face *face, void *, cIGZString *name)
{
    static_cast<Self *>(face)->Self::GetLotName(name);
}
