// cTSGameStateController: the steps its DoMessage (0xc31a9e) runs. Each leaves or enters one of the game's modes
// (start-up, neighbourhood chooser, neighbourhood, lot) and posts the messages that the loading and saving controllers
// answer.
#include "ts/cTSGameStateController.h"
#include "ts/cTSGameStateControllerParts.h"

#include "app/AppInit.h"
#include "app/WinMain.h" // AppCaptionString
#include "cas/cTSBinCatalog.h"
#include "game/vtable.h" // As: views what the globals give as the hand-written interfaces
#include "gz/GraphicServices.h"
#include "gz/PadSlots.h"
#include "gz/cGZAny.h"
#include "gz/cGZDrawContextRenderToHardware.h" // ts2_rva_105f808
#include "gz/cGZMessageServer2.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZOStream.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cIGZPropertySet.h"
#include "ifaces/GscObjectTable.h"
#include "misc/UtilitiesC.h"
#include "rz/PathFileOps.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZFile.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "rz/cRZVariant.h"
#include "sg/cCameraEffectsSupport.h"
#include "sg/cObjectModule.h"
#include "ts/TSNeighborhoodPaths.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSPersistContext.h"
#include "ts/cITSStringPool.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSCommonSystem.h"
#include "ts/cTSConfigurationManager.h"
#include "ts/cTSEnvironmentScoreManager.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSFamilyRelationshipArray.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSLot.h"
#include "ts/cTSLotCatalog.h"
#include "ts/cTSNHoodOccupantManager.h"
#include "ts/cTSNHoodTerrain.h"
#include "ts/cTSNeighborGeneticDataTable.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSNeighborhoodGroupData.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSNeighborhoodManager.h"
#include "ts/cTSObjectFolder.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSObjectTypeAttributeManager.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSRouteManager.h"
#include "ts/cTSSimSystem.h" // GetCachedWinMgr
#include "ts/cTSSimulator.h"
#include "ts/cTSString.h"
#include "ts/cTSWantSimulator.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIServiceManager.h"

#include <new>
#include <utility>

using namespace gsc;

namespace {

constexpr uint32_t kOStreamIid = 0xc51b11cb;
constexpr uint32_t kThumbnailIid = 0x20732180;

// The dialogs' texts and answers.
constexpr uint16_t kGameStateTextTable = 0x99;
constexpr uint32_t kGameStateTextGroup = 0x7fa7dc7c;
constexpr uint16_t kResetNeighborhoodTextTable = 0xd2;
constexpr uint32_t kResetNeighborhoodTextGroup = 0x7f3a262a;
constexpr uint32_t kDialogId = 0x8c3512b6;
constexpr uint32_t kDialogTwoButtons = 0x30003;
constexpr uint32_t kDialogThreeButtons = 0x30004;
constexpr uint32_t kAnswerSave = 0x5301814c;
constexpr uint32_t kAnswerCancelSave = 0x53018147;
constexpr uint32_t kAnswerCancelLeave = 0x53018149;

// ---- Views of objects without a hand-written interface. Only the slots called here are declared. ----

// What the memory simulator and the attraction manager have in common here.
class cIUnidentifiedShutdown4 : public padslots::PadAfter<cIGZUnknown, 1> {
public:
    virtual void Shutdown() = 0; // slot 4
};

// cITSGlobals' object table (the simulation's objects), one class for each stretch of its slots.
class cITSObjectTable4 : public padslots::PadAfter<cIGZUnknown, 1> {
public:
    virtual void Shutdown() = 0; // slot 4
};
class cITSObjectTable8 : public padslots::PadAfter<cITSObjectTable4, 3> {
public:
    virtual void SetObjectsLoaded(uint32_t state) = 0; // slot 8
};
class cITSObjectTable13 : public padslots::PadAfter<cITSObjectTable8, 3> {
public:
    virtual bool GetModule(uint32_t id, uint32_t iid, void **out) = 0; // slot 12, 0x423700
    virtual bool RemoveModule(uint32_t id) = 0;                        // slot 13, 0x4239e0
};
class cITSObjectTable : public padslots::PadAfter<cITSObjectTable13, 10> {
public:
    virtual void DeleteAllObjects() = 0; // slot 24, 0x4267d0
};

// The toolbar's window +0xe0, a cITSWinProcNeighborhoodUCP (ui/cITSWinProcNeighborhoodUCP.h).
class cINeighborhoodPanel : public cIGZUnknown {
public:
    virtual uint32_t GetMode() = 0; // slot 3
};

// The UI's thumbnail service.
class cITSUIThumbnailService : public padslots::PadAfter<cIGZUnknown, 49> {
public:
    virtual bool GetNeighborhoodThumbnail(cITSNeighborhoodInfo *info, uint32_t iid, void **out) = 0; // slot 52
};

// ---- Services ----

nTSCASCore::cITSBinCatalog *BinCatalog()
{
    return CachedService<nTSCASCore::cITSBinCatalog, ts2_rva_10faf78, 0x0c4f252f, 0x2c4f2954>();
}

cITSSimulator *Simulator() { return static_cast<cITSSimulator *>(GetCachedSimulator()); }

// ---- Small steps ----

void LoadText(cTSString &out, uint16_t table, uint16_t entry, uint32_t group)
{
    out.Construct(table, entry, group, cTSString::kStringTableType);
}

bool IsCasName(const cIGZString *name)
{
    return name->IsEqual("CAS!", uint32_t(-1), false) || name->IsEqual("YACAS!", uint32_t(-1), false);
}

template <class T> T *LastOf(const OwnedRefVector &list) { return static_cast<T *>(list.mLast[-1]); }

void DropLast(OwnedRefVector &list)
{
    LastOf<cIGZUnknown>(list)->Release();
    --list.mLast;
}

// The package the lot was read from, or null.
// ORIGINAL-BUG: 0xc36286 and 0xc370bf never release the reference FindSegmentWithKey gives them.
cIGZPersistDBSegment *FindLotSegment(cITSPersistSystem *persist, cITSLotInfo *lot)
{
    const cGZPersistResourceKey key = lot->AsPersistResource()->GetKey();
    cIGZPersistDBSegment *segment = nullptr;
    return ResourceManager(persist)->FindSegmentWithKey(key, &segment) ? segment : nullptr;
}

} // namespace

// ---- The templates to install ----

cTSTemplatesToInstallFilter::cTSTemplatesToInstallFilter()
{
    mInstalledBegin = nullptr;
    mInstalledEnd = nullptr;
    mCategories = appinit::GetOptionMask() & ~1u;

    auto *const controller = static_cast<cITSGameStateController *>(GetGameStateController());
    if (!controller) return;
    cITSNeighborhoodInfo *const info = controller->GetNeighborhoodInfo();
    if (!info) return;
    auto *const neighborhoods = As<cITSNeighborhoodManager>(TSGlobals()->GetNeighborhoodManager());
    if (!neighborhoods) return;

    const cRZString prefix(*info->GetFilePrefix());
    OwnedRefVector installed;
    neighborhoods->GetNamedList(prefix.ToChar(), &installed);
    mInstalledBegin = std::exchange(installed.mFirst, nullptr);
    mInstalledEnd = std::exchange(installed.mLast, nullptr);
    mInstalledCapacity = std::exchange(installed.mEnd, nullptr);
}

cTSTemplatesToInstallFilter::~cTSTemplatesToInstallFilter()
{
    ServiceRefVector installed{};
    installed.mFirst = mInstalledBegin;
    installed.mLast = mInstalledEnd;
    installed.mEnd = mInstalledCapacity;
    installed.ReleaseAndFree();
}

bool cTSGameStateController::StartNextTemplate()
{
    const cIGZCmdLine *const commandLine = RZFramework()->CommandLine();
    if (commandLine->IsSwitchPresent(cRZString("templatedev")) || commandLine->IsSwitchPresent(cRZString("nhdev")))
        return false;

    if (mLinkedObjects.Size() == 0) {
        auto *const neighborhoods = As<cITSNeighborhoodManager>(TSGlobals()->GetNeighborhoodManager());
        cTSTemplatesToInstallFilter filter;
        neighborhoods->FilterWith(&mLinkedObjects, &filter);
    }
    if (mLinkedObjects.Size() == 0) return false;

    mModeId = kModeInstallingTemplate;
    const cRZAutoRefCount<cITSNeighborhoodInfo> info(LastOf<cITSNeighborhoodInfo>(mLinkedObjects));
    DropLast(mLinkedObjects);
    cRZAutoRefCount<cITSNewNeighborhoodSpecification> specification;
    GZCOM()->GetClassObject(kNewNeighborhoodClass, kNewNeighborhoodIid, specification.AsPPVoid());
    if (info->GetKind() == kTemplateKind) {
        specification->SetTemplate(info.Get());
        if (cITSUIServiceManager *const services = GetUIServiceManager()) {
            cRZAutoRefCount<cIGZUnknown> thumbnail;
            if (services->GetService3()) {
                static_cast<cITSUIThumbnailService *>(GetUIServiceManager()->GetService3())
                    ->GetNeighborhoodThumbnail(info.Get(), kThumbnailIid, thumbnail.AsPPVoid());
            }
            if (thumbnail) specification->SetThumbnail(thumbnail.Get());
        }
    } else {
        // The specification that came with the item (KeepItem).
        specification = LastOf<cITSNewNeighborhoodSpecification>(mItems);
        DropLast(mItems);
    }

    const MessageRef message = NewMessage(kMsgNewNeighborhood);
    message->SetIGZUnknown(specification.Get());
    Post(message);
    return true;
}

// ---- Notices, quitting, starting ----

void cTSGameStateController::SendNotification(uint32_t type, uint32_t data1, bool data2)
{
    if (type == 0) return;
    const MessageRef message = NewMessage(type);
    message->SetData1(data1);
    message->SetData2(data2);
    Send(message);
}

void cTSGameStateController::PostQuitRequest(uint32_t flags)
{
    const MessageRef message = NewMessage(kMsgQuitRequest);
    message->SetData1(flags);
    Post(message);
}

bool cTSGameStateController::TryQuit()
{
    bool canQuit = HasPendingSaveTransition();
    auto *const windows = static_cast<cIGZWinMgr *>(GetCachedWinMgr());
    if (windows && windows->IsModal()) canQuit = false;
    if (ShouldDeferLoadStep()) canQuit = false;
    if (canQuit) PostQuitRequest(kFlagAskPlayer | kFlagSaveMask);
    return canQuit;
}

void __cdecl cTSGameStateController::ShowBusyWarning()
{
    auto *const windows = static_cast<cIGZWinMgr *>(GetCachedServiceObjectD());
    cTSString text;
    LoadText(text, kGameStateTextTable, 0xf, kGameStateTextGroup);
    windows->DoMessageBox(text.AsInterface(), &winmain::AppCaptionString(), 0, 1, 0);
}

void cTSGameStateController::PostStart(uint32_t flags, uint32_t notifyType, const cIGZString *neighborhoodName)
{
    const MessageRef message = NewMessage(kMsgStart);
    message->SetData1(flags);
    message->SetData2(notifyType);
    message->SetString(new cRZString(*neighborhoodName));
    Post(message);
}

void cTSGameStateController::ChooseStartingNeighborhood(const cIGZString *name, cRZString *out, uint32_t *flags)
{
    if (!out) return;
    out->Erase(0, uint32_t(-1));
    if (name) out->Copy(*name);
    if (out->Strlen() == 0) {
        Settings settings;
        gz::AnyString setting;
        if (settings.Get("lastLoadedNeighborhood", &setting)) out->Copy(*setting.mString);
        if (out->Strlen() == 0 && settings.Get("startingNeighborhood", &setting)) out->Copy(*setting.mString);
    }
    if (!flags) return;
    if (out->Strlen() == 0) *flags |= kFlagNoSavedName;
    else *flags &= ~kFlagNoSavedName;
}

void cTSGameStateController::RestoreMode() { mModeId = mRequestMode; }

void cTSGameStateController::ClearLotTransition()
{
    mEndLotTransition = false;
    mLotTransition.mActive = false;
    mLotTransition.mUnidentified01 = false;
    mLotTransition.mUnidentified04 = 0;
    mLotTransition.mLotNumber = 0;
    mLotTransition.mUnidentified0c = 0;
    mLotTransition.mUnidentified10 = 0;
}

bool cTSGameStateController::AskBeforeLeaving(uint32_t flags, uint32_t *outFlags)
{
    const uint32_t mode = GetModeId();
    const uint32_t requestMode = mRequestMode;
    mModeId = kModeAskingPlayer;
    const int32_t pendingSaves = std::exchange(mPendingSaveTransitionCount, 0);

    bool proceed = true;
    bool save = (flags & kFlagSaveMask) != 0;
    *outFlags = flags;
    if (flags & kFlagAskPlayer) {
        cTSString text;
        if (flags & kFlagOfferSave) {
            LoadText(text, kGameStateTextTable, 7, kGameStateTextGroup);
            cITSMainToolbar *const toolbar = Toolbar();
            const uint32_t answer =
                toolbar->ShowDialog(text.AsInterface(), toolbar->GetGameTitle(), kDialogThreeButtons, kDialogId, nullptr);
            save = answer == kAnswerSave;
            proceed = answer != kAnswerCancelSave;
        } else {
            LoadText(text, kGameStateTextTable, 3, kGameStateTextGroup);
            cTSString special;
            if (mLotTransition.mActive) {
                if (CanResetNeighborhood())
                    LoadText(special, kResetNeighborhoodTextTable, 0x13, kResetNeighborhoodTextGroup);
                else LoadText(special, kGameStateTextTable, 0x12, kGameStateTextGroup);
                text.Assign(&special);
            } else if (!CanResetNeighborhood()) {
                LoadText(special, kGameStateTextTable, 0x20, kGameStateTextGroup);
                text.Assign(&special);
            }
            cITSMainToolbar *const toolbar = Toolbar();
            const uint32_t answer =
                toolbar->ShowDialog(text.AsInterface(), toolbar->GetGameTitle(), kDialogTwoButtons, kDialogId, nullptr);
            proceed = answer != kAnswerCancelLeave;
        }
    }

    if (!save) *outFlags &= ~kFlagSaveMask;
    else if (flags & kFlagOfferSave) *outFlags |= kFlagSaveMask;
    else *outFlags |= kFlagSaveNeighborhood;

    mModeId = mode;
    mRequestMode = requestMode;
    mPendingSaveTransitionCount = pendingSaves;
    if (proceed) {
        ServiceQueryHolder windows;
        windows.QueryWithIdsA();
        static_cast<cIGZWinMgr *>(windows.mObject)->SetDesignHeight(ts2_rva_105f808);
        windows.ReleaseObject();
    }
    return proceed;
}

void cTSGameStateController::Quit(uint32_t flags)
{
    const uint32_t previousMode = mRequestMode;
    mRequestMode = GetModeId();
    uint32_t leaveFlags = 0;
    switch (GetModeId()) {
    case kModeLot: {
        const bool modified = Toolbar()->IsModified();
        const bool canSave = CanResetNeighborhood();
        if (!canSave) flags &= ~kFlagSaveLot;
        else if (modified) flags |= kFlagOfferSave;
        if (!AskBeforeLeaving(flags, &leaveFlags)) {
            RestoreMode();
            return;
        }
        leaveFlags &= ~kFlagAskPlayer;
        if (!canSave) leaveFlags &= ~kFlagSaveNeighborhood;
        if (leaveFlags & kFlagSaveMask) leaveFlags |= 0x10000;

        const MessageRef lotLeft = NewMessage(kMsgLotLeftToQuit);
        lotLeft->SetData1(leaveFlags);
        lotLeft->SetData3(0);
        lotLeft->SetIGZUnknown(mCurrentLot.Get());
        lotLeft->SetString(new cRZString());
        LeaveLot(leaveFlags, kNotifyQuitting, lotLeft.Get());
        break;
    }
    case kModeStartup:
        ShutDownGame();
        break;
    case kModeNeighborhoodChooser:
        if (!AskBeforeLeaving(flags | 0x3000, &leaveFlags)) {
            RestoreMode();
            return;
        }
        SendNotification(kNotifyQuitting, 0, false);
        ShutDownGame();
        break;
    case kModeNeighborhood: {
        if (!AskBeforeLeaving(flags | 0x3000, &leaveFlags)) {
            RestoreMode();
            return;
        }
        const MessageRef saved = NewMessage(kMsgSavedToQuit);
        saved->SetData1(leaveFlags);
        PostSaveNeighborhood(3, saved.Get(), kNotifyQuitting);
        break;
    }
    case kModeShutDown:
        RestoreMode();
        return;
    default:
        mRequestMode = previousMode;
        return;
    }
    mLeavingGame = true;
}

void cTSGameStateController::GoToNeighborhoodChooser(uint32_t flags)
{
    mRequestMode = GetModeId();
    switch (GetModeId()) {
    case kModeLot: {
        const MessageRef lotLeft = NewMessage(kMsgLotLeftForChooser);
        lotLeft->SetData1(flags);
        lotLeft->SetData3(0);
        lotLeft->SetIGZUnknown(mCurrentLot.Get());
        lotLeft->SetString(new cRZString());
        LeaveLot(flags, kNotifyToChooser, lotLeft.Get());
        break;
    }
    case kModeStartup: {
        const cRZString noName;
        PostStart(flags, (flags & 0x8000) ? kMsgQuitWithoutFlags : kMsgStartedForChooser, &noName);
        break;
    }
    case kModeNeighborhood: {
        const MessageRef saved = NewMessage(kMsgSavedForChooser);
        saved->SetData1(flags);
        SendNotification(kNotifyToChooser, 0, false);
        PostSaveNeighborhood(3, saved.Get(), 0);
        break;
    }
    default:
        RestoreMode();
        break;
    }
}

void cTSGameStateController::GoToNeighborhood(uint32_t flags, cITSNeighborhoodInfo *info, const cIGZString *name)
{
    const uint32_t previousMode = mRequestMode;
    mRequestMode = GetModeId();
    mDestinationLotInfo = mDefaultLotInfo;
    switch (GetModeId()) {
    case kModeLot:
        if (!(flags & kFlagKeepLotTransition) && mLotTransition.mActive) mEndLotTransition = true;
        if (info && info != GetNeighborhoodInfo()) {
            if (flags & kFlagSaveMask) flags |= 0x10000;
            const MessageRef lotLeft = NewMessage(kMsgLotLeftForOtherNeighborhood);
            lotLeft->SetData1(flags);
            lotLeft->SetIGZUnknown(info);
            mDestinationNeighborhoodInfo = info;
            LeaveLot(flags, kNotifyToNeighborhood, lotLeft.Get());
        } else {
            const MessageRef lotLeft = NewMessage(kMsgLotLeftForNeighborhood);
            lotLeft->SetData1(flags);
            mDestinationNeighborhoodInfo = mNeighborhoodInfo;
            LeaveLot(flags, kNotifyToNeighborhood, lotLeft.Get());
        }
        break;
    case kModeNeighborhoodChooser: {
        if (!info) {
            RestoreMode();
            return;
        }
        mDestinationNeighborhoodInfo = info;
        SendNotification(kNotifyToNeighborhood, 0, false);
        const MessageRef load = NewMessage(kMsgLoadNeighborhood);
        load->SetData1(0);
        load->SetData2(3);
        load->SetIGZUnknown(info);
        const MessageRef loaded = NewMessage(kMsgNeighborhoodLoadedOrChooser);
        loaded->SetData1(flags);
        SetCompletion(load, loaded.Get());
        Post(load);
        break;
    }
    case kModeStartup: {
        cRZString startName;
        ChooseStartingNeighborhood(name, &startName, &flags);
        PostStart(flags, kMsgStartedForNeighborhood, &startName);
        break;
    }
    case kModeNeighborhood: {
        // DEVIATION(dead): <0xc3bd45> the globals' neighbourhood manager is asked for and not used.
        cITSNeighborhoodInfo *const current = GetNeighborhoodInfo();
        if (flags & kFlagReloadNeighborhood) {
            info = current;
        } else if (info == current) {
            RestoreMode();
            return;
        }
        mPreviousNeighborhoodInfo = mNeighborhoodInfo;
        mDestinationNeighborhoodInfo = info;
        const uint32_t notifyType = (flags & 0x20000) ? 0 : kNotifyToNeighborhood;
        const MessageRef saved = NewMessage(kMsgSavedForNeighborhood);
        saved->SetData1(flags);
        saved->SetIGZUnknown(info);
        PostSaveNeighborhood(3, saved.Get(), notifyType);
        break;
    }
    case kModeShutDown:
        RestoreMode();
        break;
    default:
        mRequestMode = previousMode;
        break;
    }
}

// ---- Shutting down ----

namespace {

// Writes the global inventory into the neighbourhood manager's package and lets go of it.
void SaveGlobalInventory(cITSGlobals *globals)
{
    constexpr uint32_t kInventoryType = 0x0aba73af;
    constexpr uint32_t kInventoryVersion = 0xd8;
    constexpr uint32_t kOpenForWriting = 2;

    cRZString path("NeighborhoodManager");
    const cGZPersistResourceKey key{kInventoryType, PersistSystem()->GetGroupIdForPath(&path), 1, 0};
    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    if (PersistSystem()->FindSegment(&key.type, kPersistDBSegmentIid, segment.AsPPVoid())) {
        cRZAutoRefCount<cIGZPersistDBRecord> record;
        if (!segment->OpenRecord(key, record.AsOut(), kOpenForWriting)) segment->CreateNewRecord(key, record.AsOut());
        if (record) {
            cRZAutoRefCount<cIGZOStream> stream;
            if (record->QueryInterface(kOStreamIid, stream.AsPPVoid())) {
                stream->SetUint32(kInventoryVersion);
                stream->SetOwner(new cRZVariant(kInventoryVersion));
                As<cITSInventory>(globals->GetGlobalInventory())->Write(As<ifaces::cIGZOStream>(stream.Get()));
            }
            segment->CloseRecord(record.Get());
            segment->Flush();
        }
    }
    globals->SetGlobalInventory(nullptr);
}

void ShutDownObjects(cITSGlobals *globals, cITSObjectTable *objects)
{
    cRZAutoRefCount<nTSSG::cIObjectModule> portals;
    if (objects->GetModule(nTSSG::cIObjectModule::kIid, nTSSG::cIObjectModule::kIid, portals.AsPPVoid())) {
        portals->Shutdown();
        objects->RemoveModule(nTSSG::cIObjectModule::kIid);
    }
    As<cITSObjectTable>(globals->GetObjectTable())->Shutdown();
    globals->SetObjectTable(nullptr);
}

} // namespace

void cTSGameStateController::ShutDownGame()
{
    mModeId = kModeShuttingDown;
    Settings().Set("inShutdown", gz::AnyBoolean(true));

    cITSGlobals *const globals = TSGlobals();
    if (!globals) return;
    const MessageRef message = NewMessage(0xce);
    Send(message);

    if (globals->GetGlobalInventory()) SaveGlobalInventory(globals);
    if (globals->GetNeighborhoodManager()) {
        As<cITSNeighborhoodManager>(globals->GetNeighborhoodManager())->Save();
        As<cITSNeighborhoodManager>(globals->GetNeighborhoodManager())->Clear();
        globals->SetNeighborhoodManager(nullptr);
    }
    message->SetType(0xd2);
    Send(message);

    if (globals->GetLot()) {
        static_cast<cITSLot *>(globals->GetLot())->Shutdown();
        globals->SetLot(nullptr);
    }
    if (auto *const objects = As<cITSObjectTable>(globals->GetObjectTable())) ShutDownObjects(globals, objects);
    if (globals->GetRouteManager()) {
        static_cast<cITSRouteManager *>(globals->GetRouteManager())->Shutdown();
        globals->SetRouteManager(nullptr);
    }
    if (globals->GetAttractionManager()) {
        static_cast<cIUnidentifiedShutdown4 *>(globals->GetAttractionManager())->Shutdown();
        globals->SetAttractionManager(nullptr);
    }
    if (globals->GetEnvironmentScoreManager()) {
        static_cast<cITSEnvironmentScoreManager *>(globals->GetEnvironmentScoreManager())->Shutdown();
        globals->SetEnvironmentScoreManager(nullptr);
    }
    if (globals->GetCameraEffectsSupport()) {
        static_cast<nTSSG::cICameraEffectsSupport *>(globals->GetCameraEffectsSupport())->Shutdown();
        globals->SetCameraEffectsSupport(nullptr);
    }
    for (const uint32_t type : {0xcb, 0xd0, 0xc9}) {
        message->SetType(type);
        Send(message);
    }

    if (globals->GetSimulator()) {
        static_cast<cITSSimulator *>(globals->GetSimulator())->Shutdown();
        globals->SetSimulator(nullptr);
    }
    if (globals->GetWantFearService()) {
        globals->GetWantFearService()->Shutdown();
        globals->SetWantFearService(nullptr);
    }
    if (globals->GetMemorySimulator()) {
        static_cast<cIUnidentifiedShutdown4 *>(globals->GetMemorySimulator())->Shutdown();
        globals->SetMemorySimulator(nullptr);
    }
    if (globals->GetObjectDefTable()) {
        As<cITSObjectFolder>(globals->GetObjectDefTable())->Shutdown();
        globals->SetObjectDefTable(nullptr);
    }
    globals->SetObjectTypeAttributes(nullptr);
    if (globals->GetLotCatalog()) {
        static_cast<cITSLotCatalog *>(globals->GetLotCatalog())->Shutdown();
        globals->SetLotCatalog(nullptr);
    }
    if (auto *const configuration = static_cast<cITSConfigurationManager *>(globals->GetConfigurationManager())) {
        if (auto *const device = nGZGraphic4::GetCurrentDeviceCached()) configuration->SetActiveDevice(device);
    }
    RZFramework()->Quit(0);
    mModeId = kModeShutDown;
}

// ---- Neighbourhoods ----

void cTSGameStateController::EnterNeighborhood(bool fromLot, bool notify, bool skipTemplates)
{
    if (!fromLot && !skipTemplates && StartNextTemplate()) return;

    cTSLoadNeighborhoodController::ApplyNeighborhoodWeather(mNeighborhoodInfo.Get());
    mModeId = kModeEnteringNeighborhood;
    Settings settings;
    settings.Set("ignoreImageDataSizeReductionOnLoad", gz::AnyBoolean(true));
    if (notify) SendNotification(fromLot ? kNotifyNeighborhoodInTransition : kNotifyNeighborhoodEntered, 0, false);

    auto *const simulator = static_cast<cITSSimulator *>(TSGlobals()->GetSimulator());
    auto *const objects = As<cITSObjectTable>(TSGlobals()->GetObjectTable());
    if (simulator && objects) {
        simulator->Reset();
        simulator->SetGlobal(0x28, static_cast<int16_t>(mNeighborhoodInfo->GetNumber()));
        simulator->SetGlobal(0x36, static_cast<int16_t>(mNeighborhoodInfo->GetKind()));
        simulator->SetGlobal(0xa, -1);
        objects->DeleteAllObjects();
        objects->SetObjectsLoaded(2);
        if (fromLot) simulator->SetClockState(mLotTransition.mUnidentified0c);
        else simulator->SetClockState(mNeighborhoodInfo->GetFieldAC() ? 2 : 0);
    }

    const MessageRef message = NewMessage(0xb6);
    message->SetData1(fromLot);
    message->SetString(new cRZString(*GetNeighborhoodInfo()->GetFilePrefix()));
    Send(message);
    message->SetType(0xb8);
    Send(message);
    message->SetType(0xb7);
    Send(message);
    mModeId = fromLot ? kModeNeighborhoodInLotTransition : kModeNeighborhood;
    RemoveUnownedApartments();
    message->SetType(0xba);
    if (!fromLot) {
        message->SetData2(mNeighborhoodPanelMode);
        if (skipTemplates) message->SetData4(1);
    }
    Send(message);
}

void cTSGameStateController::LeaveNeighborhood()
{
    mModeId = kModeLeavingNeighborhood;
    Settings settings;
    settings.Set("ignoreImageDataSizeReductionOnLoad", gz::AnyBoolean(false));
    settings.Set("systemSpecifiedPreferredLOD", gz::AnyUint32(uint32_t(-1)));
    Send(NewMessage(0xb9));
}

void cTSGameStateController::PostSaveNeighborhood(uint32_t flags, cIGZMessage2Standard *completion, uint32_t notifyType)
{
    if (notifyType != 0) {
        cITSMainToolbar *const toolbar = Toolbar();
        mNeighborhoodPanelMode = toolbar && toolbar->GetNeighborhoodPanel()
                              ? static_cast<cINeighborhoodPanel *>(toolbar->GetNeighborhoodPanel())->GetMode()
                              : 0;
        SendNotification(notifyType, 0, false);
    }
    const MessageRef message = NewMessage(kMsgSaveNeighborhood);
    message->SetData1(flags);
    message->SetIGZUnknown(mNeighborhoodInfo.Get());
    if (completion) SetCompletion(message, completion);
    Post(message);
}

void cTSGameStateController::FinishNeighborhoodSave(uint32_t flags, bool succeeded, bool keepLoaded,
                                                    cIGZMessage2Standard *reply)
{
    if (succeeded) {
        if (GetModeId() == kModeLeavingLot) Send(NewMessage(0xb4));
        if (keepLoaded) {
            cITSLotInfo *const current = CurrentLot();
            cITSLotInfo *const lot = (flags & 0x4800) ? current : nullptr;
            CommitSegmentsWithBackup(lot, GetNeighborhoodInfo());
            FlushSegments(lot, GetNeighborhoodInfo());
        } else {
            cITSNeighborhoodInfo *const info = GetNeighborhoodInfo();
            CommitSegments(CurrentLot(), info);
            UnloadNeighborhood(2);
            if (!mLeavingGame && mNeighborhoodInfo->GetFilePrefix()->IsEqual(
                                        *mDestinationNeighborhoodInfo->GetFilePrefix(), true)) {
                const MessageRef load = NewMessage(kMsgLoadNeighborhood);
                load->SetData1(0);
                load->SetData2(2);
                load->SetIGZUnknown(GetNeighborhoodInfo());
                SetCompletion(load, reply);
                Post(load);
                return;
            }
        }
    }
    if (reply) Post(reply);
}

void cTSGameStateController::UnloadNeighborhood(uint32_t parts)
{
    cITSGlobals *const globals = TSGlobals();
    cITSPersistSystem *const persist = PersistSystem();
    if (cITSNeighborhoodInfo *const season = GetSeasonController()) season->Unload();
    if (globals->GetUnidentified34()) {
        const cRZAutoRefCount<cITSNeighborhoodGroupData> groupData(
            static_cast<cITSNeighborhoodGroupData *>(globals->GetNeighborhood()->GetSecondOwner()));
        if (groupData) groupData->SaveAll();
        globals->SetUnidentified34(nullptr);
        globals->SetNeighborhood(nullptr);
    }
    if (cITSPersistContext *const context = GetPersistContext(kBusinessPersistContextId))
        context->ReleaseResources(uint32_t(-1));

    if (parts & 1) {
        if (globals->GetNeighborhoodTerrain()) {
            const cGZPersistResourceKey key = globals->GetNeighborhoodTerrain()->AsPersistResource()->GetKey();
            globals->GetNeighborhoodTerrain()->Shutdown();
            globals->SetNeighborhoodTerrain(nullptr);
            ResourceManager(persist)->ForgetResource(key);
        }
        if (globals->GetOccupantManager()) {
            const cGZPersistResourceKey key =
                static_cast<cITSNHoodOccupantManager *>(globals->GetOccupantManager())->AsPersistResource()->GetKey();
            static_cast<cITSNHoodOccupantManager *>(globals->GetOccupantManager())->Shutdown();
            globals->SetUnidentified6C(nullptr);
            ResourceManager(persist)->ForgetResource(key);
        }
        if (globals->GetObjectTypeAttributes()) {
            const cGZPersistResourceKey key = globals->GetObjectTypeAttributes()->GetPersistFace()->GetKey();
            globals->GetObjectTypeAttributes()->Clear();
            auto *const definitions = As<cITSObjectFolder>(globals->GetObjectDefTable());
            definitions->CollectTagged(globals->GetObjectTypeAttributes());
            ResourceManager(persist)->ForgetResource(key);
        }
    }

    if (parts & 2) {
        auto *const definitions = As<cITSObjectFolder>(globals->GetObjectDefTable());
        const int32_t first = definitions->GetObjectCount();
        const int32_t end = definitions->GetAllObjectCount();
        for (int32_t index = first; index < end; ++index) {
            auto *const definition = static_cast<cITSObjectSelector *>(definitions->GetObjectAt(index));
            if (definition->IsPortalType()) definition->SetCatalogResource(nullptr);
        }
        if (globals->GetNeighborManager()) {
            const cGZPersistResourceKey key =
                As<cITSNeighborManager>(globals->GetNeighborManager())->GetPersistFace()->GetKey();
            As<cITSNeighborManager>(globals->GetNeighborManager())->Reset();
            As<cITSNeighborManager>(globals->GetNeighborManager())->UnregisterMessages();
            globals->SetNeighborManager(nullptr);
            ResourceManager(persist)->ForgetResource(key);
        }
        if (globals->GetNeighborGeneticDataTable()) {
            const cGZPersistResourceKey key =
                static_cast<cITSNeighborGeneticDataTable *>(globals->GetNeighborGeneticDataTable())
                    ->GetPersistResource()
                    ->GetKey();
            static_cast<cITSNeighborGeneticDataTable *>(globals->GetNeighborGeneticDataTable())->Clear();
            globals->SetNeighborGeneticDataTable(nullptr);
            ResourceManager(persist)->ForgetResource(key);
        }
        if (globals->GetFamilyManager()) {
            As<cITSFamilyManager>(globals->GetFamilyManager())->Unload();
            As<cITSFamilyManager>(globals->GetFamilyManager())->UnregisterMessages();
            globals->SetFamilyManager(nullptr);
        }
        if (globals->GetUnidentified84()) {
            const cGZPersistResourceKey key =
                static_cast<cITSFamilyRelationshipArray *>(globals->GetUnidentified84())->GetPersistResource()->GetKey();
            static_cast<cITSFamilyRelationshipArray *>(globals->GetUnidentified84())->Clear();
            globals->SetUnidentified84(nullptr);
            ResourceManager(persist)->ForgetResource(key);
        }
        if (cITSPersistContext *const context = GetPersistContext(kNeighborhoodPersistContextId))
            context->ReleaseResources(uint32_t(-1));
    }
    persist->AgeCaches();
    appinit::AddAppOption(0x2ced4743, 0, nullptr, 0, -1);
}

void cTSGameStateController::RemoveUnownedApartments()
{
    cITSNeighborhood *const neighborhood = TSGlobals()->GetNeighborhood();
    for (auto *lot = static_cast<cITSLotInfo *>(neighborhood->RewindLots()); lot;
         lot = static_cast<cITSLotInfo *>(neighborhood->NextLot())) {
        if (BaseLot(lot)->GetLotType() != kApartmentLotType) continue;
        auto *const families = As<cITSFamilyManager>(TSGlobals()->GetFamilyManager());
        const int32_t lotNumber = lot->GetLotNumber();
        if (families->FindFamilyByLot(lotNumber)) continue;
        lot->RemoveConnectionByFirst(lotNumber);
        neighborhood->RemoveLot(lotNumber);
    }
}

// ---- Lots ----

bool cTSGameStateController::LoadLotByName(uint32_t flags, bool notify, const cIGZString *name, uint32_t data2,
                                           uint32_t data3, cIGZMessage2Standard *reply)
{
    if (!name) {
        reply->SetData2(0);
        reply->SetData3(0);
        Post(reply);
        return false;
    }
    cRZAutoRefCount<cITSLotInfo> lot;
    if (IsCasName(name)) {
        GZCOM()->GetClassObject(kLotInfoClass, kLotInfoIid, lot.AsPPVoid());
        BaseLot(lot.Get())->SetName(*name);
        lot->SetLotNumber(0);
        lot->SetName(const_cast<cIGZString *>(name));
        data2 = uint32_t(-1);
    } else if (cITSNeighborhood *const neighborhood = TSGlobals()->GetNeighborhood()) {
        lot = As<cITSLotInfo>(neighborhood->FindLotByName(name));
        if (lot && data3 == 0 && mLotTransition.mActive && lot->GetLotNumber() != mLotTransition.mLotNumber) data3 = 1;
    }
    return LoadLot(flags, notify, lot.Get(), data2, data3, reply);
}

bool cTSGameStateController::LoadLot(uint32_t flags, bool notify, cITSLotInfo *lot, uint32_t data2, uint32_t data3,
                                     cIGZMessage2Standard *reply)
{
    if (!lot) {
        const MessageRef failed = NewMessage(kMsgLotLoaded);
        failed->SetData1(flags);
        failed->SetData2(0);
        failed->SetData3(0);
        failed->SetIGZUnknown(reply);
        reply->SetData2(0);
        reply->SetData3(0);
        reply->SetIGZUnknown(nullptr);
        Post(failed);
        return false;
    }

    mDestinationLotInfo = lot;
    mModeId = kModeLoadingLot;
    const bool casLot = IsCasName(BaseName(lot));
    if (notify) SendNotification(casLot ? kNotifyToCas : kNotifyToLot, 0, false);
    if (casLot) {
        Post(NewMessage(0xd9));
    } else {
        nTSCASCore::cITSBinCatalog *const catalog = BinCatalog();
        cITSPersistSystem *const persist = PersistSystem();
        if (catalog && persist) {
            if (cIGZPersistDBSegment *const segment = FindLotSegment(persist, lot)) catalog->AddSource(segment, true);
        }
    }

    mLotBefore = mCurrentLot;
    mCurrentLot = lot;
    if (mMakingLotTemplate) flags |= 0x80;
    const MessageRef load = NewMessage(kMsgLoadLot);
    load->SetData1(flags);
    load->SetData2(data2);
    load->SetData3(data3);
    load->SetIGZUnknown(lot);
    const MessageRef loaded = NewMessage(kMsgLotLoaded);
    loaded->SetData1(flags);
    loaded->SetData3(0);
    loaded->SetIGZUnknown(reply);
    SetCompletion(load, loaded.Get());
    Post(load);
    return true;
}

void cTSGameStateController::AnswerSaveChoice(uint32_t flags, bool proceed, bool save, cIGZMessage2Standard *reply)
{
    if (!proceed) {
        if (!reply) return;
        reply->SetData2(0);
        reply->SetIGZUnknown(mCurrentLot.Get());
        Post(reply);
        return;
    }
    mResetNeighborhoodAllowCount = 1;
    mPendingSaveTransitionCount = 1;
    if (save) {
        Toolbar()->MarkModified();
        const MessageRef message = NewMessage(kMsgSaveLot);
        message->SetData1(flags | kFlagSaveLot);
        message->SetData2(0);
        message->SetIGZUnknown(reply);
        reply->SetIGZUnknown(mCurrentLot.Get());
        Post(message);
        if (Simulator()->IsPaused()) Simulator()->Unpause(true);
    } else if (reply) {
        reply->SetData2(1);
        reply->SetIGZUnknown(mCurrentLot.Get());
        Post(reply);
    }
}

namespace {

// The message that DoMessage answers with FinishLeavingLot. `succeeded`: there is nothing left that could fail.
MessageRef NewLotLeftMessage(uint32_t flags, bool succeeded, cIGZMessage2Standard *completion)
{
    MessageRef message = NewMessage(kMsgLotLeft);
    message->SetData1(flags);
    if (succeeded) message->SetData2(1);
    message->SetIGZUnknown(completion);
    return message;
}

} // namespace

void cTSGameStateController::LeaveLot(uint32_t flags, uint32_t notifyType, cIGZMessage2Standard *completion)
{
    mModeId = kModeLeavingLot;
    mRequestedApartment = -1;
    if (flags & kFlagSaveLot) {
        // The save controller sends the notification itself.
        const MessageRef save = NewMessage(kMsgSaveLot);
        save->SetData1(flags);
        save->SetData2(notifyType);
        save->SetIGZUnknown(NewLotLeftMessage(flags, false, completion).Get());
        Post(save);
        return;
    }

    const bool saveNeighborhood = (flags & kFlagSaveNeighborhood) != 0;
    if (saveNeighborhood) {
        if (IsCasLot()) {
            if (notifyType != 0) SendNotification(0x8cb67b84, 0, false);
            Post(NewMessage(0xda));
        } else {
            SendNotification(notifyType, 0, false);
        }
        BaseLot(mCurrentLot.Get())->ClearFlags(0x20);
    } else {
        SendNotification(notifyType, 0, false);
        if (IsCasLot()) Post(NewMessage(0xdb));
    }
    const MessageRef saved = NewMessage(kMsgSaveLotDone);
    saved->SetData1(flags);
    saved->SetData2(1);
    saved->SetData3(saveNeighborhood);
    saved->SetIGZUnknown(NewLotLeftMessage(flags, true, completion).Get());
    Post(saved);
}

void cTSGameStateController::FinishLeavingLot(uint32_t flags, bool succeeded, cIGZMessage2Standard *reply)
{
    if (!succeeded) {
        if (reply) {
            reply->SetData2(0);
            Post(reply);
        }
        RestoreMode();
        return;
    }

    nTSCASCore::cITSBinCatalog *const catalog = BinCatalog();
    cITSPersistSystem *const persist = PersistSystem();
    if (mCurrentLot && catalog && persist) {
        if (cIGZPersistDBSegment *const segment = FindLotSegment(persist, mCurrentLot.Get()))
            catalog->RemoveSource(segment);
    }
    if (flags & 0x2000) Send(NewMessage(0xd7));
    if (mEndLotTransition) ClearLotTransition();
    cITSNeighborhoodInfo *const info = GetNeighborhoodInfo();
    CommitSegments(CurrentLot(), info);
    DeleteAllObjects();
    const MessageRef message = NewMessage(0xb5);
    message->SetData1((flags & kFlagSaveLot) != 0);
    Send(message);
    if (flags & 0x400) RestoreTutorialLot(mCurrentLot.Get());
    if (auto *const strings = static_cast<cITSStringPool *>(GetCachedCommonSystem()->GetStringPool()))
        strings->PurgeUnused();
    if (reply) {
        reply->SetData2(1);
        Post(reply);
    }
    mLotBefore = mCurrentLot;
    mCurrentLot = mDefaultLotInfo;
    mDestinationLotInfo = mDefaultLotInfo;
}

bool cTSGameStateController::EvictFamily(uint32_t, cITSLotInfo *lot)
{
    cITSGlobals *const globals = TSGlobals();
    if (!lot) return false;
    if (GetModeId() != kModeNeighborhood) {
        if (GetModeId() != kModeLot) return false;
        if (const int32_t number = lot->GetLotNumber(); number == mCurrentLot->GetLotNumber()) return false;
    }
    const int32_t lotNumber = lot->GetLotNumber();
    cITSFamily *const family = As<cITSFamilyManager>(globals->GetFamilyManager())->FindFamilyByLot(lotNumber);
    const uint32_t familyId = family ? family->GetFamilyId() : 0;
    cITSNeighborhood *const neighborhood = globals->GetNeighborhood();
    if (!MoveFamilyOut(As<cITSFamilyManager>(globals->GetFamilyManager()), neighborhood, lot)) return false;

    Post(NewMessage(0xa7));
    const MessageRef message = NewMessage(0xa6);
    message->SetData1(lot->GetLotNumber());
    message->SetData2(familyId);
    Post(message);
    return true;
}

bool cTSGameStateController::MoveFamilyOut(cITSFamilyManager *families, cITSNeighborhood *neighborhood, cITSLotInfo *lot)
{
    if (!families || !neighborhood || !lot) return false;
    const int32_t lotNumber = lot->GetLotNumber();
    cITSFamily *const family = families->FindFamilyByLot(lotNumber);
    if (!family) return false;

    const uint32_t lotType = BaseLot(lot)->GetLotType();
    int32_t value = 0;
    uint8_t flagA = 0;
    uint8_t flagB = 0;
    if (neighborhood->GetLotValue(lotNumber, &value, &flagA, &flagB, 1)) {
        // Dormitories and Greek houses belong to nobody: their value is not paid out.
        int32_t funds = family->GetFunds();
        if (lotType != kDormLotType && lotType != kGreekHouseLotType) {
            funds += lotType == kApartmentLotType ? GetApartmentDeposit(lot->GetLotNumber()) : value;
            family->SetFunds(funds);
            family->SetField70(funds);
        }
    }
    family->SetHomeLot(0);
    family->SetBusinessLot(0);
    BaseLot(lot)->MarkChanged(8);
    lot->SetUnidentified4C(0);
    if (lotType == kGreekHouseLotType) {
        neighborhood->RemoveLotReferences(lotNumber);
        BaseLot(lot)->SetLotType(kResidentialLotType);
    }
    return true;
}

int32_t cTSGameStateController::GetApartmentDeposit(int32_t lotNumber)
{
    constexpr uint32_t kDepositTokenGuid = 0x14602ce5;

    auto *const inventory = As<cITSInventory>(TSGlobals()->GetNeighborhood()->GetLotInventory(lotNumber));
    if (!inventory) return 0;
    const cITSInventory::Iterator found = inventory->FindToken(kDepositTokenGuid, 0, 0, 0xffff, false, 0);
    if (found == inventory->TokensEnd()) return 0;
    // From version 2 on the amount is kept in two properties, as a property holds 16 bits.
    cITSInventoryToken *const token = found->Get();
    if (static_cast<int16_t>(token->GetProperty(1)) < 2) return 0;
    const int32_t tenThousands = static_cast<int16_t>(token->GetProperty(3));
    return tenThousands * 10000 + static_cast<int16_t>(token->GetProperty(4));
}

bool cTSGameStateController::AddLotToCatalog(cITSLotInfo *lot)
{
    auto *const catalog = static_cast<cITSLotCatalog *>(TSGlobals()->GetLotCatalog());
    if (!catalog || !catalog->AddNeighborhoodLot(lot->GetLotNumber())) return false;
    PersistSystem()->ReleaseSegmentsForFile(lot->GetName(), 1);
    return true;
}

void cTSGameStateController::RestoreTutorialLot(cITSLotInfo *lot)
{
    if (!GetNeighborhoodInfo() || !GetNeighborhoodInfo()->MatchesName(kTutorial)) return;

    cRZString gameRoot;
    appinit::GetAppOptionText(kGameFolderOption, &gameRoot, 1, 0, -1);
    cRZString userRoot;
    appinit::GetAppOptionText(kUserFolderOption, &userRoot, 1, 0, -1);
    if (gameRoot.mString == userRoot.mString) return;

    cITSPersistSystem *const persist = PersistSystem();
    persist->ReleaseSegmentsForFile(lot->GetName(), 1);
    cRZString userLots;
    BuildNeighborhoodLotsPathFromChars(kTutorial, &userLots, true, -1);
    // ORIGINAL-BUG: 0xc39c87 writes the game's folder over the user's, so the source is the bare file name.
    const cRZString gameLots;
    BuildNeighborhoodLotsPathFromChars(kTutorial, &userLots, false, -1);

    cRZString source(gameLots);
    source.Append(*lot->GetName());
    source.mString += ".package";
    cRZString target(userLots);
    target.Append(*lot->GetName());
    target.mString += ".package";
    cRZFile::CopyPath(source, target, true);

    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    persist->OpenSegmentFromValues(kPersistDBSegmentIid, segment.AsPPVoid(), 1, userLots.ToChar(), kTutorial, 1, 1);
}

// ---- The simulation's objects ----

uint32_t __cdecl cTSGameStateController::FindObjectTable(ifaces::GscObjectTable **out)
{
    // DEVIATION(dead): <0xc2e5eb> a call through the cell 0x108200c while the cell 0x1082004 is 0: it is 6 in the image and
    // nothing writes it.
    *out = TSGlobals()->GetObjectTable();
    return 0x52636f6e;
}

namespace {

// Takes the package that holds this texture (type 0x1c4a276c, nGZSceneGraph::cImageData, in the scene graph's global
// group) out of the resource manager. UNKNOWN: which package that is; no other reader of the key is known in src.
void CloseUnidentifiedPackage()
{
    const cGZPersistResourceKey key{0x1c4a276c, 0x1c0532fa, 0xff97f5cd, 0x84e9979b};
    cITSPersistSystem *const persist = PersistSystem();
    cIGZPersistDBSegment *segment;
    if (!ResourceManager(persist)->FindSegmentWithKey(key, &segment)) return;
    ResourceManager(persist)->RemoveSegment(segment);
    segment->Release();
}

} // namespace

void cTSGameStateController::DeleteAllObjects()
{
    ifaces::GscObjectTable *objects = nullptr;
    __try {
        FindObjectTable(&objects);
    } __except (1 /* EXCEPTION_EXECUTE_HANDLER */) {
        CloseUnidentifiedPackage();
    }
    if (objects) As<cITSObjectTable>(objects)->DeleteAllObjects();
}

// ---- Packages ----

void __cdecl cTSGameStateController::CollectSegments(cITSPersistSystem *persist, SegmentList *segments, int32_t category,
                                                     cITSLotInfo *lot, cITSNeighborhoodInfo *info)
{
    if (auto *const controller = static_cast<cITSGameStateController *>(GetGameStateController())) {
        cITSGlobals *const globals = TSGlobals();
        if (globals) {
            if (auto *const neighborhoods = As<cITSNeighborhoodManager>(globals->GetNeighborhoodManager())) {
                const char *const prefix = info->GetFilePrefix()->ToChar();
                auto *const neighborhood = static_cast<cITSNeighborhoodInfo *>(neighborhoods->GetByName(prefix));
                persist->GetSegmentsForGroup(neighborhood->AsPersistResource()->GetGroup(), segments);
                OwnedRefVector named; // the sub-neighbourhoods
                neighborhoods->GetNamedList(prefix, &named);
                for (void **entry = named.mFirst; entry != named.mLast; ++entry) {
                    auto *const sub = static_cast<cITSNeighborhoodInfo *>(*entry);
                    persist->GetSegmentsForGroup(sub->AsPersistResource()->GetGroup(), segments);
                }
            }
        }
        if (lot && !(category == kSegmentsBackedUp && controller->IsCasLot()))
            persist->GetSegmentsForGroup(persist->GetGroupIdForPath(lot->GetName()), segments);

        if (auto *const definitions = globals ? As<cITSObjectFolder>(globals->GetObjectDefTable()) : nullptr) {
            if (category == kSegmentsBackedUp && controller->IsCasLot()) {
                if (auto *const family = As<cITSFamily>(controller->GetActiveFamily())) {
                    const int32_t count = static_cast<int32_t>(family->CountMembers(3));
                    for (int32_t index = 0; index < count; ++index) {
                        auto *const member =
                            static_cast<cITSObjectSelector *>(definitions->FindObject(family->GetMemberId(index)));
                        if (member) persist->GetSegmentsForGroup(member->GetGroup(), segments);
                    }
                }
            } else {
                const int32_t first = definitions->GetObjectCount();
                const int32_t end = definitions->GetAllObjectCount();
                for (int32_t index = first; index < end; ++index) {
                    auto *const definition = static_cast<cITSObjectSelector *>(definitions->GetObjectAt(index));
                    if (definition->IsPortalType()) persist->GetSegmentsForGroup(definition->GetGroup(), segments);
                }
            }
        }
    }

    // Only the packages in the user's folder are written.
    cRZString userRoot;
    appinit::GetAppOptionText(kUserFolderOption, &userRoot, 1, 0, -1);
    for (auto segment = segments->begin(); segment != segments->end();) {
        cRZString path;
        (*segment)->GetPath(path);
        if (PathIsSubpath(userRoot.ToChar(), path.ToChar())) ++segment;
        else segment = segments->erase(segment);
    }
}

namespace {

// The persist system declares the lists it takes by their address only.
void *const *ListAddress(const cTSGameStateController::SegmentList &segments)
{
    const void *const address = &segments;
    return static_cast<void *const *>(address);
}

} // namespace

void __cdecl cTSGameStateController::CommitSegmentsWithBackup(cITSLotInfo *lot, cITSNeighborhoodInfo *info)
{
    cITSPersistSystem *const persist = PersistSystem();
    if (!persist) return;
    SegmentList segments;
    CollectSegments(persist, &segments, kSegmentsBackedUp, lot, info);
    As<ifaces::cITSPersistSystem>(persist)->CommitSegmentsWithBackup(&segments, 1);
}

void __cdecl cTSGameStateController::CommitSegments(cITSLotInfo *lot, cITSNeighborhoodInfo *info)
{
    cITSPersistSystem *const persist = PersistSystem();
    if (!persist) return;
    SegmentList segments;
    CollectSegments(persist, &segments, kSegmentsCommitted, lot, info);
    persist->CommitSegments(ListAddress(segments));
}

void __cdecl cTSGameStateController::FlushSegments(cITSLotInfo *lot, cITSNeighborhoodInfo *info)
{
    cITSPersistSystem *const persist = PersistSystem();
    if (!persist) return;
    SegmentList segments;
    CollectSegments(persist, &segments, kSegmentsFlushed, lot, info);
    persist->FlushRollbackSegments(ListAddress(segments));
}

// ---- The original's entry points ----

using Adapters = cTSGameStateControllerAdapters;
using Self = cTSGameStateController;

cTSTemplatesToInstallFilter *__fastcall Adapters::ConstructFilter(void *memory, void *)
{
    return ::new (memory) cTSTemplatesToInstallFilter;
}

void __fastcall Adapters::SendNotification(Self *self, void *, uint32_t type, uint32_t data1, bool data2)
{
    self->SendNotification(type, data1, data2);
}

void __fastcall Adapters::PostQuitRequest(Self *self, void *, uint32_t flags) { self->PostQuitRequest(flags); }

bool __fastcall Adapters::TryQuit(Self *self, void *) { return self->TryQuit(); }

void __fastcall Adapters::PostStart(Self *self, void *, uint32_t flags, uint32_t notifyType,
                                    const cIGZString *neighborhoodName)
{
    self->PostStart(flags, notifyType, neighborhoodName);
}

void __fastcall Adapters::ChooseStartingNeighborhood(Self *self, void *, const cIGZString *name, cRZString *out,
                                                     uint32_t *flags)
{
    self->ChooseStartingNeighborhood(name, out, flags);
}

void __fastcall Adapters::RestoreMode(Self *self, void *) { self->RestoreMode(); }

void __fastcall Adapters::ClearLotTransition(Self *self, void *) { self->ClearLotTransition(); }

bool __fastcall Adapters::AskBeforeLeaving(Self *self, void *, uint32_t flags, uint32_t *outFlags)
{
    return self->AskBeforeLeaving(flags, outFlags);
}

void __fastcall Adapters::Quit(Self *self, void *, uint32_t flags) { self->Quit(flags); }

void __fastcall Adapters::GoToNeighborhoodChooser(Self *self, void *, uint32_t flags)
{
    self->GoToNeighborhoodChooser(flags);
}

void __fastcall Adapters::GoToNeighborhood(Self *self, void *, uint32_t flags, cITSNeighborhoodInfo *info,
                                           const cIGZString *name)
{
    self->GoToNeighborhood(flags, info, name);
}

void __fastcall Adapters::ShutDownGame(Self *self, void *) { self->ShutDownGame(); }

bool __fastcall Adapters::StartNextTemplate(Self *self, void *) { return self->StartNextTemplate(); }

void __fastcall Adapters::EnterNeighborhood(Self *self, void *, bool fromLot, bool notify, bool skipTemplates)
{
    self->EnterNeighborhood(fromLot, notify, skipTemplates);
}

void __fastcall Adapters::LeaveNeighborhood(Self *self, void *) { self->LeaveNeighborhood(); }

void __fastcall Adapters::PostSaveNeighborhood(Self *self, void *, uint32_t flags, cIGZMessage2Standard *completion,
                                               uint32_t notifyType)
{
    self->PostSaveNeighborhood(flags, completion, notifyType);
}

void __fastcall Adapters::FinishNeighborhoodSave(Self *self, void *, uint32_t flags, bool succeeded, bool keepLoaded,
                                                 cIGZMessage2Standard *reply)
{
    self->FinishNeighborhoodSave(flags, succeeded, keepLoaded, reply);
}

void __fastcall Adapters::UnloadNeighborhood(Self *self, void *, uint32_t parts) { self->UnloadNeighborhood(parts); }

void __fastcall Adapters::RemoveUnownedApartments(Self *self, void *) { self->RemoveUnownedApartments(); }

bool __fastcall Adapters::LoadLotByName(Self *self, void *, uint32_t flags, bool notify, const cIGZString *name,
                                        uint32_t data2, uint32_t data3, cIGZMessage2Standard *reply)
{
    return self->LoadLotByName(flags, notify, name, data2, data3, reply);
}

bool __fastcall Adapters::LoadLot(Self *self, void *, uint32_t flags, bool notify, cITSLotInfo *lot, uint32_t data2,
                                  uint32_t data3, cIGZMessage2Standard *reply)
{
    return self->LoadLot(flags, notify, lot, data2, data3, reply);
}

void __fastcall Adapters::AnswerSaveChoice(Self *self, void *, uint32_t flags, bool proceed, bool save,
                                           cIGZMessage2Standard *reply)
{
    self->AnswerSaveChoice(flags, proceed, save, reply);
}

void __fastcall Adapters::LeaveLot(Self *self, void *, uint32_t flags, uint32_t notifyType,
                                   cIGZMessage2Standard *completion)
{
    self->LeaveLot(flags, notifyType, completion);
}

void __fastcall Adapters::FinishLeavingLot(Self *self, void *, uint32_t flags, bool succeeded,
                                           cIGZMessage2Standard *reply)
{
    self->FinishLeavingLot(flags, succeeded, reply);
}

bool __fastcall Adapters::EvictFamily(Self *self, void *, uint32_t unused, cITSLotInfo *lot)
{
    return self->EvictFamily(unused, lot);
}

bool __fastcall Adapters::MoveFamilyOut(Self *self, void *, cITSFamilyManager *families, cITSNeighborhood *neighborhood,
                                        cITSLotInfo *lot)
{
    return self->MoveFamilyOut(families, neighborhood, lot);
}

int32_t __fastcall Adapters::GetApartmentDeposit(Self *self, void *, int32_t lotNumber)
{
    return self->GetApartmentDeposit(lotNumber);
}

bool __fastcall Adapters::AddLotToCatalog(Self *self, void *, cITSLotInfo *lot) { return self->AddLotToCatalog(lot); }

void __fastcall Adapters::RestoreTutorialLot(Self *self, void *, cITSLotInfo *lot) { self->RestoreTutorialLot(lot); }

void __fastcall Adapters::DeleteAllObjects(Self *self, void *) { self->DeleteAllObjects(); }
