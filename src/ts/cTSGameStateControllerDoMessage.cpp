// cTSGameStateController::DoMessage (0xc31a9e): the messages that ask to go somewhere, and the answers of the controllers
// that load and save. An answer has the flags of the request in its first word and 1 in its second when the step
// succeeded; it then starts the next step, or else goes back to where the player was.
#include "ts/cTSGameStateController.h"
#include "ts/cTSGameStateControllerParts.h"

#include "audio/cTSAudioResourceManager.h"
#include "audio/cTSAudioSoundInstanceServices.h" // AcquireAudioResourceManager
#include "gz/cIGZCOM.h"
#include "gz/cIGZPersistResource.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cITSFamily.h"
#include "rz/StaticGetters.h"
#include "rz/cRZFileName.h"
#include "sg/SgSystemService.h"
#include "sg/cITSSGSystem.h"
#include "ts/TSNeighborhoodPaths.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSNeighborhoodGroupData.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSNeighborhoodManager.h"
#include "ts/cTSObject.h"
#include "ts/cTSSimSystem.h"
#include "ts/cTSSimulator.h"
#include "ts/cTSString.h"

#include <vector>

using namespace gsc;

namespace {

using Controller = cTSGameStateController;

constexpr uint32_t kAnswerParts = Controller::kPartData1 | Controller::kPartData2;

constexpr uint32_t kUnloadWorld = 2; // UnloadNeighborhood: objects and people
constexpr uint32_t kUnloadAll = 3;   // ... and the terrain, the occupants and the attributes
constexpr uint32_t kSaveWorld = 2;   // PostSaveNeighborhood, the same parts
constexpr uint32_t kSaveAll = 3;

constexpr uint32_t kDriveAndDirectory = 3; // cRZFileName::Assemble
constexpr uint32_t kObjectTypeField = 0x2a; // cITSObjectDefinition::GetField
constexpr uint16_t kTerrainTextTable = 0x83;
constexpr uint32_t kTerrainTextGroup = 0x7f3a262a;

// ---- The parts of a message ----

bool Has(cIGZMessage2Standard *message, uint32_t parts) { return Controller::HasMessageParts(message, parts); }
bool Succeeded(cIGZMessage2Standard *message) { return message->GetData2() == 1; }

// The object of a message, as the interface `iid` (null when it does not have it).
template <class T> cRZAutoRefCount<T> ObjectOf(cIGZMessage2Standard *message, uint32_t iid)
{
    cRZAutoRefCount<T> object;
    message->GetIGZUnknown()->QueryInterface(iid, object.AsPPVoid());
    return object;
}

cRZAutoRefCount<cITSNeighborhoodInfo> NeighborhoodOf(cIGZMessage2Standard *message)
{
    return ObjectOf<cITSNeighborhoodInfo>(message, kNeighborhoodInfoIid);
}

cRZAutoRefCount<cITSLotInfo> LotOf(cIGZMessage2Standard *message) { return ObjectOf<cITSLotInfo>(message, kLotInfoIid); }

cRZAutoRefCount<cIGZMessage2Standard> ReplyOf(cIGZMessage2Standard *message)
{
    return ObjectOf<cIGZMessage2Standard>(message, cIGZMessage2Standard::kIid);
}

cRZAutoRefCount<cIGZString> TextOf(cIGZMessage2Standard *message)
{
    cRZAutoRefCount<cIGZString> text;
    message->GetString(kStringIid, text.AsPPVoid());
    return text;
}

// The completion in the fourth word (may be null). The reference SetCompletion gave it ends with the result.
cRZAutoRefCount<cIGZMessage2Standard> TakeCompletion(cIGZMessage2Standard *message)
{
    cRZAutoRefCount<cIGZMessage2Standard> completion(static_cast<cIGZMessage2Standard *>(message->GetVoid4()));
    if (completion) completion->Release();
    return completion;
}

// ---- The messages that are posted ----

MessageRef NewMessage(uint32_t type, uint32_t flags)
{
    MessageRef message = gsc::NewMessage(type);
    message->SetData1(flags);
    return message;
}

void PostWithObject(uint32_t type, uint32_t flags, cIGZUnknown *object)
{
    const MessageRef message = NewMessage(type, flags);
    message->SetIGZUnknown(object);
    Post(message);
}

// Asks for these parts (kUnload...) of the neighbourhood `info`; `completion` is posted when they are loaded.
void PostLoad(uint32_t flags, uint32_t parts, cITSNeighborhoodInfo *info, cIGZMessage2Standard *completion)
{
    const MessageRef load = NewMessage(kMsgLoadNeighborhood, flags);
    load->SetData2(parts);
    load->SetIGZUnknown(info);
    SetCompletion(load, completion);
    Post(load);
}

// Asks for the whole neighbourhood, to be answered with a message of type `loadedType`.
void PostLoad(uint32_t flags, cITSNeighborhoodInfo *info, uint32_t loadedType)
{
    PostLoad(flags, kUnloadAll, info, NewMessage(loadedType, flags).Get());
}

// Asks for the neighbourhood `info` and then its lot `lotName`.
void PostLoadForLot(uint32_t flags, uint32_t apartment, const cIGZString *lotName, cITSNeighborhoodInfo *info)
{
    const MessageRef load = NewMessage(kMsgLoadNeighborhoodForLot, flags);
    load->SetData2(apartment);
    load->SetString(lotName);
    load->SetIGZUnknown(info);
    Post(load);
}

// ---- What the globals have ----

cITSNeighborhoodManager *Neighborhoods() { return As<cITSNeighborhoodManager>(TSGlobals()->GetNeighborhoodManager()); }
cITSFamilyManager *Families() { return As<cITSFamilyManager>(TSGlobals()->GetFamilyManager()); }
cITSNeighborManager *Neighbors() { return As<cITSNeighborManager>(TSGlobals()->GetNeighborManager()); }

cITSNeighborhoodInfo *FirstOf(cITSNeighborhoodManager *neighborhoods)
{
    return static_cast<cITSNeighborhoodInfo *>(neighborhoods->First());
}

// The neighbourhood with this file prefix, else one that accepts the text as its name.
cITSNeighborhoodInfo *FindNeighborhood(cITSNeighborhoodManager *neighborhoods, const cIGZString &name)
{
    void *info = neighborhoods->GetByName(name.ToChar());
    if (!info) info = neighborhoods->FindAccepting(name.ToChar());
    return static_cast<cITSNeighborhoodInfo *>(info);
}

// The main neighbourhood `info` belongs to (itself, when it is one): they have the same file prefix.
cITSNeighborhoodInfo *MainNeighborhoodOf(cITSNeighborhoodInfo *info)
{
    return static_cast<cITSNeighborhoodInfo *>(Neighborhoods()->GetByName(info->GetFilePrefix()->ToChar()));
}

uint32_t GroupOf(cITSNeighborhoodInfo *info) { return info->AsPersistResource()->GetGroup(); }

bool LoadContents(cITSNeighborhoodInfo *info, cRZAutoRefCount<cITSNeighborhood> *out)
{
    const cGZPersistResourceKey key{kNeighborhoodClass, GroupOf(info), 1, 0};
    return PersistSystem()->GetResource(&key.type, kNeighborhoodIid, out->AsPPVoid(), 0, 0) != 0;
}

// Tells the player that the terrain file can't be used (CheckDataFile's answer 1 or 2).
void ShowTerrainProblem(int32_t problem)
{
    const uint16_t entry = problem == 1 ? 0x23 : problem == 2 ? 0x24 : 0;
    cTSString text;
    text.Construct(kTerrainTextTable, entry, kTerrainTextGroup, cTSString::kStringTableType);
    const cRZString body(text.mString);
    const cRZString title;
    Toolbar()->ShowDialog(&body, &title, 0, 0, nullptr);
}

} // namespace

bool cTSGameStateController::DoMessage(void *received)
{
    if (!received) return false;
    cRZAutoRefCount<cIGZMessage2Standard> held;
    if (!static_cast<cIGZUnknown *>(received)->QueryInterface(cIGZMessage2Standard::kIid, held.AsPPVoid())) return false;
    cIGZMessage2Standard *const message = held.Get();

    switch (message->GetType()) {
    // Requests.
    case kMsgQuitRequest: return OnQuitRequest(message);
    case kMsgQuitWithoutFlags: PostQuitRequest(0); return true;
    case kMsgQuitCommand: return OnQuitCommand(message);
    case kMsgGoToChooser: return OnGoToChooser(message);
    case kMsgGoToNeighborhood: return OnGoToNeighborhood(message);
    case kMsgRequestLotFromScript:
        Send(NewMessage(kMsgLotRequestedByScript, 1));
        [[fallthrough]];
    case kMsgRequestLot: return OnRequestLot(message);
    case kMsgPutLotIntoCatalog: return OnPutLotIntoCatalog(message);
    case kMsgClearLot: return OnClearLot(message);
    case kMsgLotCleared: return OnLotCleared(message);
    case kMsgLotClearedAndSaved: return OnLotClearedAndSaved(message);
    case kMsgUserInterfaceReady: OnUserInterfaceReady(message); return true;
    case kMsgRestoreTutorial: return OnRestoreTutorial();
    case kMsgMoveInCinematic: RunCinematicTree("CT - Move In Cinematic"); return true;
    case kMsgPrepareMoveInCinematic: RunCinematicTree("CT - Move In Cinematic - Prep"); return true;
    case kMsgMakingLotTemplate:
        if (message->HasData2()) mMakingLotTemplate = static_cast<gz::AnyBoolean *>(message->GetVoid2())->mValue != 0;
        return true;
    case kMsgCountPendingSave:
        if (message->HasData1()) mPendingSaveTransitionCount += message->GetData1() ? 1 : -1;
        return true;
    case kMsgCountResetAllowed:
        if (message->HasData1()) mResetNeighborhoodAllowCount += message->GetData1() ? 1 : -1;
        return true;

    case kMsgPlayFirstLot: OnPlayFirstLot(); return true;
    case kMsgPlayLot: return OnPlayLot(message);
    case kMsgPlayedLotLoaded: return OnPlayedLotLoaded(message);
    case kMsgPlayNextLot: return OnPlayNextLot(message);

    // Answers.
    case kMsgStartedForNeighborhood: return OnStartedForNeighborhood(message);
    case kMsgStartedForLot: return OnStartedForLot(message);
    case kMsgStartedForChooser: return OnStartedForChooser(message);

    case kMsgLotLoaded: return OnLotLoaded(message);
    case kMsgLotShown: return OnLotShown(message);
    case kMsgLotShownOrReload: return OnLotShownOrReload(message);
    case kMsgLotShownOrNotify: return OnLotShownOrNotify(message);
    case kMsgLotEntered: OnLotEntered(); return true;
    case kMsgLotTransitionBegins: return OnLotTransitionBegins();
    case kMsgLotTransitionEnds: OnLotTransitionEnds(); return true;

    case kMsgSaveLotDone: return OnSaveLotDone(message);
    case kMsgLotLeft: return OnLotLeft(message);
    case kMsgLotLeftToQuit: return OnReadyToQuit(message, false);
    case kMsgLotLeftForChooser: return OnLotLeftForChooser(message);
    case kMsgLotLeftForNeighborhood: return OnLotLeftForNeighborhood(message);
    case kMsgLotLeftForOtherNeighborhood: return OnLotLeftForOtherNeighborhood(message);
    case kMsgLotLeftForLot: return OnLotLeftForLot(message);
    case kMsgLotLeftForSameLot: return OnLotLeftForSameLot(message);
    case kMsgLotLeftForLotElsewhere: return OnLotLeftForLotElsewhere(message);
    case kMsgLotLeftForTemplate: OnLotLeftForTemplate(message); return true;

    case kMsgNeighborhoodSaveDone: return OnNeighborhoodSaveDone(message);
    case kMsgSavedToQuit: return OnReadyToQuit(message, true);
    case kMsgSavedForChooser: return OnSavedForChooser(message);
    case kMsgSavedForChooserFromLot: return OnSavedForChooserFromLot(message);
    case kMsgSavedForNeighborhood: return OnSavedForNeighborhood(message);
    case kMsgSavedForLot: return OnSavedForLot(message);

    case kMsgLoadNeighborhoodForLot: return OnLoadNeighborhoodForLot(message);
    case kMsgNeighborhoodUnloadedForLot: return OnNeighborhoodUnloadedForLot(message);
    case kMsgNeighborhoodLoadedForLot: return OnNeighborhoodLoadedForLot(message);
    case kMsgNeighborhoodReloadedForLot: return OnNeighborhoodReloadedForLot(message);
    case kMsgNeighborhoodLoaded: return OnNeighborhoodLoaded(message);
    case kMsgPreviousNeighborhoodLoaded: return OnPreviousNeighborhoodLoaded(message);
    case kMsgNeighborhoodLoadedOrChooser: return OnNeighborhoodLoadedOrChooser(message);
    case kMsgLoadFirstNeighborhood: return OnLoadFirstNeighborhood(message);
    case kMsgFirstNeighborhoodLoaded: return OnFirstNeighborhoodLoaded(message);

    case kMsgNewNeighborhood: return OnNewNeighborhood(message);
    case kMsgMakeNeighborhood: return OnMakeNeighborhood(message);
    case kMsgImportStep: return OnImportStep(message);
    case kMsgNeighborhoodMade: return OnNeighborhoodMade(message);
    case kMsgNewNeighborhoodSaved: return OnNewNeighborhoodSaved(message);
    case kMsgInstallNextTemplate: OnInstallNextTemplate(); return true;
    case kMsgTemplatesInstalled:
        if (cITSMainToolbar *const toolbar = Toolbar()) toolbar->SetPanelMode(6, 1);
        return true;
    case kMsgRemovingNeighborhood: OnRemovingNeighborhood(message); return true;
    default: return false;
    }
}

// ---- Requests ----

bool cTSGameStateController::AcceptRequest(uint32_t flags)
{
    if (flags & kFlagResetCounts) mPendingSaveTransitionCount = mResetNeighborhoodAllowCount = 1;
    return mPendingSaveTransitionCount > 0;
}

bool cTSGameStateController::OnQuitRequest(cIGZMessage2Standard *message)
{
    if (!message->HasData1()) return false;
    Quit(mPendingSaveTransitionCount > 0 ? message->GetData1() : kFlagResetCounts | kFlagAskPlayer);
    return true;
}

bool cTSGameStateController::OnQuitCommand(cIGZMessage2Standard *message)
{
    if (message->GetData1() != kQuitCommandId) return false;
    TryQuit();
    return true;
}

bool cTSGameStateController::OnGoToChooser(cIGZMessage2Standard *message)
{
    if (!message->HasData1()) return false;
    const uint32_t flags = message->GetData1();
    if (AcceptRequest(flags)) GoToNeighborhoodChooser(flags);
    return true;
}

bool cTSGameStateController::OnGoToNeighborhood(cIGZMessage2Standard *message)
{
    if (!message->HasData1()) return false;
    // From a lot it may be the lot's own neighbourhood; on the start-up screen its name is enough.
    const bool destinationKnown = GetModeId() == kModeLot || message->HasIGZUnknown() ||
                                  (message->HasString() && GetModeId() == kModeStartup);
    if (!destinationKnown) return false;
    const uint32_t flags = message->GetData1();
    if (!AcceptRequest(flags)) return true;

    cRZAutoRefCount<cITSNeighborhoodInfo> info;
    if ((GetNeighborhoodInfo()->IsCategory13WithFlag4() || GetNeighborhoodInfo()->IsCategory16WithFlag4()) &&
        GetActiveFamily() && GetActiveFamily()->GetHomeLot() != 0) {
        // The family that is visiting goes home, whatever neighbourhood was asked for.
        const auto homeLot = static_cast<int32_t>(GetActiveFamily()->GetHomeLot());
        auto *const lots = static_cast<cITSNeighborhoodGroupData *>(TSGlobals()->GetUnidentified34());
        const cRZAutoRefCount<cITSNeighborhood> home(static_cast<cITSNeighborhood *>(lots->GetByKey(homeLot)));
        info = static_cast<cITSNeighborhoodInfo *>(home->GetOwner());
    } else if (message->HasIGZUnknown()) {
        info = NeighborhoodOf(message);
    }
    cRZAutoRefCount<cIGZString> name;
    if (message->HasString()) name = TextOf(message);
    GoToNeighborhood(flags, info.Get(), name.Get());
    return true;
}

bool cTSGameStateController::OnRequestLot(cIGZMessage2Standard *message)
{
    if (!Has(message, kPartData1 | kPartData2 | kPartString)) return false;
    const uint32_t flags = message->GetData1();
    if (!AcceptRequest(flags)) return true;
    const auto apartment = static_cast<int32_t>(message->GetData2());
    const auto name = TextOf(message);
    cRZAutoRefCount<cITSNeighborhoodInfo> info;
    if (message->HasIGZUnknown()) info = NeighborhoodOf(message);
    GoToLot(flags, name.Get(), apartment, info.Get());
    return true;
}

bool cTSGameStateController::OnPutLotIntoCatalog(cIGZMessage2Standard *message)
{
    if (!Has(message, kPartData1 | kPartString)) return false;
    const uint32_t flags = message->GetData1();
    const auto name = TextOf(message);
    cITSNeighborhood *const neighborhood = TSGlobals()->GetNeighborhood();
    if (!name || !neighborhood) return true;
    const cRZAutoRefCount<cITSLotInfo> lot(As<cITSLotInfo>(neighborhood->FindLotByName(name.Get())));
    if (lot) PostWithObject(kMsgClearLot, flags, lot.Get());
    return true;
}

bool cTSGameStateController::OnClearLot(cIGZMessage2Standard *message)
{
    if (!Has(message, kPartData1 | kPartIGZUnknown)) return false;
    const uint32_t flags = message->GetData1();
    const auto lot = LotOf(message);
    if (flags & kFlagEvictFamily) EvictFamily(flags, lot.Get());

    cITSGlobals *const globals = TSGlobals();
    cITSNeighborhood *const neighborhood = globals->GetNeighborhood();
    cITSNeighborManager *const neighbors = Neighbors();
    RefundLotOwner(Families(), neighbors, neighborhood, lot.Get());
    if (flags & kFlagTakeFamilyLots) {
        const int32_t lotNumber = lot->GetLotNumber();
        if (cITSFamily *const family = Families()->FindFamilyByLot(lotNumber)) {
            auto *const lots = static_cast<cITSNeighborhoodGroupData *>(globals->GetUnidentified34());
            TakeLotsFromFamily(family, Neighbors(), lots, true);
        }
    }

    const MessageRef cleared = NewMessage(kMsgLotCleared, flags);
    cleared->SetData2(1);
    cleared->SetIGZUnknown(lot.Get());
    Post(cleared);
    return true;
}

bool cTSGameStateController::OnLotCleared(cIGZMessage2Standard *message)
{
    if (!Has(message, kPartData1 | kPartIGZUnknown)) return false;
    constexpr uint32_t kFlagAddToCatalog = 0x10;
    constexpr uint32_t kFlagRemove = 0x20;
    const uint32_t flags = message->GetData1();
    const auto lot = LotOf(message);
    if (flags & kFlagAddToCatalog) AddLotToCatalog(lot.Get());
    if (flags & kFlagRemove) RemoveLot(lot.Get());
    if (flags & (kFlagAddToCatalog | kFlagRemove | kFlagSaveNeighborhood)) {
        const MessageRef saved = NewMessage(kMsgLotClearedAndSaved, flags);
        saved->SetIGZUnknown(lot.Get());
        PostSaveNeighborhood(kSaveAll, saved.Get(), 0);
    }
    return true;
}

bool cTSGameStateController::OnLotClearedAndSaved(cIGZMessage2Standard *message)
{
    if (!Has(message, kAnswerParts | kPartIGZUnknown)) return false;
    PostWithObject(kMsgLotRequestDone, message->GetData1(), LotOf(message).Get());
    return true;
}

// The tutorial neighbourhood is put back while another one is open.
bool cTSGameStateController::OnRestoreTutorial()
{
    if (GetModeId() != kModeNeighborhood) return false;
    if (!GetNeighborhoodInfo() || GetNeighborhoodInfo()->MatchesName(kTutorial)) return false;
    RestoreTutorialNeighborhood();
    return true;
}

// The last notification is sent again, for the windows that are there only now.
void cTSGameStateController::OnUserInterfaceReady(cIGZMessage2Standard *message)
{
    switch (GetModeId()) {
    case kModeNeighborhood:
    case kModeEnteringNeighborhood:
    case kModeNeighborhoodInLotTransition:
        SendNotification(message->GetData1() ? kNotifyNeighborhoodInTransition : kNotifyNeighborhoodEntered, 0, false);
        break;
    case kModeLot:
    case kModeLoadingLot:
        if (mMakingLotTemplate) SendNotification(kNotifyLotEntered, 0, false);
        break;
    }
}

// The first object of the lot whose definition has type 1 runs its tree of this name.
void cTSGameStateController::RunCinematicTree(const char *treeName)
{
    if (GetModeId() != kModeLot) return;
    ifaces::GscObjectTable *const table = TSGlobals()->GetObjectTable();
    if (!table) return;
    using Objects = std::vector<cRZAutoRefCount<cITSObject>, GZServiceAllocator<cRZAutoRefCount<cITSObject>>>;
    const Objects objects = *static_cast<const Objects *>(table->GetAllObjectsVector());
    for (const auto &object : objects) {
        if (object && object->GetAttributeTable() && object->GetAttributeTable()->GetField(kObjectTypeField) == 1) {
            object->ReportAnimError(treeName, false);
            return;
        }
    }
}

// ---- One lot after the other ----

void cTSGameStateController::OnPlayFirstLot()
{
    if (GetModeId() != kModeNeighborhood) return;
    LeaveNeighborhood();
    if (auto *const lot = static_cast<cITSLotInfo *>(TSGlobals()->GetNeighborhood()->RewindLots()))
        PostWithObject(kMsgPlayLot, 0, lot);
}

bool cTSGameStateController::OnPlayLot(cIGZMessage2Standard *message)
{
    if (!Has(message, kPartData1 | kPartIGZUnknown)) return false;
    const uint32_t flags = message->GetData1();
    const auto lot = LotOf(message);
    LoadLot(flags, false, lot.Get(), uint32_t(-1), 0, NewMessage(kMsgPlayedLotLoaded, flags).Get());
    return true;
}

bool cTSGameStateController::OnPlayedLotLoaded(cIGZMessage2Standard *message)
{
    if (!Has(message, kAnswerParts)) return false;
    if (!Succeeded(message)) {
        ReturnToNeighborhoodFromLot();
        return true;
    }
    mModeId = kModeLot;
    const MessageRef left = NewMessage(kMsgPlayNextLot, kFlagSaveMask);
    left->SetData3(0);
    left->SetIGZUnknown(mCurrentLot.Get());
    left->SetString(new cRZString);
    LeaveLot(kFlagSaveMask, 0, left.Get());
    return true;
}

bool cTSGameStateController::OnPlayNextLot(cIGZMessage2Standard *message)
{
    if (!Has(message, kAnswerParts)) return false;
    const uint32_t flags = message->GetData1();
    if (!Succeeded(message)) return true;
    if (auto *const lot = static_cast<cITSLotInfo *>(TSGlobals()->GetNeighborhood()->NextLot()))
        PostWithObject(kMsgPlayLot, flags, lot);
    else EnterNeighborhood(false, true, false);
    return true;
}

// ---- After the start-up ----

bool cTSGameStateController::OnStartedForNeighborhood(cIGZMessage2Standard *message)
{
    if (!Has(message, kAnswerParts | kPartString)) return false;
    if (!Succeeded(message)) {
        PostQuitRequest(0);
        return true;
    }
    uint32_t flags = message->GetData1();
    cITSNeighborhoodManager *const neighborhoods = Neighborhoods();
    cITSNeighborhoodInfo *info = FindNeighborhood(neighborhoods, *TextOf(message).Get());
    if (!info) {
        flags |= kFlagNoSavedName;
        info = FirstOf(neighborhoods);
    }
    if (!info) {
        ShowBusyWarning();
        PostQuitRequest(0);
        return true;
    }
    PostWithObject(kMsgLoadFirstNeighborhood, flags, info);
    SendNotification(kNotifyToNeighborhood, 0, false);
    return true;
}

// The text is "neighbourhood;lot".
bool cTSGameStateController::OnStartedForLot(cIGZMessage2Standard *message)
{
    if (!Has(message, kAnswerParts | kPartString)) return false;
    if (!Succeeded(message)) {
        PostQuitRequest(0);
        return true;
    }
    cRZString lotName(*TextOf(message).Get());
    cRZString name;
    NextToken(&lotName, ';', &name);
    if (cITSNeighborhoodInfo *const info = FindNeighborhood(Neighborhoods(), name)) {
        PostLoadForLot(message->GetData1(), mRequestedApartment, new cRZString(lotName), info);
        SendNotification(kNotifyToNeighborhood, 0, false);
    } else {
        Post(NewMessage(kMsgGoToChooser, 0));
    }
    return true;
}

bool cTSGameStateController::OnStartedForChooser(cIGZMessage2Standard *message)
{
    if (!Has(message, kAnswerParts)) return false;
    if (!Succeeded(message)) return true;
    ScopedRef audio;
    AcquireAudioResourceManager(&audio);
    if (audio.mObject) static_cast<cITSAudioResourceManager *>(audio.mObject)->StartPreloading();
    EnterNeighborhoodChooser(false);
    audio.ReleaseObject();
    return true;
}

// ---- A lot was loaded ----

void cTSGameStateController::ReturnToNeighborhoodFromLot()
{
    mCurrentLot = mLotBefore;
    EnterNeighborhood(false, true, false);
}

bool cTSGameStateController::OnLotLoaded(cIGZMessage2Standard *message)
{
    if (!Has(message, kAnswerParts | kPartData3 | kPartIGZUnknown)) return false;
    const bool save = message->GetData3() == 1;
    AnswerSaveChoice(message->GetData1(), Succeeded(message), save, ReplyOf(message).Get());
    return true;
}

bool cTSGameStateController::OnLotShown(cIGZMessage2Standard *message)
{
    if (!Has(message, kAnswerParts)) return false;
    if (Succeeded(message)) mModeId = kModeLot;
    else ReturnToNeighborhoodFromLot();
    return true;
}

bool cTSGameStateController::OnLotShownOrReload(cIGZMessage2Standard *message)
{
    if (!Has(message, kAnswerParts)) return false;
    if (Succeeded(message)) {
        mModeId = kModeLot;
        if (const auto completion = TakeCompletion(message)) Post(completion.Get());
    } else {
        mCurrentLot = mLotBefore;
        LoadLot(message->GetData1(), false, mCurrentLot.Get(), uint32_t(-1), 0, message);
    }
    return true;
}

bool cTSGameStateController::OnLotShownOrNotify(cIGZMessage2Standard *message)
{
    if (!Has(message, kAnswerParts)) return false;
    if (Succeeded(message)) {
        mModeId = kModeLot;
    } else {
        mCurrentLot = mLotBefore;
        SendNotification(kNotifyEnteringChooser, 0, false);
    }
    return true;
}

// The family of the lot is home again, or the family that travels has arrived.
void cTSGameStateController::OnLotEntered()
{
    if (!GetNeighborhoodInfo()->IsKind567() &&
        (mCurrentLot->GetLotType() == kDormLotType || mCurrentLot->GetLotType() == kApartmentLotType ||
         mCurrentLot->GetLotType() == kResidentialLotType)) {
        if (cITSFamily *const family = Families()->FindFamilyByLot(mCurrentLot->GetLotNumber()))
            family->SetVacationLot(0);
    }
    if (mLotTransition.mActive) {
        if (cITSFamily *const family = Families()->FindFamilyByLot(mLotTransition.mLotNumber)) {
            if (mLotTransition.mUnidentified01) {
                if (GetNeighborhoodInfo()->IsKind567() && mCurrentLot->GetLotType() == kResidentialLotType)
                    family->SetVacationLot(mCurrentLot->GetLotNumber());
                family->SetBusinessLot(mCurrentLot->GetLotNumber());
                BaseLot(mCurrentLot.Get())->MarkChanged(kUnidentifiedLotFlag40);
            } else {
                family->SetBusinessLot(family->GetVacationLot() == 0 ? mLotTransition.mLotNumber
                                                                     : family->GetVacationLot());
            }
        }
    }
    SendNotification(IsCasLot() ? kNotifyCasEntered : kNotifyLotEntered, 0, false);
}

// The family of the current lot sets out for another one.
bool cTSGameStateController::OnLotTransitionBegins()
{
    if (GetModeId() != kModeLot) return false;
    if (!mCurrentLot || mCurrentLot.Get() == mDefaultLotInfo.Get()) return true;
    if (!mNeighborhoodInfo || mNeighborhoodInfo.Get() == mDefaultNeighborhoodInfo.Get()) return true;
    auto *const simSystem = static_cast<cITSSimSystem *>(GetCachedSingletonC());
    auto *const simulator = static_cast<cITSSimulator *>(TSGlobals()->GetSimulator());
    mLotTransition.mActive = true;
    mLotTransition.mUnidentified01 = false;
    mLotTransition.mLotNumber = mCurrentLot->GetLotNumber();
    mLotTransition.mUnidentified04 = mNeighborhoodInfo->GetNumber();
    mLotTransition.mUnidentified0c = simulator ? simulator->GetStoredClockState() : 0;
    mLotTransition.mUnidentified10 = simSystem->GetFreeWill();
    return true;
}

void cTSGameStateController::OnLotTransitionEnds()
{
    mEndLotTransition = true;
    if (cITSFamily *const family = Families()->FindFamilyByLot(mLotTransition.mLotNumber))
        family->SetBusinessLot(family->GetHomeLot());
}

// ---- The current lot was left ----

bool cTSGameStateController::OnSaveLotDone(cIGZMessage2Standard *message)
{
    if (!Has(message, kAnswerParts | kPartData3)) return false;
    constexpr uint32_t kFlagSaveEverything = 0x10000;
    const uint32_t flags = message->GetData1();
    const uint32_t result = message->GetData2();
    const bool saveNeighborhood = message->GetData3() == 1;
    const MessageRef done = NewMessage(kMsgNeighborhoodSaveDone, 0);
    done->SetData2(result);
    done->SetIGZUnknown(message);
    if (result == 1 && saveNeighborhood)
        PostSaveNeighborhood((flags & kFlagSaveEverything) ? kSaveAll : kSaveWorld, done.Get(), 0);
    else Post(done);
    return true;
}

bool cTSGameStateController::OnLotLeft(cIGZMessage2Standard *message)
{
    if (!Has(message, kAnswerParts | kPartIGZUnknown)) return false;
    FinishLeavingLot(message->GetData1(), Succeeded(message), ReplyOf(message).Get());
    return true;
}

bool cTSGameStateController::OnLotLeftForChooser(cIGZMessage2Standard *message)
{
    if (!Has(message, kAnswerParts)) return false;
    if (Succeeded(message))
        PostSaveNeighborhood(kSaveAll, NewMessage(kMsgSavedForChooserFromLot, message->GetData1()).Get(), 0);
    else RestoreMode();
    return true;
}

void cTSGameStateController::EnterNeighborhoodByFlags(uint32_t flags)
{
    EnterNeighborhood((flags & kFlagKeepLotTransition) != 0, true, (flags & kFlagSkipTemplates) != 0);
}

bool cTSGameStateController::OnLotLeftForNeighborhood(cIGZMessage2Standard *message)
{
    if (!Has(message, kAnswerParts)) return false;
    if (Succeeded(message)) EnterNeighborhoodByFlags(message->GetData1());
    else RestoreMode();
    return true;
}

bool cTSGameStateController::OnLotLeftForOtherNeighborhood(cIGZMessage2Standard *message)
{
    if (!Has(message, kAnswerParts | kPartIGZUnknown)) return false;
    if (!Succeeded(message)) {
        RestoreMode();
        return true;
    }
    mDestinationNeighborhoodInfo = NeighborhoodOf(message);
    if (!mDestinationNeighborhoodInfo) {
        RestoreMode();
        return true;
    }
    SendNotification(kNotifyToNeighborhood, 0, false);
    mPreviousNeighborhoodInfo = mNeighborhoodInfo;
    UnloadNeighborhood(kUnloadAll);
    PostLoad(message->GetData1(), mDestinationNeighborhoodInfo.Get(), kMsgNeighborhoodLoaded);
    return true;
}

bool cTSGameStateController::OnLotLeftForLot(cIGZMessage2Standard *message)
{
    if (!Has(message, kAnswerParts | kPartData3 | kPartString)) return false;
    if (!Succeeded(message)) {
        RestoreMode();
        return true;
    }
    const uint32_t flags = message->GetData1();
    const MessageRef shown = NewMessage(kMsgLotShownOrReload, flags);
    // The completion that came along goes on with its reference.
    if (void *const completion = message->GetVoid4()) shown->SetVoid4(completion);
    if (!LoadLotByName(flags, false, TextOf(message).Get(), message->GetData3(), 0, shown.Get())) RestoreMode();
    return true;
}

bool cTSGameStateController::OnLotLeftForSameLot(cIGZMessage2Standard *message)
{
    if (!Has(message, kAnswerParts | kPartData3 | kPartString)) return false;
    if (!Succeeded(message)) {
        RestoreMode();
        return true;
    }
    const MessageRef loaded = NewMessage(kMsgLotLeftForLot, message->GetData1());
    loaded->SetData3(message->GetData3());
    loaded->SetString(new cRZString(TextOf(message)->ToChar()));
    if (void *const completion = message->GetVoid4()) loaded->SetVoid4(completion);
    UnloadNeighborhood(kUnloadWorld);
    PostLoad(0, kUnloadWorld, GetNeighborhoodInfo(), loaded.Get());
    return true;
}

bool cTSGameStateController::OnLotLeftForLotElsewhere(cIGZMessage2Standard *message)
{
    if (!Has(message, kAnswerParts | kPartData3 | kPartData4 | kPartString | kPartIGZUnknown)) return false;
    const auto info = NeighborhoodOf(message);
    if (!Succeeded(message)) return true;
    const auto lotName = TextOf(message);
    SendNotification(kNotifyToNeighborhood, 0, false);
    LeaveNeighborhood();
    UnloadNeighborhood(kUnloadAll);
    PostLoadForLot(message->GetData1(), message->GetData3(), lotName.Get(), info.Get());
    return true;
}

// Before a neighbourhood is made from a template: the lot is left without being saved.
void cTSGameStateController::OnLotLeftForTemplate(cIGZMessage2Standard *message)
{
    if (GetModeId() == kModeLot && message->GetData2() == 0) return;
    cRZAutoRefCount<cIGZMessage2Standard> reply;
    if (message->HasIGZUnknown()) reply = ReplyOf(message);
    mModeId = kModeLeavingLot;
    mRequestedApartment = -1;

    const MessageRef left = NewMessage(kMsgLotLeft, kFlagResetCounts | kFlagReloadNeighborhood);
    left->SetData2(1);
    left->SetIGZUnknown(reply.Get());
    PostLotSaved(left.Get());
}

// As if the lot had been saved, with nothing more to save: `completion` is the answer to who asked for that.
void cTSGameStateController::PostLotSaved(cIGZMessage2Standard *completion)
{
    const MessageRef saved = NewMessage(kMsgSaveLotDone, kFlagResetCounts | kFlagReloadNeighborhood);
    saved->SetData2(1);
    saved->SetData3(0);
    saved->SetIGZUnknown(completion);
    Post(saved);
}

// ---- The neighbourhood was saved ----

// The message has the answer about the lot (kMsgSaveLotDone) in it, and that one what to go on with.
bool cTSGameStateController::OnNeighborhoodSaveDone(cIGZMessage2Standard *message)
{
    if (!Has(message, kAnswerParts | kPartIGZUnknown)) return false;
    const auto lotSaved = ReplyOf(message);
    const uint32_t flags = lotSaved->GetData1();
    const bool succeeded = Succeeded(lotSaved.Get());
    const bool keepLoaded = lotSaved->GetData3() == 1;
    cRZAutoRefCount<cIGZMessage2Standard> reply;
    if (lotSaved->HasIGZUnknown()) reply = ReplyOf(lotSaved.Get());
    FinishNeighborhoodSave(flags, succeeded, keepLoaded, reply.Get());
    Post(gsc::NewMessage(kMsgLotRequestDone));
    return true;
}

bool cTSGameStateController::OnReadyToQuit(cIGZMessage2Standard *message, bool leaveNeighborhood)
{
    if (!Has(message, kAnswerParts)) return false;
    if (Succeeded(message)) {
        if (leaveNeighborhood) LeaveNeighborhood();
        UnloadNeighborhood(kUnloadAll);
        ShutDownGame();
    } else {
        RestoreMode();
    }
    return true;
}

bool cTSGameStateController::OnSavedForChooser(cIGZMessage2Standard *message)
{
    if (!Has(message, kAnswerParts)) return false;
    if (Succeeded(message)) {
        LeaveNeighborhood();
        UnloadNeighborhood(kUnloadAll);
        SetNeighborhoodInfo(mDefaultNeighborhoodInfo.Get());
        EnterNeighborhoodChooser(false);
    } else {
        RestoreMode();
    }
    return true;
}

bool cTSGameStateController::OnSavedForChooserFromLot(cIGZMessage2Standard *message)
{
    if (!Has(message, kAnswerParts)) return false;
    if (Succeeded(message)) {
        UnloadNeighborhood(kUnloadAll);
        SetNeighborhoodInfo(mDefaultNeighborhoodInfo.Get());
        EnterNeighborhoodChooser((message->GetData1() & kFlagSkipTemplates) != 0);
    } else {
        RestoreMode();
    }
    return true;
}

bool cTSGameStateController::OnSavedForNeighborhood(cIGZMessage2Standard *message)
{
    if (!Has(message, kAnswerParts | kPartIGZUnknown)) return false;
    if (!Succeeded(message)) return true;
    const auto info = NeighborhoodOf(message);
    LeaveNeighborhood();
    UnloadNeighborhood(kUnloadAll);
    PostLoad(message->GetData1(), info.Get(), kMsgNeighborhoodLoaded);
    return true;
}

bool cTSGameStateController::OnSavedForLot(cIGZMessage2Standard *message)
{
    if (!Has(message, kAnswerParts | kPartData3 | kPartData4 | kPartString | kPartIGZUnknown)) return false;
    const uint32_t flags = message->GetData1();
    const uint32_t apartment = message->GetData3();
    const auto info = NeighborhoodOf(message);
    const auto lotName = TextOf(message);
    cITSNeighborhoodInfo *const current = GetNeighborhoodInfo();
    LeaveNeighborhood();
    if (current == info.Get()) {
        LoadLotByName(flags, false, lotName.Get(), apartment, message->GetData4(),
                      NewMessage(kMsgLotShown, flags).Get());
    } else {
        UnloadNeighborhood(kUnloadAll);
        PostLoadForLot(flags, apartment, new cRZString(*lotName.Get()), info.Get());
    }
    return true;
}

// ---- A neighbourhood was loaded ----

bool cTSGameStateController::OnLoadNeighborhoodForLot(cIGZMessage2Standard *message)
{
    if (!Has(message, kAnswerParts | kPartString | kPartIGZUnknown)) return false;
    const uint32_t flags = message->GetData1();
    const MessageRef unloaded = NewMessage(kMsgNeighborhoodUnloadedForLot, flags);
    unloaded->SetIGZUnknown(NeighborhoodOf(message).Get());
    const MessageRef loaded = NewMessage(kMsgNeighborhoodLoadedForLot, flags);
    loaded->SetData3(message->GetData2());
    loaded->SetString(new cRZString(*TextOf(message).Get()));
    SetCompletion(unloaded, loaded.Get());
    Post(unloaded);
    return true;
}

bool cTSGameStateController::OnNeighborhoodUnloadedForLot(cIGZMessage2Standard *message)
{
    if (!Has(message, kPartData1 | kPartData4 | kPartIGZUnknown)) return false;
    const auto loaded = TakeCompletion(message);
    loaded->SetData2(0);
    PostLoad(message->GetData1(), kUnloadAll, NeighborhoodOf(message).Get(), loaded.Get());
    return true;
}

bool cTSGameStateController::OnNeighborhoodLoadedForLot(cIGZMessage2Standard *message)
{
    if (!Has(message, kAnswerParts | kPartData3 | kPartString)) return false;
    const uint32_t flags = message->GetData1();
    if (!Succeeded(message)) {
        ShowBusyWarning();
        PostQuitRequest(0);
    } else if (flags & kFlagNoSavedName) {
        EnterNeighborhood(false, true, false);
    } else {
        LoadLotByName(flags, true, TextOf(message).Get(), message->GetData3(), 0,
                      NewMessage(kMsgLotShown, flags).Get());
    }
    return true;
}

bool cTSGameStateController::OnNeighborhoodReloadedForLot(cIGZMessage2Standard *message)
{
    if (!Has(message, kAnswerParts | kPartData3 | kPartString)) return false;
    if (Succeeded(message)) {
        const uint32_t flags = message->GetData1();
        LoadLotByName(flags, true, TextOf(message).Get(), message->GetData3(), 0,
                      NewMessage(kMsgLotShownOrNotify, flags).Get());
    } else {
        mCurrentLot = mLotBefore;
        SendNotification(kNotifyEnteringChooser, 0, false);
    }
    return true;
}

bool cTSGameStateController::OnNeighborhoodLoaded(cIGZMessage2Standard *message)
{
    if (!Has(message, kAnswerParts)) return false;
    const uint32_t flags = message->GetData1();
    if (Succeeded(message)) EnterNeighborhoodByFlags(flags);
    else PostLoad(flags, mPreviousNeighborhoodInfo.Get(), kMsgPreviousNeighborhoodLoaded);
    return true;
}

bool cTSGameStateController::OnPreviousNeighborhoodLoaded(cIGZMessage2Standard *message)
{
    if (!Has(message, kAnswerParts)) return false;
    if (Succeeded(message)) {
        EnterNeighborhoodByFlags(message->GetData1());
    } else {
        ShowBusyWarning();
        PostQuitRequest(0);
    }
    return true;
}

bool cTSGameStateController::OnNeighborhoodLoadedOrChooser(cIGZMessage2Standard *message)
{
    if (!Has(message, kAnswerParts)) return false;
    if (Succeeded(message)) EnterNeighborhood(false, true, false);
    else Post(NewMessage(kMsgGoToChooser, 0));
    return true;
}

bool cTSGameStateController::OnLoadFirstNeighborhood(cIGZMessage2Standard *message)
{
    if (!Has(message, kPartData1 | kPartIGZUnknown)) return false;
    PostLoad(message->GetData1(), NeighborhoodOf(message).Get(), kMsgFirstNeighborhoodLoaded);
    return true;
}

bool cTSGameStateController::OnFirstNeighborhoodLoaded(cIGZMessage2Standard *message)
{
    if (!Has(message, kAnswerParts)) return false;
    const uint32_t flags = message->GetData1();
    if (Succeeded(message)) {
        EnterNeighborhood(false, true, false);
    } else if (flags & kFlagNoSavedName) {
        ShowBusyWarning();
        PostQuitRequest(0);
    } else {
        PostWithObject(kMsgLoadFirstNeighborhood, flags | kFlagNoSavedName, FirstOf(Neighborhoods()));
    }
    return true;
}

// ---- A neighbourhood is made ----

// The new one gets its info; what is open is saved before the rest is made (kMsgMakeNeighborhood).
bool cTSGameStateController::OnNewNeighborhood(cIGZMessage2Standard *message)
{
    if (!message->HasIGZUnknown()) return false;
    const auto specification = ObjectOf<cITSNewNeighborhoodSpecification>(message, kNewNeighborhoodIid);
    if (!specification->GetTemplate()) {
        const cRZString terrainFile(*specification->GetTerrainFile());
        auto *const scenes = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService());
        if (const int32_t problem = scenes->CheckDataFile(terrainFile.ToChar()); problem != -1) {
            ShowTerrainProblem(problem);
            return true;
        }
    }

    mRequestMode = GetModeId();
    cRZString prefix;
    Neighborhoods()->NextFreeName(&prefix);
    cRZAutoRefCount<cITSNeighborhoodInfo> info;
    GZCOM()->GetClassObject(kNeighborhoodInfoClass, kNeighborhoodInfoIid, info.AsPPVoid());
    specification->DescribeNeighborhood(info.Get());
    info->SetFilePrefix(prefix.ToChar());
    info->SetNumber(-1);
    const uint32_t kind = info->GetKind();
    info->SetFieldAC(kind == kDowntownKind);
    mPreviousNeighborhoodInfo = mNeighborhoodInfo;
    mDestinationNeighborhoodInfo = info;

    const MessageRef make = NewMessage(kMsgMakeNeighborhood, 0);
    make->SetIGZUnknown(specification.Get());
    uint32_t notifyType = kind == kMainKind || kind == kCollegeKind ? kNotifyToNeighborhood : kNotifyMakingNeighborhood;
    if (mInstallingTemplates || GetModeId() == kModeLot) notifyType = kNotifyMakingNeighborhood;

    if (!mInstallingTemplates && GetModeId() == kModeLot) {
        // 0x10000: save everything. 0x2000: FinishLeavingLot (0xc3705e) has the scene save its neighbourhood animation too
        // (message 0xd7, cTSSGSystem).
        constexpr uint32_t kSaveAllAndAnimation = 0x12000;
        const MessageRef left = gsc::NewMessage(kMsgLotLeftForTemplate);
        left->SetIGZUnknown(make.Get());
        const MessageRef save = NewMessage(kMsgSaveLot, kSaveAllAndAnimation | kFlagSaveMask | kFlagAskPlayer);
        save->SetData2(notifyType);
        save->SetIGZUnknown(left.Get());
        Post(save);
    } else if (GetModeId() == kModeNeighborhood) {
        PostSaveNeighborhood(kSaveAll, make.Get(), notifyType);
    } else {
        SendNotification(notifyType, 0, false);
        Post(make);
    }
    return true;
}

bool cTSGameStateController::OnMakeNeighborhood(cIGZMessage2Standard *message)
{
    if (!message->HasIGZUnknown()) return false;
    const auto specification = ObjectOf<cITSNewNeighborhoodSpecification>(message, kNewNeighborhoodIid);
    if (specification && !CreateNeighborhood(specification.Get())) {
        const MessageRef made = NewMessage(kMsgNeighborhoodMade, 0);
        made->SetData2(0);
        Post(made);
    }
    return true;
}

// Data 1: a main neighbourhood was made. Else the contents of another one (the object) are added to it, one step (data 2)
// for each time this message comes.
bool cTSGameStateController::OnImportStep(cIGZMessage2Standard *message)
{
    if (!Has(message, kAnswerParts)) return false;
    const auto step = static_cast<int32_t>(message->GetData2());
    bool done = true;
    if (message->GetData1() != 0) {
        ImportSharedNeighborhood();
        TSGlobals()->GetNeighborhood()->LoadLots();
    } else {
        const bool withLots = message->GetData3() != 0;
        if (message->GetIGZUnknown()) {
            if (const auto source = NeighborhoodOf(message))
                done = ImportNeighborhoodStep(source.Get(), mNeighborhoodInfo.Get(), withLots, step);
        }
    }
    if (done) {
        const MessageRef made = NewMessage(kMsgNeighborhoodMade, 0);
        made->SetData2(1);
        Post(made);
    } else {
        message->SetData2(step + 1);
        const MessageRef later = gsc::NewMessage(kMsgPostLater);
        later->SetIGZUnknown(message);
        Post(later);
    }
    return true;
}

bool cTSGameStateController::OnNeighborhoodMade(cIGZMessage2Standard *message)
{
    if (!Has(message, kAnswerParts)) return false;
    if (Succeeded(message)) {
        ResourceManager(PersistSystem())->AdvanceCacheGenerations();
        mModeId = kModeNeighborhood;
        PostSaveNeighborhood(kSaveAll, NewMessage(kMsgNewNeighborhoodSaved, 0).Get(), 0);
    } else if (mRequestMode == kModeNeighborhood) {
        mNeighborhoodInfo = mPreviousNeighborhoodInfo;
        const MessageRef back = NewMessage(kMsgGoToNeighborhood, kFlagReloadNeighborhood);
        back->SetString(new cRZString(*mNeighborhoodInfo->GetName()));
        Post(back);
    } else {
        EnterNeighborhoodChooser(false);
    }
    return true;
}

bool cTSGameStateController::OnNewNeighborhoodSaved(cIGZMessage2Standard *message)
{
    if (!message->HasData1()) return false;
    Neighborhoods()->Save();
    if (mRequestMode == kModeLot || mInstallingTemplates) {
        // Back to the neighbourhood of the lot, and on with the next template.
        UnloadNeighborhood(kUnloadAll);
        SetNeighborhoodInfo(mPreviousNeighborhoodInfo.Get());
        PostLoad(0, GetNeighborhoodInfo(), kMsgInstallNextTemplate);
    } else if (mNeighborhoodInfo->GetKind() == kMainKind || mNeighborhoodInfo->GetKind() == kCollegeKind) {
        EnterNeighborhood(false, true, false);
    } else {
        constexpr uint32_t kFlagNoNotification = 0x20000; // GoToNeighborhood (0xc3ba30) then sends no kNotifyToNeighborhood
        PostWithObject(kMsgGoToNeighborhood, kFlagNoNotification, mPreviousNeighborhoodInfo.Get());
    }
    return true;
}

// Without another template, the lot that was left for them is loaded again.
void cTSGameStateController::OnInstallNextTemplate()
{
    mInstallingTemplates = StartNextTemplate();
    if (mInstallingTemplates) return;
    mPendingSaveTransitionCount = mResetNeighborhoodAllowCount = 1;
    mCurrentLot = mLotBefore;
    Send(gsc::NewMessage(kMsgUnidentifiedAfterTemplates));

    const MessageRef reload = NewMessage(kMsgLotLeftForSameLot, kFlagResetCounts | kFlagReloadNeighborhood);
    reload->SetData3(uint32_t(-1));
    reload->SetString(new cRZString(*BaseLot(mCurrentLot.Get())->GetName()));
    const MessageRef installed = gsc::NewMessage(kMsgTemplatesInstalled);
    SetCompletion(reload, installed.Get());
    mRequestedApartment = -1;
    PostLotSaved(reload.Get());
}

// ---- A neighbourhood goes away ----

// Its people lose their lots there, and the main neighbourhood it belongs to forgets it.
void cTSGameStateController::OnRemovingNeighborhood(cIGZMessage2Standard *message)
{
    if (!message->HasData1()) return;
    cITSNeighborhoodManager *const neighborhoods = Neighborhoods();
    if (!neighborhoods) return;
    auto *const info = static_cast<cITSNeighborhoodInfo *>(neighborhoods->GetById(message->GetData1()));
    if (!info || info == GetNeighborhoodInfo()) return;
    cITSNeighborhoodInfo *const mainInfo = MainNeighborhoodOf(info);

    cRZAutoRefCount<cITSNeighborhood> neighborhood;
    if (!LoadContents(info, &neighborhood)) return;
    cRZAutoRefCount<cITSNeighborhood> mainNeighborhood;
    if (info != mainInfo) {
        LoadContents(mainInfo, &mainNeighborhood);
        neighborhood->SetDelegate(mainNeighborhood.Get());
    }
    neighborhood->Initialize(info);
    if (neighborhood->LoadLots()) SettleLots(neighborhood.Get(), info, mainInfo);
    neighborhood->Shutdown();
    if (GetModeId() == kModeNeighborhoodChooser) return;
    // ORIGINAL-BUG: 0xc3213a asks the main neighbourhood without a check, but there is none here for one that is a main
    // neighbourhood itself. Those are removed in the chooser only.
    if (auto *const lots = static_cast<cITSNeighborhoodGroupData *>(mainNeighborhood->GetSecondOwner()))
        lots->Remove(GroupOf(info));
}

// Drops the lots of a neighbourhood that goes away: their families and owners get the value, and the packages are closed.
void cTSGameStateController::SettleLots(cITSNeighborhood *neighborhood, cITSNeighborhoodInfo *info,
                                        cITSNeighborhoodInfo *mainInfo)
{
    cRZString lotsPath;
    BuildNeighborhoodLotsPath(info->GetFilePrefix(), &lotsPath, true, -1);
    cRZAutoRefCount<cITSFamilyManager> families;
    GZCOM()->GetClassObject(kFamilyManagerClass, kFamilyManagerIid, families.AsPPVoid());
    cRZAutoRefCount<cITSNeighborManager> neighbors;

    // The people are the loaded ones, unless none are or those of another main neighbourhood.
    const bool noneLoaded =
        GetModeId() == kModeNeighborhoodChooser && mNeighborhoodInfo.Get() == mDefaultNeighborhoodInfo.Get();
    const bool loadPeople =
        noneLoaded || (GetNeighborhoodInfo() && MainNeighborhoodOf(GetNeighborhoodInfo()) != mainInfo);
    if (loadPeople) {
        const uint32_t group = GroupOf(mainInfo);
        families->RegisterMessages();
        families->Load(group);
        const cGZPersistResourceKey key{kNeighborManagerClass, group, 0, 0};
        PersistSystem()->GetResource(&key.type, kNeighborManagerIid, neighbors.AsPPVoid(), 0, 0);
        neighbors->RegisterMessages();
        neighbors->Reload(group, 1);
    } else {
        families = Families();
        neighbors = Neighbors();
    }

    cITSPersistSystem *const persist = PersistSystem();
    auto *lot = static_cast<cITSLotInfo *>(neighborhood->RewindLots());
    while (lot) {
        cRZString path;
        path.Append(lotsPath);
        path.Append(*lot->GetName());
        path.mString += kPackageExtension;
        cRZFileName file(path);
        const cRZString name(*file.GetNameSplit());
        file.Assemble(kDriveAndDirectory);
        cRZAutoRefCount<cIGZPersistDBSegment> package;
        As<cITSPersistOpenSegmentView>(persist)->OpenSegment(kPersistDBSegmentIid, package.AsPPVoid(), 1, &file.mFull,
                                                             &name, 1, 1);
        if (info != mainInfo) {
            MoveFamilyOut(families.Get(), neighborhood, lot);
            RefundLotOwner(families.Get(), neighbors.Get(), neighborhood, lot);
        }
        persist->ReleaseSegmentsForFile(lot->GetName(), 1);
        lot = static_cast<cITSLotInfo *>(neighborhood->NextLot());
    }
    neighborhood->ResetLots();
    families->Save();
    neighbors->Save(0);
    if (loadPeople) {
        families->Unload();
        families->UnregisterMessages();
        neighbors->Reset();
        neighbors->UnregisterMessages();
    }
}

bool __fastcall cTSGameStateControllerAdapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<cTSGameStateController *>(face)->cTSGameStateController::DoMessage(message);
}
