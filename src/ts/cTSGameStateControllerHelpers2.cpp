// cTSGameStateController: more of the steps its DoMessage (0xc31a9e) runs: the way to a lot, the lots a family owns, and
// the import that adds the families, characters and lots of one neighbourhood to another.
#include "ts/cTSGameStateController.h"
#include "ts/cTSGameStateControllerParts.h"

#include "cas/cTSCASSystem.h"
#include "game/vtable.h" // As: views what the globals give as the hand-written interfaces
#include "gz/PadSlots.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZPersistResourceManager.h"
#include "ifaces/cITSDataImporterExporter.h"
#include "ifaces/cITSGroupedPackage.h"
#include "rz/DirectoryScan.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "sg/SgSystemService.h"
#include "sg/cITSSGSystem.h"
#include "ts/ObjectSaveTypeTable.h" // GUIDTranslation
#include "ts/TSNeighborhoodPaths.h"
#include "ts/cEdithObjectDefinition.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSInventory.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSNeighborhoodDataImportExportContext.h"
#include "ts/cTSNeighborhoodGroupData.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSNeighborhoodManager.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectFolder.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSSaveGameInfo.h"
#include "ts/cTSStringSet.h"
#include "ui/cTSUIServiceManager.h"

#include <cstdio>
#include <list>
#include <memory>
#include <new>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace gsc;

namespace {

constexpr uint32_t kLotApartmentsChanged = 0x20;  // cITSBaseLotInfo::MarkChanged

constexpr int16_t kQueryHomeLot = 6;           // cITSNeighborManager::QueryNeighbor
constexpr int32_t kAttributeUnlinked = 0xa5;
constexpr int32_t kAttributeYoungAdult = 0xaf;

constexpr int32_t kTowniesPerCollege = 50;

constexpr uint32_t kFamilyType = 0x46414d49;     // 'FAMI'
constexpr uint32_t kFamilyIid = 0x7ab5bcbb;
constexpr uint32_t kDefinitionType = 0x4f424a44; // 'OBJD'
constexpr uint32_t kDefinitionIid = 0x3b4b7a05;
constexpr uint32_t kCatalogTextsType = 0x43545353; // 'CTSS'
constexpr uint32_t kStringSetClass = 0xdb4cb0f9;
constexpr uint32_t kStringSetIid = 0xfb4cb0de;
constexpr uint32_t kSaveGameInfoClass = 0xcdcbe0e3;
constexpr uint32_t kSaveGameInfoIid = 0xcdcbe0dd;
constexpr uint32_t kSaveGameInfoInstance = 1;
constexpr uint32_t kObjectFileRefClass = 0x0b54e37d;
constexpr uint32_t kObjectFileRefIid = 0xeb54e473;
constexpr uint32_t kImportContextClass = 0x6e9c59cf; // also its resource type
constexpr uint32_t kImportContextIid = 0x4e9c59c7;
constexpr uint32_t kImportContextInstance = 2;
constexpr uint32_t kDataContainerIid = 0x8db5bf48;
constexpr uint32_t kImporterClass = 0x4db5c310;
constexpr uint32_t kImporterIid = 0x6db5bf23;
constexpr uint32_t kGroupedPackageIid = 0x3b2271bb;
constexpr uint32_t kSignatureRecordType = 0x45585069;
constexpr uint32_t kSignatureRecordInstance = 2;

constexpr uint32_t kGuidField = 0xca;             // the fields of a character's definition
constexpr uint32_t kCatalogTextsField = 0x29;
constexpr uint32_t kUniversityToken = 0x0ecb23e7; // the inventory token of a player who has a college
constexpr int32_t kLanguageCount = 44;

constexpr uint32_t kDriveAndDirectory = 3; // cRZFileName::Assemble

constexpr uint32_t kFlagReloadLot = 0x2; // of GoToLot's flags: also when it is the current lot

using KeyList = std::vector<cGZPersistResourceKey, GZServiceAllocator<cGZPersistResourceKey>>;
using SegmentList = cTSGameStateController::SegmentList;
using NeighborRef = cRZAutoRefCount<cITSNeighbor>;
using StringSetRef = cRZAutoRefCount<cITSStringSet>;

// ---- Views of what the interfaces' headers declare as words. Only the slots called here are declared. ----

// cITSNeighborhoodGroupData, with the lots its walk gives.
class cITSNeighborhoodGroupLotsView : public padslots::PadAfter<cIGZUnknown, 16> {
public:
    virtual cITSLotInfo *FirstLot() = 0; // slot 19
    virtual cITSLotInfo *NextLot() = 0;  // slot 20
};

// ---- Services ----

nTSCASCore::cITSCASSystem *CASSystem()
{
    return CachedService<nTSCASCore::cITSCASSystem, ts2_rva_10cc8ec, 0x4cf22ab5, 0x2cf22a9b>();
}

// The persist system declares the lists it takes by their address only.
void *const *ListAddress(const ServiceRefVector &segments)
{
    const void *const address = &segments;
    return static_cast<void *const *>(address);
}

// ---- Small steps ----

int16_t FamilyIdOf(cITSNeighbor *neighbor) { return static_cast<int16_t>(neighbor->GetAttribute(kFamilyAttribute)); }

bool IsCasName(const cIGZString &name)
{
    return name.IsEqual("CAS!", uint32_t(-1), false) || name.IsEqual("YACAS!", uint32_t(-1), false);
}

// The family gets what the lot is worth.
void PayLotValue(cITSFamily *family, cITSNeighborhood *neighborhood, int32_t lotNumber)
{
    int32_t value = 0;
    uint8_t flagA = 0;
    uint8_t flagB = 0;
    if (!neighborhood->GetLotValue(lotNumber, &value, &flagA, &flagB, 1)) return;
    const int32_t funds = family->GetFunds() + value;
    family->SetFunds(funds);
    family->SetField70(funds);
}

// `count` new GUIDs.
std::unique_ptr<uint32_t[]> NewGuids(uint32_t count)
{
    std::unique_ptr<uint32_t[]> guids(new uint32_t[count]);
    GZCOM()->CreateGuids(guids.get(), count);
    return guids;
}

// Makes the lot of an apartment in the house `lot`, in place of one it may have already. `name` becomes its name.
void MakeApartment(cITSNeighborhood *neighborhood, cITSLotInfo *lot, int32_t number, cRZString *name, void **out)
{
    cRZString apartmentName;
    apartmentName.Sprintf("%s %d", BaseLot(lot)->GetName()->ToChar(), number);
    if (auto *const old = As<cITSLotInfo>(neighborhood->FindLotByName(&apartmentName)))
        neighborhood->RemoveLot(old->GetLotNumber());
    lot->CreateNewLotInfo(out, &apartmentName);
    auto *const apartment = static_cast<cITSLotInfo *>(*out);
    BaseLot(apartment)->SetLotType(kApartmentLotType);
    lot->AddConnection(apartment->GetLotNumber(), number);
    apartment->SetLotId(lot->GetLotNumber());
    BaseLot(lot)->MarkChanged(kLotApartmentsChanged);
    name->Copy(apartmentName);
}

// `folder` + `name`, with forward slashes.
cRZString Subfolder(const cRZString &folder, const char *name)
{
    cRZString path(folder.mString + name);
    cRZFileName::NormaliseSeparators(&path, '/');
    return path;
}

} // namespace

// ---- Helpers that DoMessage calls ----

bool __cdecl cTSGameStateController::HasMessageParts(cIGZMessage2Standard *message, uint32_t parts)
{
    if ((parts & kPartData1) && !message->HasData1()) return false;
    if ((parts & kPartData2) && !message->HasData2()) return false;
    if ((parts & kPartData3) && !message->HasData3()) return false;
    if ((parts & kPartData4) && !message->HasData4()) return false;
    if ((parts & kPartString) && !message->HasString()) return false;
    if ((parts & kPartIGZUnknown) && !message->HasIGZUnknown()) return false;
    if ((parts & kPartExtra) && !message->HasExtra()) return false;
    return true;
}

void cTSGameStateController::EnterNeighborhoodChooser(bool skippedTemplates)
{
    mModeId = kModeEnteringChooser;
    SendNotification(kNotifyEnteringChooser, skippedTemplates, false);
    mModeId = kModeNeighborhoodChooser;
}

// ---- The way to a lot ----

void cTSGameStateController::GoToLot(uint32_t flags, const cIGZString *name, int32_t apartment,
                                     cITSNeighborhoodInfo *info)
{
    mRequestMode = GetModeId();
    mDestinationLotInfo = mDefaultLotInfo;
    if (!name) {
        RestoreMode();
        return;
    }
    cITSGlobals *const globals = TSGlobals();
    mRequestedApartment = apartment;
    mResetNeighborhoodAllowCount = 1;
    mPendingSaveTransitionCount = 1;
    if (!info) info = GetNeighborhoodInfo();

    // "neighbourhood;lot", or the lot alone.
    cRZString neighborhoodName;
    cRZString lotName(*name);
    NextToken(&lotName, ';', &neighborhoodName);
    if (lotName.Strlen() == 0) {
        lotName = *name;
        if (info == GetNeighborhoodInfo() && !IsCasName(lotName)) {
            cITSNeighborhood *const neighborhood = TSGlobals()->GetNeighborhood();
            auto *const lot = neighborhood ? As<cITSLotInfo>(neighborhood->FindLotByName(&lotName)) : nullptr;
            if (lot) {
                mDestinationLotInfo = lot;
                lotName = *BaseName(lot);
            }
        }
    } else if (auto *const neighborhoods = As<cITSNeighborhoodManager>(globals->GetNeighborhoodManager())) {
        info = static_cast<cITSNeighborhoodInfo *>(neighborhoods->GetByName(neighborhoodName.ToChar()));
    } else {
        lotName = *name;
    }

    mLotTransition.mUnidentified01 = false;
    ChooseLot(&lotName, info);
    if (!LeaveForLot(flags, &lotName, info)) RestoreMode();
}

// Finds the lot in the loaded neighbourhood. For an apartment, a lot of its own is made and `lotName` becomes its name.
void cTSGameStateController::ChooseLot(cRZString *lotName, cITSNeighborhoodInfo *info)
{
    cITSGlobals *const globals = TSGlobals();
    if (!globals->GetNeighborhood() || !globals->GetUnidentified34() || !globals->GetFamilyManager() ||
        !globals->GetNeighborManager())
        return;

    auto *const groupData = static_cast<cITSNeighborhoodGroupData *>(globals->GetUnidentified34());
    cITSLotInfo *lot = nullptr;
    if (lotName->StartsWith("*", 1, true)) {
        int number = 0;
        if (std::sscanf(lotName->ToChar() + 1, "%d", &number) == 1)
            lot = static_cast<cITSLotInfo *>(groupData->QueryByKey(number));
    } else {
        lot = As<cITSLotInfo>(globals->GetNeighborhood()->FindLotByName(lotName));
    }
    if (!lot) return;

    auto *const neighbors = As<cITSNeighborManager>(globals->GetNeighborManager());
    auto *const families = As<cITSFamilyManager>(globals->GetFamilyManager());
    cRZAutoRefCount<cITSLotInfo> apartment;
    if (lot->GetLotType() == kApartmentHouseLotType && mRequestedApartment > 0) {
        MakeApartment(globals->GetNeighborhood(), lot, mRequestedApartment, lotName, apartment.AsPPVoid());
        lot = apartment.Get();
    }
    PrepareTransition(lot, info, groupData, families, neighbors);
    mDestinationLotInfo = lot;
}

// The family that comes along: the one staying on the lot, or the one of the Sim who owns it.
void cTSGameStateController::PrepareTransition(cITSLotInfo *lot, cITSNeighborhoodInfo *info,
                                               cITSNeighborhoodGroupData *groupData, cITSFamilyManager *families,
                                               cITSNeighborManager *neighbors)
{
    const int32_t owner = lot->GetUnidentified4C();
    const bool hasOwner =
        owner > 0 && (lot->GetLotType() == kCommunityLotType || lot->GetLotType() == kResidentialLotType);
    // UNKNOWN: why the active family's own stay decides about the hotel (0xc3b20a).
    bool hotelWithGuests = false;
    if (lot->GetLotType() == kHotelLotType) {
        if (GetActiveFamily()) hotelWithGuests = As<cITSFamily>(GetActiveFamily())->GetVacationLot() == 0;
        else hotelWithGuests = families->FindFamilyByBusinessLot(lot->GetLotNumber()) != nullptr;
    }
    if (!hasOwner && !hotelWithGuests) return;

    if (BaseLot(lot)->HasFlags(kUnidentifiedLotFlag40)) {
        auto *const neighbor = static_cast<cITSNeighbor *>(neighbors->GetNeighbor(owner, 1));
        if (hotelWithGuests) BeginTransitionFrom(families->FindFamilyByBusinessLot(lot->GetLotNumber()), groupData);
        else if (neighbor) BeginTransitionFrom(families->GetFamily(FamilyIdOf(neighbor)), groupData);
        return;
    }
    const int32_t ownersHome =
        static_cast<int16_t>(neighbors->QueryNeighbor(static_cast<int16_t>(owner), kQueryHomeLot, nullptr));
    if (hotelWithGuests || (lot->GetLotType() == kResidentialLotType && info && info->IsKind567()))
        BeginTransitionFrom(families->FindFamilyByBusinessLot(lot->GetLotNumber()), groupData);
    if (ownersHome == mLotTransition.mLotNumber) mLotTransition.mUnidentified01 = true;
}

// Notes where the family (null: none) comes from.
void cTSGameStateController::BeginTransitionFrom(cITSFamily *family, cITSNeighborhoodGroupData *groupData)
{
    if (!family) return;
    auto *const neighborhood = static_cast<cITSNeighborhood *>(groupData->GetByKey(family->GetHomeLot()));
    // DEVIATION(ub-fix): <0xc3b324, 0xc3b3b5> for a family without a home the original calls through null here.
    if (!neighborhood) return;
    mLotTransition.mActive = true;
    mLotTransition.mUnidentified01 = true;
    mLotTransition.mLotNumber = family->GetHomeLot();
    mLotTransition.mUnidentified04 = static_cast<cITSNeighborhoodInfo *>(neighborhood->GetOwner())->GetNumber();
}

// Posts what takes the game from its present mode to the lot. False when the lot can't be reached from there.
bool cTSGameStateController::LeaveForLot(uint32_t flags, cRZString *lotName, cITSNeighborhoodInfo *info)
{
    const uint32_t mode = GetModeId();
    const bool hasNeighborhood = info && info != mDefaultNeighborhoodInfo.Get();
    switch (mode) {
    case kModeNeighborhood:
    case kModeNeighborhoodInLotTransition: {
        if (!hasNeighborhood) return false;
        const MessageRef saved = NewMessage(kMsgSavedForLot);
        saved->SetData1(flags);
        saved->SetData3(mRequestedApartment);
        saved->SetData4(mode == kModeNeighborhoodInLotTransition);
        saved->SetIGZUnknown(info);
        saved->SetString(new cRZString(*lotName));
        uint32_t notifyType = IsCasName(*lotName) ? kNotifyToCas : kNotifyToLot;
        if (info != mNeighborhoodInfo.Get()) {
            mDestinationNeighborhoodInfo = info;
            notifyType = kNotifyToNeighborhood;
        }
        PostSaveNeighborhood(1, saved.Get(), notifyType);
        return true;
    }
    case kModeStartup: {
        cRZString name;
        NextToken(lotName, ';', &name);
        cRZString start;
        ChooseStartingNeighborhood(&name, &start, &flags);
        start += ";";
        start.Append(*lotName);
        PostStart(flags, kMsgStartedForLot, &start);
        return true;
    }
    case kModeNeighborhoodChooser: {
        if (!hasNeighborhood) return false;
        mDestinationNeighborhoodInfo = info;
        SendNotification(kNotifyToNeighborhood, 0, false);
        const MessageRef loaded = NewMessage(kMsgNeighborhoodReloadedForLot);
        loaded->SetData1(flags);
        loaded->SetData3(mRequestedApartment);
        loaded->SetString(new cRZString(*lotName));
        const MessageRef load = NewMessage(kMsgLoadNeighborhood);
        load->SetData1(flags);
        load->SetData2(3);
        load->SetIGZUnknown(info);
        SetCompletion(load, loaded.Get());
        Post(load);
        return true;
    }
    case kModeLot:
        return LeaveLotForLot(flags, *lotName, info);
    default:
        return false;
    }
}

bool cTSGameStateController::LeaveLotForLot(uint32_t flags, const cRZString &lotName, cITSNeighborhoodInfo *info)
{
    if (GetNeighborhoodInfo() != info || info == mDefaultNeighborhoodInfo.Get()) {
        if (flags & kFlagSaveMask) flags |= 0x10000;
        const MessageRef lotLeft = NewMessage(kMsgLotLeftForLotElsewhere);
        lotLeft->SetData1(flags);
        lotLeft->SetData3(mRequestedApartment);
        lotLeft->SetData4(0);
        lotLeft->SetString(new cRZString(lotName));
        lotLeft->SetIGZUnknown(info);
        mDestinationNeighborhoodInfo = info;
        LeaveLot(flags, kNotifyToNeighborhood, lotLeft.Get());
        return true;
    }

    const bool reload = (flags & kFlagReloadLot) != 0;
    if (!reload && BaseName(CurrentLot())->CompareTo(lotName, false) == 0) return false;
    mLotBefore = mCurrentLot;
    const MessageRef lotLeft = NewMessage(reload ? kMsgLotLeftForSameLot : kMsgLotLeftForLot);
    if (reload) Send(NewMessage(0xbe));
    lotLeft->SetData1(flags);
    lotLeft->SetData3(mRequestedApartment);
    lotLeft->SetString(new cRZString(lotName));
    LeaveLot(flags, kNotifyToLot, lotLeft.Get());
    return true;
}

// ---- The lots a family owns ----

bool cTSGameStateController::RefundLotOwner(cITSFamilyManager *families, cITSNeighborManager *neighbors,
                                            cITSNeighborhood *neighborhood, cITSLotInfo *lot)
{
    if (!families || !neighbors || !neighborhood || !lot) return false;
    if (lot->GetLotType() != kCommunityLotType &&
        !(lot->GetLotType() == kResidentialLotType &&
          static_cast<cITSNeighborhoodInfo *>(neighborhood->GetOwner())->IsKind567()))
        return false;
    if (auto *const neighbor = static_cast<cITSNeighbor *>(neighbors->GetNeighbor(lot->GetUnidentified4C(), 1))) {
        if (cITSFamily *const family = families->GetFamily(FamilyIdOf(neighbor)))
            PayLotValue(family, neighborhood, lot->GetLotNumber());
    }
    return true;
}

void __cdecl cTSGameStateController::TakeLotFromFamily(cITSFamily *family, cITSLotInfo *lot,
                                                       cITSNeighborManager *neighbors, cITSNeighborhoodGroupData *lots,
                                                       bool refund)
{
    const int32_t owner = lot->GetUnidentified4C();
    if (owner == 0) return;
    auto *const neighbor = static_cast<cITSNeighbor *>(neighbors->GetNeighbor(owner, 1));
    if (!neighbor) return;
    const int32_t familyId = FamilyIdOf(neighbor);
    if (static_cast<int32_t>(family->GetFamilyId()) != familyId) return;

    if (refund) {
        const int32_t number = lot->GetLotNumber();
        PayLotValue(family, static_cast<cITSNeighborhood *>(lots->GetByKey(number)), number);
    }
    if (cITSBaseLotInfo *const base = BaseLot(lot)) base->ClearFlags(kUnidentifiedLotFlag40);
    lot->SetUnidentified4C(0);
    lots->MarkDirtyByKey(lot->GetLotNumber());
}

void __cdecl cTSGameStateController::TakeLotsFromFamily(cITSFamily *family, cITSNeighborManager *neighbors,
                                                        cITSNeighborhoodGroupData *lots, bool refund)
{
    auto *const walk = As<cITSNeighborhoodGroupLotsView>(lots);
    for (cITSLotInfo *lot = walk->FirstLot(); lot; lot = walk->NextLot())
        TakeLotFromFamily(family, lot, neighbors, lots, refund);
}

// ---- Importing a neighbourhood ----

struct cTSGameStateController::NeighborhoodImport {
    cITSGlobals *globals;
    cITSPersistSystem *persist;
    cITSObjectFolder *definitions;
    cITSNeighborManager *neighbors;
    cITSFamilyManager *families;
    cITSNeighborhood *neighborhood; // the one the contents are added to
    cITSNeighborhoodInfo *source;
    cITSNeighborhoodInfo *target;
    bool withLots;

    // Where the source is.
    cRZAutoRefCount<cIGZPersistDBSegment> segment{};
    cRZString folder{};
    uint32_t group = 0;
};

struct cTSGameStateController::ImportedLots {
    cRZString targetFolder;
    cRZString sourceFolder;
    uint32_t group = 0; // the target's
    std::list<StringSetRef> texts;
    std::list<cRZAutoRefCount<cITSLotInfo>> lots;
    OwnedRefVector segments; // the new lots' packages
};

bool cTSGameStateController::ImportNeighborhoodStep(cITSNeighborhoodInfo *source, cITSNeighborhoodInfo *target,
                                                    bool withLots, int32_t step)
{
    if (!source || !target) return true;

    cITSGlobals *const globals = TSGlobals();
    cITSPersistSystem *const persist = PersistSystem();
    NeighborhoodImport job{globals,
                           persist,
                           As<cITSObjectFolder>(globals->GetObjectDefTable()),
                           As<cITSNeighborManager>(globals->GetNeighborManager()),
                           As<cITSFamilyManager>(globals->GetFamilyManager()),
                           globals->GetNeighborhood(),
                           source,
                           target,
                           withLots};

    cIGZPersistResource *const resource = source->AsPersistResource();
    cIGZPersistResourceManager *const resources = ResourceManager(persist);
    resources->FindSegmentWithKey(resource->GetKey(), job.segment.AsOut());
    cRZString path;
    job.segment->GetPath(path);
    cRZFileName file(path);
    file.Assemble(kDriveAndDirectory);
    job.folder.Copy(file.mFull);
    cRZFileName::NormaliseSeparators(&job.folder, '/');
    job.group = source->AsPersistResource()->GetGroup();

    switch (step) {
    case kImportBegin: BeginImport(job); return false;
    case kImportFamilies: ImportFamilies(job); return false;
    case kImportCharacters: ImportCharacters(job); return false;
    case kImportLots:
        if (withLots) ImportLots(job);
        return false;
    case kImportFinish: FinishImport(job); return true;
    default: return false;
    }
}

// The new context gets the source's package and what holds data to import.
void cTSGameStateController::BeginImport(NeighborhoodImport &job)
{
    mImportContext.Assign(nullptr);
    mImportPackages.Clear();
    mNewCharacterGuids.clear();
    mImportPackages.PushBack(job.segment.Get());
    job.persist->FlushRollbackSegments(ListAddress(mImportPackages));

    cRZAutoRefCount<cITSNeighborhoodDataImportExportContext> context;
    GZCOM()->GetClassObject(kImportContextClass, kImportContextIid, context.AsPPVoid());
    context->SetHeld(job.segment.Get());
    context->SetContextGroup(job.group);
    mImportContext = context;

    int32_t targetNumber = job.target->GetNumber();
    mImportContext->SetPairKey(job.source->GetNumber(), targetNumber);
    if (job.withLots) {
        targetNumber = job.target->GetNumber();
        mImportContext->AddAux(job.source->GetNumber(), targetNumber);
    }

    cITSGlobals *const globals = job.globals;
    cRZAutoRefCount<cIGZUnknown> container;
    const auto add = [&](void *object) {
        if (static_cast<cIGZUnknown *>(object)->QueryInterface(kDataContainerIid, container.AsPPVoid()))
            mImportContext->AddObject(container.Get());
    };
    if (globals->GetNeighborhood()) add(globals->GetNeighborhood());
    if (globals->GetFamilyManager()) add(globals->GetFamilyManager());
    if (globals->GetNeighborManager()) add(globals->GetNeighborManager());
    if (globals->GetUnidentified84()) add(globals->GetUnidentified84());
    if (globals->GetNeighborGeneticDataTable()) add(globals->GetNeighborGeneticDataTable());
    if (globals->GetWantFearService()) add(globals->GetWantFearService());
    if (GetUIServiceManager()->GetService5()) add(GetUIServiceManager()->GetService5());
    if (GetUIServiceManager()->GetService3()) add(GetUIServiceManager()->GetService3());
}

namespace {

// The members of the townies' family that count for a college.
// Those are the young adults (person data 0xaf) that are still linked (0xa5, "Unlinked?" in the game's label table).
int32_t CountTownies(cITSFamilyManager *families, cITSNeighborManager *neighbors)
{
    cITSFamily *const townies = families->GetFamily(kTownieFamily);
    if (!townies) return 0;
    int32_t count = 0;
    const int32_t members = townies->CountMembers(kAllMembers);
    for (int32_t i = 0; i < members; ++i) {
        auto *const neighbor = static_cast<cITSNeighbor *>(neighbors->FindNeighborByKey(townies->GetMemberId(i)));
        if (neighbor && neighbor->GetAttribute(kAttributeYoungAdult) != 0 &&
            neighbor->GetAttribute(kAttributeUnlinked) == 0)
            ++count;
    }
    return count;
}

// Whether a neighbourhood of this kind gets the family. `sameNamed`: how many of its kind the player already has.
bool IsFamilyImported(uint32_t familyId, uint32_t kind, int32_t sameNamed, bool withLots, cITSFamilyManager *families,
                      cITSNeighborManager *neighbors)
{
    // DEVIATION(dead): <0xc38f04> for a family left out, the target's kind is asked for again and not used.
    switch (kind) {
    case kMainKind:
        return false;
    case kCollegeKind:
        switch (familyId) {
        case 0: return true;
        case kUnidentifiedFamily7ffc: return false;
        case kTownieFamily: return CountTownies(families, neighbors) < sameNamed * kTowniesPerCollege;
        case kDefaultFamily: return sameNamed == 1;
        default: return withLots;
        }
    case kDowntownKind:
    case kFirstVacationKind:
    case kFirstVacationKind + 1:
    case kLastVacationKind:
        return sameNamed == 1;
    default:
        return withLots;
    }
}

} // namespace

// The player's families get new ids; the game's own keep theirs.
void cTSGameStateController::ImportFamilies(NeighborhoodImport &job)
{
    auto *const families = As<cITSFamilyManager>(job.globals->GetFamilyManager());
    auto *const neighborhoods = As<cITSNeighborhoodManager>(job.globals->GetNeighborhoodManager());
    KeyList keys;
    job.persist->ListKeys(&keys, job.group, kFamilyType);
    const uint32_t kind = job.target->GetKind();
    const int32_t sameNamed = neighborhoods->CountNamed(job.target->GetFilePrefix()->ToChar(), kind, -1);
    if (keys.empty()) return;

    const std::unique_ptr<uint32_t[]> guids = NewGuids(static_cast<uint32_t>(keys.size()));
    for (size_t i = 0; i < keys.size(); ++i) {
        const cGZPersistResourceKey key = keys[i];
        const uint32_t id = key.instance;
        if (!IsFamilyImported(id, kind, sameNamed, job.withLots, families, job.neighbors)) continue;

        uint32_t newId = id;
        if (id != 0 && id <= kLastPlayableFamily) {
            cRZAutoRefCount<cITSFamily> family;
            families->CreateFamily(family.AsPPVoid(), 1);
            newId = family->GetFamilyId();
            cRZAutoRefCount<cITSFamily> original;
            job.persist->GetResource(&key.type, kFamilyIid, original.AsPPVoid(), 0, 0);
            if (original) {
                original->LoadTexts(key.instance, key.group);
                if (const uint32_t uniqueId = original->GetUniqueId(0)) {
                    family->SetUniqueId(guids[i]);
                    mImportContext->AddAux(uniqueId, family->GetUniqueId(1));
                }
            }
        } else {
            const cRZAutoRefCount<cITSFamily> existing(families->GetFamily(id));
            if (!existing) {
                cRZAutoRefCount<cITSFamily> created;
                families->CreateFamily(created.AsPPVoid(), id);
            }
        }
        mImportContext->AsFamilyContext()->AddFamilyId(id);
        mImportContext->AsFamilyContext()->SetMappedFamilyId(id, newId);
    }
}

namespace {

// Opens the packages in the folder's "Characters" and gives their groups.
std::set<uint32_t> OpenCharacterPackages(cITSPersistSystem *persist, const cRZString &folder)
{
    std::set<uint32_t> groups;
    const cRZString directory = Subfolder(folder, "Characters");
    DirectoryScan scan(&directory, false, false, false);
    const cRZString pattern("*.package");
    scan.SetPattern(&pattern, true);
    for (uint32_t i = 0; i < scan.mCount; ++i) {
        const dscan::Entry *const entry = scan.EntryAt(i);
        if (!(entry->mKind & dscan::kFile)) continue;
        cRZString path;
        entry->FullPath(&path);
        cRZFileName file(path);
        cRZString name(*file.GetNameSplit());
        const uint32_t group = persist->GetGroupIdForPath(&name);
        file.Assemble(kDriveAndDirectory);
        cRZAutoRefCount<cIGZPersistDBSegment> package;
        persist->OpenSegment(kPersistDBSegmentIid, package.AsPPVoid(), 2, &file.mFull, &name, 1, 1);
        if (package) groups.insert(group);
    }
    return groups;
}

// Loads the character's package and makes a neighbour with a new GUID from it. `existing` (may be null) is the
// character the game already has under the old GUID; it makes room for that long.
void MakeNeighbor(cITSObjectFolder *definitions, cITSNeighborManager *neighbors, cITSObjectSelector *existing,
                  uint32_t group, uint32_t newGuid, NeighborRef *neighbor)
{
    uint32_t existingGroup = 0;
    if (cITSObjectFileRef *const file = existing ? existing->GetSourceFileRef() : nullptr) {
        existingGroup = file->GetGroup();
        definitions->RemoveObject(existing);
    }
    FolderObjectSet loaded;
    cRZAutoRefCount<cITSObjectSelector> character;
    definitions->LoadGroupObjects(group, &loaded, false);
    if (!loaded.empty()) character = static_cast<cITSObjectSelector *>(*loaded.begin());
    if (character) {
        neighbors->CreateUserNeighbor(neighbor->AsPPVoid(), character->GetGUID(), 1, 0, newGuid);
        definitions->RemoveObject(character.Get());
    }
    if (existingGroup != 0) definitions->LoadGroupObjects(existingGroup, nullptr, false);
}

} // namespace

void cTSGameStateController::ImportCharacters(NeighborhoodImport &job)
{
    const cGZPersistResourceKey key{kNeighborManagerClass, job.group, 0, 0};
    cRZAutoRefCount<cITSNeighborManager> people; // the source's
    job.persist->GetResource(&key.type, kNeighborManagerIid, people.AsPPVoid(), 0, 0);
    // DEVIATION(ub-fix): <0xc38bf4> without the source's neighbours the original goes on and calls through null.
    if (!people) return;

    // Those whose family came along.
    people->Reload(job.group, 0);
    for (int16_t id = people->NextNeighborId(0, 1); id != 0; id = people->NextNeighborId(id, 1)) {
        auto *const neighbor = static_cast<cITSNeighbor *>(people->GetNeighbor(id, 1));
        if (!neighbor) continue;
        const int16_t familyId = FamilyIdOf(neighbor);
        uint32_t newFamilyId = 0;
        if (!mImportContext->AsFamilyContext()->GetMappedFamilyId(familyId, &newFamilyId)) continue;
        mImportContext->AsNeighborContext()->AddResolved(id);
        cITSNeighborDataImportExportContext *const context = mImportContext->AsNeighborContext();
        context->AddMapC(id, neighbor->GetPersonDataId());
    }

    const std::set<uint32_t> groups = OpenCharacterPackages(job.persist, job.folder);
    const std::unique_ptr<uint32_t[]> guids = NewGuids(static_cast<uint32_t>(groups.size()));
    const uint32_t *newGuid = guids.get();
    for (const uint32_t group : groups) ImportCharacterPackage(job, people.Get(), group, *newGuid++);

    ImportSharedCharacters(job, people.Get());
    people->Reset();
}

void cTSGameStateController::ImportCharacterPackage(NeighborhoodImport &job, cITSNeighborManager *people,
                                                    uint32_t group, uint32_t newGuid)
{
    KeyList keys;
    job.persist->ListKeys(&keys, group, kDefinitionType);
    cRZAutoRefCount<cITSObjectDefinition> definition;
    // DEVIATION(ub-fix): <0xc3850c> without a definition in the package the original asks for the resource of a null key.
    if (!keys.empty())
        job.persist->GetResource(&keys.front().type, kDefinitionIid, definition.AsPPVoid(), 0, 0);
    if (definition) {
        const uint32_t guid = definition->GetField(kGuidField);
        if (mImportContext->AsNeighborContext()->SetMapBForValue(guid, 0))
            ImportCharacter(job, people, group, guid, newGuid);
    }

    // The source's package is not needed any more.
    SegmentList segments;
    job.persist->GetSegmentsForGroup(group, &segments);
    for (const cRZAutoRefCount<cIGZPersistDBSegment> &segment : segments)
        ResourceManager(job.persist)->RemoveSegment(segment.Get());
}

void cTSGameStateController::ImportCharacter(NeighborhoodImport &job, cITSNeighborManager *people, uint32_t group,
                                             uint32_t guid, uint32_t newGuid)
{
    // All neighbourhoods share a "closed portal"; any other character is copied.
    auto *const existing = static_cast<cITSObjectSelector *>(job.definitions->FindObject(guid));
    const bool isCopy = !existing || !existing->IsClosedPortal();
    NeighborRef neighbor;
    if (isCopy) MakeNeighbor(job.definitions, job.neighbors, existing, group, newGuid, &neighbor);
    else neighbor = static_cast<cITSNeighbor *>(job.neighbors->FindNeighborByKey(guid));
    if (!neighbor) return;

    auto *const character = static_cast<cITSObjectSelector *>(neighbor->GetPersonData());
    const NeighborRef original(static_cast<cITSNeighbor *>(people->FindNeighborByKey(guid)));
    // DEVIATION(ub-fix): <0xc3869b> a character the source has no neighbour for makes the original call through null.
    if (!original) return;

    cITSNeighborDataImportExportContext *context = mImportContext->AsNeighborContext();
    const int16_t neighborId = neighbor->GetId();
    context->SetMapA(static_cast<int16_t>(original->GetId()), neighborId);
    context = mImportContext->AsNeighborContext();
    context->SetMapBForValue(guid, neighbor->GetPersonDataId());

    int32_t familyId = 0;
    if (isCopy) {
        familyId = FamilyIdOf(original.Get());
        neighbor->SetAttribute(kFamilyAttribute, 0);
        cRZAutoRefCount<cITSSaveGameInfo> saveInfo;
        GZCOM()->GetClassObject(kSaveGameInfoClass, kSaveGameInfoIid, saveInfo.AsPPVoid());
        if (saveInfo) {
            saveInfo->Fill();
            saveInfo->Save(character->GetGroup(), kSaveGameInfoInstance);
        }
    }
    mNewCharacterGuids[guid] = neighbor->GetPersonDataId();

    uint32_t newFamilyId = 0;
    if (familyId != 0 && mImportContext->AsFamilyContext()->GetMappedFamilyId(familyId, &newFamilyId)) {
        const cRZAutoRefCount<cITSFamily> family(job.families->GetFamily(newFamilyId));
        job.families->AddNeighborToFamily(neighbor.Get(), family.Get(), nullptr);
    }
    if (!isCopy) return;

    if (newFamilyId == kDefaultFamily || newFamilyId == kTownieFamily || newFamilyId == kUnidentifiedFamily7ffc)
        CASSystem()->FillNames(character, original.Get());
    SaveCharacter(job, character);
}

// Saves the new character's texts and name; its packages go to those the import commits.
void cTSGameStateController::SaveCharacter(NeighborhoodImport &job, cITSObjectSelector *character)
{
    const uint32_t instance = As<cITSObjectDefinition>(character->GetDefinition())->GetField(kCatalogTextsField) & 0xffff;
    const cGZPersistResourceKey key{kCatalogTextsType, character->GetSourceFileRef()->GetGroup(), instance, 0};
    StringSetRef texts;
    if (!job.persist->GetResource(&key.type, kStringSetIid, texts.AsPPVoid(), 0, 0)) {
        GZCOM()->GetClassObject(kStringSetClass, kStringSetIid, texts.AsPPVoid());
        texts->GetPersistResource()->SetKey(key);
    }
    texts->Commit();
    character->SetCatalogResource(nullptr);

    SegmentList segments;
    job.persist->GetSegmentsForGroup(character->GetGroup(), &segments);
    for (const cRZAutoRefCount<cIGZPersistDBSegment> &segment : segments) mImportPackages.PushBack(segment.Get());

    cRZString name;
    character->GetDisplayName(&name);
    name += " - ";
    cRZString catalogName;
    character->CopyCatalogName(&catalogName);
    name.Append(catalogName);
    character->SetNameText(name.ToChar());
    character->Save();
}

// The people whose character was not in a package of the source's: those all neighbourhoods share.
void cTSGameStateController::ImportSharedCharacters(NeighborhoodImport &job, cITSNeighborManager *people)
{
    ServiceWordVector ids;
    mImportContext->AsNeighborContext()->CopyAll(&ids);
    for (const uint32_t id : ids) {
        NeighborRef neighbor(static_cast<cITSNeighbor *>(people->GetNeighbor(id, 1)));
        if (!neighbor) continue;
        uint32_t newId = 0;
        if (mImportContext->AsNeighborContext()->GetMapA(id, &newId)) continue;
        const uint32_t guid = neighbor->GetPersonDataId();
        auto *const character = static_cast<cITSObjectSelector *>(job.definitions->FindObject(guid));
        // DEVIATION(dead): <0xc38bcd, 0xc38bd8> for any other character the source is asked for its GUID again.
        if (!character || !character->IsClosedPortal()) continue;
        neighbor = static_cast<cITSNeighbor *>(job.neighbors->FindNeighborByKey(guid));
        if (!neighbor) continue;
        cITSNeighborDataImportExportContext *const context = mImportContext->AsNeighborContext();
        context->SetMapA(id, static_cast<int16_t>(neighbor->GetId()));
    }
}

void cTSGameStateController::ImportLots(NeighborhoodImport &job)
{
    ImportedLots imported;
    BuildNeighborhoodLotsPath(job.target->GetFilePrefix(), &imported.targetFolder, true, -1);
    imported.sourceFolder.Copy(Subfolder(job.folder, "Lots"));
    imported.group = job.target->AsPersistResource()->GetGroup();

    KeyList keys;
    job.persist->ListKeys(&keys, imported.group, kLotInfoClass);
    for (const cGZPersistResourceKey &key : keys) {
        cRZAutoRefCount<cITSLotInfo> lot;
        if (job.persist->GetResource(&key.type, kLotInfoIid, lot.AsPPVoid(), 0, 0)) ImportLot(job, imported, lot.Get());
    }

    for (const StringSetRef &texts : imported.texts) texts->Commit();
    for (const cRZAutoRefCount<cITSLotInfo> &lot : imported.lots)
        job.persist->SaveResource(lot->AsPersistResource(), nullptr);
    // Each package gets a copy of the context.
    for (uint32_t i = 0; i < imported.segments.Size(); ++i) {
        auto *const segment = static_cast<cIGZPersistDBSegment *>(imported.segments.mFirst[i]);
        cRZAutoRefCount<ifaces::cITSGroupedPackage> package;
        if (!segment->QueryInterface(kGroupedPackageIid, package.AsPPVoid())) continue;
        const cGZPersistResourceKey key{kImportContextClass, package->GetGroup(), kImportContextInstance, 0};
        mImportContext->AsPersistResource()->SetKey(key);
        job.persist->SaveResource(mImportContext->AsPersistResource(), segment);
    }
    job.neighborhood->LoadLots();
    if (auto *const groupData = static_cast<cITSNeighborhoodGroupData *>(job.neighborhood->GetSecondOwner()))
        groupData->Reset();
}

namespace {

// A copy of the lot's texts, in every language, to be saved under another instance.
StringSetRef CopyLotTexts(cITSStringSet *texts, uint32_t instance)
{
    StringSetRef copy;
    GZCOM()->GetClassObject(kStringSetClass, kStringSetIid, copy.AsPPVoid());
    cIGZPersistResource *const from = texts->GetPersistResource();
    cIGZPersistResource *const to = copy->GetPersistResource();
    to->SetKey(from->GetKey());
    copy->GetPersistResource()->SetInstance(instance);
    const uint32_t count = texts->GetStringCount(0);
    for (int32_t language = 0; language < kLanguageCount; ++language) {
        for (uint32_t index = 1; index <= count; ++index) {
            cRZString text;
            texts->GetStringInto(&text, index, language);
            copy->SetString(&text, index, language);
        }
    }
    return copy;
}

void AddPair(GUIDTranslation *translation, uint32_t from, uint32_t to)
{
    translation->mPairs.push_back(GUIDPair{from, to, 0});
}

} // namespace

// Gives the lot a number of its own in the target and copies its package and texts.
void cTSGameStateController::ImportLot(NeighborhoodImport &job, ImportedLots &imported, cITSLotInfo *lot)
{
    cITSPersistSystem *const persist = job.persist;
    const uint32_t number = lot->GetLotNumber();
    const uint32_t newNumber = job.neighborhood->NextFreeLotNumber();
    mImportContext->AddNeighborhoodId(number);
    mImportContext->SetMappedNeighborhoodId(number, newNumber);
    lot->LoadNamesFromResource(number, imported.group);

    StringSetRef texts;
    if (lot->QueryLotResource(number, imported.group, kStringSetIid, texts.AsPPVoid())) {
        const uint32_t instance = (texts->GetPersistResource()->GetInstance() & ~number) | newNumber;
        const StringSetRef newTexts = CopyLotTexts(texts.Get(), instance);
        imported.texts.push_back(newTexts);
        const cGZPersistResourceKey key = texts->GetPersistResource()->GetKey();
        persist->DeleteResource(&key);
    }

    cRZString newName;
    cRZString oldName;
    job.neighborhood->FormatNumberOf(&oldName, lot, job.source);
    lot->SetLotNumber(newNumber);
    job.neighborhood->FormatNumberOf(&newName, lot, job.target);
    const cRZString from(imported.sourceFolder.mString + oldName.mString + kPackageExtension);
    const cRZString to(imported.targetFolder.mString + newName.mString + kPackageExtension);
    cRZFile::CopyPath(from, to, 1);

    const uint32_t group = persist->GetGroupIdForPath(&newName);
    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    persist->OpenSegmentFromValues(kPersistDBSegmentIid, segment.AsPPVoid(), 1, imported.targetFolder.ToChar(),
                                   newName.ToChar(), 1, 1);
    persist->ReopenSegment(segment.Get());
    mImportPackages.PushBack(segment.Get());
    OwnedRefVector opened;
    opened.PushBack(segment.Get());
    persist->FlushRollbackSegments(ListAddress(opened));
    imported.segments.PushBack(segment.Get());

    // The characters' new GUIDs go to the translation table of the lot's package.
    cRZAutoRefCount<GUIDTranslation> translation;
    *translation.AsPPVoid() = NewGuidTranslation();
    cRZAutoRefCount<cITSObjectFileRef> file;
    GZCOM()->GetClassObject(kObjectFileRefClass, kObjectFileRefIid, file.AsPPVoid());
    file->Open(group, 0);
    translation->ReadFrom(file.Get());
    for (const auto &[guid, newGuid] : mNewCharacterGuids)
        AddPair(translation.Get(), static_cast<uint32_t>(guid), newGuid);
    translation->WriteTo(file.Get());

    // The mark of an imported lot, of type 'EXPi' (0xc37e70 makes the key): cTSLoadLotController looks for it when the lot is
    // loaded (mHasLotEditorRecords) and then has the object table refresh the lot's objects.
    const cGZPersistResourceKey signatureKey{kSignatureRecordType, group, kSignatureRecordInstance, 0};
    cRZAutoRefCount<cIGZPersistDBRecord> signature;
    segment->OpenRecord(signatureKey, signature.AsOut(), 2);
    if (!signature) segment->CreateNewRecord(signatureKey, signature.AsOut());
    if (signature) {
        signature->WriteBytes("sig", 3);
        signature->Close();
    }

    cGZPersistResourceKey key = lot->AsPersistResource()->GetKey();
    persist->DeleteResource(&key);
    key.instance = lot->GetLotNumber();
    lot->AsPersistResource()->SetKey(key);
    imported.lots.emplace_back(lot);
    segment->Flush();
}

void cTSGameStateController::FinishImport(NeighborhoodImport &job)
{
    cRZAutoRefCount<cIGZUnknown> importer;
    GZCOM()->GetClassObject(kImporterClass, kImporterIid, importer.AsPPVoid());
    As<ifaces::cITSDataImporterExporter>(importer.Get())
        ->Import(As<ifaces::cITSDataImportExportContext>(mImportContext.Get()));

    if (job.target->GetKind() == kCollegeKind) {
        auto *const owner = static_cast<cITSNeighborhood *>(job.neighborhood->GetDelegate());
        auto *const inventory = owner ? static_cast<cITSInventory *>(owner->GetStateHelperOrDelegated()) : nullptr;
        if (inventory && inventory->FindToken(kUniversityToken, 0, 0, 0xffff, false, 0) == inventory->TokensEnd())
            inventory->CreateToken(kUniversityToken, 0, 0);
    }
    if (job.withLots) {
        cIGZPersistResource *const resource = job.target->AsPersistResource();
        auto *const scenes = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService());
        scenes->LoadEntry(resource->GetGroup(), "neighborhood");
    }

    job.persist->CommitSegmentsWithBackup(ListAddress(mImportPackages), 1);
    cIGZPersistResource *const context = mImportContext->AsPersistResource();
    cIGZPersistResourceManager *const resources = ResourceManager(job.persist);
    resources->ForgetResource(context->GetKey());
    mImportContext.Assign(nullptr);
    mImportPackages.Clear();
    mNewCharacterGuids.clear();
}

// ---- Adapters ----

void __fastcall cTSGameStateControllerAdapters::EnterNeighborhoodChooser(cTSGameStateController *self, void *,
                                                                         bool notifyFlag)
{
    self->EnterNeighborhoodChooser(notifyFlag);
}

void __fastcall cTSGameStateControllerAdapters::GoToLot(cTSGameStateController *self, void *, uint32_t flags,
                                                        const cIGZString *name, int32_t apartment,
                                                        cITSNeighborhoodInfo *info)
{
    self->GoToLot(flags, name, apartment, info);
}

bool __fastcall cTSGameStateControllerAdapters::RefundLotOwner(cTSGameStateController *self, void *,
                                                               cITSFamilyManager *families,
                                                               cITSNeighborManager *neighbors,
                                                               cITSNeighborhood *neighborhood, cITSLotInfo *lot)
{
    return self->RefundLotOwner(families, neighbors, neighborhood, lot);
}

bool __fastcall cTSGameStateControllerAdapters::ImportNeighborhoodStep(cTSGameStateController *self, void *,
                                                                       cITSNeighborhoodInfo *source,
                                                                       cITSNeighborhoodInfo *target, bool withLots,
                                                                       int32_t step)
{
    return self->ImportNeighborhoodStep(source, target, withLots, step);
}

void __fastcall cTSGameStateControllerAdapters::AddGuidPair(GUIDTranslation *translation, void *, uint32_t from,
                                                            uint32_t to)
{
    AddPair(translation, from, to);
}

cRZAutoRefCount<cIGZUnknown> *__fastcall cTSGameStateControllerAdapters::ConstructRef(void *memory, void *,
                                                                                      cIGZUnknown *object)
{
    return ::new (memory) cRZAutoRefCount<cIGZUnknown>(object);
}

void **__fastcall cTSGameStateControllerAdapters::RefAsPPVoid(cRZAutoRefCount<cIGZUnknown> *self, void *)
{
    return self->AsPPVoid();
}
