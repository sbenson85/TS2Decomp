// The neighbourhood view's control panel (src/ui/cTSWinProcNeighborhoodUCP.h). Built /O1 as the game's.
#include "ui/cTSWinProcNeighborhoodUCP.h"

#include "cas/cTSCASSystem.h"
#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZWin.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZWin.h"
#include "gz/cRZCursor.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/cRZVariant.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSUserToolPlopNeighborhoodObject.h"
#include "ts/nTSSGNHoodOccupantManager.h"
#include "ui/NeighborhoodDialogParts.h"
#include "ui/NeighborhoodPanelParts.h"
#include "ui/cTSMainToolbarInternal.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSWinProcFamilyCatalog.h"
#include "ui/cTSWinProcLotInfoDialog.h"
#include "ui/cTSWinProcMain.h"
#include "ui/cTSWinProcNeighborhoodMainMenu.h"
#include "ui/cTSWinProcNeighborhoodUCPSubPanelCANHObjects.h"
#include "ui/cTSWinProcNeighborhoodUCPSubPanelFamilies.h"
#include "ui/cTSWinProcNeighborhoodUCPSubPanelTools.h"
#include "ui/cTSWinProcPopup.h" // SnapWindowToAnchor

#pragma comment(linker, "/alternatename:_cTSWinProcNeighborhoodUCP_Constructor=??0cTSWinProcNeighborhoodUCP@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcNeighborhoodUCP_Destructor=??1cTSWinProcNeighborhoodUCP@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodUCP_vftable=??_7cTSWinProcNeighborhoodUCP@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodUCP_face_vftable=??_7cTSWinProcNeighborhoodUCP@@6BcITSWinProcNeighborhoodUCP@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodUCP_msgtarget_vftable=??_7cTSWinProcNeighborhoodUCP@@6BcIGZMessageTarget2@@@")

using Window = ifaces::cIGZWin;
using nTSCASCore::cITSCASSystem;
using toolbar::MessageServer;

namespace {

// ---- what the panel listens to ----
constexpr uint32_t kMsgNeighborhoodEntered = 0xba; // data 2: the mode to open; none closes the page
constexpr uint32_t kMsgFlythroughStarting = 0x4d35d7e9;
constexpr uint32_t kMsgFlythroughDone = 0x2d2fa4e5;
constexpr uint32_t kMsgAlbumClosed = 0x4cd707dd;
constexpr uint32_t kMsgCameraMan = 0x6cc07514;     // data 1: 0 while the camera is the player's
constexpr uint32_t kMsgRecorderStatus = 0x2df14dae; // the player accepted what the recorder told; data 1 for the options
constexpr uint32_t kMsgToggleMode = 0x6d1abe6f;    // data 1: the mode; the keys F1, F2, F3 and F5 send it (0x74a3f0)
constexpr uint32_t kMsgClickAndToggleMode = 0x2da4e90f; // the key O, "content browser" (0x74a097)
constexpr uint32_t kMsgSettingChanged = 0xcd878663; // of kCustomContentSetting
constexpr const char *kCustomContentSetting = "allowCustomContent";

// ---- what it sends ----
constexpr uint32_t kMsgShowWelcome = 0xad0cfda4; // to the album
constexpr uint32_t kMsgTakePictureNow = 0xccbf5043;
constexpr uint32_t kMsgCloseAlbum = 0xcd63f35c;
constexpr uint32_t kMsgToggleRecorder = 0x0ccf2ce5;
constexpr uint32_t kMsgToggleNight = 0x0fe3cf23;
constexpr uint32_t kMsgDecorationsAudio = 0xedbeead0; // data 1: whether the decorations are open
// cNHoodOccupantManager hears both (0x2a7670) and applies its occupants' texts, or the effects cube's setting, anew:
// the first when the page of the decorations opens, the second when it closes (0x74b545).
constexpr uint32_t kMsgOccupantTexts = 0x2d5c6e19;
constexpr uint32_t kMsgOccupantFxCube = 0xed5c6df0;

constexpr uint32_t kMsgZoomIn = 0x6d41f7ab, kMsgZoomInDone = 0xed409660;
constexpr uint32_t kMsgZoomOut = 0xad41f8d8, kMsgZoomOutDone = 0xed40965a;
constexpr uint32_t kMsgRotateLeft = 0x0ca29915, kMsgRotateLeftDone = 0x0ca29916;
constexpr uint32_t kMsgRotateRight = 0x4ca2991e, kMsgRotateRightDone = 0x4ca2991f;

// ---- the pages ----
constexpr uint32_t kFamiliesScript = 0x49001004;
constexpr uint32_t kLotsScript = 0x49001003;
constexpr uint32_t kOptionsScript = 0x49001028;
constexpr uint32_t kOptionsClass = 0x57d98e37; // cTSWinProcOptionsPanel
constexpr uint32_t kDecorationsScript = 0x4d517180;

constexpr uint32_t kSoundStart = 1, kSoundStop = 2; // cIGZSndSys::PostEvent
constexpr uint32_t kRotateSound = 0x4dd43128;       // what the sound that goes on while a button is held is known by

constexpr uint32_t kNoFamily = 0xffffffff;

cITSCASSystem *CASSystem() { return CachedService<cITSCASSystem, ts2_rva_10cc8ec, 0x4cf22ab5, 0x2cf22a9b>(); }

cIGZCursorManager *Cursors(Window *window)
{
    return static_cast<cIGZCursorManager *>(static_cast<cIGZWinMgr *>(window->GetWinMgr())->GetCursorManager());
}

Window *ParentOf(Window *window) { return static_cast<Window *>(window->GetParent()); }

void Post(uint32_t type) { nhood_ui::PostMessage(nhood_ui::NewMessage(type)); }
void Send(uint32_t type) { MessageServer()->MessageSend(nhood_ui::NewMessage(type).Get()); }

void SetMergeFlora(bool merge)
{
    static_cast<nTSSG::cINHoodOccupantManager *>(toolbar::SceneSystem()->GetNHoodOccupants())->SetMergeFlora(merge);
}

// The lot dialog; null without the user interface's services.
cITSWinProcLotInfoDialog *LotInfoDialog(const nhood_ui::UIServicesRef &services)
{
    if (services.Get() == nullptr) return nullptr;
    auto *const dialogs = static_cast<cITSUIDialogManager *>(services.Get()->GetService2());
    return dialogs ? dialogs->GetLotInfoDialog() : nullptr;
}

void SetRotateSoundOn(bool on)
{
    auto *const sound = static_cast<cIGZSndSys *>(GetCachedSoundProbe());
    if (sound == nullptr) return;
    if (on) sound->PostEvent(kSoundStart, ts2_rva_10de55c, kRotateSound, 0, 0);
    else sound->PostEvent(kSoundStop, kRotateSound, 0, 0, 0);
}

} // namespace

// ---- life ------------------------------------------------------------------------------------------------------------

cTSWinProcNeighborhoodUCP::cTSWinProcNeighborhoodUCP()
{
    mMessageIds.insert({kMsgNeighborhoodEntered, kMsgCameraMan, nhood_panel::kMsgPickTool, kMsgToggleMode,
                        kMsgClickAndToggleMode, kMsgFlythroughStarting, kMsgFlythroughDone, kMsgAlbumClosed,
                        kMsgRecorderStatus});
}

cTSWinProcNeighborhoodUCP::~cTSWinProcNeighborhoodUCP() noexcept {}

bool cTSWinProcNeighborhoodUCP::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != cITSWinProcNeighborhoodUCP::kIid) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcNeighborhoodUCP *>(this);
    AddRef();
    return true;
}

bool cTSWinProcNeighborhoodUCP::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mMessageIds.AddNotifications(this, nullptr);

    if (!nhood_ui::GameStateController()->GetNeighborhoodInfo()->IsKind567()) {
        LoadPage(ParentOf(mWindow.Get()), kFamiliesScript, cTSWinProcNeighborhoodUCPSubPanelFamilies::kClassId,
                 cITSWinProcNeighborhoodSubPanel::kIid, mFamiliesPage.AsPPVoid());
    }
    LoadPage(ParentOf(mWindow.Get()), kLotsScript, cTSWinProcNeighborhoodUCPSubPanelTools::kClassId,
             cITSWinProcNeighborhoodSubPanel::kIid, mLotsPage.AsPPVoid());
    LoadPage(ParentOf(mWindow.Get()), kOptionsScript, kOptionsClass, cITSWinProcUCPSubPanel::kIID, mOptionsPage.AsPPVoid());
    LoadPage(ParentOf(mWindow.Get()), kDecorationsScript, cTSWinProcNeighborhoodUCPSubPanelCANHObjects::kClassId,
             cITSWinProcNeighborhoodSubPanel::kIid, mDecorationsPage.AsPPVoid());

    mWindow->GetChildInterfaceRecursive(kCustomContentButton, cIGZWinBtn::kIID, mCustomContentButton.AsPPVoid());
    if (mCustomContentButton) mCustomContentButton->GetWindow()->SetFlag(cGZWin::kFlagEnabled, 0);
    if (const toolbar::SettingsManager settings; settings) {
        const GZServiceString key(kCustomContentSetting);
        settings->AddNotification(this, kMsgSettingChanged, &key, nullptr);
    }
    if (cITSMainToolbar *const toolbar = nhood_panel::Toolbar())
        toolbar->SetNeighborhoodPanel(static_cast<cITSWinProcNeighborhoodUCP *>(this));
    return true;
}

bool cTSWinProcNeighborhoodUCP::LoadPage(Window *parent, uint32_t script, uint32_t classId, uint32_t iid, void **page)
{
    if (parent == nullptr || !mWindow) return false;
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(classId, cIGZWinProc::kIid, procedure.AsPPVoid()))) return false;
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    if (!LoadUIScript(script, As<cIGZUnknown>(parent), procedure.Get(), controls.AsOut(), true)) return false;
    auto *const window = As<Window>(controls->GetWindowAt(0));
    if (window) {
        window->SetFlag(cGZWin::kFlagFades, 1);
        window->SetFlag(cGZWin::kFlagRaisable, 1); // only while it takes its place among the windows
        window->MoveNextTo(mWindow.Get(), false);
        window->SetFlag(cGZWin::kFlagRaisable, 0);
        SnapToPanel(window);
    }
    controls->SetOwnsWindows(false);
    cRZAutoRefCount<cITSWinProcNeighborhoodSubPanel> subPanel;
    if (procedure->QueryInterface(cITSWinProcNeighborhoodSubPanel::kIid, subPanel.AsPPVoid())) subPanel->SetWindow(window);
    return procedure->QueryInterface(iid, page);
}

void cTSWinProcNeighborhoodUCP::SnapToPanel(Window *page) { SnapWindowToAnchor(page, mWindow.Get(), kPageAnchor); }

bool cTSWinProcNeighborhoodUCP::OnGenMessage6(Window *, WindowMessage *)
{
    Post(kMsgCloseAlbum);
    TellDecorating(false);
    mWindow = nullptr;
    mFamiliesPage = nullptr;
    mLotsPage = nullptr;
    mOptionsPage = nullptr;
    mDecorationsPage = nullptr;
    mMessageIds.RemoveNotifications(this, nullptr);
    if (const toolbar::SettingsManager settings; settings) {
        const GZServiceString key(kCustomContentSetting);
        settings->RemoveNotification(this, kMsgSettingChanged, &key);
    }
    if (cITSMainToolbar *const toolbar = nhood_panel::Toolbar()) toolbar->SetNeighborhoodPanel(nullptr);
    return true;
}

bool cTSWinProcNeighborhoodUCP::OnGenMessage3(Window *, int32_t)
{
    if (!mWindow) return true;
    if (mFamiliesPage && mFamiliesPage->GetWindow()) SnapToPanel(mFamiliesPage->GetWindow());
    if (mLotsPage && mLotsPage->GetWindow()) SnapToPanel(mLotsPage->GetWindow());
    if (mOptionsPage && mOptionsPage->GetSecond()) SnapToPanel(static_cast<Window *>(mOptionsPage->GetSecond()));
    if (mDecorationsPage && mDecorationsPage->GetWindow()) SnapToPanel(mDecorationsPage->GetWindow());
    const nhood_ui::UIServicesRef services;
    if (cITSWinProcLotInfoDialog *const dialog = LotInfoDialog(services)) dialog->Refresh();
    Post(cTSWinProcNeighborhoodMainMenu::kMsgRecenter);
    return true;
}

// ---- modes -----------------------------------------------------------------------------------------------------------

void cTSWinProcNeighborhoodUCP::Show()
{
    if (mWindow) mWindow->SetVisible(1);
}

void cTSWinProcNeighborhoodUCP::Hide()
{
    if (mWindow) mWindow->Hide();
}

void cTSWinProcNeighborhoodUCP::TellDecorating(bool decorating)
{
    Post(decorating ? kMsgOccupantTexts : kMsgOccupantFxCube);
}

void cTSWinProcNeighborhoodUCP::SetMode(uint32_t mode)
{
    if (mMode == kDecorationsMode && mode <= kOptionsMode) {
        Cursors(mWindow.Get())->SetCurrentCursorById(cRZCursorManager::kWait);
        SetMergeFlora(true);
        Cursors(mWindow.Get())->SetCurrentCursorById(cRZCursorManager::kArrow);
    }
    if ((mMode == kDecorationsMode || mode == kDecorationsMode) && MessageServer()) {
        const auto message = nhood_ui::NewMessage(kMsgDecorationsAudio);
        message->SetData1(mode == kDecorationsMode);
        nhood_ui::PostMessage(message);
    }
    mMode = mode;

    if (mWindow) {
        nhood_panel::SetButtonOn(mWindow.Get(), kFamiliesButton, mode == kFamiliesMode);
        nhood_panel::SetButtonOn(mWindow.Get(), kStudentsButton, mode == kFamiliesMode);
        nhood_panel::SetButtonOn(mWindow.Get(), kLotsButton, mode == kLotsMode);
        nhood_panel::SetButtonOn(mWindow.Get(), kOptionsButton, mode == kOptionsMode);
        nhood_panel::SetButtonOn(mWindow.Get(), kDecorationsButton, mode == kDecorationsMode);
        nhood_panel::SetButtonOn(mWindow.Get(), kAlbumButton, mode == kStorytellingMode);
        cITSGameStateController *const states = nhood_ui::GameStateController();
        nhood_panel::EnableChild(mWindow.Get(), kFamiliesButton,
                                 !states->GetNeighborhoodInfo()->IsKind567() && !states->IsLotFlagsLocked());
        if (mFamiliesPage) mFamiliesPage->SetShown(mode == kFamiliesMode);
        if (mLotsPage) mLotsPage->SetShown(mode == kLotsMode);
        if (mOptionsPage) mOptionsPage->SetShown(mode == kOptionsMode);
        if (mDecorationsPage) mDecorationsPage->SetShown(mode == kDecorationsMode);
        TellDecorating(mode == kDecorationsMode);
    }

    if (mode == kNoMode || mode == kStorytellingMode || mode == kLotsMode) {
        if (cITSMainToolbar *const toolbar = nhood_panel::Toolbar()) toolbar->SelectTool(nhood_panel::kMoveInTool, nullptr);
    }
}

void cTSWinProcNeighborhoodUCP::HidePages()
{
    if (mFamiliesPage) mFamiliesPage->SetShown(false);
    if (mLotsPage) mLotsPage->SetShown(false);
    if (mOptionsPage) mOptionsPage->SetShown(false);
    if (mDecorationsPage) mDecorationsPage->SetShown(false);
}

void cTSWinProcNeighborhoodUCP::ShowNameBar(bool shown)
{
    nhood_panel::ShowChild(ParentOf(mWindow.Get()), kNameBar, shown);
}

// ---- buttons ---------------------------------------------------------------------------------------------------------

bool cTSWinProcNeighborhoodUCP::OnCommand(Window *window, WindowMessage *message)
{
    switch (message->param1) {
    case nhood_panel::kCommandButtonClick: return OnButtonClick(window, message);
    case nhood_panel::kCommandButtonToggled: return OnButtonToggled(window, message);
    case nhood_panel::kCommandButtonHeld: return OnButtonHeld(window, message);
    default: return false;
    }
}

bool cTSWinProcNeighborhoodUCP::OnButtonClick(Window *, WindowMessage *message)
{
    const nhood_ui::UIServicesRef services;
    if (cITSWinProcLotInfoDialog *const dialog = LotInfoDialog(services)) dialog->Close();

    // A page's button opens it, or closes it when it is open.
    const auto toggle = [this](uint32_t mode) { SetMode(mMode == mode ? kNoMode : mode); };
    switch (static_cast<uint32_t>(message->param2)) {
    case kFamiliesButton:
    case kStudentsButton: toggle(kFamiliesMode); return true;
    case kLotsButton: toggle(kLotsMode); return true;
    case kOptionsButton: toggle(kOptionsMode); return true;
    case kDecorationsButton:
        if (mMode != kDecorationsMode) SetMergeFlora(false); // so that single trees can be picked
        toggle(kDecorationsMode);
        return true;
    case kCustomContentButton: return true;
    case kAlbumButton: Post(kMsgShowWelcome); return true;
    case kTakePictureButton: Post(kMsgTakePictureNow); return false;
    case kRecorderButton: Post(kMsgToggleRecorder); return false;
    case kNightButton: Send(kMsgToggleNight); return false;
    default: return false;
    }
}

bool cTSWinProcNeighborhoodUCP::OnButtonHeld(Window *, WindowMessage *message)
{
    const bool isDown = message->param3 != 0;
    uint32_t type;
    switch (static_cast<uint32_t>(message->param2)) {
    case kZoomInButton:
        if (isDown) toolbar::PlayButtonSound(ts2_rva_10de560);
        type = isDown ? kMsgZoomIn : kMsgZoomInDone;
        break;
    case kZoomOutButton:
        if (isDown) toolbar::PlayButtonSound(ts2_rva_10de564);
        type = isDown ? kMsgZoomOut : kMsgZoomOutDone;
        break;
    case kRotateLeftButton:
        SetRotateSoundOn(isDown);
        type = isDown ? kMsgRotateLeft : kMsgRotateLeftDone;
        break;
    case kRotateRightButton:
        SetRotateSoundOn(isDown);
        type = isDown ? kMsgRotateRight : kMsgRotateRightDone;
        break;
    default: return false;
    }
    if (MessageServer() == nullptr) return false;
    Post(type);
    return true;
}

// ---- messages --------------------------------------------------------------------------------------------------------

// The family Create-a-Sim was left with: selected on its page and described, unless it has a home already.
void cTSWinProcNeighborhoodUCP::SelectNewFamily()
{
    const uint32_t familyId = CASSystem()->GetEditedSimId();
    CASSystem()->SetEditedSimId(kNoFamily);
    if (!mFamiliesPage || familyId == kNoFamily) return;
    auto *const families = static_cast<cITSFamilyManager *>(static_cast<void *>(TSGlobals()->GetFamilyManager()));
    if (families == nullptr) return;
    cITSFamily *const family = families->GetFamily(static_cast<int32_t>(familyId));
    if (family == nullptr || family->GetHomeLot() != 0) return;
    cRZAutoRefCount<cITSWinProcNeighborhoodUCPSubPanelFamilies> page;
    if (!mFamiliesPage->QueryInterface(cITSWinProcNeighborhoodUCPSubPanelFamilies::kIid, page.AsPPVoid())) return;
    page->SetFamilyToSelect(familyId);
    const auto message = nhood_ui::NewMessage(cTSWinProcFamilyCatalog::kMsgDescribeFamily);
    message->SetData1(0);
    message->SetData2(familyId);
    nhood_ui::PostMessage(message);
}

void cTSWinProcNeighborhoodUCP::OnFlythroughStarting()
{
    ParentOf(mWindow.Get())->SetFlag(cGZWin::kFlagIgnoresMouse, 1);
    Cursors(mWindow.Get())->HideCursor();
    mWindow->Hide();
    ShowNameBar(false);
    HidePages();
}

void cTSWinProcNeighborhoodUCP::OnAlbumClosed()
{
    Send(cTSWinProcMain::kMsgTransitionOver);
    if (!mWindow || mWindow->IsVisible()) return;
    mWindow->SetVisible(1);
    ShowNameBar(true);
    SetMode(mMode);
}

void cTSWinProcNeighborhoodUCP::PlaceOccupant(uint32_t occupant)
{
    const cRZAutoRefCount<cRZVariant> argument(new cRZVariant(occupant));
    if (cITSMainToolbar *const toolbar = nhood_panel::Toolbar())
        toolbar->SelectTool(cTSUserToolPlopNeighborhoodObject::kClassId, argument.Get());
}

bool cTSWinProcNeighborhoodUCP::DoMessage(void *message)
{
    auto *const unknown = static_cast<cIGZUnknown *>(message);
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (unknown == nullptr || !unknown->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid())) return false;
    switch (standard->GetType()) {
    case kMsgNeighborhoodEntered:
        if (!standard->HasData2()) {
            SetMode(kNoMode);
            return true;
        }
        if (standard->GetData2() == kFamiliesMode) SelectNewFamily();
        SetMode(standard->GetData2());
        return true;

    case kMsgFlythroughStarting:
        OnFlythroughStarting();
        return false;
    case kMsgFlythroughDone: return OnNeighborhoodEntered();

    case kMsgClickAndToggleMode:
        if (mWindow->IsVisible()) {
            WindowMessage click{};
            click.id = WindowMessage::kCommand;
            click.param1 = nhood_panel::kCommandButtonClick;
            click.param2 = kCustomContentButton;
            OnButtonClick(mWindow.Get(), &click);
        }
        [[fallthrough]];
    case kMsgToggleMode:
        if (mWindow->IsVisible()) SetMode(mMode == standard->GetData1() ? kNoMode : standard->GetData1());
        return false;

    case kMsgRecorderStatus: {
        const uint32_t status = standard->GetData1();
        if (static_cast<uint8_t>(mOptionsPage->UnidentifiedPanel11(status)) != 0) {
            SetMode(kOptionsMode);
            mOptionsPage->UnidentifiedPanel12(status);
        }
        return false;
    }

    case kMsgAlbumClosed:
        OnAlbumClosed();
        return true;

    case kMsgCameraMan:
        if (standard->GetData1() == 0) {
            mWindow->Hide();
            SetMode(kNoMode);
        } else {
            mWindow->SetVisible(1);
        }
        return true;

    case nhood_panel::kMsgPickTool:
        switch (standard->GetData1()) {
        case nhood_panel::kMoveInTool:
            if (cITSMainToolbar *const toolbar = nhood_panel::Toolbar())
                toolbar->SelectTool(nhood_panel::kMoveInTool, nullptr);
            return true;
        case cTSUserToolPlopNeighborhoodObject::kClassId:
            PlaceOccupant(standard->GetData2());
            return false;
        default: return false;
        }

    case kMsgSettingChanged:
        if (standard->HasData2() && mCustomContentButton)
            mCustomContentButton->GetWindow()->SetFlag(cGZWin::kFlagEnabled, 0);
        return true;

    default: return false;
    }
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcNeighborhoodUCPAdapters;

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
bool __fastcall Adapters::OnGenMessage3(Self *self, void *, Window *window, int32_t param1)
{
    return self->Self::OnGenMessage3(window, param1);
}
bool __fastcall Adapters::OnCommand(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
bool __fastcall Adapters::OnButtonClick(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}
bool __fastcall Adapters::OnButtonHeld(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnButtonHeld(window, message);
}
void __fastcall Adapters::SetMode(Face *face, void *, uint32_t mode) { static_cast<Self *>(face)->Self::SetMode(mode); }
void __fastcall Adapters::Show(Face *face) { static_cast<Self *>(face)->Self::Show(); }
void __fastcall Adapters::Hide(Face *face) { static_cast<Self *>(face)->Self::Hide(); }
bool __fastcall Adapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<Self *>(face)->Self::DoMessage(message);
}
