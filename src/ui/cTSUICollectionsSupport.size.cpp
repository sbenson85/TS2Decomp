// cTSUICollectionsSupport (src/ui/cTSUICollectionsSupport.h). The game built the 0x72* UI objects with /O1; so does ours.
#include "ui/cTSUICollectionsSupport.h"

#include "app/AppInit.h"
#include "app/SpecialFolders.h"
#include "cas/cTSBinInfoFactory.h"
#include "game/vtable.h"
#include "gz/cGZPersistBufferResource.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistDBSegmentDirectoryFiles.h"
#include "gz/cIGZPersistResourceManager.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/cITSPersistSystem.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZString.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSStringSet.h"

#include <algorithm>
#include <cstring>
#include <new>

namespace {

constexpr uint32_t kPersistSystemServiceId = 0x056b906e;
constexpr uint32_t kPersistSystemIid = 0x9af5e924;
constexpr uint32_t kMessage2StandardClassId = 0x46df45e7;
constexpr uint32_t kCollectionFlagsDefault = 0x12;
constexpr uint32_t kStrResType = 0x53545223; // 'STR#'

cIGZPersistResourceManager *ResourceManager()
{
    return static_cast<cIGZPersistResourceManager *>(GetCachedPersistResourceManager());
}

cITSPersistSystem *PersistSystem()
{
    return static_cast<cITSPersistSystem *>(
        CachedServiceGetter<ts2_rva_10faf6c, kPersistSystemServiceId, kPersistSystemIid>());
}

nTSCASCore::cITSBinCatalog *BinCatalog()
{
    return static_cast<nTSCASCore::cITSBinCatalog *>(
        CachedServiceGetter<ts2_rva_10faf78, nTSCASCore::cTSBinCatalog::kServiceId,
                            nTSCASCore::cTSBinCatalog::kIid>());
}

cIGZMessageServer2 *MessageServer()
{
    return static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
}

int32_t MoveDeltaForDirection(uint32_t direction, uint32_t index, uint32_t count)
{
    switch (direction) {
    case 0: return -1;
    case 1: return 1;
    case 2: return -static_cast<int32_t>(index);
    case 3: return static_cast<int32_t>(count - index - 1);
    default: return 0;
    }
}

bool SameKey(const cGZPersistResourceKey &a, const cGZPersistResourceKey &b)
{
    return reinterpret_cast<const cGZRect &>(a) == reinterpret_cast<const cGZRect &>(b);
}

nTSCASCore::BinKey ToBinKey(const cGZPersistResourceKey &k)
{
    return {k.type, k.group, k.instance, k.resource};
}

cGZPersistResourceKey ToResourceKey(const nTSCASCore::BinKey &k)
{
    return {k.type, k.group, k.instance, k.resource};
}

void PostCollectionMessage(uint32_t messageType, uint32_t data3)
{
    if (!MessageServer()) return;
    cRZAutoRefCount<cIGZMessage2Standard> msg;
    if (GZCOM()->GetClassObject(kMessage2StandardClassId, cIGZMessage2Standard::kIid, msg.AsPPVoid())) {
        msg->SetType(messageType);
        msg->SetData1(data3);
        MessageServer()->MessagePost(msg.Get(), false);
    }
}

} // namespace

// Helper view matching the game's extension-map slot (cIGZPersistRESIDtoExtensionMap slot 3).
class cIGZPersistRESIDtoExtensionMapView : public cIGZUnknown {
public:
    virtual bool AddExtension(uint32_t type, const cIGZString &extension) = 0; // slot 3 (+0x0c)
};

// ---- cTSUICollectionsSupport ----

cTSUICollectionsSupport::~cTSUICollectionsSupport() noexcept
{
    // Release segments in reverse offset order (+0x2c then +0x28) before container teardown (matches 0x72070b).
    mUserSegment = nullptr;
    mUnidentified28 = nullptr;
}

bool cTSUICollectionsSupport::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid == cITSUICollectionsSupport::kIid) {
        *out = static_cast<cITSUICollectionsSupport *>(this);
        AddRef();
        return true;
    }
    return cTSUIService::QueryInterface(riid, out);
}

bool cTSUICollectionsSupport::Shutdown()
{
    mIconCache.clear();
    mFragmentsByCollection.clear();
    mCollectionKeys.clear();
    if (mUnidentified28) {
        if (cIGZPersistResourceManager *const resMgr = ResourceManager())
            resMgr->RemoveSegment(mUnidentified28.Get());
        mUnidentified28->Shutdown();
        mUnidentified28 = nullptr;
    }
    if (mUserSegment) {
        if (cIGZPersistResourceManager *const resMgr = ResourceManager())
            resMgr->RemoveSegment(mUserSegment.Get());
        mUserSegment->Shutdown();
        mUserSegment = nullptr;
    }
    return true;
}

bool cTSUICollectionsSupport::InitCollections()
{
    cIGZPersistResourceManager *const resMgr = ResourceManager();
    cITSPersistSystem *persistSys = PersistSystem();
    if (resMgr && !mUserSegment) {
        cRZString userDir;
        if (appinit::GetAppOptionText(kUserCollectionsOptionId, &userDir, 1, 0, -1)) {
            folders::EnsureDirectory(&userDir);
            cRZAutoRefCount<cIGZPersistDBSegmentDirectoryFiles> dirSeg;
            if (GZCOM()->GetClassObject(kDirSegmentClassId, cIGZPersistDBSegmentDirectoryFiles::kIid,
                                        dirSeg.AsPPVoid())) {
                dirSeg->SetHashNameInstances(true);
                if (auto *const extMap = As<cIGZPersistRESIDtoExtensionMapView>(dirSeg->GetExtensionMap())) {
                    static constexpr const char *kExtensions[] = {"bmp", "tga", "jpg", "png"};
                    for (const char *ext : kExtensions) {
                        cRZString extStr(ext);
                        extMap->AddExtension(kImageBufferResourceType, extStr);
                    }
                }
                if (dirSeg->Init() && dirSeg->SetPath(userDir) &&
                    dirSeg->QueryInterface(cIGZPersistDBSegment::kIID, mUserSegment.AsPPVoid())) {
                    resMgr->AddSegment(mUserSegment.Get());
                }
            }
        }
    }

    mCollectionKeys.clear();
    if (persistSys) {
        KeyVector tempKeys;
        if (persistSys->ListKeysOfType(&tempKeys, kCollectionTypeKey) != 0) {
            for (const cGZPersistResourceKey &k : tempKeys) mCollectionKeys.push_back(k);
        }
    }
    if (mUserSegment) {
        KeyVector tempKeys;
        if (mUserSegment->GetResourceKeyList(reinterpret_cast<cIGZPersistResourceKeyList *>(&tempKeys), nullptr) != 0) {
            for (const cGZPersistResourceKey &k : tempKeys) mCollectionKeys.push_back(k);
        }
    }
    return !mCollectionKeys.empty();
}

uint32_t cTSUICollectionsSupport::GetCollectionKeyCount()
{
    return static_cast<uint32_t>(mCollectionKeys.size());
}

cIGZBuffer *cTSUICollectionsSupport::GetCollectionIcon(uint32_t index)
{
    cGZPersistResourceKey key = {};
    if (!GetCollectionKeyAt(index, &key)) return nullptr;

    const nTSCASCore::BinKey binKey = ToBinKey(key);
    const auto found = mIconCache.find(binKey);
    if (found != mIconCache.end()) return static_cast<cIGZBuffer *>(found->second.Get());

    cIGZPersistResourceManager *const resMgr = ResourceManager();
    if (!resMgr) return nullptr;

    cRZAutoRefCount<cIGZPersistBufferResource> bufRes;
    if (!resMgr->GetResource(key, kBufferResourceIid, bufRes.AsPPVoid(), 0, 0)) return nullptr;

    cRZAutoRefCount<cIGZBuffer> buffer;
    if (!bufRes->QueryBuffer(cIGZBuffer::kIid, buffer.AsPPVoid())) return nullptr;

    mIconCache[binKey] = buffer.Get();
    return buffer.Get();
}

bool cTSUICollectionsSupport::GetCollectionKeyAt(uint32_t index, cGZPersistResourceKey *out)
{
    if (index >= mCollectionKeys.size()) return false;
    *out = mCollectionKeys[index];
    return true;
}

bool cTSUICollectionsSupport::GetCollectionsOfType(nTSCASCore::BinList *out, nTSCASCore::cITSBinFilter *filter, bool renumber)
{
    if (!out) return false;
    EnsureCollectionsIndexed();
    out->clear();
    if (nTSCASCore::cITSBinCatalog *const catalog = BinCatalog()) {
        catalog->GetBins(out, filter);
        if (renumber) catalog->RenumberBins(out);
    }
    return !out->empty();
}

bool cTSUICollectionsSupport::GetCollectionsOfTypeRaw(nTSCASCore::BinList *out, uint32_t typeMask)
{
    if (!out) return false;
    EnsureCollectionsIndexed();
    out->clear();
    if (nTSCASCore::cITSBinCatalog *const catalog = BinCatalog()) catalog->GetBinsOfType(out, typeMask);
    return !out->empty();
}

nTSCASCore::BinList *cTSUICollectionsSupport::GetCollectionItemsPtr(cIGZUnknown *collection)
{
    if (!EnsureCollectionItemsLoaded(collection, true)) return nullptr;
    auto *const info = As<cITSCollectionBinInfo>(collection);
    nTSCASCore::BinKey key = {};
    info->GetKey(&key);
    const auto it = mFragmentsByCollection.find(key);
    return (it != mFragmentsByCollection.end()) ? &it->second : nullptr;
}

bool cTSUICollectionsSupport::GetCollectionItems(cIGZUnknown *collection, nTSCASCore::BinList *out)
{
    if (!out) return false;
    out->clear();
    if (!EnsureCollectionItemsLoaded(collection, true)) return false;
    auto *const info = As<cITSCollectionBinInfo>(collection);
    nTSCASCore::BinKey key = {};
    info->GetKey(&key);
    const auto it = mFragmentsByCollection.find(key);
    if (it != mFragmentsByCollection.end()) *out = it->second;
    return !out->empty();
}

uint32_t cTSUICollectionsSupport::MoveCollectionItem(uint32_t index, uint32_t direction,
                                                     const nTSCASCore::BinKey *collectionKey)
{
    nTSCASCore::BinList &items = mFragmentsByCollection[*collectionKey];
    const uint32_t count = static_cast<uint32_t>(items.size());
    if (index >= count) return index;

    cIGZUnknown *const item = items[index].Get();
    nTSCASCore::cITSBinCatalog *const catalog = BinCatalog();
    int32_t delta = 0;
    if (catalog && item) {
        delta = MoveDeltaForDirection(direction, index, count);
        if (!catalog->MoveFragment(&items, item, delta)) return index;
    }
    return static_cast<uint32_t>(static_cast<int32_t>(index) + delta);
}

uint32_t cTSUICollectionsSupport::MoveCollectionItemInList(uint32_t index, uint32_t direction,
                                                           nTSCASCore::BinList *list)
{
    const uint32_t count = static_cast<uint32_t>(list->size());
    if (index >= count) return index;

    cIGZUnknown *const item = (*list)[index].Get();
    nTSCASCore::cITSBinCatalog *const catalog = BinCatalog();
    int32_t delta = 0;
    if (catalog && item) {
        delta = MoveDeltaForDirection(direction, index, count);
        if (!catalog->MoveFragment(list, item, delta)) return index;

        auto *const frag = As<cITSCollectionFragment>(item);
        nTSCASCore::BinList &cached = mFragmentsByCollection[*frag->GetCollectionKey()];
        std::sort(cached.begin(), cached.end(), CompareFragments);
    }
    return static_cast<uint32_t>(static_cast<int32_t>(index) + delta);
}

bool cTSUICollectionsSupport::CreateCollection(const cIGZString *name, const cGZPersistResourceKey *iconKey,
                                               uint32_t typeMask, cIGZUnknown **outCollection)
{
    EnsureCollectionsIndexed();
    cITSPersistSystem *const persistSys = PersistSystem();
    nTSCASCore::cITSBinCatalog *const catalog = BinCatalog();
    if (!persistSys || !catalog) return false;

    cRZString dir;
    if (!appinit::GetAppOptionText(kCollectionsDirOptionId, &dir, 1, 0, -1)) return false;

    uint32_t guid = 0;
    GZCOM()->CreateGuid(&guid);
    cRZString fileName;
    fileName.Sprintf("0x%08x", guid);

    cRZAutoRefCount<cITSCollectionPackage> newPkg;
    if (!persistSys->OpenSegmentFromValues(kCollectionPackageType, newPkg.AsPPVoid(), 1, dir.ToChar(),
                                           fileName.ToChar(), 1, 1)) {
        return false;
    }

    cRZAutoRefCount<cITSCollectionBinInfo> binInfo;
    if (!GZCOM()->GetClassObject(nTSCASCore::cTSBinInfoFactory::kTypeBinInfo,
                                 nTSCASCore::cTSBinInfoFactory::kIidBinInfo, binInfo.AsPPVoid())) {
        return false;
    }

    const nTSCASCore::BinKey binKey = {0, newPkg->GetGroupId(), 0, 0};
    binInfo->SetKey(&binKey);
    binInfo->SetTypeMask(typeMask);
    binInfo->SetFlags(kCollectionFlagsDefault);

    int32_t nextSort = 0;
    nTSCASCore::BinList existing;
    if (GetCollectionsOfTypeRaw(&existing, typeMask)) {
        for (nTSCASCore::BinRef entry : existing) {
            if (auto *const other = As<cITSCollectionBinInfo>(entry.Get()))
                nextSort = other->GetSortIndex() + 1;
        }
    }
    binInfo->SetSortIndex(nextSort);

    cRZAutoRefCount<cIGZPersistDBSegment> iconSeg;
    auto *const resMgr = static_cast<cIGZPersistResourceManager *>(persistSys->GetResourceManager());
    if (resMgr->FindSegmentWithKey(*iconKey, iconSeg.AsOut())) {
        const cGZPersistResourceKey dstIconKey = {iconKey->type, newPkg->GetGroupId(), 1, 0};
        if (persistSys->CopyResource(iconKey, iconSeg.Get(), &dstIconKey, newPkg->GetSegment()))
            binInfo->SetIconKey(&dstIconKey);
    }

    cRZAutoRefCount<cITSStringSet> strSet;
    if (GZCOM()->GetClassObject(cTSStringSet::kClassId, cTSStringSet::kIid, strSet.AsPPVoid())) {
        strSet->SetInstance(1);
        strSet->InsertString(name, 1, -1);
        const cGZPersistResourceKey strKey = {kStrResType, newPkg->GetGroupId(),
                                              static_cast<uint32_t>(strSet->GetInstanceId()), 0};
        strSet->GetPersistResource()->SetKey(strKey);
        auto *const persistMgr = static_cast<cIGZPersistResourceManager *>(persistSys->GetResourceManager());
        if (persistMgr->SaveResourceTo(strSet->GetPersistResource(), strKey, newPkg->GetSegment()))
            binInfo->SetStringSetKey(&strKey);
    }

    if (!catalog->AddBin(binInfo.Get(), newPkg->GetSegment())) return false;

    catalog->AddSource(newPkg->GetSegment(), false);
    newPkg->GetSegment()->Flush();

    if (IsIndexedCollection(binInfo.Get())) {
        nTSCASCore::BinKey createdKey = {};
        binInfo->GetKey(&createdKey);
        mFragmentsByCollection[createdKey] = nTSCASCore::BinList{};
    }

    if (outCollection) *outCollection = binInfo.Get();
    PostCollectionMessage(kMsgCollectionCreated, typeMask);
    return true;
}

// 0x721e69 -> 0xb613e0
bool cTSUICollectionsSupport::SetCollectionName(cIGZUnknown *collection, const cIGZString *newName)
{
    if (!collection) return false;
    cITSPersistSystem *const persistSys = PersistSystem();
    auto *const info = As<cITSCollectionBinInfo>(collection);

    cRZAutoRefCount<cITSStringSet> strSet;
    if (!persistSys->GetResource(reinterpret_cast<const uint32_t *>(info->GetStringSetKey()),
                                 cTSStringSet::kIid, strSet.AsPPVoid(), 0, 0)) {
        return false;
    }

    cRZString current;
    const uint32_t index = static_cast<uint32_t>(info->GetNameIndex()) + 1u;
    strSet->GetStringInto(&current, index, -1);
    if (current.IsEqual(*newName, true)) return false;

    strSet->SetString(newName, index, -1);
    strSet->LoadAll();
    strSet->Commit();
    return true;
}

// 0x721e57 -> 0xb609d0
bool cTSUICollectionsSupport::SetCollectionIconKey(cIGZUnknown *collection, const cGZPersistResourceKey *newIconKey)
{
    if (!collection) return false;
    auto *const info = As<cITSCollectionBinInfo>(collection);
    const cGZPersistResourceKey *const oldIconKey = info->GetIconKey();
    if (SameKey(*oldIconKey, *newIconKey)) return false;

    cITSPersistSystem *const persistSys = PersistSystem();
    cRZAutoRefCount<cIGZPersistDBSegment> dstSeg;
    nTSCASCore::BinKey collKey = {};
    auto *const resMgr1 = static_cast<cIGZPersistResourceManager *>(persistSys->GetResourceManager());
    if (!resMgr1->FindSegmentWithKey(ToResourceKey(*info->GetKey(&collKey)), dstSeg.AsOut())) return false;

    cRZAutoRefCount<cIGZPersistDBSegment> srcSeg;
    auto *const resMgr2 = static_cast<cIGZPersistResourceManager *>(persistSys->GetResourceManager());
    if (!resMgr2->FindSegmentWithKey(*newIconKey, srcSeg.AsOut())) return false;

    dstSeg->DeleteRecord(*oldIconKey);
    if (!persistSys->CopyResource(newIconKey, srcSeg.Get(), oldIconKey, dstSeg.Get())) return false;

    dstSeg->Flush();
    return true;
}

// 0x721e7b -> 0xb60b40
bool cTSUICollectionsSupport::SetCollectionFlags(cIGZUnknown *collection, uint32_t newFlags)
{
    if (!collection) return false;
    auto *const info = As<cITSCollectionBinInfo>(collection);
    if (info->GetTypeMask() == newFlags) return false;
    info->SetTypeMask(newFlags);
    PersistSystem()->SaveResource(collection, nullptr);
    return true;
}

bool cTSUICollectionsSupport::DeleteCollection(cIGZUnknown *collection)
{
    EnsureCollectionItemsLoaded(collection, true);
    if (!collection) return false;

    cITSPersistSystem *const persistSys = PersistSystem();
    nTSCASCore::cITSBinCatalog *const catalog = BinCatalog();
    if (!persistSys || !catalog) return false;

    auto *const info = As<cITSCollectionBinInfo>(collection);
    cRZAutoRefCount<cIGZPersistDBSegment> seg;
    nTSCASCore::BinKey collKey = {};
    auto *const resMgr = static_cast<cIGZPersistResourceManager *>(persistSys->GetResourceManager());
    if (!resMgr->FindSegmentWithKey(ToResourceKey(*info->GetKey(&collKey)), seg.AsOut())) return false;

    if (!catalog->RemoveBin(collection)) return false;

    catalog->RemoveSource(seg.Get());
    cRZString segPath;
    if (As<ifaces::cITSPersistSystem>(persistSys)
            ->GetSegmentPath(As<ifaces::cIGZPersistDBSegment>(seg.Get()), &segPath))
        persistSys->ReleaseSegmentsForFile(&segPath, 1);

    nTSCASCore::BinKey eraseKey = {};
    info->GetKey(&eraseKey);
    const auto it = mFragmentsByCollection.find(eraseKey);
    if (it != mFragmentsByCollection.end()) mFragmentsByCollection.erase(it);

    PostCollectionMessage(kMsgCollectionDeleted, info->GetTypeMask());
    return true;
}

bool cTSUICollectionsSupport::AddItemToCollection(cIGZUnknown *collection, const CollectionItemId *itemId)
{
    cIGZPersistResourceManager *const resMgr = ResourceManager();
    nTSCASCore::cITSBinCatalog *const catalog = BinCatalog();
    if (!resMgr || !catalog) return false;
    if (CollectionHasItem(collection, itemId)) return false;

    auto *const info = As<cITSCollectionBinInfo>(collection);
    cRZAutoRefCount<cIGZPersistDBSegment> seg;
    nTSCASCore::BinKey collKey = {};
    if (!resMgr->FindSegmentWithKey(ToResourceKey(*info->GetKey(&collKey)), seg.AsOut())) return false;

    cRZAutoRefCount<cITSCollectionFragment> frag;
    if (!GZCOM()->GetClassObject(nTSCASCore::cTSBinInfoFactory::kTypeSimFragment,
                                 nTSCASCore::cTSBinInfoFactory::kIidSimFragment, frag.AsPPVoid())) {
        return false;
    }

    cRZAutoRefCount<cITSCollectionPackage> pkgView;
    if (seg->QueryInterface(kCollectionPackageType, pkgView.AsPPVoid())) {
        const nTSCASCore::BinKey fragKey = {0, pkgView->GetGroupId(), 0, 0};
        frag->SetKey(&fragKey);
    }

    nTSCASCore::BinKey binKey = {};
    info->GetKey(&binKey);
    frag->SetCollectionKey(&binKey);
    frag->SetItemId(itemId);

    nTSCASCore::BinKey lookupKey = {};
    info->GetKey(&lookupKey);
    const auto it = mFragmentsByCollection.find(lookupKey);
    if (it == mFragmentsByCollection.end()) return false;

    int32_t nextSort = 0;
    if (!it->second.empty()) {
        auto *const last = As<cITSCollectionFragment>(it->second.back().Get());
        nextSort = last->GetSortIndex() + 1;
    }
    frag->SetSortIndex(nextSort);

    if (!catalog->AddFragment(frag.Get(), seg.Get(), true)) return false;

    seg->Flush();
    it->second.emplace_back(frag.Get());
    return true;
}

bool cTSUICollectionsSupport::RemoveItemFromCollection(cIGZUnknown *collection, const CollectionItemId *itemId)
{
    const int32_t idx = FindItemIndex(collection, itemId);
    if (idx == -1) return false;

    cIGZPersistResourceManager *const resMgr = ResourceManager();
    if (!resMgr) return false;

    auto *const info = As<cITSCollectionBinInfo>(collection);
    cRZAutoRefCount<cIGZPersistDBSegment> seg;
    nTSCASCore::BinKey collKey = {};
    if (!resMgr->FindSegmentWithKey(ToResourceKey(*info->GetKey(&collKey)), seg.AsOut())) return false;

    nTSCASCore::BinKey lookupKey = {};
    info->GetKey(&lookupKey);
    nTSCASCore::BinList &items = mFragmentsByCollection[lookupKey];
    const uint32_t uIdx = static_cast<uint32_t>(idx);
    if (uIdx >= items.size()) return false;

    nTSCASCore::BinRef fragRef(items[uIdx].Get());
    nTSCASCore::cITSBinCatalog *const catalog = BinCatalog();
    if (!catalog || !catalog->RemoveFragment(fragRef.Get())) return false;

    seg->Flush();
    items.erase(items.begin() + idx);
    return true;
}

bool cTSUICollectionsSupport::CollectionHasItem(cIGZUnknown *collection, const CollectionItemId *itemId)
{
    return FindItemIndex(collection, itemId) != -1;
}

uint32_t cTSUICollectionsSupport::MoveCollectionAt(uint32_t index, uint32_t direction, nTSCASCore::BinList *list)
{
    if (nTSCASCore::cITSBinCatalog *const catalog = BinCatalog())
        return catalog->MoveBinAt(index, direction, list);
    return index;
}

bool cTSUICollectionsSupport::GetItemIdForProduct(cIGZUnknown *product, CollectionItemId *out)
{
    if (!product) return false;

    auto *const objView = As<cITSProductObjectView>(product);
    cIGZUnknown *const unk = static_cast<cIGZUnknown *>(objView);

    cRZAutoRefCount<cITSProductObjectView> asObject;
    if (unk->QueryInterface(kProductObjectIid, asObject.AsPPVoid())) {
        if (asObject->GetObjectDef()) {
            out->mProductType = kProductObjectIid;
            out->mSubType = 0;
            auto *const def = As<cITSProductObjectDef>(asObject->GetObjectDef());
            out->mId = def->GetGUID();
            return true;
        }
    }

    cRZAutoRefCount<cITSProductPatternView> asPattern;
    if (unk->QueryInterface(kProductPatternIid, asPattern.AsPPVoid())) {
        if (asPattern->GetName()) {
            out->mProductType = kProductPatternIid;
            out->mSubType = asPattern->GetPatternType();
            out->mId = StringKeyParser::Crc32(asPattern->GetName(), true);
            return true;
        }
    }
    return false;
}

cITSProductBase *cTSUICollectionsSupport::FindProductForItemId(const CollectionItemId *itemId)
{
    cITSGlobals *const globals = TSGlobals();
    if (!globals) return nullptr;
    cITSCatalog *const catalog = globals->GetCatalog();
    if (!catalog) return nullptr;

    if (itemId->mProductType == kProductObjectIid) {
        ifaces::GscObjectDefTable *const defs = globals->GetObjectDefTable();
        if (!defs) return nullptr;
        void *const rec = globals->GetObjectDefTable()->FindRecord(itemId->mId);
        if (!rec) return nullptr;
        void *const obj = catalog->FindObject(rec);
        if (!obj) return nullptr;
        return static_cast<cITSProductBase *>(As<cITSProductObjectView>(obj));
    }

    if (itemId->mProductType == kProductPatternIid) {
        uint32_t patternType = 0;
        if (itemId->mSubType == 1)
            patternType = 1;
        else if (itemId->mSubType == 2)
            patternType = 0;
        else
            return nullptr;

        const uint32_t count = catalog->GetPatternCount(patternType);
        for (uint32_t i = 0; i < count; ++i) {
            void *const raw = catalog->GetPatternAt(patternType, i);
            if (!raw) continue;
            auto *const pattern = As<cITSProductPatternView>(raw);
            if (!pattern->GetName()) continue;
            if (itemId->mId == StringKeyParser::Crc32(pattern->GetName(), true))
                return static_cast<cITSProductBase *>(pattern);
        }
    }
    return nullptr;
}

void cTSUICollectionsSupport::EnsureCollectionsIndexed()
{
    if (!mFragmentsByCollection.empty()) return;
    nTSCASCore::cITSBinCatalog *const catalog = BinCatalog();
    if (!catalog) return;

    nTSCASCore::BinList bins;
    catalog->GetBinsOfType(&bins, kCollectionTypeMask);
    for (const nTSCASCore::BinRef &entry : bins) {
        if (entry.Get()) EnsureCollectionItemsLoaded(entry.Get(), false);
    }
}

bool cTSUICollectionsSupport::EnsureCollectionItemsLoaded(cIGZUnknown *collection, bool loadIfEmpty)
{
    if (!collection) return false;
    auto *const info = As<cITSCollectionBinInfo>(collection);
    nTSCASCore::BinKey key = {};
    info->GetKey(&key);
    nTSCASCore::BinList &items = mFragmentsByCollection[key];
    if (items.empty() && loadIfEmpty) {
        nTSCASCore::cITSBinCatalog *const catalog = BinCatalog();
        if (!catalog) return false;
        catalog->GetBinFragments(collection, &items, nullptr);
        for (const nTSCASCore::BinRef &entry : items) {
            auto *const frag = As<cITSCollectionFragment>(entry.Get());
            const CollectionItemId *const itemId = frag->GetItemId();
            if (itemId->mProductType == 0) {
                const CollectionItemId fixed = {kProductObjectIid, 0, frag->GetItemId()->mId, 0};
                frag->SetItemId(&fixed);
            }
        }
    }
    return true;
}

int32_t cTSUICollectionsSupport::FindItemIndex(cIGZUnknown *collection, const CollectionItemId *itemId)
{
    if (!EnsureCollectionItemsLoaded(collection, true)) return -1;
    auto *const info = As<cITSCollectionBinInfo>(collection);
    nTSCASCore::BinKey key = {};
    info->GetKey(&key);
    const auto it = mFragmentsByCollection.find(key);
    if (it == mFragmentsByCollection.end()) return -1;

    const int32_t count = static_cast<int32_t>(it->second.size());
    for (int32_t i = 0; i < count; ++i) {
        auto *const frag = As<cITSCollectionFragment>(it->second[i].Get());
        if (!frag) continue;
        const auto *const fragId = reinterpret_cast<const cGZRect *>(frag->GetItemId());
        if (*fragId == *reinterpret_cast<const cGZRect *>(itemId)) return i;
    }
    return -1;
}

bool cTSUICollectionsSupport::IsIndexedCollection(cIGZUnknown *collection)
{
    if (!collection) return false;
    return (As<cITSCollectionBinInfo>(collection)->GetTypeMask() & kCollectionTypeMask) != 0;
}

int32_t cTSUICollectionsSupport::CompareLayerTypes(uint16_t a, uint16_t b)
{
    if (a == b) return 0;
    if (a == 0 || b == 0xffff) return -1;
    if (a == 0xffff || b == 0) return 1;
    return (a > b) ? -1 : 1;
}

bool __stdcall cTSUICollectionsSupportAdapters::CompareFragmentPtrs(cIGZUnknown *a, cIGZUnknown *b)
{
    // Shared by hook 0x72079e and CompareFragments; takes raw pointers so neither side pays BinRef AddRef/Release.
    auto *const left = As<cITSCollectionFragment>(a);
    auto *const right = As<cITSCollectionFragment>(b);
    const uint16_t leftLayer = left->GetLayer();
    const uint16_t rightLayer = right->GetLayer();
    if (leftLayer != rightLayer) return cTSUICollectionsSupport::CompareLayerTypes(leftLayer, rightLayer) < 0;
    const int32_t rightSort = right->GetSortIndex();
    const int32_t leftSort = left->GetSortIndex();
    return (leftLayer == 0) ? (leftSort > rightSort) : (leftSort < rightSort);
}

bool cTSUICollectionsSupport::CompareFragments(const nTSCASCore::BinRef &a, const nTSCASCore::BinRef &b)
{
    return cTSUICollectionsSupportAdapters::CompareFragmentPtrs(a.Get(), b.Get());
}

cITSUICollectionsSupport *cTSUICollectionsSupportAdapters::Create()
{
    return new (std::nothrow) cTSUICollectionsSupport();
}
