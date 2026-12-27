// cTSStartupController's state machine, 0xc3fd0a: the start-up's states, one per step message. See cTSStartupController.h.
// Lane 261222zs.
#include "ts/cTSStartupController.h"

#include "app/WinMain.h" // AppCaptionString
#include "gz/GraphicsError.h"
#include "gz/PadSlots.h"
#include "gz/cCanvasW32.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZApp.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZPersistDBSegment.h"
#include "ifaces/PersistResourceManager.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZPersistDBRecord.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZVariant.h"
#include "sg/SgSystemService.h"
#include "sg/cCameraEffectsSupport.h"
#include "sg/cITSSGSystem.h"
#include "sg/cObjectModule.h"
#include "simantics/cEdithObjectModule.h"
#include "ts/TSCheatCommon.h"
#include "ts/cITSAppFW.h"
#include "ts/cITSCheatSystem.h"
#include "ts/cTSAttractionManager.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSConfigurationChangeManager.h"
#include "ts/cTSEffectsManager.h"
#include "ts/cTSEnvironmentScoreManager.h"
#include "ts/cTSGameTipService.h"
#include "ts/cTSInventory.h"
#include "ts/cTSLot.h"
#include "ts/cTSLotCatalog.h"
#include "ts/cTSNeighborhoodInternal.h"
#include "ts/cTSNeighborhoodManager.h"
#include "ts/cTSObjectFolder.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSObjectTypeAttributeManager.h"
#include "ts/cTSRouteManager.h"
#include "ts/cTSSimulator.h"
#include "ts/cTSStartupControllerInternal.h"
#include "ts/cTSWantSimulator.h"
#include "ui/cTSUIServiceManager.h" // AcquireViewService

using nbhood::PersistSystem;

namespace {

// The announcements, each sent when its part of the start-up is due; the systems that listen do the work.
constexpr uint32_t kMsgStartInterface = 0xc8;            // cTSUIServiceManager
constexpr uint32_t kMsgReloadSkins = 0xcde2cc2d;         // cTSMaterialCatalog and the skin catalogues: the content is open
constexpr uint32_t kMsgReadShaderOptions = 0xd3;         // nTSSG::cTSSGSystem
constexpr uint32_t kMsgCreateSceneManagers = 0xcf;       // nTSSG::cTSSGSystem
constexpr uint32_t kMsgStartServices = 0xca;             // the COM directors' services
constexpr uint32_t kMsgSetUpLights = 0xd4;               // nTSSG::cTSSGSystem
constexpr uint32_t kMsgSceneReady = 0xd1;
constexpr uint32_t kMsgLoadNeighborhoodAnimation = 0xd8; // nTSSG::cTSSGSystem
constexpr uint32_t kMsgNeighborhoodsLoaded = 0x72b20b2c;
constexpr uint32_t kMsgServicesStarted = 0xcd;
// Waits for its answer, kMsgRequestAnswered.
constexpr uint32_t kMsgRequest = 0x6ca3d06e;

cIGZMessageServer2 *MessageServer() { return static_cast<cIGZMessageServer2 *>(GetCachedMessageServer()); }

cRZAutoRefCount<cRZMessage2Standard> NewMessage(uint32_t type)
{
    cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(type);
    return message;
}
void Send(uint32_t type) { MessageServer()->MessageSend(NewMessage(type).Get()); }
void Post(uint32_t type) { MessageServer()->MessagePost(NewMessage(type).Get(), false); }

template <class T> cRZAutoRefCount<T> CreateObject(uint32_t classId, uint32_t iid)
{
    cRZAutoRefCount<T> object;
    GZCOM()->GetClassObject(classId, iid, object.AsPPVoid());
    return object;
}

nTSSG::cITSSGSystem &SceneSystem() { return *static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService()); }

// An interface whose only called slot in start-up is Init() (slot 3).
class cIInitialisable : public cIGZUnknown {
public:
    virtual bool Init() = 0; // slot 3
};
constexpr uint32_t kEdithObjectModuleClass = 0x4f626a4d; // 'ObjM'

// cITSNeighborhoodManager's slot 16 with its second argument as what it is, the name of the package.
class cINeighborhoodPackageOpener : public padslots::PadAfter<cIGZUnknown, 13> {
public:
    virtual void Open(const cGZPersistResourceKey &key, const char *packageName) = 0; // slot 16
};

void LoadLotCatalog(cITSGlobals &globals)
{
    const auto lots = CreateObject<cITSLotCatalog>(cTSLotCatalog::kClassId, cTSLotCatalog::kInterfaceId);
    lots->Init();
    globals.SetLotCatalog(lots.Get());
}

// The object definitions; one of them has the game's tips in its group.
void LoadObjectDefinitions(cITSGlobals &globals)
{
    constexpr uint32_t kGameTipsObject = 0xaef5633a;

    const auto folder = CreateObject<cITSObjectFolder>(cTSObjectFolder::kClassId, cTSObjectFolder::kFolderIid);
    globals.SetObjectDefTable(folder.Get());
    folder->Init();
    auto *const tipsObject = static_cast<cITSObjectSelector *>(folder->FindObject(kGameTipsObject));
    if (tipsObject == nullptr) return;
    const uint32_t group = tipsObject->GetGroup();
    if (cITSGameTipService *const tips = GetGameTipService()) tips->SetTipGroup(group);
}

void CreateScoreManagers(cITSGlobals &globals)
{
    constexpr uint32_t kAttractionManagerClass = 0x6fa08aab;

    const auto environment = CreateObject<cITSEnvironmentScoreManager>(cTSEnvironmentScoreManager::kClassId,
                                                                       cITSEnvironmentScoreManager::kIid);
    globals.SetEnvironmentScoreManager(environment.Get());
    environment->Init();
    const auto attraction = CreateObject<cITSAttractionManager>(kAttractionManagerClass, cITSAttractionManager::kIid);
    globals.SetAttractionManager(attraction.Get());
    attraction->Init();
}

void CreateSimulator(cITSGlobals &globals)
{
    const auto simulator = CreateObject<cITSSimulator>(cTSSimulator::kClsid, cITSSimulator::kIid);
    globals.SetSimulator(simulator.Get());
    simulator->Init();
}

void CreateCameraEffects(cITSGlobals &globals)
{
    constexpr uint32_t kCameraEffectsClass = 0x8c7575dc;

    const auto effects =
        CreateObject<nTSSG::cICameraEffectsSupport>(kCameraEffectsClass, nTSSG::cICameraEffectsSupport::kIid);
    globals.SetCameraEffectsSupport(effects.Get());
    effects->Init();
}

void CreateRouteManager(cITSGlobals &globals)
{
    globals.SetRouteManager(CreateObject<cITSRouteManager>(cTSRouteManager::kClassId, cITSRouteManager::kIid).Get());
}

void CreateLot(cITSGlobals &globals)
{
    const auto lot = CreateObject<cITSLot>(cTSLot::kCLSID, cITSLot::kIid);
    globals.SetLot(lot.Get());
    lot->Init();
}

void CreateWantSimulator(cITSGlobals &globals)
{
    constexpr uint32_t kWantSimulatorClass = 0x2d7ee26b, kWantSimulatorIid = 0x0d7ee268;

    const auto wants = CreateObject<cITSWantSimulator>(kWantSimulatorClass, kWantSimulatorIid);
    globals.SetWantFearService(wants.Get());
    wants->Init();
}

// Fills the global inventory from its record, a version and the tokens.
void ReadInventory(ifaces::cITSPersistSystem &persist, cGZPersistResourceKey key, cITSInventory &inventory)
{
    constexpr uint32_t kIStreamIid = 0x051b11bd;

    cRZAutoRefCount<ifaces::cIGZPersistDBRecord> record;
    if (!persist.GetResourceManager()->OpenRecord(&key, record.AsPPVoid(), false)) return;
    cRZAutoRefCount<ifaces::cIGZIStream> stream;
    if (record->QueryInterface(kIStreamIid, stream.AsPPVoid())) {
        uint32_t version = 0;
        stream->GetUint32(&version);
        stream->SetMetadata(new cRZVariant(version));
        inventory.Read(stream.Get());
    }
    record->Close();
}

void LoadGlobalInventory(cITSGlobals &globals, ifaces::cITSPersistSystem &persist, uint32_t group)
{
    constexpr uint16_t kGlobalOwner = 4;

    cRZAutoRefCount<cITSInventory> inventory;
    if (!GZCOM()->GetClassObject(cTSInventory::kClassId, cITSInventory::kInterfaceId, inventory.AsPPVoid())) return;
    const cGZPersistResourceKey key = {cTSInventory::kClassId, group, 1, 0};
    cRZAutoRefCount<startup::PersistSegment> segment;
    if (persist.FindSegment(&key, cIGZPersistDBSegment::kIID, segment.AsPPVoid())) ReadInventory(persist, key, *inventory.Get());
    inventory->SetOwner(kGlobalOwner, 0);
    inventory->SetOwnerGroup(group);
    globals.SetGlobalInventory(inventory.Get());
}

// The neighbourhood manager is loaded from its package, or opened on a new one.
void LoadNeighborhoods(cITSGlobals &globals)
{
    constexpr char kPackageName[] = "NeighborhoodManager";
    constexpr uint32_t kNeighborhoodManagerIid = 0xcc8a6a62;

    ifaces::cITSPersistSystem &persist = *PersistSystem();
    cRZString packageName(kPackageName);
    const uint32_t group = persist.GetGroupIdForPath(&packageName);

    const cGZPersistResourceKey managerKey = {cTSNeighborhoodManager::kClassId, group, 1, 0};
    cRZAutoRefCount<cITSNeighborhoodManager> manager;
    if (persist.GetResource(reinterpret_cast<const Key16 *>(&managerKey), kNeighborhoodManagerIid, manager.AsPPVoid(), 0,
                            0)) {
        manager->Load();
    } else {
        GZCOM()->GetClassObject(cTSNeighborhoodManager::kClassId, kNeighborhoodManagerIid, manager.AsPPVoid());
        As<cINeighborhoodPackageOpener>(manager.Get())->Open(managerKey, kPackageName);
    }
    globals.SetNeighborhoodManager(manager.Get());
    LoadGlobalInventory(globals, persist, group);

    Post(kMsgNeighborhoodsLoaded);
    Post(kMsgServicesStarted);
}

// The content packages are opened; the skins' catalogues, already up, read them again.
void OpenContent()
{
    constexpr uint32_t kStartupCategories = 0xf00;
    constexpr uint32_t kAppCommonIid = 0xebabd35c;

    PersistSystem()->StopBackgroundOpen();
    PersistSystem()->OpenContentPaths(kStartupCategories);
    cRZAutoRefCount<cITSAppCommon> application;
    RZFramework()->Application()->QueryInterface(kAppCommonIid, application.AsPPVoid());
    application->SetAppName(winmain::AppCaptionString().ToChar());
    Send(kMsgReloadSkins);
}

} // namespace

// Brings up a display device and shows the game's window: with the switch "w" it has a title bar.
void cTSStartupController::OpenWindow()
{
    constexpr int32_t kNoUsableDevice = 2;
    constexpr int32_t kMinimizeBox = 2, kTitleBar = 8; // cICanvasW32Behavior::Show's flags

    auto &configuration = *static_cast<cITSConfigurationChangeManager *>(mGlobals->GetConfigurationChangeManager());
    if (!mConfigDevice.StartDevice(static_cast<cTSConfigurationManager *>(configuration.GetConfigurationManager()))) {
        throw nGZGraphic4::cError(kNoUsableDevice);
    }
    configuration.StartWatching();

    const bool windowed = RZFramework()->CommandLine()->IsSwitchPresent(cRZString("w"));
    ScopedRef view;
    AcquireViewService(&view);
    auto &window = *static_cast<nGZGraphic4::cICanvasW32Behavior *>(view.mObject);
    window.SetTitle(winmain::AppCaptionString().ToChar());
    window.Show(windowed ? kMinimizeBox | kTitleBar : kMinimizeBox, false);
    view.ReleaseObject();
}

// Installs what the Sims Club downloader staged and completes the content log with what was installed before.
void cTSStartupController::UpdateStagedContent()
{
    ReadContentLog();
    OpenContentLog();
    InstallStagedObjects();
    InstallStagedSkins();
    InstallStagedPatterns();
    // DEVIATION(ub-fix): 0xc3fd0a uses the writer even when the log couldn't be opened.
    if (mLogWriter) {
        for (const auto &[name, version] : mInstalledVersions) {
            mLogWriter->StartElement(startup::kContentDefElement);
            mLogWriter->Attribute("uContentId", name.ToChar());
            mLogWriter->Attribute("uContentVer", version.ToChar());
            mLogWriter->EndElement(startup::kContentDefElement);
        }
        mLogWriter->EndElement("targetContent");
        mLogWriter->EndElement("uContentList");
    }
    mLogFile.Close();
}

void cTSStartupController::CreateObjectModule()
{
    GZCOM()->GetClassObject(kEdithObjectModuleClass, cEdithObjectModule::kIid, mEdithObjectModule.AsPPVoid());
    mGlobals->SetObjectTable(mEdithObjectModule.Get());
    static_cast<cIEdithObjectModule *>(mEdithObjectModule.Get())->Init();
}

__declspec(noinline) bool cTSStartupController::StepStateMachine(uint32_t startupFlags)
{
    switch (mState) {
    case kStateBegin:
        mState = (startupFlags & kInstallUserDataOnly) != 0 ? kStateInstallUserData : kStateOpenWindow;
        return true;
    case kStateOpenWindow:
        OpenWindow();
        mState = kStateStartInterface;
        return true;
    case kStateInstallStagedContent:
        if (AddStagingDirectoryOption()) UpdateStagedContent();
        mState = kStateStartInterface;
        [[fallthrough]];
    case kStateStartInterface:
        Send(kMsgStartInterface);
        mState = kStateSendRequest;
        return true;
    case kStateSendRequest: {
        mRequestAnswered = false;
        const auto request = NewMessage(kMsgRequest);
        request->SetData1(0);
        MessageServer()->MessageSend(request.Get());
        PersistSystem()->StartBackgroundOpen();
        mState = kStateAwaitAnswer;
        return true;
    }
    case kStateAwaitAnswer:
        if (!mRequestAnswered) return true;
        RegisterGameCheats(static_cast<cITSCheatSystem *>(GetCachedCheatSystem())->GetParser());
        RunStartupCheats();
        mState = kStateInstallUserData;
        return true;
    case kStateInstallUserData: {
        cRZAutoRefCount<cITSAppFW> application;
        QueryServiceInto<startup::kApplicationService, startup::kApplicationIid>(application.AsPPVoid());
        if (application->GetWord70() == 0) CopyShippedDataToUserData();
        mState = kStateOpenContent;
        return true;
    }
    case kStateOpenContent: {
        OpenContent();
        const bool more = (startupFlags & kInstallUserDataOnly) == 0;
        mState = more ? kStateReadShaderOptions : kStateFinished;
        return more;
    }
    case kStateReadShaderOptions:
        Send(kMsgReadShaderOptions);
        mState = kStateCreateSceneManagers;
        return true;
    case kStateCreateSceneManagers:
        Send(kMsgCreateSceneManagers);
        mState = kStateStartServices;
        return true;
    case kStateStartServices:
        Send(kMsgStartServices);
        mState = kStateLoadLotCatalog;
        return true;
    case kStateLoadLotCatalog:
        LoadLotCatalog(*mGlobals.Get());
        mState = kStateLoadObjectTypes;
        return true;
    case kStateLoadObjectTypes:
        mGlobals->SetObjectTypeAttributes(CreateObject<cIGZUnknown>(cTSObjectTypeAttributeManager::kClassId,
                                                                    cTSObjectTypeAttributeManager::kInterfaceId)
                                              .Get());
        mState = kStateLoadObjectDefinitions;
        return true;
    case kStateLoadObjectDefinitions:
        LoadObjectDefinitions(*mGlobals.Get());
        mState = kStateLoadCatalog;
        return true;
    case kStateLoadCatalog: {
        cITSCatalog *const catalog = mGlobals->GetCatalog();
        catalog->Init();
        catalog->Load();
        mState = kStateLoadEffects;
        return true;
    }
    case kStateLoadEffects:
        static_cast<cITSEffectsManager *>(GetCachedEffectsManager())->LoadEffects();
        mState = kStateCreateObjectModule;
        return true;
    case kStateCreateObjectModule:
        CreateObjectModule();
        mState = kStateCreateScoreManagers;
        return true;
    case kStateCreateScoreManagers:
        CreateScoreManagers(*mGlobals.Get());
        mState = kStateCreateSimulator;
        return true;
    case kStateCreateSimulator:
        CreateSimulator(*mGlobals.Get());
        mState = kStateCreateCameraEffects;
        return true;
    case kStateCreateCameraEffects:
        CreateCameraEffects(*mGlobals.Get());
        mState = kStateCreateSceneObjects;
        return true;
    case kStateCreateSceneObjects: {
        const auto module =
            CreateObject<nTSSG::cIObjectModule>(nTSSG::cObjectModule::kClsid, nTSSG::cIObjectModule::kIid);
        module->Register();
        SceneSystem().SetUnidentifiedC0(module.Get());
        static_cast<cIEdithObjectModule *>(mEdithObjectModule.Get())->AddModule(nTSSG::cIObjectModule::kIid, module.Get());
        mState = kStateSetUpLights;
        return true;
    }
    case kStateSetUpLights:
        Send(kMsgSetUpLights);
        mState = kStateAnnounceSceneReady;
        return true;
    case kStateAnnounceSceneReady:
        Send(kMsgSceneReady);
        mState = kStateCreateRouteManager;
        return true;
    case kStateCreateRouteManager:
        CreateRouteManager(*mGlobals.Get());
        mState = kStateCreateLot;
        return true;
    case kStateCreateLot:
        CreateLot(*mGlobals.Get());
        mState = kStateLoadNeighborhoods;
        return true;
    case kStateLoadNeighborhoods:
        LoadNeighborhoods(*mGlobals.Get());
        mState = kStatePreloadAnimations;
        return true;
    case kStatePreloadAnimations:
        SceneSystem().PreloadAnimations();
        mState = kStateLoadNeighborhoodAnimation;
        return true;
    case kStateLoadNeighborhoodAnimation:
        Send(kMsgLoadNeighborhoodAnimation);
        mState = kStateCreateWantSimulator;
        return true;
    case kStateCreateWantSimulator:
        CreateWantSimulator(*mGlobals.Get());
        mState = kStateCreateMemorySimulator;
        return true;
    case kStateCreateMemorySimulator: {
        constexpr uint32_t kMemorySimulatorClass = 0x2ce4569d, kMemorySimulatorIid = 0x2ce456a1;
        const auto memories = CreateObject<cIInitialisable>(kMemorySimulatorClass, kMemorySimulatorIid);
        mGlobals->SetMemorySimulator(memories.Get());
        memories->Init(); // does nothing in this build
        mState = kStateFinished;
        PersistSystem()->ClearDeferWrites();
        return false;
    }
    default:
        return true;
    }
}
