// cTSUIThumbnailService: the packages the pictures are kept in, as the game starts and as neighbourhoods come, go and are
// imported (DoMessage, Import; lane 261222zv).
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSUIThumbnailServiceInternal.h"
#include "ui/cTSUIThumbnailServiceKeyFilter.h"

#include "app/AppInit.h"        // GetAppOptionList
#include "app/SpecialFolders.h" // EnsureDirectory
#include "gz/PadSlots.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "ifaces/cITSDataImportExportContext.h"
#include "rz/PathFileOps.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZFileName.h"
#include "simantics/ServiceRefVector.h"
#include "ts/TSNeighborhoodPaths.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSCatalog.h" // GZStringList
#include "ts/cTSFamilyDataImportExportContext.h"
#include "ts/cTSNeighborhoodDataImportExportContext.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSNeighborhoodManager.h"
#include "ts/cTSPersistDBSegmentT.h"

using namespace thumbsvc;

namespace {

constexpr uint32_t kSegmentIid = 0x656b8f0c; // cIGZPersistDBSegment

// Application options (cTSAppCommonImpl): the directories of the game-wide pictures, and the package of each kind.
constexpr uint32_t kOptionThumbnailDirectories = 0x0be3ca74;
constexpr uint32_t kOptionObjectPackages = 0xcc2a2628;
constexpr uint32_t kOptionProductPackages = 0x0c30cf23;
constexpr uint32_t kOptionRecoloredObjectPackages = 0x6c59eae5;
constexpr uint32_t kOptionDefaultPackages = 0x0c7e9981;
constexpr uint32_t kOptionNeighborhoodObjectPackages = 0x4d5340e0;

// A neighbourhood's packages, after its file prefix.
constexpr char kSimPackage[] = "_SimThumbnails";
constexpr char kFamilyPackage[] = "_FamilyThumbnails";
constexpr char kPackageExtension[] = ".package";

// The kind an opened package gets (cITSPersistDBSegment::GetKind).
constexpr uint32_t kOwnPackageKind = 1;
constexpr uint32_t kImportedPackageKind = 2;
constexpr uint32_t kSegmentTypePackage = 1; // cITSPersistDBSegmentInfo::GetType

constexpr uint32_t kWritableAttribute = 2; // PathSetAttributes

// cITSPersistSystem's slot 21 with the types of its arguments, which ts/cTSPersistSystem.h declares as plain words.
class PackageOpener : public padslots::PadAfter<cIGZUnknown, 18> {
public:
    virtual bool OpenSegment(uint32_t iid, void **out, uint32_t kind, const char *directory, const char *name,
                             uint32_t segmentType, uint32_t addExtension) = 0; // 21
};

// The package `name` (without its extension) in `directory`.
bool OpenPackage(const cRZString &directory, const cRZString &name, uint32_t kind,
                 cRZAutoRefCount<cITSPersistDBSegment> &package)
{
    PackageOpener *const opener = CachedService<PackageOpener, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
    return opener->OpenSegment(cITSPersistDBSegment::kIid, package.AsPPVoid(), kind, directory.ToChar(), name.ToChar(),
                               kSegmentTypePackage, 1);
}

cIGZPersistDBSegment *SegmentOf(cITSPersistDBSegment *package)
{
    return static_cast<cIGZPersistDBSegment *>(package->GetPersistDBSegment());
}

// The game's vector of counted pointers, with their type.
template <class T> class CountedList : public ServiceRefVector {
public:
    CountedList() : ServiceRefVector{} {}
    ~CountedList() { ReleaseAndFree(); }
    CountedList(const CountedList &) = delete;
    CountedList &operator=(const CountedList &) = delete;

    T *operator[](uint32_t index) const { return static_cast<T *>(mFirst[index]); }
    // As the persist system takes it.
    void *const *AsSegments() const { return static_cast<void *const *>(static_cast<const void *>(this)); }
};

cRZString PackageName(const cIGZString &prefix, const char *suffix)
{
    cRZString name(prefix);
    name += suffix;
    return name;
}

// The last directory of a path that ends in '/'.
cRZString LastDirectory(const cRZString &path)
{
    const std::string directory = path.mString.substr(0, path.mString.size() - 1);
    return cRZString(directory.substr(directory.rfind('/') + 1));
}

} // namespace

bool KeyFilterByGroups::IsKeyIncluded(const uint32_t *key)
{
    return mGroups.find(key[1]) != mGroups.end();
}

// ---- moving pictures to a package's group ----------------------------------------------------------------------------

bool cTSUIThumbnailService::AdoptPackage(uint32_t *group, const cRZString *path)
{
    cITSPersistSystem *const persist = PersistSystem();
    cRZFileName parts(*path);
    cRZString directory;
    parts.GetDrivePath(&directory);
    const cRZString name(*parts.GetName());
    cRZAutoRefCount<cITSPersistDBSegment> package;
    if (!OpenPackage(directory, name, kOwnPackageKind, package)) return false;

    const uint32_t newGroup = package->GetSegmentGroup();
    const uint32_t nameGroup = persist->GetGroupIdForNameChars(name.ToChar());
    CountedList<cIGZPersistDBSegment> changed;
    {
        const cRZAutoRefCount<cIGZPersistDBSegment> segment(SegmentOf(package.Get()));
        changed.PushBack(segment.Get());
    }
    persist->FlushRollbackSegments(changed.AsSegments());

    const cRZAutoRefCount<KeyFilterByGroups> oldGroups(new KeyFilterByGroups);
    oldGroups->mGroups.insert(nameGroup);
    if (*group != newGroup) oldGroups->mGroups.insert(*group);
    cIGZPersistResourceKeyList keys;
    SegmentOf(package.Get())->GetResourceKeyList(&keys, oldGroups.Get());
    for (const cGZPersistResourceKey &key : keys) {
        const cGZPersistResourceKey moved{key.type, newGroup, key.instance, key.resource};
        persist->CopyResource(&key, SegmentOf(package.Get()), &moved, SegmentOf(package.Get()));
        SegmentOf(package.Get())->DeleteRecord(key);
    }
    persist->CommitSegmentsWithBackup(changed.AsSegments(), 1);
    *group = newGroup;
    return true;
}

bool cTSUIThumbnailService::AdoptPackages(uint32_t *group, uint32_t option)
{
    GZStringList paths;
    appinit::GetAppOptionList(option, &paths, 1, 0, -1);
    bool adopted = false;
    for (auto path = paths.rbegin(); path != paths.rend(); ++path) {
        const cRZString name(path->c_str());
        if (AdoptPackage(group, &name)) adopted = true;
    }
    return adopted;
}

// ---- messages --------------------------------------------------------------------------------------------------------

bool cTSUIThumbnailService::DoMessage(void *message)
{
    auto *const sent = static_cast<cIGZMessage2 *>(message);
    if (!sent) return false;
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (!sent->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid())) return false;

    switch (sent->GetType()) {
    case kMessageNeighborhoodAdded: {
        cRZAutoRefCount<cIGZString> prefix;
        if (standard->GetString(cRZString::kGZIID_cIGZString, prefix.AsPPVoid())) AddNeighborhood(*prefix.Get());
        return true;
    }
    case kMessageMainNeighborhoodRemoved: {
        cRZAutoRefCount<cIGZString> prefix;
        if (standard->GetString(cRZString::kGZIID_cIGZString, prefix.AsPPVoid())) RemoveNeighborhood(*prefix.Get());
        return true;
    }
    case kMessageNeighborhoodRemoved:
        if (standard->HasData1()) mNeighborhoodImages.erase(standard->GetData1());
        return true;
    case kMessageServiceStart:
        AdoptGamePackages();
        return true;
    case kMessageLoad:
    case kMessageNeighborhoodsChanged:
        mNeighborhoodImages.clear();
        return true;
    default:
        return false;
    }
}

void cTSUIThumbnailService::AddNeighborhood(const cIGZString &prefix)
{
    cRZString directory;
    BuildNeighborhoodThumbnailsPath(&prefix, &directory, true, -1);
    folders::EnsureDirectory(&directory);

    cITSPersistSystem *const persist = PersistSystem();
    cRZString simPackage = PackageName(prefix, kSimPackage);
    mSimGroups.try_emplace(cRZString(prefix), persist->GetGroupIdForPath(&simPackage));

    // The pictures are moved to the package's own group, while the map keeps the one the name stands for.
    cRZString familyPackage = PackageName(prefix, kFamilyPackage);
    uint32_t familyGroup = persist->GetGroupIdForPath(&familyPackage);
    if (mFamilyGroups.try_emplace(cRZString(prefix), familyGroup).second) {
        const cRZString path(directory.mString + familyPackage.mString + kPackageExtension);
        AdoptPackage(&familyGroup, &path);
    }
}

void cTSUIThumbnailService::RemoveNeighborhood(const cIGZString &prefix)
{
    cITSPersistSystem *const persist = PersistSystem();
    cRZString simPackage = PackageName(prefix, kSimPackage);
    mSimGroups.erase(cRZString(prefix));
    persist->ReleaseSegmentsForFile(&simPackage, 1);
    cRZString familyPackage = PackageName(prefix, kFamilyPackage);
    mFamilyGroups.erase(cRZString(prefix));
    persist->ReleaseSegmentsForFile(&familyPackage, 1);

    cRZString directory;
    BuildNeighborhoodThumbnailsPath(&prefix, &directory, true, -1);
    PrepareTreeForDelete(&directory, kWritableAttribute, true);
    RemoveDirectoryPath(&directory, true);

    // Its own picture and those of the neighbourhoods attached to it.
    auto *const manager = static_cast<cITSNeighborhoodManager *>(static_cast<void *>(TSGlobals()->GetNeighborhoodManager()));
    if (auto *const info = static_cast<cITSNeighborhoodInfo *>(manager->GetByName(prefix.ToChar())))
        mNeighborhoodImages.erase(static_cast<uint32_t>(info->GetNumber()));
    CountedList<cITSNeighborhoodInfo> attached;
    manager->GetNamedList(prefix.ToChar(), &attached);
    for (uint32_t i = 0; i < attached.Size(); ++i)
        mNeighborhoodImages.erase(static_cast<uint32_t>(attached[i]->GetNumber()));
}

void cTSUIThumbnailService::AdoptGamePackages()
{
    GZStringList directories;
    appinit::GetAppOptionList(kOptionThumbnailDirectories, &directories, 1, 0, -1);
    for (const GZString &name : directories) {
        cRZString directory(name.c_str());
        folders::EnsureDirectory(&directory);
    }
    AdoptPackages(&mObjectGroup, kOptionObjectPackages);
    AdoptPackages(&mProductGroup, kOptionProductPackages);
    AdoptPackages(&mRecoloredObjectGroup, kOptionRecoloredObjectPackages);
    AdoptPackages(&mDefaultGroup, kOptionDefaultPackages);
    AdoptPackages(&mNeighborhoodObjectGroup, kOptionNeighborhoodObjectPackages);
}

// ---- importing a neighbourhood ---------------------------------------------------------------------------------------

bool cTSUIThumbnailService::Import(ifaces::cITSDataImportExportContext *context)
{
    auto *const controller = static_cast<cITSGameStateController *>(GetGameStateController());
    if (!controller->GetNeighborhoodInfo() || !context) return false;
    cRZAutoRefCount<cITSNeighborhoodDataImportExportContext> neighborhood;
    if (!context->QueryInterface(cITSNeighborhoodDataImportExportContext::kIid, neighborhood.AsPPVoid())) return false;
    cITSPersistSystem *const persist = PersistSystem();
    cRZAutoRefCount<cIGZPersistDBSegment> imported;
    if (!context->QueryHeld(kSegmentIid, imported.AsPPVoid())) return false;
    const auto found = mFamilyGroups.find(*controller->GetNeighborhoodInfo()->GetFilePrefix());
    if (found == mFamilyGroups.end()) return false;
    const uint32_t group = found->second;

    // The imported neighbourhood's family pictures: <its directory>/Thumbnails/<its name>_FamilyThumbnails.
    cRZString path;
    imported->GetPath(path);
    cRZFileName parts(path);
    cRZString directory;
    parts.GetDrivePath(&directory);
    cRZFileName::NormaliseSeparators(&directory, '/'); // and leaves one at the end
    const cRZString thumbnails(directory.mString + "Thumbnails/");
    const cRZString name = PackageName(LastDirectory(directory), kFamilyPackage);
    cRZAutoRefCount<cITSPersistDBSegment> source;
    OpenPackage(thumbnails, name, kImportedPackageKind, source);

    const cGZPersistResourceKey anyFamily{kFamilyType, group, 1, 0};
    cRZAutoRefCount<cITSPersistDBSegment> target;
    persist->FindSegment(&anyFamily.type, cITSPersistDBSegment::kIid, target.AsPPVoid());
    if (!source) return false;

    bool copied = false;
    cIGZPersistResourceKeyList keys;
    if (target && SegmentOf(source.Get())->GetResourceKeyList(&keys, nullptr) != 0) {
        // The families have new ids here.
        for (const cGZPersistResourceKey &key : keys) {
            uint32_t familyId = 0;
            if (!neighborhood->AsFamilyContext()->GetMappedFamilyId(key.instance, &familyId)) continue;
            const cGZPersistResourceKey mapped{key.type, group, familyId, key.resource};
            persist->CopyResource(&key, SegmentOf(source.Get()), &mapped, SegmentOf(target.Get()));
        }
        copied = true;
    }
    static_cast<cIGZPersistResourceManager *>(persist->GetResourceManager())->RemoveSegment(SegmentOf(source.Get()));
    SegmentOf(source.Get())->Close();
    return copied;
}

// ---- the game's vtable slots -----------------------------------------------------------------------------------------

bool __fastcall cTSUIThumbnailServiceAdapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<Service *>(face)->Service::DoMessage(message);
}

bool __fastcall cTSUIThumbnailServiceAdapters::Import(cITSDataContainer *face, void *,
                                                      ifaces::cITSDataImportExportContext *context)
{
    return static_cast<Service *>(face)->Service::Import(context);
}

bool __fastcall KeyFilterByGroupsAdapters::IsKeyIncluded(KeyFilterByGroups *self, void *, const uint32_t *key)
{
    return self->KeyFilterByGroups::IsKeyIncluded(key);
}

KeyFilterByGroups *__fastcall KeyFilterByGroupsAdapters::DeletingDestructor(KeyFilterByGroups *self, void *, uint32_t flags)
{
    self->KeyFilterByGroups::~KeyFilterByGroups();
    if (flags & 1) ::operator delete(self, sizeof(KeyFilterByGroups));
    return self;
}
