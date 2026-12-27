// cTSCustomContentSupport: installing files of the downloads directory (slot 11), removing custom content (slots 22 and 24)
// and the smaller slots around them (8, 16, 28, 29). RVAs are 1.18.0.187.
#include "ts/cTSCustomContentSupport.h"

#include "app/AppInit.h" // GetAppOptionText
#include "app/SpecialFolders.h"
#include "cas/cTSBinCatalog.h"
#include "cas/cTSCASSystem.h"
#include "cas/cTSMaterialCatalog.h"
#include "cas/cTSSkinCatalog.h"
#include "game/vtable.h" // As
#include "gz/PadSlots.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZGimexFactory.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZPersistResourceKeyFilterByType.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZPersistBufferResource.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistResourceFactory.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "gz/cIGZPersistResourceManager.h"
#include "ifaces/cITSPersistSystem.h"
#include "rz/PathFileOps.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h" // GZCOM, GetWorldDB
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "rz/cRZMessage2Standard.h"
#include "sg/cITSSGSystem.h"
#include "sg/cVideoBroadcastManager.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cEdithObjectDefinition.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSContentRegistry.h"
#include "ts/cTSLotCatalog.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNHoodOccupantManager.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPersistGroupIDTranslation.h"
#include "ts/cTSPersistSystem.h"
#include "ui/cTSUIServiceManager.h"
#include "world/WorldCatalog.h"
#include "world/WorldService.h"
#include "world/cPartitionManager.h"
#include "world/cWorldDB.h"
#include "world/cWorldRoof.h"

#include <algorithm>
#include <cstring>
#include <functional>
#include <iterator>
#include <set>

namespace {

constexpr uint32_t kPersistService = 0x056b906e;       // the persist system, also asked for as its resource manager
constexpr uint32_t kPersistSystemIid = 0x9af5e924;     // cITSPersistSystem
constexpr uint32_t kGlobalsService = 0x7a3e667d;       // cTSGlobals
constexpr uint32_t kMaterialCatalogService = cTSMaterialCatalog::kServiceId;
constexpr uint32_t kMaterialCatalogIid = cTSMaterialCatalog::kIid;
constexpr uint32_t kSkinCatalogService = 0x4bcf1bb0;
constexpr uint32_t kSkinCatalogIid = 0x0bcf1b58;       // cITSSkinCatalog

constexpr uint32_t kPackedFileClass = 0x086d4a89;       // cGZDBSegmentPackedFile
constexpr uint32_t kGroupTranslationClass = 0xedbf32a7; // cTSPersistGroupIDTranslation
constexpr uint32_t kBufferClass = 0xc470d325;           // cGZBuffer
constexpr uint32_t kDrawContextClass = 0x0ae6320e;      // cGZDrawContext
constexpr uint32_t kImageFactoryClass = 0xa2ffb5d3;     // cGZGimexFactory

constexpr uint32_t kAllGroups = 0xffffffff;             // SetGroupTranslation: every group without a rule of its own
constexpr uint32_t kObjectDefinitionType = 0x4f424a44;  // 'OBJD' records
constexpr uint32_t kObjectDefinitionIid = 0x3b4b7a05;   // cITSObjectDefinition
constexpr uint32_t kPersonIdField = 0xca;               // the definition's field GetCharacterName names a person's package by
constexpr uint32_t kImageType = 0x856ddbac;             // image resources

constexpr uint32_t kLotCatalogDirectory = 0x8c5aedd5;   // app options (GetAppOptionText)
constexpr uint32_t kDownloadsDirectory = 0x2c900c4c;

constexpr uint32_t kLotCatalogChanged = 0xec06fdd1;     // messages
constexpr uint32_t kPackageAdded = 0x2df90c05;

// The objects in the game (cITSGlobals::GetObjectTable) as this code calls them.
class ObjectsFlushView : public padslots::PadAfter<cIGZUnknown, 18> {
public:
    virtual void FlushPendingDeletes() = 0; // slot 21
};
class ObjectsView : public padslots::PadAfter<ObjectsFlushView, 1> {
public:
    virtual void DeleteObjectsOfType(int32_t guid) = 0; // slot 23: every object with this definition
};

// The thumbnail service (cTSUIThumbnailService) as this code calls it.
class ThumbnailScaledLotView : public padslots::PadAfter<cIGZUnknown, 42> {
public:
    // slot 45 (0x726aba): the lot picture stored under `key`, scaled
    virtual bool GetScaledLotPicture(const cGZPersistResourceKey *key, void *baseLotInfo, uint32_t width, uint32_t height,
                                     uint32_t iid, void **picture) = 0;
};
class ThumbnailLotPicturesView : public padslots::PadAfter<ThumbnailScaledLotView, 4> {
public:
    // slot 50 (0x725c48): takes a lot picture's instance number apart; false for any other image.
    // UNKNOWN: what the parts (bits 8-15, 2-7, 0 and 1) stand for; ExportLotPictures (0x39a2f0) names its files by the last three.
    virtual bool DecodeLotPicture(uint32_t instance, uint32_t *high, uint32_t *number, bool *first, bool *second) = 0;
};

// A service of the framework, counted while the reference lives.
template <class Service, uint32_t kService, uint32_t kIid> cRZAutoRefCount<Service> GetService()
{
    cRZAutoRefCount<Service> service;
    QueryServiceInto<kService, kIid>(service.AsPPVoid());
    return service;
}

cITSContentRegistry *ContentRegistry()
{
    return CachedService<cITSContentRegistry, ts2_rva_10faf80, cTSContentRegistry::kServiceId, cTSContentRegistry::kIid>();
}

// The resource manager, not counted: the service outlives every caller.
cIGZPersistResourceManager *ResourceManager()
{
    return GetService<cIGZPersistResourceManager, kPersistService, kPersistResourceManagerIid>().Get();
}

ObjectDefinitionsView *ObjectDefinitions(cITSGlobals *globals)
{
    return As<ObjectDefinitionsView>(globals->GetObjectDefTable());
}

// The package the product comes from, dropped from the content registry with its file.
bool RemovePackage(cITSCatalog *catalog, cIContentProduct *product, ContentPackageRef *package)
{
    return catalog->FindFirstKnownSegment(product, package->AsPPVoid()) && ContentRegistry()->RemoveSegment(package->Get());
}

void SetPathOf(cIGZPersistDBSegment *package, cRZFileName &file)
{
    file.Assemble(0xf);
    package->SetPath(cRZString(file.mFull));
}

// The package an import is installed as, opened (made when missing) as `file`'s name in `directory`.
bool OpenTarget(ContentImport &import, cRZString *directory, cRZFileName &file, cITSPersistSystem *persist)
{
    return static_cast<uint8_t>(As<ifaces::cITSPersistSystem>(persist)->OpenSegment(
               cIGZPersistDBSegment::kIID, import.mTarget.AsPPVoid(), 1, directory, file.GetName(), 1, 1)) != 0;
}

// The name of a person's package: the lot package's with the person's id, which the package's first object definition holds
// (0 when there is none to read).
void NamePersonPackage(ContentImport &person, cRZString &lotName, cITSLotCatalog *lots, cIGZPersistResourceManager *resources)
{
    int32_t personId = 0;
    cIGZPersistResourceKeyList definitions;
    cRZAutoRefCount<cIGZPersistDBRecord> record;
    cRZAutoRefCount<cIGZPersistResourceFactory> factory;
    const cRZAutoRefCount<cIGZPersistResourceKeyFilter> onlyDefinitions(
        new cGZPersistResourceKeyFilterByType(kObjectDefinitionType));
    person.mSource->GetResourceKeyList(&definitions, onlyDefinitions.Get());
    if (!definitions.empty()) {
        const cGZPersistResourceKey &key = definitions.front();
        if (static_cast<uint8_t>(resources->FindFactoryForKey(key, factory.AsOut())) &&
            person.mSource->OpenRecord(key, record.AsOut(), 1)) {
            cRZAutoRefCount<cITSObjectDefinition> definition;
            if (factory->CreateInstance(As<ifaces::cIGZPersistDBRecord>(record.Get()), kObjectDefinitionIid,
                                        definition.AsPPVoid(), 0, 0))
                personId = definition->GetField(kPersonIdField);
            record->Close();
        }
    }
    lots->GetCharacterName(&lotName, personId, &person.mTargetName.s);
}

} // namespace

bool custom_content::SameFile(cRZFileName &name, cRZFileName &other)
{
    return name.GetDrive()->IsEqual(other.GetDrive(), false) && name.CompareDirectory(&other) == 0 &&
           name.GetName()->IsEqual(other.GetName(), false) && name.GetExtension()->IsEqual(other.GetExtension(), false);
}

// ---- the records of the import in progress ----

// 0x39f680 (1084 B).
bool cTSCustomContentSupport::KeepRecords(const ServiceRefVector *keys)
{
    if (mRecords.empty() || !keys) {
        Cleanup();
        return false;
    }
    for (auto record = mRecords.begin(); record != mRecords.end();) {
        cRZString keyText;
        if (record->mResource)
            keyText.Sprintf("%08x%08x%08x%08x", record->mKey[0], record->mKey[1], record->mKey[2], record->mKey[3]);
        const bool listed = std::any_of(keys->mFirst, keys->mLast, [&](void *key) {
            return cRZString(*static_cast<const cIGZString *>(key)).IsEqual(keyText, false);
        });
        if (listed) {
            ++record;
            continue;
        }
        cRZString path;
        record->mResource->GetPath(path); // ORIGINAL-BUG: a record without a package is not checked for
        record = mRecords.erase(record);
        PathDelete(&path);
    }
    ContentString path;
    for (const ContentRecord &record : mRecords) {
        if (!record.mResource) continue;
        record.mResource->GetPath(path.s);
        mWrittenFiles.push_back(path);
    }
    return true;
}

// ---- installing (slot 11) ----

// 0x39cf70 (1167 B). The sources are closed once installing them was tried, whether or not that worked, but only released
// when one of them did not open.
bool cTSCustomContentSupport::ImportFiles(const ContentImportFiles *files, uint32_t category)
{
    ContentImports imports(files->size());
    for (size_t i = 0; i < files->size(); ++i) imports[i] = ContentImport((*files)[i].mFileName, (*files)[i].mType);

    bool imported = OpenSources(imports) == kContentImported;
    if (imported) {
        imported = (category == kContentLotCategory ? InstallLot(imports) : InstallPackages(imports)) == kContentImported;
        CloseSources(imports);
    }
    if (imported) {
        mSimCatalogsChanged = false;
        for (const ContentImport &import : imports) AnnounceImport(import);
        mRegistry->SaveEntry(0);
    }
    return imported;
}

// 0x395ec0 (431 B): each file as a package of its own, opened to be read and written, and to be installed under its own name.
ContentImportResult cTSCustomContentSupport::OpenSources(ContentImports &imports)
{
    for (ContentImport &import : imports) {
        cRZFileName file;
        file.SetDrivePath(&mDownloadsPath.s);
        file.SetFileName(&import.mSourceName.s);
        import.mTargetName = import.mSourceName;
        GZCOM()->GetClassObject(kPackedFileClass, cIGZPersistDBSegment::kIID, import.mSource.AsPPVoid());
        SetPathOf(import.mSource.Get(), file);
        if (!import.mSource->Init() || !import.mSource->Open(true, true)) return kContentSourceUnreadable;
    }
    return kContentImported;
}

// 0x391310 (59 B).
void cTSCustomContentSupport::CloseSources(ContentImports &imports)
{
    for (ContentImport &import : imports) {
        if (!import.mSource) continue;
        import.mSource->Close();
        import.mSource = nullptr;
    }
}

// 0x39be90 (60 B): lots and who lives on them go to the lot catalogue, everything else to the downloads directory; the
// directory is made when missing.
void cTSCustomContentSupport::GetInstallDirectory(uint32_t type, cRZString *directory)
{
    const bool withLots = type == kContentLot || type == kContentFamily || type == kContentPerson;
    appinit::GetAppOptionText(withLots ? kLotCatalogDirectory : kDownloadsDirectory, directory, 1, 0, 0xffffffffu);
    folders::EnsureDirectory(directory);
}

// 0x392e70 (431 B): each file into a package of the same name.
ContentImportResult cTSCustomContentSupport::InstallPackages(ContentImports &imports)
{
    for (ContentImport &import : imports) {
        cRZString directory;
        GetInstallDirectory(import.mType, &directory);
        cRZFileName file(import.mTargetName.s);
        if (!OpenTarget(import, &directory, file, mPersist.Get())) return kContentInstallFailed;
    }
    return CopySources(imports);
}

// 0x392880 (1519 B): a lot, the family on it and its members into the lot catalogue under a free lot number: the family goes
// into the lot's package, each person into one named after the lot's. ORIGINAL-BUG: a package that cannot be opened is not
// reported: CopySources skips it and the import counts as done.
ContentImportResult cTSCustomContentSupport::InstallLot(ContentImports &imports)
{
    ContentImport *lot = nullptr;
    ContentImport *family = nullptr;
    for (ContentImport &import : imports) {
        if (import.mType == kContentLot) {
            if (lot) return kContentLotIncomplete;
            lot = &import;
        } else if (import.mType == kContentFamily) {
            if (family) return kContentLotIncomplete;
            family = &import;
        }
    }
    if (!lot) return kContentLotIncomplete;

    const auto globals = GetService<cITSGlobals, kGlobalsService, cITSGlobals::kIid>();
    const auto persist = GetService<cITSPersistSystem, kPersistService, kPersistSystemIid>();
    auto *const resources = static_cast<cIGZPersistResourceManager *>(persist->GetResourceManager());
    auto *const lots = static_cast<cITSLotCatalog *>(globals->GetLotCatalog());
    cRZString lotName;
    int32_t lotNumber;
    lots->ScanLotPackages();
    lots->GetFreePackageName(&lotName, &lotNumber);

    for (ContentImport &import : imports) {
        if (import.mType == kContentPerson) {
            if (!family) return kContentLotIncomplete;
            NamePersonPackage(import, lotName, lots, resources);
        } else if (import.mType == kContentLot || import.mType == kContentFamily) {
            import.mTargetName.s.mString = lotName.mString;
        }
        if (import.mType == kContentFamily) continue;
        cRZFileName file(import.mTargetName.s);
        cRZString directory;
        GetInstallDirectory(import.mType, &directory);
        OpenTarget(import, &directory, file, persist.Get());
    }
    if (family) family->mTarget = lot->mTarget;
    const ContentImportResult result = CopySources(imports);
    if (family) family->mTarget = nullptr;
    return result;
}

// 0x393020 (358 B): the resources of each source copied into its target, its own group (the one its file name gives) and
// every other group changed to the target's.
ContentImportResult cTSCustomContentSupport::CopySources(ContentImports &imports)
{
    for (ContentImport &import : imports) {
        if (!import.mSource || !import.mTarget) continue;
        cRZAutoRefCount<cITSPersistGroupIDTranslation> groups;
        if (!static_cast<uint8_t>(GZCOM()->GetClassObject(kGroupTranslationClass, cITSPersistGroupIDTranslation::kIid,
                                                          groups.AsPPVoid())))
            return kContentInstallFailed;
        const uint32_t sourceGroup = mPersist->GetGroupIdForPath(&import.mSourceName.s);
        const uint32_t targetGroup = mPersist->GetGroupIdForPath(&import.mTargetName.s);
        groups->SetGroupTranslation(kAllGroups, targetGroup);
        groups->SetGroupTranslation(sourceGroup, targetGroup);
        if (!mPersist->CopySegmentResources(import.mTarget.Get(), import.mSource.Get(), groups->GetKeyTranslation(), nullptr))
            return kContentInstallFailed;
        import.mTarget->Flush();
    }
    return kContentImported;
}

// 0x39f080 (711 B): the installed package registered (lots and their people are not in the content registry; a family has no
// package of its own to add to the persist system), its video broadcasts read, and whatever lists its type refreshed.
void cTSCustomContentSupport::AnnounceImport(const ContentImport &import)
{
    cITSGlobals *const globals = TSGlobals();
    cIGZPersistDBSegment *const package = import.mTarget.Get();
    if (!package) return;
    if (import.mType != kContentFamily) mPersist->RegisterSegment(package);

    static constexpr uint32_t kUnregisteredTypes[] = {kContentLot, kContentFamily, kContentPerson};
    if (std::find(std::begin(kUnregisteredTypes), std::end(kUnregisteredTypes), import.mType) == std::end(kUnregisteredTypes))
        mRegistry->RegisterSegment(package);

    auto *const sceneGraph = CachedService<nTSSG::cITSSGSystem, ts2_rva_10cc458, 0x9a353ce8, 0xfa353cdb>();
    static_cast<nTSSG::cIVideoBroadcastManager *>(sceneGraph->GetVideoBroadcastManager())->ReadSettings(package);

    switch (import.mType) {
    case kContentLot: {
        static_cast<cITSLotCatalog *>(globals->GetLotCatalog())->ScanLotPackages();
        const cRZAutoRefCount<cRZMessage2Standard> changed(new cRZMessage2Standard);
        if (changed) {
            changed->SetType(kLotCatalogChanged);
            static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(changed.Get(), false);
        }
        break;
    }
    case kContentSimSkin:
    case kContentBreed: {
        using namespace nTSCASCore;
        const auto bins = GetService<cITSBinCatalog, cTSBinCatalog::kServiceId, cTSBinCatalog::kIid>();
        const auto skins = GetService<cITSSkinCatalog, kSkinCatalogService, kSkinCatalogIid>();
        bins->AddSource(package, true);
        skins->AddSource(package, true);
        CachedService<cITSCASSystem, ts2_rva_10cc8ec, cTSCASSystem::kServiceId, cTSCASSystem::kIid>()->ResetCaches();
        mSimCatalogsChanged = true;
        break;
    }
    case kContentObject:
        AddObjectsToCatalog(import);
        break;
    case kContentWallPattern:
    case kContentRoofPattern:
    case kContentFloorPattern:
    case kContentTerrainPaint:
    case kContentFence:
    case kContentNeighborhoodObject:
        GetCachedCatalog()->ParsePatternKeysFrom(package);
        break;
    case kContentDesignModeResource:
        if (const auto materials = GetService<cITSMaterialCatalog, kMaterialCatalogService, kMaterialCatalogIid>())
            materials->LoadSegment(package);
        break;
    default:
        break;
    }
}

// 0x39f380 (763 B): the package's object definitions loaded and what the player buys them as (the lead tile of an object of
// several) put in the catalogue; the package announced, and its design mode materials loaded.
void cTSCustomContentSupport::AddObjectsToCatalog(const ContentImport &import)
{
    ObjectDefinitionsView *const definitions = ObjectDefinitions(TSGlobals());
    if (!definitions) return;
    SelectorSet added;
    definitions->AddDefinitionsFrom(import.mTarget.Get(), &added);
    SelectorSet masters;
    for (cITSObjectSelector *const selector : added)
        if (cITSObjectSelector *const master = selector->GetMaster()) masters.insert(master);
    if (!masters.empty()) {
        cITSCatalog *const catalog = GetCachedCatalog();
        for (cITSObjectSelector *const master : masters) catalog->AddObject(master);
    }

    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    if (message) {
        message->SetType(kPackageAdded);
        message->SetIGZUnknown(import.mTarget.Get());
        static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(message.Get());
    }
    if (auto *const materials =
            CachedService<cITSMaterialCatalog, ts2_rva_10faf7c, kMaterialCatalogService, kMaterialCatalogIid>())
        materials->LoadSegment(import.mTarget.Get());
}

// ---- what is installed (slot 29) ----

// 0x397490 (320 B). A key of the game data's registries (any but entry 0) counts as there.
bool cTSCustomContentSupport::HasPackage(const ContentKey *key)
{
    uint16_t entry;
    if (!mRegistry->FindKey(key, &entry)) return false;
    if (entry != 0) return true;
    cRZString path;
    bool literal;
    if (!mRegistry->GetPathForKey(key, &path, &literal)) return false;
    bool there;
    if (literal) {
        cRZString anyDirectory;
        there = mPersist->HasSegmentForFile(&anyDirectory, &path, 0) != 0;
    } else {
        there = cRZFile::PathExists(path);
    }
    if (!there) mRegistry->UnregisterKey(key);
    return there;
}

// 0x398240 (947 B). ORIGINAL-BUG: when no open package is the registered file, the last one's version is compared.
bool cTSCustomContentSupport::IsInstalled(const ContentKey *key, const cIGZString *version)
{
    if (!HasPackage(key)) return false;
    cRZString path;
    bool literal;
    mRegistry->GetPathForKey(key, &path, &literal);
    cRZFileName wanted(path);

    cIGZPersistResourceManager *const resources = ResourceManager();
    const int32_t count = static_cast<int32_t>(resources->GetSegmentCount());
    if (count <= 0) return false;
    cIGZPersistDBSegment *package = nullptr;
    for (int32_t i = 0; i < count; ++i) {
        package = resources->GetSegmentAt(i);
        cRZString packagePath;
        package->GetPath(packagePath);
        cRZFileName name(packagePath);
        if (custom_content::SameFile(name, wanted)) break;
    }

    cRZString installed;
    mRegistry->GetVersion(package, &installed);
    const cRZString requested(*version);
    return std::strcmp(installed.ToChar(), requested.ToChar()) >= 0;
}

// ---- removing (slots 22 and 24) ----

// 0x390400 (2004 B). Only custom content (kind 1) can go. Objects are asked about one by one (slot 23), wall and floor
// patterns, fences, roofs and terrain paints by what the world uses; decorations can always go.
bool cTSCustomContentSupport::CanRemove(cIContentProduct *product)
{
    cITSCatalog *const catalog = GetCachedCatalog();
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    if (!product || !catalog || !catalog->AllSegmentsOfKindOne(product)) return false;

    cRZAutoRefCount<cIObjectProduct> object;
    if (product->QueryInterface(cIObjectProduct::kInterfaceId, object.AsPPVoid())) return IsObjectProductUnused(object.Get());

    cRZAutoRefCount<cIFenceProduct> fence;
    if (product->QueryInterface(cIFenceProduct::kInterfaceId, fence.AsPPVoid())) {
        const uint32_t key = fence->PartKey();
        return !worldcatalog::AnyWallUses(&key);
    }

    cRZAutoRefCount<cIPatternProduct> pattern;
    if (product->QueryInterface(kPatternProductIid, pattern.AsPPVoid())) {
        if (pattern->PatternType() == 1) { // a floor pattern
            const nTSWorld::WorldName name{pattern->PatternName()};
            return !world->HasPattern(&name);
        }
        if (pattern->PatternType() == 2) { // a wall pattern
            if (nTSWorld::cIPartitionManager *const walls = world->GetPartitions()) {
                const nTSWorld::WorldName name{pattern->PatternName()};
                return !walls->UsesWallPattern(&name);
            }
        }
        return false;
    }

    cRZAutoRefCount<cIRoofPatternProduct> roofPattern;
    if (product->QueryInterface(kRoofPatternProductIid, roofPattern.AsPPVoid())) {
        if (!GetWorldDB()) return false;
        auto *const roofs = static_cast<nTSWorld::cIWorldRoof *>(static_cast<nTSWorld::cIWorldDB *>(GetWorldDB())->GetRoofs());
        if (!roofs) return false;
        const uint32_t key = roofPattern->RoofPatternKey();
        return roofs->GetRoofPattern() != key;
    }

    cRZAutoRefCount<cITSProductTerrainPaint> paint;
    if (product->QueryInterface(kTerrainPaintProductIid, paint.AsPPVoid())) {
        const cRZString name(paint->GetName());
        nTSWorld::cIWorldTerrain *const terrain = static_cast<nTSWorld::cIWorldDB *>(GetWorldDB())->GetTerrain();
        return !terrain || !terrain->UsesPaint(name);
    }

    cRZAutoRefCount<cIExtraProduct> extra;
    return product->QueryInterface(cIExtraProduct::kInterfaceId, extra.AsPPVoid());
}

// 0x397730 (1302 B). A decoration counts as removed even when its package is not known.
bool cTSCustomContentSupport::Remove(cIContentProduct *product, ContentProductSet *removed)
{
    removed->clear();
    cITSCatalog *const catalog = GetCachedCatalog();
    if (!product || !catalog || !catalog->AllSegmentsOfKindOne(product)) return false;
    removed->insert(ContentProductRef(product));

    cRZAutoRefCount<cIObjectProduct> object;
    if (product->QueryInterface(cIObjectProduct::kInterfaceId, object.AsPPVoid())) return RemoveObject(object.Get(), removed);

    cRZAutoRefCount<cIFenceProduct> fence;
    if (product->QueryInterface(cIFenceProduct::kInterfaceId, fence.AsPPVoid())) {
        ContentPackageRef package;
        if (!RemovePackage(catalog, product, &package)) return false;
        catalog->RemoveFence(fence.Get());
        return true;
    }

    cRZAutoRefCount<cIPatternProduct> pattern;
    if (product->QueryInterface(kPatternProductIid, pattern.AsPPVoid())) {
        ContentPackageRef package;
        if (!RemovePackage(catalog, product, &package)) return false;
        catalog->RemovePattern(pattern.Get());
        return true;
    }

    cRZAutoRefCount<cIRoofPatternProduct> roofPattern;
    if (product->QueryInterface(kRoofPatternProductIid, roofPattern.AsPPVoid())) {
        ContentPackageRef package;
        if (!RemovePackage(catalog, product, &package)) return false;
        catalog->RemoveRoofPattern(roofPattern.Get());
        return true;
    }

    cRZAutoRefCount<cITSProductTerrainPaint> paint;
    if (product->QueryInterface(kTerrainPaintProductIid, paint.AsPPVoid())) {
        ContentPackageRef package;
        if (!RemovePackage(catalog, product, &package)) return false;
        catalog->RemoveTerrainPaint(paint.Get());
        return true;
    }

    cRZAutoRefCount<cIExtraProduct> extra;
    if (product->QueryInterface(cIExtraProduct::kInterfaceId, extra.AsPPVoid())) {
        if (auto *const occupants = static_cast<cITSNHoodOccupantManager *>(TSGlobals()->GetOccupantManager()))
            occupants->FindLinkedOccupants(extra.Get());
        ContentPackageRef package;
        if (RemovePackage(catalog, product, &package)) catalog->RemoveExtra(extra.Get());
        return true;
    }
    return false;
}

// 0x397c50 (1460 B): every definition of the object's resource group goes: the objects of each deleted, the inventories
// told, its product out of the catalogue and into `removed`. The definitions themselves are only dropped with the package.
bool cTSCustomContentSupport::RemoveObject(cIObjectProduct *object, ContentProductSet *removed)
{
    uint32_t group;
    if (!object || !object->GetResource(&group)) return false;
    cITSGlobals *const globals = TSGlobals();
    ObjectDefinitionsView *const definitions = ObjectDefinitions(globals);
    auto *const objects = As<ObjectsView>(globals->GetObjectTable());
    cITSCatalog *const catalog = globals->GetCatalog();
    cITSNeighborhood *const neighborhood = globals->GetNeighborhood();

    SelectorSet selectors;
    definitions->GetDefinitionsOfGroup(group, &selectors);
    using ObjectProductRef = cRZAutoRefCount<cIObjectProduct>;
    std::set<ObjectProductRef, ProductAddressLess> products;
    for (cITSObjectSelector *const selector : selectors) {
        objects->DeleteObjectsOfType(selector->GetGUID());
        objects->FlushPendingDeletes();
        if (neighborhood) neighborhood->NotifyMembers(selector->GetGUID());
        if (auto *const product = static_cast<cIObjectProduct *>(catalog->FindObject(selector)))
            products.insert(ObjectProductRef(product));
    }
    for (const ObjectProductRef &product : products) {
        removed->insert(ContentProductRef(product.Get()));
        catalog->RemoveObject(product.Get());
    }

    ContentPackageRef package;
    if (!RemovePackage(catalog, object, &package)) return false;
    for (cITSObjectSelector *const selector : selectors) definitions->RemoveDefinition(selector);
    selectors.clear();
    return true;
}

// ---- pictures (slots 16 and 28) ----

// 0x39a2f0 (1081 B): each picture the thumbnail service holds of the lot once, 300 pixels square.
void cTSCustomContentSupport::ExportLotPictures()
{
    constexpr uint32_t kPictureSize = 300;
    mPackageFiles.clear();
    const auto services = GetService<cITSUIServiceManager, cTSUIServiceManager::kServiceId, 0xebd09b07>();
    if (!services) return;
    auto *const thumbnails = static_cast<ThumbnailLotPicturesView *>(services->GetService3());
    if (!thumbnails) return;

    const uint32_t group = mPersist->GetGroupIdForPath(mLot->GetName());
    cIGZPersistResourceKeyList keys;
    const uint32_t count = mPersist->ListKeys(&keys, group, kImageType);
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t high;
        uint32_t number;
        bool first;
        bool second;
        if (!thumbnails->DecodeLotPicture(keys[i].instance, &high, &number, &first, &second)) continue;
        ContentString name;
        name.s.Sprintf("lot_%d_%d_%d.jpg", number, first, second);
        const bool exported = std::any_of(mPackageFiles.begin(), mPackageFiles.end(),
                                          [&](const ContentString &file) { return file.s.mString == name.s.mString; });
        if (exported) continue;
        ContentString path(mDownloadsPath);
        path.s.mString += name.s.mString;
        cRZAutoRefCount<cIGZBuffer> picture;
        if (thumbnails->GetScaledLotPicture(&keys[i], mLot->GetBaseLotInfo(), kPictureSize, kPictureSize, cIGZBuffer::kIid,
                                            picture.AsPPVoid()) &&
            WriteFramedPicture(picture.Get(), &path.s)) {
            mWrittenFiles.push_back(path);
            mPackageFiles.push_back(name);
        }
    }
}

// 0x396070 (799 B): a copy of the frame image with the picture stretched and blended over all of it.
bool cTSCustomContentSupport::WriteFramedPicture(cIGZBuffer *picture, const cIGZString *path)
{
    constexpr uint32_t kLockForDrawing = 0x8010;
    constexpr uint32_t kJpeg = 2;
    constexpr uint32_t kBestQuality = 100;
    static constexpr cGZPersistResourceKey kFrameKey{kImageType, 0x499db772, 0x4e090ec4, 0};
    if (!picture) return false;

    cRZAutoRefCount<cIGZPersistBufferResource> frameResource;
    if (!static_cast<uint8_t>(
            mPersist->GetResource(&kFrameKey.type, cIGZPersistBufferResource::kIid, frameResource.AsPPVoid(), 0, 0)))
        return false;
    cRZAutoRefCount<cIGZBuffer> frame;
    frameResource->QueryBuffer(cIGZBuffer::kIid, frame.AsPPVoid());

    cRZAutoRefCount<cIGZBuffer> canvas;
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(kBufferClass, cIGZBuffer::kIid, canvas.AsPPVoid()))) return false;
    const cGZColorType colors = frame->GetNativeColorType();
    canvas->Init(frame->GetWidth(), frame->GetHeight(), colors.format, colors.bits);
    if (canvas->Lock(kLockForDrawing)) {
        canvas->Blt(frame.Get(), frame->GetBoundsPtr(), canvas->GetBoundsPtr(), nullptr);
        canvas->Unlock(kLockForDrawing);
    }

    cRZAutoRefCount<cIGZDrawContext> context;
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(kDrawContextClass, cIGZDrawContext::kIid, context.AsPPVoid()))) return false;
    context->SetTarget(canvas.Get());
    context->SetBlendMode(cIGZDrawContext::kBlendAlpha);
    context->SetTextureModulate(1);
    context->SetColor(0xffffffffu);
    context->DrawTextureStretched(picture, picture->GetBoundsPtr(), canvas->GetBoundsPtr());
    context->SetTarget(nullptr);

    const cRZAutoRefCount<cRZFile> file(new cRZFile(*path));
    if (!file->Open(2, 1, 1)) return false;
    cRZAutoRefCount<cIGZGimexFactory> images;
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(kImageFactoryClass, cIGZGimexFactory::kIid, images.AsPPVoid()))) return false;
    images->WriteStream(As<ifaces::cIGZFile>(file.Get()), kJpeg, canvas.Get(), kBestQuality);
    file->Close();
    return true;
}

// ---- the hooks' entry points ----

using ContentAdapters = cTSCustomContentSupportAdapters;

uint32_t __fastcall ContentAdapters::OpenSources(Self *self, void *, ContentImports *imports) { return self->OpenSources(*imports); }
uint32_t __fastcall ContentAdapters::InstallLot(Self *self, void *, ContentImports *imports) { return self->InstallLot(*imports); }
uint32_t __fastcall ContentAdapters::InstallPackages(Self *self, void *, ContentImports *imports)
{
    return self->InstallPackages(*imports);
}
uint32_t __fastcall ContentAdapters::CopySources(Self *self, void *, ContentImports *imports) { return self->CopySources(*imports); }
void __fastcall ContentAdapters::CloseSources(Self *, void *, ContentImports *imports) { Self::CloseSources(*imports); }
void __fastcall ContentAdapters::GetInstallDirectory(Self *, void *, uint32_t type, cRZString *directory)
{
    Self::GetInstallDirectory(type, directory);
}
void __fastcall ContentAdapters::AnnounceImport(Self *self, void *, const ContentImport *import) { self->AnnounceImport(*import); }
void __fastcall ContentAdapters::AddObjectsToCatalog(Self *, void *, const ContentImport *import)
{
    Self::AddObjectsToCatalog(*import);
}
bool __fastcall ContentAdapters::HasPackage(Self *self, void *, const ContentKey *key) { return self->HasPackage(key); }
bool __fastcall ContentAdapters::RemoveObject(Self *, void *, cIObjectProduct *object, ContentProductSet *removed)
{
    return Self::RemoveObject(object, removed);
}
bool __fastcall ContentAdapters::SameFile(cRZFileName *name, void *, cRZFileName *other)
{
    return custom_content::SameFile(*name, *other);
}
