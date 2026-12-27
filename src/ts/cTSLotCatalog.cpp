#include "ts/cTSLotCatalog.h"

#include "app/AppInit.h"
#include "app/SpecialFolders.h"
#include "game/game.h"
#include "ifaces/cITSCatalogResource.h"
#include "ifaces/cITSFamilyDataImportExportContext.h"
#include "ifaces/cITSGroupedPackage.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ts/ObjectSaveTypeTable.h"
#include "ts/cTSNeighbor.h"
#include "gz/cGZMessageServer2.h"
#include "rz/RZMessageServer.h"
#include "rz/DirectoryScan.h"
#include "rz/ServiceGetters.h"
#include "rz/StringKeyParser.h"
#include "rz/PathFileOps.h"
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZPersistBufferResource.h"
#include "gz/cIGZPersistResourceFactory.h"
#include "gz/cIGZPersistResourceManager.h"
#include "ifaces/cIGZOStream.h"
#include "ifaces/cIGZPersistDBRecord.h"
#include "ifaces/cIGZPersistDBSegment.h"
#include "ifaces/cIGZPersistResource.h"
#include "ifaces/cITSDataImportExportContext.h"
#include "ifaces/cITSInventory.h"
#include "ifaces/cITSInventoryToken.h"
#include "ifaces/cITSPersistDBSegmentWithRollback.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSLotInfo.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSNeighborhood.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSSaveGameInfo.h"
#include "ifaces/cITSPersistDBRecord.h"
#include "ifaces/cITSPersistGroupIDTranslation.h"
#include "rz/cRZVariant.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSPersistDBSegmentInfo.h"
#include "ts/cTSAppCommonImpl.h"
#include "ts/cTSFamilyManager.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZPersistBufferResource.h"
#include "ifaces/cIGZPersistResourceManager.h"
#include "ifaces/cITSDataImporterExporter.h"
#include "ifaces/cITSNeighborDataImportExportContext.h"
#include "ts/cTSObjectFileRef.h"
#include "ifaces/cITSPersistSystem.h"
#include "ifaces/cITSStringSet.h"
#include "ifaces/cITSUIThumbnailService.h"
#include "ifaces/cTSSimulator.h"
#include "rz/GameAllocator.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "ui/cTSUIServiceManager.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <list>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace {

constexpr uint32_t kLotsFolderOption = 0x8c5aedd5; // the application option holding the folder of the lot packages
constexpr const char *kPackagePrefix = "cx_";      // the game's constant string 0x10134e4
constexpr const char *kPackageExtension = ".package";
constexpr const char *kPackageNameFormat = "%s%08d";
// The application option listing the folders of the permanent lot packages.
constexpr uint32_t kPermanentLotsFoldersOption = 0xac4f3639;
constexpr const char *kPackagePattern = "*.package";
constexpr const char *kPermanentPackagePattern = "*_Permanent.package";
constexpr size_t kNumberedNameLength = 11; // the prefix and eight digits
constexpr const char *kCharacterNameFormat = "%sCharacter_%s_%08x";
constexpr const char *kCharacterPrefixFormat = "%sCharacter_%s_";
constexpr size_t kCharacterHexLength = 8;
constexpr uint32_t kSegmentInfoClass = 0x51509ded, kSegmentInfoIid = 0x51509de7;
constexpr uint32_t kImportedFileAttributes = 3; // passed to 0x1c3505 (file attribute setter) with flag 1
constexpr uint16_t kRankFirst = 0, kRankLast = 0xffff;
constexpr uint32_t kReleaseFlag = 1; // ReleaseSegmentsForFile's second argument, as 0x4c71f0 passes it

// The objects and resources a catalogue entry is built from (AddEntry, 0x4c46b0).
constexpr uint32_t kObjectFileRefClass = 0x0b54e37d, kObjectFileRefIid = 0xeb54e473;
constexpr uint32_t kLotRecordType = 0x6c589723;  // the lot record: also the class id of cTSBaseLotInfo
constexpr uint32_t kBaseLotInfoIid = 0x6c58971c; // cITSBaseLotInfo
constexpr uint32_t kRecordStreamIid = 0x051b11bd; // the record opened as an input stream
constexpr uint32_t kStringSetType = 0x53545223, kStringSetIid = 0xfb4cb0de;
constexpr uint32_t kLotTextsInstance = 0x0a46; // the lot's name (string 1) and description (string 2)
constexpr uint32_t kNameString = 1, kDescriptionString = 2;
constexpr int32_t kAnyLanguage = -1;
constexpr uint32_t kFamilyType = 0x46414d49, kFamilyIid = 0x7ab5bcbb; // 'FAMI', cITSFamily
constexpr uint32_t kPictureType = 0x856ddbac, kLotPictureInstance = 0x6cd85218;
constexpr uint32_t kBufferResourceIid = 0x06f1568e, kImageIid = 0x20732180;
constexpr uint32_t kSimulatorClass = 0x53494d49, kSimulatorIid = 0x7a3e555d;
constexpr uint32_t kSimulatorRecordInstance = 1;
// The segment a package is opened as (AddLotPackage, DeleteLotData) and its flags as both pass them.
constexpr uint32_t kSegmentIid = 0x3b2271bb;
constexpr uint32_t kSegmentMode = 1, kSegmentCreate = 1, kSegmentShare = 1;
// The import/export record of the family a lot package carries (DeleteLotData, 0x4c73b0).
constexpr uint32_t kImporterClass = 0x4db5c310, kImporterIid = 0x6db5bf23; // cTSDataImporterExporter
constexpr uint32_t kNeighborContextClass = 0x2db5c0f4, kNeighborContextIid = 0x0db5c0c2;
constexpr uint32_t kNoSourceKey = 0xffffffff;
constexpr uint32_t kAllMembers = 3; // CountMembers' flags: every member of the family

using KeyList = std::vector<cGZPersistResourceKey, GZServiceAllocator<cGZPersistResourceKey>>;
using SegmentList = std::vector<cRZAutoRefCount<cIGZUnknown>, GZServiceAllocator<cRZAutoRefCount<cIGZUnknown>>>;
using IdList = std::vector<uint32_t, GZServiceAllocator<uint32_t>>;

ifaces::cITSPersistSystem *PersistSystem()
{
    return CachedService<ifaces::cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
}

// The persist system's GetResource slot is typed with the 16-byte key every caller shares (`Key16`, 27 files); it is
// the same four words as cGZPersistResourceKey. One conversion here until that slot fact is retyped.
const Key16 *AsKey16(const cGZPersistResourceKey *key) { return reinterpret_cast<const Key16 *>(key); }

// The catalogue's order (the predicate inlined into the std::sort of 0x4c7e80): by the entry's half-word, 0 first,
// 0xffff last and the others from high to low; equal half-words by the index, high to low.
struct EntryOrder {
    bool operator()(const cRZAutoRefCount<cITSLotCatalogEntry> &a,
                    const cRZAutoRefCount<cITSLotCatalogEntry> &b) const
    {
        const uint16_t rankB = b->GetSortRank();
        const uint16_t rankA = a->GetSortRank();
        if (rankA == rankB) {
            const uint32_t indexA = static_cast<uint32_t>(a->GetIndex());
            const uint32_t indexB = static_cast<uint32_t>(b->GetIndex());
            return indexB < indexA;
        }
        if (rankA == kRankFirst) return true;
        if (rankA == kRankLast) return false;
        if (rankB == kRankFirst) return false;
        if (rankB == kRankLast) return true;
        return rankB < rankA;
    }
};

void SortAndNumber(cTSLotCatalog::EntryList &list)
{
    std::sort(list.begin(), list.end(), EntryOrder{});
    for (uint32_t i = 0; i < list.size(); ++i) list[i]->SetIndex(static_cast<int32_t>(i));
}

// What a lot package is filled with (CopyLotToPackage, CopyFamilyToPackage).
constexpr uint32_t kGroupTranslationClass = 0xedbf32a7, kGroupTranslationIid = 0x0dbf32ca;
constexpr uint32_t kRecordIid = 0x3b2271c0; // the persist record the lot record is written through
constexpr uint32_t kStringSetClass = 0xdb4cb0f9;
constexpr uint32_t kInventoryType = 0x8dc0278d, kInventoryInstance = 1;
constexpr uint32_t kOpenForWrite = 2;
constexpr uint32_t kRecordOStreamIid = 0xc51b11cb;
constexpr uint32_t kInventoryStreamVersion = 0xcb;
constexpr uint32_t kPictureIid = 0x456b8f1d, kPictureFactoryFlags = 9;
constexpr uint32_t kFamilyContextClass = 0x6db6f410, kFamilyContextIid = 0x6db6f3ff;
constexpr uint32_t kDataContainerIid = 0x8db5bf48;

// The save-game information record a package carries, and the object definition field the member loop reads.
constexpr uint32_t kSaveGameInfoClass = 0xcdcbe0e3, kSaveGameInfoIid = 0xcdcbe0dd;
constexpr uint32_t kSaveGameInfoInstance = 1;
constexpr uint32_t kPackageSegmentIid = 0x656b8f0c; // the segment a lot or character package is written through
constexpr uint32_t kLotEditorRecordType = 0x45585069, kLotEditorRecordInstance = 2; // deleted from the new package
constexpr uint32_t kCatalogChanged = 0xec06fdd1;
constexpr int32_t kMemberFamilyAttribute = 0x3d; // the neighbour attribute holding its family's id

// What a lot file is given from a package (CopyPackageToLot).
constexpr uint32_t kLotSignatureInstance = 1; // of the lot editor's record type
constexpr char kLotSignature[] = {'s', 'i', 'g'}; // the game's constant 0xdcc8c0, written without a terminator
constexpr uint32_t kOpenForRead = 1;
constexpr uint32_t kInventoryClass = 0x0aba73af, kInventoryIid = 0x0aba72b8;

// A lot placed in the neighbourhood (PlaceLot).
constexpr uint32_t kLotInfoClass = 0x0bf999e7, kLotInfoIid = 0x6bf97e03;
constexpr uint32_t kNeighborhoodLotsFolderOption = 0x6ced477c;

// A lot's family brought into the neighbourhood (ImportLotFamily).
constexpr uint32_t kNeighborIid = 0x3b43bf8a;
constexpr const char *kCloneSeparator = " - "; // the game's constant string 0xdb125c
constexpr uint32_t kCharacterInstanceField = 0x29; // the definition field the character's catalogue text is saved under
constexpr uint32_t kTranslationFileMode = 0;
constexpr uint32_t kKeptMemberOption = 6;           // the option that keeps the new family's pets
constexpr uint32_t kMergedNeighborInstance = 2;     // the neighbour import record a lot's file keeps
// The resource types the import takes out of the lot's file, 'FAMI' among them (0x4c4660).
// A family's relationships, a neighbour's genetic data table, the neighbour, and a Sim's inventory.
constexpr uint32_t kFamilyRelationshipType = 0x8c870733, kGeneticDataTableType = 0x2c310f46;
constexpr uint32_t kNeighborType = 0xaace2efb, kSimInventoryType = 0xcdb8bdc4;
// Of the data tables only the neighbours' are taken, which have the neighbour's type as their resource id.
constexpr uint32_t kDataTablesType = 0x3053cf74, kNeighborDataTables = 0xaace2efb;
constexpr uint32_t kFilterIid = 0x8865cd89, kUnknownIid = 1;

using NeighborRef = cRZAutoRefCount<::cITSNeighbor>;

// Adds to `to` those of the tokens or entries between `it` and `end` that name no object, or an object that exists.
template <typename Add>
void AddKnownTokens(void *const *it, void *const *end, cITSGlobals *globals, Add add)
{
    for (; it != end; ++it) {
        auto *token = As<ifaces::cITSInventoryToken>(*it);
        void *definition = globals->GetObjectDefTable()->FindRecord(token->GetGuid());
        if (token->GetGuid() == 0 || definition) add(*it);
    }
}

// Hands the data container face of `source`, when there is one, to the context.
void AddContainer(ifaces::cITSDataImportExportContext *context, cIGZUnknown *source,
                  cRZAutoRefCount<cIGZUnknown> &container)
{
    // AsPPVoid releases what the previous call left.
    if (source->QueryInterface(kDataContainerIid, container.AsPPVoid()))
        context->AddObject(container.Get());
}

// Hands the data container face of `source`, when there is one, to a context that is not typed as the base context.
template <typename Context>
void AddContainerTo(Context &context, cIGZUnknown *source, cRZAutoRefCount<cIGZUnknown> &container)
{
    AddContainer(As<ifaces::cITSDataImportExportContext>(context.Get()), source, container);
}

} // namespace

// ---- cTSLotCatalog ----

cTSLotCatalog::~cTSLotCatalog() noexcept = default;

bool cTSLotCatalog::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid != kInterfaceId) return rz::cRZUnknown::QueryInterface(riid, out);
    *out = static_cast<cITSLotCatalog *>(this);
    AddRef();
    return true;
}

uint32_t cTSLotCatalog::AddRef() { return rz::cRZUnknown::AddRef(); }
uint32_t cTSLotCatalog::Release() { return rz::cRZUnknown::Release(); }
uint32_t cTSLotCatalog::GetClassID() { return kClassId; }

bool cTSLotCatalog::Init()
{
    cRZString folder;
    appinit::GetAppOptionText(kLotsFolderOption, &folder, 1, 0, -1);
    folders::EnsureDirectory(&folder);
    return true;
}

bool cTSLotCatalog::Shutdown()
{
    mLots.clear();
    mSecondLots.clear();
    return true;
}

void cTSLotCatalog::ScanLotPackages()
{
    cRZString folder;
    appinit::GetAppOptionText(kLotsFolderOption, &folder, 1, 0, -1);
    DirectoryScan packages(&folder, false, false, false);
    {
        const cRZString pattern(kPackagePattern);
        packages.SetPattern(&pattern, true);
    }
    const uint32_t listed = GetLotCount(true) + GetLotCount(false);
    for (uint32_t i = 0; i < packages.mCount; ++i) {
        cRZString path;
        packages.EntryAt(i)->FullPath(&path);
        cRZFileName file(path);
        const auto &name = file.GetName()->mString;
        if (name.size() != kNumberedNameLength) continue;
        // The prefix is not looked at, only that digits follow it.
        std::string digits(name.c_str() + std::strlen(kPackagePrefix));
        const auto isDigit = [](char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; };
        if (!std::all_of(digits.begin(), digits.end(), isDigit)) continue;
        digits.erase(0, digits.find_first_not_of('0'));
        AddLotPackage(StringKeyParser::ParseNumber(digits.c_str()), false);
    }

    ifaces::cITSPersistSystem *persist = PersistSystem();
    ts::OptionStringList folders;
    appinit::GetAppOptionList(kPermanentLotsFoldersOption, &folders, 1, 0, -1);
    for (const ts::OptionString &permanentFolder : folders) {
        const cRZString directory(permanentFolder.c_str());
        DirectoryScan permanent(&directory, false, false, false);
        {
            const cRZString pattern(kPermanentPackagePattern);
            permanent.SetPattern(&pattern, true);
        }
        for (uint32_t i = 0; i < permanent.mCount; ++i) {
            cRZString path;
            permanent.EntryAt(i)->FullPath(&path);
            cRZFileName file(path);
            const uint32_t group = persist->GetGroupIdForPath(static_cast<cIGZString *>(file.GetName()));
            AddEntry(group, file.GetName()->ToChar(), true, false);
        }
    }

    if (GetLotCount(true) + GetLotCount(false) != listed) SortLists();
}

uint32_t cTSLotCatalog::GetLotCount(bool secondList)
{
    return static_cast<uint32_t>((secondList ? mSecondLots : mLots).size());
}

cITSLotCatalogEntry *cTSLotCatalog::GetLot(bool secondList, uint32_t index)
{
    EntryList &list = secondList ? mSecondLots : mLots;
    return index < list.size() ? list[index].Get() : nullptr;
}

void cTSLotCatalog::RemoveEntry(cITSLotCatalogEntry *entry) { RemoveLot(entry->GetLotId(), true); }

// ---- the import of a lot's family ----

bool cTSLotCatalog::ImportLotFamily(cITSLotCatalogEntry *entry, ifaces::cITSPersistDBSegmentWithRollback *lotFile,
                                    uint32_t lotGroup, cITSFamily **familyOut)
{
    cITSGlobals *globals = TSGlobals();
    cITSNeighborhood *neighborhood = globals->GetNeighborhood();
    auto *families = As<::cITSFamilyManager>(globals->GetFamilyManager());
    ifaces::cITSPersistSystem *persist = PersistSystem();
    ifaces::GscObjectDefTable *definitions = globals->GetObjectDefTable();
    ifaces::cITSNeighborManager *neighbors = globals->GetNeighborManager();
    if (!neighborhood || !families || !definitions || !neighbors) return false;

    cRZString packageName;
    packageName.Sprintf(kPackageNameFormat, kPackagePrefix, entry->GetLotId());
    KeyList familyKeys;
    persist->ListKeys(&familyKeys, lotGroup, kFamilyType);
    if (familyKeys.empty()) return true;
    // CreateFamily leaves its result alone when it finds no free id, so it starts from the caller's.
    void *created = *familyOut;
    families->CreateFamily(&created, 1);
    *familyOut = static_cast<cITSFamily *>(created);

    // The package's two import records.
    cRZAutoRefCount<cIGZUnknown> importer;
    cRZAutoRefCount<ifaces::cITSFamilyDataImportExportContext> familyContext;
    cRZAutoRefCount<ifaces::cITSNeighborDataImportExportContext> neighborContext;
    if (GZCOM()->GetClassObject(kImporterClass, kImporterIid, importer.AsPPVoid()); importer) {
        auto *reader = As<ifaces::cITSDataImporterExporter>(importer.Get());
        reader->ReadRecord(lotFile->GetSegment(), kFamilyContextClass, kFamilyContextIid, familyContext.AsPPVoid());
        reader->ReadRecord(lotFile->GetSegment(), kNeighborContextClass, kNeighborContextIid,
                           neighborContext.AsPPVoid());
    }
    IdList ids;
    familyContext->CopyListedIds(&ids);
    // ORIGINAL-BUG: 0x4c4ed0 reads the first listed id without a size check (an empty list reads past the end)
    familyContext->AddIdMapping(ids[0], (*familyOut)->GetFamilyId());

    cRZAutoRefCount<cITSFamily> family;
    persist->GetResource(AsKey16(&familyKeys[0]), kFamilyIid, family.AsPPVoid(), 0, 0);
    family->LoadTexts(static_cast<int32_t>(familyKeys[0].instance), familyKeys[0].group);

    std::map<int, int> newGuids; // the package's GUID of a member -> the neighbourhood's
    KeyList replaced;            // the resources taken out of the lot's file
    std::set<int> guids;         // the characters the package brings
    std::list<NeighborRef> retired;

    ids.clear();
    familyContext->CopyListedIds(&ids);
    auto *familyData = As<ifaces::cITSDataImportExportContext>(familyContext.Get());
    if (ids.empty()) familyData->AddId(family->GetFamilyId());
    const int32_t memberCount = static_cast<int32_t>(family->CountMembers(kAllMembers));
    for (int32_t i = 0; i < memberCount; ++i) guids.insert(static_cast<int>(family->GetMemberId(i)));
    {
        IdList imported;
        neighborContext->CopyAll(&imported);
        for (uint32_t id : imported) {
            const uint32_t key = neighborContext->GetSourceKey(id);
            if (key != kNoSourceKey) guids.insert(static_cast<int>(key));
        }
    }

    for (const int value : guids) {
        const uint32_t guid = static_cast<uint32_t>(value);
        auto *definition = static_cast<ifaces::cITSObjectSelector *>(definitions->FindRecord(guid));
        NeighborRef neighbor;
        bool isNew;
        // A character the game shares between neighbourhoods keeps its neighbour.
        // (cITSObjectSelector slot 39, tentatively IsClosedPortal.)
        if (definition && definition->IsClosedPortal()) {
            isNew = false;
            neighbor = As<::cITSNeighbor>(neighbors->FindNeighborByKey(guid));
        } else {
            // The package's character is loaded in place of one of the same GUID, made a neighbour and saved
            // under a name of its own; the replaced one is loaded again.
            uint32_t oldGroup = 0;
            if (definition) {
                if (cITSObjectFileRef *source = As<cITSObjectFileRef>(definition->GetSourceFileRef())) {
                    oldGroup = source->GetGroup();
                    definitions->RemoveDefinition(As<ifaces::NbrPersonData>(definition));
                }
            }
            cRZAutoRefCount<cIGZUnknown> loaded;
            cRZString folder;
            appinit::GetAppOptionText(kLotsFolderOption, &folder, 1, 0, -1);
            cRZString characterPackage;
            GetCharacterName(&packageName, guid, &characterPackage);
            cRZAutoRefCount<ifaces::cITSGroupedPackage> package;
            if (persist->OpenSegment(kSegmentIid, package.AsPPVoid(), kSegmentMode,
                                     static_cast<cIGZString *>(&folder),
                                     static_cast<cIGZString *>(&characterPackage), kSegmentCreate, kSegmentShare)) {
                std::set<cIGZUnknown *, std::less<cIGZUnknown *>, GZServiceAllocator<cIGZUnknown *>> adopted;
                definitions->AdoptCharacterData(package->GetGroup(), &adopted, 1);
                if (!adopted.empty() && *adopted.begin()) loaded = *adopted.begin();
                if (loaded) {
                    auto *character = As<ifaces::cITSObjectSelector>(loaded.Get());
                    neighbor = nullptr;
                    neighbors->CreateUserNeighbor(neighbor.AsPPVoid(), character->GetGUID(), 0, 0, 0);
                    if (neighbor) {
                        auto *clone = As<ifaces::cITSObjectSelector>(neighbor->GetPersonData());
                        cRZString name;
                        ifaces::cITSCatalogResource *texts = clone->GetCatalogResource();
                        clone->GetDisplayName(static_cast<cIGZString *>(&name));
                        name.Append(kCloneSeparator);
                        cRZString catalogName;
                        clone->CopyCatalogName(static_cast<cIGZString *>(&catalogName));
                        name.Append(static_cast<const cIGZString &>(catalogName));
                        clone->SetNameText(const_cast<char *>(name.ToChar()));
                        const int32_t instance = clone->GetDefinition()->GetField(kCharacterInstanceField);
                        texts->Save(clone->GetSourceFileRef(), static_cast<uint32_t>(instance));
                        clone->Save();
                    }
                    definitions->RemoveDefinition(As<ifaces::NbrPersonData>(loaded.Get()));
                    persist->ReleaseSegmentsForFile(static_cast<cIGZString *>(&characterPackage), kReleaseFlag);
                }
            }
            if (oldGroup)
                definitions->AdoptCharacterData(oldGroup, nullptr, 1);
            isNew = true;
        }
        if (!neighbor) continue;

        // The neighbour the package holds for the character, if any, gives its ids and family over.
        int32_t memberOf = 0;
        NeighborRef record;
        const cGZPersistResourceKey key{neighbor->GetGZCLSID(), lotGroup, guid, 0};
        if (persist->GetResource(AsKey16(&key), kNeighborIid, record.AsPPVoid(), 0, 0)) {
            replaced.push_back(key);
            const int16_t id = static_cast<int16_t>(neighbor->GetId());
            neighborContext->AddIdMapping(static_cast<int16_t>(record->GetId()), id);
            neighborContext->AddKeyMapping(guid,
                                           As<ifaces::cITSObjectSelector>(neighbor->GetPersonData())->GetGUID());
            if (isNew) {
                memberOf = static_cast<int16_t>(record->GetAttribute(kMemberFamilyAttribute));
                neighbor->SetAttribute(kMemberFamilyAttribute, 0);
                if (!neighborContext->IsResolved(static_cast<int16_t>(record->GetId()))) retired.push_back(neighbor);
            }
        }
        if (isNew) {
            cRZAutoRefCount<ifaces::cITSSaveGameInfo> info;
            if (GZCOM()->GetClassObject(kSaveGameInfoClass, kSaveGameInfoIid, info.AsPPVoid()); info) {
                info->Fill();
                info->Save(lotGroup, kSaveGameInfoInstance);
            }
        }
        newGuids[value] = static_cast<int>(As<ifaces::cITSObjectSelector>(neighbor->GetPersonData())->GetGUID());
        if (memberOf == static_cast<int32_t>(family->GetFamilyId()))
            families->AddNeighborToFamily(neighbor.Get(), *familyOut, nullptr);
    }

    // The lot's GUID translation table learns the new GUIDs.
    cRZAutoRefCount<cIGZUnknown> translationRef;
    GUIDTranslation *translation = NewGuidTranslation();
    // The new table arrives already counted: the reference adopts it without another AddRef.
    *translationRef.AsPPVoid() = translation;
    cRZAutoRefCount<cITSObjectFileRef> fileRef;
    GZCOM()->GetClassObject(kObjectFileRefClass, kObjectFileRefIid, fileRef.AsPPVoid());
    fileRef->Open(lotGroup, kTranslationFileMode);
    translation->ReadFrom(fileRef.Get());
    for (const auto &[from, to] : newGuids)
        translation->mPairs.push_back(GUIDPair{static_cast<uint32_t>(from), static_cast<uint32_t>(to), 0});
    translation->WriteTo(fileRef.Get());

    // Both records take the neighbourhood's tables and are imported.
    cRZAutoRefCount<cIGZUnknown> container;
    AddContainerTo(familyContext, As<cIGZUnknown>(families), container);
    AddContainerTo(neighborContext, As<cIGZUnknown>(neighbors), container);
    if (globals->GetUnidentified84())
        AddContainerTo(neighborContext, As<cIGZUnknown>(globals->GetUnidentified84()), container);
    if (globals->GetNeighborGeneticDataTable())
        AddContainerTo(neighborContext, As<cIGZUnknown>(globals->GetNeighborGeneticDataTable()), container);
    familyContext->SetNeighborContext(neighborContext.Get());
    auto *writer = As<ifaces::cITSDataImporterExporter>(importer.Get());
    writer->Import(familyData);
    writer->Import(As<ifaces::cITSDataImportExportContext>(neighborContext.Get()));

    while (!retired.empty()) {
        neighbors->RetireNeighbor(As<ifaces::cITSNeighbor>(retired.front().Get()), 1);
        retired.pop_front();
    }
    family->DeleteResources();

    // The package's family, records and picture leave the lot's file.
    replaced.push_back(familyKeys[0]);
    {
        cGZPersistResourceKey key;
        replaced.push_back(
            *static_cast<const cGZPersistResourceKey *>(familyContext->AsPersistResource()->GetKey(&key)));
        replaced.push_back(
            *static_cast<const cGZPersistResourceKey *>(neighborContext->AsPersistResource()->GetKey(&key)));
    }
    replaced.push_back(cGZPersistResourceKey{kPictureType, lotGroup, kLotPictureInstance, 0});
    cTSLotResourceFilter filter;
    lotFile->GetSegment()->GetResourceKeyList(&replaced, As<ifaces::cIGZPersistResourceKeyFilter>(&filter));
    for (const cGZPersistResourceKey &key : replaced) {
        As<ifaces::cIGZPersistResourceManager>(persist->GetResourceManager())->ForgetResource(&key);
        lotFile->GetSegment()->DeleteRecord(&key);
    }

    // The lot's file keeps one neighbour record: the imported one, merged into the one it already had.
    cGZPersistResourceKey importedKey;
    neighborContext->AsPersistResource()->GetKey(&importedKey);
    cGZPersistResourceKey keptKey = importedKey;
    keptKey.instance = kMergedNeighborInstance;
    cRZAutoRefCount<ifaces::cITSNeighborDataImportExportContext> kept;
    if (As<ifaces::cIGZPersistResourceManager>(persist->GetResourceManager())
            ->GetResource(&keptKey, kNeighborContextIid, kept.AsPPVoid(), 0, 0)) {
        IdList keptIds;
        kept->CopyAll(&keptIds);
        for (const uint32_t id : keptIds) {
            uint32_t source = 0, now = 0;
            kept->MapId(id, &source);
            neighborContext->MapId(source, &now);
            kept->AddIdMapping(static_cast<int32_t>(id), static_cast<int32_t>(now));
            const uint32_t sourceKey = kept->GetSourceKey(id);
            uint32_t key = 0, newKey = 0;
            kept->MapKey(sourceKey, &key);
            neighborContext->MapKey(key, &newKey);
            kept->AddKeyMapping(sourceKey, newKey);
        }
    } else {
        kept = neighborContext;
    }
    kept->AsPersistResource()->SetKey(&keptKey);
    ifaces::cIGZPersistDBSegment *segment = lotFile->GetSegment();
    persist->SaveResource(kept->AsPersistResource(), segment);
    kept->AsPersistResource()->SetKey(&importedKey);

    // The new family comes without its pets unless the option keeps them.
    if (!appinit::IsOptionSet(kKeptMemberOption)) {
        std::vector<NeighborRef> pets;
        const int32_t count = static_cast<int32_t>((*familyOut)->CountMembers(kAllMembers));
        for (int32_t i = 0; i < count; ++i) {
            if (const uint32_t *id = (*familyOut)->GetMemberIdSlot(i)) {
                auto *member = As<::cITSNeighbor>(neighbors->FindNeighborByKey(*id));
                if (member && member->IsPet()) {
                    const NeighborRef pet(member);
                    pets.push_back(pet);
                }
            }
        }
        for (const NeighborRef &pet : pets) {
            families->RemoveNeighborFromFamily(pet.Get(), nullptr);
            neighbors->RemoveNeighbor(As<ifaces::cITSNeighbor>(pet.Get()));
        }
    }
    return true;
}

// ---- cTSLotResourceFilter ----

bool cTSLotResourceFilter::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kFilterIid && riid != kUnknownIid) return false;
    *out = this;
    AddRef();
    return true;
}

// ImportLotFamily's filter lives on the stack and GetResourceKeyList does not release it.
uint32_t cTSLotResourceFilter::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

bool cTSLotResourceFilter::IsKeyIncluded(const uint32_t *key)
{
    switch (key[0]) {
    case kFamilyRelationshipType:
    case kGeneticDataTableType:
    case kNeighborType:
    case kSimInventoryType:
    case kFamilyType:
        return true;
    case kDataTablesType:
        return key[3] == kNeighborDataTables;
    default:
        return false;
    }
}

bool cTSLotCatalog::PlaceLot(bool secondList, bool keepListed, uint32_t index, bool temporary,
                             ifaces::cITSLotInfo **lot, cITSFamily **family)
{
    cITSGlobals *globals = TSGlobals();
    ifaces::cITSPersistSystem *persist = PersistSystem();
    auto *neighborhood = As<ifaces::cITSNeighborhood>(globals->GetNeighborhood());
    auto *controller = As<ifaces::cITSGameStateController>(globals->GetGameStateController());
    if (!neighborhood || !controller) return false;
    cITSLotCatalogEntry *entry = GetLot(secondList, index);
    if (!entry) return false;
    GZCOM()->GetClassObject(kLotInfoClass, kLotInfoIid, reinterpret_cast<void **>(lot));

    // An entry of the second list is numbered by its package's group.
    uint32_t packageGroup;
    if (secondList) {
        packageGroup = entry->GetLotId();
    } else {
        cRZString package;
        package.Sprintf(kPackageNameFormat, kPackagePrefix, entry->GetLotId());
        packageGroup = persist->GetGroupIdForPath(static_cast<cIGZString *>(&package));
    }

    cRZString fileName;
    const int32_t lotNumber = neighborhood->NextFreeLotNumber();
    neighborhood->FormatNumber(static_cast<cIGZString *>(&fileName), static_cast<uint32_t>(lotNumber),
                               controller->GetNeighborhoodInfo());
    (*lot)->SetLotNumber(lotNumber);
    (*lot)->SetFileName(static_cast<cIGZString *>(&fileName));

    cRZString folder;
    appinit::GetAppOptionText(kNeighborhoodLotsFolderOption, &folder, 1, 0, -1);
    cRZAutoRefCount<ifaces::cITSPersistDBSegmentWithRollback> segment;
    persist->OpenSegment(kSegmentIid, segment.AsPPVoid(), kSegmentMode, static_cast<cIGZString *>(&folder),
                         static_cast<cIGZString *>(&fileName), kSegmentCreate, kSegmentShare);
    SegmentList written;
    {
        const cRZAutoRefCount<cIGZUnknown> file(As<cIGZUnknown>(segment->GetSegment()));
        written.push_back(file);
    }
    persist->FlushRollbackSegments(reinterpret_cast<void *const *>(&written));
    const uint32_t lotGroup = persist->GetGroupIdForPath(static_cast<cIGZString *>(&fileName));
    CopyPackageToLot(static_cast<uint32_t>(lotNumber), packageGroup, lotGroup, segment->GetSegment());

    if (!temporary) {
        cRZAutoRefCount<ifaces::cITSSaveGameInfo> saveInfo;
        GZCOM()->GetClassObject(kSaveGameInfoClass, kSaveGameInfoIid, saveInfo.AsPPVoid());
        if (saveInfo) {
            saveInfo->Fill();
            saveInfo->Save(lotGroup, kSaveGameInfoInstance);
        }
        if (!secondList && !keepListed) {
            ImportLotFamily(entry, segment.Get(), lotGroup, family);
            RemoveLot(entry->GetLotId(), false);
            PostCatalogMessage(kCatalogChanged);
        }
    }
    persist->CommitSegmentsWithBackup(&written, 1);
    return true;
}

void cTSLotCatalog::GetFreePackageName(cIGZString *name, int32_t *number) { FindFreePackageName(name, number); }

bool cTSLotCatalog::AddNeighborhoodLot(uint32_t lotNumber)
{
    auto *lot = As<ifaces::cITSNeighborhood>(TSGlobals()->GetNeighborhood())->GetLot(static_cast<int32_t>(lotNumber));
    if (!lot) return false;
    cRZString packageName;
    PersistSystem(); // asked, the answer unused
    int32_t number = static_cast<int32_t>(lotNumber);
    GetFreePackageName(&packageName, &number);
    WriteLotPackage(lot, &packageName);
    if (!AddLotPackage(static_cast<uint32_t>(number), true)) return false;
    PostCatalogMessage(kCatalogChanged);
    return true;
}

void cTSLotCatalog::WriteLotPackage(ifaces::cITSLotInfo *lot, cRZString *packageName)
{
    lot->GetBaseLotInfo(); // asked, the answer unused
    cITSGlobals *globals = TSGlobals();
    auto *families = As<::cITSFamilyManager>(globals->GetFamilyManager());
    auto *family = As<cITSFamily>(families->FindFamilyByLot(lot->GetLotNumber()));

    cRZString folder;
    appinit::GetAppOptionText(kLotsFolderOption, &folder, 1, 0, -1);
    folders::EnsureDirectory(&folder);
    ifaces::cITSPersistSystem *persist = PersistSystem();
    cRZAutoRefCount<cIGZUnknown> segment;
    persist->OpenSegment(kPackageSegmentIid, segment.AsPPVoid(), kSegmentMode, static_cast<cIGZString *>(&folder),
                         static_cast<cIGZString *>(packageName), kSegmentCreate, kSegmentShare);
    SegmentList written;
    written.push_back(segment);
    persist->FlushRollbackSegments(reinterpret_cast<void *const *>(&written));

    const uint32_t sourceGroup = persist->GetGroupIdForPath(lot->GetFileName());
    const uint32_t packageGroup = persist->GetGroupIdForPath(static_cast<cIGZString *>(packageName));
    CopyLotToPackage(static_cast<uint32_t>(lot->GetLotNumber()), sourceGroup, packageGroup,
                     As<ifaces::cIGZPersistDBSegment>(segment.Get()));
    cGZPersistResourceKey editorKey{kLotEditorRecordType, packageGroup, kLotEditorRecordInstance, 0};
    persist->DeleteResource(&editorKey);

    cRZAutoRefCount<ifaces::cITSSaveGameInfo> saveInfo;
    GZCOM()->GetClassObject(kSaveGameInfoClass, kSaveGameInfoIid, saveInfo.AsPPVoid());
    if (saveInfo) {
        saveInfo->Fill();
        saveInfo->Save(packageGroup, kSaveGameInfoInstance);
    }

    if (family) {
        IdList ids, members;
        CopyFamilyToPackage(family->GetFamilyId(), sourceGroup, packageGroup,
                            As<ifaces::cIGZPersistDBSegment>(segment.Get()), &ids, &members);
        std::list<cRZAutoRefCount<cIGZUnknown>> retired; // neighbours of this family, retired after the loop
        SegmentList characterSegments;
        ifaces::cITSNeighborManager *neighbors = globals->GetNeighborManager();

        for (uint32_t id : ids) {
            ifaces::cITSNeighbor *neighbor = neighbors->GetNeighbor(static_cast<int32_t>(id), 1);
            const uint32_t guid = neighbor->GetPersonDataId();
            auto *selector = As<ifaces::cITSObjectSelector>(globals->GetObjectDefTable()->FindRecord(guid));
            if (!selector || selector->IsClosedPortal()) continue;
            cITSObjectFileRef *source = As<cITSObjectFileRef>(selector->GetSourceFileRef());

            cRZString sourcePath;
            source->GetPath(&sourcePath); // never read
            cRZString characterName;
            GetCharacterName(packageName, guid, &characterName);
            cRZAutoRefCount<cIGZUnknown> characterSegment;
            persist->OpenSegment(kPackageSegmentIid, characterSegment.AsPPVoid(), kSegmentMode,
                                 static_cast<cIGZString *>(&folder), static_cast<cIGZString *>(&characterName),
                                 kSegmentCreate, kSegmentShare);
            SegmentList one;
            one.push_back(characterSegment);
            persist->FlushRollbackSegments(reinterpret_cast<void *const *>(&one));
            const uint32_t fromGroup = source->GetGroup();
            const uint32_t toGroup = persist->GetGroupIdForPath(static_cast<cIGZString *>(&characterName));

            cRZAutoRefCount<ifaces::cITSPersistGroupIDTranslation> translation;
            // Without a translation the whole write stops here: nothing is retired, removed or committed.
            if (!GZCOM()->GetClassObject(kGroupTranslationClass, kGroupTranslationIid, translation.AsPPVoid()))
                return;
            translation->SetGroupTranslation(fromGroup, toGroup);
            persist->LockSystem();
            SegmentList sources;
            persist->GetSegmentsForGroup(fromGroup, &sources);
            for (const auto &found : sources)
                persist->CopySegmentResources(characterSegment.Get(), found.Get(), translation->GetKeyTranslation(),
                                              nullptr);
            persist->UnlockSystem();

            const uint32_t neighborId = static_cast<uint32_t>(static_cast<int16_t>(neighbor->GetId()));
            if (std::find(members.begin(), members.end(), neighborId) == members.end()) {
                // Not a member of the family: its resources leave the copy.
                std::vector<void *, GZServiceAllocator<void *>> target{characterSegment.Get()};
                neighbors->DeleteNeighborResources(&target, 0);
            }
            if (saveInfo) saveInfo->Save(toGroup, kSaveGameInfoInstance);
            As<ifaces::cIGZPersistDBSegment>(characterSegment.Get())->Flush();
            persist->RegisterSegment(As<ifaces::cIGZPersistDBSegment>(characterSegment.Get()));

            const int32_t neighborFamily = static_cast<int16_t>(neighbor->GetAttribute(kMemberFamilyAttribute));
            if (neighborFamily == static_cast<int32_t>(family->GetFamilyId())) {
                const cRZAutoRefCount<cIGZUnknown> kept(As<cIGZUnknown>(neighbor));
                retired.push_back(kept);
            }
            characterSegments.push_back(characterSegment);
        }

        while (!retired.empty()) {
            neighbors->RetireNeighbor(As<ifaces::cITSNeighbor>(retired.front().Get()), 1);
            retired.pop_front();
        }
        persist->CommitSegmentsWithBackup(&characterSegments, 1);
        for (cRZAutoRefCount<cIGZUnknown> opened : characterSegments) {
            As<ifaces::cIGZPersistDBSegment>(opened.Get())->Shutdown();
            As<ifaces::cIGZPersistResourceManager>(persist->GetResourceManager())
                ->RemoveSegment(As<ifaces::cIGZPersistDBSegment>(opened.Get()));
        }
        family->SetHomeLot(0);
        As<::cITSFamilyManager>(globals->GetFamilyManager())->RemoveFamily(family);
    }

    persist->CommitSegmentsWithBackup(&written, 1);
    persist->RegisterSegment(As<ifaces::cIGZPersistDBSegment>(segment.Get()));
}

void cTSLotCatalog::GetCharacterName(cIGZString *character, uint32_t id, cIGZString *out)
{
    const char *text = character->ToChar();
    out->Sprintf(kCharacterNameFormat, kPackagePrefix, text, id);
}

bool cTSLotCatalog::CopyLotToPackage(uint32_t lotNumber, uint32_t sourceGroup, uint32_t packageGroup,
                                     ifaces::cIGZPersistDBSegment *package)
{
    bool result = false;
    cITSGlobals *globals = TSGlobals();
    ifaces::cITSPersistSystem *persist = PersistSystem();
    cRZAutoRefCount<ifaces::cITSPersistGroupIDTranslation> translation;
    if (!GZCOM()->GetClassObject(kGroupTranslationClass, kGroupTranslationIid, translation.AsPPVoid())) return false;
    translation->SetGroupTranslation(sourceGroup, packageGroup);
    if (!package || !globals->GetNeighborhood()) return result;

    auto *lot = As<ifaces::cITSNeighborhood>(globals->GetNeighborhood())->GetLot(static_cast<int32_t>(lotNumber));
    auto *info = As<cITSBaseLotInfo>(lot->GetBaseLotInfo());
    if (!info) return result;
    result = true;

    persist->LockSystem();
    SegmentList segments;
    persist->GetSegmentsForGroup(persist->GetGroupIdForPath(lot->GetFileName()), &segments);
    for (const auto &segment : segments)
        result &= persist->CopySegmentResources(package, segment.Get(), translation->GetKeyTranslation(), nullptr) != 0;
    persist->UnlockSystem();

    // The lot record, written through a file reference bound to the package.
    cRZAutoRefCount<cITSObjectFileRef> file;
    if (GZCOM()->GetClassObject(kObjectFileRefClass, kObjectFileRefIid, file.AsPPVoid())) {
        cRZString path;
        package->GetPath(&path);
        if (file->BindFile(&path, 0) == 0) {
            cRZAutoRefCount<cIGZUnknown> record;
            if (persist->CreateRecord(kRecordIid, record.AsPPVoid())) {
                auto *lotRecord = As<ifaces::cITSPersistDBRecord>(record.Get());
                info->AsSerializable()->Write(lotRecord->GetOStream());
                persist->CommitRecordToFileRef(file.Get(), lotRecord, kLotRecordType, 0, nullptr);
            }
        }
    }

    // The name and description, in the package's string set (made when the group has none).
    cRZAutoRefCount<ifaces::cITSStringSet> texts;
    cGZPersistResourceKey textsKey{kStringSetType, packageGroup, kLotTextsInstance, 0};
    if (!persist->GetResource(AsKey16(&textsKey), kStringSetIid, texts.AsPPVoid(), 0, 0)) {
        GZCOM()->GetClassObject(kStringSetClass, kStringSetIid, texts.AsPPVoid());
        As<ifaces::cIGZPersistResource>(texts->GetPersistResource())->SetKey(&textsKey);
    }
    texts->SetString(info->GetName(), kNameString, kAnyLanguage);
    texts->SetString(info->GetDescription(), kDescriptionString, kAnyLanguage);
    texts->Commit();

    ifaces::cITSInventory *inventory = As<ifaces::cITSNeighborhood>(globals->GetNeighborhood())
                                           ->GetLotInventory(static_cast<int32_t>(lotNumber));
    if (inventory) {
        const cGZPersistResourceKey inventoryKey{kInventoryType, packageGroup, kInventoryInstance, 0};
        cRZAutoRefCount<ifaces::cIGZPersistDBRecord> record;
        if (package->OpenRecord(&inventoryKey, record.AsPPVoid(), kOpenForWrite)) {
            cRZAutoRefCount<ifaces::cIGZOStream> stream;
            if (As<cIGZUnknown>(record.Get())->QueryInterface(kRecordOStreamIid, stream.AsPPVoid())) {
                stream->SetUint32(kInventoryStreamVersion);
                stream->SetMetadata(new cRZVariant(kInventoryStreamVersion));
                result &= inventory->Write(stream.Get()) != 0;
            }
            package->CloseRecord(record.Get());
        }
    }
    return result;
}

bool cTSLotCatalog::CopyPackageToLot(uint32_t lotNumber, uint32_t packageGroup, uint32_t lotGroup,
                                     ifaces::cIGZPersistDBSegment *lotFile)
{
    if (!lotFile) return false;
    bool result = true;
    cITSGlobals *globals = TSGlobals();
    ifaces::cITSPersistSystem *persist = PersistSystem();

    KeyList keys;
    lotFile->GetResourceKeyList(&keys, nullptr);
    for (size_t i = 0, count = keys.size(); i < count; ++i) lotFile->DeleteRecord(&keys[i]);

    cRZAutoRefCount<ifaces::cITSPersistGroupIDTranslation> translation;
    if (!GZCOM()->GetClassObject(kGroupTranslationClass, kGroupTranslationIid, translation.AsPPVoid())) return false;
    translation->SetGroupTranslation(packageGroup, lotGroup);

    persist->LockSystem();
    SegmentList segments;
    persist->GetSegmentsForGroup(packageGroup, &segments);
    for (const auto &segment : segments)
        persist->CopySegmentResources(lotFile, segment.Get(), translation->GetKeyTranslation(), nullptr);
    persist->UnlockSystem();

    cRZAutoRefCount<ifaces::cIGZPersistDBRecord> signature;
    const cGZPersistResourceKey signatureKey{kLotEditorRecordType, lotGroup, kLotSignatureInstance, 0};
    lotFile->OpenRecord(&signatureKey, signature.AsPPVoid(), kOpenForWrite);
    if (!signature) lotFile->CreateNewRecord(&signatureKey, signature.AsPPVoid());
    if (signature) {
        signature->WriteBytes(kLotSignature, sizeof(kLotSignature));
        signature->Close();
    }
    lotFile->Flush();

    if (!globals || !globals->GetNeighborhood()) return result;
    ifaces::cITSInventory *inventory = As<ifaces::cITSNeighborhood>(globals->GetNeighborhood())
                                           ->GetLotInventory(static_cast<int32_t>(lotNumber));
    if (!inventory) return result;
    inventory->ClearTokens(0);
    inventory->ClearEntries();

    const cGZPersistResourceKey inventoryKey{kInventoryType, lotGroup, kInventoryInstance, 0};
    cRZAutoRefCount<ifaces::cIGZPersistDBRecord> record;
    if (lotFile->OpenRecord(&inventoryKey, record.AsPPVoid(), kOpenForRead)) {
        cRZAutoRefCount<ifaces::cIGZIStream> stream;
        if (As<cIGZUnknown>(record.Get())->QueryInterface(kRecordStreamIid, stream.AsPPVoid())) {
            uint32_t version = kInventoryStreamVersion;
            stream->GetUint32(&version);
            stream->SetMetadata(new cRZVariant(version));

            cRZAutoRefCount<ifaces::cITSInventory> read;
            GZCOM()->GetClassObject(kInventoryClass, kInventoryIid, read.AsPPVoid());
            result = (read->Read(stream.Get()) & 1) != 0;

            void *const *begin, *const *end;
            read->TokensBegin(&begin);
            read->TokensEnd(&end);
            AddKnownTokens(begin, end, globals, [&](void *token) { inventory->AddToken(token); });
            read->EntriesBegin(&begin);
            read->EntriesEnd(&end);
            AddKnownTokens(begin, end, globals, [&](void *entry) { inventory->AddEntry(entry); });
        }
        lotFile->CloseRecord(record.Get());
    }
    lotFile->DeleteRecord(&inventoryKey);
    return result;
}

bool cTSLotCatalog::CopyFamilyToPackage(uint32_t familyId, uint32_t, uint32_t packageGroup,
                                        ifaces::cIGZPersistDBSegment *package, IdList *ids, IdList *resolved)
{
    cITSGlobals *globals = TSGlobals();
    ifaces::cITSPersistSystem *persist = PersistSystem();
    if (!package || !globals->GetNeighborhood() || !globals->GetFamilyManager()) return false;
    auto *family = As<cITSFamily>(As<::cITSFamilyManager>(globals->GetFamilyManager())->GetFamily(
        static_cast<int32_t>(familyId)));
    if (!family) return false;

    // The family's picture, from the thumbnail service (asked for twice, as in AddEntry).
    cITSUIServiceManager *services = GetUIServiceManager();
    if (services && services->GetService3()) {
        cRZAutoRefCount<cIGZUnknown> image;
        auto *thumbnails = As<ifaces::cITSUIThumbnailService>(services->GetService3());
        if (thumbnails->GetFamilyThumbnail(familyId, kImageIid, image.AsPPVoid())) {
            cIGZPersistResourceFactory *factory = nullptr; // counted by the manager, released below
            if (As<::cIGZPersistResourceManager>(persist->GetResourceManager())
                    ->FindFactoryByType(kPictureType, &factory)) {
                cRZAutoRefCount<cIGZUnknown> resource;
                if (factory->CreateInstanceByType(kPictureType, kPictureIid, resource.AsPPVoid(),
                                                  kPictureFactoryFlags, 0)) {
                    cGZPersistResourceKey pictureKey{kPictureType, packageGroup, kLotPictureInstance, 0};
                    As<ifaces::cIGZPersistResource>(resource.Get())->SetKey(&pictureKey);
                    cRZAutoRefCount<cIGZUnknown> buffer;
                    if (resource->QueryInterface(kBufferResourceIid, buffer.AsPPVoid()))
                        As<::cIGZPersistBufferResource>(buffer.Get())->SetBuffer(As<cIGZBuffer>(image.Get()));
                    cRZAutoRefCount<ifaces::cIGZPersistDBRecord> record;
                    void *key = As<ifaces::cIGZPersistResource>(resource.Get())->GetKey(&pictureKey);
                    // A record that fails to write is neither closed nor aborted.
                    if (package->CreateNewRecord(static_cast<const cGZPersistResourceKey *>(key),
                                                 record.AsPPVoid()) &&
                        factory->Write(resource.Get(), As<cIGZUnknown>(record.Get())))
                        package->CloseRecord(record.Get());
                }
            }
            if (factory) factory->Release();
        }
    }

    // The family and neighbour data, exported into the package under its group.
    cRZAutoRefCount<cIGZUnknown> importer, neighborObject, familyObject;
    GZCOM()->GetClassObject(kImporterClass, kImporterIid, importer.AsPPVoid());
    GZCOM()->GetClassObject(kNeighborContextClass, kNeighborContextIid, neighborObject.AsPPVoid());
    GZCOM()->GetClassObject(kFamilyContextClass, kFamilyContextIid, familyObject.AsPPVoid());
    auto *neighbors = As<ifaces::cITSDataImportExportContext>(neighborObject.Get());
    auto *families = As<ifaces::cITSDataImportExportContext>(familyObject.Get());
    families->AddId(family->GetFamilyId());
    neighbors->AddId(family->GetFamilyId());
    ifaces::cITSNeighborManager *manager = globals->GetNeighborManager();
    const int32_t count = static_cast<int32_t>(family->CountMembers(kAllMembers));
    families->SetSource(package);
    neighbors->SetSource(package);
    families->SetGroup(packageGroup);
    neighbors->SetGroup(packageGroup);
    auto *neighborContext = As<ifaces::cITSNeighborDataImportExportContext>(neighborObject.Get());
    for (int32_t i = 0; i < count; ++i) {
        ifaces::cITSNeighbor *neighbor = manager->FindNeighborByKey(family->GetMemberId(i));
        if (neighbor) neighborContext->AddResolved(static_cast<int16_t>(neighbor->GetId()));
    }

    // The data the two exports collect from (each getter is asked twice).
    cRZAutoRefCount<cIGZUnknown> container;
    if (globals->GetFamilyManager()) AddContainer(families, As<cIGZUnknown>(globals->GetFamilyManager()), container);
    if (globals->GetNeighborManager()) AddContainer(neighbors, As<cIGZUnknown>(globals->GetNeighborManager()), container);
    if (globals->GetUnidentified84()) AddContainer(neighbors, As<cIGZUnknown>(globals->GetUnidentified84()), container);
    if (globals->GetNeighborGeneticDataTable())
        AddContainer(neighbors, As<cIGZUnknown>(globals->GetNeighborGeneticDataTable()), container);

    auto *exporter = As<ifaces::cITSDataImporterExporter>(importer.Get());
    bool result = exporter->Export(neighbors) != 0;
    result &= exporter->Export(families) != 0;
    neighborContext->CopyAll(ids);
    for (uint32_t id : *ids)
        if (neighborContext->IsResolved(static_cast<int32_t>(id))) resolved->push_back(id);
    return result;
}

bool cTSLotCatalog::HasLot(uint32_t lotId)
{
    for (const EntryList *list : {&mLots, &mSecondLots})
        for (const auto &entry : *list)
            if (entry && entry->GetLotId() == lotId) return true;
    return false;
}

void cTSLotCatalog::SortLists()
{
    SortAndNumber(mLots);
    SortAndNumber(mSecondLots);
}

void cTSLotCatalog::RemoveLot(uint32_t lotId, bool deleteData)
{
    ifaces::cITSPersistSystem *persist = PersistSystem();
    const int32_t count = static_cast<int32_t>(mLots.size());
    for (int32_t i = 0; i < count; ++i) {
        if (!mLots[i] || mLots[i]->GetLotId() != lotId) continue;
        for (int32_t j = i + 1; j < count; ++j) mLots[j]->SetIndex(j - 1);
        if (deleteData) DeleteLotData(lotId);
        cRZString package;
        package.Sprintf(kPackageNameFormat, kPackagePrefix, lotId);
        persist->ReleaseSegmentsForFile(static_cast<cIGZString *>(&package), kReleaseFlag);
        mLots.erase(mLots.begin() + i);
        return;
    }
}

bool cTSLotCatalog::AddEntry(uint32_t lotId, const char *packageName, bool secondList, bool sort)
{
    ifaces::cITSPersistSystem *persist = PersistSystem();
    if (HasLot(lotId) || !persist) return false;
    cRZAutoRefCount<cITSLotCatalogEntry> entry(new cTSLotCatalogEntry);
    entry->SetLotId(lotId);
    const uint32_t group = persist->GetGroupIdForPathChars(packageName);

    // The lot record, read from the package into a fresh cTSBaseLotInfo.
    cRZAutoRefCount<cITSObjectFileRef> file;
    if (!GZCOM()->GetClassObject(kObjectFileRefClass, kObjectFileRefIid, file.AsPPVoid())) return false;
    {
        cRZString path(packageName);
        if (file->BindFile(&path, 0) != 0) return false;
    }
    cRZAutoRefCount<cIGZUnknown> record;
    if (!persist->OpenRecordFromFileRef(file.Get(), kLotRecordType, 0, kRecordStreamIid, record.AsPPVoid(), nullptr))
        return false;
    cRZAutoRefCount<cITSBaseLotInfo> info;
    if (!GZCOM()->GetClassObject(kLotRecordType, kBaseLotInfoIid, info.AsPPVoid())) return false;
    if (!info->AsSerializable()->Read(As<ifaces::cIGZIStream>(record.Get()))) return false;

    // The name and description of the package's string set replace the record's (empty ones are skipped).
    cRZAutoRefCount<ifaces::cITSStringSet> texts;
    const cGZPersistResourceKey textsKey{kStringSetType, group, kLotTextsInstance, 0};
    if (persist->GetResource(AsKey16(&textsKey), kStringSetIid, texts.AsPPVoid(), 0, 0)) {
        cRZString name(*static_cast<cIGZString *>(texts->GetString(kNameString, kAnyLanguage)));
        cRZString description(*static_cast<cIGZString *>(texts->GetString(kDescriptionString, kAnyLanguage)));
        if (name.Strlen()) info->SetName(name);
        if (description.Strlen()) info->SetDescription(description);
    }
    entry->SetBaseLotInfo(info.Get());
    entry->SetSortRank(static_cast<uint16_t>(persist->GetPackedFileGroup(group)));
    EntryList &list = secondList ? mSecondLots : mLots;
    entry->SetIndex(static_cast<int32_t>(list.size()));
    list.push_back(entry);

    // The package's first family, when its texts load, and the lot's picture with it.
    KeyList keys;
    if (persist->ListKeys(&keys, group, kFamilyType) != 0) {
        const cGZPersistResourceKey familyKey = keys[0];
        cRZAutoRefCount<cITSFamily> family;
        if (persist->GetResource(AsKey16(&familyKey), kFamilyIid, family.AsPPVoid(), 0, 0) &&
            family->LoadTexts(static_cast<int32_t>(familyKey.instance), familyKey.group)) {
            entry->SetFamily(family.Get());
            const cGZPersistResourceKey pictureKey{kPictureType, group, kLotPictureInstance, 0};
            cRZAutoRefCount<cIGZUnknown> buffer;
            if (persist->GetResource(AsKey16(&pictureKey), kBufferResourceIid, buffer.AsPPVoid(), 0, 0)) {
                cRZAutoRefCount<cIGZUnknown> picture;
                if (As<ifaces::cIGZPersistBufferResource>(buffer.Get())->QueryBuffer(kImageIid, picture.AsPPVoid()))
                    entry->SetPicture(picture.Get());
            }
        }
    }

    // The lot's value: a simulator reads the package's simulation record and prices the lot.
    cRZAutoRefCount<cIGZUnknown> simulator;
    if (GZCOM()->GetClassObject(kSimulatorClass, kSimulatorIid, simulator.AsPPVoid()) &&
        persist->ReadResourceFromSegment(simulator.Get(), file.Get(), kSimulatorRecordInstance, 0) == 0)
        entry->SetValue(As<ifaces::cTSSimulator>(simulator.Get())->GetLotValue(false));

    // The thumbnail, from the thumbnail service (the original asks the manager for it twice).
    cITSUIServiceManager *services = GetUIServiceManager();
    if (services && services->GetService3()) {
        cRZAutoRefCount<cIGZUnknown> thumbnail;
        auto *thumbnails = As<ifaces::cITSUIThumbnailService>(services->GetService3());
        if (thumbnails->GetLotThumbnail(group, info.Get(), kImageIid, thumbnail.AsPPVoid()))
            entry->SetThumbnail(thumbnail.Get());
    }
    if (sort) SortLists();
    return true;
}

bool cTSLotCatalog::AddLotPackage(uint32_t lotId, bool sort)
{
    ifaces::cITSPersistSystem *persist = PersistSystem();
    if (HasLot(lotId) || !persist) return false;
    cRZString package;
    package.Sprintf(kPackageNameFormat, kPackagePrefix, lotId);
    const uint32_t group = persist->GetGroupIdForPath(static_cast<cIGZString *>(&package));
    SegmentList segments;
    persist->GetSegmentsForGroup(group, &segments);
    if (segments.empty()) {
        cRZString folder;
        appinit::GetAppOptionText(kLotsFolderOption, &folder, 1, 0, -1);
        cRZAutoRefCount<cIGZUnknown> segment;
        persist->OpenSegment(kSegmentIid, segment.AsPPVoid(), kSegmentMode, static_cast<cIGZString *>(&folder),
                             static_cast<cIGZString *>(&package), kSegmentCreate, kSegmentShare);
    }
    return AddEntry(lotId, package.ToChar(), false, sort);
}

void cTSLotCatalog::DeleteLotData(uint32_t lotId)
{
    ifaces::cITSPersistSystem *persist = PersistSystem();
    cRZString package;
    package.Sprintf(kPackageNameFormat, kPackagePrefix, lotId);
    const uint32_t group = persist->GetGroupIdForPath(static_cast<cIGZString *>(&package));
    KeyList keys;
    persist->ListKeys(&keys, group, kFamilyType);
    if (keys.empty()) return;
    TSGlobals()->GetFamilyManager(); // the original asks for it here and drops the answer
    cRZAutoRefCount<cITSFamily> family;
    if (!persist->GetResource(AsKey16(&keys[0]), kFamilyIid, family.AsPPVoid(), 0, 0)) return;
    cRZAutoRefCount<cIGZUnknown> segment;
    As<ifaces::cIGZPersistResourceManager>(persist->GetResourceManager())
        ->FindSegmentWithKey(&keys[0], segment.AsPPVoid());
    family->LoadTexts(static_cast<int32_t>(keys[0].instance), keys[0].group);
    family->DeleteResources();
    cRZString folder;
    appinit::GetAppOptionText(kLotsFolderOption, &folder, 1, 0, -1);

    // The family's members, and the characters the family's import record maps them from.
    std::set<int32_t> characters;
    const int32_t members = static_cast<int32_t>(family->CountMembers(kAllMembers));
    for (int32_t i = 0; i < members; ++i) characters.insert(static_cast<int32_t>(family->GetMemberId(i)));
    cRZAutoRefCount<cIGZUnknown> importer;
    cRZAutoRefCount<ifaces::cITSNeighborDataImportExportContext> context;
    GZCOM()->GetClassObject(kImporterClass, kImporterIid, importer.AsPPVoid());
    if (importer)
        As<ifaces::cITSDataImporterExporter>(importer.Get())
            ->ReadRecord(segment.Get(), kNeighborContextClass, kNeighborContextIid, context.AsPPVoid());
    if (context) {
        IdList ids;
        context->CopyAll(&ids);
        for (uint32_t id : ids) {
            const uint32_t source = context->GetSourceKey(id);
            if (source != kNoSourceKey) characters.insert(static_cast<int32_t>(source));
        }
    }

    // Each character's file in the lots folder: opened, and its segments released when the system holds one.
    for (int32_t id : characters) {
        cRZString file;
        GetCharacterName(&package, static_cast<uint32_t>(id), &file);
        cRZAutoRefCount<cIGZUnknown> opened;
        persist->OpenSegment(kSegmentIid, opened.AsPPVoid(), kSegmentMode, static_cast<cIGZString *>(&folder),
                             static_cast<cIGZString *>(&file), kSegmentCreate, kSegmentShare);
        if (persist->HasSegmentForFile(static_cast<cIGZString *>(&folder), static_cast<cIGZString *>(&file), 1))
            persist->ReleaseSegmentsForFile(static_cast<cIGZString *>(&file), kReleaseFlag);
    }
}

cITSLotCatalog *__cdecl cTSLotCatalog::Create()
{
    return new cTSLotCatalog();
}

bool cTSLotCatalog::ImportLotPackages(cIGZString *sourceDir)
{
    return ImportLotPackagesFromDirectory(sourceDir);
}

void __cdecl cTSLotCatalog::FindLotCharacterPackages(const cRZString *sourceDir, cIGZString *lotStem,
                                                     std::vector<cRZString> *outFiles,
                                                     std::vector<uint32_t> *outIds)
{
    cRZString prefix;
    prefix.Sprintf(kCharacterPrefixFormat, kPackagePrefix, lotStem->ToChar());
    const uint32_t prefixLen = prefix.Strlen();
    outFiles->clear();
    outIds->clear();

    DirectoryScan scan(sourceDir, false, false, false);
    {
        const cRZString pattern(kPackagePattern);
        scan.SetPattern(&pattern, true);
    }
    for (uint32_t i = 0; i < scan.mCount; ++i) {
        cRZString fullPath;
        scan.EntryAt(i)->FullPath(&fullPath);
        cRZFileName file(fullPath);
        cRZString stem(*file.GetName());
        if (stem.Find(prefix, 0, false) == -1) continue;
        cIGZString *rest = stem.Erase(0, prefixLen);
        cRZString hexPart(rest->Data(), rest->Strlen());
        if (hexPart.Strlen() != kCharacterHexLength) continue;
        cRZString hex("0x");
        hex.mString.append(hexPart.Data(), kCharacterHexLength);
        outIds->push_back(StringKeyParser::ParseNumber(hex.ToChar()));
        outFiles->push_back(fullPath);
    }
}

bool __cdecl cTSLotCatalog::ImportLotPackagesFromDirectory(cIGZString *sourceDir)
{
    ifaces::cITSPersistSystem *persist = PersistSystem();
    cRZString lotsFolder;
    appinit::GetAppOptionText(kLotsFolderOption, &lotsFolder, 1, 0, -1);

    cRZFileName destFile;
    destFile.SetDrivePath(&lotsFolder, false);
    {
        cRZString extension(kPackageExtension);
        destFile.SetExtension(&extension, false);
    }

    const auto fullPathOf = [](cRZFileName &file, cRZString &out) {
        alignas(cRZString) unsigned char storage[sizeof(cRZString)];
        cRZString *path = file.GetFullPath(reinterpret_cast<cRZString *>(storage));
        out.mString = path->mString;
        path->~cRZString();
    };

    const cRZString scanDir(*sourceDir);
    DirectoryScan scan(&scanDir, false, false, false);
    {
        const cRZString pattern(kPackagePattern);
        scan.SetPattern(&pattern, true);
    }

    for (uint32_t i = 0; i < scan.mCount; ++i) {
        cRZString fullPath;
        scan.EntryAt(i)->FullPath(&fullPath);
        cRZFileName entryFile(fullPath);
        cRZString stem(*entryFile.GetName());
        if (stem.Strlen() != kNumberedNameLength) continue;

        cRZString digits(stem.Data(), stem.Strlen());
        digits.Erase(0, static_cast<uint32_t>(std::strlen(kPackagePrefix)));
        const auto isDigit = [](char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; };
        if (!std::all_of(digits.mString.begin(), digits.mString.end(), isDigit)) continue;

        cRZString freeName;
        int32_t freeNumber = 0;
        FindFreePackageName(&freeName, &freeNumber);

        std::vector<cRZString> charFiles;
        std::vector<uint32_t> charIds;
        const cRZString sourceCopy(sourceDir->Data(), sourceDir->Strlen());
        FindLotCharacterPackages(&sourceCopy, &stem, &charFiles, &charIds);
        if (charFiles.size() != charIds.size()) continue;

        cRZString destPath;
        destFile.SetName(&freeName, false);
        fullPathOf(destFile, destPath);
        cRZFile::CopyPath(fullPath, destPath, 1);
        PathSetAttributes(destPath.AsInterface(), kImportedFileAttributes, true);

        cRZAutoRefCount<cITSPersistDBSegmentInfo> segInfo;
        GZCOM()->GetClassObject(kSegmentInfoClass, kSegmentInfoIid, segInfo.AsPPVoid());
        // ORIGINAL-BUG: 0x4c1b8c dereferences segInfo without checking GetClassObject's result.
        segInfo->SetFromFilePath(fullPath);
        segInfo->ChangeFlags(2, true);
        segInfo->SetFolderAndName(destPath, 1);
        persist->FlushSegmentByInfo(As<ifaces::cITSPersistDBSegmentInfo>(segInfo.Get()));

        for (size_t j = 0; j < charFiles.size(); ++j) {
            cRZString charName;
            charName.Sprintf(kCharacterNameFormat, kPackagePrefix, freeName.ToChar(), charIds[j]);
            destFile.SetName(&charName, false);
            fullPathOf(destFile, destPath);
            cRZFile::CopyPath(charFiles[j], destPath, 1);
        }
    }
    return true;
}

void __cdecl cTSLotCatalog::FindFreePackageName(cIGZString *name, int32_t *number)
{
    cRZString folder;
    appinit::GetAppOptionText(kLotsFolderOption, &folder, 1, 0, -1);
    cRZFileName file;
    file.SetDrivePath(&folder, false);
    {
        cRZString extension(kPackageExtension);
        file.SetExtension(&extension, false);
    }
    for (int32_t i = 1;; ++i) {
        name->Sprintf(kPackageNameFormat, kPackagePrefix, i);
        {
            cRZString text(name->Data(), name->Strlen());
            file.SetName(&text, false);
        }
        alignas(cRZString) unsigned char storage[sizeof(cRZString)];
        cRZString *path = file.GetFullPath(reinterpret_cast<cRZString *>(storage));
        const bool exists = cRZFile::PathExists(*path);
        path->~cRZString();
        if (!exists) {
            *number = i;
            return;
        }
    }
}

void __cdecl cTSLotCatalog::PostCatalogMessage(uint32_t type)
{
    cRZAutoRefCount<cIGZMessage2> message(new cRZMessage2Standard); // null when the allocation failed
    if (!message) return;
    message->SetType(type);
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(message.Get(), false);
}

// ---- cTSLotCatalog's adapters ----

using CatalogAdapters = cTSLotCatalogAdapters;

CatalogAdapters::Self *__fastcall CatalogAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

bool __fastcall CatalogAdapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::QueryInterface(riid, out);
}

uint32_t __fastcall CatalogAdapters::GetClassID(Self *self, void *) { return self->Self::GetClassID(); }
bool __fastcall CatalogAdapters::Init(Face *face, void *) { return static_cast<Self *>(face)->Self::Init(); }
bool __fastcall CatalogAdapters::Shutdown(Face *face, void *) { return static_cast<Self *>(face)->Self::Shutdown(); }

uint32_t __fastcall CatalogAdapters::GetLotCount(Face *face, void *, bool secondList)
{
    return static_cast<Self *>(face)->Self::GetLotCount(secondList);
}

cITSLotCatalogEntry *__fastcall CatalogAdapters::GetLot(Face *face, void *, bool secondList, uint32_t index)
{
    return static_cast<Self *>(face)->Self::GetLot(secondList, index);
}

void __fastcall CatalogAdapters::RemoveEntry(Face *face, void *, cITSLotCatalogEntry *entry)
{
    static_cast<Self *>(face)->Self::RemoveEntry(entry);
}

bool __fastcall CatalogAdapters::AddNeighborhoodLot(Face *face, void *, uint32_t lotNumber)
{
    return static_cast<Self *>(face)->Self::AddNeighborhoodLot(lotNumber);
}

void __fastcall CatalogAdapters::WriteLotPackage(Self *self, void *, ifaces::cITSLotInfo *lot, cRZString *packageName)
{
    self->WriteLotPackage(lot, packageName);
}

bool __fastcall CatalogAdapters::ImportLotPackages(Face *face, void *, cIGZString *sourceDir)
{
    return static_cast<Self *>(face)->Self::ImportLotPackages(sourceDir);
}

void __fastcall CatalogAdapters::GetFreePackageName(Face *face, void *, cIGZString *name, int32_t *number)
{
    static_cast<Self *>(face)->Self::GetFreePackageName(name, number);
}

void __fastcall CatalogAdapters::GetCharacterName(Face *face, void *, cIGZString *character, uint32_t id,
                                                  cIGZString *out)
{
    static_cast<Self *>(face)->Self::GetCharacterName(character, id, out);
}

bool __fastcall CatalogAdapters::CopyLotToPackage(Face *face, void *, uint32_t lotNumber, uint32_t sourceGroup,
                                                  uint32_t packageGroup, ifaces::cIGZPersistDBSegment *package)
{
    return static_cast<Self *>(face)->Self::CopyLotToPackage(lotNumber, sourceGroup, packageGroup, package);
}

bool __fastcall CatalogAdapters::PlaceLot(Face *face, void *, bool secondList, bool keepListed, uint32_t index,
                                          bool temporary, ifaces::cITSLotInfo **lot, cITSFamily **family)
{
    return static_cast<Self *>(face)->Self::PlaceLot(secondList, keepListed, index, temporary, lot, family);
}

bool __fastcall CatalogAdapters::ImportLotFamily(Self *self, void *, cITSLotCatalogEntry *entry,
                                                 ifaces::cITSPersistDBSegmentWithRollback *lotFile,
                                                 uint32_t lotGroup, cITSFamily **familyOut)
{
    return self->ImportLotFamily(entry, lotFile, lotGroup, familyOut);
}

bool __fastcall cTSLotResourceFilterAdapters::IsKeyIncluded(cTSLotResourceFilter *self, void *, const uint32_t *key)
{
    return self->cTSLotResourceFilter::IsKeyIncluded(key);
}

bool __fastcall CatalogAdapters::CopyPackageToLot(Face *face, void *, uint32_t lotNumber, uint32_t packageGroup,
                                                  uint32_t lotGroup, ifaces::cIGZPersistDBSegment *lotFile)
{
    return static_cast<Self *>(face)->Self::CopyPackageToLot(lotNumber, packageGroup, lotGroup, lotFile);
}

bool __fastcall CatalogAdapters::CopyFamilyToPackage(Face *face, void *, uint32_t familyId, uint32_t sourceGroup,
                                                     uint32_t packageGroup, ifaces::cIGZPersistDBSegment *package,
                                                     Face::IdList *ids, Face::IdList *resolved)
{
    return static_cast<Self *>(face)->Self::CopyFamilyToPackage(familyId, sourceGroup, packageGroup, package, ids,
                                                                resolved);
}

bool __fastcall CatalogAdapters::HasLot(Self *self, void *, uint32_t lotId) { return self->HasLot(lotId); }
void __fastcall CatalogAdapters::SortLists(Self *self, void *) { self->SortLists(); }

void __fastcall CatalogAdapters::RemoveLot(Self *self, void *, uint32_t lotId, bool deleteData)
{
    self->RemoveLot(lotId, deleteData);
}

bool __fastcall CatalogAdapters::AddEntry(Self *self, void *, uint32_t lotId, const char *packageName, bool secondList,
                                          bool sort)
{
    return self->AddEntry(lotId, packageName, secondList, sort);
}

bool __fastcall CatalogAdapters::AddLotPackage(Self *self, void *, uint32_t lotId, bool sort)
{
    return self->AddLotPackage(lotId, sort);
}

void __fastcall CatalogAdapters::ScanLotPackages(Face *face, void *)
{
    static_cast<Self *>(face)->Self::ScanLotPackages();
}

void __fastcall CatalogAdapters::DeleteLotData(Self *self, void *, uint32_t lotId) { self->DeleteLotData(lotId); }

// ---- cTSLotCatalogEntry ----

cTSLotCatalogEntry::~cTSLotCatalogEntry() noexcept = default;

bool cTSLotCatalogEntry::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid != kInterfaceId) return rz::cRZUnknown::QueryInterface(riid, out);
    *out = static_cast<cITSLotCatalogEntry *>(this);
    AddRef();
    return true;
}

uint32_t cTSLotCatalogEntry::AddRef() { return rz::cRZUnknown::AddRef(); }
uint32_t cTSLotCatalogEntry::Release() { return rz::cRZUnknown::Release(); }

void cTSLotCatalogEntry::SetIndex(int32_t index) { mIndex = index; }
void cTSLotCatalogEntry::SetBaseLotInfo(cITSBaseLotInfo *info) { mBaseInfo.Assign(info); }
void cTSLotCatalogEntry::SetFamily(cITSFamily *family) { mFamily.Assign(family); }
void cTSLotCatalogEntry::SetPicture(cIGZUnknown *picture) { mPicture.Assign(picture); }
void cTSLotCatalogEntry::SetValue(int32_t value) { mValue = value; }
void cTSLotCatalogEntry::SetThumbnail(cIGZUnknown *thumbnail) { mThumbnail.Assign(thumbnail); }
void cTSLotCatalogEntry::SetSortRank(uint16_t rank) { mSortRank = rank; }
int32_t cTSLotCatalogEntry::GetIndex() { return mIndex; }
cITSBaseLotInfo *cTSLotCatalogEntry::GetBaseLotInfo() { return mBaseInfo.Get(); }
cITSFamily *cTSLotCatalogEntry::GetFamily() { return mFamily.Get(); }
cIGZUnknown *cTSLotCatalogEntry::GetPicture() { return mPicture.Get(); }
// The entry must have its record (0x4c3d20 does not check either); the catalogue sets it when it builds the entry.
cIGZString *cTSLotCatalogEntry::GetName() { return mBaseInfo->GetName(); }
int32_t cTSLotCatalogEntry::GetValue() { return mValue; }
cIGZUnknown *cTSLotCatalogEntry::GetThumbnail() { return mThumbnail.Get(); }
uint16_t cTSLotCatalogEntry::GetSortRank() { return mSortRank; }
void cTSLotCatalogEntry::SetLotId(uint32_t lotId) { mLotId = lotId; }
uint32_t cTSLotCatalogEntry::GetLotId() { return mLotId; }

// ---- adapters (the RVA hooks) ----

using EntryAdapters = cTSLotCatalogEntryAdapters;

EntryAdapters::Self *__fastcall EntryAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

bool __fastcall EntryAdapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::QueryInterface(riid, out);
}

void __fastcall EntryAdapters::SetSortRank(cITSLotCatalogEntry *face, void *, uint16_t rank)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::SetSortRank(rank);
}

cIGZString *__fastcall EntryAdapters::GetName(cITSLotCatalogEntry *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetName();
}
