#include "ts/TSNeighborhoodHelpers.h"

#include "app/AppDebugger.h"
#include "game/game.h"
#include "gz/cGZDBSegmentPackedFile.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZPropertySet.h"
#include "ifaces/SimServiceC.h"
#include "ifaces/SimTuning.h"
#include "ifaces/cIGZPersistDBSegment.h"
#include "ifaces/cIGZPersistResource.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSLotInfo.h"
#include "ifaces/cITSPersistContext.h"
#include "ifaces/cITSPersistSystem.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cGZAllocatorService.h"
#include "rz/nGZLog.h"
#include "simantics/ServiceRefVector.h"
#include "simantics/cTSBehaviorConstants.h"
#include "std/StdInstances.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSPersistContext.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighborhoodInternal.h"
#include "ts/cTSSimSystem.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>

namespace {

constexpr uint32_t kSettingsServiceId = 0x0ac1887eu;
constexpr uint32_t kPropertySetStringIid = 0x4bb0d269u;

constexpr uint32_t kGroupLookupType = 0x0f9f0c21u;
constexpr uint32_t kPersistDbSegmentIid = 0x656b8f0cu;
constexpr uint32_t kDropTypeA = 0xaf74f8cdu;
constexpr uint32_t kDropTypeB = 0xaf74f8e0u;
constexpr uint32_t kDropTypeC = 0x4f6fd33du;

// The behaviour constants of the business prices.
constexpr uint32_t kBehaviorConstantsType = 0x42434f4eu; // 'BCON'
constexpr uint32_t kGlobalBehaviorGroup = 0x7fd46cd0u;
constexpr uint32_t kWholesaleConstants = 0x159u;
constexpr int32_t kWholesaleDiscountPercent = 0;

constexpr uint32_t kBusinessTuningBaseScale = 4u;
constexpr uint32_t kBusinessTuningItemScale = 5u;

// Layout of the visited-neighbourhoods std::unordered_map<GZServiceString, uint64_t> stored inside
// the property set value (keyed with nGZLog::HashChars, allocated from GZServiceAllocator).
struct VisitedMapNode {
    VisitedMapNode *mNext;
    VisitedMapNode *mPrev;
    GZServiceString mKey; // +0x08
    uint32_t mValueLow;   // +0x20
    uint32_t mValueHigh;  // +0x24
};
static_assert(sizeof(VisitedMapNode) == 0x28, "VisitedMapNode layout");
static_assert(offsetof(VisitedMapNode, mKey) == 0x08, "VisitedMapNode mKey offset");

struct VisitedBucket {
    VisitedMapNode *mFirst;
    VisitedMapNode *mLast;
};

struct VisitedMapHash {
    float mMaxLoadFactor;    // +0x04 within VisitedMap (offset 0x00 of std::_Hash), as MSVC's std::_Hash starts
    VisitedMapNode *mHead;    // +0x08 within VisitedMap (offset 0x04 of std::_Hash)
    uint32_t mSize;          // +0x0c within VisitedMap (offset 0x08 of std::_Hash)
    VisitedBucket *mBuckets; // +0x10 within VisitedMap (offset 0x0c of std::_Hash)
    VisitedBucket *mEnd;     // +0x14 within VisitedMap (offset 0x10 of std::_Hash)
    VisitedBucket *mCap;     // +0x18 within VisitedMap (offset 0x14 of std::_Hash)
    uint32_t mMask;          // +0x1c within VisitedMap (offset 0x18 of std::_Hash)
};

struct VisitedMap {
    uint32_t mUnidentified00; // +0x00: leading dword before the std::unordered_map (see 0x4a5611: lea edi, [esi+4])
    VisitedMapHash mHash;     // +0x04
};
static_assert(offsetof(VisitedMap, mHash.mHead) == 0x08, "VisitedMap mHead offset");
static_assert(offsetof(VisitedMap, mHash.mSize) == 0x0c, "VisitedMap mSize offset");
static_assert(offsetof(VisitedMap, mHash.mBuckets) == 0x10, "VisitedMap mBuckets offset");
static_assert(offsetof(VisitedMap, mHash.mMask) == 0x1c, "VisitedMap mMask offset");

// Minimal view of the globals slot 7 object (lot info lookup) for GetLotBusinessInfo (0x54c930).
// It is cITSNeighborhoodGroupData (+0x34), whose slot 18, QueryByKey, answers the cITSLotInfo of a lot number.
class cITSLotInfoProvider {
public:
    virtual void UnidentifiedSlot00() = 0;
    virtual void UnidentifiedSlot01() = 0;
    virtual void UnidentifiedSlot02() = 0;
    virtual void UnidentifiedSlot03() = 0;
    virtual void UnidentifiedSlot04() = 0;
    virtual void UnidentifiedSlot05() = 0;
    virtual void UnidentifiedSlot06() = 0;
    virtual void UnidentifiedSlot07() = 0;
    virtual void UnidentifiedSlot08() = 0;
    virtual void UnidentifiedSlot09() = 0;
    virtual void UnidentifiedSlot10() = 0;
    virtual void UnidentifiedSlot11() = 0;
    virtual void UnidentifiedSlot12() = 0;
    virtual void UnidentifiedSlot13() = 0;
    virtual void UnidentifiedSlot14() = 0;
    virtual void UnidentifiedSlot15() = 0;
    virtual void UnidentifiedSlot16() = 0;
    virtual void UnidentifiedSlot17() = 0;
    virtual ifaces::cITSLotInfo *GetLotInfo(uint32_t lotNumber) = 0; // slot 18 (+0x48)
};

VisitedMapNode *FindVisitedNode(VisitedMapHash &hash, const char *name, uint32_t hashValue)
{
    const VisitedBucket &bucket = hash.mBuckets[hashValue & hash.mMask];
    if (bucket.mLast == hash.mHead) return nullptr;
    const size_t nameLen = std::strlen(name);
    for (VisitedMapNode *node = bucket.mLast;; node = node->mPrev) {
        if (node->mKey.size() == nameLen && std::memcmp(node->mKey.c_str(), name, nameLen) == 0)
            return node;
        if (node == bucket.mFirst) break;
    }
    return nullptr;
}

void EraseVisitedNode(VisitedMapHash &hash, VisitedMapNode *node, uint32_t hashValue)
{
    VisitedBucket &bucket = hash.mBuckets[hashValue & hash.mMask];
    if (bucket.mLast == node) {
        if (bucket.mFirst == node) {
            bucket.mFirst = hash.mHead;
            bucket.mLast = hash.mHead;
        } else {
            bucket.mLast = node->mPrev;
        }
    } else if (bucket.mFirst == node) {
        bucket.mFirst = node->mNext;
    }
    VisitedMapNode *next = node->mNext;
    VisitedMapNode *prev = node->mPrev;
    --hash.mSize;
    prev->mNext = next;
    next->mPrev = prev;

    // Destroy the node's key buffer and free the node through the allocator service.
    const uint32_t cap = static_cast<uint32_t>(node->mKey.capacity());
    if (cap > 0xfu) {
        char *buf = node->mKey.data();
        appdebugger::FreeStringBuffer(&node->mKey, buf, cap);
    }
    FreeThroughAllocatorService(node, 1);
}

// Local wrapper matching 0x4a5570's stack GZServiceString lifetime (allocator-service backed).
// GZServiceString's own destructor frees heap buffers through the allocator service.
struct ScopedServiceString {
    ServiceStringObject mObj;

    explicit ScopedServiceString(const char *text) { mObj.ConstructFromText(text); }
    const char *CStr() const { return mObj.mText.c_str(); }
};

bool ShouldDropResourceType(uint32_t type)
{
    return type == kDropTypeA || type == kDropTypeB || type == kDropTypeC;
}

} // namespace

// 0x4a5570 (__cdecl)
bool __cdecl ForgetVisitedNeighborhood(const char *listName, const char *neighborhoodName)
{
    ScopedRef settings{nullptr};
    if (cIGZFrameWork *framework = RZFramework())
        framework->GetSystemService(kSettingsServiceId, kPropertySetStringIid, &settings.mObject);

    VisitedMap *map = nullptr;
    {
        ScopedServiceString listKey(listName);
        auto *props = static_cast<cIGZPropertySetString *>(settings.mObject);
        map = static_cast<VisitedMap *>(props->GetProperty(&listKey.mObj.mText));
    }

    bool removed = false;
    if (map) {
        ScopedServiceString hoodKey(neighborhoodName);
        const uint32_t hashValue = nGZLog::HashChars(hoodKey.CStr());
        VisitedMapNode *node = FindVisitedNode(map->mHash, hoodKey.CStr(), hashValue);
        if (node) {
            EraseVisitedNode(map->mHash, node, hashValue);
            removed = true;
        }
    }

    settings.ReleaseObject();
    return removed;
}

// 0x4eaa70 (__cdecl)
int32_t __cdecl RemoveUnknownGroupResources(KnownResourceIds *known, uint32_t group, cIGZPersistDBSegment *segment)
{
    if (!segment) {
        auto *persist = nbhood::PersistSystem();
        nbhood::BusinessKey lookupKey = {kGroupLookupType, group, 0, 0};
        void *foundRaw = nullptr;
        persist->FindSegment(reinterpret_cast<const ::cGZPersistResourceKey *>(&lookupKey), kPersistDbSegmentIid,
                             &foundRaw);
        segment = static_cast<cIGZPersistDBSegment *>(foundRaw);
        // Matches original 0x4eaaec: drops the FindSegment reference before iterating keys.
        if (segment) As<ifaces::cIGZPersistDBSegment>(segment)->Release();
        if (!segment) return 0;
    }

    auto *seg = As<ifaces::cIGZPersistDBSegment>(segment);
    ServiceBlockVector keys = {nullptr, nullptr, nullptr};
    seg->GetResourceKeyList(&keys, nullptr);

    int32_t removed = 0;
    auto *begin = static_cast<PersistKey *>(keys.mFirst);
    auto *end = static_cast<PersistKey *>(keys.mLast);
    for (PersistKey *key = begin; key != end; ++key) {
        if (ShouldDropResourceType(key->mWords[0])) {
            const int32_t id = static_cast<int32_t>(key->mWords[2]);
            if (known->find(id) == known->end()) {
                seg->DeleteRecord(reinterpret_cast<const ::cGZPersistResourceKey *>(key));
                ++removed;
            }
        }
    }

    seg->Flush();
    if (keys.mFirst) {
        const uint32_t capacity = static_cast<uint32_t>(
            (static_cast<char *>(keys.mEnd) - static_cast<char *>(keys.mFirst)) >> 4);
        FreeThroughAllocatorService(keys.mFirst, capacity);
    }
    return removed;
}

// 0x54c930 (__cdecl)
bool __cdecl GetLotBusinessInfo(cITSBusinessInfo **out, uint32_t lotNumber)
{
    cITSGlobals *globals = TSGlobals();
    if (!globals) return false;
    auto *lotProvider = static_cast<cITSLotInfoProvider *>(globals->GetUnidentified34());
    if (!lotProvider) return false;
    ifaces::cITSLotInfo *lotInfo = lotProvider->GetLotInfo(lotNumber);
    if (!lotInfo) return false;

    auto *persistRes = lotInfo->AsPersistResource();
    const uint32_t lotFileId = lotInfo->GetLotNumber();
    const uint32_t group = persistRes->GetGroup();
    nbhood::BusinessKey key = {nbhood::kBusinessRecordType, group, lotFileId, 0};

    auto *gsc = nbhood::StateController();
    ifaces::cITSPersistContext *context = gsc->GetPersistContext(nbhood::kPersistContextBusiness);
    if (!context) return false;

    void *raw = *out;
    const bool ok = context->GetResource(&key, cITSBusinessInfo::kInterfaceId, &raw) != 0;
    *out = static_cast<cITSBusinessInfo *>(raw);
    return ok;
}

// 0x54c810 (__cdecl)
float __cdecl WholesaleFactor()
{
    const cGZPersistResourceKey key = {kBehaviorConstantsType, kGlobalBehaviorGroup, kWholesaleConstants, 0};
    cRZAutoRefCount<cITSBehaviorConstants> constants;
    if (!static_cast<cITSSimSystem *>(GetCachedSingletonC())
             ->GetCachedResource(&key, cITSBehaviorConstants::kIid, constants.AsPPVoid())) {
        return 1.0f;
    }
    return 1.0f - static_cast<float>(constants->GetConstant(kWholesaleDiscountPercent)) * 0.01f;
}

// 0x54c8f0 (__cdecl)
int32_t __cdecl WholesalePrice(int32_t price)
{
    return std::max(1, static_cast<int32_t>(std::lrint(static_cast<double>(WholesaleFactor()) * static_cast<float>(price))));
}

// 0x54ccb0 (__cdecl)
int32_t __cdecl PriceForLotBusiness(int32_t price)
{
    float factor = 1.0f;
    if (auto *const state = As<cITSGameStateController>(GetGameStateController())) {
        cRZAutoRefCount<cITSBusinessInfo> business;
        const bool found = GetLotBusinessInfo(business.AsOut(), state->GetCurrentLotInfo()->GetLotNumber());
        if (found && business) {
            factor = business->GetSummaryMutable()->mWholesaleMultiplier;
        }
    }
    // DEVIATION(domain): the original rounds by adding 1.5 * 2^23 (0x54cd6d), which is off for results from 2^22 on; no price gets there.
    return std::max(1, static_cast<int32_t>(std::lrint(static_cast<float>(price) * factor)));
}

// 0x54ca20 (__cdecl)
int32_t __cdecl ComputeBusinessLotValue(int32_t lotNumber)
{
    cITSBusinessInfo *info = nullptr;
    GetLotBusinessInfo(&info, static_cast<uint32_t>(lotNumber));

    float total = 0.0f;
    if (info) {
        TSGlobals()->GetNeighborManager(); // called in original (result discarded)
        auto *tuning = As<ifaces::SimServiceC>(GetCachedSingletonC())->GetTuning();
        float baseScale = 1.0f;
        float itemScale = 1.0f;
        tuning->GetFloat(kBusinessTuningBaseScale, &baseScale);
        tuning->GetFloat(kBusinessTuningItemScale, &itemScale);

        const int32_t rank = info->GetSummary()->mRank;
        const float scaledBase = static_cast<float>(rank) * baseScale;

        float itemsTotal = 0.0f;
        BusinessPersonIdVector ids;
        info->GetPairIds(&ids);
        for (const int16_t id : ids) {
            if (const BusinessPair *employee = info->FindPair(id))
                itemsTotal = static_cast<float>(employee->mFairWage) + itemsTotal;
        }

        total = itemsTotal * itemScale + scaledBase;
    }

    int32_t result = static_cast<int32_t>(total);
    if (result < 0) result = 0;
    if (info) info->Release();
    return result;
}
