// cTSCustomContentSupport: packing a Sim with the custom parts it wears into an archive (slot 4) and importing what was
// downloaded (slot 12). RVAs are 1.18.0.187.
#include "ts/cTSCustomContentSupport.h"

#include "app/AppInit.h" // GetAppOptionText
#include "cas/cTSMeshOverlayEntry.h"
#include "cas/cTSSkinBase.h"
#include "cas/cTSSimOutfitData.h"
#include "cas/cTSSkinEntry.h"
#include "cas/cTSSkinMaterialOverride.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "game/vtable.h" // As
#include "gz/PadSlots.h"
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZPersistResourceManager.h"
#include "misc/UtilitiesE.h" // GetCachedQueriedObject
#include "rz/DirectoryScan.h"
#include "rz/PathFileOps.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/cRZFileName.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cGeometryNode.h"
#include "sg/cGeometryNodeIterators.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cSGResource.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "ts/cTSArchiveReader.h"
#include "ts/cTSArchiveWriter.h"
#include "ts/cTSContentRegistry.h"
#include "ts/cTSCustomContentSupportUpload.h"
#include "ts/cTSPersistResKeyList.h"
#include "ts/cTSPersistSystem.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <iterator>
#include <new>
#include <string>
#include <unordered_set>

namespace {

using custom_content::TableText;
using nTSCASCore::cITSMeshOverlayEntry;
using nTSCASCore::cITSSimOutfitData;
using nTSCASCore::cITSSkinEntry;
using nTSCASCore::cITSSkinEntryBase;
using nTSCASCore::cITSTextureOverlayEntry;

constexpr uint32_t kPersistService = 0x056b906e;
constexpr uint32_t kPersistSystemIid = 0x9af5e924; // cITSPersistSystem
constexpr uint32_t kSkinEntryBaseIid = 0x8c1571d6;
constexpr uint32_t kSkinEntryIid = 0xebcf3e20;
constexpr uint32_t kTextureOverlayIid = 0x2c1fd89d;
constexpr uint32_t kMeshOverlayIid = 0x0c1fe23e;
constexpr uint32_t kSimOutfitIid = 0xac598ea8;
constexpr uint32_t kSimFragmentIid = 0x0c560f33;

constexpr uint32_t kOutfitPartListInstance = 0x43464b4b; // the list of an outfit's fragments, in the outfit's group

constexpr uint16_t kCustomContent = 0; // content registry entries
constexpr uint16_t kNoProduct = 0xffff;

// What puts one part into an outfit's catalogue entry (nTSCASCore::cTSSimFragment, vtable 0xe8ad90) as this code calls it.
class SimFragmentTextsView : public padslots::PadAfter<cIGZPersistResource, 3> {
public:
    virtual const cGZPersistResourceKey *GetStringSet() = 0; // slot 15 (0x1c6e40): the string table of its texts
};
class SimFragmentIndexView : public padslots::PadAfter<SimFragmentTextsView, 1> {
public:
    virtual uint16_t GetStringIndex() = 0; // slot 17 (0xb90a40)
};
class SimFragmentView : public padslots::PadAfter<SimFragmentIndexView, 3> {
public:
    virtual const cGZPersistResourceKey *GetPartKey() = 0; // slot 21 (0x60abb0)
};

bool operator==(const cGZPersistResourceKey &a, const cGZPersistResourceKey &b)
{
    return a.type == b.type && a.group == b.group && a.instance == b.instance && a.resource == b.resource;
}
struct ResourceKeyHash {
    size_t operator()(const cGZPersistResourceKey &key) const { return key.type ^ key.group ^ key.instance ^ key.resource; }
};
struct ResourceKeyEqual {
    bool operator()(const cGZPersistResourceKey &a, const cGZPersistResourceKey &b) const { return a == b; }
};
using ResourceKeySet = std::unordered_set<cGZPersistResourceKey, ResourceKeyHash, ResourceKeyEqual>;
using PathSet = std::unordered_set<std::string>;

// A service of the framework, counted while the reference lives.
template <class Service, uint32_t kService, uint32_t kIid> cRZAutoRefCount<Service> GetService()
{
    cRZAutoRefCount<Service> service;
    QueryServiceInto<kService, kIid>(service.AsPPVoid());
    return service;
}
cRZAutoRefCount<cITSPersistSystem> GetPersistSystem() { return GetService<cITSPersistSystem, kPersistService, kPersistSystemIid>(); }
cRZAutoRefCount<cITSContentRegistry> GetContentRegistry()
{
    return GetService<cITSContentRegistry, cTSContentRegistry::kServiceId, cTSContentRegistry::kIid>();
}

cITSPersistSystem *PersistSystem() { return CachedService<cITSPersistSystem, ts2_rva_10faf6c, kPersistService, kPersistSystemIid>(); }

// The resource as the interface asked for, loaded when it is not in memory.
bool LoadResource(cITSPersistSystem *persist, const cGZPersistResourceKey &key, uint32_t iid, void **out)
{
    return static_cast<uint8_t>(persist->GetResource(&key.type, iid, out, 0, 0)) != 0;
}

const cRZString &FullPath(cRZFileName &file)
{
    file.Assemble(0xf);
    return file.mFull;
}

ContentType FaceOverlayType(uint32_t subtype)
{
    return subtype <= kContentEyeMakeup - kContentFacialhair ? static_cast<ContentType>(kContentFacialhair + subtype) : kContentMisc;
}

// ---- what an outfit is made of ----

void AddResourcePackage(nGZSceneGraph::cISGResource *resource, ContentPackages *packages)
{
    cGZPersistResourceKey key;
    custom_content::AddPackageOf(resource->CopyKeyTo(&key), packages);
}

// The packages of the materials bound to the subsets of the shape's first part.
void AddMaterialPackages(nGZSceneGraph::cIShape *shape, ContentPackages *packages)
{
    using namespace nGZSceneGraph;
    cGeometrySubsetRange range;
    static_cast<cIGeometryNode *>(shape->FirstPartObject2())->GetSubsetNames(&range);
    auto *const subset = static_cast<cIGeometryNameIterator *>(range.mCursor);
    for (; !subset->IsEqual(static_cast<cIGeometryNameIterator *>(range.mEnd)); subset->Next()) {
        const char *const name = shape->MaterialNameOf(subset->Get());
        if (!name) continue;
        cIMaterialManager *const materials = GetCachedQueriedObject();
        const MaterialInfo info = materials->GetInfo(static_cast<int32_t>(materials->FindOrLoad(name)));
        if (info.material) AddResourcePackage(static_cast<cIMaterialDefinition *>(info.material)->GetResourceConst(), packages);
    }
    if (range.mEnd) range.mEnd->Release();
    if (range.mBegin) range.mBegin->Release();
    if (range.mCursor) range.mCursor->Release();
}

// The packages of the materials of every shape the node, or the first below it with shapes, shows.
void AddNodeMaterialPackages(cITSPersistSystem *persist, const cGZPersistResourceKey &nodeKey, ContentPackages *packages)
{
    using namespace nGZSceneGraph;
    cRZAutoRefCount<cICompositionTreeNode> node;
    if (!LoadResource(persist, nodeKey, cICompositionTreeNode::kIid, node.AsPPVoid())) return;
    auto *const shapes = static_cast<cIShapeRefNode *>(ShapeRefOfNodeOrSubtree(node.Get()));
    if (!shapes) return;
    const cShapeRange range = shapes->GetShapes();
    for (cIShape **shown = range.mFirst; shown != range.mEnd; ++shown) {
        cRZAutoRefCount<cIShape> shape;
        cGZPersistResourceKey key;
        if (LoadResource(persist, *(*shown)->GetResource()->CopyKeyTo(&key), cIShape::kIid, shape.AsPPVoid()))
            AddMaterialPackages(shape.Get(), packages);
    }
}

void AddPartPackages(cITSPersistSystem *persist, const cGZPersistResourceKey &partKey, ContentPackages *packages)
{
    custom_content::AddPackageOf(&partKey, packages);
    cRZAutoRefCount<cITSSkinEntry> part;
    if (!LoadResource(persist, partKey, kSkinEntryIid, part.AsPPVoid())) return;
    const cGZPersistResourceKey shapeKey = part->GetShapeKey();
    const cGZPersistResourceKey nodeKey = part->GetResourceKey();
    if (shapeKey.instance) custom_content::AddPackageOf(&shapeKey, packages);
    if (nodeKey.instance) {
        custom_content::AddPackageOf(&nodeKey, packages);
        AddNodeMaterialPackages(persist, nodeKey, packages);
    }
    nTSCASCore::MaterialOverrideList overrides; // not counted
    part->GetMaterialOverrides(overrides);
    for (nTSCASCore::cITSSkinMaterialOverride *const material : overrides) {
        const cGZPersistResourceKey key = material->GetResourceKey();
        custom_content::AddPackageOf(&key, packages);
    }
}

// ---- downloaded files ----

// What the downloader puts after a name to keep two downloads of it apart ("_0001"), or nothing.
cRZString DownloadSuffix(const cRZString &name)
{
    constexpr uint32_t kLength = 5;
    const std::string &text = name.mString;
    const size_t mark = text.rfind('_');
    if (mark == std::string::npos || text.size() - mark != kLength) return cRZString();
    // ORIGINAL-BUG: a digit after the mark is enough: every round of the original's loop over the suffix tests that same
    // character (0x39d630-0x39d667).
    if (!std::isdigit(static_cast<unsigned char>(text[mark + 1]))) return cRZString();
    return cRZString(text.substr(mark));
}

} // namespace

// ---- the content of a resource ----

cRZString *__cdecl custom_content::FormatKey(const uint32_t *key, cRZString *out)
{
    out->Sprintf("%08x%08x%08x%08x", key[0], key[1], key[2], key[3]);
    return out;
}

// 0x39b200 (501 B).
uint32_t __cdecl custom_content::ContentTypeOf(cITSSkinEntryBase *part)
{
    enum SkinType : uint32_t { kClothing = 1, kSkintone = 2, kHairtone = 3, kTextureOverlay = 4, kMeshOverlay = 5 };
    enum PartBit : uint32_t { kTop = 4, kFullbody = 8, kBottom = 0x10, kAccessory = 0x20 };
    switch (part->GetSkinType()) {
    case kClothing: {
        cRZAutoRefCount<cITSSkinEntry> clothing;
        part->QueryInterface(kSkinEntryIid, clothing.AsPPVoid());
        switch (clothing->GetSkinEntryBase()->GetParts()) {
        case kTop: return kContentTop;
        case kFullbody: return kContentFullbody;
        case kBottom: return kContentBottom;
        case kAccessory: return kContentAccessory;
        default: return kContentMisc;
        }
    }
    case kSkintone: return kContentSkintone;
    case kHairtone: return kContentHairtone;
    case kTextureOverlay: {
        cRZAutoRefCount<cITSTextureOverlayEntry> overlay;
        part->QueryInterface(kTextureOverlayIid, overlay.AsPPVoid());
        return FaceOverlayType(overlay->GetSubtype());
    }
    case kMeshOverlay: {
        cRZAutoRefCount<cITSMeshOverlayEntry> overlay;
        part->QueryInterface(kMeshOverlayIid, overlay.AsPPVoid());
        return FaceOverlayType(overlay->GetSubtype());
    }
    default: return kContentMisc;
    }
}

// 0xb61290 (327 B).
uint16_t __cdecl custom_content::ProductOfResource(const cGZPersistResourceKey *key)
{
    constexpr uint16_t kBaseGame = 1;
    auto *const registry =
        CachedService<cITSContentRegistry, ts2_rva_10faf80, cTSContentRegistry::kServiceId, cTSContentRegistry::kIid>();
    int16_t entry = -1;
    if (registry->FindEntryForResource(key, &entry)) return static_cast<uint16_t>(entry);

    const auto productOfCreator = [](const cGZPersistResourceKey &creator) {
        return creator == *nTSCASCore::GetZeroResourceKey() ? kBaseGame : kCustomContent;
    };
    cITSPersistSystem *const persist = PersistSystem();
    cRZAutoRefCount<cITSSkinEntryBase> part;
    if (LoadResource(persist, *key, kSkinEntryBaseIid, part.AsPPVoid())) return productOfCreator(*part->GetCreator());
    cRZAutoRefCount<cITSSimOutfitData> outfit;
    if (LoadResource(persist, *key, kSimOutfitIid, outfit.AsPPVoid())) return productOfCreator(*outfit->GetCreator());
    return kNoProduct;
}

// 0x398600 (281 B).
void __cdecl custom_content::AddPackageOf(const cGZPersistResourceKey *key, ContentPackages *packages)
{
    const auto persist = GetPersistSystem();
    ContentPackageRef package;
    auto *const resources = static_cast<cIGZPersistResourceManager *>(persist->GetResourceManager());
    const bool found = resources->FindSegmentWithKey(*key, package.AsOut()) != 0;
    if (!found || !package) return;
    const bool listed = std::any_of(packages->begin(), packages->end(),
                                    [&](const ContentPackageRef &other) { return other.Get() == package.Get(); });
    if (!listed) packages->push_back(package);
}

// 0x39c580 (1421 B).
void __cdecl custom_content::CollectOutfitPackages(void *sim, ContentPackages *packages)
{
    constexpr uint32_t kSkintoneCategory = 0x80;
    static constexpr uint32_t kParts[] = {8, 4, 0x10, 2, 1, 0x20}; // body, top, bottom, face, hair, accessory
    const auto persist = GetPersistSystem();
    packages->clear();
    if (!sim) return;
    auto *const outfit = As<cITSSimOutfitData>(sim);
    const uint32_t categories[] = {kSkintoneCategory, outfit->GetActiveCategory()};
    for (const uint32_t category : categories) {
        for (const uint32_t part : kParts) {
            const nTSCASCore::ResourceKeyVector *const keys = outfit->FindPartKeys(part, category);
            if (!keys) continue;
            for (const cGZPersistResourceKey &key : *keys) AddPartPackages(persist.Get(), key, packages);
        }
    }
}

// ---- packing a Sim (slot 4) ----

// 0x39eb80 (1194 B). The packages are closed while the archive copies them.
bool cTSCustomContentSupport::InstallSim(cIGZUnknown *outfit, cIGZString *target, cIGZString *description)
{
    const cRZString kSim("sim"); // static in the original (0x100a5b4)
    const cRZString kPart("part"); // 0x100a594
    mCurrent = static_cast<cITSSimOutfitData *>(outfit);
    ContentPackages packages;
    ContentProductIds products;
    CollectParts(&packages, &products);
    if (packages.empty()) return false;

    const ContentPackageRef package = packages.front(); // the outfit's own
    const auto registry = GetContentRegistry();
    ContentKey key{};
    registry->ComputeKey(package.Get(), &key);
    cRZString path;
    package->GetPath(path);

    cRZAutoRefCount<cITSArchiveWriter> archive;
    GZCOM()->GetClassObject(cITSArchiveWriter::kIid, cITSArchiveWriter::kIid, archive.AsPPVoid());
    archive->SetFileName(*target);
    archive->SetType(cRZString("Sim"));
    archive->AddFile(kSim, path, key.mWords, cRZString("0"), *description);
    for (const ContentRecord &record : mRecords)
        archive->AddFile(kPart, record.mPackagePath.s, record.mKey, cRZString("0"), record.mDescription.s);

    ContentStrings files; // not used here
    cRZString versions;
    CollectRequirements(packages, &products, &files, &versions);
    archive->SetGameVersion(versions);

    for (const ContentPackageRef &open : packages) open->Close();
    archive->Write(1);
    for (const ContentPackageRef &closed : packages) closed->Open(true, true);
    return true;
}

// 0x391350 (2249 B): the outfit's package, then those of its parts (each once), and a record of every part. Of the overlays
// of one family only the first counts. A part whose node is custom content is recorded a second time, with the node's
// package.
void cTSCustomContentSupport::CollectParts(ContentPackages *packages, ContentProductIds *products)
{
    cITSPersistSystem *const persist = PersistSystem();
    mRecords.clear();
    packages->clear();
    if (!mCurrent || !persist) return;
    auto *const outfit = mCurrent;
    ContentPackageRef own;
    const cGZPersistResourceKey outfitKey = outfit->GetKey();
    persist->FindBestSegment(&outfitKey.type, cIGZPersistDBSegment::kIID, own.AsPPVoid());
    packages->push_back(own);

    outfit->GetActiveCategory(); // the original does not use it either
    const cGZPersistResourceKey listKey{cTSPersistResKeyList::kClassId, outfit->GetGroup(), kOutfitPartListInstance, 0};
    cRZAutoRefCount<cITSPersistResKeyList> fragments;
    if (!LoadResource(persist, listKey, cTSPersistResKeyList::kInterfaceId, fragments.AsPPVoid())) return;
    const auto registry = GetContentRegistry();
    if (!registry) return;

    PathSet seenPaths;
    ResourceKeySet seenFamilies;
    for (const PersistResKey &listed : *fragments->GetKeyVector()) {
        const cGZPersistResourceKey fragmentKey{listed.type, listed.group, listed.instance, listed.instanceHigh};
        cRZAutoRefCount<SimFragmentView> fragment;
        if (!LoadResource(persist, fragmentKey, kSimFragmentIid, fragment.AsPPVoid())) continue;
        cRZAutoRefCount<cITSSkinEntryBase> part;
        const cGZPersistResourceKey *const partKey = fragment->GetPartKey();
        if (!LoadResource(persist, *partKey, kSkinEntryBaseIid, part.AsPPVoid())) continue;

        ContentRecord record;
        record.mType = custom_content::ContentTypeOf(part.Get());
        bool newFamily = true;
        cRZAutoRefCount<cITSTextureOverlayEntry> texture;
        if (part->QueryInterface(kTextureOverlayIid, texture.AsPPVoid()))
            newFamily = seenFamilies.insert(*texture->GetFamily()).second;
        cRZAutoRefCount<cITSMeshOverlayEntry> mesh;
        if (part->QueryInterface(kMeshOverlayIid, mesh.AsPPVoid())) newFamily = seenFamilies.insert(*mesh->GetFamily()).second;
        if (!newFamily) continue;

        const uint16_t product = part->GetProduct();
        if (product != kNoProduct && product != kCustomContent) products->insert(product);

        ContentPackageRef package;
        cRZString path;
        // The package a resource of the part is in, listed once.
        const auto findPackage = [&](const cGZPersistResourceKey &key) {
            persist->FindBestSegment(&key.type, cIGZPersistDBSegment::kIID, package.AsPPVoid());
            path.mString.clear();
            package->GetPath(path);
            if (seenPaths.insert(path.mString).second) packages->push_back(package);
            record.mPackagePath.s.mString = path.mString;
        };
        ContentKey contentKey{};
        const auto addRecord = [&] {
            registry->ComputeKey(package.Get(), &contentKey);
            std::copy(std::begin(contentKey.mWords), std::end(contentKey.mWords), record.mKey);
            mRecords.push_back(record);
        };

        findPackage(*partKey);
        const cGZPersistResourceKey *const strings = fragment->GetStringSet();
        const TableText description(static_cast<uint16_t>(strings->instance), fragment->GetStringIndex(), strings->group);
        record.mDescription.s.mString = description.value.mString.mString;
        record.mPartKey = *fragment->GetPartKey();
        addRecord();

        cRZAutoRefCount<cITSSkinEntry> clothing;
        if (!part->QueryInterface(kSkinEntryIid, clothing.AsPPVoid())) continue;
        const cGZPersistResourceKey nodeKey = clothing->GetResourceKey();
        if (custom_content::ProductOfResource(&nodeKey) != kCustomContent) continue;
        findPackage(nodeKey);
        addRecord();
    }
}

// 0x39bf30 (1342 B): the products and files the outfit needs besides `packages`: the name of every other package its parts
// are made of, the products those come from, and the versions of all `products`, separated by commas.
void cTSCustomContentSupport::CollectRequirements(const ContentPackages &packages, ContentProductIds *products,
                                                  ContentStrings *files, cRZString *versions)
{
    PathSet seen;
    for (const ContentPackageRef &package : packages) {
        cRZString path;
        package->GetPath(path);
        seen.insert(path.mString);
    }
    cRZString dataDirectory; // read and not used, as in the original
    appinit::GetAppOptionText(appinit::kOptionQueryId, &dataDirectory, 1, 0, -1);

    ContentPackages needed;
    custom_content::CollectOutfitPackages(mCurrent, &needed);
    const auto registry = GetContentRegistry();
    if (!registry) return;
    for (const ContentPackageRef &package : needed) {
        cRZString path;
        package->GetPath(path);
        if (!seen.insert(path.mString).second) continue;
        cRZFileName file(path);
        file.Assemble(0xc); // the name and the extension
        if (file.mFull.IsEqual("skins.package", false)) continue; // every game has it
        files->emplace_back(file.mFull);
        int16_t entry = -1;
        if (!registry->FindEntryForPath(&path, &entry)) continue;
        const auto product = static_cast<uint16_t>(entry);
        if (product != kCustomContent && product != kNoProduct) products->insert(product);
    }
    for (const uint16_t product : *products) {
        ContentVersion version{};
        if (!registry->GetEntryVersion(product, &version)) continue;
        cRZString text;
        text.Sprintf("%d.%d.%d", version.mId, static_cast<int16_t>(version.mMinor), static_cast<int16_t>(version.mMajor));
        if (!versions->mString.empty()) versions->mString += ",";
        versions->mString += text.mString;
    }
}

// ---- importing what was downloaded (slot 12) ----

// 0x39d400 (4816 B, with the two functions below inlined).
bool cTSCustomContentSupport::ImportDownloads()
{
    DirectoryScan scan(&mDownloadsPath.s, false, false, false);
    const cRZString pattern("*.Sims2Import");
    scan.SetPattern(&pattern, true);
    dscan::PathList archives;
    scan.ListFiles(&archives);
    bool imported = true;
    for (const dscan::Path &archive : archives) imported = ImportArchive(archive.s) && imported;
    return imported;
}

// The archive is deleted whether or not its files could be installed.
bool cTSCustomContentSupport::ImportArchive(const cRZString &name)
{
    cRZFileName file(mDownloadsPath.s);
    file.SetFileName(&name, false);
    const cRZString suffix = DownloadSuffix(*file.GetNameSplit());
    cRZAutoRefCount<cITSArchiveReader> archive;
    GZCOM()->GetClassObject(cITSArchiveReader::kIid, cITSArchiveReader::kIid, archive.AsPPVoid());
    archive->SetFileName(FullPath(file));
    const bool imported = ImportArchiveFiles(archive.Get(), suffix);
    archive = nullptr; // before its file goes
    PathDelete(&FullPath(file));
    return imported;
}

// The files the archive lists were downloaded next to it, each named after its content key; those not installed yet are, and
// all of them are deleted.
bool cTSCustomContentSupport::ImportArchiveFiles(cITSArchiveReader *archive, const cRZString &suffix)
{
    uint32_t count;
    if (!archive->GetFileCount(count) || count == 0) return true;
    ContentImportFiles files;
    ContentStrings downloaded;
    for (uint32_t i = 0; i < count; ++i) {
        cRZString sourceName, type, description, version;
        uint32_t length = 0;
        bool hasKey = false;
        ContentKey key{};
        archive->GetFileDetails(i, sourceName, length, type, description, hasKey, key.mWords, version);
        if (!hasKey) continue;

        cRZString fileName;
        custom_content::FormatKey(key.mWords, &fileName);
        fileName.mString += suffix.mString;
        fileName.mString += ".Sims2Tmp";
        cRZFileName path(mDownloadsPath.s);
        path.SetFileName(&fileName, false);
        if (!path.Exists()) continue;
        downloaded.emplace_back(fileName);
        if (IsInstalled(&key, &version)) continue;

        ContentImportFile file;
        FindType(&type, &file.mType);
        std::copy(std::begin(key.mWords), std::end(key.mWords), file.mKey);
        file.mVersion.s.mString = version.mString;
        file.mSourceName.s.mString = sourceName.mString;
        file.mFileName.s.mString = fileName.mString;
        file.mLength = length;
        files.push_back(file);
    }

    const cRZString archiveType(*archive->GetType());
    uint32_t category;
    FindCategory(&archiveType, &category);
    const bool imported = ImportFiles(&files, category);
    cRZFileName path(mDownloadsPath.s);
    for (const ContentString &name : downloaded) {
        path.SetFileName(&name.s, false);
        PathDelete(&FullPath(path));
    }
    return imported;
}

// ---- the hooks' entry points ----

using ContentAdapters = cTSCustomContentSupportAdapters;

void __fastcall ContentAdapters::CollectParts(Self *self, void *, ContentPackages *packages, ContentProductIds *products)
{
    self->CollectParts(packages, products);
}
void __fastcall ContentAdapters::CollectRequirements(Self *self, void *, const ContentPackages *packages, ContentProductIds *products,
                                                     ContentStrings *files, cRZString *versions)
{
    self->CollectRequirements(*packages, products, files, versions);
}
ContentRecord *__fastcall ContentAdapters::ConstructRecord(void *memory, void *) { return ::new (memory) ContentRecord; }
ContentRecord *__fastcall ContentAdapters::CopyRecord(void *memory, void *, const ContentRecord *other)
{
    return ::new (memory) ContentRecord(*other);
}
void __fastcall ContentAdapters::DestroyRecord(ContentRecord *self, void *) { self->~ContentRecord(); }
ContentImportFile *__fastcall ContentAdapters::CopyImportFile(void *memory, void *, const ContentImportFile *other)
{
    return ::new (memory) ContentImportFile(*other);
}
void __fastcall ContentAdapters::DestroyImportFile(ContentImportFile *self, void *) { self->~ContentImportFile(); }
