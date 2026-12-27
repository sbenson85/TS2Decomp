// cTSGameStateController: neighbourhoods as files. How one is made (CreateNeighborhood), how a new main neighbourhood gets
// the people every main neighbourhood starts with, and how the tutorial's is put back.
#include "ts/cTSGameStateController.h"
#include "ts/cTSGameStateControllerParts.h"

#include "app/AppInit.h"
#include "app/ReportBlockers.h" // CreateDirectories
#include "app/SpecialFolders.h" // EnsureDirectory
#include "gz/cGZBuffer.h"
#include "gz/cGZGimexFactory.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZPersistResource.h"
#include "rz/DirectoryScan.h"
#include "rz/PathFileOps.h"
#include "rz/StaticGetters.h"
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "rz/cRZIniFile.h" // SplitOff
#include "sg/SgSystemService.h"
#include "sg/cITSSGSystem.h"
#include "ts/TSNeighborhoodPaths.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSFamilyRelationshipArray.h"
#include "ts/cTSNHoodOccupantManager.h"
#include "ts/cTSNHoodTerrain.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborGeneticDataTable.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSNeighborhoodConstants.h"
#include "ts/cTSNeighborhoodGroupData.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSNeighborhoodManager.h"
#include "ts/cTSObjectFolder.h"
#include "ts/cTSObjectFolderParts.h" // PackageKeyFilter
#include "ts/cTSObjectSelector.h"
#include "ts/cTSObjectTypeAttributeManager.h"
#include "ts/cTSPersistGroupIDTranslation.h"
#include "ts/cTSProductInfo.h"
#include "ts/cTSRelationshipEntry.h"
#include "ts/cTSRelationshipTable.h"
#include "ts/cTSSimSystem.h"

#include <list>
#include <set>
#include <vector>

using namespace gsc;

namespace {

constexpr uint32_t kDriveAndDirectory = 3; // cRZFileName::Assemble
constexpr uint32_t kDefaultInstance = 1;   // of the resources a neighbourhood has once in its package

constexpr uint32_t kPackedFileClass = 0x086d4a89; // cGZDBSegmentPackedFile
constexpr uint32_t kGroupTranslationClass = 0xedbf32a7;
constexpr uint32_t kGroupTranslationIid = 0x0dbf32ca;
constexpr uint32_t kImageFactoryClass = 0xa2ffb5d3;
constexpr uint32_t kImageFactoryIid = 0x02ffbb60;
constexpr uint32_t kGroupDataClass = 0xf05f6b60;
constexpr uint32_t kGroupDataIid = 0xf05f6b5a;
constexpr uint32_t kTerrainClass = 0xabcb5da4; // these are resource types too
constexpr uint32_t kTerrainIid = 0xabcb5d7a;
constexpr uint32_t kOccupantManagerClass = 0xabd0dc63;
constexpr uint32_t kOccupantManagerIid = 0x6bd0dc57;
constexpr uint32_t kObjectTypeAttributesClass = 0x54415454; // 'TATT'
constexpr uint32_t kObjectTypeAttributesIid = 0x2c97cc10;
constexpr uint32_t kGeneticTableClass = 0x2c310f46;
constexpr uint32_t kGeneticTableIid = 0xec2391bf;

// More of the types a main neighbourhood's people are stored as.
constexpr uint32_t kPersonDataType = 0xaace2efb;
constexpr uint32_t kFamilyType = 0x46414d49;    // 'FAMI'
constexpr uint32_t kTextTableType = 0x53545223; // 'STR#'
constexpr uint32_t kGeneticDataType = 0xebfee33f;
constexpr uint32_t kSaveGameInfoType = 0xebfee342;

constexpr uint32_t kAllGroups = 0xffffffff; // SetGroupTranslation: those without a rule of their own

// AddAppOption's group of the folders of the neighbourhood that is made.
constexpr uint32_t kNeighborhoodFolderOptions = 0x2ced4743;

constexpr const char *kMainPackageSuffix = "_Neighborhood";
constexpr const char *kSharedNeighborhood = "N001"; // the game's own one that every main neighbourhood has the people of

using FamilyIds = std::vector<int16_t, GZServiceAllocator<int16_t>>;
using SegmentList = cTSGameStateController::SegmentList;

template <class T> cRZAutoRefCount<T> NewObject(uint32_t classId, uint32_t iid)
{
    cRZAutoRefCount<T> object;
    GZCOM()->GetClassObject(classId, iid, object.AsPPVoid());
    return object;
}

// The resource takes the place of what `out` holds; null and false when there is none.
template <class T> bool LoadResource(const cGZPersistResourceKey &key, uint32_t iid, cRZAutoRefCount<T> *out)
{
    return PersistSystem()->GetResource(&key.type, iid, out->AsPPVoid(), 0, 0) != 0;
}

// ---- Packages ----

void ReopenPackage(const cRZString &folder, const cRZString &name)
{
    cITSPersistSystem *const persist = PersistSystem();
    cRZAutoRefCount<cIGZPersistDBSegment> package;
    As<cITSPersistOpenSegmentView>(persist)->OpenSegment(kPersistDBSegmentIid, package.AsPPVoid(), 1, &folder, &name, 1,
                                                         1);
    persist->ReopenSegment(package.Get());
}

void FindPackages(DirectoryScan *scan)
{
    const cRZString pattern("*.package");
    scan->SetPattern(&pattern, true);
}

void ReopenPackagesIn(cRZString *folder)
{
    folders::EnsureDirectory(folder);
    DirectoryScan scan(folder, false, false, false);
    FindPackages(&scan);
    for (uint32_t i = 0; i < scan.mCount; ++i) {
        const dscan::Entry *const entry = scan.EntryAt(i);
        if (!(entry->mKind & dscan::kFile)) continue;
        cRZString path;
        entry->FullPath(&path);
        cRZFileName file(path);
        const cRZString name(*file.GetNameSplit());
        file.Assemble(kDriveAndDirectory);
        ReopenPackage(file.mFull, name);
    }
}

// ---- The people every main neighbourhood starts with ----

// The kinds of people that belong to no family of the player.
bool IsSharedFamily(uint32_t id) { return id == kDefaultFamily || id == kTownieFamily || id == kUnidentifiedFamily7ffc; }

// What is stored about the shared people goes to the package of the neighbour manager. False when a package is missing.
bool CopySharedPeople(cITSNeighborManager *neighbors, uint32_t group, const cRZString &folder, cRZString packageName)
{
    cITSPersistSystem *const persist = PersistSystem();
    const auto source = NewObject<cIGZPersistDBSegment>(kPackedFileClass, kPersistDBSegmentIid);
    cRZAutoRefCount<cIGZPersistDBSegment> target;
    const cGZPersistResourceKey key = neighbors->GetPersistFace()->GetKey();
    persist->FindSegment(&key.type, kPersistDBSegmentIid, target.AsPPVoid());
    if (!source || !target) return false;

    const auto translation = NewObject<cITSPersistGroupIDTranslation>(kGroupTranslationClass, kGroupTranslationIid);
    translation->SetGroupTranslation(persist->GetGroupIdForPath(&packageName), group);
    translation->SetGroupTranslation(kAllGroups, group);
    const cRZAutoRefCount<objectfolder::PackageKeyFilter> filter(new objectfolder::PackageKeyFilter);
    filter->mTypes = {kNeighborManagerClass,
                      kPersonDataType,
                      kFamilyType,
                      cTSRelationshipEntry::kClassId,
                      cTSRelationshipTable::kClassId,
                      kTextTableType,
                      kGeneticTableClass,
                      kGeneticDataType,
                      kSaveGameInfoType};

    const cRZString path(folder.mString + packageName.mString + kPackageExtension);
    if (!cRZFile::PathExists(path)) return false;
    source->SetPath(path);
    source->Init();
    if (!source->Open(true, false)) return false;
    persist->CopySegmentResources(target.Get(), source.Get(), translation->GetKeyTranslation(), filter.Get());
    source->Close();
    persist->RegisterSegment(target.Get());
    return true;
}

// The packages of the characters are named after the neighbourhood: `prefix` takes the place of the shared one's.
void RenameCharacterPackages(DirectoryScan *scan, const cRZString &folder, const cRZString &prefix)
{
    FindPackages(scan);
    for (uint32_t i = 0; i < scan->mCount; ++i) {
        cRZString path;
        scan->EntryAt(i)->FullPath(&path);
        cRZFileName file(path);
        cRZString name;
        file.GetFileName(&name);
        cRZString sharedPrefix;
        rzini::SplitOff(name, "_", sharedPrefix);
        cRZFile::MovePath(path, cRZString(folder.mString + prefix.mString + "_" + name.mString));
    }
}

// Opens the packages of the characters and gives their groups.
std::set<uint32_t> OpenCharacterPackages(DirectoryScan *scan)
{
    cITSPersistSystem *const persist = PersistSystem();
    std::set<uint32_t> groups;
    FindPackages(scan);
    for (uint32_t i = 0; i < scan->mCount; ++i) {
        cRZString path;
        scan->EntryAt(i)->FullPath(&path);
        cRZFileName file(path);
        cRZString name(*file.GetName());
        file.Assemble(kDriveAndDirectory);
        cRZFileName::NormaliseSeparators(&file.mFull, '/');
        cRZAutoRefCount<cIGZPersistDBSegment> package;
        As<cITSPersistOpenSegmentView>(persist)->OpenSegmentFromValues(kPersistDBSegmentIid, package.AsPPVoid(), 1,
                                                                       file.mFull.ToChar(), name.ToChar(), 1, 1);
        persist->ReopenSegment(package.Get());
        groups.insert(persist->GetGroupIdForPath(&name));
    }
    return groups;
}

// A character's definition is shown as its name and the name in the catalogue.
void NameCharacter(cITSObjectFolder *definitions, uint32_t group)
{
    FolderObjectSet loaded;
    definitions->LoadGroupObjects(group, &loaded, false);
    if (loaded.empty()) return;
    const cRZAutoRefCount<cITSObjectSelector> character(static_cast<cITSObjectSelector *>(*loaded.begin()));
    if (!character) return;
    cRZString catalogName;
    character->CopyCatalogName(&catalogName);
    cRZString name;
    character->GetDisplayName(&name);
    name.mString += " - ";
    name.mString += catalogName.mString;
    character->SetNameText(name.ToChar());
}

// The shared package may have families and people of a player; only the game's own ones stay, without what they knew of
// others.
void RemovePlayersPeople(cITSNeighborManager *neighbors, cITSFamilyManager *families)
{
    FamilyIds familyIds;
    families->GetFamilyIds(&familyIds);
    for (const int16_t id : familyIds) {
        cITSFamily *const family = families->GetFamily(id);
        if (!family) continue;
        if (IsSharedFamily(static_cast<uint16_t>(id))) {
            // ORIGINAL-BUG: 0xc3005a asks for the first member every time; the others still know whom they knew.
            const auto count = static_cast<int32_t>(family->CountMembers(kAllMembers));
            for (int32_t i = 0; i < count; ++i) {
                auto *const neighbor = static_cast<cITSNeighbor *>(neighbors->FindNeighborByKey(*family->GetMemberIdSlot(0)));
                if (!neighbor) continue;
                if (auto *const table = static_cast<cITSRelationshipTable *>(neighbor->GetRelationshipTable()))
                    table->Clear(true);
            }
            continue;
        }
        // ORIGINAL-BUG: 0xc3001a never ends when the first member is not among the neighbours.
        while (static_cast<int32_t>(family->CountMembers(kAllMembers)) > 0) {
            void *const neighbor = neighbors->FindNeighborByKey(*family->GetMemberIdSlot(0));
            if (!neighbor) continue;
            families->RemoveNeighborFromFamily(neighbor, family);
            neighbors->RemoveNeighbor(neighbor);
        }
        if (id == 0) continue;
        family->SetHomeLot(0);
        families->RemoveFamily(family);
    }
    families->RemoveEmptyFamilies();

    std::list<cITSNeighbor *> strays;
    for (int16_t id = neighbors->NextNeighborId(0, 1); id != 0; id = neighbors->NextNeighborId(id, 1)) {
        auto *const neighbor = static_cast<cITSNeighbor *>(neighbors->GetNeighbor(id, 1));
        if (neighbor && neighbor->IsPersonDataFlagged() && !IsSharedFamily(neighbor->GetAttribute(kFamilyAttribute)))
            strays.push_back(neighbor);
    }
    for (cITSNeighbor *const neighbor : strays) neighbors->RemoveNeighbor(neighbor);
}

// ---- A neighbourhood that is made ----

// The end of the name of a neighbourhood's package that is not a main one, with a number.
const char *PackageSuffixFormat(uint32_t kind)
{
    switch (kind) {
    case kCollegeKind: return "_University%03d";
    case kDowntownKind: return "_Downtown%03d";
    case kTemplateKind: return "_Suburb%03d";
    case 5:
    case 6:
    case 7: return "_Vacation%03d";
    default: return "_DependentNeighborhood%03d";
    }
}

// The seasons of a vacation neighbourhood, one for each quarter of the year.
void SetSeasons(cITSNeighborhoodInfo *info, uint32_t first, uint32_t second, uint32_t third, uint32_t fourth)
{
    info->SetSlotValue(first, 0);
    info->SetSlotValue(second, 1);
    info->SetSlotValue(third, 2);
    info->SetSlotValue(fourth, 3);
}

// What CreateNeighborhood works with: what was asked for, and the parts of the neighbourhood as they are made.
struct NewNeighborhood {
    explicit NewNeighborhood(cITSNewNeighborhoodSpecification *specification)
        : name(*specification->GetName()), terrainFile(*specification->GetTerrainFile()),
          description(*specification->GetDescription()), thumbnail(specification->GetThumbnail()),
          terrainType(*specification->GetTerrainType()), kind(specification->GetKind()),
          category(specification->GetCategory()), source(specification->GetTemplate())
    {
    }

    bool IsMain() const { return kind == kMainKind; }
    // The key of a resource in this neighbourhood's package, and of one that all of the same main one share.
    cGZPersistResourceKey KeyOf(uint32_t type, uint32_t instance) const { return {type, group, instance, 0}; }
    cGZPersistResourceKey SharedKeyOf(uint32_t type) const { return {type, mainGroup, 0, 0}; }

    void MakeFolders();
    void ChoosePackage();
    void CopyTemplate();
    void FillInfo();
    void SaveThumbnail();
    void MakeContents(cITSGlobals *globals);
    void MakeTerrain(cITSGlobals *globals, cITSObjectFolder *definitions);
    void MakePeople(cITSGlobals *globals);
    void LoadPeople(cITSGlobals *globals);

    const cRZString name;
    const cRZString terrainFile;
    const cRZString description;
    cIGZUnknown *const thumbnail; // may be null
    cRZString terrainType;
    const uint32_t kind;
    int32_t category;
    const cRZAutoRefCount<cITSNeighborhoodInfo> source; // the template it is copied from; may be null

    cRZString prefix; // of its files and folders; the same as its main neighbourhood's
    cRZString folder;
    cRZString packageName;
    uint32_t group = 0;
    uint32_t mainGroup = 0;
    cRZAutoRefCount<cIGZPersistDBSegment> package;
    cRZAutoRefCount<cITSNeighborhoodInfo> info;
};

void NewNeighborhood::MakeFolders()
{
    BuildNeighborhoodPath(&prefix, &folder, true, -1);
    appbase::CreateDirectories(&folder);
    cRZString lots;
    BuildNeighborhoodLotsPath(&prefix, &lots, true, -1);
    appbase::CreateDirectories(&lots);
    cRZString characters;
    BuildNeighborhoodCharactersPath(&prefix, &characters, true, -1);
    appbase::CreateDirectories(&characters);
    const cRZString relative(prefix.mString + "/");
    appinit::AddAppOption(kNeighborhoodFolderOptions, 0, nullptr, 0, -1);
    appinit::AddAppOption(kNeighborhoodFolderOptions, kUserFolderOption, relative.ToChar(), 0, -1);
}

// A main neighbourhood's package has a fixed name, any other the first number that is free.
void NewNeighborhood::ChoosePackage()
{
    cITSPersistSystem *const persist = PersistSystem();
    if (IsMain()) {
        packageName.mString = prefix.mString + kMainPackageSuffix;
        group = mainGroup = persist->GetGroupIdForPath(&packageName);
        category = cTSProductInfo::RunningProduct();
    } else {
        cRZString mainPackage(prefix.mString + kMainPackageSuffix);
        const char *const format = PackageSuffixFormat(kind);
        int32_t number = 1;
        do {
            cRZString suffix;
            suffix.Sprintf(format, number++);
            packageName.mString = prefix.mString + suffix.mString;
        } while (cRZFile::PathExists(cRZString(folder.mString + packageName.mString + kPackageExtension)));
        mainGroup = persist->GetGroupIdForPath(&mainPackage);
        group = persist->GetGroupIdForPath(&packageName);
    }
    As<cITSPersistOpenSegmentView>(persist)->OpenSegment(kPersistDBSegmentIid, package.AsPPVoid(), 1, &folder,
                                                         &packageName, 1, 1);
}

// Everything in the template's packages goes into the new one, the info too.
void NewNeighborhood::CopyTemplate()
{
    cITSPersistSystem *const persist = PersistSystem();
    persist->LockSystem();
    SegmentList packages;
    const uint32_t templateGroup = source->AsPersistResource()->GetGroup();
    persist->GetSegmentsForGroup(templateGroup, &packages);
    const auto translation = NewObject<cITSPersistGroupIDTranslation>(kGroupTranslationClass, kGroupTranslationIid);
    translation->SetGroupTranslation(templateGroup, group);
    for (const auto &from : packages)
        persist->CopySegmentResources(package.Get(), from.Get(), translation->GetKeyTranslation(), nullptr);
    persist->RegisterSegment(package.Get());
    persist->UnlockSystem();

    LoadResource(KeyOf(kNeighborhoodInfoClass, kDefaultInstance), kNeighborhoodInfoIid, &info);
    info->SetTextD(source->GetFilePrefix()->ToChar());
    info->SetNumber(-1);
    switch (kind) {
    case 5: SetSeasons(info.Get(), 0, 0, 2, 2); break;
    case 6: SetSeasons(info.Get(), 2, 2, 3, 3); break;
    case 7: SetSeasons(info.Get(), 1, 1, 1, 1); break;
    }
}

void NewNeighborhood::FillInfo()
{
    info->SetFilePrefix(prefix.ToChar());
    info->SetName(name.ToChar());
    if (description.Strlen() != 0) info->SetDescription(description.ToChar());
    info->SetKind(kind);
    info->SetCategory(category);
    info->SetFieldAC(kind == kDowntownKind);
    info->AsPersistResource()->SetGroup(group);
}

// The picture for the chooser is a file beside the package.
void NewNeighborhood::SaveThumbnail()
{
    constexpr uint32_t kPngFormat = 4;
    constexpr uint32_t kQuality = 90;
    constexpr uint32_t kWriteAccess = 2;
    cRZAutoRefCount<cIGZGimexFactory> images;
    if (!GZCOM()->GetClassObject(kImageFactoryClass, kImageFactoryIid, images.AsPPVoid())) return;
    cRZString path;
    appinit::GetAppOptionText(kNeighborhoodFolderOptions, &path, 1, 0, -1);
    path.mString += packageName.mString + ".png";
    const cRZAutoRefCount<cRZFile> file(new cRZFile);
    file->SetPath(path);
    if (file->Open(kWriteAccess, 1, 1))
        images->WriteStream(As<ifaces::cIGZFile>(file.Get()), kPngFormat, As<cIGZBuffer>(thumbnail), kQuality);
}

void NewNeighborhood::MakeContents(cITSGlobals *globals)
{
    auto neighborhood = NewObject<cITSNeighborhood>(kNeighborhoodClass, kNeighborhoodIid);
    const cGZPersistResourceKey key = KeyOf(kNeighborhoodClass, kDefaultInstance);
    if (source) {
        LoadResource(key, kNeighborhoodIid, &neighborhood);
        neighborhood->ClearMemberMap1();
        neighborhood->ClearMemberMap2();
        neighborhood->ClearMemberMap3();
    } else {
        neighborhood->GetPersistResource()->SetKey(key);
        neighborhood->SetNameText(terrainType.ToChar());
    }
    const auto groupData = NewObject<cITSNeighborhoodGroupData>(kGroupDataClass, kGroupDataIid);
    groupData->Add(info.Get(), neighborhood.Get());
    globals->SetUnidentified34(groupData.Get());
    globals->SetNeighborhood(neighborhood.Get());
}

void NewNeighborhood::MakeTerrain(cITSGlobals *globals, cITSObjectFolder *definitions)
{
    auto terrain = NewObject<cITSNHoodTerrain>(kTerrainClass, kTerrainIid);
    auto occupants = NewObject<cITSNHoodOccupantManager>(kOccupantManagerClass, kOccupantManagerIid);
    auto attributes = NewObject<cITSObjectTypeAttributeManager>(kObjectTypeAttributesClass, kObjectTypeAttributesIid);
    const cGZPersistResourceKey terrainKey = KeyOf(kTerrainClass, 0);
    const cGZPersistResourceKey occupantsKey = KeyOf(kOccupantManagerClass, 0);
    const cGZPersistResourceKey attributesKey = KeyOf(kObjectTypeAttributesClass, kDefaultInstance);
    if (source) {
        LoadResource(terrainKey, kTerrainIid, &terrain);
        LoadResource(occupantsKey, kOccupantManagerIid, &occupants);
        LoadResource(attributesKey, kObjectTypeAttributesIid, &attributes);
    } else {
        terrain->AsPersistResource()->SetKey(terrainKey);
        occupants->AsPersistResource()->SetKey(occupantsKey);
        attributes->GetPersistFace()->SetKey(attributesKey);
    }
    globals->SetNeighborhoodTerrain(terrain.Get());
    globals->SetUnidentified6C(occupants.Get());
    globals->SetObjectTypeAttributes(attributes.Get());
    definitions->CollectTagged(attributes.Get());
    if (!source) {
        static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService())->LoadDataFile(terrainFile.ToChar());
        terrain->SetTerrainType(&terrainType);
    }
}

// A main neighbourhood starts without anybody (ImportSharedNeighborhood comes later).
void NewNeighborhood::MakePeople(cITSGlobals *globals)
{
    const auto neighbors = NewObject<cITSNeighborManager>(kNeighborManagerClass, kNeighborManagerIid);
    neighbors->GetPersistFace()->SetKey(SharedKeyOf(kNeighborManagerClass));
    neighbors->RegisterMessages();
    globals->SetNeighborManager(neighbors.Get());

    const auto genetics = NewObject<cITSNeighborGeneticDataTable>(kGeneticTableClass, kGeneticTableIid);
    genetics->GetPersistResource()->SetKey(SharedKeyOf(kGeneticTableClass));
    globals->SetNeighborGeneticDataTable(genetics.Get());

    const auto families = NewObject<cITSFamilyManager>(kFamilyManagerClass, kFamilyManagerIid);
    globals->SetFamilyManager(families.Get());
    families->RegisterMessages();
    families->Load(mainGroup);

    using FamilyTies = cTSFamilyRelationshipArray;
    const auto ties = NewObject<cITSFamilyRelationshipArray>(FamilyTies::kClassId, FamilyTies::kInterfaceId);
    ties->GetPersistResource()->SetKey(SharedKeyOf(FamilyTies::kClassId));
    globals->SetUnidentified84(ties.Get());
}

// Any other neighbourhood has the people of its main one.
void NewNeighborhood::LoadPeople(cITSGlobals *globals)
{
    auto neighbors = NewObject<cITSNeighborManager>(kNeighborManagerClass, kNeighborManagerIid);
    LoadResource(SharedKeyOf(kNeighborManagerClass), kNeighborManagerIid, &neighbors);
    globals->SetNeighborManager(neighbors.Get());
    neighbors->Reload(mainGroup, 1);

    auto genetics = NewObject<cITSNeighborGeneticDataTable>(kGeneticTableClass, kGeneticTableIid);
    const cGZPersistResourceKey geneticsKey = SharedKeyOf(kGeneticTableClass);
    if (!LoadResource(geneticsKey, kGeneticTableIid, &genetics)) {
        genetics = NewObject<cITSNeighborGeneticDataTable>(kGeneticTableClass, kGeneticTableIid);
        genetics->GetPersistResource()->SetKey(geneticsKey);
    }
    globals->SetNeighborGeneticDataTable(genetics.Get());

    const auto families = NewObject<cITSFamilyManager>(kFamilyManagerClass, kFamilyManagerIid);
    globals->SetFamilyManager(families.Get());
    families->RegisterMessages();
    families->Load(mainGroup);

    using FamilyTies = cTSFamilyRelationshipArray;
    auto ties = NewObject<cITSFamilyRelationshipArray>(FamilyTies::kClassId, FamilyTies::kInterfaceId);
    const cGZPersistResourceKey tiesKey = SharedKeyOf(FamilyTies::kClassId);
    if (!LoadResource(tiesKey, FamilyTies::kInterfaceId, &ties)) {
        ties = NewObject<cITSFamilyRelationshipArray>(FamilyTies::kClassId, FamilyTies::kInterfaceId);
        ties->GetPersistResource()->SetKey(tiesKey);
    }
    globals->SetUnidentified84(ties.Get());
}

// The neighbourhood of the game whose contents the new one gets (null: none): the first college or downtown, and of the
// other kinds the one with the same category.
cITSNeighborhoodInfo *FindContents(cITSNeighborhoodManager *neighborhoods, cITSNeighborhoodInfo *info)
{
    OwnedRefVector candidates;
    const uint32_t kind = info->GetKind();
    if (!neighborhoods->Filter(&candidates, kind, -1)) return nullptr;
    const bool byCategory = kind == kTemplateKind || info->IsKind567();
    const char *const firstPrefix = kind == kCollegeKind ? "U001" : kind == kDowntownKind ? "D001" : "";
    cITSNeighborhoodInfo *found = nullptr;
    for (void **entry = candidates.mFirst; entry != candidates.mLast; ++entry) {
        auto *const candidate = static_cast<cITSNeighborhoodInfo *>(*entry);
        if (byCategory) {
            if (candidate->GetCategory() == info->GetCategory()) return candidate;
        } else {
            found = candidate; // without the first one, the last there is
            if (candidate->GetFilePrefix()->IsEqual(firstPrefix, uint32_t(-1), true)) break;
        }
    }
    return found;
}

} // namespace

bool cTSGameStateController::CreateNeighborhood(cITSNewNeighborhoodSpecification *specification)
{
    NewNeighborhood made(specification);
    cITSGlobals *const globals = TSGlobals();
    auto *const neighborhoods = As<cITSNeighborhoodManager>(globals->GetNeighborhoodManager());
    auto *const definitions = As<cITSObjectFolder>(globals->GetObjectDefTable());
    const uint32_t mode = GetModeId();
    if (mode == kModeNeighborhood || mode == kModeLeavingLot ||
        (mode == kModeInstallingTemplate && !mInstallingTemplates)) {
        LeaveNeighborhood();
        UnloadNeighborhood(3);
    }

    if (made.IsMain()) {
        neighborhoods->NextFreeName(&made.prefix);
        if (made.source) return false;
    } else {
        made.prefix.Copy(*mPreviousNeighborhoodInfo->GetFilePrefix());
    }
    made.MakeFolders();
    made.ChoosePackage();
    made.info = NewObject<cITSNeighborhoodInfo>(kNeighborhoodInfoClass, kNeighborhoodInfoIid);
    if (made.source) made.CopyTemplate();
    made.FillInfo();
    neighborhoods->Add(made.info.Get());
    if (made.thumbnail) made.SaveThumbnail();

    made.MakeContents(globals);
    made.MakeTerrain(globals, definitions);
    if (made.IsMain()) made.MakePeople(globals);
    else made.LoadPeople(globals);
    mNeighborhoodInfo = made.info;

    const MessageRef added = NewMessage(kMsgNeighborhoodAdded);
    added->SetString(new cRZString(made.prefix));
    Send(added);

    const cRZAutoRefCount<cITSSimSystem> simSystem(static_cast<cITSSimSystem *>(GetCachedSingletonC()));
    auto *const constants = static_cast<cTSConstantsClient *>(simSystem->GetNeighborhoodConstants());
    if (!constants->GetFlag()) constants->Load();

    const MessageRef import = NewMessage(kMsgImportStep);
    import->SetData1(made.IsMain());
    import->SetData2(kImportBegin);
    if (!made.IsMain()) {
        cITSNeighborhoodInfo *const contents =
            made.source ? made.source.Get() : FindContents(neighborhoods, made.info.Get());
        if (contents) import->SetIGZUnknown(contents);
        import->SetData3(bool(made.source)); // with its lots
    }
    Post(import);

    const int32_t category = mNeighborhoodInfo->GetCategory();
    const uint32_t kind = mNeighborhoodInfo->GetKind();
    if (neighborhoods->CountNamed(made.prefix.ToChar(), kind, category) == 1)
        Settings().Set("neighborhoodEPJustInstalled", gz::AnyUint32(category));
    return true;
}

void cTSGameStateController::ImportSharedNeighborhood()
{
    cITSGlobals *const globals = TSGlobals();
    auto *const definitions = As<cITSObjectFolder>(globals->GetObjectDefTable());
    auto *const neighbors = As<cITSNeighborManager>(globals->GetNeighborManager());
    auto *const families = As<cITSFamilyManager>(globals->GetFamilyManager());

    const cRZString shared(kSharedNeighborhood);
    const cRZString prefix(*GetNeighborhoodInfo()->GetFilePrefix());
    // DEVIATION(dead): <0xc2f6d8> the original also builds the shared neighbourhood's user folder, and does not use it.
    cRZString sharedFolder;
    BuildNeighborhoodPath(&shared, &sharedFolder, false, 1);
    cRZString sharedCharacters;
    BuildNeighborhoodCharactersPath(&shared, &sharedCharacters, false, 1);
    cRZString characters;
    BuildNeighborhoodCharactersPath(&prefix, &characters, true, -1);
    const uint32_t group = neighbors->GetPersistFace()->GetGroup();
    if (!CopySharedPeople(neighbors, group, sharedFolder, cRZString(shared.mString + kMainPackageSuffix))) return;

    CopyDirectoryTree(&sharedCharacters, &characters, true);
    {
        DirectoryScan scan(&characters, false, false, false);
        RenameCharacterPackages(&scan, characters, prefix);
        for (const uint32_t characterGroup : OpenCharacterPackages(&scan)) NameCharacter(definitions, characterGroup);
    }

    neighbors->Reload(group, 1);
    families->Load(group);
    cRZAutoRefCount<cITSNeighborGeneticDataTable> genetics;
    LoadResource({kGeneticTableClass, group, 0, 0}, kGeneticTableIid, &genetics);
    if (genetics) globals->SetNeighborGeneticDataTable(genetics.Get());
    RemovePlayersPeople(neighbors, families);
}

void cTSGameStateController::RestoreTutorialNeighborhood()
{
    if (GetModeId() != kModeNeighborhood) return;
    if (!GetNeighborhoodInfo() || GetNeighborhoodInfo()->MatchesName(kTutorial)) return;
    cRZString gameRoot;
    appinit::GetAppOptionText(kGameFolderOption, &gameRoot, 1, 0, -1);
    cRZString userRoot;
    appinit::GetAppOptionText(kUserFolderOption, &userRoot, 1, 0, -1);
    if (gameRoot.mString == userRoot.mString) return;

    auto *const neighborhoods = As<cITSNeighborhoodManager>(TSGlobals()->GetNeighborhoodManager());
    neighborhoods->Remove(neighborhoods->GetByName(kTutorial));
    cRZString folder;
    BuildNeighborhoodPathFromChars(kTutorial, &folder, true, -1);
    PrepareTreeForDelete(&folder, 2, true);
    RemoveDirectoryPath(&folder, true);
    cRZString gameFolder;
    BuildNeighborhoodPathFromChars(kTutorial, &gameFolder, false, -1);
    CopyDirectoryTree(&gameFolder, &folder, true);

    const auto info = NewObject<cITSNeighborhoodInfo>(kNeighborhoodInfoClass, kNeighborhoodInfoIid);
    info->SetFilePrefix(kTutorial);
    info->SetName(kTutorial);
    info->SetNumber(0);
    neighborhoods->Add(info.Get());

    cRZString lots;
    BuildNeighborhoodLotsPathFromChars(kTutorial, &lots, true, -1);
    ReopenPackagesIn(&lots);
    cRZString characters;
    BuildNeighborhoodCharactersPathFromChars(kTutorial, &characters, true, -1);
    ReopenPackagesIn(&characters);
    BuildNeighborhoodPathFromChars(kTutorial, &folder, true, -1);
    ReopenPackage(folder, cRZString((std::string(kTutorial) + kMainPackageSuffix).c_str()));
}

bool cTSGameStateController::RemoveLot(cITSLotInfo *lot)
{
    if (!lot) return false;
    cITSNeighborhood *const neighborhood = TSGlobals()->GetNeighborhood();
    return neighborhood && neighborhood->RemoveLot(lot->GetLotNumber());
}

bool __fastcall cTSGameStateControllerAdapters::CreateNeighborhood(cTSGameStateController *self, void *,
                                                                   cITSNewNeighborhoodSpecification *specification)
{
    return self->CreateNeighborhood(specification);
}

void __fastcall cTSGameStateControllerAdapters::ImportSharedNeighborhood(cTSGameStateController *self, void *)
{
    self->ImportSharedNeighborhood();
}

void __fastcall cTSGameStateControllerAdapters::RestoreTutorialNeighborhood(cTSGameStateController *self, void *)
{
    self->RestoreTutorialNeighborhood();
}

bool __fastcall cTSGameStateControllerAdapters::RemoveLot(cTSGameStateController *self, void *, cITSLotInfo *lot)
{
    return self->RemoveLot(lot);
}
