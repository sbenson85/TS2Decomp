// cTSWinProcNeighborhoodPreview (src/ui/cTSWinProcNeighborhoodPreview.h). Built /O1 as the game's.
#include "ui/cTSWinProcNeighborhoodPreview.h"

#include "app/AppInit.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSGameStateController.h"
#include "rz/MiscHelpersA.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNeighborhoodManager.h"
#include "ui/ElideText.h"
#include "ui/NeighborhoodPreviewParts.h"
#include "ui/cGZWinMsgBox.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSWinProcSubNeighborhoodPreview.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodPreview_vftable=??_7cTSWinProcNeighborhoodPreview@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodPreview_face_vftable=??_7cTSWinProcNeighborhoodPreview@@6BcITSWinProcNeighborhoodPreview@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcNeighborhoodPreview_Constructor=??0cTSWinProcNeighborhoodPreview@@QAE@XZ")

using namespace nhood_preview;
using vacation_ui::TableText;
using Window = ifaces::cIGZWin;

namespace {

constexpr uint32_t kMessageEditKey = 0x9b1552d5; // param2 the key

constexpr uint32_t kMainNeighborhood = 1; // of cITSNeighborhoodInfo::GetKind
constexpr uint32_t kUniversity = 2;
constexpr uint32_t kHolidayCategory = 10; // its button is for three kinds in a row
constexpr uint32_t kHolidayKinds = 3;
constexpr int32_t kAnyCategory = -1;
constexpr uint32_t kButtonCount = 31;
constexpr uint32_t kLotMode = 0xbea28c2; // of cITSGameStateController::GetModeId

cRZAutoRefCount<cITSWinProcSubNeighborhoodPreview> NewSubNeighborhoodDialog()
{
    return cRZAutoRefCount<cITSWinProcSubNeighborhoodPreview>(new cTSWinProcSubNeighborhoodPreview);
}

cITSNeighborhoodManager *NeighborhoodManager()
{
    return As<cITSNeighborhoodManager>(TSGlobals()->GetNeighborhoodManager());
}

bool HasOption(uint32_t optionMask, uint32_t option) { return (optionMask & (1u << option)) != 0; }

} // namespace

cTSWinProcNeighborhoodPreview::SubNeighborhoodButton::~SubNeighborhoodButton() noexcept {}

cTSWinProcNeighborhoodPreview::SubNeighborhoodButton &cTSWinProcNeighborhoodPreview::SubNeighborhoodButton::operator=(
    const SubNeighborhoodButton &other)
{
    mId = other.mId;
    mKind = other.mKind;
    mCategory = other.mCategory;
    mButton = other.mButton;
    mTooltipFormat = *other.mTooltipFormat.AsInterface();
    return *this;
}

cTSWinProcNeighborhoodPreview::cTSWinProcNeighborhoodPreview() {}

cTSWinProcNeighborhoodPreview::~cTSWinProcNeighborhoodPreview() noexcept {}

bool cTSWinProcNeighborhoodPreview::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == kIID) {
        *ppv = static_cast<cITSWinProcNeighborhoodPreview *>(this);
        AddRef();
        return true;
    }
    return cRZWinProc4::QueryInterface(riid, ppv);
}

// ---- Messages -------------------------------------------------------------------------------------------------------

bool cTSWinProcNeighborhoodPreview::DoWinProcMessage(Window *window, WindowMessage *message)
{
    if (message->id == WindowMessage::kKeyChar) {
        if (message->param1 == kKeyEscape) {
            CommitDescription();
            ServiceCallWithHeld(window, kCancelled);
        } else if (message->param1 == kKeyEnter) {
            WindowMessage load = ButtonClick(kLoadButton);
            return OnButtonClick(window, &load);
        }
        return true;
    }
    if (message->id == kMessageEditKey) {
        if (message->param2 == kKeyEnter) WindowManagerRef()->SetFocus(mWindow.Get());
        return true;
    }
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcNeighborhoodPreview::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mWindow->GetChildInterfaceRecursive(kTitle, cIGZWinText::kIID, mTitle.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kDescription, cIGZWinTextEdit::kIID, mDescription.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kPicture, cIGZWinBitmap::kIID, mPicture.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kDeleteButton, cIGZWinBtn::kIID, mDeleteButton.AsPPVoid());

    cTSUIPropertyTable buttons;
    cRZAutoRefCount<cIGZScriptableControlSet> indexScript;
    if (LoadUIScript(kIndexScript, nullptr, nullptr, indexScript.AsOut(), true)) {
        buttons.LoadFromWindow(As<::cIGZWin>(indexScript->FindWindowById(kButtonsWindow)));
    }
    for (uint32_t category = 1; category <= kButtonCount; ++category) {
        cRZString key;
        key.Sprintf("PreviewBtn_%d", category);
        const uint32_t id = buttons.GetNumber(key.ToChar(), true);
        key.Sprintf("PreviewBtn_Type_%d", category);
        const uint32_t kind = buttons.GetNumber(key.ToChar(), true);
        if (id != 0) AddButton(id, category, kind);
    }

    if (mDescription) mDescription->SetFlagBits(kEditFlags);
    LoadDefaultImage(mPicture.Get(), mDefaultImage);
    return false;
}

bool cTSWinProcNeighborhoodPreview::AddButton(uint32_t id, uint32_t category, uint32_t kind)
{
    if (!mWindow) return false;
    SubNeighborhoodButton button;
    if (!mWindow->GetChildInterfaceRecursive(id, cIGZWinBtn::kIID, button.mButton.AsPPVoid())) return false;
    button.mId = id;
    button.mKind = kind;
    button.mCategory = category;
    button.mButton->GetTooltip(&button.mTooltipFormat);
    mButtons[id] = button;
    return true;
}

bool cTSWinProcNeighborhoodPreview::OnGenMessage6(Window *window, WindowMessage *message)
{
    mWindow = nullptr;
    mTitle = nullptr;
    mDescription = nullptr;
    mPicture = nullptr;
    mDefaultImage = nullptr;
    mNeighborhood = nullptr;
    mButtons.clear();
    return cRZWinProc4::OnGenMessage6(window, message);
}

bool cTSWinProcNeighborhoodPreview::OnCommand(Window *window, WindowMessage *message)
{
    return message->param1 == kCommandButtonClick && OnButtonClick(window, message);
}

bool cTSWinProcNeighborhoodPreview::OnButtonClick(Window *window, WindowMessage *message)
{
    if (window == nullptr) return false;
    switch (message->param2) {
    case kLoadButton:
        CommitDescription();
        ServiceCallWithHeld(window, kLoad);
        return true;
    case kCancelButton:
        CommitDescription();
        ServiceCallWithHeld(window, kCancelled);
        return true;
    case kDeleteButton:
        if (ConfirmDelete()) ServiceCallWithHeld(window, kDelete);
        return true;
    default:
        const auto button = mButtons.find(static_cast<uint32_t>(message->param2));
        if (button == mButtons.end()) return false;
        ChooseSubNeighborhood(window, button->second);
        return true;
    }
}

// Without the toolbar, which shows the question, the answer is yes.
bool cTSWinProcNeighborhoodPreview::ConfirmDelete()
{
    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (toolbar == nullptr) return true;
    TableText format(0x86, 0x37, kStringGroup);
    const TableText title(0x87, 6, kStringGroup);
    if (mNeighborhood->GetKind() == kMainNeighborhood) {
        const TableText wholeNeighborhood(0xc9, 0x1b, kStringGroup);
        format.Assign(&wholeNeighborhood);
    }
    cRZString question;
    question.Sprintf(format.ToChar(), mNeighborhood->GetName()->ToChar());
    return toolbar->ShowDialog(&question, title.AsInterface(), 3, 0, nullptr) == cGZWinMsgBox::kButtonYes;
}

void cTSWinProcNeighborhoodPreview::ChooseSubNeighborhood(Window *window, const SubNeighborhoodButton &button)
{
    const cRZAutoRefCount<cITSWinProcSubNeighborhoodPreview> dialog = NewSubNeighborhoodDialog();
    cITSNeighborhoodInfo *const chosen =
        dialog->Choose(mNeighborhood.Get(), button.mKind, static_cast<int32_t>(button.mCategory));
    if (chosen == nullptr) return;
    mNeighborhood = chosen;
    ServiceCallWithHeld(window, kLoad);
}

void cTSWinProcNeighborhoodPreview::CommitDescription()
{
    if (!mDescription) return;
    mDescription->SetSelection(0, 0);
    const WindowManagerRef winMgr;
    if (winMgr->GetFocus() == mDescription->GetWindow()) winMgr->SetFocus(mWindow.Get());
    cRZString text;
    mDescription->GetText(text);
    if (!text.IsEmpty()) mNeighborhood->SetDescription(text.ToChar());
}

// ---- cITSWinProcNeighborhoodPreview ---------------------------------------------------------------------------------

bool cTSWinProcNeighborhoodPreview::Init(cIGZScriptableControlSet **controls)
{
    return controls != nullptr && LoadDialogWindow(kScript, this, controls);
}

uint32_t cTSWinProcNeighborhoodPreview::Run()
{
    uint32_t choice = kCancelled;
    if (mWindow && !mRunning) {
        const WindowManagerRef winMgr;
        if (winMgr) {
            mRunning = true;
            vacation_ui::CenterInMainWindow(winMgr.Get(), mWindow.Get());
            ShowNeighborhood();
            choice = winMgr->DoModal(mWindow.Get());
        }
    }
    mRunning = false; // even for a second call while the dialog is up
    return choice;
}

void cTSWinProcNeighborhoodPreview::SetNeighborhood(cITSNeighborhoodInfo *neighborhood) { mNeighborhood = neighborhood; }

void cTSWinProcNeighborhoodPreview::Center()
{
    if (!mRunning) return;
    const WindowManagerRef winMgr;
    if (winMgr) vacation_ui::CenterInMainWindow(winMgr.Get(), mWindow.Get());
}

// ---- What the dialog shows ------------------------------------------------------------------------------------------

void cTSWinProcNeighborhoodPreview::ShowNeighborhood()
{
    cRZString name(*mNeighborhood->GetName()->AsInterface());
    if (mTitle) {
        uint32_t font = 0; // DEVIATION(init): the game's is not set when the title has no font
        mTitle->GetFontID(&font);
        auto *const frame = As<Window>(mTitle->GetWindow());
        ui_text::ElideText(&name, font, frame->GetWidth(), frame->GetHeight(), true);
        mTitle->SetCaption(&name);
    }
    // From here on `name` is as short as the title had to be, in the tooltips too.
    const uint32_t optionMask = appinit::GetOptionMask();
    for (const auto &[id, button] : mButtons) {
        if (!button.mTooltipFormat.IsEmpty() && HasOption(optionMask, button.mCategory)) SetTooltip(button, name);
    }
    if (mDeleteButton) As<Window>(mDeleteButton->GetWindow())->SetFlag(kFlagShown, CanDelete());

    const cRZString description(*mNeighborhood->GetDescription()->AsInterface());
    if (!description.IsEmpty()) {
        mDescription->SetText(&description, false);
        mDescription->ScrollToTop();
    } else {
        mDescription->SetText(TableText(0x86, 0x34, kStringGroup).AsInterface(), false);
    }
    ShowPicture();
    ShowButtons(optionMask, name);
}

void cTSWinProcNeighborhoodPreview::SetTooltip(const SubNeighborhoodButton &button, const cRZString &name)
{
    cRZString tooltip;
    tooltip.Sprintf(button.mTooltipFormat.ToChar(), name.ToChar());
    button.mButton->SetTooltip(&tooltip);
}

// Not while a lot is open, and not a neighbourhood's last university.
bool cTSWinProcNeighborhoodPreview::CanDelete()
{
    if (mNeighborhood->GetKind() == kUniversity) {
        const auto universities = static_cast<uint32_t>(NeighborhoodManager()->CountNamed(
            mNeighborhood->GetFilePrefix()->ToChar(), kUniversity, kAnyCategory));
        if (universities < 2) return false;
    }
    return TSGlobals()->GetGameStateController()->GetModeId() != kLotMode;
}

void cTSWinProcNeighborhoodPreview::ShowPicture()
{
    const UIServicesRef services;
    auto *const thumbnails = services ? As<cITSUIThumbnailService>(services->GetService3()) : nullptr;
    if (thumbnails == nullptr) return;
    auto *const frame = static_cast<Window *>(mPicture->GetWindow());
    cRZAutoRefCount<cIGZLegacyImage> image;
    const bool found = thumbnails->GetScaledNeighborhoodThumbnail(
        mNeighborhood.Get(), static_cast<uint32_t>(frame->GetWidth()), static_cast<uint32_t>(frame->GetHeight()),
        cIGZBuffer::kIid, image.AsPPVoid());
    mPicture->SetImage(found ? image.Get() : mDefaultImage.Get());
    frame->SetVisible(1);
}

// Only a main neighbourhood has the buttons, each enabled when there is something to choose.
void cTSWinProcNeighborhoodPreview::ShowButtons(uint32_t optionMask, const cRZString &name)
{
    if (mNeighborhood->GetKind() != kMainNeighborhood) {
        for (const auto &[id, button] : mButtons) As<Window>(button.mButton->GetWindow())->Hide();
        return;
    }
    cITSNeighborhoodManager *const manager = TSGlobals() != nullptr ? NeighborhoodManager() : nullptr;
    if (manager == nullptr) return;
    for (const auto &[id, button] : mButtons) {
        auto *const window = As<Window>(button.mButton->GetWindow());
        window->SetVisible(1);
        const bool any = HasSubNeighborhood(manager, button);
        if (!HasOption(optionMask, button.mCategory)) continue;
        if (any) SetTooltip(button, name);
        window->SetFlag(kFlagEnabled, any);
    }
}

bool cTSWinProcNeighborhoodPreview::HasSubNeighborhood(cITSNeighborhoodManager *manager, const SubNeighborhoodButton &button)
{
    const uint32_t kinds = button.mCategory == kHolidayCategory ? kHolidayKinds : 1;
    const char *const prefix = mNeighborhood->GetFilePrefix()->ToChar();
    for (uint32_t kind = button.mKind; kind < button.mKind + kinds; ++kind) {
        if (manager->CountNamed(prefix, static_cast<int32_t>(kind), static_cast<int32_t>(button.mCategory)) != 0) return true;
    }
    return false;
}
