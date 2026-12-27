// cTSUISimEditor (ui/cTSUISimEditor.h): what comes to the window: the controls' commands, the mouse and the keyboard, the
// framework's messages and the ticks. Built /O1 as the game's.
#include "ui/cTSUISimEditor.h"

#include "gz/cGZTimerService.h"
#include "gz/cRZCursor.h"
#include "gz/cRZKeyboard.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZCOM.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/cRZIniFile.h" // TrimBoth
#include "rz/TopCallersA.h" // SetWindowEnabled
#include "sg/SgSystemService.h" // GetCachedStateService
#include "sg/cCameraCreateASimController.h"
#include "sg/cITSCameraControllerManager.h"
#include "sg/cITSSGSystem.h"
#include "ts/cTSNeighbor.h"
#include "ui/NeighborhoodPreviewParts.h" // WindowManagerRef, UIServicesRef, IsChildEnabled
#include "ui/WindowCollector.h"
#include "ui/cIGZWinFlatRect.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSMainToolbarInternal.h"
#include "ui/cTSUICASComponent.h"
#include "ui/cTSUICASComponentPetCoatColors.h"
#include "ui/cTSUINotificationService.h"
#include "ui/cTSUISimEditorParts.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSWinProcCASSimChooserHead.h"
#include "ui/cTSWinProcFamilyTree.h"
#include "ui/cTSWinProcNeighborhoodUCP.h" // the zoom buttons' sounds
#include "ui/cTSWinProcPlaceLotDialog.h"  // IsValidLotName

using namespace sim_editor;
using nhood_preview::IsChildEnabled;
using nhood_preview::UIServicesRef;
using nhood_preview::WindowManagerRef;
using nTSUICAS::cITSUICASComponent;

namespace {

// Messages of the window: a control is held or let go (param2 the button, param3 whether it is down), and a key that no
// window has taken (param3 the key's own message).
constexpr int32_t kButtonHeld = 0x287259f8;
constexpr uint32_t kKeyMessage = 0x1a;

constexpr int32_t kKeyTab = 9;
constexpr int32_t kKeyDebugOff = 'M', kKeyDebugOn = 'N'; // with Shift, and the cheats on
constexpr int32_t kModifiers = cRZKeyboard::kModShift | cRZKeyboard::kModControl | cRZKeyboard::kModMenu;

constexpr uint32_t kTurnCursor = 0x1b; // over the Sim

constexpr const char *kLeaveDelayProperty = "kNumMillisecondsAfterSnapshotSaveDelay";

using ChooserHead = cTSWinProcCASSimChooserHead;
using CreateASimCamera = nTSSG::cCameraCreateASimController;

cITSCameraControllerManager *Cameras()
{
    return static_cast<cITSCameraControllerManager *>(static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService())->GetViewService());
}

void ShowMouseCursor()
{
    const WindowManagerRef windows;
    CursorsOf(windows.Get())->ShowCursor();
}

uint32_t TimerTime()
{
    cRZAutoRefCount<cIGZTimerService> timer;
    QueryServiceInto<cGZTimerService::kServiceId, cIGZTimerService::kIid>(timer.AsPPVoid());
    return timer->GetTime();
}

void TickComponent(cITSUICASComponent *component, uint32_t counter)
{
    if (component && component->IsActive()) component->Update(counter);
}

} // namespace

// ---- the window's messages ----

bool cTSUISimEditor::DoMessage(cGZMessage *message)
{
    const WindowMessage &what = *AsWindowMessage(message);
    const cRZAutoRefCount<cITSCameraControllerManager> cameras(Cameras());
    bool done = false;
    if (what.id == WindowMessage::kCommand) {
        done = OnCommand(what);
    } else if (what.id == kKeyMessage) {
        const auto *const key = reinterpret_cast<const WindowMessage *>(what.param3);
        done = key && key->id == WindowMessage::kKeyDown && OnShortcut(*key);
    } else {
        done = !mShowsFamily && cameras && cameras->TranslateInput(reinterpret_cast<const nGZEvent::cInputRecord *>(message));
    }
    return done || cTSUIWinHandler::DoMessage(message);
}

// True when nothing else is to be done with the command.
bool cTSUISimEditor::OnCommand(const WindowMessage &message)
{
    const uint32_t sender = message.param2;
    switch (static_cast<uint32_t>(message.param1)) {
    case cITSWinProcRequiredText::kCommandTextChanged:
        if (message.param3) OnTextChanged(sender, reinterpret_cast<cITSWinProcRequiredText *>(message.param3));
        break;
    case kButtonClicked: RecordNameChanges(); break;
    case kButtonHeld: return OnHoldButton(sender, message.param3 != 0);

    // The panels of a pet's features.
    case nTSUICAS::cTSUICASComponent::kPanelClosed:
        if (sender == kPetHeadPanel) {
            ShowPetHeadBin(false);
            OpenPetFeaturePanel();
        }
        break;
    case nTSUICAS::cTSUICASComponentPetCoatColors::kCloseRequested:
        if (sender == kPetFeaturePanel) ShowPetHeadBin(true);
        break;

    // The family's Sims.
    case ChooserHead::kCommandEditSim:
        if (sender != 0) {
            SelectSim(sender);
            if (mShowsFamily) EditSelectedSim();
        }
        break;
    case ChooserHead::kCommandDeleteSim:
        if (sender != 0) {
            SelectSim(sender);
            OnDeleteSim(kDeleteButton);
        }
        break;
    case ChooserHead::kCommandNewSim: OnCreateSim(0, kEditorHuman); break;
    case ChooserHead::kCommandMakeBaby: OnCreateSim(kMakeBabyChoice, kEditorHuman); break;
    case ChooserHead::kCommandNewDog: OnCreateSim(0, kEditorLargeDog); break;
    case ChooserHead::kCommandNewCat: OnCreateSim(0, kEditorCat); break;
    case cTSWinProcFamilyTree::kTiesAccepted: OnRelationshipsChanged(sender); break;
    default: break;
    }
    return false;
}

void cTSUISimEditor::OnTextChanged(uint32_t fieldId, cITSWinProcRequiredText *field)
{
    if (fieldId != kDescriptionField && fieldId != kFirstNameField && fieldId != kLastNameField && fieldId != kFamilyNameField)
        return;
    cRZString text;
    field->GetText(&text);
    rzini::TrimBoth(text);
    switch (fieldId) {
    case kDescriptionField: SetSimDescription(text.ToChar()); break;
    case kFirstNameField: SetSimFirstName(text.ToChar()); break;
    case kLastNameField: SetSimLastName(text.ToChar()); break;
    case kFamilyNameField: SetFamilyName(text); break;
    }
}

void cTSUISimEditor::SetFamilyName(const cRZString &name)
{
    mFamilyName.mString = name.mString;
    if (IsValidLotName(&mFamilyName)) mFamily->SetName(&mFamilyName);
    if (mMode != kYoungAdultMode) {
        for (const auto &[id, sim] : mSims) {
            if (!sim.mNeighbor || !sim.mNeighbor->GetPersonData()) continue;
            CatalogOf(sim)->SetFamilyName(&mFamilyName);
        }
    }
    if (mChooser) mChooser->Update();
}

// The buttons over the Sim act for as long as they are held.
bool cTSUISimEditor::OnHoldButton(uint32_t buttonId, bool pressed)
{
    uint32_t message;
    switch (buttonId) {
    case kTurnClockwiseButton: QueueEvent(pressed ? kRotateSimClockwise : kRotateSimStop, 0); return false;
    case kTurnCounterClockwiseButton: QueueEvent(pressed ? kRotateSimCounterClockwise : kRotateSimStop, 0); return false;
    case kZoomInButton:
        if (pressed) toolbar::PlayButtonSound(ts2_rva_10de560);
        message = pressed ? CreateASimCamera::kMessageZoomIn : CreateASimCamera::kMessageZoomStop;
        break;
    case kZoomOutButton:
        if (pressed) toolbar::PlayButtonSound(ts2_rva_10de564);
        message = pressed ? CreateASimCamera::kMessageZoomOut : CreateASimCamera::kMessageZoomStop2;
        break;
    default: return false;
    }
    cIGZMessageServer2 *const server = toolbar::MessageServer();
    if (!server) return false;
    server->MessagePost(toolbar::NewMessage(message).Get(), false);
    return true;
}

bool cTSUISimEditor::OnShortcut(const WindowMessage &key)
{
    if ((key.param2 & kModifiers) == cRZKeyboard::kModShift && (key.param1 == kKeyDebugOff || key.param1 == kKeyDebugOn)) {
        if (!TSGlobals()->TestingCheatsEnabled()) return false;
        ShowDebugMode(key.param1 == kKeyDebugOn);
        return true;
    }
    return key.param1 == kKeyTab && key.param2 == 0 && FocusPreviousField();
}

void cTSUISimEditor::ShowDebugMode(bool on)
{
    const bool changed = ShowsHiddenContent() != on;
    SetShowsHiddenContent(on);
    if (!changed) return;
    const UIServicesRef services;
    auto *const notifications = static_cast<cITSUINotificationService *>(services->GetService0());
    if (!notifications) return;
    // DEVIATION(prose): the game's two sentences, in words of our own.
    const cRZString text(ShowsHiddenContent()
                             ? "Create-a-Sim debugging is on: the panels list hidden skin tones, clothes and hair and the "
                               "collections that come with the game, and tooltips tell more about the clothes."
                             : "Create-a-Sim debugging is off.");
    notifications->CreateTextNotification(1, &text, nullptr, 0);
}

// The Tab key: to the text field before the one with the focus, in the windows' order, and from the first to the last.
bool cTSUISimEditor::FocusPreviousField()
{
    WindowCollector fields;
    fields.mWanted = static_cast<ifaces::cIGZWin *>(WindowManager()->GetFocus());
    fields.mIid = cIGZWinTextEdit::kIID;
    fields.CollectBelow(Self());
    if (fields.mWantedIndex < 0) return false;
    const size_t place = fields.mWantedIndex == 0 ? fields.mFound.size() : fields.mWantedIndex;
    ifaces::cIGZWin *const previous = fields.mFound[place - 1];
    WindowManager()->SetFocus(previous);
    cRZAutoRefCount<cIGZWinTextEdit> edit;
    if (previous->QueryInterface(cIGZWinTextEdit::kIID, edit.AsPPVoid())) edit->SetSelection(0, edit->GetTextLength());
    return true;
}

// ---- the mouse ----

// The window over the Sim: the drag starts there, and this window has the mouse until its end.
bool cTSUISimEditor::FilterMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!window || window->GetID() != kRotationWindow) return false;
    if (message->id == WindowMessage::kMouseEnter) {
        window->SetCursor(mShowsFamily ? nullptr : CursorsOf(WindowManager())->GetCursor(kTurnCursor), true);
        return false;
    }
    if (message->id != WindowMessage::kMouseDown || mShowsFamily || mRotatesSim) return false;

    int32_t x = message->param1, y = message->param2;
    window->ConvertPointTo(Self(), &x, &y);
    mDragStartX = mMouseX = x;
    mDragStartY = mMouseY = y;
    SetCapture();
    const WindowManagerRef windows;
    CursorsOf(windows.Get())->HideCursor();
    mRotatesSim = true;
    mDragsSim = true;
    return true;
}

bool cTSUISimEditor::OnMouseMove(int32_t x, int32_t y, uint32_t)
{
    if (!HasCapture()) return false;
    const int32_t moved = x - mMouseX;
    mMouseX = x;
    mMouseY = y;
    if (mDragsSim && !mShowsFamily) RotateSim(static_cast<float>(moved) * mDragSpeed);
    return true;
}

// The cursor was away during the drag: it comes back where it was.
bool cTSUISimEditor::OnMouseUp(int32_t, int32_t, uint32_t)
{
    mDragsSim = false;
    if (!HasCapture()) return false;
    ReleaseCapture();
    if (mShowsFamily) return false;
    const WindowManagerRef windows;
    int32_t x = mDragStartX, y = mDragStartY;
    AddOffset(&x, &y);
    windows->ScaleUp(&x, &y);
    windows->SetCursorPos(x, y);
    CursorsOf(windows.Get())->ShowCursor();
    mRotatesSim = false;
    return true;
}

bool cTSUISimEditor::OnCaptureChanged(ifaces::cIGZWin *oldCapture, ifaces::cIGZWin *)
{
    if (oldCapture != Self() || mShowsFamily) return false;
    ShowMouseCursor();
    mRotatesSim = false;
    return true;
}

// Where no other window of the editor's is, the lot can be seen and clicked.
bool cTSUISimEditor::IsBufferPixelTransparent(int32_t x, int32_t y)
{
    ChildList *const children = LockChildren();
    ifaces::cIGZWin *found = nullptr;
    if (!children->windows.empty()) AddOffset(&x, &y);
    for (ifaces::cIGZWin *const child : children->windows) {
        if (!child->IsFlagSet(kFlagVisible)) continue;
        found = static_cast<ifaces::cIGZWin *>(child->FindVisibleWindowAt(x, y));
        if (found == mMainWindow.Get() || found == Self()) found = nullptr;
        if (found) break;
    }
    UnlockChildren(children);
    return !found;
}

bool cTSUISimEditor::Draw()
{
    if (!mMainWindow || mSaveState != kNotSaving) return true;
    ifaces::cIGZWin *const game = GetMainWindow();
    if (!game || !mFamily) return true;
    if (mMainWindow->GetWidth() != GetWidth() || mMainWindow->GetHeight() != GetHeight()) {
        const int32_t height = mMainWindow->GetHeight();
        SetSize(mMainWindow->GetWidth(), height);
    }
    const int32_t *const area = GetScreenAreaPtr();
    const int32_t left = area[0], bottom = area[3];
    if (left != 0 || bottom != game->GetBottom()) MoveTo(0, game->GetBottom() - GetHeight());
    return true;
}

// ---- the framework's messages ----

bool cTSUISimEditor::DoMessage(void *data)
{
    cRZAutoRefCount<cIGZMessage2Standard> message;
    static_cast<cIGZUnknown *>(data)->QueryInterface(cIGZMessage2Standard::kIid, message.AsPPVoid());
    if (!message) return false;
    const bool canTurn = !mDragsSim && !mSims.empty() && !mShowsFamily;
    switch (message->GetType()) {
    case kMsgDisplayModeChanged:
        if (!mMainWindow) return false;
        DropScriptWindows();
        DestroyChildren();
        SetUp();
        mMainTabs.Select(kOptionsTab, true, true);
        return true;

    case kMsgStartTurning:
        if (!canTurn || mRotatesSim) return false;
        mRotatesSim = true;
        switch (static_cast<int32_t>(message->GetData1())) {
        case 1: return QueueEvent(kRotateSimClockwise, 0);
        case -1: return QueueEvent(kRotateSimCounterClockwise, 0);
        default: return false;
        }
    case kMsgStopTurning: {
        if (!canTurn || !mRotatesSim) return false;
        const bool queued = QueueEvent(kRotateSimStop, 0);
        mRotatesSim = false;
        return queued;
    }

    case kMsgUndo:
        if (!IsEnabled()) return false;
        RecordNameChanges();
        return !mShowsFamily && Undo(1, 1, 0);
    case kMsgRedo:
        if (!IsEnabled()) return false;
        RecordNameChanges();
        return !mShowsFamily && Redo();
    default: return false;
    }
}

// ---- the ticks ----

bool cTSUISimEditor::TickEditor(uint32_t counter)
{
    if (!mFamily) return true;
    ShowUndoButtons();
    if (!mShowsFamily) {
        ShowChanges();
        TickComponents(counter);
    }
    CheckFamily(false);
    RunNextEvent();
    AdvanceSaving();
    return true;
}

void cTSUISimEditor::ShowUndoButtons()
{
    const SimEditorData *const sim = GetEditedSim();
    const bool canUndo = !mShowsFamily && CountUndoSteps(sim) > 1;
    const bool canRedo = !mShowsFamily && CountRedoSteps(sim) != 0;
    const auto enable = [this](uint32_t buttonId, bool on) {
        if (IsChildEnabled(Self(), buttonId) != on) SetWindowEnabled(Self(), buttonId, on);
    };
    enable(kUndoButton, canUndo);
    enable(kRedoButton, canRedo);
    enable(kPetUndoButton, canUndo);
    enable(kPetRedoButton, canRedo);
}

void cTSUISimEditor::ShowChanges()
{
    if (GetChanges() == kChangedEverything) {
        NotifyChanges(true);
        Refresh(true, true);
    } else if (GetChanges() & (kChangedSkinTone | kChangedHairTone)) {
        Refresh(false, true);
    } else if (GetChanges() & (kChangedPersonData | kChangedClothes)) {
        DressModel();
    }
}

void cTSUISimEditor::TickComponents(uint32_t counter)
{
    TickComponent(Query<cITSUICASComponent>(OpenPanel()).Get(), counter);
    const auto tick = [this, counter](uint32_t panelId) {
        TickComponent(QueryChild<cITSUICASComponent>(mMainWindow.Get(), panelId).Get(), counter);
    };
    tick(kBabyPanel);
    if (GetSpecies() == kEditorHuman) {
        tick(kSimBinPanel);
        tick(kSkinTonePanel);
    } else {
        tick(kPetHeadPanel);
    }
}

// Leaving the family with a picture: the camera's flash goes off once the windows are away, the screen goes dark, and
// after a moment the neighbourhood is loaded.
void cTSUISimEditor::AdvanceSaving()
{
    switch (mSaveState) {
    case kNotSaving: break;
    case kDropThumbnail: {
        const UIServicesRef services;
        if (auto *const thumbnails = services ? static_cast<cITSUIThumbnailService *>(services->GetService3()) : nullptr) {
            thumbnails->RemoveFamilyThumbnail(mFamily->GetFamilyId());
            cRZAutoRefCount<cIGZBuffer> made; // asked for, so that it is made now
            thumbnails->GetFamilyThumbnail(mFamily->GetFamilyId(), cIGZBuffer::kIid, made.AsPPVoid());
        }
        mSaveState = kFlash;
        break;
    }
    case kFlash:
        toolbar::PlayButtonSound(ts2_rva_10de5a4);
        if (mMainWindow) mMainWindow->Hide();
        if (mCameraFlash) mCameraFlash->StartEffect(0);
        mSaveState = kFlashing;
        break;
    case kFlashing:
        if (mCameraFlash && mCameraFlash->IsEffectRunning()) break;
        mSaveState = kLeave;
        if (mCameraFlash) {
            if (const uint32_t delay = mProperties.GetNumber(kLeaveDelayProperty, false)) {
                mLeaveTime = TimerTime() + delay;
                mSaveState = kDark;
            }
        }
        AddDarkScreen();
        break;
    case kDark:
        if (TimerTime() >= mLeaveTime) mSaveState = kLeave;
        break;
    case kLeave:
        LeaveFamily(true);
        mSaveState = kNotSaving;
        break;
    }
}

void cTSUISimEditor::AddDarkScreen()
{
    cRZAutoRefCount<cIGZWinFlatRect> screen;
    GZCOM()->GetClassObject(cIGZWinFlatRect::kClassID, cIGZWinFlatRect::kIID, screen.AsPPVoid());
    if (!screen) return;
    InsertChild(As<ifaces::cIGZWin>(screen->GetWindow()));
    const WindowManagerRef windows;
    auto *const game = static_cast<ifaces::cIGZWin *>(windows->GetMainWindow());
    const int32_t height = game->GetHeight();
    screen->GetWindow()->SetSize(game->GetWidth(), height);
    screen->SetBackgroundColor(0, 0, 0);
}
