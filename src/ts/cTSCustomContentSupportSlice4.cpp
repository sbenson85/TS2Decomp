// cTSCustomContentSupport: preparing a lot for upload (slot 13): the lot copied to a package of its own, the custom content it
// uses listed, and both described in an XML file for the web site. Its family and people are packed in
// cTSCustomContentSupportSlice3.cpp. RVAs are 1.18.0.187.
#include "ts/cTSCustomContentSupport.h"

#include "cas/cTSMaterialCatalog.h"
#include "cas/cTSModelMaterialEntry.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/SimServiceC.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cTSObject.h"
#include "rz/PathFileOps.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters.h"    // GZCOM, GetWorldDB
#include "rz/StaticGetters2.h"
#include "simantics/ServiceRefVector.h"
#include "simantics/cEdithObjectModule.h"
#include "ts/cEdithObjectDefinition.h"
#include "ts/cITSDataTables.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSBusinessInfo.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSCustomContentSupportUpload.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSLotCatalog.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSSimulator.h"
#include "ts/cTSString.h"
#include "ts/cTSWantSimulator.h"
#include "world/WorldCatalog.h"
#include "world/cPartitionManager.h"
#include "world/cWorldDB.h"
#include "world/cWorldRoof.h"
#include "world/cWorldTerrain.h"

#include <algorithm>
#include <cctype>

using namespace custom_content;

namespace {

constexpr uint32_t kObjectFileRefClass = 0x0b54e37d; // cTSObjectFileRef
constexpr uint32_t kSimulatorClass = 0x53494d49;     // 'SIMI', cTSSimulator
constexpr uint32_t kBusinessType = 0x104f6a6e;       // cTSBusinessInfo resources: one for a lot, under its number

// What cITSCatalog::FindPattern tells patterns apart by.
enum PatternTable : uint32_t { kWallPatterns = 0, kFloorPatterns = 1 };

// ---- the packages of what a lot is built of ----

// Lists the packages of the catalogue's products.
class ProductPackages {
public:
    ProductPackages(cITSCatalog *catalog, ContentByPackage *contents) : mCatalog(catalog), mContents(contents) {}

    // Nothing for a product the catalogue has no known package for, or for none.
    void Add(ContentType type, cIProductMaterial *product) const
    {
        ContentRecord record;
        record.mType = type;
        if (mCatalog->FindFirstKnownSegment(product, record.mResource.AsPPVoid()))
            mContents->insert({record.mResource.Get(), record});
    }

private:
    cITSCatalog *mCatalog;
    ContentByPackage *mContents;
};

// The fence with this id: one of its own, or a half wall's.
cIFenceProduct *FindFence(cITSCatalog *catalog, uint32_t id)
{
    if (void *const fence = catalog->FindFenceByKey(id, false)) return static_cast<cIFenceProduct *>(fence);
    return static_cast<cIHalfWallProduct *>(catalog->FindHalfWallByKey(id));
}

void AddWallContents(nTSWorld::cIPartitionManager *walls, cITSCatalog *catalog, const ProductPackages &packages)
{
    const uint32_t wallCount = walls->SegmentCount();
    for (uint32_t i = 0; i < wallCount; ++i) {
        const nTSWorld::WallSegment wall = walls->GetSegment(i);
        if (cIFenceProduct *const fence = FindFence(catalog, walls->GetWallId(&wall))) packages.Add(kContentFence, fence);
    }
    const uint32_t archCount = walls->UnnamedWallCount();
    for (uint32_t i = 0; i < archCount; ++i) {
        const nTSWorld::WallSegment arch = walls->GetUnnamedWall(i);
        if (void *const product = catalog->FindFenceArchByKey(walls->UnnamedWallId(&arch), false))
            packages.Add(kContentFenceArch, static_cast<cIFenceArchProduct *>(product));
    }
}

void AddTerrainContents(nTSWorld::cIWorldTerrain *terrain, cITSCatalog *catalog, const ProductPackages &packages)
{
    const uint32_t layerCount = terrain->GetPaintLayerCount();
    for (uint32_t i = 0; i < layerCount; ++i) {
        cRZString name;
        terrain->GetPaintLayerName(static_cast<uint8_t>(i), &name);
        if (terrain->UsesPaint(name))
            packages.Add(kContentTerrainPaint, static_cast<cITerrainPaintProduct *>(catalog->FindTerrainPaint(name.ToChar())));
    }
}

void AddWorldContents(nTSWorld::cIWorldDB *world, cITSCatalog *catalog, const ProductPackages &packages)
{
    nTSWorld::cIPartitionManager *const walls = world->GetPartitions();
    nTSWorld::PatternNameSet wallPatterns;
    walls->WallPatternNames(&wallPatterns);
    for (const char *const name : wallPatterns)
        packages.Add(kContentWallPattern, static_cast<cIPatternProduct *>(catalog->FindPattern(kWallPatterns, name, true)));
    nTSWorld::PatternNameSet floorPatterns;
    world->GetPatternNames(&floorPatterns);
    for (const char *const name : floorPatterns)
        packages.Add(kContentFloorPattern, static_cast<cIPatternProduct *>(catalog->FindPattern(kFloorPatterns, name, true)));
    const uint32_t roofPattern = static_cast<nTSWorld::cIWorldRoof *>(world->GetRoofs())->GetRoofPattern();
    packages.Add(kContentRoofPattern, static_cast<cIRoofPatternProduct *>(catalog->FindRoofPattern(roofPattern, true)));
    AddTerrainContents(world->GetTerrain(), catalog, packages);
    AddWallContents(walls, catalog, packages);
}

// ---- the XML file ----

void WriteNumber(cIGZXmlWriter *xml, const char *name, int32_t number)
{
    cRZString text;
    text.Sprintf("%d", number);
    WriteText(xml, name, text.ToChar());
}
void WriteFlag(cIGZXmlWriter *xml, const char *name, bool flag) { WriteText(xml, name, flag ? "true" : "false"); }

// cITSFamily's slot 61 (0x49e0d0), which ts/cTSFamily.h declares without a result: it brings the family's list of friends up to
// date and answers how many there are.
class FamilyFriendsView : public padslots::PadAfter<cIGZUnknown, 58> {
public:
    virtual int32_t UpdateFriendCount() = 0;
};

// The rewards the owner of a business has earned: the names set in their first data table.
void WriteRewards(cIGZXmlWriter *xml, cITSNeighbor *owner)
{
    constexpr int32_t kRewardTable = 1;
    cITSDataTables *const tables = owner->GetRecord(1);
    if (!tables) return;
    const auto *const rewards = reinterpret_cast<const DataTableMap *>(tables->GetEntries(kRewardTable));
    if (!rewards || rewards->empty()) return;
    const XmlElement element(xml, "Rewards");
    for (const auto &[name, earned] : *rewards) {
        if (name.GetKind() == DataTableValue::kString && earned.GetKind() == DataTableValue::kBool && earned.AsFlagByte())
            WriteText(xml, "Reward", name.GetString());
    }
}

void WriteBusiness(cIGZXmlWriter *xml, cITSLotInfo *lot, cITSBusinessInfo *business, cITSNeighborManager *neighbors)
{
    constexpr uint32_t kProfit = 2, kAllDays = 0xffffffff;
    const XmlElement element(xml, "Business");
    if (auto *const owner = static_cast<cITSNeighbor *>(neighbors->GetNeighbor(lot->GetUnidentified4C(), 1))) {
        cRZString name;
        if (owner->BuildDisplayName(&name)) {
            WriteCData(xml, "Owner", name.ToChar());
            WriteRewards(xml, owner);
        }
    }
    const BusinessSummary *const summary = business->GetSummaryMutable();
    BusinessPersonIdVector customers, employees;
    business->GetRecordIds(&customers);
    business->GetPairIds(&employees);
    WriteNumber(xml, "Rank", summary->mRank);
    WriteNumber(xml, "Profit", business->GetSumMetric(kProfit, kAllDays));
    WriteNumber(xml, "NumCustomers", static_cast<int32_t>(customers.size()));
    WriteNumber(xml, "NumEmployees", static_cast<int32_t>(employees.size()));
}

void WriteLotSize(cIGZXmlWriter *xml, cITSLotInfo *lot)
{
    int32_t width, depth;
    lot->GetSize(&width, &depth);
    const XmlElement size(xml, "Size");
    WriteNumber(xml, "X", width);
    WriteNumber(xml, "Y", depth);
}

void WriteZone(cIGZXmlWriter *xml, cITSBaseLotInfo *lot)
{
    constexpr uint32_t kApartments = 8;
    WriteNumber(xml, "ZoneType", static_cast<int32_t>(lot->GetLotType()));
    if (lot->GetLotType() == kApartments) WriteNumber(xml, "NumApartments", static_cast<int8_t>(lot->GetApartmentCount()));
}

// The names, separated by commas.
void WriteFileNames(cIGZXmlWriter *xml, const char *name, const ContentStrings &files)
{
    const XmlElement element(xml, name);
    for (size_t i = 0; i < files.size(); ++i) {
        if (i != 0) xml->Text(",");
        xml->Text(files[i].s.ToChar());
    }
}

// The name of a person's definition without the creator's part before the first dash ("creator - name").
std::string PersonName(const char *definitionName)
{
    const std::string text(definitionName);
    const size_t dash = text.find('-');
    if (dash == std::string::npos) return text;
    const auto isSpace = [](unsigned char c) { return std::isspace(c) != 0; };
    const auto name = std::find_if_not(text.begin() + dash + 1, text.end(), isSpace);
    return name != text.end() ? std::string(name, text.end()) : text;
}

void WritePersonData(cIGZXmlWriter *xml, cITSNeighbor *neighbor)
{
    constexpr uint32_t kPersonDataWords = 0xe7;
    const XmlElement element(xml, "PersonDataArray");
    cRZString text;
    text.Sprintf("%d", neighbor->GetLayoutVersion());
    xml->Attribute("Version", text.ToChar());
    const uint16_t *const words = neighbor->GetAttributes(1);
    std::string list;
    for (uint32_t i = 0; i < kPersonDataWords; ++i) list += std::to_string(static_cast<int16_t>(words[i])) + ",";
    xml->Text(list.c_str());
}

void WriteNeighbor(cIGZXmlWriter *xml, cITSNeighbor *neighbor, cITSNeighborManager *neighbors)
{
    constexpr int16_t kAgeQuery = 2, kFriendCountQuery = 5;
    constexpr int32_t kYoungAdult = 0xaf; // the person's data word
    const auto query = [&](int16_t what) {
        return static_cast<int16_t>(neighbors->QueryNeighbor(static_cast<int16_t>(neighbor->GetId()), what, nullptr));
    };
    WriteNumber(xml, "Age", query(kAgeQuery));
    if (neighbor->GetAttribute(kYoungAdult) != 0) WriteText(xml, "YoungAdult", "1");
    WriteNumber(xml, "FriendCount", query(kFriendCountQuery));
    WritePersonData(xml, neighbor);
    cRZString aspiration, moniker;
    if (GetAspirationTexts(neighbor, &aspiration, &moniker)) {
        WriteText(xml, "Aspiration", aspiration.ToChar());
        WriteText(xml, "Moniker", moniker.ToChar());
    }
}

void WriteFamily(cIGZXmlWriter *xml, cITSFamily *family, cITSGlobals *globals)
{
    constexpr uint32_t kEveryone = 3; // cITSFamily::CountMembers
    const XmlElement element(xml, "Family");
    WriteCData(xml, "Name", family->GetName()->ToChar());
    WriteCData(xml, "Bio", family->GetDescription()->ToChar());
    WriteNumber(xml, "Funds", family->GetFunds());
    WriteNumber(xml, "LotValue", static_cast<int32_t>(family->GetHomeLotWorth()));
    WriteNumber(xml, "NetWorth", static_cast<int32_t>(family->GetRegistryEntry()));
    WriteNumber(xml, "FriendCount", As<FamilyFriendsView>(family)->UpdateFriendCount());
    WriteFlag(xml, "HasPhone", family->GetFlagBit0() != 0);
    WriteFlag(xml, "HasBaby", family->GetFlagBit1() != 0);
    WriteNumber(xml, "NeighborhoodType", static_cast<int32_t>(family->GetField0C()));

    auto *const neighbors = As<cITSNeighborManager>(globals->GetNeighborManager());
    for (int32_t i = 0; i < static_cast<int32_t>(family->CountMembers(kEveryone)); ++i) {
        const XmlElement member(xml, "FamilyMember");
        auto *const person = static_cast<cITSObjectSelector *>(globals->GetObjectDefTable()->FindRecord(family->GetMemberId(i)));
        WriteCData(xml, "Name", PersonName(person->GetNameText()).c_str());
        if (auto *const neighbor = static_cast<cITSNeighbor *>(neighbors->FindNeighborByKey(*family->GetMemberIdSlot(i))))
            WriteNeighbor(xml, neighbor, neighbors);
    }
}

} // namespace

// 0x39ac00 (1223 B).
bool __cdecl custom_content::GetAspirationTexts(cITSNeighbor *neighbor, cIGZString *aspiration, cIGZString *moniker)
{
    constexpr int32_t kAspirationWord = 0x2e, kAgeWord = 0x3a, kGenderWord = 0x41; // the person's data words
    constexpr uint32_t kTextGroup = 0x7f96c284;
    constexpr uint16_t kAspirationNames = 0x91;
    // Where an aspiration's name is, and where its monikers start in the tables that tell aspirations apart: for each score
    // level a man's and a woman's.
    static constexpr struct {
        int16_t mAspiration;
        uint16_t mName, mMonikers;
    } kAspirations[] = {
        {1, 0xd, 1},       {2, 9, 0xe},      {4, 0xb, 0x28},     {0x10, 0xa, 0x1b},
        {0x20, 0xc, 0x35}, {0x40, 0xe, 0},   {0x80, 0x28, 0x42}, {0x100, 0x29, 0x4f},
    };
    if (!neighbor || !aspiration || !moniker) return false;
    const auto person = static_cast<int16_t>(neighbor->GetAttribute(kAspirationWord));
    const auto *const known =
        std::find_if(std::begin(kAspirations), std::end(kAspirations), [&](const auto &a) { return a.mAspiration == person; });
    uint16_t entry = 0;
    if (known != std::end(kAspirations)) {
        const TableText name(kAspirationNames, known->mName, kTextGroup);
        *aspiration = name.value.mString;
        entry = known->mMonikers;
    }

    uint16_t table;
    switch (As<ifaces::SimServiceC>(GetCachedSingletonC())->MapAgeStage(static_cast<int16_t>(neighbor->GetAttribute(kAgeWord)))) {
    case 0: table = 0x9a; break;
    case 1: table = 0x9b, entry = 0xe; break; // these two ages have monikers of their own, whatever the aspiration
    case 2: table = 0x9b, entry = 1; break;
    case 3: table = 0x9c; break;
    case 4: table = 0x9d; break;
    default: return false;
    }
    cITSGlobals *const globals = TSGlobals();
    if (globals && globals->GetWantFearService())
        entry += static_cast<uint16_t>(2 * globals->GetWantFearService()->LevelForObject(neighbor));
    if (neighbor->GetAttribute(kGenderWord) != 0) ++entry;
    const TableText text(table, entry, kTextGroup);
    *moniker = text.value.mString;
    return true;
}

// ---- the custom content a lot uses ----

// 0x38fb20 (1072 B).
bool cTSCustomContentSupport::AddGroupPackages(uint32_t group, uint32_t type, ContentByPackage *contents)
{
    std::vector<ContentPackageRef, GZServiceAllocator<ContentPackageRef>> packages;
    mPersist->GetSegmentsForGroup(group, &packages);
    bool found = false;
    for (const ContentPackageRef &package : packages) found |= AddRegisteredPackage(package, type, contents);
    return found;
}

// 0x38f9a0 (372 B).
void cTSCustomContentSupport::AddResourcePackage(const cGZPersistResourceKey *key, uint32_t type, ContentByPackage *contents)
{
    ContentPackageRef package;
    if (ResourceManager(mPersist.Get())->FindSegmentWithKey(*key, package.AsOut())) AddRegisteredPackage(package, type, contents);
}

bool cTSCustomContentSupport::AddRegisteredPackage(const ContentPackageRef &package, uint32_t type, ContentByPackage *contents)
{
    cRZString path;
    package->GetPath(path);
    if (!mRegistry->IsPathRegistered(&path)) return false;
    ContentRecord record;
    record.mType = type;
    record.mResource = package;
    contents->insert({package.Get(), record});
    return true;
}

// 0x39a100 (201 B).
void cTSCustomContentSupport::AddObjectMaterials(ifaces::cTSObject *object, ContentByPackage *contents)
{
    auto *const selector = As<cITSObjectSelector>(object->GetObjectInfo());
    auto *const materials =
        CachedService<cITSMaterialCatalog, ts2_rva_10faf7c, cTSMaterialCatalog::kServiceId, cTSMaterialCatalog::kIid>();
    if (!selector || !materials) return;
    MaterialList entries{};
    materials->GetByGroup(&entries, static_cast<uint32_t>(selector->GetMaster()->GetGUID()), nullptr, nullptr, nullptr);
    for (void **entry = entries.mFirst; entry != entries.mLast; ++entry) {
        const cGZPersistResourceKey key = static_cast<cITSModelMaterialEntry *>(*entry)->GetMaterialBase()->GetKey();
        AddResourcePackage(&key, kContentDesignModeResource, contents);
    }
    entries.ReleaseAndFree();
}

// 0x399f20 (476 B). The lot's objects are loaded for this and removed again.
void cTSCustomContentSupport::AddLotObjects(cITSObjectFileRef *lotFile, ContentByPackage *contents)
{
    constexpr int32_t kPerson = 2; // cTSObject::ObjectKind
    constexpr uint32_t kNeighborhoodMode = 0xabea28c7, kNeighborhoodObjects = 2;
    const cRZAutoRefCount<cIEdithObjectModule> objects(As<cIEdithObjectModule>(TSGlobals()->GetObjectTable()));
    if (!objects || !objects->LoadObjects(lotFile)) return;
    for (ifaces::cTSObject *const object : *objects->GetObjectList()) {
        if (!object) continue;
        object->GetName(); // the original does not use it either
        if (object->ObjectKind() == kPerson) continue;
        auto *const selector = As<cITSObjectSelector>(object->GetObjectInfo());
        if (!selector) continue;
        ifaces::cITSObjectDefinition *const definition = selector->GetDefinition();
        if (definition && definition->GetField(kGlobalSimObjectField) != 0) continue;
        if (AddGroupPackages(selector->GetModelGroup(), kContentObject, contents)) AddObjectMaterials(object, contents);
    }
    objects->RemoveAllObjects();
    if (As<ifaces::cITSGameStateController>(GetGameStateController())->GetModeId() == kNeighborhoodMode)
        objects->RefreshSingletonObjects(kNeighborhoodObjects);
}

// 0x398a30 (5350 B). The lot is loaded into the world for this.
void cTSCustomContentSupport::CollectLotContents(cITSLotInfo *lot, ContentRecords *records)
{
    constexpr int32_t kLotSizeGlobal = 0x17;
    constexpr int32_t kDefaultLotSize = 0x40;
    if (!lot) return;
    const auto persist = GetPersistSystem();
    cRZAutoRefCount<cITSObjectFileRef> lotFile;
    GZCOM()->GetClassObject(kObjectFileRefClass, cITSObjectFileRef::kIid, lotFile.AsPPVoid());
    if (lotFile) lotFile->BindFile(lot->GetName(), 4);
    cRZAutoRefCount<cITSSimulator> simulator;
    GZCOM()->GetClassObject(kSimulatorClass, cITSSimulator::kIid, simulator.AsPPVoid());
    persist->ReadResourceFromSegment(simulator.Get(), lotFile.Get(), 1, 0);

    auto *const world = static_cast<nTSWorld::cIWorldDB *>(GetWorldDB());
    int32_t size = simulator->GetGlobal(kLotSizeGlobal);
    if (size == 0) size = kDefaultLotSize;
    world->SetBounds(0, 0, size - 1, size - 1);
    world->Load(lotFile.Get(), lot);

    const auto registry = GetContentRegistry();
    cITSCatalog *const catalog = TSGlobals()->GetCatalog();
    ContentByPackage contents;
    AddWorldContents(world, catalog, ProductPackages(catalog, &contents));
    AddLotObjects(lotFile.Get(), &contents);
    for (const auto &[package, content] : contents) {
        if (!package) continue;
        ContentRecord record = content;
        SetContentKey(&record, registry.Get(), package);
        registry->GetVersion(package, &record.mVersion.s);
        package->Close();
        package->Open(true, false);
        records->push_back(record);
    }
}

// ---- the lot's XML file ----

// 0x3931c0 (7180 B).
bool cTSCustomContentSupport::WriteLotMetadata(cRZFile *file, const cIGZString *lotName, const cIGZString *familyPicture,
                                               const ContentRecords &records)
{
    auto *const persist = CachedService<cITSPersistSystem, ts2_rva_10faf6c, kPersistService, kPersistSystemIid>();
    cITSGlobals *const globals = TSGlobals();
    cITSNeighborhood *const neighborhood = globals->GetNeighborhood();
    auto *const neighbors = As<cITSNeighborManager>(globals->GetNeighborManager());
    auto *const lot = As<cITSLotInfo>(neighborhood->FindLotByName(lotName));
    if (!lot) return false;
    As<cITSFamilyManager>(globals->GetFamilyManager())->FindFamilyByLot(lot->GetLotNumber()); // the original does not use it either
    if (!file->Open(2, 1, 1)) return false;

    cRZAutoRefCount<cIGZXmlFileWriter> fileWriter;
    GZCOM()->GetClassObject(kXmlFileWriterClass, cIGZXmlFileWriter::kIid, fileWriter.AsPPVoid());
    if (!fileWriter) return false;
    fileWriter->SetStream(file, true);
    cRZAutoRefCount<cIGZXmlWriter> writer;
    fileWriter->QueryInterface(cIGZXmlWriter::kIid, writer.AsPPVoid());
    cIGZXmlWriter *const xml = writer.Get();
    xml->StartDocument();
    xml->StartElement("LotCreator");
    const auto web = GetWebService();
    if (!web) return false; // the file is left as it is
    web->WriteClientEnvironment(writer, nullptr);
    {
        const XmlElement metadata(xml, "ExchangeMetadata");
        WriteLot(xml, lot, familyPicture, persist, neighborhood, neighbors);
        auto *const families = As<cITSFamilyManager>(globals->GetFamilyManager());
        if (cITSFamily *const family = families->FindFamilyByLot(lot->GetLotNumber()))
            WriteFamily(xml, family, globals);
        WritePartsList(xml, records);
    }
    xml->EndElement("LotCreator");
    file->Close();
    return true;
}

void cTSCustomContentSupport::WriteLot(cIGZXmlWriter *xml, cITSLotInfo *lot, const cIGZString *familyPicture,
                                       cITSPersistSystem *persist, cITSNeighborhood *neighborhood, cITSNeighborManager *neighbors)
{
    const XmlElement element(xml, "Lot");
    WriteText(xml, "Name", static_cast<cIGZString *>(lot->GetBaseName())->ToChar());
    WriteFileNames(xml, "LotThumbnails", mPackageFiles);
    if (familyPicture) WriteText(xml, "FamilyThumbnail", familyPicture->ToChar());
    WriteLotSize(xml, lot);
    WriteZone(xml, static_cast<cITSBaseLotInfo *>(lot->GetBaseLotInfo()));

    cIGZPersistResource *const resource = lot->AsPersistResource();
    const int32_t lotNumber = lot->GetLotNumber();
    const cGZPersistResourceKey businessKey{kBusinessType, resource->GetGroup(), static_cast<uint32_t>(lotNumber), 0};
    cRZAutoRefCount<cITSBusinessInfo> business;
    if (LoadResource(persist, businessKey, cITSBusinessInfo::kInterfaceId, business.AsPPVoid()))
        WriteBusiness(xml, lot, business.Get(), neighbors);

    int32_t value = 0;
    uint8_t flagA, flagB; // not used here
    neighborhood->GetLotValue(lot->GetLotNumber(), &value, &flagA, &flagB, 1);
    WriteNumber(xml, "LotValue", value);
}

// The packages the lot needs, its own among them.
void cTSCustomContentSupport::WritePartsList(cIGZXmlWriter *xml, const ContentRecords &records)
{
    const XmlElement parts(xml, "PartsList");
    cRZFileName file;
    cRZString path;
    for (const ContentRecord &record : records) {
        if (!record.mResource) continue;
        const XmlElement part(xml, "Part");
        record.mResource->GetPath(path);
        file.Init(&path);
        WriteText(xml, "PackageFile", NameAndExtension(file).ToChar());
        WriteContentKey(xml, record.mKey);
        WriteText(xml, "version", record.mVersion.s.ToChar());
        cRZString typeName;
        if (record.mType < kTypeCount) GetTypeName(record.mType, &typeName);
        WriteText(xml, "Type", typeName.ToChar());
        WriteNumber(xml, "FileSize", static_cast<int32_t>(record.mFileSize));
    }
}

// ---- preparing a lot for upload (slot 13) ----

// 0x391c20 (2000 B).
bool cTSCustomContentSupport::PrepareLot(const cIGZString *lotName, ServiceRefVector *keys, uint32_t *size)
{
    if (lotName->Strlen() == 0 || !keys || keys->Size() != 0 || !size) return false;
    mRecords.clear();
    *size = 0;
    const auto persist = GetPersistSystem();
    const auto globals = GetGlobals();
    cITSNeighborhood *const neighborhood = globals->GetNeighborhood();
    auto *const lots = static_cast<cITSLotCatalog *>(globals->GetLotCatalog());
    auto *const lot = As<cITSLotInfo>(neighborhood->FindLotByName(lotName));
    if (!lot) return false;
    mLot = lot;
    const int32_t lotNumber = lot->GetLotNumber();
    cITSFamily *const family = As<cITSFamilyManager>(globals->GetFamilyManager())->FindFamilyByLot(lotNumber);

    const ContentRecord lotRecord = PackLot(lot, lots, persist.Get());
    mRecords.push_back(lotRecord);
    CollectLotContents(lot, &mRecords);
    if (family) {
        ContentNeighborIds ids, resolved;
        PackFamily(family, &mRecords, &ids, &resolved);
        PackPeople(ids, resolved, &mRecords);
    }
    DropRepeatedRecords();

    cRZString keyText;
    FormatKey(lotRecord.mKey, &keyText);
    ExportLotPictures();
    cRZString familyPicture;
    familyPicture.Sprintf("family_%s.jpg", keyText.ToChar());
    if (family) {
        mSnapshotPath.s.mString = mDownloadsPath.s.mString + familyPicture.mString;
        SaveSnapshot(family);
    } else {
        mSnapshotPath.s.mString.clear();
    }
    cRZString xmlPath;
    xmlPath.Sprintf("%slot_%s.xml", mDownloadsPath.s.ToChar(), keyText.ToChar());
    cRZFile file(xmlPath);
    if (!WriteLotMetadata(&file, lotName, family ? &familyPicture : nullptr, mRecords)) {
        Cleanup();
        return false;
    }
    mXmlPath.s = *file.GetPath();
    CollectUpload(keys, size);
    *size += FileSize(mSnapshotPath.s);
    return true;
}

// The lot copied to a package of its own in the downloads directory. The record tells the package, with the content key and
// version of the lot's file.
ContentRecord cTSCustomContentSupport::PackLot(cITSLotInfo *lot, cITSLotCatalog *lots, cITSPersistSystem *persist)
{
    const uint32_t lotGroup = persist->GetGroupIdForPath(lot->GetName());
    std::vector<ContentPackageRef, GZServiceAllocator<ContentPackageRef>> sources;
    persist->GetSegmentsForGroup(lotGroup, &sources);
    const ContentPackageRef source = sources[0]; // the lot's file: there is one
    cRZString name("lotSegmentForUpload.sims");
    const uint32_t packageGroup = persist->GetGroupIdForPath(&name);
    cRZFileName file;
    file.SetDrivePath(&mDownloadsPath.s);
    file.SetFileName(&name);
    PathDelete(&FullPath(file));

    const ContentPackageRef package = OpenPackage(persist, &mDownloadsPath.s, &name);
    lots->CopyLotToPackage(static_cast<uint32_t>(lot->GetLotNumber()), lotGroup, packageGroup,
                           As<ifaces::cIGZPersistDBSegment>(package.Get()));
    package->Flush();
    ContentRecord record;
    record.mType = kContentLot;
    SetContentKey(&record, mRegistry.Get(), source.Get());
    package->Close();
    ResourceManager(persist)->RemoveSegment(package.Get());
    mRegistry->GetVersion(source.Get(), &record.mVersion.s);
    record.mResource = package;
    return record;
}

// Of the records with the same type and content key the first stays.
void cTSCustomContentSupport::DropRepeatedRecords()
{
    ContentRecords kept;
    for (const ContentRecord &record : mRecords) {
        const bool repeated = std::any_of(kept.begin(), kept.end(), [&](const ContentRecord &other) {
            return other.mType == record.mType && std::equal(std::begin(other.mKey), std::end(other.mKey), std::begin(record.mKey));
        });
        if (!repeated) kept.push_back(record);
    }
    mRecords = kept;
}

// ---- the hooks' entry points ----

using ContentAdapters = cTSCustomContentSupportAdapters;

bool __fastcall ContentAdapters::AddGroupPackages(Self *self, void *, uint32_t group, uint32_t type, ContentByPackage *contents)
{
    return self->AddGroupPackages(group, type, contents);
}
void __fastcall ContentAdapters::AddResourcePackage(Self *self, void *, const cGZPersistResourceKey *key, uint32_t type,
                                                    ContentByPackage *contents)
{
    self->AddResourcePackage(key, type, contents);
}
void __fastcall ContentAdapters::AddObjectMaterials(Self *self, void *, ifaces::cTSObject *object, ContentByPackage *contents)
{
    self->AddObjectMaterials(object, contents);
}
void __fastcall ContentAdapters::AddLotObjects(Self *self, void *, cITSObjectFileRef *lotFile, ContentByPackage *contents)
{
    self->AddLotObjects(lotFile, contents);
}
void __fastcall ContentAdapters::CollectLotContents(Self *self, void *, cITSLotInfo *lot, ContentRecords *records)
{
    self->CollectLotContents(lot, records);
}
bool __fastcall ContentAdapters::WriteLotMetadata(Self *self, void *, cRZFile *file, const cIGZString *lotName,
                                                  const cIGZString *familyPicture, const ContentRecords *records)
{
    return self->WriteLotMetadata(file, lotName, familyPicture, *records);
}
