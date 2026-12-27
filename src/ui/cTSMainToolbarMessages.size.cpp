// cTSMainToolbar: the messages it takes (src/ui/cTSMainToolbar.h): the windows' sounds, the lot's start and end, the
// keyboard shortcuts, the settings and what the UI scripts ask.
#include "ui/cTSMainToolbar.h"

#include "app/AppInit.h" // GetLanguageService, HasOptionBits
#include "game/original.h"
#include "gz/cCanvasW32.h"
#include "gz/cGZAny.h"
#include "gz/cFileParser.h" // SplitDirectory
#include "gz/cGZEventReflector.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZCOM.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters.h"    // GZCOM
#include "rz/cRZFileName.h"
#include "sg/cSceneManager.h"
#include "simantics/cEdithObjectModule.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSSimSystem.h" // GetCachedWinMgr
#include "ts/cTSUserToolUndoManager.h"
#include "ui/BoolSettings.h"
#include "ui/BuildModeCheats.h"
#include "ui/ElidePath.h"
#include "ui/PaintToolStatics.h"
#include "ui/ToolbarCheats.h"
#include "ui/UINameText.h"
#include "ui/UIQueries.h"
#include "ui/cITSWinProcNeighborhoodUCP.h"
#include "ui/cTSMainToolbarEventSink.h"
#include "ui/cTSMainToolbarInternal.h"
#include "ui/cTSUCPState.h"
#include "ui/cTSUIAcceleratorManager.h"
#include "ui/cTSUIPaintingService.h" // LoadUIImageResource
#include "ui/cTSUIPauseIndicator.h"
#include "ui/cTSUserToolHandler.h"
#include "ui/cTSWinAnimationRecorder.h"
#include "ui/cTSWinProcPIP.h"
#include "ui/cTSWinSceneGraph.h" // LoadAcceleratorResource
#include "world/WorldService.h"
#include "world/cWorldDB.h"

#include <algorithm>
#include <cstdlib>

using namespace toolbar;

namespace {

// What the window manager tells the toolbar (cGZMessage ids; mObject is the window).
constexpr uint32_t kWindowOpened = 0x62ba7b42;
constexpr uint32_t kWindowClosed = 0x62ba7b43;

// The game's messages (cIGZMessage2Standard types). Data n is GetData1 and so on.
enum Message : uint32_t {
    kGameSpeedApplied = 0x86,
    kSelectedPersonChanged = 0x93,        // data 2: by the player
    kPauseWanted = 0x96,
    kUserToolChanged = 0x98,
    kLotUnloaded = 0xb5,
    kNeighborhoodShown = 0xb7,            // data 1: to pick a trip in
    kObjectClicked = 0xc0,                // data 1: the object; data 2: the one on top of it
    kLotShown = 0xcc,
    kUserInterfaceStarting = 0xd1,
    kUserInterfaceStopping = 0xd2,
    kLotLevelsChanged = 0xd5,
    kLotEdited = 0xdd,
    // cEdithObjectModule sends it as the list at its +0x1a44 changes; data 1 is 1 when the list is empty, and the
    // control panel then allows building and buying (0x61bc58). UNKNOWN: what the entries are (slots 67 and 68 add and
    // drop them)
    kUnidentified_0xDE = 0xde,
    kLotTerrainEditChanged = 0xdf,        // data 1: 1 for on
    kNeighborhoodPanelMode = 0xe3,        // data 1: the mode
    kUndo = 0x0ca297f4,
    kRedo = 0x6ca297fc,
    kToggleRecorder = 0x0ccf2ce5,
    kForgetScriptWindows = 0x0dab45a0,    // the options panel shows another page
    kForgetScriptWindows2 = 0xcdafda21,
    kUnidentified_0xDD96F8F = 0x0dd96f8f, // Shows a dialog with a picture (0x61bc58). Nothing in the program sends it.
    kScriptWindowLoaded = 0x0e9dd622,     // the window
    kGameSpeedChanged = 0x4b46aebf,       // data 1: the speed
    kSelectNextPerson = 0x4ca29b60,
    kStepView = 0x4cb22952,               // data 1: by how much
    kMovieSaved = 0x4d6543b0,
    kMessageBoxWanted = 0x62ba7b44,       // data 1: the interface wanted; data 2: where it goes
    kTogglePause = 0x6ca29b13,
    kSetGameSpeed = 0x6ca29b2d,           // data 1: the speed, 0 for play
    kStepLevel = 0x6ca29b91,              // data 1: by how much
    kShowText = 0x6da7796c,               // data 1 to 3: the text's table, entry and group
    kAskScriptCondition = 0x8e9dce8e,     // the string: the condition; the object: the value it is compared with
    kSetLivePictures = 0xac646794,        // data 1: on
    kPauseChanged = 0xcbccdece,           // data 1: 1 for paused
    kToggleXRayCursor = 0xd25c46dd,
    kCameraBookmarkSaved = 0xed5059d3,

    // A setting changed; data 2 is its new value.
    kControlPetsChanged = 0x11abd5ff,
    kRenderSelectedSimLevelChanged = 0x4be8ab8e,
    kShowXRayCursorChanged = 0x7284197d,
    kQuickTipsChanged = 0x8bd69098,
    kLivePicturesChanged = 0x8e00d3c9,
    kCurrentSimChanged = 0x8e9dde80,
    kRotateCameraSims1ModeChanged = 0xadd6f987,
    kGoToObjectChanged = 0xcbf4911f,
    kSnapObjectsToGridChanged = 0xcc02e7a2,
    kConstrainFloorElevationChanged = 0xec02e7a7,
    kLockTilesChanged = 0xec02e7ac,
};

using EventSink = cTSMainToolbarEventSink;

constexpr uint32_t kToolCanceled = 0x8ca297e2; // to the tool in hand

// To the control panel.
constexpr uint32_t kPauseWantedNote = 0xec9aab1;
constexpr uint32_t kUnidentifiedNote_0xD938D92 = 0xd938d92; // UNKNOWN

constexpr uint32_t kModeInNeighborhood = 0xabea28c7; // cTSGameStateController's modes
constexpr uint32_t kModeOnLot = 0xbea28c2;

constexpr uint32_t kRecorderWindowId = 0xb30138e;
constexpr uint32_t kToolbarTexts = 0xa9; // the string table of the recorder's dialogs
constexpr uint32_t kRecorderTitle = 0x2a;
constexpr uint32_t kMovieSavedText = 0x2b;

const char *const kCurrentSimSettings[] = {"currentSim.age",       "currentSim.ageGroup", "currentSim.gender",
                                           "currentSim.firstName", "currentSim.lastName", "currentSim.fullName"};

cIEdithObjectModule *ObjectModule() { return As<cIEdithObjectModule>(ObjectTable()); }

// The new value of the setting `message` tells of; null when it has none.
const gz::AnyBoolean *SettingValue(cIGZMessage2Standard *message)
{
    return message->HasData2() ? static_cast<const gz::AnyBoolean *>(message->GetVoid2()) : nullptr;
}
bool TakeSetting(cIGZMessage2Standard *message, bool *setting)
{
    const gz::AnyBoolean *const value = SettingValue(message);
    if (value) *setting = value->mValue != 0;
    return value != nullptr;
}

// A pet's species number (person data 0xba) and the names its species and its three ages have.
struct PetNames {
    const char *species;
    const char *young;
    const char *elder;
};
constexpr PetNames kPetNames[] = {
    {"doglarge", "puppy", "doglargeelder"}, {"dogsmall", "puppy", "dogsmallelder"}, {"cat", "kitten", "catelder"}};

const char *HumanAgeGroup(ifaces::cITSPerson *person, int16_t age)
{
    constexpr uint32_t kIsYoungAdult = 0xaf;
    if (age > 0x32) return "elder";
    if (age > 0x12) return static_cast<int16_t>(person->GetPersonData(kIsYoungAdult, 1)) != 0 ? "youngadult" : "adult";
    if (age > 0xf) return "teen";
    if (age > 2) return "child";
    if (age > 1) return "toddler";
    return "baby";
}

// The selected Sim as the settings the UI scripts' conditions are about.
class CurrentSimSettings {
public:
    void Publish(ifaces::cITSPerson *person)
    {
        constexpr uint32_t kAge = 0x3a;
        constexpr uint32_t kSpecies = 0xba;

        cRZString ageGroup;
        ageGroup.Sprintf("%d", person->GetAgeCategory());
        Set("currentSim.age", gz::AnyString(ageGroup));

        const auto age = static_cast<int16_t>(person->GetPersonData(kAge, 1));
        const auto species = static_cast<int16_t>(person->GetPersonData(kSpecies, 1));
        cRZString speciesName("human");
        if (species == 0) {
            ageGroup = HumanAgeGroup(person, age);
        } else if (species >= 1 && species <= 3) {
            const PetNames &names = kPetNames[species - 1];
            speciesName = names.species;
            ageGroup = age > 0x32 ? names.elder : age > 0x12 ? names.species : names.young;
        } // ORIGINAL-BUG: any other species is a human whose age group is the age's number (0x61c077)
        Set("currentSim.species", gz::AnyString(speciesName));
        Set("currentSim.ageGroup", gz::AnyString(ageGroup));
        Set("currentSim.gender", gz::AnyString(person->IsMale() ? "male" : "female"));

        cRZString firstName;
        As<cITSObjectSelector>(person->GetSimObject()->GetObjectInfo())->CopyCatalogName(&firstName);
        Set("currentSim.firstName", gz::AnyString(firstName));
        cRZString lastName;
        As<cITSObjectSelector>(person->GetSimObject()->GetObjectInfo())->CopyCatalogDescription(&lastName);
        Set("currentSim.lastName", gz::AnyString(lastName));
        Set("currentSim.fullName", gz::AnyString(*ui_text::JoinFullName(&firstName, &lastName)));
    }

private:
    void Set(const char *name, gz::AnyString value)
    {
        const GZServiceString key(name);
        mSettings->GetPropertySet()->SetProperty(&key, &value);
    }

    SettingsManager mSettings;
};

const char *NeighborhoodTypeName(uint32_t kind)
{
    static constexpr const char *kNames[] = {"primary",  "university", "downtown", "suburb",
                                             "vacation", "vacation",   "vacation"};
    return kind >= 1 && kind <= 7 ? kNames[kind - 1] : nullptr;
}

const char *PanelModeName(int32_t mode)
{
    switch (mode) {
    case cITSMainToolbar::kCASMode: return "CAS";
    case cITSMainToolbar::kLiveMode: return "LiveM";
    case cITSMainToolbar::kBuyMode: return "Buy";
    case cITSMainToolbar::kBuildMode: return "Build";
    case cITSMainToolbar::kAlbumMode: return "Album";
    case cITSMainToolbar::kOptionsMode: return "Options";
    case cITSMainToolbar::kNeighborhoodMode: return "Neighborhood";
    case cITSMainToolbar::kTripMode: return "Trip";
    case cITSMainToolbar::kCinematicMode: return "Cinematic";
    case cITSMainToolbar::kRewardMode: return "Reward";
    case cITSMainToolbar::kPaintingMode: return "Painting";
    default: return nullptr;
    }
}

} // namespace

// ---- the windows' sounds ---------------------------------------------------------------------------------------------

bool cTSMainToolbar::DoMessage(cGZMessage *message)
{
    constexpr uint32_t kSilentProperty = 0x30053d7;
    constexpr uint32_t kFades = 0x20;
    if (message->mId != kWindowOpened && message->mId != kWindowClosed) return true;
    auto *const window = static_cast<ifaces::cIGZWin *>(message->mObject);
    if (!window) return true;
    bool silent = false;
    GetWindowFlagProperty(window, kSilentProperty, &silent);
    if (silent) return true;
    if (window->IsFlagSet(kFades))
        PlayButtonSound(message->mId == kWindowOpened ? ts2_rva_10de58c : ts2_rva_10de590);
    else
        PlayButtonSound(message->mId == kWindowOpened ? ts2_rva_10de594 : ts2_rva_10de598);
    return true;
}

// ---- the user interface's start and end ------------------------------------------------------------------------------

void cTSMainToolbar::Start()
{
    toolbarcheats::RegisterCheats();
    buildmodecheats::RegisterCheats();
    LoadAcceleratorResource(0x6a9362f3, mNeighborhoodAccelerators.AsPPVoid());
    LoadAcceleratorResource(0x6a9362f4, mCASAccelerators.AsPPVoid());
    LoadAcceleratorResource(0x6a9362f5, mLotAccelerators.AsPPVoid());
    LoadAcceleratorResource(0x6a9362f8, mTripAccelerators.AsPPVoid());
    LoadAcceleratorResource(0x6a9362f9, mCinematicAccelerators.AsPPVoid());
    LoadAcceleratorResource(0x6a9362fa, mPaintingAccelerators.AsPPVoid());

    {
        const SettingsManager settings;
        const auto watch = [&](const char *name, uint32_t message, void *initial) {
            const GZServiceString key(name);
            settings->AddNotification(this, message, &key, initial);
        };
        const auto watchFlag = [&](const char *name, uint32_t message, bool initial) {
            gz::AnyBoolean value(initial);
            watch(name, message, &value);
        };
        watchFlag("quickTips", kQuickTipsChanged, true);
        watchFlag("renderSelectedSimLevel", kRenderSelectedSimLevelChanged, false);
        watchFlag("constrainFloorElevation", kConstrainFloorElevationChanged, true);
        watchFlag("snapObjectsToGrid", kSnapObjectsToGridChanged, true);
        watchFlag("rotateCameraSims1Mode", kRotateCameraSims1ModeChanged, false);
        watchFlag("showXRayCursor", kShowXRayCursorChanged, true);
        watchFlag("controlPets", kControlPetsChanged, false);
        watch("lockTiles", kLockTilesChanged, nullptr);
        for (const char *const name : kCurrentSimSettings) watch(name, kCurrentSimChanged, nullptr);
    }
    ReadBoolSetting("rotateCameraSims1Mode", &mRotateCameraSims1Mode);
    ReadBoolSetting("showXRayCursor", &mShowXRayCursor);

    mUIBridge = static_cast<cITSUIBridge *>(TSGlobals()->GetUIBridge());
    mToolHandler = new cTSUserToolHandler;
    mUndoManager = new cTSUserToolUndoManager;
    mEventSink = new cTSMainToolbarEventSink;
    mEventSink->SetToolbar(this);
    {
        ScopedRef service;
        AcquireViewService(&service);
        if (auto *const canvas = static_cast<nGZEvent::cIAbstractBehavior *>(service.mObject)) {
            canvas->Connect(EventSink::kCanvasEvent, mEventSink.Get(), EventSink::kActivationEvent);
            canvas->Connect(EventSink::kSizeMoveEvent, mEventSink.Get(), EventSink::kSizeMoveEvent);
        }
        service.ReleaseObject();
    }
    mPauseIndicator = new cTSUIPauseIndicator;
    mPauseIndicator->Load();
    mLivePicture = new cTSWinProcPIP;
    mLivePicture->Load();
}

void cTSMainToolbar::Stop()
{
    ScopedRef service;
    AcquireViewService(&service);
    if (service.mObject && mEventSink) {
        static_cast<nGZEvent::cIAbstractBehavior *>(service.mObject)
            ->Disconnect(EventSink::kCanvasEvent, mEventSink.Get(), EventSink::kActivationEvent);
    }
    mUIBridge = nullptr;
    if (mToolHandler) {
        mToolHandler->Stop();
        mToolHandler = nullptr;
    }
    mUndoManager = nullptr;
    mEventSink = nullptr;
    mController = nullptr;
    const SettingsManager settings;
    if (settings) settings->RemoveAllNotifications(this);
    ReleaseWaterStatics();
    ReleaseTerrainPaintStatics();
    if (mPauseIndicator) {
        mPauseIndicator->Shutdown();
        mPauseIndicator = nullptr;
    }
    if (mLivePicture) {
        mLivePicture->Unload();
        mLivePicture = nullptr;
    }
    if (mAccelerators) {
        if (cITSUIServiceManager *const services = GetUIServiceManager()) {
            if (auto *const accelerators = static_cast<cITSUIAcceleratorManager *>(services->GetService6()))
                accelerators->RemoveAccelerator(mAccelerators.Get());
        }
        mAccelerators = nullptr;
    }
    mNeighborhoodAccelerators = nullptr;
    mCASAccelerators = nullptr;
    mLotAccelerators = nullptr;
    mTripAccelerators = nullptr;
    mCinematicAccelerators = nullptr;
    mPaintingAccelerators = nullptr;
    mNeighborhoodPanel = nullptr;
    service.ReleaseObject();
}

// ---- undo, the recorder and its dialogs ------------------------------------------------------------------------------

void cTSMainToolbar::StepUndo(bool redo)
{
    cITSUserToolUndoManager *const undo = GetUndoManager();
    if (cITSUserTool *const tool = mToolHandler->GetCurrentTool()) {
        const cRZAutoRefCount<cIGZMessage2Standard> canceled = NewMessage(kToolCanceled);
        cTSUserToolHandler::TellTool(tool, canceled.Get());
    }
    if (!undo) return;
    if (redo) {
        if (undo->CanRedo()) undo->Redo();
    } else {
        if (undo->CanUndo()) undo->Undo();
    }
}

// The recorder's window opens, or closes when it has been open for a second at least.
void cTSMainToolbar::ToggleRecording()
{
    if (GameState()->GetModeId() != kModeOnLot && GameState()->GetModeId() != kModeInNeighborhood) return;
    if (!mAnimationRecorder) {
        mAnimationRecorder = new cTSWinAnimationRecorder;
        mAnimationRecorder->SetID(kRecorderWindowId);
        mAnimationRecorder->Hide();
    }
    auto *const mainWindow = As<cIGZWin>(static_cast<cIGZWinMgr *>(GetCachedWinMgr())->GetMainWindow());
    if (!mainWindow->HasChildWithID(kRecorderWindowId)) {
        mainWindow->InsertChild(As<ifaces::cIGZWin>(mAnimationRecorder.Get()));
        mAnimationRecorder->Hide();
    }
    if (mAnimationRecorder->IsVisible()) {
        if (mStopwatch.IsRunning() && mStopwatch.Elapsed() > 1000) {
            mAnimationRecorder->Hide();
            UpdatePauseIndicator();
            mStopwatch.Stop();
        }
    } else {
        mAnimationRecorder->Show();
        mAnimationRecorder->SetFlag(1, true);
        mAnimationRecorder->BringToFront();
        nGZCommandParser::ResetStopwatch(&mStopwatch);
        mStopwatch.Start();
    }
    UpdatePauseIndicator();
}

void cTSMainToolbar::ShowMovieSaved()
{
    constexpr uint32_t kDialogFont = 0x4a809917;
    constexpr int32_t kMaxPathWidth = 800;
    const TableText title(kToolbarTexts, kRecorderTitle);
    const TableText format(kToolbarTexts, kMovieSavedText);
    cRZString path(*mAnimationRecorder->GetLastMovieFileName());
    ui_text::ElidePath(&path, kDialogFont, kMaxPathWidth);
    cRZFileName fileName(path);
    cRZString directory(*nGZCommandParser::SplitDirectory(&fileName));
    cRZFileName::NormaliseSeparators(&directory, '\\');
    fileName.SetDirectory(&directory);
    fileName.Assemble(0xf);
    cRZString body;
    body.Sprintf(format.ToChar(), fileName.mFull.ToChar());
    ShowDialog(&body, title.AsInterface(), 0, 0, nullptr);
}

void cTSMainToolbar::ShowMessage(cIGZMessage2Standard *message)
{
    const uint32_t table = message->HasData1() ? message->GetData1() : kToolbarTexts;
    const uint32_t entry = message->HasData2() ? message->GetData2() : kRecorderTitle;
    const uint32_t group = message->HasData3() ? message->GetData3() : TableText::kGroup;
    const TableText title(kToolbarTexts, kRecorderTitle);
    const TableText body(table, entry, group);
    ShowDialog(body.AsInterface(), title.AsInterface(), 0, 0, nullptr);
}

// ---- what the UI scripts ask -----------------------------------------------------------------------------------------

// A script's condition that is about no setting: data 1 of the message gets the answer. False for one nobody here knows.
bool cTSMainToolbar::AnswerScriptCondition(cIGZMessage2Standard *message)
{
    constexpr uint32_t kStringIid = 0x89b7dc8;
    cRZAutoRefCount<cIGZString> name;
    cRZAutoRefCount<cIGZString> value;
    if (!message->HasString() || !message->GetString(kStringIid, name.AsPPVoid())) return false;
    if (!message->HasIGZUnknown() || !message->GetIGZUnknown()->QueryInterface(kStringIid, value.AsPPVoid())) return false;

    if (name->IsEqual("currentNeighborhoodType", false)) {
        if (const char *const type = NeighborhoodTypeName(GameState()->GetNeighborhoodInfo()->GetKind()))
            message->SetData1(value->IsEqual(type, false));
        return true;
    }
    if (name->IsEqual("epInstalled", false)) {
        cRZString pack(value->ToChar()); // "EP" or "SP" and the number of its option bit
        if (pack.Strlen() >= 3) {
            pack.Erase(0, 2);
            message->SetData1(static_cast<uint8_t>(appinit::HasOptionBits(1u << std::atoi(pack.ToChar()))));
        }
        return true;
    }
    if (name->IsEqual("language", false)) {
        cRZString language;
        static_cast<cIGZLanguageManager *>(appinit::GetLanguageService())->GetLanguageName(&language, 0);
        const cRZString asked(value->ToChar());
        // ORIGINAL-BUG: 0x61db30 takes whether there is a space for where it is, so the third character goes instead. It is
        // the space in "US English" and "UK English", the only names with one.
        while (language.Find(" ", 0, true) != static_cast<uint32_t>(-1)) language.Erase(2, 1);
        if (asked.IsEqual(language.ToChar(), false)) message->SetData1(1);
        return false; // ORIGINAL-BUG: 0x61db96 answers as for a condition it does not know
    }
    if (name->IsEqual("mode", false)) {
        const char *const mode = PanelModeName(PanelMode());
        message->SetData1(mode && value->IsEqual(mode, false));
        return true;
    }
    return false;
}

// ---- the game's messages ---------------------------------------------------------------------------------------------

bool cTSMainToolbar::DoMessage(void *message)
{
    if (!message) return false;
    constexpr uint32_t kStandardMessageIid = 0x65297976;
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (!static_cast<cIGZMessage2 *>(message)->QueryInterface(kStandardMessageIid, standard.AsPPVoid())) return false;
    return HandleMessage(standard.Get());
}

bool cTSMainToolbar::HandleMessage(cIGZMessage2Standard *message)
{
    const auto postToControlPanel = [this](uint32_t note, uint32_t value) {
        if (!mControlPanel) return;
        const cIGZWinMgr::WinMessage command{WindowMessage::kCommand, note, value, 0};
        static_cast<cIGZWinMgr *>(GetCachedWinMgr())->PostWinMessageStruct(As<cIGZWin>(mControlPanel), &command);
    };
    const auto step = [message](int32_t from, int32_t lowest, int32_t highest) {
        return (std::min)((std::max)(from + static_cast<int32_t>(message->GetData1()), lowest), highest);
    };
    // The speed keys do nothing while there is nobody to play.
    const auto keysChangeSpeed = [] {
        cIEdithObjectModule *const objects = ObjectModule();
        return !objects || !objects->UnidentifiedSlot37();
    };

    switch (message->GetType()) {
    // ---- the lot ----
    case kUserInterfaceStarting: Start(); return true;
    case kUserInterfaceStopping: Stop(); return true;
    case kNeighborhoodShown: SetPanelMode(message->GetData1() != 0 ? kTripMode : kNeighborhoodMode, true); return true;
    case kNeighborhoodPanelMode:
        if (auto *const panel = static_cast<cITSWinProcNeighborhoodUCP *>(GetNeighborhoodPanel()))
            panel->SetMode(message->GetData1());
        return true;
    case kLotShown:
        StartLot();
        if (mControlPanel) postToControlPanel(kUnidentifiedNote_0xD938D92, !ObjectModule()->HasUnidentified1A44Entries());
        return true;
    case kLotUnloaded:
        if (mControlPanelState) mControlPanelState->Clear();
        return true;
    case kLotLevelsChanged: {
        const int32_t level = Level();
        SetLevel((std::min)(level, worldsvc::GetWorldDB()->GetMaxLevel()));
        return true;
    }
    case kLotEdited: mLotChanged = true; return false;
    case kCameraBookmarkSaved: MarkModified(); return true;
    case kLotTerrainEditChanged: mLotTerrainEditEnabled = message->GetData1() == 1; return false;
    case kUnidentified_0xDE: TellControlPanel(kUnidentifiedNote_0xD938D92, message->GetData1() != 0); return true;

    // ---- the people ----
    case kSelectedPersonChanged: {
        if (mPanelMode == kLiveMode && message->GetData2() != 0) MarkModified();
        CurrentSimSettings settings;
        const cRZAutoRefCount<ifaces::cITSPerson> person(ObjectTable()->GetSelectedPerson());
        if (person) settings.Publish(person.Get());
        return true;
    }
    case kObjectClicked:
        if (message->HasData1()) {
            const uint32_t objectId = message->GetData1();
            OpenPieMenu(objectId, message->HasData2() ? message->GetData2() : 0);
        }
        return true;
    case kSelectNextPerson:
        SelectNextPerson();
        FocusSelected();
        return true;

    // ---- the tools ----
    case kUserToolChanged:
        GetToolHandler()->UpdateCurrentTool();
        mLotChanged |= mLotEntered;
        return true;
    case kUndo: StepUndo(false); return true;
    case kRedo: StepUndo(true); return true;

    // ---- the speed ----
    case kGameSpeedApplied: UpdatePauseIndicator(); return true;
    case kPauseWanted:
        if (mPanelMode == kLiveMode) {
            cITSSimulator *const simulator = Simulator();
            if (simulator && !simulator->IsPaused()) SetPaused(!simulator->IsPaused(), false);
        }
        postToControlPanel(kPauseWantedNote, 0);
        return true;
    case kTogglePause:
        if (cITSSimulator *const simulator = Simulator()) {
            if (keysChangeSpeed()) SetPaused(!simulator->IsPaused(), true);
        }
        return true;
    case kSetGameSpeed:
        if (keysChangeSpeed()) SetGameSpeed(static_cast<int32_t>(message->GetData1()) + 2, true, true);
        return true;
    case kGameSpeedChanged:
        mPaused = message->GetData1() == 0;
        mModified |= !mPaused;
        return true;
    case kPauseChanged:
        if (mPauseCount == 0) mPaused = message->GetData1() == 1;
        mModified |= !mPaused;
        return true;

    // ---- the view ----
    case kStepView: SetView(step(View(), 0, 3)); return true;
    case kStepLevel: {
        auto *const scene = static_cast<nTSSG::cISceneManager *>(nTSSG::GetCachedSceneManager());
        const int32_t last = scene->LastFrame();
        SetLevel(step(Level(), (std::max)(scene->FirstFrame(), 0), last));
        return true;
    }
    case kSetLivePictures: SetLivePictures(message->GetData1() != 0); return true;

    // ---- the recorder and the dialogs ----
    case kToggleRecorder: ToggleRecording(); return true;
    case kMovieSaved: ShowMovieSaved(); return true;
    case kShowText: ShowMessage(message); return true;
    case kMessageBoxWanted: {
        constexpr uint32_t kPictureDialogClass = 0x2797d85a;
        if (message->HasData1() && message->HasData2())
            GZCOM()->GetClassObject(kPictureDialogClass, message->GetData1(), static_cast<void **>(message->GetVoid2()));
        return true;
    }
    case kUnidentified_0xDD96F8F: {
        constexpr uint32_t kBufferIid = 0x20732180;
        const TableText body(0x16, 0xe);
        const TableText title(0x8a, 0x18);
        cRZAutoRefCount<cIGZBuffer> picture;
        ui_image::LoadUIImageResource(0xc9090580, kBufferIid, picture.AsPPVoid(), 0x499db772);
        ShowDialog(body.AsInterface(), title.AsInterface(), 0, 0, picture.Get());
        return true;
    }

    // ---- the UI scripts ----
    case kScriptWindowLoaded: {
        constexpr uint32_t kWindowIid = 0x22ba0121;
        cRZAutoRefCount<cIGZUnknown> window;
        if (message->HasIGZUnknown() && message->GetIGZUnknown()->QueryInterface(kWindowIid, window.AsPPVoid()))
            mTickObjects.push_back(window);
        return true;
    }
    case kForgetScriptWindows:
    case kForgetScriptWindows2: mTickObjects.clear(); return true;
    case kAskScriptCondition: return AnswerScriptCondition(message);
    case kCurrentSimChanged: mTickPending = true; return true;

    // ---- the settings ----
    case kToggleXRayCursor: {
        mShowXRayCursor = !mShowXRayCursor;
        gz::AnyBoolean value(mShowXRayCursor);
        const SettingsManager settings;
        const GZServiceString key("showXRayCursor");
        settings->GetPropertySet()->SetProperty(&key, &value);
        return true;
    }
    case kControlPetsChanged: return TakeSetting(message, &mControlPets);
    case kShowXRayCursorChanged: return TakeSetting(message, &mShowXRayCursor);
    case kRotateCameraSims1ModeChanged: return TakeSetting(message, &mRotateCameraSims1Mode);
    case kSnapObjectsToGridChanged: return TakeSetting(message, &mSnapObjectsToGrid);
    case kConstrainFloorElevationChanged: return TakeSetting(message, &mConstrainFloorElevation);
    case kGoToObjectChanged: return TakeSetting(message, &mGoToObjectEnabled);
    case kRenderSelectedSimLevelChanged:
    case kLockTilesChanged:
    case kQuickTipsChanged: {
        const gz::AnyBoolean *const value = SettingValue(message);
        if (!value) return false;
        if (message->GetType() == kRenderSelectedSimLevelChanged)
            SetLevelViewOverride(value->mValue != 0);
        else if (message->GetType() == kLockTilesChanged)
            SetTilesUnlocked(value->mValue == 0);
        else
            SetQuickTips(value->mValue != 0);
        return true;
    }
    case kLivePicturesChanged:
        if (!message->HasData2()) return false;
        if (const gz::AnyBoolean *const value = SettingValue(message)) SetLivePictures(value->mValue != 0);
        return true;
    default: return false;
    }
}
