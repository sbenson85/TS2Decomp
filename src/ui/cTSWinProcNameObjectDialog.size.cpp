// The dialog that names new Sims (src/ui/cTSWinProcNameObjectDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcNameObjectDialog.h"

#include "gz/PadSlots.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZLegacyControl.h" // cIGZWinProcHost
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZTimerService.h"
#include "gz/cGZWin.h"
#include "gz/cIGZWin.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "misc/UtilitiesE.h"
#include "rz/MiscHelpersA.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZIniFile.h" // rzini::TrimBoth
#include "rz/cRZMessage2Standard.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSCatalogResource.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ui/MotiveSimKinds.h"
#include "ui/NeighborLookup.h"
#include "ui/NeighborhoodPreviewParts.h"
#include "ui/VacationDialogParts.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSWinProcPlaceLotDialog.h" // IsValidNonEmptyName

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNameObjectDialog_vftable=??_7cTSWinProcNameObjectDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNameObjectDialog_face_vftable=??_7cTSWinProcNameObjectDialog@@6BcITSWinProcNameObjectDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNameObjectDialog_object_vftable=??_7cTSWinProcNameObjectDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcNameObjectDialog_Constructor=??0cTSWinProcNameObjectDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcNameObjectDialog_Destructor=??1cTSWinProcNameObjectDialog@@UAE@XZ")

using Window = ifaces::cIGZWin;
using nhood_preview::WindowManagerRef;

namespace {

// The panels, children of the window.
enum Panel : uint32_t {
    kAnySimPanel = 0xcdc2caa4,
    kBabyPanel = 0xcdc2caa5,
    kBabiesPanel = 0xcdc2caa6,
    kServoPanel = 0xcdc2caa7,
    kPuppyPanel = 0xcdc2caa8,  // and three more, of two to four puppies
    kKittenPanel = 0xcdc2caac, // the same of kittens
    kPetPanel = 0xcdc2cab0,
    kFamiliarPanel = 0xcdc2cab2,
};
// ORIGINAL-BUG: the familiar's panel is not among them, so it stays as the script has it.
constexpr uint32_t kPanelsHiddenAtFirst[] = {
    kAnySimPanel,     kBabyPanel,       kBabiesPanel,     kServoPanel,     kPetPanel,       kKittenPanel + 3, kKittenPanel + 2,
    kKittenPanel + 1, kKittenPanel,     kPuppyPanel + 3,  kPuppyPanel + 2, kPuppyPanel + 1, kPuppyPanel,
};

// Children of a panel.
constexpr uint32_t kFirstEdit = 1;
constexpr uint32_t kFirstGirlIcon = 0x1a;
constexpr uint32_t kFirstBoyIcon = 0x2a;
constexpr uint32_t kMessageText = 0x8dc2d562; // with a place for the family's name

constexpr uint32_t kEditFlags[] = {0x800, 0x400}; // cIGZWinTextEdit::SetFlagBits

// Person data words, a neighbour's attributes.
constexpr uint32_t kDataAge = 0x3a;
constexpr uint32_t kDataFamily = 0x3d;
constexpr uint32_t kDataGender = 0x41;
constexpr int16_t kBaby = 1;
constexpr int16_t kFemale = 1;
constexpr int16_t kFirstUnplayedFamily = 0x7d00; // the families of townies and the like have such numbers
constexpr uint32_t kDogBodies = 6;               // of cITSNeighbor::GetSpeciesMask
constexpr uint32_t kCatBody = 8;

constexpr uint32_t kCatalogResourceField = 0x29; // of the object definition: the id of its texts
constexpr const char *kNameSeparator = " - ";

constexpr uint32_t kMessagePersonChanged = 0x93; // data1 the Sim's object id, data3 its neighbour id

// The person the interface follows, as the UI bridge knows it.
class cISelectedPersonSource : public padslots::PadAfter<cIGZUnknown, 6> {
public:
    virtual ifaces::cITSPerson *GetSelectedPerson() = 0; // slot 9
};

// Tells the game the selected Sim changed: the interface reads it again.
void AnnounceSelectedPerson()
{
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(kMessagePersonChanged);
    int16_t objectId = 0;
    int16_t neighborId = 0;
    if (auto *const person = As<cISelectedPersonSource>(TSGlobals()->GetUIBridge())->GetSelectedPerson()) {
        objectId = static_cast<int16_t>(person->GetSimObject()->GetObjectId());
        neighborId = static_cast<int16_t>(person->GetSimRow());
    }
    message->SetData1(static_cast<uint32_t>(objectId));
    message->SetData2(1);
    message->SetData3(static_cast<uint32_t>(neighborId));
    static_cast<ifaces::cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(message.Get());
}

Window *WindowOf(cIGZWinTextEdit *edit) { return static_cast<Window *>(edit->GetWindow()); }

cRZString TrimmedText(cIGZWinTextEdit *edit)
{
    cRZString text(*static_cast<const cIGZString *>(WindowOf(edit)->GetCaption()));
    rzini::TrimBoth(text);
    return text;
}

// Puts a name that is all selected, for the player to type over, in a text edit.
void SetSelectedText(cIGZWinTextEdit *edit, cRZString &name)
{
    WindowOf(edit)->SetCaption(&name);
    edit->SetSelection(0, name.Strlen());
}

void SetEditFlags(cIGZWinTextEdit *edit)
{
    for (const uint32_t flag : kEditFlags) edit->SetFlagBits(flag);
}

} // namespace

cITSWinProcNameObjectDialog *__cdecl cTSWinProcNameObjectDialog::Create() { return new cTSWinProcNameObjectDialog; }

cTSWinProcNameObjectDialog::cTSWinProcNameObjectDialog() {}

cTSWinProcNameObjectDialog::~cTSWinProcNameObjectDialog() noexcept {}

bool cTSWinProcNameObjectDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSObjectDialog::kIID) {
        *ppv = static_cast<cITSObjectDialog *>(this);
    } else if (riid == cITSWinProcNameObjectDialog::kIID) {
        *ppv = static_cast<cITSWinProcNameObjectDialog *>(this);
    } else {
        return cRZWinProc4::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

// ---- Messages -------------------------------------------------------------------------------------------------------

bool cTSWinProcNameObjectDialog::DoWinProcMessage(Window *window, WindowMessage *message)
{
    switch (message->id) {
    case WindowMessage::kFocusGained:
        if (mEdits[0]) {
            const WindowManagerRef winMgr;
            winMgr->SetFocus(mEdits[0]->GetWindow());
        }
        break;
    case kMessageEditKey:
        if (message->param2 == nhood_preview::kKeyEnter && AreNamesValid()) return AcceptNames();
        break;
    case kMessageEditChanged:
        SetAcceptEnabled(AreNamesValid());
        return true;
    default:
        break;
    }
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcNameObjectDialog::OnCommand(Window *window, WindowMessage *message)
{
    if (message->param1 != static_cast<int32_t>(kCommandButtonClick)) return cRZWinProc4::OnCommand(window, message);
    return OnButtonClick(window, message);
}

bool cTSWinProcNameObjectDialog::OnButtonClick(Window *window, WindowMessage *message)
{
    if (window == nullptr) return false;
    switch (message->param2) {
    case kButtonAccept: return AcceptNames();
    case kButtonCancel: return CancelNames();
    default: return false;
    }
}

bool cTSWinProcNameObjectDialog::OnTick(Window *window)
{
    if (!TimedOut()) return cRZWinProc4::OnTick(window);
    mShownAt = 0;
    return AcceptNames();
}

// Unattended test runs close the dialog on their own.
bool cTSWinProcNameObjectDialog::TimedOut()
{
    if (!TSGlobals()->TestingCheatsEnabled()) return false;
    auto *const commandLine = RZFramework()->CommandLine();
    if (mShownAt == 0 || !commandLine->IsSwitchPresent(cRZString("autoTimeoutDialogs"))) return false;
    cRZAutoRefCount<cIGZTimerService> timer;
    QueryServiceInto<cGZTimerService::kServiceId, cIGZTimerService::kIid>(timer.AsPPVoid());
    return timer && timer->GetTime() - mShownAt > mAutoAcceptAfter;
}

// ---- Filling the window ---------------------------------------------------------------------------------------------

bool cTSWinProcNameObjectDialog::OnGenMessage5(Window *window, WindowMessage *message)
{
    const bool handled = cRZWinProc4::OnGenMessage5(window, message);
    mWindow = window;
    if (!mWindow) return handled;
    mWindow->SetFlag(cGZWin::kFlagTimerWindow, true);
    for (const uint32_t panel : kPanelsHiddenAtFirst) SetChildFlagNotify(mWindow.Get(), panel, false, false);

    bool suggestsName = false;
    const uint32_t panel = mIsOneGrownSim ? ChooseGrownSimPanel(&suggestsName) : ChooseNewbornPanel();
    mWindow->GetChildInterfaceRecursive(panel, cIGZWin::kIid, mPanel.AsPPVoid());
    SetChildFlagNotify(mWindow.Get(), panel, true, false);
    if (mPanel) FillPanel();

    if (suggestsName) SuggestName(mEdits[0].Get());
    else ShowCurrentName(mEdits[0].Get(), mPersons[0]);
    for (uint32_t i = 1; i < kMaxNames; ++i) ShowCurrentName(mEdits[i].Get(), mPersons[i]);
    return handled;
}

// The Sim may be on the running lot already; else its neighbour tells. *suggestsName: it has mSuggestedName.
uint32_t cTSWinProcNameObjectDialog::ChooseGrownSimPanel(bool *suggestsName)
{
    const uint32_t personDataId = mPersons[0]->GetGUID();
    if (auto *const person = As<cITSPerson>(TSGlobals()->GetObjectTable()->FindObjectByHandle(personDataId))) {
        if (IsServo(person)) return kServoPanel;
        if (IsFamiliar(person) && static_cast<int16_t>(person->GetPersonData(kDataFamily, 1)) >= kFirstUnplayedFamily) {
            *suggestsName = true;
            return kFamiliarPanel;
        }
        return person->IsPet() ? kPetPanel : kAnySimPanel;
    }
    cITSNeighbor *const neighbor = NeighborOfPersonData(personDataId);
    if (neighbor == nullptr) return kAnySimPanel;
    if (IsServoNeighbor(neighbor)) return kServoPanel;
    if (IsFamiliarNeighbor(neighbor)) return kFamiliarPanel;
    return neighbor->IsPet() ? kPetPanel : kAnySimPanel;
}

uint32_t cTSWinProcNameObjectDialog::ChooseNewbornPanel()
{
    cITSNeighbor *const neighbor = NeighborOfPersonData(mPersons[0]->GetGUID());
    if (neighbor != nullptr && neighbor->IsPet()) {
        uint32_t last = kMaxNames - 1;
        while (last > 0 && mPersons[last] == nullptr) --last;
        const uint32_t species = neighbor->GetSpeciesMask();
        if ((species & kDogBodies) != 0) return kPuppyPanel + last;
        if ((species & kCatBody) != 0) return kKittenPanel + last;
        return kAnySimPanel;
    }
    if (IsServoNeighbor(neighbor)) return kServoPanel;
    return mPersons[1] != nullptr ? kBabiesPanel : kBabyPanel;
}

void cTSWinProcNameObjectDialog::FillPanel()
{
    mPanel->SetVisible(true);
    mPanel->GetChildInterfaceRecursive(kButtonAccept, cIGZWinBtn::kIID, mAcceptButton.AsPPVoid());
    mPanel->GetChildInterfaceRecursive(kButtonCancel, cIGZWinBtn::kIID, mCancelButton.AsPPVoid());
    for (uint32_t i = 0; i < kMaxNames; ++i) {
        if (i == 0 || mPersons[i] != nullptr)
            mPanel->GetChildInterfaceRecursive(kFirstEdit + i, cIGZWinTextEdit::kIID, mEdits[i].AsPPVoid());
    }

    cRZAutoRefCount<Window> text;
    if (mPanel->GetChildInterfaceRecursive(kMessageText, cIGZWin::kIid, text.AsPPVoid())) {
        const cRZString format(*static_cast<const cIGZString *>(text->GetCaption()));
        cRZString caption;
        caption.Sprintf(format.ToChar(), mFamilyName.ToChar());
        text->SetCaption(&caption);
    }

    if (mIsOneGrownSim) return;
    for (uint32_t i = 0; i < kMaxNames; ++i) {
        if (i != 0 && mPersons[i] == nullptr) continue;
        SetChildFlagNotify(mPanel.Get(), kFirstGirlIcon + i, mIsFemale[i], false);
        SetChildFlagNotify(mPanel.Get(), kFirstBoyIcon + i, !mIsFemale[i], false);
    }
}

bool cTSWinProcNameObjectDialog::OnGenMessage6(Window *, WindowMessage *)
{
    mAcceptButton = nullptr;
    mCancelButton = nullptr;
    for (auto &edit : mEdits) edit = nullptr;
    return true;
}

// ---- The names ------------------------------------------------------------------------------------------------------

void cTSWinProcNameObjectDialog::SuggestName(cIGZWinTextEdit *edit)
{
    if (edit == nullptr) return;
    SetSelectedText(edit, mSuggestedName);
    SetEditFlags(edit);
}

void __stdcall cTSWinProcNameObjectDialog::ShowCurrentName(cIGZWinTextEdit *edit, cITSObjectSelector *person)
{
    if (edit == nullptr) return;
    if (auto *const texts = person ? As<cITSCatalogResource>(person->GetCatalogResource()) : nullptr) {
        cRZString name;
        texts->CopyName(&name);
        SetSelectedText(edit, name);
    }
    SetEditFlags(edit);
}

void __stdcall cTSWinProcNameObjectDialog::SaveName(cIGZWinTextEdit *edit, cITSObjectSelector *person)
{
    auto *const texts = person ? As<cITSCatalogResource>(person->GetCatalogResource()) : nullptr;
    if (texts == nullptr || edit == nullptr) return;
    const cRZString name = TrimmedText(edit);
    texts->SetName(&name);

    cRZString objectName;
    person->GetDisplayName(&objectName);
    objectName += kNameSeparator;
    objectName += name.ToChar();
    person->SetNameText(objectName.ToChar());

    texts->Save(person->GetSourceFileRef(), person->GetDefinition()->GetField(kCatalogResourceField));
    person->Save();
}

bool __stdcall cTSWinProcNameObjectDialog::IsNameValid(cIGZWinTextEdit *edit)
{
    if (edit == nullptr) return true;
    const cRZString name = TrimmedText(edit);
    return IsValidNonEmptyName(&name);
}

bool cTSWinProcNameObjectDialog::AreNamesValid()
{
    for (const auto &edit : mEdits) {
        if (!IsNameValid(edit.Get())) return false;
    }
    return true;
}

bool cTSWinProcNameObjectDialog::AcceptNames()
{
    if (!mWindow) return false;
    for (uint32_t i = 0; i < kMaxNames; ++i) SaveName(mEdits[i].Get(), mPersons[i]);
    AnnounceSelectedPerson();
    ServiceCallWithHeld(mWindow.Get(), 1);
    mState = kCommandA;
    return true;
}

bool cTSWinProcNameObjectDialog::CancelNames()
{
    if (!mWindow) return false;
    ServiceCallWithHeld(mWindow.Get(), 0);
    mState = kCommandB;
    return true;
}

void cTSWinProcNameObjectDialog::SetAcceptEnabled(uint32_t enabled)
{
    if (mAcceptButton) mAcceptButton->GetWindow()->SetFlag(cGZWin::kFlagEnabled, enabled);
}

// ---- cITSObjectDialog -----------------------------------------------------------------------------------------------

void cTSWinProcNameObjectDialog::SetTarget(cTSObject *target)
{
    mState = kIdle;
    mTarget = target;
}

// The target's arguments are the Sims' neighbour ids, 0 for none.
void cTSWinProcNameObjectDialog::Bind(cITSObjectHandle *object, const void *)
{
    mState = kIdle;
    if (mTarget == nullptr || object == nullptr) return;
    cITSGlobals *const globals = TSGlobals();
    ifaces::cITSNeighborManager *const neighbors = globals ? globals->GetNeighborManager() : nullptr;
    if (neighbors == nullptr) return;

    int16_t ids[kMaxNames];
    for (uint32_t i = 0; i < kMaxNames; ++i) ids[i] = mTarget->GetArgument(i);
    for (uint32_t i = 0; i < kMaxNames; ++i) {
        auto *const neighbor = ids[i] != 0 ? As<cITSNeighbor>(neighbors->GetNeighbor(ids[i], 1)) : nullptr;
        if (neighbor == nullptr) continue;
        mPersons[i] = As<cITSObjectSelector>(neighbor->GetPersonData());
        mIsOneGrownSim = i == 0 && static_cast<int16_t>(neighbor->GetAttribute(kDataAge)) > kBaby;
        mIsFemale[i] = neighbor->GetAttribute(kDataGender) == kFemale;
        if (i != 0) continue;
        if (auto *const texts = As<cITSCatalogResource>(mPersons[0]->GetCatalogResource())) {
            texts->CopyFamilyName(&mFamilyName);
            texts->CopyName(&mSuggestedName);
            mTarget->ExpandStringTokens(&mSuggestedName, object->GetObjectId(), As<ifaces::cTSTreeStackElem>(object),
                                        nullptr, nullptr);
        }
    }
}

bool cTSWinProcNameObjectDialog::LoadWindow()
{
    if (mWindow) return false;
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    if (!LoadUIScript(kScriptInstance, nullptr, nullptr, controls.AsOut(), true)) return false;
    if (!controls) return false;
    controls->SetOwnsWindows(false);
    auto *const window = As<Window>(controls->GetWindowAt(0));
    if (window == nullptr) return false;
    if (auto *const parent = static_cast<Window *>(window->GetParent())) parent->RemoveChild(window);
    cRZAutoRefCount<cIGZWinProcHost> host;
    if (!window->QueryInterface(cIGZWinProcHost::kIID, host.AsPPVoid())) return false;
    return host->SetWinProc(static_cast<cRZWinProc4 *>(this)); // the window comes back through OnGenMessage5
}

bool cTSWinProcNameObjectDialog::Show()
{
    LoadWindow();
    if (!mWindow || mBusy) {
        mBusy = false;
        return false;
    }
    const WindowManagerRef winMgr;
    if (!winMgr) return false;
    mBusy = true;
    mState = kOpen;
    if (mPanel) mWindow->SetSize(mPanel->GetWidth(), mPanel->GetHeight());
    vacation_ui::CenterInMainWindow(winMgr.Get(), mWindow.Get());
    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (toolbar != nullptr) toolbar->PushPause();
    cRZAutoRefCount<cIGZTimerService> timer;
    QueryServiceInto<cGZTimerService::kServiceId, cIGZTimerService::kIid>(timer.AsPPVoid());
    if (timer) mShownAt = timer->GetTime();
    mWindow->SetVisible(true);
    winMgr->DoModal(mWindow.Get());
    mWindow->Teardown();
    if (toolbar != nullptr) toolbar->PopPause();
    mBusy = false;
    return true;
}

void cTSWinProcNameObjectDialog::Accept()
{
    CancelNames();
    mState = kClosed;
}

cRZString &cTSWinProcNameObjectDialog::GetName()
{
    static cRZString sName;
    return sName;
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcNameObjectDialogAdapters;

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
bool __fastcall Adapters::OnTick(Self *self, void *, Window *window) { return self->Self::OnTick(window); }
bool __fastcall Adapters::OnButtonClick(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}
bool __fastcall Adapters::LoadWindow(Self *self) { return self->Self::LoadWindow(); }
bool __fastcall Adapters::AcceptNames(Self *self) { return self->Self::AcceptNames(); }
bool __fastcall Adapters::CancelNames(Self *self) { return self->Self::CancelNames(); }
void __fastcall Adapters::SetTarget(Face *face, void *, cTSObject *target)
{
    static_cast<Self *>(face)->Self::SetTarget(target);
}
void __fastcall Adapters::Bind(Face *face, void *, cITSObjectHandle *object, const void *parameters)
{
    static_cast<Self *>(face)->Self::Bind(object, parameters);
}
bool __fastcall Adapters::Show(Face *face) { return static_cast<Self *>(face)->Self::Show(); }
void __fastcall Adapters::Accept(Face *face) { static_cast<Self *>(face)->Self::Accept(); }
void __fastcall Adapters::MarkClosed(Face *face) { static_cast<Self *>(face)->Self::MarkClosed(); }
cRZString *__fastcall Adapters::GetName(Face *face) { return &static_cast<Self *>(face)->Self::GetName(); }
void __fastcall Adapters::SuggestName(Self *self, void *, cIGZWinTextEdit *edit) { self->Self::SuggestName(edit); }
