// cTSWinProcEnthusiasmThumbnail (src/ui/cTSWinProcEnthusiasmThumbnail.h). Built /O1 as the game's.
#include "ui/cTSWinProcEnthusiasmThumbnail.h"

#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMessageFilter.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZString.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSInventory.h"
#include "ts/cTSPerson.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSHoverProxyFilter.h"
#include "ui/cTSUIKeyboardAndMouseRouter.h"
#include "ui/cTSWinProcStepFillBar.h"

#pragma comment(linker, "/alternatename:_cTSWinProcEnthusiasmThumbnail_Constructor=??0cTSWinProcEnthusiasmThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcEnthusiasmThumbnail_Destructor=??1cTSWinProcEnthusiasmThumbnail@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcEnthusiasmThumbnail_vftable=??_7cTSWinProcEnthusiasmThumbnail@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcEnthusiasmThumbnail_face_vftable=??_7cTSWinProcEnthusiasmThumbnail@@6BcITSWinProcEnthusiasmThumbnail@@@")

namespace {

constexpr int32_t kMostEnthusiasm = 1000;
constexpr int32_t kEnthusiasmSteps = 10;
constexpr uint32_t kTrueHobbyData = 0xd7; // of a person: the person data of the hobby
constexpr uint32_t kPopupDelay = 500;     // milliseconds

// What cTSUIKeyboardAndMouseRouter tells the thumbnail; the second parameter is the window the mouse is over.
enum RoutedCommand : uint32_t { kMouseEntered = 0x1000, kMouseLeft = 0x2000 };

int16_t PersonData(cITSPerson *person, uint32_t index) { return static_cast<int16_t>(person->GetPersonData(index, 1)); }

} // namespace

cRZAutoRefCount<cITSInventoryToken> SelectedSimsHobbyToken(cITSUIBridge *bridge)
{
    cITSPerson *const person = bridge->GetSelectedPerson();
    return cRZAutoRefCount<cITSInventoryToken>(person ? FindHobbyToken(person) : nullptr);
}

cTSWinProcEnthusiasmThumbnail::cTSWinProcEnthusiasmThumbnail() {}

cTSWinProcEnthusiasmThumbnail::~cTSWinProcEnthusiasmThumbnail() noexcept {}

bool cTSWinProcEnthusiasmThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcEnthusiasmThumbnail::kIid) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcEnthusiasmThumbnail *>(this);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcEnthusiasmThumbnail::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = As<cIGZWin>(window);
    if (!mWindow) return false;
    mWindow->GetChildInterface(kButton, cIGZWinBtn::kIID, mButton.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kTrueHobbyMark, cIGZWinBitmap::kIID, mTrueHobbyMark.AsPPVoid());
    mWindow->GetChildInterface(kPlaceMark, cIGZWinBtn::kIID, mPlaceMark.AsPPVoid());
    AttachBar();
    if (cITSGlobals *const globals = TSGlobals()) mBridge = static_cast<cITSUIBridge *>(globals->GetUIBridge());
    RouteMouse(window);
    return true;
}

void cTSWinProcEnthusiasmThumbnail::AttachBar()
{
    cRZAutoRefCount<cIGZWinGen> host;
    if (!mWindow->GetChildInterface(kBar, cIGZWinGen::kIID, host.AsPPVoid())) return;
    mBar = new cTSWinProcStepFillBar;
    mBar->SetOrientation(cITSWinProcFillBar::kHorizontal);
    mBar->SetStyle(cITSWinProcFillBar::kFromLeft);
    mBar->SetMax(kMostEnthusiasm);
    mBar->SetMin(0);
    mBar->SetStep(kEnthusiasmSteps);
    mBar->SetEditable(TSGlobals()->TestingCheatsEnabled());
    mBar->SetHostWindow(As<ifaces::cIGZWin>(mWindow.Get()));
    if (!host->SetWinProc(mBar->AsWinProc())) return;
    // The bar's window shows its caption as a tooltip.
    cIGZWin *const barWindow = static_cast<cIGZWin *>(host->GetWindow());
    const cRZAutoRefCount<cTSHoverProxyFilter> tooltip(new cTSHoverProxyFilter(barWindow));
    barWindow->AddMessageHook(As<ifaces::cIGZWinMessageFilter>(tooltip.Get()));
}

// The mouse entering and leaving the window comes back as commands (OnCommand).
void cTSWinProcEnthusiasmThumbnail::RouteMouse(ifaces::cIGZWin *window)
{
    const cRZAutoRefCount<cTSUIKeyboardAndMouseRouter> router(new cTSUIKeyboardAndMouseRouter);
    router->mTarget = As<cIGZMessageTarget>(GetWindow());
    router->Attach(window);
    cIGZWin *const raised = As<cIGZWin>(window);
    raised->SetFlag(cGZWin::kFlagRaisable, 1);
    raised->BringToFront();
    raised->SetFlag(cGZWin::kFlagRaisable, 0);
}

bool cTSWinProcEnthusiasmThumbnail::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mButton = nullptr;
    mBar = nullptr;
    mPlaceMark = nullptr;
    mTrueHobbyMark = nullptr;
    mBridge = nullptr;
    return true;
}

bool cTSWinProcEnthusiasmThumbnail::OnCommand(ifaces::cIGZWin *, WindowMessage *message)
{
    const bool overHobby = message->param2 == kButton || message->param2 == kBar;
    if (message->param1 == kMouseEntered) {
        if (overHobby) ShowPopup();
    } else if (message->param1 == kMouseLeft) {
        if (overHobby) HidePopup();
    } else if (message->param1 == cITSWinProcFillBar::kValueChanged) {
        RefreshForSelectedSim();
    }
    return false;
}

// ---- the hobby -------------------------------------------------------------------------------------------------------

void cTSWinProcEnthusiasmThumbnail::SetHobby(uint32_t personData)
{
    mHobby = personData;
    if (!mWindow) return;
    mWindow->SetFlag(cGZWin::kFlagVisible, personData != 0);
    RefreshForSelectedSim();
}

// The callout has the description, so the thumbnail has no tooltips.
void cTSWinProcEnthusiasmThumbnail::SetTexts(const cIGZString &name, const cIGZString &)
{
    const cRZString noTooltip;
    if (mButton) {
        mButton->SetCaption(&name);
        mButton->SetTooltip(&noTooltip);
    }
    if (mBar && mBar->GetWindow()) As<cIGZWin>(mBar->GetWindow())->SetCaption(&noTooltip);
}

void cTSWinProcEnthusiasmThumbnail::RefreshForSelectedSim()
{
    const cRZAutoRefCount<cITSInventoryToken> token = SelectedSimsHobbyToken(mBridge.Get());
    Refresh(token.Get());
}

void cTSWinProcEnthusiasmThumbnail::Refresh(cITSInventoryToken *token)
{
    if (!mWindow || !mWindow->IsVisible() || !mBridge || mHobby == 0) return;
    cITSPerson *const person = mBridge->GetSelectedPerson();
    if (!person) return;
    if (mBar) RefreshBar(person);
    if (mTrueHobbyMark) {
        const bool isTrueHobby =
            PersonData(person, kTrueHobbyData) == static_cast<int32_t>(mHobby) && PersonData(person, mHobby) > 0;
        static_cast<cIGZWin *>(mTrueHobbyMark->GetWindow())->SetVisible(isTrueHobby);
    }
    if (mPlaceMark)
        static_cast<cIGZWin *>(mPlaceMark->GetWindow())
            ->SetVisible(TokenHasProperty(token, static_cast<int32_t>(mHobby)));
}

void cTSWinProcEnthusiasmThumbnail::RefreshBar(cITSPerson *person)
{
    if (mBar->IsChanged()) person->SetPersonData(mHobby, mBar->GetValue(), 1);
    mBar->SetValue(PersonData(person, mHobby), false, false);
    mBar->SetChanged(false);
}

// ---- the callout -----------------------------------------------------------------------------------------------------

bool cTSWinProcEnthusiasmThumbnail::EnsurePopup()
{
    if (mPopup) return true;
    mPopup = new cTSWinProcEnthusiasmPopup(0);
    if (!mPopup->AsPopup()->LoadWindow()) mPopup = nullptr;
    return static_cast<bool>(mPopup);
}

void cTSWinProcEnthusiasmThumbnail::ShowPopup()
{
    cIGZWin *const window = GetWindow();
    if (!window || !EnsurePopup()) return;
    cITSWinProcPopup *const popup = mPopup->AsPopup();
    mPopup->SetEnthusiasm(mHobby);
    if (cIGZWin *const anchor =
            As<cIGZWin>(As<cIGZWin>(window->GetParent())->GetChildWindowFromIDRecursive(kPopupAnchor))) {
        const int32_t *const area = anchor->GetScreenAreaPtr();
        popup->SetAnchorPosition(area[0], area[3], anchor->GetWidth());
    }
    popup->SetAvoidRect(window->GetScreenAreaPtr());
    popup->SetParentWindow(As<cIGZUnknown>(window));
    popup->RequestShow(As<ifaces::cIGZWin>(window), kPopupDelay);
}

void cTSWinProcEnthusiasmThumbnail::HidePopup()
{
    if (mPopup) mPopup->AsPopup()->Hide();
}
