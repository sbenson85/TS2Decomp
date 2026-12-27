// nTSCASCore::cTSBinCatalog: where the catalog's sources come from (EnsureLoaded) and what a source holds (LoadSource).
#include "app/AppInit.h"
#include "app/AppServices2.h"
#include "app/SpecialFolders.h"
#include "cas/cTSBinCatalogFilters.h"
#include "cas/cTSBinCatalogParts.h"
#include "gz/cGZPersistResourceKeyFilterByType.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/cRZFileName.h"
#include "rz/cRZString.h"
#include "ts/cTSContentRegistry.h"
#include "ts/cTSPersistDBSegmentT.h"

namespace nTSCASCore {

using namespace bincat;

namespace {

// The application's directory options (ts/cTSAppCommonImplDirs.cpp).
constexpr uint32_t kDirBins = 0x8c4f2dba;
constexpr uint32_t kDirDownloads = 0x2c900c4c;
constexpr uint32_t kDirSavedSims = 0xad58ce39;
constexpr uint32_t kDirCollections = 0x8d470e6b;
constexpr uint32_t kDirPetBreeds = 0xf1803568;
constexpr uint32_t kDirPetCoats = 0x3188384d;
constexpr uint32_t kDirLockedBins = 0xf1a54fd7;
constexpr uint32_t kDirPackedSkins = 0xf431eeea;
constexpr uint32_t kDirTS2Downloads = 0x4e36c5a3;

constexpr int32_t kAnyDirectory = -1;

// How the persist system opens a package.
constexpr uint32_t kOpenExisting = 2;
constexpr uint32_t kOpenOrCreate = 1;

cIGZPersistDBSegment *SegmentOf(cITSPersistDBSegment *segment)
{
    return static_cast<cIGZPersistDBSegment *>(segment->GetPersistDBSegment());
}

} // namespace

// The catalog's own packages: "CustomCollections" in the collections folder (made when missing), which holds the bins the
// player makes and the game's bin types; and the base game's "fragments.package", where a fragment is saved that fits
// nowhere else. Then the open packages of the content folders.
void cTSBinCatalog::EnsureLoaded()
{
    if (mLoaded) return;
    mLoaded = 1;
    GZCOM()->CreateGuid(&mNextInstance); // so that new bins and fragments of two sessions don't share instances
    cITSPersistSystem *const persist = PersistSystem();
    cRZAutoRefCount<cITSPersistDBSegment> segment;

    cRZString collections;
    appinit::GetAppOptionText(kDirCollections, &collections, 1, 0, kAnyDirectory);
    folders::EnsureDirectory(&collections);
    persist->OpenSegmentFromValues(cITSPersistDBSegment::kIid, segment.AsPPVoid(), kOpenOrCreate, collections.ToChar(),
                                   "CustomCollections", 1, 1);
    if (segment) {
        LoadBinTypes(segment.Get());
        AddSource(SegmentOf(segment.Get()), false);
    }

    cRZString bins;
    appinit::GetAppOptionText(kDirBins, &bins, 1, 1, kAnyDirectory);
    cRZFileName fragments(bins);
    const cRZString fragmentsName("fragments.package");
    fragments.SetFileName(&fragmentsName);
    if (fragments.Exists()) {
        cRZString folder;
        fragments.GetDrivePath(&folder);
        persist->OpenSegmentFromValues(cITSPersistDBSegment::kIid, segment.AsPPVoid(), kOpenExisting, folder.ToChar(),
                                       fragments.GetName()->ToChar(), 1, 1);
        if (segment) {
            mCustomSource.Assign(SegmentOf(segment.Get()));
            AddSource(SegmentOf(segment.Get()), false);
        }
    }

    AddOptionSources(kDirBins, false, nullptr);
    AddOptionSources(kDirDownloads, true, nullptr);
    AddOptionSources(kDirSavedSims, false, nullptr);
    AddOptionSources(kDirCollections, false, nullptr);
    AddOptionSources(kDirPetBreeds, false, nullptr);
    AddOptionSources(kDirPetCoats, false, nullptr);
    AddOptionSources(kDirLockedBins, false, nullptr);
    AddOptionSources(kDirPackedSkins, false, nullptr);
    cDownloadSegmentFilter skinsAndBins;
    AddOptionSources(kDirTS2Downloads, true, &skinsAndBins);
    LoadSources();
}

void cTSBinCatalog::LoadBinTypes(cITSPersistDBSegment *segment)
{
    constexpr uint32_t kTypes[] = {kBinGameSim,   kBinGameHead,  kBinToolSim,  kBinGenetics,
                                   kBinCosmetics, kBinArchetype, kBinModifier, kBinClothing};
    constexpr uint32_t kFirstTypeInstance = 0x0ffe0000;
    cITSPersistSystem *const persist = PersistSystem();
    for (const uint32_t type : kTypes) {
        const cGZPersistResourceKey key{kBinType, kGameBinGroup, kFirstTypeInstance | type, 0};
        BinRef bin;
        if (!LoadBin(key, bin)) {
            GZCOM()->GetClassObject(kBinType, cITSBinInfo::kInterfaceId, bin.AsPPVoid());
            Bin(bin)->SetKey(key);
            Bin(bin)->SetTypeMask(type);
            persist->SaveResource(bin.Get(), SegmentOf(segment));
            SegmentOf(segment)->Flush();
        }
        mBinTypes.push_back(bin);
    }
}

// An option the player's or a pack's folders override has the base game's as its default: both count.
void cTSBinCatalog::AddOptionSources(uint32_t option, bool withSubfolders, cISegmentFilter *filter)
{
    GZStringList folders;
    if (PersistHasAppOption(option)) {
        appinit::GetAppOptionList(option, &folders, 1, 1, kAnyDirectory);
        folders.reverse();
        AddSourcesUnder(folders, withSubfolders, filter);
    }
    folders.clear();
    appinit::GetAppOptionList(option, &folders, 1, 0, kAnyDirectory);
    folders.reverse();
    AddSourcesUnder(folders, withSubfolders, filter);
}

void cTSBinCatalog::AddSourcesUnder(const GZStringList &folders, bool withSubfolders, cISegmentFilter *filter)
{
    cIGZPersistResourceManager *const manager = ResourceManager(PersistSystem());
    for (const GZString &entry : folders) {
        cRZString folder(entry.c_str());
        if (!as2::DirectoryExists(&folder)) continue;
        cRZFileName folderName(folder);
        const uint32_t count = manager->GetSegmentCount();
        for (uint32_t i = 0; i < count; ++i) {
            cIGZPersistDBSegment *const segment = manager->GetSegmentAt(i);
            if (!segment) continue;
            cRZString path;
            segment->GetPath(path);
            const bool inside = withSubfolders ? path.StartsWith(folder.ToChar(), folder.Strlen(), true)
                                               : cRZFileName(path).CompareDrivePath(&folderName, false) == 0;
            if (inside && (!filter || filter->Accept(path))) AddSource(segment, false);
        }
    }
}

// A bin without a product gets the one the content registry has for the source's file; without one, a bin of the game's
// group is the base game's (0).
bool cTSBinCatalog::LoadSource(cIGZPersistDBSegment *source, bool index)
{
    cRZAutoRefCount<cGZPersistResourceKeyFilterByType> bins(new cGZPersistResourceKeyFilterByType(kBinType));
    cIGZPersistResourceKeyList keys;
    const uint32_t binCount = source->GetResourceKeyList(&keys, bins.Get());
    if (binCount != 0) {
        cIGZPersistResourceManager *const manager = ResourceManager(PersistSystem());
        auto *const registry =
            CachedService<cITSContentRegistry, ts2_rva_10faf80, cTSContentRegistry::kServiceId, cTSContentRegistry::kIid>();
        cRZString path;
        source->GetPath(path);
        int16_t product = 0;
        const bool hasProduct = registry->FindEntryForPath(&path, &product);
        for (uint32_t i = 0; i < binCount; ++i) {
            const cGZPersistResourceKey &key = keys[i];
            cRZAutoRefCount<cITSBinInfo> bin;
            if (!uint8_t(manager->GetResource(key, cITSBinInfo::kInterfaceId, bin.AsPPVoid(), 0, 0))) continue;
            if (bin->GetProduct() == cTSBinInfo::kNoProduct) {
                if (hasProduct) {
                    bin->SetProduct(static_cast<uint16_t>(product));
                } else if (bin->GetKey().group == kGameBinGroup) {
                    bin->SetProduct(0);
                }
            }
            // A new bin in a group already there doesn't make the order dirty here: that is LoadSources' to do.
            const auto [group, isNewGroup] = mBins.try_emplace(key.group);
            if (isNewGroup) mDirty = true;
            group->second[key.instance].Assign(bin.Get());
            ++mBinCount;
        }
    }

    uint32_t fragmentCount;
    if (index && mIndexed) {
        BinList fragments;
        fragmentCount = GatherFromSource(source, &fragments, nullptr, nullptr);
        IndexFragments(&fragments);
    } else {
        cRZAutoRefCount<cGZPersistResourceKeyFilterByType> filter(new cGZPersistResourceKeyFilterByType(kFragmentType));
        fragmentCount = source->GetResourceKeyList(&keys, filter.Get());
    }
    return binCount != 0 || fragmentCount != 0;
}

} // namespace nTSCASCore
