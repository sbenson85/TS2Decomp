// cTSCustomContentSupport (lane JB): the class in the standalone shape (src/ts/cTSCustomContentSupport.h).
#include "ts/cTSCustomContentSupport.h"

#include "app/AppInit.h" // GetAppOptionText
#include "app/SpecialFolders.h"
#include "cas/cTSMaterialCatalog.h"
#include "cas/cTSModelMaterialEntry.h"
#include "cas/cTSSimOutfitData.h"
#include "game/game.h"
#include "game/vtable.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZString.h"
#include "ifaces/cIGZApp.h"
#include "ifaces/cIGZFrameWork.h"
#include "ifaces/cIGZMessage2Standard.h"
#include "ifaces/cIGZPersistDBSegment.h"
#include "ifaces/cIGZPersistResourceManager.h"
#include "ifaces/cITSPersistSystem.h"
#include "ifaces/cTSObject.h"
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "rz/PathFileOps.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/StringKeyParser.h" // cRZStringHelpers::LowerCase
#include "simantics/cEdithObjectModule.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cTSArchiveWriter.h"
#include "ts/cTSCommonSystem.h"
#include "ts/cTSContentRegistry.h"
#include "ts/cTSCustomContentSupportUpload.h"
#include "ts/cTSFamily.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPersistSystem.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"

#include <new>
#include <set>

using namespace custom_content;

namespace {

// The names a Sims2Pack's XML has for a package's category and for a file's type (its own tokens, not shown to the player).
constexpr const char *kCategoryNames[cTSCustomContentSupport::kCategoryCount] = {
    "Unknown", "Object", "Sim", "Lot", "CompleteSim", "Floor", "Wall", "Roof", "Fence", "DesignTexture",
    "TerrainPaint", "NeighborhoodObject", "Pet",
};
constexpr uint32_t kLotCategory = 3;
constexpr const char *kTypeNames[cTSCustomContentSupport::kTypeCount] = {
    "UnknownType", "Lot", "Family", "Person", "SimSkin", "Object", "WallPattern", "RoofPattern", "FloorPattern",
    "TerrainPaint", "Fence", "FenceArch", "DesignModeResource", "NeighborhoodObject", "Skintone", "Hairtone", "Top",
    "Fullbody", "Bottom", "Accesory", "Facialhair", "Eyebrows", "Lipcolor", "Eyecolor", "FullFaceMakeup",
    "FaceAccesories", "Blush", "EyeMakeup", "Breed", "Misc",
};

cIGZMessageServer2 *MessageServer() { return static_cast<cIGZMessageServer2 *>(GetCachedMessageServer()); }
// "Make the directory unless it exists" (0x1c5031, ours: lane LY).
void EnsureDirectory(cRZString *path) { folders::EnsureDirectory(path); }
// 0x1c2e25 (__cdecl): deletes the file (cRZFile group, not replaced yet).
void RemoveFile(cRZString *path) { PathDelete(path->AsInterface()); }

// The services the slots look up (the image's cached getters 0xb38fb0 / 0xb390c0 / 0xb39070, same shape).
cITSContentRegistry *ContentRegistry() { return CachedService<cITSContentRegistry, ts2_rva_10faf80, 0x0dc7057a, 0xcdb467ae>(); }
cITSPersistSystem *PersistSystem() { return CachedService<cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>(); }
cITSMaterialCatalog *MaterialCatalog()
{
    return CachedService<cITSMaterialCatalog, ts2_rva_10faf7c, cTSMaterialCatalog::kServiceId, cTSMaterialCatalog::kIid>();
}

constexpr uint32_t kRegistryClass = 0x0dc7057a;
constexpr uint32_t kRegistryIid = 0xcdb467ae;
constexpr uint32_t kCommonImplIid = 0xebabd35c; // the app (the framework's slot 37) as cTSAppCommonImpl: it has the paths
constexpr uint32_t kDownloadsPath = 0xece41771; // the app's path id (GetAppOptionText)
constexpr uint32_t kUIServiceManagerIid = 0xebd09b07; // cITSUIServiceManager
constexpr uint32_t kSnapshotSize = 300;
constexpr uint32_t kCommonSystemService = 0x8af76dc8; // cTSCommonSystem
constexpr uint32_t kCommonSystemIid = 0x4af76d8c;
constexpr uint32_t kDeletingFlag = 0x10000; // the object is being deleted (cTSObjectSlice13a.cpp); slot 26 passes over it (0x390fdb)

// 0x1c8151 (__thiscall, original: cRZFileName group): 0 when `name` is not in `directory` (with 0: the directory part).
bool SameDirectory(cRZFileName *name, cRZFileName *directory)
{
    return name->CompareDrivePath(directory, false) != 0;
}

// Adds a counted copy of the text to the list.
void AddText(ServiceRefVector *texts, const std::string &text)
{
    const cRZAutoRefCount<cRZString> copy(new cRZString(text));
    texts->PushBack(copy.Get());
}

// The package the material's resource is in; false when it is in none.
bool FindPackage(cITSModelMaterialEntry *material, cITSPersistSystem *persist, ContentPackageRef *package)
{
    cIGZPersistResource *const resource = material->GetMaterialBase();
    cIGZPersistResourceManager *const manager = ResourceManager(persist);
    return manager->FindSegmentWithKey(resource->GetKey(), package->AsOut()) != 0;
}

void LowerCase(ContentString &text) { reinterpret_cast<cRZStringHelpers *>(&text.s)->LowerCase(); }

// Slots 20 / 21: the name's characters (slot 7 the length first, then slot 6 the text) lower-cased, looked up.
uint32_t FindName(const ContentNameMap &names, const cIGZString *name)
{
    const uint32_t length = name->Strlen();
    const char *const chars = name->Data();
    ContentString key;
    key.s.mString.assign(chars, length);
    LowerCase(key);
    const auto found = names.find(key);
    return found != names.end() ? found->second : 0;
}

} // namespace

// ---- construction ----

// 0x38e0a0 (2463 B): the service base (id 0xac59cfaf, priority -1,000,000), the members empty, then the category names
// (slot 18 for 0..12, lower-cased; an existing name keeps its first index) and "assets" -> 2, the type names (slot 19 for
// 0..29) and "pet" -> 0x1c, "sim" -> 4, "part" -> 4. +0xc9..+0xcb are not written.
cTSCustomContentSupport::cTSCustomContentSupport()
    : rz::cRZSystemService(kServiceId, kPriority), mLot(nullptr), mCurrent(nullptr), mSimCatalogsChanged(false)
{
    for (uint32_t i = 0; i < kCategoryCount; ++i) {
        ContentString name;
        cTSCustomContentSupport::GetCategoryName(i, name.Interface());
        LowerCase(name);
        mCategories.try_emplace(name, i);
    }
    mCategories.try_emplace(ContentString("assets"), 2u);
    for (uint32_t i = 0; i < kTypeCount; ++i) {
        ContentString name;
        cTSCustomContentSupport::GetTypeName(i, name.Interface());
        LowerCase(name);
        mTypes.try_emplace(name, i);
    }
    mTypes.try_emplace(ContentString("pet"), 0x1cu);
    mTypes.try_emplace(ContentString("sim"), 4u);
    mTypes.try_emplace(ContentString("part"), 4u);
}

// 0x38f420 (459 B): the members in reverse order (the type and category maps, the records, the snapshot path, the package
// files, +0x58, the written files, the persist system and registry released, the downloads path), then the base.
cTSCustomContentSupport::~cTSCustomContentSupport() noexcept {}

cITSCustomContentSupport *__cdecl cTSCustomContentSupport::Create() { return new cTSCustomContentSupport; }

cTSCustomContentSupport *__fastcall cTSCustomContentSupportAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTSCustomContentSupport;
}

uint32_t __fastcall cTSCustomContentSupportAdapters::StateCode(const cTSCustomContentSupport *self, void *)
{
    return self->StateCode();
}

// ---- cIGZUnknown ----

// 0x39f030: cITSCustomContentSupport -> +0x20 (counted through the primary face's AddRef), else the service's.
bool cTSCustomContentSupport::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kIid) return rz::cRZSystemService::QueryInterface(riid, out);
    *out = static_cast<cITSCustomContentSupport *>(this);
    AddRef();
    return true;
}

uint32_t cTSCustomContentSupport::AddRef() { return rz::cRZSystemService::AddRef(); }
uint32_t cTSCustomContentSupport::Release() { return rz::cRZSystemService::Release(); }

// ---- cIGZSystemService ----

// 0x39cbb0 (337 B): whether the app (the framework's slot 37 object) is a cTSAppCommonImpl, the registry and the persist
// system kept, the downloads path filled and made when it is, the import message registered, then the base's.
bool cTSCustomContentSupport::Init()
{
    bool hasPaths = false;
    if (cIGZFrameWork *const framework = RZFramework()) {
        if (void *const app = framework->Application()) {
            ContentRef common;
            hasPaths = As<ifaces::cIGZApp>(app)->QueryInterface(kCommonImplIid, common.AsPPVoid());
        }
    }
    ScopedRef registry{nullptr};
    if (cIGZFrameWork *const framework = RZFramework()) framework->GetSystemService(kRegistryClass, kRegistryIid, &registry.mObject);
    mRegistry.Assign(static_cast<cITSContentRegistry *>(registry.mObject));
    mPersist.Assign(static_cast<cITSPersistSystem *>(PersistSystem()));
    if (hasPaths) {
        appinit::GetAppOptionText(kDownloadsPath, &mDownloadsPath.s, 1, 0, 0xffffffffu);
        EnsureDirectory(&mDownloadsPath.s);
    }
    MessageServer()->AddNotification(MessageTarget(), kImportMessage);
    const bool result = rz::cRZSystemService::Init(); // the base's (shared 0x144910): true
    registry.ReleaseObject();
    return result;
}

// 0x39fac0: the import message unregistered, then the base's.
bool cTSCustomContentSupport::Shutdown()
{
    MessageServer()->RemoveNotification(MessageTarget(), kImportMessage);
    return rz::cRZSystemService::Shutdown();
}

// 0x39a1d0 (286 B).
void cTSCustomContentSupport::SaveSnapshot(cITSFamily *family)
{
    if (!family || !mSnapshotPath.s.Strlen()) return;
    cRZAutoRefCount<cITSUIServiceManager> services;
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(cTSUIServiceManager::kServiceId, kUIServiceManagerIid, services.AsPPVoid());
    cRZAutoRefCount<cIGZBuffer> picture;
    if (!services || !services->GetService3()) return;
    auto *const thumbnails = static_cast<cITSUIThumbnailService *>(services->GetService3());
    if (thumbnails->GetFittedFamilyThumbnail(family->GetFamilyId(), kSnapshotSize, kSnapshotSize, cIGZBuffer::kIid, picture.AsPPVoid()) &&
        WriteFramedPicture(picture.Get(), &mSnapshotPath.s))
        mWrittenFiles.push_back(mSnapshotPath);
}

// ---- cIGZMessageTarget2 ----

// 0x398210: 0xc5 runs the import (slot 12); the message is not checked for null.
bool cTSCustomContentSupport::DoMessage(void *message)
{
    if (As<ifaces::cIGZMessage2Standard>(message)->GetType() != kImportMessage) return false;
    ImportDownloads();
    return true;
}

// ---- cITSCustomContentSupport ----

// 0x39eaa0 (212 B): the lot prepared (slot 13), installed into `target` (slot 5) and the state reset (slot 6) when that
// worked; slot 15 gets the keys, which are then released.
bool cTSCustomContentSupport::InstallFile(void *lotName, void *target)
{
    ServiceRefVector keys{};
    uint32_t size; // not used here
    bool ok = PrepareLot(static_cast<const cIGZString *>(lotName), &keys, &size);
    if (ok) {
        ok = Install(target);
        if (ok) Reset();
    }
    ClosePackages(&keys);
    keys.ReleaseAndFree();
    return ok;
}

// Folded 0x1ae2f0 (`mov eax, [ecx]; jmp [eax + 0x28]`): slot 10 through the object's own vtable.
void cTSCustomContentSupport::Reset() { Cleanup(); }

// 0x39fd30 (773 B): the lot and the current object dropped, the written-files list emptied (the files stay), +0x58
// deleted when there and emptied, every package file (the downloads path + its name) deleted when there, the list
// emptied, the snapshot deleted when there and emptied, each record's file (its resource's slot 11) deleted unchecked,
// the records dropped.
void cTSCustomContentSupport::Cleanup()
{
    mLot = nullptr;
    mCurrent = nullptr;
    mWrittenFiles.clear();
    if (cRZFile::PathExists(*mXmlPath.Interface())) RemoveFile(&mXmlPath.s);
    mXmlPath.s.mString.clear();
    const int32_t count = int32_t(mPackageFiles.size());
    for (int32_t i = 0; i < count; ++i) {
        ContentString path;
        path.s.mString.assign(mDownloadsPath.s.mString);
        path.s.mString.append(mPackageFiles[i].s.mString);
        if (cRZFile::PathExists(*path.Interface())) RemoveFile(&path.s);
    }
    mPackageFiles.clear();
    if (cRZFile::PathExists(*mSnapshotPath.Interface())) RemoveFile(&mSnapshotPath.s);
    mSnapshotPath.s.mString.clear();
    for (ContentRecord &record : mRecords) {
        if (!record.mResource) continue;
        ContentString path;
        record.mResource->GetPath(path.s);
        RemoveFile(&path.s);
    }
    mRecords.clear();
}

// 0x39e820 (632 B).
bool cTSCustomContentSupport::Install(void *target)
{
    cRZAutoRefCount<cITSArchiveWriter> archive;
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(cITSArchiveWriter::kIid, cITSArchiveWriter::kIid, archive.AsPPVoid()))) return false;
    if (!archive->SetFileName(*static_cast<const cIGZString *>(target))) return false;
    bool typed;
    {
        ContentString type(kCategoryNames[kLotCategory]);
        typed = archive->SetType(*type.Interface());
    }
    if (!typed) return false;
    cRZAutoRefCount<cITSCommonSystem> common;
    if (cIGZFrameWork *const framework = RZFramework()) framework->GetSystemService(kCommonSystemService, kCommonSystemIid, common.AsPPVoid());
    ContentString versions;
    common->GetContentVersions(versions.Interface());
    if (!archive->SetGameVersion(*versions.Interface())) return false;
    ContentString noDescription;
    for (const ContentRecord &record : mRecords) {
        ContentString path;
        if (!record.mResource) continue;
        record.mResource->GetPath(path.s);
        archive->AddFile(cRZString(kTypeNames[record.mType]), path.s, record.mKey, record.mVersion.s, noDescription.s);
    }
    return archive->Write(1);
}

// 0x39cd10 (599 B).
bool cTSCustomContentSupport::Commit()
{
    ServiceRefVector names{};
    for (ContentRecord &record : mRecords) {
        ContentString text;
        if (!record.mResource) continue;
        AddText(&names, FormatKey(record.mKey, &text.s)->mString);
    }
    const bool ok = GetWebService()->CommitUpload(&names, StateCode(), true);
    if (!ok) Cleanup();
    names.ReleaseAndFree();
    return ok;
}

// 0x39faf0 (572 B): nothing (0) without written files or +0x58. The written files that are there, as new counted strings,
// with the state code, +0x58 and `value` to the service 0x8bfc2f67's slot 9: its result. `unused` is not read.
uint32_t cTSCustomContentSupport::SubmitWrittenFiles(uint32_t, uint32_t value)
{
    if (mWrittenFiles.empty() || !mXmlPath.s.Strlen()) return 0;
    ServiceRefVector files{};
    for (size_t i = 0; i < mWrittenFiles.size(); ++i) {
        if (!cRZFile::PathExists(*mWrittenFiles[i].Interface())) continue;
        AddText(&files, mWrittenFiles[i].s.mString);
    }
    const uint32_t result = GetWebService()->SubmitUpload(StateCode(), &files, mXmlPath.Interface(), value);
    files.ReleaseAndFree();
    return result;
}

uint32_t cTSCustomContentSupport::StateCode() const
{
    if (mCurrent) return mCurrent->GetSpecies() != nTSCASCore::kSpeciesHuman ? 4u : 0u;
    return mLot ? 1u : 3u;
}

// 0x391040 (713 B).
void cTSCustomContentSupport::ClosePackages(void *list)
{
    auto *const files = static_cast<ServiceRefVector *>(list);
    cRZFileName downloads(mDownloadsPath.s);
    auto *const manager = As<ifaces::cIGZPersistResourceManager>(PersistSystem()->GetResourceManager());
    const uint32_t count = manager->GetSegmentCount();
    for (uint32_t i = 0; i < files->Size(); ++i) {
        void *const file = files->mFirst[i];
        if (!file) continue;
        const uint32_t length = As<cIGZString>(file)->Strlen();
        const char *const chars = As<cIGZString>(file)->Data();
        ContentString name;
        name.s.mString.assign(chars, length);
        cRZFileName fileName(name.s);
        if (!SameDirectory(&fileName, &downloads)) {
            RemoveFile(&name.s);
            continue;
        }
        for (uint32_t j = 0; j < count; ++j) {
            void *const package = manager->GetSegmentAt(j);
            if (!package) continue;
            ContentString path;
            As<ifaces::cIGZPersistDBSegment>(package)->GetPath(path.Interface());
            if (path.s.CompareTo(*name.Interface(), false) != 0) continue;
            As<ifaces::cIGZPersistDBSegment>(package)->Close();
            if (!As<ifaces::cIGZPersistDBSegment>(package)->Open(1u, 1u)) As<ifaces::cIGZPersistDBSegment>(package)->Open(1u, 0u);
            break;
        }
    }
    for (void **p = files->mFirst; p != files->mLast; ++p)
        if (*p) static_cast<cIGZUnknown *>(*p)->Release();
    files->mLast = files->mFirst;
}

// 0x39cb10 (97 B): the sizes of the written files plus that of +0x58 when it is set and there.
uint32_t cTSCustomContentSupport::WrittenFilesSize()
{
    uint32_t total = 0;
    const size_t count = mWrittenFiles.size();
    for (size_t i = 0; i < count; ++i) total += cRZFile::LengthOfPath(*mWrittenFiles[i].Interface());
    if (mXmlPath.s.Strlen() && cRZFile::PathExists(*mXmlPath.Interface())) total += cRZFile::LengthOfPath(*mXmlPath.Interface());
    return total;
}

// 0x39bed0 / 0x39bf00: the name (the first one for an index past the table) assigned to `out` (its slot 16).
void cTSCustomContentSupport::GetCategoryName(uint32_t index, cIGZString *out)
{
    *out = cRZString(kCategoryNames[index < kCategoryCount ? index : 0]);
}
void cTSCustomContentSupport::GetTypeName(uint32_t index, cIGZString *out)
{
    *out = cRZString(kTypeNames[index < kTypeCount ? index : 0]);
}

// 0x39b0f0 / 0x39c470 (264 B each).
void cTSCustomContentSupport::FindCategory(const cIGZString *name, uint32_t *out) { *out = FindName(mCategories, name); }
void cTSCustomContentSupport::FindType(const cIGZString *name, uint32_t *out) { *out = FindName(mTypes, name); }

// 0x390be0 (407 B): asked of the lead piece or the only piece of each definition in the product's resource group.
bool cTSCustomContentSupport::IsObjectProductUnused(cIObjectProduct *product)
{
    cITSObjectSelector *const sold = product->GetSelector();
    if (!sold) return false;
    auto *const objects = As<cIEdithObjectModule>(TSGlobals()->GetObjectTable());
    auto *const definitions = As<ObjectDefinitionsView>(TSGlobals()->GetObjectDefTable());
    SelectorSet selectors;
    definitions->GetDefinitionsOfGroup(sold->GetModelGroup(), &selectors);
    for (cITSObjectSelector *const selector : selectors) {
        if (!selector) continue;
        ifaces::cITSObjectDefinition *const definition = selector->GetDefinition();
        if (definition && definition->GetField(kGlobalSimObjectField)) continue;
        cITSObjectSelector *const lead = definitions->FindLead(selector);
        if (objects->FindObjectWithGuid((lead ? lead : selector)->GetGUID())) return false;
    }
    return true;
}

// 0x39e6e0 (319 B): the registry knows files, so the material is asked about by the package its resource is in.
bool cTSCustomContentSupport::IsRegistered(cITSModelMaterialEntry *material)
{
    if (!material) return false;
    cITSContentRegistry *const registry = ContentRegistry();
    cITSPersistSystem *const persist = PersistSystem();
    if (!registry) return false;
    ContentPackageRef package;
    if (!FindPackage(material, persist, &package)) return false;
    ContentString path;
    package->GetPath(*path.Interface());
    return registry->IsPathRegistered(path.Interface());
}

// 0x3975d0 (338 B). Needs all three services.
bool cTSCustomContentSupport::RemoveMaterial(cITSModelMaterialEntry *material)
{
    if (!material) return false;
    cITSContentRegistry *const registry = ContentRegistry();
    cITSPersistSystem *const persist = PersistSystem();
    cITSMaterialCatalog *const materials = MaterialCatalog();
    if (!persist || !registry || !materials) return false;
    ContentPackageRef package;
    if (!FindPackage(material, persist, &package)) return false;
    ContentString path;
    package->GetPath(*path.Interface());
    if (!registry->IsPathRegistered(path.Interface()) || !registry->RemoveSegment(package.Get())) return false;
    materials->RemoveEntry(material);
    return true;
}

// 0x390d80 (695 B): both answers false first. The objects are asked even when the material's package isn't found.
void cTSCustomContentSupport::MaterialInUse(cITSObjectSelector *selector, cITSModelMaterialEntry *material, bool *byObject, bool *inOwnPackage)
{
    *byObject = false;
    *inOwnPackage = false;
    if (!material || !selector || !IsRegistered(material)) return;
    ContentPackageRef package;
    if (FindPackage(material, mPersist.Get(), &package)) {
        ContentString path;
        package->GetPath(*path.Interface());
        ServiceRefVector packages{};
        mPersist->GetSegmentsForGroup(selector->GetModelGroup(), &packages);
        const int32_t count = int32_t(packages.Size());
        for (int32_t i = 0; i < count; ++i) {
            auto *const other = static_cast<cIGZPersistDBSegment *>(packages.mFirst[i]);
            ContentString otherPath;
            other->GetPath(*otherPath.Interface());
            if (other == package.Get() || otherPath.s.mString == path.s.mString) {
                *inOwnPackage = true;
                break;
            }
        }
        packages.ReleaseAndFree();
    }
    auto *const objects = As<cIEdithObjectModule>(TSGlobals()->GetObjectTable());
    if (!objects) return;
    for (ifaces::cTSObject *const object : *objects->GetObjectList()) {
        if (object && object->IsAvailable() && !object->TestFlags(kDeletingFlag) && object->HasMaterialOverrideFor(material)) {
            *byObject = true;
            return;
        }
    }
}
