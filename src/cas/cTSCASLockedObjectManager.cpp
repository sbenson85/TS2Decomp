// nTSCASCore::cTSCASLockedObjectManager (/O2): the locked objects' data by what it was worked out for, kept in memory and in
// the user's accessory cache, a package of its own.
#include "cas/cTSCASLockedObjectManager.h"

#include "app/AppInit.h"
#include "app/ExceptionReporter.h" // GetModuleDirectory
#include "cas/cTSCASBodyPartSystemResources.h"
#include "cas/cTSSkinBase.h" // GetZeroResourceKey
#include "gz/cIGZCOM.h"
#include "gz/cIGZPersistDBSegment.h"
#include "rz/PathFileOps.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "ts/cTSPersistDBSegmentT.h"

#include <cstring>

namespace nTSCASCore {

namespace {

constexpr uint32_t kAccessoryCacheOption = 0x71dd9f92; // the application's path of "Accessory.cache"
constexpr int32_t kAnyDirectory = -1;
constexpr uint32_t kOpenOrCreate = 1;

constexpr uint32_t kCacheGroup = 0x11db5861;

// How well the cache suits a type of resource, for the persist system's choice of a package.
constexpr uint32_t kEveryOtherType = 0xffffffff;
constexpr uint32_t kSuitsBest = 3;
constexpr uint32_t kSuitsNot = 0;

cIGZPersistDBSegment *SegmentOf(const cRZAutoRefCount<cITSPersistDBSegment> &segment)
{
    return static_cast<cIGZPersistDBSegment *>(segment->GetPersistDBSegment());
}

// The order of ids by their bytes (CasGuid's, 0xce07f0).
bool IsLess(const cGZPersistResourceKey &a, const cGZPersistResourceKey &b) { return std::memcmp(&a, &b, sizeof(a)) < 0; }

} // namespace

// 0xcfe660
bool LockedObjectKeyLess::operator()(const LockedObjectKey &a, const LockedObjectKey &b) const
{
    // ORIGINAL-BUG: less when any field is, not the first that differs, so of two keys each can be less than the other
    // (0xcfe66c-0xcfe6bf). Which data the map finds again then depends on the order they came in; data it misses is loaded
    // again and takes the place of what the insertion finds.
    return static_cast<int32_t>(a.mAge) < static_cast<int32_t>(b.mAge) ||
           static_cast<int32_t>(a.mGender) < static_cast<int32_t>(b.mGender) ||
           static_cast<int32_t>(a.mSpecies) < static_cast<int32_t>(b.mSpecies) ||
           static_cast<int32_t>(a.mParts) < static_cast<int32_t>(b.mParts) || a.mLevelOfDetail < b.mLevelOfDetail ||
           IsLess(a.mSkinTone, b.mSkinTone) || IsLess(a.mHairTone, b.mHairTone) || IsLess(a.mPart, b.mPart);
}

bool cTSCASLockedObjectManager::CreateLockedObject(const PartMeshEntry &part, const LockedObjectKey &key,
                                                   const MeshOverlayVector &worn, cTSCASLockedObject **out)
{
    if (parts::IsSameKey(key.mPart, *GetZeroResourceKey()) || out == nullptr) return false;

    cRZAutoRefCount<cTSCASLockedObject> object(new cTSCASLockedObject);
    object->mEnabled = 1;
    object->mData = FindOrBuildData(part, key, worn);
    if (object->mData) {
        object->mPositions = object->mData->mPoints;
        object->mNormals = object->mData->mNormals;
    }
    *out = object.Get();
    object->AddRef();
    return true;
}

// 0xd01440. The map's nodes get the key through its implicit copy constructor, 0xcfdde0.
cTSCASLockedObjectData *cTSCASLockedObjectManager::FindOrBuildData(const PartMeshEntry &part, const LockedObjectKey &key,
                                                                   const MeshOverlayVector &worn)
{
    if (const auto known = mObjects.find(key); known != mObjects.end()) return known->second.Get();

    const cGZPersistResourceKey resourceKey{cTSCASLockedObjectData::kClassId, kCacheGroup,
                                            StringKeyParser::Crc32OfBytes(&key, sizeof(key)), 0};
    cITSPersistSystem *const persist = parts::PersistSystem();
    cRZAutoRefCount<cTSCASLockedObjectData> data;
    const auto load = [&] {
        // The answer is the low byte.
        return static_cast<uint8_t>(
                   persist->GetResource(&resourceKey.type, cTSCASLockedObjectData::kClassId, data.AsPPVoid(), 0, 0)) != 0;
    };
    bool isSaved = load();
    cRZAutoRefCount<cITSPersistDBSegment> cache;
    if (!isSaved && !persist->FindSegment(&resourceKey.type, cITSPersistDBSegment::kIid, cache.AsPPVoid())) {
        OpenAccessoryCache(cache.AsOut());
        isSaved = load();
    }
    if (isSaved) {
        mObjects[key] = data;
        return data.Get();
    }

    if (cache && !SegmentOf(cache)->IsWritable()) persist->ReopenSegment(SegmentOf(cache));
    if (worn.empty()) {
        mObjects[key] = nullptr;
        return nullptr;
    }
    GZCOM()->GetClassObject(cTSCASLockedObjectData::kClassId, cTSCASLockedObjectData::kClassId, data.AsPPVoid());
    data->mWornBy = key;
    data->SetKey(resourceKey);
    data->Build(part, worn);
    mObjects[key] = data;
    if (cache) {
        persist->SaveResource(static_cast<cIGZPersistResource *>(data.Get()), SegmentOf(cache));
        SegmentOf(cache)->Flush();
    }
    return data.Get();
}

void cTSCASLockedObjectManager::OpenAccessoryCache(cITSPersistDBSegment **out)
{
    cRZString path;
    appinit::GetAppOptionText(kAccessoryCacheOption, &path, 1, 0, kAnyDirectory);
    cRZString folder;
    cRZString name;
    appbase::GetModuleDirectory(&path, &folder);
    FileNameOf(&path, &name, true);

    cRZAutoRefCount<cITSPersistDBSegment> cache;
    if (parts::PersistSystem()->OpenSegmentFromValues(cITSPersistDBSegment::kIid, cache.AsPPVoid(), kOpenOrCreate, folder.ToChar(),
                                                      name.ToChar(), 1, 0)) {
        cache->SetSegmentGroup(kCacheGroup);
        cache->SetKeyStatus(cTSCASLockedObjectData::kClassId, kSuitsBest);
        cache->SetKeyStatus(kEveryOtherType, kSuitsNot);
    }
    if (out == nullptr || !cache) return;
    *out = cache.Get();
    cache->AddRef();
}

} // namespace nTSCASCore
