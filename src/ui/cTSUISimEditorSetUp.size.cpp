// cTSUISimEditor (ui/cTSUISimEditor.h): making the editor and its window: the script, the panels' components, and which
// button and tab does what. Built /O1 as the game's.
#include "ui/cTSUISimEditor.h"

#include "gz/LoadUIScript.h"
#include "gz/cGZDrawContextRenderToHardware.h" // ts2_rva_105f810
#include "gz/cGZMessageServer2.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZWinProc.h"
#include "gz/cIGZWinScrollbar2.h"
#include "gz/cRZCursor.h"
#include "rz/RZMessageServer.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/TopCallersA.h" // SetWindowEnabled
#include "rz/cRZMessage2Standard.h"
#include "ts/cITSGameStateController.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSSimulator.h"
#include "ui/GZWinHelpers.h"
#include "ui/NeighborhoodPreviewParts.h" // WindowManagerRef, UIServicesRef
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSUICASComponent.h"
#include "ui/cTSUISimEditorParts.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSWinProcCASSimChooser.h"
#include "ui/cTSWinProcMain.h"
#include "ui/cTSWinProcPopup.h" // SnapWindowToAnchor
#include "ui/cTSWinProcRequiredText.h"
#include "ui/cTSWinProcUCPSubPanel.h"

#include <iterator>

using namespace sim_editor;
using nhood_preview::UIServicesRef;
using nhood_preview::WindowManagerRef;
using nTSUICAS::cITSUICASComponent;

namespace {

constexpr uint32_t kMainScript = 0xcb980e50, kOptionsScript = 0xcb980f00;
constexpr uint32_t kOptionsClass = 0x57d98e37; // cTSWinProcOptionsPanel
constexpr uint32_t kChooserWindow = 0x4bdeffab, kChooserAnchor = 0x4bdeffac;
constexpr uint32_t kPanelsAnchor = 0xaaaa; // of the windows that come with scripts of their own
constexpr uint32_t kPanelsFrame = 0xccb7bd6a; // in the humans' panels and in the pets'
constexpr uint32_t kOptionsNeighbor = 0x6cb7ea1a; // the options' panel goes behind it

constexpr uint32_t kHeadBin = 2; // cITSUICASPetBin::SetBinKind

constexpr float kDefaultDragSpeed = 0.01f;

// The game leaves for the neighbourhood: a global of the simulation is the family being made.
constexpr int16_t kEditedFamilyGlobal = 9;

constexpr uint32_t kUniversity = 2; // a neighbourhood's kind

// A child of the window itself, not of a child: its interface T, or null.
template <class T> cRZAutoRefCount<T> QueryOwnChild(ifaces::cIGZWin *window, uint32_t id, uint32_t iid)
{
    cRZAutoRefCount<T> found;
    window->GetChildInterface(id, iid, found.AsPPVoid());
    return found;
}

// Makes a text field one that has to be filled in; `target` is told what is typed. Null when there is no such field.
cRZAutoRefCount<cITSWinProcRequiredText> AddRequiredText(ifaces::cIGZWin *window, uint32_t fieldId, cGZWin *target)
{
    cRZAutoRefCount<cITSWinProcRequiredText> text;
    const auto field = GenericChild(window, fieldId);
    if (!field) return text;
    GZCOM()->GetClassObject(cTSWinProcRequiredText::kClassId, cITSWinProcRequiredText::kIid, text.AsPPVoid());
    if (text) {
        field->SetWinProc(static_cast<cIGZWinProc *>(text->AsWinProc()));
        text->SetTarget(target);
    }
    return text;
}

// Puts a window in front of its siblings, also when it does not come there by itself.
void MoveToFront(ifaces::cIGZWin *window)
{
    window->SetFlag(cGZWin::kFlagRaisable, true);
    window->BringToFront();
    window->SetFlag(cGZWin::kFlagRaisable, false);
}

} // namespace

cTSUISimEditor::cTSUISimEditor() : cTSUISimEditorBase(kFeatureBodyParts)
{
    for (const uint32_t id : {kMsgStartTurning, kMsgStopTurning, kMsgUndo, kMsgRedo, kMsgDisplayModeChanged})
        mMessageIds.insert(id);
}

cTSUISimEditor::~cTSUISimEditor() noexcept { cTSUISimEditor::Teardown(); }

cITSUISimEditor *__cdecl cTSUISimEditor::Create() { return new cTSUISimEditor; }

bool cTSUISimEditor::QueryInterface(uint32_t riid, void **out)
{
    if (riid != cITSUISimEditor::kIid) return cTSUIWinHandler::QueryInterface(riid, out);
    if (!out) return false;
    *out = static_cast<cITSUISimEditor *>(this);
    AddRef();
    return true;
}

// ---- in and out of the game's user interface ----

bool cTSUISimEditor::Activate()
{
    if (IsActivated()) return true;
    cTSUIWinHandler::Activate();
    ShowUICursor(cRZCursorManager::kWait);
    cTSUISimEditorBase::Init();

    if (cITSGlobals *const globals = TSGlobals()) {
        if (auto *const state = As<cITSGameStateController>(globals->GetGameStateController()))
            if (cITSNeighborhoodInfo *const neighborhood = state->GetNeighborhoodInfo())
                mMode = neighborhood->GetKind() == kUniversity ? kYoungAdultMode : kFamilyMode;
    }
    if (!SetUp()) return false;

    const cRZString caption("CAS");
    SetCaption(&caption);
    if (const UIServicesRef services; services) services->AddTickService(static_cast<cITSUIService *>(this));
    mMessageIds.AddNotifications(this, nullptr);
    return true;
}

bool cTSUISimEditor::Teardown()
{
    const WindowManagerRef windows;
    windows->SetDesignHeight(ts2_rva_105f808);
    if (!IsActivated()) return true;

    DropScriptWindows();
    if (cITSGlobals *const globals = TSGlobals(); mFamily && globals && globals->GetFamilyManager()) {
        mFamily->SetHomeLot(0);
        std::list<int32_t> simIds; // RemoveSim changes the family's list
        for (const auto &[id, sim] : mSims) simIds.push_back(sim.mSimId);
        for (const int32_t id : simIds) RemoveSim(id);
        As<cITSFamilyManager>(globals->GetFamilyManager())->RemoveFamily(mFamily.Get());
    }
    mFamily = nullptr;
    if (auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB())) toolbar->SetUnidentifiedD8(nullptr);

    for (cTSUITabGroup *const tabs : {&mMainTabs, &mPanelTabs, &mGenderTabs, &mAgeTabs, &mFitnessTabs, &mSkinToneTabs,
                                      &mPetAgeTabs, &mPetGenderTabs, &mPetSpeciesTabs})
        tabs->Reset();
    mSims.clear();
    mHistories.clear();
    mPanels.clear();

    if (const UIServicesRef services; services) services->RemoveTickService(static_cast<cITSUIService *>(this));
    if (cITSGlobals *const globals = TSGlobals(); globals && globals->GetNeighborManager()) {
        ifaces::cITSNeighborManager *const neighbors = globals->GetNeighborManager();
        for (const auto &neighbor : mRemovedNeighbors) As<cITSNeighborManager>(neighbors)->RemoveNeighbor(neighbor.Get());
        mRemovedNeighbors.clear();
    }
    mMessageIds.RemoveNotifications(this, nullptr);
    cTSUISimEditorBase::Shutdown();
    return cTSUIWinHandler::Teardown();
}

void cTSUISimEditor::DropScriptWindows()
{
    if (ifaces::cIGZWin *const rotation = ChildOf(Self(), kRotationWindow))
        rotation->RemoveMessageHook(static_cast<cIGZWinMessageFilter *>(this));
    mMainWindow = nullptr;
    mPanelTabWindow = nullptr;
    mCameraFlash = nullptr;
    mChooser = nullptr;
}

// ---- the window ----

bool cTSUISimEditor::SetUp()
{
    const WindowManagerRef windows;
    windows->SetDesignHeight(ts2_rva_105f810);
    cRZAutoRefCount<cIGZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(cTSWinProcMain::kMsgTransitionOver);
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(message.Get());

    cRZAutoRefCount<cIGZScriptableControlSet> script;
    if (!LoadUIScript(kMainScript, static_cast<cIGZUnknown *>(static_cast<cGZWin *>(this)), nullptr, script.AsOut(), true))
        return false;
    script->SetOwnsWindows(false);
    LoadProperties(nTSUICAS::cTSUICASComponent::kSharedProperties);
    mMainWindow = GetChildWindowFromID(1);

    MakeFamily();
    SetUpFamilyName();
    SetUpComponents();
    SetUpTabs();
    SetUpButtons();
    SetUpChooser();
    SetUpRotation();
    SetUpDescriptionScrollbar();
    for (const uint32_t id : kViewButtons) SetWindowEnabled(Self(), id, false);
    for (const uint32_t id : {kUndoButton, kRedoButton, kPetUndoButton, kPetRedoButton}) SetWindowEnabled(Self(), id, false);
    SetUpOptionsPanel();
    return true;
}

// A new family on the lot that is loaded, unless there is one from before the script was loaded again.
void cTSUISimEditor::MakeFamily()
{
    cITSGlobals *const globals = TSGlobals();
    if (mFamily || !globals || !globals->GetGameStateController() || !globals->GetFamilyManager() || !globals->GetSimulator())
        return;
    auto *const families = As<cITSFamilyManager>(globals->GetFamilyManager());
    families->CreateFamily(mFamily.AsPPVoid(), 1);
    if (!mFamily) return;
    const int32_t lot = As<cITSGameStateController>(globals->GetGameStateController())->CurrentLot()->GetLotNumber();
    families->MoveFamilyIntoLot(mFamily->GetFamilyId(), lot);
    static_cast<cITSSimulator *>(globals->GetSimulator())->SetGlobal(kEditedFamilyGlobal, static_cast<int16_t>(mFamily->GetFamilyId()));
}

void cTSUISimEditor::SetUpFamilyName()
{
    const auto text = AddRequiredText(Self(), kFamilyNameField, this);
    if (text && mFamily) ShowText(text.Get(), *mFamily->GetName());
}

void cTSUISimEditor::SetUpChooser()
{
    const auto place = QueryOwnChild<cIGZWinGen>(mMainWindow.Get(), kChooserWindow, cIGZWinGen::kIID);
    if (!place) return;
    cRZAutoRefCount<cITSWinProcCASSimChooser> chooser;
    if (!static_cast<uint8_t>(
            GZCOM()->GetClassObject(cTSWinProcCASSimChooser::kClassId, cITSWinProcCASSimChooser::kIid, chooser.AsPPVoid())))
        return;
    if (!chooser->QueryInterface(cITSWinProcSimChooser::kIid, mChooser.AsPPVoid())) return;
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (!mChooser->QueryInterface(cIGZWinProc::kIid, procedure.AsPPVoid()) || !place->SetWinProc(procedure.Get())) return;

    if (auto *const anchor = static_cast<ifaces::cIGZWin *>(mMainWindow->GetChildWindowFromID(kChooserAnchor)))
        mChooser->SetAnchor(anchor);
    if (auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB())) toolbar->SetUnidentifiedD8(mChooser.Get());
    mChooser->Update();
}

// The Sim is turned by dragging in a window over it.
void cTSUISimEditor::SetUpRotation()
{
    SetFlag(kFlagHitOpaqueOnly, true);
    ifaces::cIGZWin *const rotation = ChildOf(Self(), kRotationWindow);
    if (!rotation) return;
    rotation->AddMessageHook(static_cast<cIGZWinMessageFilter *>(this));
    mDragSpeed = mProperties.GetFloat("kRotationFactor");
    if (mDragSpeed == 0.0f) mDragSpeed = kDefaultDragSpeed;
}

// The scroll bar beside the text about the family.
void cTSUISimEditor::SetUpDescriptionScrollbar()
{
    cRZAutoRefCount<cIGZWinTextEdit> edit;
    if (!mMainWindow->GetChildInterfaceRecursive(kFamilyDescriptionField, cIGZWinTextEdit::kIID, edit.AsPPVoid())) return;
    const auto scrollbar =
        QueryOwnChild<cIGZWinScrollbar2>(static_cast<ifaces::cIGZWin *>(edit->GetWindow()), 0, cIGZWinScrollbar2::kIID);
    uint32_t vertical;
    if (!scrollbar || !scrollbar->GetVertical(&vertical)) return;
    if (vertical == 1) edit->SetExternalVScrollbar(scrollbar.Get());
    else edit->SetExternalHScrollbar(scrollbar.Get());
}

void cTSUISimEditor::SetUpOptionsPanel()
{
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(kOptionsClass, cIGZWinProc::kIid, procedure.AsPPVoid()))) return;
    cRZAutoRefCount<cIGZScriptableControlSet> script;
    LoadUIScript(kOptionsScript, As<cIGZUnknown>(mMainWindow.Get()), procedure.Get(), script.AsOut(), true);
    if (!script || script->GetCount() == 0) return;
    script->SetOwnsWindows(false);
    const WindowRef window(As<ifaces::cIGZWin>(script->GetWindowAt(0)));
    if (!window) return;
    window->SetID(kOptionsPanel);

    cRZAutoRefCount<cIGZWinGen> generic;
    if (window->QueryInterface(cIGZWinGen::kIID, generic.AsPPVoid())) {
        cRZAutoRefCount<cITSWinProcUCPSubPanel> panel;
        if (procedure->QueryInterface(cITSWinProcUCPSubPanel::kIID, panel.AsPPVoid())) {
            panel->SetSecond(window.Get());
            panel->UnidentifiedPanel3();
        }
    }
    SnapWindowToAnchor(window.Get(), mMainWindow.Get(), kPanelsAnchor);
    if (const WindowRef neighbor(ChildOf(Self(), kOptionsNeighbor)); neighbor) {
        window->SetFlag(kFlagRaisable, true);
        window->MoveNextTo(neighbor.Get(), false);
        window->SetFlag(kFlagRaisable, false);
        neighbor->SetFlag(kFlagChildrenOnly, true);
    }
    window->Hide();
}

// ---- the panels ----

void cTSUISimEditor::SetUpComponents()
{
    AddTabGroup(&mPanelTabs);
    for (const uint32_t id : {0xcb980e81, 0xcb980e82, 0xcb980e83, 0xcb980e84, 0xcb980e85, 0xcb980e88}) AddComponent(id, true, false, 0);
    for (const uint32_t id : {kSimBinPanel, kSkinTonePanel, kBabyPanel}) AddComponent(id, false, false, 0);
    for (const uint32_t id : {kPetNamePanel, kPetBreedPanel, 0xfeedca04u, kPetFeaturePanel, 0xfeedca06u, 0xfeedca07u})
        AddComponent(id, true, true, 0);
    AddComponent(kPetHeadPanel, false, true, 0);
    SetUpPetHeadBin();

    SetButtonHandler(kRandomizeButton, static_cast<cTSUIButtonHandler>(&cTSUISimEditor::OnRandomize));
    SetButtonHandler(kSimDoneButton, static_cast<cTSUIButtonHandler>(&cTSUISimEditor::OnSimDone));
}

void cTSUISimEditor::AddComponent(uint32_t windowId, bool framed, bool pet, uint32_t script)
{
    const WindowRef frame(FindPanelChild(kPanelsFrame, pet));
    if (!frame) return;
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    LoadUIScript(script != 0 ? script : windowId, nullptr, nullptr, controls.AsOut(), true);
    if (!controls || controls->GetCount() == 0) return;
    controls->SetOwnsWindows(false);
    const WindowRef window(As<ifaces::cIGZWin>(controls->GetWindowAt(0)));
    if (script != 0) window->SetID(windowId);

    if (framed) {
        frame->InsertChild(window.Get());
        SnapWindowToAnchor(window.Get(), mMainWindow.Get(), kPanelsAnchor);
    } else {
        mMainWindow->InsertChild(window.Get());
        SnapWindowToAnchor(window.Get(), mMainWindow.Get(), kPanelsAnchor);
        MoveToFront(window.Get());
    }
    window->Hide();
    if (const auto component = Query<cITSUICASComponent>(window.Get())) component->Init(this);

    AddRequiredText(window.Get(), kFirstNameField, this);
    if (mMode == kYoungAdultMode) AddRequiredText(window.Get(), kLastNameField, this);
    AddRequiredText(window.Get(), kDescriptionField, this);
}

void cTSUISimEditor::SetUpPetHeadBin()
{
    if (!mMainWindow) return;
    if (const auto bin = Query<cITSUICASPetBin>(ChildOf(mMainWindow.Get(), kPetHeadPanel))) bin->SetBinKind(kHeadBin);
}

// ---- the tabs and buttons ----

void cTSUISimEditor::SetUpTabs()
{
    const WindowRef human(ChildOf(mMainWindow.Get(), kHumanPanels));
    const WindowRef pet(ChildOf(mMainWindow.Get(), kPetPanels));
    for (cTSUITabGroup *const tabs : {&mMainTabs, &mGenderTabs, &mAgeTabs, &mFitnessTabs, &mSkinToneTabs, &mPetGenderTabs,
                                      &mPetAgeTabs, &mPetSpeciesTabs})
        AddTabGroup(tabs);
    // The same function is told of a tab entered and left.
    const auto onTab = [](cTSUITabGroup &tabs, uint32_t id, void (cTSUISimEditor::*handler)(uint32_t)) {
        tabs.SetHandlers(id, static_cast<cTSUIButtonHandler>(handler), static_cast<cTSUIButtonHandler>(handler));
    };
    const auto showWith = [this](uint32_t tabId, uint32_t windowId) {
        mMainTabs.AddWindowToShow(tabId, windowId);
        mMainTabs.AddWindowToHide(tabId, windowId);
    };

    const bool youngAdults = mMode == kYoungAdultMode;
    mMainTabs.Init(Self(), this, kFamilyMainTab, 4, MainTabId());
    showWith(MainTabId(), kFamilyPanel);
    onTab(mMainTabs, MainTabId(), &cTSUISimEditor::OnFamilyTab);
    onTab(mMainTabs, kRelationshipsTab, &cTSUISimEditor::OnRelationshipsTab);
    onTab(mMainTabs, kOptionsTab, &cTSUISimEditor::OnOptionsTab);
    showWith(kOptionsTab, kOptionsPanel);
    SetChildFlagNotify(Self(), kFamilyMainTab, !youngAdults, false);
    SetChildFlagNotify(Self(), kYoungAdultMainTab, youngAdults, false);

    const uint32_t firstGender = youngAdults ? kYoungWomanTab : kFemaleTab;
    mGenderTabs.Init(human.Get(), this, kMaleTab, 4, firstGender);
    onTab(mGenderTabs, firstGender, &cTSUISimEditor::OnGenderTab);
    onTab(mGenderTabs, youngAdults ? kYoungManTab : kMaleTab, &cTSUISimEditor::OnGenderTab);

    mPetGenderTabs.Init(pet.Get(), this, kPetMaleTab, 2, kPetFemaleTab);
    for (const uint32_t id : {kPetFemaleTab, kPetMaleTab}) onTab(mPetGenderTabs, id, &cTSUISimEditor::OnPetGenderTab);

    mAgeTabs.Init(human.Get(), this, kToddlerTab, 5, kAdultTab);
    for (const uint32_t id : {kToddlerTab, kChildTab, kTeenTab, kYoungAdultTab, kAdultTab, kElderTab})
        onTab(mAgeTabs, id, &cTSUISimEditor::OnAgeTab);

    mPetAgeTabs.Init(pet.Get(), this, kAdultDogTab, 4, kAdultDogTab);
    for (const uint32_t id : {kAdultDogTab, kElderDogTab, kAdultCatTab, kElderCatTab})
        onTab(mPetAgeTabs, id, &cTSUISimEditor::OnPetAgeTab);

    mPetSpeciesTabs.Init(pet.Get(), this, kSmallDogTab, 3, kLargeDogTab);
    for (const uint32_t id : {kLargeDogTab, kSmallDogTab, kCatTab}) onTab(mPetSpeciesTabs, id, &cTSUISimEditor::OnPetSpeciesTab);

    mFitnessTabs.Init(Self(), this, kThinTab, 2, kThinTab);
    for (const uint32_t id : {kThinTab, kFatTab}) onTab(mFitnessTabs, id, &cTSUISimEditor::OnFitnessTab);

    mSkinToneTabs.Init(Self(), this, kFirstSkinToneTab, kSkinToneTabCount, kFirstSkinToneTab);
    for (uint32_t i = 0; i < kSkinToneTabCount; ++i)
        onTab(mSkinToneTabs, kFirstSkinToneTab | i, &cTSUISimEditor::OnSkinToneTab);

    mActiveCategory = nTSCASCore::kCategoryCasual1;
}

void cTSUISimEditor::SetUpButtons()
{
    const auto onButton = [this](uint32_t id, void (cTSUISimEditor::*handler)(uint32_t)) {
        SetButtonHandler(id, static_cast<cTSUIButtonHandler>(handler));
    };
    onButton(kCancelFamilyButton, &cTSUISimEditor::OnCancelFamily);
    onButton(kCancelSimButton, &cTSUISimEditor::OnCancelSim);
    onButton(kDoneButton, &cTSUISimEditor::OnFamilyDone);
    onButton(kFamilyDescriptionButton, &cTSUISimEditor::OnFamilyDescription);
    onButton(kDescriptionButton, &cTSUISimEditor::OnSimDescription);
    onButton(kSimBinButton, &cTSUISimEditor::OnOpenSimBin);
    onButton(kSkinTonesButton, &cTSUISimEditor::OnOpenSkinTones);
    onButton(kUndoButton, &cTSUISimEditor::OnUndo);
    onButton(kPetUndoButton, &cTSUISimEditor::OnUndo);
    onButton(kRedoButton, &cTSUISimEditor::OnRedo);
    onButton(kPetRedoButton, &cTSUISimEditor::OnRedo);
}
