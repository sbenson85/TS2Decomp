// cTSUIPanelOptionsNeighborhoodName (src/ui/cTSUIPanelOptionsNeighborhoodName.h). Built /O1 as the game's.
#include "ui/cTSUIPanelOptionsNeighborhoodName.h"

#include "app/AppInit.h" // HasOptionBits
#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZWin.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h" // GetCachedServiceObjectD
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/TopCallersA.h" // SetWindowEnabled
#include "rz/cRZMessage2Standard.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSNeighborhoodManager.h"
#include "ui/NeighborhoodDialogParts.h"
#include "ui/cTSMainToolbar.h"

#include <new>

#pragma comment(linker, "/alternatename:_ts2_cTSUIPanelOptionsNeighborhoodName_vftable=??_7cTSUIPanelOptionsNeighborhoodName@@6BcITSUIPanelOptionsNeighborhoodName@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIPanelOptionsNeighborhoodName_winproc_vftable=??_7cTSUIPanelOptionsNeighborhoodName@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIPanelOptionsNeighborhoodName_msg_vftable=??_7cTSUIPanelOptionsNeighborhoodName@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_cTSUIPanelOptionsNeighborhoodName_Constructor=??0cTSUIPanelOptionsNeighborhoodName@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSUIPanelOptionsNeighborhoodName_Destructor=??1cTSUIPanelOptionsNeighborhoodName@@UAE@XZ")

using Window = ifaces::cIGZWin;

namespace {

constexpr uint32_t kCommandButtonClick = 0x287259f6; // param2 the button

constexpr uint32_t kScript = 0x0bb40010;
constexpr int32_t kTopPlace = 40;

// The window's children.
constexpr uint32_t kButtonPanel = 0x46be0000;
constexpr uint32_t kStrip = 0x46be0001;
constexpr uint32_t kStripButton = 0x46000005; // in the button panel: opens and closes the strip
// The strip's: the name in three sizes, and a button for each kind of neighbourhood.
constexpr uint32_t kNameFrame = 1;
constexpr uint32_t kName = 3;
constexpr uint32_t kSmallerName = 0xb3;
constexpr uint32_t kSmallestName = 0xa3;
constexpr uint32_t kChooseMainButton = 2;
constexpr uint32_t kChooseUniversityButton = 4;
constexpr uint32_t kGoToMainButton = 5;
constexpr uint32_t kChooseDowntownButton = 6;
constexpr uint32_t kChooseVacationButton = 8;
constexpr uint32_t kChooseTemplateButton = 0x10000000; // a flag; the rest of the id is the category
constexpr uint32_t kUnidentifiedOpenLearn = 3; // UNKNOWN: which click has it as param3 (0x62f0cc); opens the tutorials too

// The products (HasOptionBits) that bring a kind of neighbourhood.
struct ProductButton {
    uint32_t mButton;
    uint32_t mProduct;
};
constexpr ProductButton kProductButtons[] = {
    {kChooseUniversityButton, 0x2}, {kChooseDowntownButton, 0x4}, {kChooseVacationButton, 0x400}};

// The categories of the lists (cITSNeighborhoodInfo::GetCategory).
constexpr uint32_t kMainCategory = 0, kUniversityCategory = 1, kDowntownCategory = 2, kVacationCategory = 10;

constexpr int32_t kNameRightMargin = 40;
constexpr int32_t kNameFrameMargin = 20;

constexpr uint16_t kTexts = 0xbb41;
constexpr uint16_t kOpenStripText = 0x4b;
constexpr uint16_t kCloseStripText = 0x4c;
constexpr uint32_t kTextGroup = 0x7fa7dc7c;

constexpr uint32_t kMsgGoToNeighborhood = 0xcbea26d7; // its object is the neighbourhood, data 1 how
constexpr uint32_t kGoSaved = 0x3801; // the flags the options panel's quit buttons go with too

constexpr uint32_t kSecretSocietyLot = 4; // cITSLotInfo::GetLotType

cITSMainToolbar *MainToolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

cITSGameStateController *GlobalGameState()
{
    return As<cITSGameStateController>(TSGlobals()->GetGameStateController());
}

} // namespace

cTSUIPanelOptionsNeighborhoodName::cTSUIPanelOptionsNeighborhoodName()
{
    mMessageIds.insert(kMsgChooseNeighborhood);
    mMessageIds.insert(kMsgDisplayModeChanged);
    mMessageIds.insert(kMsgOptionsPageChanged);
}

cTSUIPanelOptionsNeighborhoodName::~cTSUIPanelOptionsNeighborhoodName() noexcept {}

cTSUIPanelOptionsNeighborhoodName::Menu &cTSUIPanelOptionsNeighborhoodName::Menu::operator=(const Menu &other)
{
    mMenu = other.mMenu;
    mControls = other.mControls;
    return *this;
}

cITSUIPanelOptionsNeighborhoodName *__cdecl cTSUIPanelOptionsNeighborhoodName::Create()
{
    return new (std::nothrow) cTSUIPanelOptionsNeighborhoodName;
}

bool cTSUIPanelOptionsNeighborhoodName::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cIGZWinProc::kIid) {
        *ppv = static_cast<cIGZWinProc *>(this);
    } else if (riid == cRZString::kGZIID_cIGZUnknown || riid == cITSUIPanelOptionsNeighborhoodName::kIid) {
        *ppv = static_cast<cITSUIPanelOptionsNeighborhoodName *>(this);
    } else {
        return false;
    }
    AddRef();
    return true;
}

// ---- cITSUIPanelOptionsNeighborhoodName -----------------------------------------------------------------------------

bool cTSUIPanelOptionsNeighborhoodName::LoadWindow()
{
    cITSMainToolbar *const toolbar = MainToolbar();
    cIGZUnknown *const lotView = toolbar ? toolbar->GetSceneGraphWindow() : nullptr;
    return lotView && LoadUIScript(kScript, lotView, this, nullptr, true);
}

void cTSUIPanelOptionsNeighborhoodName::SetUnidentified29(bool on)
{
    if (mUnidentified29 == on) return;
    mUnidentified29 = on;
    if (mUnidentified28 && on) Show();
    else Hide();
}

void cTSUIPanelOptionsNeighborhoodName::SetUnidentified28(bool on)
{
    if (mUnidentified28 == on) return;
    mUnidentified28 = on;
    if (on && mUnidentified29) Show();
    else Hide();
}

void cTSUIPanelOptionsNeighborhoodName::Show()
{
    if (!mWindow) return;
    mWindow->SetVisible(true);
    if (mButtonPanel) mButtonPanel->SetVisible(true);
    if (mStrip) mStrip->Hide();
    SetWindowEnabled(mButtonPanel.Get(), kStripButton, CanChangeNeighborhood());
}

void cTSUIPanelOptionsNeighborhoodName::Hide()
{
    if (!mWindow) return;
    mWindow->Hide();
    if (mButtonPanel) mButtonPanel->Hide();
    if (mStrip) mStrip->Hide();
}

bool cTSUIPanelOptionsNeighborhoodName::CanChangeNeighborhood()
{
    cITSGameStateController *const gameState = GlobalGameState();
    const bool canReset = gameState->CanResetNeighborhood();
    const uint32_t lotType = gameState->CurrentLot()->GetLotType();
    return canReset && lotType != kSecretSocietyLot;
}

// ---- The window -----------------------------------------------------------------------------------------------------

bool cTSUIPanelOptionsNeighborhoodName::OnGenMessage5(Window *window, WindowMessage *)
{
    mMessageIds.AddNotifications(this, nullptr);
    mWindow = window;
    MeasureName();
    if (!mWindow) return false;
    mWindow->Hide();
    mLeft = 0;
    mTop = kTopPlace;
    mWindow->GetChildInterfaceRecursive(kStrip, ::cIGZWin::kIid, mStrip.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kButtonPanel, ::cIGZWin::kIid, mButtonPanel.AsPPVoid());
    if (!mStrip) return false;
    MoveToPlace();

    for (const ProductButton &button : kProductButtons) {
        if (auto *const child = As<Window>(mStrip->GetChildWindowFromID(button.mButton)))
            child->SetFlag(cGZWin::kFlagEnabled, uint8_t(appinit::HasOptionBits(button.mProduct)));
    }

    // The tooltip has a place for the name of the main neighbourhood.
    cRZAutoRefCount<cIGZWinBtn> goToMain;
    if (mStrip->GetChildInterface(kGoToMainButton, cIGZWinBtn::kIID, goToMain.AsPPVoid())) {
        if (cITSNeighborhoodInfo *const neighborhood = FindMainNeighborhood()) {
            cRZString format;
            goToMain->GetTooltip(&format);
            cRZString tooltip;
            tooltip.Sprintf(format.ToChar(), neighborhood->GetName()->ToChar());
            goToMain->SetTooltip(&tooltip);
        }
    }
    SetButtonTooltip(kOpenStripText);
    UpdateName();
    return true;
}

bool cTSUIPanelOptionsNeighborhoodName::OnGenMessage6(Window *, WindowMessage *)
{
    mMessageIds.RemoveNotifications(this, nullptr);
    mWindow = nullptr;
    mStrip = nullptr;
    mButtonPanel = nullptr;
    return true;
}

bool cTSUIPanelOptionsNeighborhoodName::OnCommand(Window *window, WindowMessage *message)
{
    return uint32_t(message->param1) == kCommandButtonClick && OnButtonClick(window, message);
}

bool cTSUIPanelOptionsNeighborhoodName::OnButtonClick(Window *, WindowMessage *message)
{
    const auto button = uint32_t(message->param2);
    const bool openLearn = message->param3 == kUnidentifiedOpenLearn;
    switch (button) {
    case kChooseMainButton: ShowChooser(openLearn, nhood_ui::kMainNeighborhood, kMainCategory); return true;
    case kChooseUniversityButton: ShowChooser(openLearn, nhood_ui::kUniversity, kUniversityCategory); return true;
    case kChooseDowntownButton: ShowChooser(openLearn, nhood_ui::kDowntown, kDowntownCategory); return true;
    case kChooseVacationButton: ShowChooser(openLearn, nhood_ui::kFirstVacation, kVacationCategory); return true;
    case kGoToMainButton: {
        cITSGameStateController *const gameState = GlobalGameState();
        if (!gameState->HasPendingSaveTransition() || !gameState->CanResetNeighborhood()) return false;
        GoToMainNeighborhood();
        return true;
    }
    case kStripButton: ToggleStrip(); return true;
    default:
        if (!(button & kChooseTemplateButton)) return false;
        ShowChooser(openLearn, nhood_ui::kTemplate, button & ~kChooseTemplateButton);
        return true;
    }
}

void cTSUIPanelOptionsNeighborhoodName::ToggleStrip()
{
    if (!mWindow || !mStrip) return;
    if (mStrip->IsVisible()) {
        mStrip->Hide();
        SetButtonTooltip(kOpenStripText);
    } else {
        mStrip->SetVisible(true);
        SetButtonTooltip(kCloseStripText);
    }
}

void cTSUIPanelOptionsNeighborhoodName::SetButtonTooltip(uint16_t entry)
{
    const nhood_ui::TableText tooltip(kTexts, entry, kTextGroup);
    cRZAutoRefCount<cIGZWinBtn> button;
    // DEVIATION(ub-fix): 0x62f00b and 0x62f1f8 ask the button panel without looking whether there is one
    if (mButtonPanel && mButtonPanel->GetChildInterface(kStripButton, cIGZWinBtn::kIID, button.AsPPVoid()))
        button->SetTooltip(tooltip.AsInterface());
}

// The one whose file prefix the current neighbourhood has: a university's main neighbourhood, say.
cITSNeighborhoodInfo *cTSUIPanelOptionsNeighborhoodName::FindMainNeighborhood()
{
    cITSNeighborhoodInfo *const current = nhood_ui::GameStateController()->GetNeighborhoodInfo();
    if (!current) return nullptr;
    const char *const prefix = current->GetFilePrefix()->ToChar();
    return static_cast<cITSNeighborhoodInfo *>(nhood_ui::NeighborhoodManager()->GetByName(prefix));
}

void cTSUIPanelOptionsNeighborhoodName::GoToMainNeighborhood()
{
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(kMsgGoToNeighborhood);
    message->SetData1(kGoSaved);
    if (cITSNeighborhoodInfo *const neighborhood = FindMainNeighborhood()) message->SetIGZUnknown(neighborhood);
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(message.Get(), false);
}

// In the options mode: puts the options away, runs the chooser and brings them back.
void cTSUIPanelOptionsNeighborhoodName::ShowChooser(bool openLearn, uint32_t kind, uint32_t category)
{
    if (MainToolbar()->PanelMode() != cITSMainToolbar::kOptionsMode) return;

    const uint64_t key = (uint64_t(kind) << 32) | category;
    cITSWinProcNeighborhoodMainMenu *menu;
    if (const auto known = mMenus.find(key); known != mMenus.end()) {
        menu = known->second.mMenu.Get();
    } else {
        Menu made;
        made.mMenu = new cTSWinProcNeighborhoodMainMenu;
        made.mMenu->Init(made.mControls.AsOut(), kind, category);
        mMenus[key] = made;
        menu = made.mMenu.Get();
    }

    Window *const controlPanel = MainToolbar()->GetControlPanel();
    if (controlPanel) controlPanel->Hide();
    if (mCompanion) mCompanion->Hide();
    if (mWindow) mWindow->Hide();
    menu->Show(true, openLearn);
    if (mWindow) mWindow->SetVisible(true);
    if (mCompanion) mCompanion->SetVisible(true);
    if (controlPanel) controlPanel->SetVisible(true);
}

// ---- The name -------------------------------------------------------------------------------------------------------

// To the main window's right edge.
void cTSUIPanelOptionsNeighborhoodName::MeasureName()
{
    if (!mWindow) return;
    cRZAutoRefCount<cIGZWinText> name;
    if (!mWindow->GetChildInterface(kName, cIGZWinText::kIID, name.AsPPVoid())) return;
    auto *const nameWindow = As<Window>(name->GetWindow());
    mMinNameHeight = nameWindow->GetHeight();
    if (auto *const mainWindow = As<Window>(mWindow->GetMainWindow()))
        mMaxNameWidth = mainWindow->GetScreenAreaPtr()[2] - nameWindow->GetScreenAreaPtr()[0] - kNameRightMargin;
}

// Shows the name in the largest size there is room for, and makes the frame as wide.
void cTSUIPanelOptionsNeighborhoodName::UpdateName()
{
    if (!mStrip) return;
    cRZString name;
    if (cITSGlobals *const globals = TSGlobals()) {
        if (auto *const gameState = As<cITSGameStateController>(globals->GetGameStateController()))
            name = *gameState->GetNeighborhoodInfo()->GetName()->AsInterface();
    }

    cRZAutoRefCount<cIGZWinText> shown;
    cRZAutoRefCount<cIGZWinText> texts[3];
    constexpr uint32_t kSizes[] = {kName, kSmallerName, kSmallestName};
    for (uint32_t i = 0; i < 3; ++i) mStrip->GetChildInterface(kSizes[i], cIGZWinText::kIID, texts[i].AsPPVoid());

    for (const auto &text : texts) {
        if (!text) continue;
        text->SetCaption(&name);
        text->SizeToText(true, true);
        const bool isLast = &text == &texts[2];
        if (isLast || As<Window>(text->GetWindow())->GetWidth() <= mMaxNameWidth) {
            shown = text;
            break;
        }
    }
    if (!shown) return;
    for (const auto &text : texts)
        if (text) As<Window>(text->GetWindow())->SetFlag(cGZWin::kFlagVisible, text.Get() == shown.Get());

    auto *const nameWindow = As<Window>(shown->GetWindow());
    if (nameWindow->GetHeight() < mMinNameHeight) nameWindow->SetHeight(mMinNameHeight);
    if (nameWindow->GetWidth() < mMinNameWidth) nameWindow->SetWidth(mMinNameWidth);
    cRZAutoRefCount<Window> frame;
    if (mStrip->GetChildInterface(kNameFrame, ::cIGZWin::kIid, frame.AsPPVoid()))
        frame->SetWidth(nameWindow->GetLeft() + nameWindow->GetWidth() + kNameFrameMargin - frame->GetLeft());
}

void cTSUIPanelOptionsNeighborhoodName::MoveToPlace()
{
    auto *const manager = static_cast<ifaces::cIGZWinMgr *>(GetCachedServiceObjectD());
    if (!manager->GetMainWindow() || !mWindow) return;
    if (mWindow->GetLeft() != mLeft || mWindow->GetTop() != mTop) mWindow->MoveTo(mLeft, mTop);
}

// ---- cIGZMessageTarget2 ---------------------------------------------------------------------------------------------

bool cTSUIPanelOptionsNeighborhoodName::DoMessage(void *message)
{
    if (message == nullptr) return false;
    cRZAutoRefCount<cIGZMessage2Standard> heard;
    if (!static_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid, heard.AsPPVoid())) return false;

    switch (heard->GetType()) {
    case kMsgChooseNeighborhood: ShowChooser(false, nhood_ui::kMainNeighborhood, kMainCategory); return true;
    case kMsgDisplayModeChanged:
        MeasureName();
        UpdateName();
        return true;
    case kMsgOptionsPageChanged:
        if (mStrip && mButtonPanel) {
            mStrip->SetVisible(false);
            mButtonPanel->SetVisible(true);
            SetWindowEnabled(mButtonPanel.Get(), kStripButton, heard->GetData1() == 1 && CanChangeNeighborhood());
        }
        return true;
    default: return false;
    }
}

// ---- The hooks' entry points ----------------------------------------------------------------------------------------

using Adapters = cTSUIPanelOptionsNeighborhoodNameAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if (flags & 1) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::LoadWindow(Self *self) { return self->Self::LoadWindow(); }
void __fastcall Adapters::SetUnidentified29(Self *self, void *, bool on) { self->Self::SetUnidentified29(on); }
void __fastcall Adapters::SetUnidentified28(Self *self, void *, bool on) { self->Self::SetUnidentified28(on); }
void __fastcall Adapters::Show(Self *self) { self->Self::Show(); }
void __fastcall Adapters::Hide(Self *self) { self->Self::Hide(); }
bool __fastcall Adapters::OnButtonClick(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}
bool __fastcall Adapters::OnGenMessage5(cRZWinProc4 *face, void *, Window *window, WindowMessage *message)
{
    return static_cast<Self *>(face)->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(cRZWinProc4 *face, void *, Window *window, WindowMessage *message)
{
    return static_cast<Self *>(face)->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnCommand(cRZWinProc4 *face, void *, Window *window, WindowMessage *message)
{
    return static_cast<Self *>(face)->Self::OnCommand(window, message);
}
bool __fastcall Adapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<Self *>(face)->Self::DoMessage(message);
}
void __fastcall Adapters::MeasureName(Self *self) { self->MeasureName(); }
void __fastcall Adapters::UpdateName(Self *self) { self->UpdateName(); }
void __fastcall Adapters::MoveToPlace(Self *self) { self->MoveToPlace(); }
void __fastcall Adapters::ShowChooser(Self *self, void *, bool openLearn, uint32_t kind, uint32_t category)
{
    self->ShowChooser(openLearn, kind, category);
}
