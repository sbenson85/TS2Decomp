#include "ts/cTSLoadNeighborhoodController.h"

#include "app/AppInit.h"
#include "app/SpecialFolders.h"
#include "cas/cTSBinCatalog.h"
#include "gz/cGZAny.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cIGZPropertySet.h"
#include "rz/DirectoryScan.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZFileName.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "sg/RoofFaces.h"
#include "sg/SgSystemService.h"
#include "sg/cTSSGSystem.h"
#include "simantics/PrimGenericSimCall.h"
#include "simantics/ServiceRefVector.h"
#include "ts/TSNeighborhoodPaths.h"
#include "ts/cITSPersistContext.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSFamilyRelationshipArray.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNHoodTerrain.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborhoodConstants.h"
#include "ts/cTSNeighborhoodGroupData.h"
#include "ts/cTSNeighborhoodManager.h"
#include "ts/cTSObjectTypeAttributeManager.h"
#include "ts/cTSWeatherInfo.h"

#include "ifaces/cIGZPersistDBSegment.h"
#include "ifaces/cITSInventory.h"
#include "ifaces/cITSNeighborGeneticDataTable.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSSGWeatherTarget.h"

#include <new>
#include <string>
#include <vector>

namespace {

constexpr uint32_t kUnknownIid = 1;
constexpr uint32_t kMessage2StandardIid = 0x65297976;
constexpr uint32_t kNeighborhoodInfoIid = 0xac8a7a29;

constexpr uint32_t kMsgNeighborhoodFolder = 0xc5;      // carries the folder name
constexpr uint32_t kMsgApartmentLotReset = 0xec1aac03; // carries the base lot's name
constexpr uint32_t kApartmentLotResetReason = 0x1008;

// The application options that hold the current neighbourhood's folder.
constexpr uint32_t kNeighborhoodOptionGroup = 0x2ced4743;
constexpr uint32_t kNeighborhoodFolderOption = 0x4c4324c5;
constexpr int32_t kWholeText = -1;

constexpr uint32_t kSettingsServiceId = 0x0ac1887e;
constexpr uint32_t kSettingsIid = 0x4bb0d269;
constexpr uint32_t kBinCatalogServiceId = 0x0c4f252f;
constexpr uint32_t kBinCatalogIid = 0x2c4f2954;
constexpr uint32_t kPersistDBSegmentIid = 0x656b8f0c;

constexpr uint32_t kGroupDataClsid = 0xf05f6b60;
constexpr uint32_t kGroupDataIid = 0xf05f6b5a;
constexpr uint32_t kFamilyManagerClsid = 0x2c1e46ae;
constexpr uint32_t kFamilyManagerIid = 0x0c1e4682;

// Resource types (a type is also its class id) and the interfaces asked for.
constexpr uint32_t kTerrainType = 0xabcb5da4;
constexpr uint32_t kTerrainIid = 0xabcb5d7a;
constexpr uint32_t kOccupantManagerType = 0xabd0dc63;
constexpr uint32_t kOccupantManagerIid = 0x6bd0dc57;
constexpr uint32_t kObjectTypeAttributesType = 0x54415454; // 'TATT'
constexpr uint32_t kObjectTypeAttributesIid = 0x2c97cc10;
constexpr uint32_t kNeighborManagerType = 0xcc2a6a34;
constexpr uint32_t kNeighborManagerIid = 0xcc2a6a30;
constexpr uint32_t kGeneticDataType = 0x2c310f46;
constexpr uint32_t kGeneticDataIid = 0xec2391bf;
constexpr uint32_t kRelationshipsType = 0x8c870743;
constexpr uint32_t kRelationshipsIid = 0x8c87073f;
constexpr uint32_t kObjectDefinitionType = 0x4f424a44; // 'OBJD'

constexpr uint32_t kBusinessPersistContextId = 0xd0590041;
constexpr uint32_t kBusinessRecordType = 0x104f6a6e;

constexpr uint32_t kDefinitionObjectType = 9; // cITSObjectDefinition field: the kind of object
constexpr int32_t kObjectTypeSim = 2;
constexpr int32_t kNeighborAttribute3A = 0x3a; // set on a neighbour made from its definition
constexpr uint16_t kNeighborAttribute3AValue = 0x13;

constexpr uint32_t kUniversityTokenGuid = 0x0ecb23e7;

// Application option bits, one per installed expansion (appinit::HasOptionBits).
constexpr uint32_t kUniversity = 0x2;
constexpr uint32_t kNightlife = 0x4;
constexpr uint32_t kOpenForBusiness = 0x8;
constexpr uint32_t kPets = 0x40;
constexpr uint32_t kSeasons = 0x80;
constexpr uint32_t kBonVoyage = 0x400;
constexpr uint32_t kFreeTime = 0x2000;
constexpr uint32_t kApartmentLife = 0x10000;

// Neighbourhood kinds (cITSNeighborhoodInfo::GetKind) and the categories of attached ones (GetCategory).
constexpr uint32_t kCollegeKind = 2;
constexpr uint32_t kDowntownKind = 3;
constexpr uint32_t kSuburbKind = 4;
constexpr uint32_t kVacationKinds[] = {5, 6, 7};
constexpr int32_t kAnyCategory = -1;
constexpr int32_t kCollegeCategory = 1;
constexpr int32_t kDowntownCategory = 2;
constexpr int32_t kShoppingCategory = 3;
constexpr int32_t kPetsCategory = 6;
constexpr int32_t kVacationCategory = 10;
constexpr int32_t kHobbyCategory = 13;
constexpr int32_t kMagicCategory = 16;

constexpr uint32_t kNotRememberedFlag = 1; // cITSNeighborhoodInfo::HasFlags: never reopened at the next start

// Lot types (cITSBaseLotInfo::GetLotType).
constexpr uint32_t kResidentialLot = 0;
constexpr uint32_t kCommunityLot = 1;
constexpr uint32_t kApartmentBaseLot = 8;
constexpr uint32_t kApartmentSubLot = 9;
constexpr uint32_t kOwnedBusinessLotFlag = 0x40;

constexpr uint32_t kPetNeighborMask = 0xe; // cITSNeighborManager::GetNeighborIds

using ServiceString = std::basic_string<char, std::char_traits<char>, GZServiceAllocator<char>>;
using KeyVector = std::vector<PersistKey, GZServiceAllocator<PersistKey>>;
using FamilyIdVector = std::vector<int16_t, GZServiceAllocator<int16_t>>;

// A framework service, held for a scope.
template <class T> cRZAutoRefCount<T> GetService(uint32_t serviceId, uint32_t iid)
{
    cRZAutoRefCount<T> service;
    if (cIGZFrameWork *framework = RZFramework()) framework->GetSystemService(serviceId, iid, service.AsPPVoid());
    return service;
}

// The counted neighbourhoods that cITSNeighborhoodManager lists.
class NeighborhoodInfoList : public ServiceRefVector {
public:
    NeighborhoodInfoList() : ServiceRefVector{} {}
    NeighborhoodInfoList(const NeighborhoodInfoList &) = delete;
    NeighborhoodInfoList &operator=(const NeighborhoodInfoList &) = delete;
    ~NeighborhoodInfoList() { ReleaseAndFree(); }
    cITSNeighborhoodInfo *operator[](uint32_t index) const
    {
        return static_cast<cITSNeighborhoodInfo *>(mFirst[index]);
    }
};

// Our declaration of an interface for an object whose getter is typed with the generated one, or the reverse: the
// same table, declared twice.
template <class T, class U> T *Face(U *declared) { return static_cast<T *>(static_cast<void *>(declared)); }

ifaces::cITSPersistSystem *PersistSystem()
{
    return CachedService<ifaces::cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
}

cIGZMessageServer2 *MessageServer() { return static_cast<cIGZMessageServer2 *>(GetCachedMessageServer()); }

cITSBaseLotInfo *BaseOf(cITSLotInfo *lot) { return static_cast<cITSBaseLotInfo *>(lot->GetBaseLotInfo()); }

} // namespace

cTSLoadNeighborhoodController::cTSLoadNeighborhoodController()
{
    mMessageIds.insert(kMsgLoadNeighborhood);
    mMessageIds.insert(kMsgLoadNeighborhoodStep);
}

cTSLoadNeighborhoodController::~cTSLoadNeighborhoodController() noexcept = default;

bool cTSLoadNeighborhoodController::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kUnknownIid && riid != kMessageTarget2Iid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSLoadNeighborhoodController::AddRef() { return ++mRefCount; }

uint32_t cTSLoadNeighborhoodController::Release()
{
    const uint32_t refs = --mRefCount;
    if (refs == 0) {
        delete this;
        return 0;
    }
    return refs;
}

bool cTSLoadNeighborhoodController::Init()
{
    mMessageIds.AddNotifications(this, nullptr);
    return true;
}

bool cTSLoadNeighborhoodController::Shutdown()
{
    mMessageIds.RemoveNotifications(this, nullptr);
    return true;
}

bool cTSLoadNeighborhoodController::DoMessage(void *message)
{
    if (!message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> request;
    if (!static_cast<cIGZUnknown *>(message)->QueryInterface(kMessage2StandardIid, request.AsPPVoid())) return false;

    switch (request->GetType()) {
    case kMsgLoadNeighborhoodStep: Step(); return true;
    case kMsgLoadNeighborhood:
        if (request->HasIGZUnknown() && request->HasData1() && request->HasData2() && request->HasData4()) {
            const uint32_t requestValue = request->GetData1();
            const uint32_t loadFlags = request->GetData2();
            // The sender hands over its reference on the completion message.
            // ORIGINAL-BUG: neither the completion message nor the info below is null-checked.
            cRZAutoRefCount<cIGZUnknown> completion(static_cast<cIGZUnknown *>(request->GetVoid4()));
            completion->Release(); // the sender's; `completion` keeps its own
            cRZAutoRefCount<cITSNeighborhoodInfo> info;
            request->GetIGZUnknown()->QueryInterface(kNeighborhoodInfoIid, info.AsPPVoid());
            StartLoad(requestValue, loadFlags, info.Get(), completion.Get());
        }
        return true;
    default: return false;
    }
}

void cTSLoadNeighborhoodController::StartLoad(uint32_t requestValue, uint32_t loadFlags, cITSNeighborhoodInfo *info,
                                              cIGZUnknown *completion)
{
    mGlobals = TSGlobals();
    mObjectDefTable = mGlobals->GetObjectDefTable();
    mGameStateController = static_cast<cITSGameStateControllerLoader *>(GetGameStateController());
    mPersistSystem = PersistSystem();
    mSimSystem = static_cast<cITSSimSystem *>(GetCachedSingletonC());

    mState = kStart;
    mRequestValue = requestValue;
    mLoadFlags = loadFlags;
    mInfo = info;
    mCompletionMessage = completion;

    cRZAutoRefCount<cRZMessage2Standard> step(new cRZMessage2Standard);
    step->SetType(kMsgLoadNeighborhoodStep);
    MessageServer()->MessagePost(step.Get(), false);
}

void cTSLoadNeighborhoodController::Step()
{
    if (StepStateMachine()) {
        cRZAutoRefCount<cRZMessage2Standard> step(new cRZMessage2Standard);
        step->SetType(kMsgLoadNeighborhoodStep);
        // ORIGINAL-BUG: the game state controller is not null-checked.
        if (mGameStateController->ShouldDeferLoadStep()) {
            cRZAutoRefCount<cRZMessage2Standard> defer(new cRZMessage2Standard);
            defer->SetType(kMsgDeferLoadStep);
            defer->SetIGZUnknown(step.Get());
            MessageServer()->MessageSend(defer.Get());
        } else {
            MessageServer()->MessagePost(step.Get(), false);
        }
        return;
    }

    if (mCompletionMessage) {
        auto *completion = static_cast<cIGZMessage2Standard *>(mCompletionMessage.Get());
        completion->SetData2(mSucceeded ? 1 : 0);
        MessageServer()->MessagePost(completion, false);
        mCompletionMessage = nullptr;
    }
    mInfo = nullptr;
    mSimSystem = nullptr;
    mPersistSystem = nullptr;
    mGameStateController = nullptr;
    mObjectDefTable = nullptr;
    mNeighborhood = nullptr;
    mNeighborManager = nullptr;
    mGlobals = nullptr;
}

bool cTSLoadNeighborhoodController::StepStateMachine()
{
    // ORIGINAL-BUG: several states use what the class factory or the persist system supplies without a null check.
    switch (mState) {
    case kStart:
        mSucceeded = false;
        if (!mInfo) {
            mState = kDone;
            return false;
        }
        mGameStateController->SetNeighborhoodInfo(mInfo.Get());
        mState = kLoadConstants;
        return true;

    case kLoadConstants: {
        auto *constants = static_cast<cTSConstantsClient *>(mSimSystem->GetNeighborhoodConstants());
        if (!constants->GetFlag()) static_cast<cTSConstantsClient *>(mSimSystem->GetNeighborhoodConstants())->Load();
        mState = kRegisterPackages;
        return true;
    }

    case kRegisterPackages:
        RegisterNeighborhoodPackages();
        mState = kAnnounceFolder;
        return true;

    case kAnnounceFolder: {
        cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
        message->SetType(kMsgNeighborhoodFolder);
        message->SetString(new cRZString(*mInfo->GetFilePrefix()));
        MessageServer()->MessageSend(message.Get());
        mState = kApplyWeather;
        return true;
    }

    case kApplyWeather:
        ApplyNeighborhoodWeather(mInfo.Get());
        mState = kCreateGroupData;
        return true;

    case kCreateGroupData: {
        cRZAutoRefCount<cITSNeighborhoodGroupData> groupData;
        GZCOM()->GetClassObject(kGroupDataClsid, kGroupDataIid, groupData.AsPPVoid());
        if (!groupData) {
            mSucceeded = false;
            mState = kDone;
            return false;
        }
        mSucceeded = groupData->Refresh(mInfo.Get()) != 0;
        mGlobals->SetUnidentified34(groupData.Get());
        mGlobals->SetNeighborhood(groupData->GetCurrent());
        mNeighborhood = static_cast<cITSNeighborhood *>(groupData->GetCurrent());
        mState = kLoadLots;
        return true;
    }

    case kLoadLots:
        mNeighborhood->LoadLots();
        mState = (mLoadFlags & kLoadTerrain) ? kLoadTerrainResource : kLoadNeighbors;
        return true;

    case kLoadTerrainResource: {
        cRZAutoRefCount<cITSNHoodTerrain> terrain;
        GetNeighborhoodResource(kTerrainType, mInfoGroup, 0, kTerrainIid, terrain.AsPPVoid());
        mGlobals->SetNeighborhoodTerrain(terrain.Get());
        mState = kLoadOccupants;
        return true;
    }

    case kLoadOccupants: {
        cRZAutoRefCount<cIGZUnknown> occupants;
        GetNeighborhoodResource(kOccupantManagerType, mInfoGroup, 0, kOccupantManagerIid, occupants.AsPPVoid());
        mGlobals->SetUnidentified6C(occupants.Get());
        mState = kLoadObjectTypeAttributes;
        return true;
    }

    case kLoadObjectTypeAttributes: {
        cRZAutoRefCount<cIGZUnknown> attributes;
        GetNeighborhoodResource(kObjectTypeAttributesType, mInfoGroup, 1, kObjectTypeAttributesIid,
                                attributes.AsPPVoid());
        mGlobals->GetObjectTypeAttributes()->AddAllFrom(attributes.Get());
        // From now on the global attributes are stored under this neighbourhood's key.
        const cGZPersistResourceKey key{kObjectTypeAttributesType, mInfoGroup, 1, 0};
        mGlobals->GetObjectTypeAttributes()->GetPersistFace()->SetKey(key);
        mState = kLoadScene;
        return true;
    }

    case kLoadScene:
        static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService())->LoadEntry(mInfoGroup, "neighborhood");
        mState = kLoadNeighbors;
        return true;

    case kLoadNeighbors:
        if (!(mLoadFlags & kLoadSims)) {
            mState = kValidateInventories;
            return true;
        }
        GetNeighborhoodResource(kNeighborManagerType, mNeighborhoodGroup, 0, kNeighborManagerIid,
                                mNeighborManager.AsPPVoid());
        mGlobals->SetNeighborManager(mNeighborManager.Get());
        mNeighborManager->RegisterMessages();
        mNeighborManager->Reload(mNeighborhoodGroup, true);
        mState = kCreateMissingNeighbors;
        return true;

    case kCreateMissingNeighbors:
        CreateNeighborsForSimDefinitions();
        mState = kLoadGeneticData;
        return true;

    case kLoadGeneticData: {
        cRZAutoRefCount<ifaces::cITSNeighborGeneticDataTable> table;
        if (!GetNeighborhoodResource(kGeneticDataType, mNeighborhoodGroup, 0, kGeneticDataIid, table.AsPPVoid())) {
            GZCOM()->GetClassObject(kGeneticDataType, kGeneticDataIid, table.AsPPVoid());
            const cGZPersistResourceKey key{kGeneticDataType, mNeighborhoodGroup, 0, 0};
            static_cast<cIGZPersistResource *>(table->GetPersistResource())->SetKey(key);
        }
        mGlobals->SetNeighborGeneticDataTable(table.Get());
        mState = kAddBinSource;
        return true;
    }

    case kAddBinSource:
        AddNeighborhoodToBinCatalog();
        mState = kLoadFamilies;
        return true;

    case kLoadFamilies: {
        cRZAutoRefCount<cITSFamilyManager> families;
        GZCOM()->GetClassObject(kFamilyManagerClsid, kFamilyManagerIid, families.AsPPVoid());
        mGlobals->SetFamilyManager(families.Get());
        families->RegisterMessages();
        families->Load(mNeighborhoodGroup);
        mState = kLoadRelationships;
        return true;
    }

    case kLoadRelationships: {
        cRZAutoRefCount<cITSFamilyRelationshipArray> relationships;
        if (!GetNeighborhoodResource(kRelationshipsType, mNeighborhoodGroup, 0, kRelationshipsIid,
                                     relationships.AsPPVoid())) {
            GZCOM()->GetClassObject(kRelationshipsType, kRelationshipsIid, relationships.AsPPVoid());
            const cGZPersistResourceKey key{kRelationshipsType, mNeighborhoodGroup, 0, 0};
            relationships->GetPersistResource()->SetKey(key);
        }
        mGlobals->SetUnidentified84(relationships.Get());
        mState = kRebuildFamilies;
        return true;
    }

    case kRebuildFamilies:
        mNeighborManager->RebuildFamilyAssignments();
        mState = kValidateInventories;
        return true;

    case kValidateInventories:
        mNeighborhood->ValidateInventories();
        mState = kFinish;
        return true;

    case kFinish:
        RememberLastLoadedNeighborhood();
        RemoveMissingExpansionContent();
        if (mGlobals->GetNeighborhoodTerrain()) mGlobals->GetNeighborhoodTerrain()->RebuildDerivedMaps();
        mState = kDone;
        return false;

    default: return true;
    }
}

bool cTSLoadNeighborhoodController::GetNeighborhoodResource(uint32_t type, uint32_t group, uint32_t instance,
                                                            uint32_t iid, void **out)
{
    const Key16 key{{type, group, instance, 0}};
    return mPersistSystem->GetResource(&key, iid, out, 0, 0) != 0;
}

// State 2: the folder becomes an application option, and every package in its Lots folder is opened.
void cTSLoadNeighborhoodController::RegisterNeighborhoodPackages()
{
    cRZString folder(*mInfo->GetFilePrefix());
    folder += "/";
    appinit::AddAppOption(kNeighborhoodOptionGroup, 0, nullptr, 0, kWholeText);
    appinit::AddAppOption(kNeighborhoodOptionGroup, kNeighborhoodFolderOption, folder.ToChar(), 0, kWholeText);

    cRZString mainPackage(*mInfo->GetFilePrefix());
    mainPackage += "_Neighborhood";
    mNeighborhoodGroup = mPersistSystem->GetGroupIdForPath(&mainPackage);
    mInfoGroup = mInfo->AsPersistResource()->GetGroup();

    // The packages are reopened (which unlocks them) unless the setting says not to, or the command line does while
    // testing cheats are on.
    cIGZCmdLine *const commandLine = RZFramework()->CommandLine();
    gz::AnyBoolean setting(false);
    const ServiceString settingName("noStupidIFFUnlocking");
    const bool found =
        GetService<cIGZPropertySetString>(kSettingsServiceId, kSettingsIid)->GetPropertyValue(&settingName, &setting);
    bool keepLocked = found && setting.mValue;
    if (TSGlobals()->TestingCheatsEnabled() && commandLine->IsSwitchPresent(cRZString("noStupidIFFUnlocking"))) {
        keepLocked = true;
    }

    cRZString lotsPath;
    BuildNeighborhoodLotsPath(mInfo->GetFilePrefix(), &lotsPath, true, -1);
    folders::EnsureDirectory(&lotsPath);
    DirectoryScan scan(&lotsPath, false, false, false);
    const cRZString pattern("*.package");
    scan.SetPattern(&pattern, true);
    for (uint32_t i = 0; i < scan.mCount; ++i) {
        const dscan::Entry *entry = scan.EntryAt(i);
        if (!(entry->mKind & dscan::kFile)) continue;
        cRZString fullPath;
        entry->FullPath(&fullPath);
        cRZFileName fileName(fullPath);
        cRZAutoRefCount<ifaces::cIGZPersistDBSegment> segment;
        cRZString directory;
        fileName.GetDrivePath(&directory);
        mPersistSystem->OpenSegment(kPersistDBSegmentIid, segment.AsPPVoid(), 1, &directory, fileName.GetNameSplit(),
                                    1, 1);
        if (!keepLocked && segment) mPersistSystem->ReopenSegment(segment.Get());
    }
}

// State 12: every sim definition that is a stored resource but has no neighbour yet gets one.
void cTSLoadNeighborhoodController::CreateNeighborsForSimDefinitions()
{
    for (uint32_t i = 0; ifaces::cITSObjectSelector *selector = mObjectDefTable->GetSelectorAt(i); ++i) {
        if (selector->GetDefinition()->GetField(kDefinitionObjectType) != kObjectTypeSim) continue;
        if (mNeighborManager->FindNeighborByKey(selector->GetGUID())) continue;

        const auto instance = static_cast<int16_t>(selector->GetInstance());
        const cGZPersistResourceKey key{kObjectDefinitionType, selector->GetGroup(), static_cast<uint32_t>(instance),
                                        0};
        if (!Face<cIGZPersistResourceManager>(mPersistSystem->GetResourceManager())->TestForKey(key)) continue;
        if (auto *neighbor = static_cast<cITSNeighbor *>(mNeighborManager->CreateNeighbor(selector))) {
            neighbor->SetAttribute(kNeighborAttribute3A, kNeighborAttribute3AValue);
        }
    }
}

// State 14: the main neighbourhood's package becomes a source of the bin catalogue.
void cTSLoadNeighborhoodController::AddNeighborhoodToBinCatalog()
{
    const auto catalog = GetService<nTSCASCore::cITSBinCatalog>(kBinCatalogServiceId, kBinCatalogIid);
    if (!catalog) return;
    cRZAutoRefCount<ifaces::cIGZPersistDBSegment> segment;
    cGZPersistResourceKey key = mNeighborhood->GetPersistResource()->GetKey();
    if (mNeighborhood->GetDelegate()) {
        key = static_cast<cITSNeighborhood *>(mNeighborhood->GetDelegate())->GetPersistResource()->GetKey();
    }
    if (mPersistSystem->FindSegment(&key, kPersistDBSegmentIid, segment.AsPPVoid())) {
        catalog->AddSource(segment.Get(), true);
    }
}

// State 19: the setting that names the neighbourhood to reopen.
void cTSLoadNeighborhoodController::RememberLastLoadedNeighborhood()
{
    cITSNeighborhoodInfo *current = mGameStateController->GetNeighborhoodInfo();
    if (!current || current->HasFlags(kNotRememberedFlag)) return;
    // The info is asked for again, as the original does.
    gz::AnyString name(*mGameStateController->GetNeighborhoodInfo()->GetName());
    const ServiceString settingName("lastLoadedNeighborhood");
    GetService<cIGZPropertySetString>(kSettingsServiceId, kSettingsIid)->SetProperty(&settingName, &name);
}

bool __cdecl cTSLoadNeighborhoodController::ApplyNeighborhoodWeather(cITSNeighborhoodInfo *info)
{
    if (!info) return false;
    cRZAutoRefCount<cITSWeatherInfo> weather;
    info->GetRecord(weather.AsPPVoid());
    TSGlobals()->SetWeatherInfo(weather.Get());
    if (auto *system = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedSgSystem())) {
        if (auto *target = Face<ifaces::cITSSGWeatherTarget>(system->GetSeasonManager())) target->RefreshWeather();
    }
    return true;
}

void cTSLoadNeighborhoodController::RemoveMissingExpansionContent()
{
    auto *manager = Face<cITSNeighborhoodManager>(mGlobals->GetNeighborhoodManager());
    const char *const name = mInfo->GetFilePrefix()->ToChar();
    // HasOptionBits answers in the low byte only.
    const auto isMissing = [](uint32_t expansion) { return !static_cast<uint8_t>(appinit::HasOptionBits(expansion)); };

    if (isMissing(kUniversity) && mInfo->GetKind() != kCollegeKind &&
        manager->CountNamed(name, kCollegeKind, kAnyCategory)) {
        RemoveUniversityContent();
    }
    if (isMissing(kNightlife) && mInfo->GetKind() != kDowntownKind &&
        manager->CountNamed(name, kDowntownKind, kAnyCategory)) {
        RemoveNightlifeContent();
    }
    if (isMissing(kOpenForBusiness) && mInfo->GetKind() != kSuburbKind && !mInfo->IsKind567()) {
        RemoveOpenForBusinessContent();
    }
    if (isMissing(kPets) && mInfo->GetKind() != kSuburbKind &&
        manager->CountNamed(name, kSuburbKind, kPetsCategory)) {
        RemovePetsContent();
    }
    if (isMissing(kSeasons)) RemoveSeasonsContent();
    if (isMissing(kBonVoyage) && !mInfo->IsKind567() &&
        (manager->CountNamed(name, kVacationKinds[0], kVacationCategory) ||
         manager->CountNamed(name, kVacationKinds[1], kVacationCategory) ||
         manager->CountNamed(name, kVacationKinds[2], kVacationCategory))) {
        RemoveBonVoyageContent();
    }
    if (isMissing(kFreeTime) && manager->CountNamed(name, kSuburbKind, kHobbyCategory)) RemoveFreeTimeContent();
    if (isMissing(kApartmentLife)) RemoveApartmentLifeContent();
}

void cTSLoadNeighborhoodController::RemoveUniversityContent()
{
    RemoveAttachedNeighborhoods(kCollegeKind, kCollegeCategory);
    ReplaceHomelessFamilyField0C(2, 1);
    if (auto *inventory = static_cast<ifaces::cITSInventory *>(mNeighborhood->GetStateHelperOrDelegated())) {
        inventory->RemoveTokens(kUniversityTokenGuid, 0, -1, 0);
    }
}

void cTSLoadNeighborhoodController::RemoveNightlifeContent()
{
    RemoveAttachedNeighborhoods(kDowntownKind, kDowntownCategory);
}

// A business on a community lot goes back to the family's home lot, the lots lose their owned-business flag, and the
// business records of this neighbourhood and its attached ones are deleted.
void cTSLoadNeighborhoodController::RemoveOpenForBusinessContent()
{
    RemoveAttachedNeighborhoods(kSuburbKind, kShoppingCategory);

    auto *families = Face<cITSFamilyManager>(mGlobals->GetFamilyManager());
    FamilyIdVector ids;
    families->GetFamilyIds(&ids);
    for (const int16_t id : ids) {
        auto *family = static_cast<cITSFamily *>(families->GetFamily(id));
        if (!family) continue;
        auto *lot = static_cast<cITSLotInfo *>(mNeighborhood->GetLot(family->GetBusinessLot()));
        if (lot && BaseOf(lot)->GetLotType() == kCommunityLot) family->SetBusinessLot(family->GetHomeLot());
    }

    auto *groupData = static_cast<cITSNeighborhoodGroupData *>(mGlobals->GetUnidentified34());
    for (auto *lot = reinterpret_cast<cITSLotInfo *>(groupData->BeginIteration()); lot;
         lot = reinterpret_cast<cITSLotInfo *>(groupData->Next())) {
        cITSBaseLotInfo *const base = BaseOf(lot);
        if (!base || base->GetLotType() != kCommunityLot) continue;
        base->ClearFlags(kOwnedBusinessLotFlag);
        lot->SetUnidentified4C(0);
    }

    DeleteBusinessRecords(mInfo.Get());
    NeighborhoodInfoList attached;
    Face<cITSNeighborhoodManager>(mGlobals->GetNeighborhoodManager())
        ->GetNamedList(mInfo->GetFilePrefix()->ToChar(), &attached);
    for (uint32_t i = 0; i < attached.Size(); ++i) {
        if (attached[i]) DeleteBusinessRecords(attached[i]);
    }
}

void cTSLoadNeighborhoodController::RemovePetsContent()
{
    RemoveAttachedNeighborhoods(kSuburbKind, kPetsCategory);

    cITSGlobals *const globals = TSGlobals();
    auto *neighbors = Face<cITSNeighborManager>(globals->GetNeighborManager());
    auto *families = Face<cITSFamilyManager>(globals->GetFamilyManager());
    NeighborIdVector ids;
    neighbors->GetNeighborIds(&ids, kPetNeighborMask, true);
    for (const uint32_t id : ids) {
        if (void *neighbor = neighbors->GetNeighbor(static_cast<int32_t>(id), true)) {
            families->RemoveNeighborFromFamily(neighbor, nullptr);
            neighbors->RemoveNeighbor(neighbor);
        }
    }
    families->RemoveEmptyFamilies();
}

void cTSLoadNeighborhoodController::RemoveSeasonsContent()
{
    cRZAutoRefCount<cITSWeatherInfo> weather(static_cast<cITSWeatherInfo *>(TSGlobals()->GetWeatherInfo()));
    if (!weather || !weather->GetAccumulationType()) return;
    weather->SetAccumulationLevel(0, true);
    weather->SetAccumulationType(0, true);
}

void cTSLoadNeighborhoodController::RemoveBonVoyageContent()
{
    for (const uint32_t kind : kVacationKinds) RemoveAttachedNeighborhoods(kind, kVacationCategory);
}

void cTSLoadNeighborhoodController::RemoveFreeTimeContent()
{
    RemoveAttachedNeighborhoods(kSuburbKind, kHobbyCategory);
}

// Every apartment a family lives in is announced and disconnected from its building, and apartment buildings become
// residential lots.
void cTSLoadNeighborhoodController::RemoveApartmentLifeContent()
{
    RemoveAttachedNeighborhoods(kSuburbKind, kMagicCategory);

    cITSGlobals *const globals = TSGlobals();
    if (!globals || !globals->GetNeighborManager()) return;
    if (auto *families = Face<cITSFamilyManager>(globals->GetFamilyManager())) {
        FamilyIdVector ids;
        families->GetFamilyIds(&ids);
        for (const int16_t id : ids) {
            auto *family = static_cast<cITSFamily *>(families->GetFamily(id));
            if (!family) continue;
            const auto homeLot = static_cast<int32_t>(family->GetHomeLot());
            auto *apartment = static_cast<cITSLotInfo *>(mNeighborhood->GetLot(homeLot));
            if (!apartment || BaseOf(apartment)->GetLotType() != kApartmentSubLot) continue;

            cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
            message->SetType(kMsgApartmentLotReset);
            message->SetData1(kApartmentLotResetReason);
            message->SetString(new cRZString(*static_cast<const cIGZString *>(apartment->GetBaseName())));
            MessageServer()->MessagePost(message.Get(), false);

            auto *building = static_cast<cITSLotInfo *>(mNeighborhood->GetLot(apartment->GetLotId()));
            if (!building) continue;
            building->RemoveConnectionByFirst(homeLot);
            if (building->GetConnectionCount() == 0) BaseOf(building)->SetLotType(kResidentialLot);
        }
    }
    for (auto *lot = static_cast<cITSLotInfo *>(mNeighborhood->RewindLots()); lot;
         lot = static_cast<cITSLotInfo *>(mNeighborhood->NextLot())) {
        if (lot->GetLotType() == kApartmentBaseLot) BaseOf(lot)->SetLotType(kResidentialLot);
    }
}

void cTSLoadNeighborhoodController::RemoveAttachedNeighborhoods(uint32_t kind, int32_t category)
{
    auto *manager = Face<cITSNeighborhoodManager>(mGlobals->GetNeighborhoodManager());
    auto *groupData = static_cast<cITSNeighborhoodGroupData *>(mGlobals->GetUnidentified34());
    NeighborhoodInfoList attached;
    manager->GetNamedList(mInfo->GetFilePrefix()->ToChar(), &attached);
    for (uint32_t i = 0; i < attached.Size(); ++i) {
        cITSNeighborhoodInfo *const info = attached[i];
        if (!info || info->GetKind() != kind || info->GetCategory() != category) continue;
        manager->Remove(info);
        groupData->Remove(info->AsPersistResource()->GetGroup());
    }
}

void cTSLoadNeighborhoodController::ReplaceHomelessFamilyField0C(uint32_t from, uint32_t to)
{
    auto *families = Face<cITSFamilyManager>(mGlobals->GetFamilyManager());
    FamilyIdVector ids;
    families->GetHomelessFamilyIds(&ids);
    for (const int16_t id : ids) {
        auto *family = static_cast<cITSFamily *>(families->GetFamily(id));
        if (family && family->GetField0C() == from) family->SetField0C(to);
    }
}

void cTSLoadNeighborhoodController::DeleteBusinessRecords(cITSNeighborhoodInfo *info)
{
    if (!info) return;
    cITSPersistContext *context = mGameStateController->GetPersistContext(kBusinessPersistContextId);
    if (!context) return;
    const uint32_t group = info->AsPersistResource()->GetGroup();
    KeyVector keys;
    mPersistSystem->ListKeys(&keys, group, kBusinessRecordType);
    for (const PersistKey &key : keys) context->DeleteResource(&key);
}

using Adapters = cTSLoadNeighborhoodControllerAdapters;

Adapters::Self *__fastcall Adapters::Construct(Self *self, void *) { return ::new (self) Self(); }

void __fastcall Adapters::Destruct(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->Self::~Self();
}

Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

bool __fastcall Adapters::DoMessage(Self *self, void *, void *message) { return self->Self::DoMessage(message); }
bool __fastcall Adapters::Shutdown(Self *self, void *) { return self->Self::Shutdown(); }
void __fastcall Adapters::StartLoad(Self *self, void *, uint32_t requestValue, uint32_t loadFlags,
                                    cITSNeighborhoodInfo *info, cIGZUnknown *completion)
{
    self->StartLoad(requestValue, loadFlags, info, completion);
}
void __fastcall Adapters::Step(Self *self, void *) { self->Step(); }
bool __fastcall Adapters::StepStateMachine(Self *self, void *) { return self->StepStateMachine(); }
void __fastcall Adapters::RemoveMissingExpansionContent(Self *self, void *) { self->RemoveMissingExpansionContent(); }
void __fastcall Adapters::RemoveUniversityContent(Self *self, void *) { self->RemoveUniversityContent(); }
void __fastcall Adapters::RemoveNightlifeContent(Self *self, void *) { self->RemoveNightlifeContent(); }
void __fastcall Adapters::RemoveOpenForBusinessContent(Self *self, void *) { self->RemoveOpenForBusinessContent(); }
void __fastcall Adapters::RemovePetsContent(Self *self, void *) { self->RemovePetsContent(); }
void __fastcall Adapters::RemoveSeasonsContent(Self *self, void *) { self->RemoveSeasonsContent(); }
void __fastcall Adapters::RemoveBonVoyageContent(Self *self, void *) { self->RemoveBonVoyageContent(); }
void __fastcall Adapters::RemoveFreeTimeContent(Self *self, void *) { self->RemoveFreeTimeContent(); }
void __fastcall Adapters::RemoveApartmentLifeContent(Self *self, void *) { self->RemoveApartmentLifeContent(); }
void __fastcall Adapters::RemoveAttachedNeighborhoods(Self *self, void *, uint32_t kind, int32_t category)
{
    self->RemoveAttachedNeighborhoods(kind, category);
}
void __fastcall Adapters::ReplaceHomelessFamilyField0C(Self *self, void *, uint32_t from, uint32_t to)
{
    self->ReplaceHomelessFamilyField0C(from, to);
}
void __fastcall Adapters::DeleteBusinessRecords(Self *self, void *, cITSNeighborhoodInfo *info)
{
    self->DeleteBusinessRecords(info);
}
