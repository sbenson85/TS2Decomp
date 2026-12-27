// cTSStartupController's copy of what the installed products ship for the user's folder: inline in the state machine,
// 0xc3fd0a (its state 8). See cTSStartupController.h. Lane 261222zs.
#include "ts/cTSStartupController.h"

#include "app/AppInit.h"
#include "app/AppServices2.h"
#include "app/SpecialFolders.h"
#include "gz/cGZAny.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "gz/cIGZPropertySet.h"
#include "ifaces/PersistResourceManager.h"
#include "ifaces/cITSPersistSystem.h"
#include "rz/PathFileOps.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "ts/cTSAppCommonImpl.h" // OptionStringList
#include "ts/cTSLotCatalog.h"
#include "ts/cTSNeighborhoodInternal.h"
#include "ts/cTSStartupControllerInternal.h"
#include "ui/cTSUIServiceManager.h" // AcquireSettingsService

#include <algorithm>

using as2::DirectoryExists;
using nbhood::PersistSystem;
using namespace startup;

namespace {

constexpr uint32_t kBaseGame = 1; // the product mask's bit 0

bool HasSwitch(const char *name) { return RZFramework()->CommandLine()->IsSwitchPresent(cRZString(name)); }

cRZString UserPath(uint32_t option)
{
    cRZString path;
    appinit::GetAppOptionText(option, &path, 1, 0, kEveryProduct);
    return path;
}

// The directory an option's data is shipped in by one product; false when the product has none.
bool FindShippedDirectory(uint32_t option, uint32_t product, cRZString &directory)
{
    return appinit::GetAppOptionText(option, &directory, 0, 0, static_cast<int32_t>(product)) && DirectoryExists(&directory);
}

ts::OptionStringList ShippedDirectories(uint32_t option)
{
    ts::OptionStringList directories;
    appinit::GetAppOptionList(option, &directories, 1, 0, kEveryProduct);
    return directories;
}

void MakeWritable(const cRZString &directory) { PrepareTreeForDelete(&directory, kTreeWritable, true); }

// A directory of the user's folder; the command line switch `reinstallSwitch` deletes it, so that it is filled again.
cRZString UserDirectory(uint32_t option, const char *reinstallSwitch)
{
    cRZString directory = UserPath(option);
    if (HasSwitch(reinstallSwitch)) {
        MakeWritable(directory);
        RemoveDirectoryPath(&directory, true);
    }
    return directory;
}

void CopyOption(uint32_t userOption, uint32_t shippedOption, uint32_t products, const char *reinstallSwitch)
{
    const bool reinstall = HasSwitch(reinstallSwitch);
    cTSStartupController::CopyOptionDirectories(userOption, shippedOption, products, reinstall);
}

// Copies a missing cache file from the first shipped directory that has it.
void CopyCacheFile(uint32_t userOption, const char *reinstallSwitch)
{
    constexpr uint32_t kShippedCaches = 0xcce45144;

    const cRZString cache = UserPath(userOption);
    if (HasSwitch(reinstallSwitch) && cRZFile::PathExists(cache)) PathDelete(&cache);
    if (cRZFile::PathExists(cache)) return;

    for (const ts::OptionString &text : ShippedDirectories(kShippedCaches)) {
        const cRZString directory(text.c_str());
        cRZFileName shippedName;
        shippedName.SetDrivePath(&directory);
        cRZString name;
        cRZFileName(cache).GetFileName(&name);
        shippedName.SetFileName(&name);
        cRZString shipped;
        shippedName.GetFullPath(&shipped);
        if (!cRZFile::PathExists(shipped)) continue;
        cRZFile::CopyPath(shipped, cache, true);
        return;
    }
}

void CloseSegment(ifaces::cITSPersistSystem &persist, PersistSegment &segment)
{
    persist.GetResourceManager()->RemoveSegment(&segment);
    segment.Close();
}

// Adds a shipped package's records to the user's package of the same name, in that one's group. The changed packages stay
// open in `changed`, to be committed together.
void MergePackage(ifaces::cITSPersistSystem &persist, cRZString &userDirectory, cRZString &shippedDirectory,
                  cRZString &packageName, SegmentVector &changed)
{
    cRZAutoRefCount<cITSPersistDBSegment> user, shipped;
    persist.OpenSegment(cITSPersistDBSegment::kIid, user.AsPPVoid(), kOpenRead, &userDirectory, &packageName, 1, 1);
    persist.OpenSegment(cITSPersistDBSegment::kIid, shipped.AsPPVoid(), kOpenReadWrite, &shippedDirectory, &packageName, 1, 1);
    if (user && shipped) {
        const cRZAutoRefCount<PersistSegment> userSegment(SegmentOf(*user.Get()));
        const auto isUserSegment = [&](const auto &known) { return known.Get() == userSegment.Get(); };
        if (std::none_of(changed.begin(), changed.end(), isUserSegment)) {
            changed.push_back(userSegment);
            const SegmentVector onlyThis(1, userSegment);
            persist.FlushRollbackSegments(SegmentList(onlyThis));
        }
        PersistSegment *const shippedSegment = SegmentOf(*shipped.Get());
        cIGZPersistResourceKeyList keys;
        if (shippedSegment->GetResourceKeyList(&keys, nullptr) != 0) {
            const uint32_t group = user->GetSegmentGroup();
            for (const cGZPersistResourceKey &key : keys) {
                cGZPersistResourceKey userKey = key;
                userKey.group = group;
                persist.CopyRecord(&key, shippedSegment, &userKey, userSegment.Get());
            }
        }
    }
    if (shipped) CloseSegment(persist, *SegmentOf(*shipped.Get()));
}

// The products whose shipped data is, and is to be, in the user's folder, one bit each.
class ShippedData {
public:
    explicit ShippedData(uint32_t copied)
        : mCopied(copied), mProducts(appinit::GetOptionMask()), mHighestProduct(appinit::HighestOptionBit()),
          mNewProducts(mProducts & ~copied & ~kBaseGame)
    {
    }

    bool HasNewProducts() const { return mNewProducts != 0; }
    uint32_t AllCopied() const { return mCopied | mProducts; }
    void Copy() const;

private:
    void CopyThumbnails() const;
    void CopyStorytelling() const;
    void ImportLots() const;
    void CopyConfiguration() const;

    uint32_t mCopied;
    uint32_t mProducts;
    uint32_t mHighestProduct;
    uint32_t mNewProducts; // without the base game, whose data is only copied to a missing directory
};

// The object thumbnails: packages that every product adds records to.
void ShippedData::CopyThumbnails() const
{
    constexpr uint32_t kThumbnails = 0x0be3ca74, kShippedThumbnails = 0x6d93abe7;

    cRZString directory = UserDirectory(kThumbnails, "forceGlobalThumbnailReInstall");
    const bool exists = DirectoryExists(&directory);
    if (exists && !HasNewProducts()) return;
    const uint32_t copied = exists ? mCopied : 0;
    if (!exists) folders::EnsureDirectory(&directory);

    ifaces::cITSPersistSystem &persist = *PersistSystem();
    SegmentVector changed;
    for (uint32_t bit = 0; bit <= mHighestProduct; ++bit) {
        const uint32_t product = 1u << bit;
        cRZString shippedDirectory;
        if ((copied & product) != 0 || !FindShippedDirectory(kShippedThumbnails, product, shippedDirectory)) continue;
        DirectoryScan scan(&shippedDirectory, false, false, false);
        ScanPackages(scan);
        for (uint32_t i = 0; i < scan.mCount; ++i) {
            cRZString path;
            scan.EntryAt(i)->FullPath(&path);
            cRZFileName fileName(path);
            MergePackage(persist, directory, shippedDirectory, *fileName.GetNameSplit(), changed);
        }
    }
    persist.CommitSegmentsWithBackup(&changed, 1);
    for (const cRZAutoRefCount<PersistSegment> &segment : changed) CloseSegment(persist, *segment.Get());
    MakeWritable(directory);
}

void ShippedData::CopyStorytelling() const
{
    constexpr uint32_t kStorytelling = 0x8ce431ee, kShippedStorytelling = 0xad62b375;

    cRZString directory = UserDirectory(kStorytelling, "forceStorytellingReInstall");
    if (DirectoryExists(&directory)) return;
    cRZString shipped;
    if (!appinit::GetAppOptionText(kShippedStorytelling, &shipped, 1, 0, kBaseGame)) return;
    CopyDirectoryTree(&shipped, &directory, true);
    MakeWritable(directory);
}

// The lots of the lot catalogue, which imports the shipped packages itself.
void ShippedData::ImportLots() const
{
    constexpr uint32_t kLotCatalog = 0x8c5aedd5, kShippedLots = 0x0df2a7ca;

    cRZString directory = UserDirectory(kLotCatalog, "forceLotCatalogReInstall");
    const bool exists = DirectoryExists(&directory);
    if (exists && !HasNewProducts()) return;
    if (!exists) folders::EnsureDirectory(&directory);

    cRZAutoRefCount<cITSLotCatalog> catalog;
    GZCOM()->GetClassObject(cTSLotCatalog::kClassId, cTSLotCatalog::kInterfaceId, catalog.AsPPVoid());
    if (exists) {
        for (uint32_t bit = 1; bit <= mHighestProduct; ++bit) {
            const uint32_t product = 1u << bit;
            cRZString shipped;
            if ((mCopied & product) != 0 || !FindShippedDirectory(kShippedLots, product, shipped)) continue;
            catalog->ImportLotPackages(&shipped);
            MakeWritable(directory);
        }
        return;
    }
    const ts::OptionStringList shippedLots = ShippedDirectories(kShippedLots);
    for (auto text = shippedLots.rbegin(); text != shippedLots.rend(); ++text) {
        cRZString shipped(text->c_str());
        catalog->ImportLotPackages(&shipped);
        MakeWritable(directory);
    }
}

// The configuration files are copied over the user's at every start.
void ShippedData::CopyConfiguration() const
{
    constexpr uint32_t kConfiguration = 0xade2e3ba, kShippedConfiguration = 0xcde2e39b;

    cRZString directory = UserDirectory(kConfiguration, "forceConfigInstall");
    folders::EnsureDirectory(&directory);
    const cRZString shipped = UserPath(kShippedConfiguration);
    CopyDirectoryTree(&shipped, &directory, true);
    MakeWritable(directory);
}

void ShippedData::Copy() const
{
    // Developers of the neighbourhood and lot templates keep their own.
    const bool keepsTemplates = HasSwitch("templatedev") || HasSwitch("nhdev");

    if (!keepsTemplates) CopyOption(kUserDataOption, 0x8ce453ed, mNewProducts, "forceNeighborhoodReInstall");
    CopyCacheFile(0xcd93cb0d, "forceGroupsCacheReInstall");
    CopyThumbnails();
    CopyStorytelling();
    CopyOption(0x8d470e6b, 0x2d4852ce, mNewProducts, "forceCollectionsReInstall");
    CopyOption(0x6d9b87bc, 0x4dbdda90, mNewProducts, "forceSC4TerrainsReInstall");
    // A new product brings the cameras of the others again.
    CopyOption(0x4dd17c4c, 0x8dd48787, HasNewProducts() ? mProducts & ~kBaseGame : 0, "forceCamerasInstall");
    if (!keepsTemplates) ImportLots();
    CopyOption(0xf1803568, 0x518033cd, mNewProducts, "forcePetBreedsReInstall");
    CopyOption(0x3188384d, 0x31883954, mNewProducts, "forcePetCoatsReInstall");
    if (!HasSwitch("noAccessoryCacheInstall")) CopyCacheFile(0x71dd9f92, "forceAccessoryCacheReInstall");
    CopyOption(0xf1a54fd7, 0x31a54f14, mNewProducts, "forceLockedBinsReInstall");
    CopyOption(0x10ede041, 0x71d33748, mNewProducts, "forceUserPaintingsReInstall");
    CopyConfiguration();
}

void SetFlag(cIGZPropertySetString &settings, const char *name, bool value)
{
    const GZServiceString setting(name);
    gz::AnyBoolean flag(value);
    settings.SetProperty(&setting, &flag);
}

} // namespace

void cTSStartupController::CopyShippedDataToUserData()
{
    ScopedRef service;
    AcquireSettingsService(&service);
    auto &settings = *static_cast<cIGZPropertySetString *>(service.mObject);
    const GZServiceString copiedSetting("copiedShippedDataToUserDataFolder");
    gz::AnyUint32 copied(0);
    const bool copiedBefore = settings.GetPropertyValue(&copiedSetting, &copied);

    const ShippedData shippedData(copiedBefore ? copied.mValue : 0);
    CopyUSToUKEnglishNames();
    shippedData.Copy();

    gz::AnyUint32 allCopied(shippedData.AllCopied());
    settings.SetProperty(&copiedSetting, &allCopied);
    // A new product turns downloaded content off until the player has been asked about it.
    if (shippedData.HasNewProducts()) {
        SetFlag(settings, "displayCustomObjectInfo", true);
        SetFlag(settings, "disableCustomObjects", true);
    }
    const GZServiceString disableSetting("disableCustomObjects");
    gz::AnyBoolean disabled(shippedData.HasNewProducts());
    settings.GetPropertyValue(&disableSetting, &disabled);
    const GZServiceString disabledSetting("customObjectsDisabled");
    settings.SetProperty(&disabledSetting, &disabled);
    service.ReleaseObject();
}
