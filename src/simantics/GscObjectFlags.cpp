// GenericSimCall supernatural/monster overlay flag handler (0x57d860) and its internal filters/helpers
// (src/simantics/GscObjectFlags.h).
#include "simantics/GscObjectFlags.h"

#include "cas/cITSCASBodyPartSystem.h"
#include "cas/cTSCASSystem.h"
#include "cas/cTSSkinCatalog.h"
#include "game/vtable.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cTSObject.h"
#include "rz/ServiceGetters.h"
#include "rz/cGZAllocatorService.h"
#include "rz/cRZString.h"
#include "ts/cTSObjectFileRef.h"

#include <cstring>
#include <vector>

extern "C" __declspec(thread) int _Init_thread_epoch;

namespace gscflags {

namespace {

constexpr uint32_t kPersonIid = 0x5a69d3d5u;
constexpr uint32_t kOutfitResourceType = 0xac598eacu;
constexpr uint32_t kOutfitDataIid = 0xac598ea8u;
constexpr uint32_t kSkinPartIid = 0xebcf3e20u;
constexpr uint32_t kPersonModelClassId = 0xfa1c39f7u;
constexpr uint32_t kPersonModelComponentIid = 0x1a34f3f4u;

constexpr uint32_t kPersonDataOutfitKind = 0x08u;
constexpr uint32_t kPersonDataMonsterFlags = 0x54u;
constexpr uint32_t kPersonDataOutfitSourceLow = 0x77u;
constexpr uint32_t kPersonDataOutfitSourceHigh = 0x78u;
constexpr uint32_t kPersonDataAccessFlag = 1u;

constexpr uint32_t kOverlayPartFlags = 0x800u;
constexpr uint32_t kHairCategory = 1u;
constexpr uint32_t kOutfitJobKindMonster = 0x0bu;
constexpr uint32_t kBodyPartClearFlags = 0x1fu;
constexpr int16_t kErrorNotAPerson = 0x1c;

// Virtual-base person model component (class 0xfa1c39f7, iid 0x1a34f3f4): cIGZUnknown is a virtual base accessed via
// the vbptr at +4, matching RZAutoRef::ReleaseVirtualBase (0x210cfc) and cTSLoadLotController.cpp.
class cIPersonModelComponent : public virtual cIGZUnknown {
public:
    // nTSSG::cIPerson (src/sg) as far as slot 8, the one 0x57d860 calls (ChangeOutfit there); it releases through the
    // virtual cIGZUnknown base.
    virtual void WearOverrideHair() {}
    virtual void ClearOverrideHair() {}
    virtual void UpdateFitness() {}
    virtual void ToggleFaceOverlay() {}
    virtual void SaveOutfit() {}
    virtual void DropKeptSkins() {}
    virtual void PrepareForAge() {}
    virtual void PreloadOutfit() {}
    virtual void ApplyAgeAndOutfit(int32_t outfitKind, uint32_t hasPacked, uint32_t outfitPacked, uint32_t mode,
                                   uint32_t flag) = 0; // slot 8 (+0x20)
};

// Named accessors over the already-owned cached service getters (src/rz/ServiceGetters.h).
cIPersistResourceLookup *CachedPersistSystem()
{
    return CachedService<cIPersistResourceLookup, ts2_rva_10faf6c, 0x056b906eu, 0x9af5e924u>();
}

nTSCASCore::cITSCASSystem *CachedCASSystem()
{
    return CachedService<nTSCASCore::cITSCASSystem, ts2_rva_10cc8ec, 0x4cf22ab5u, 0x2cf22a9bu>();
}

nTSCASCore::cITSSkinCatalog *CachedSkinCatalog()
{
    return CachedService<nTSCASCore::cITSSkinCatalog, ts2_rva_10faf74, 0x4bcf1bb0u, 0x0bcf1b58u>();
}

nTSCASCore::cITSCASBodyPartSystem *CachedBodyPartSystem()
{
    return CachedService<nTSCASCore::cITSCASBodyPartSystem, ts2_rva_10faf70, 0xeb7d6513u, 0xcb7d64f8u>();
}

cIGZAllocatorService *CachedAllocatorService()
{
    int *const guard = &HelpersCachedAllocatorServiceGuard();
    void *&service = HelpersCachedAllocatorService();
    if (*guard > _Init_thread_epoch) {
        _Init_thread_header(guard);
        if (*guard == -1) {
            try {
                service = GetAllocatorService();
            } catch (...) {
                _Init_thread_abort(guard);
                throw;
            }
            _Init_thread_footer(guard);
        }
    }
    return As<cIGZAllocatorService>(service);
}

// Layout prefix of any MSVC COM interface with a virtual cIGZUnknown base (vbptr at +4, entry 1 = byte displacement
// from the vbptr slot to the cIGZUnknown subobject). Matches RZAutoRef::ReleaseVirtualBase (0x210cfc).
struct VirtualBasePrefix {
    const void *mPrimaryDispatch;
    const int32_t *mBaseOffsets;
};
static_assert(offsetof(VirtualBasePrefix, mBaseOffsets) == 4, "VirtualBasePrefix layout");

cIGZUnknown *VirtualBaseUnknown(void *derived)
{
    auto *const prefix = As<VirtualBasePrefix>(derived);
    const int32_t displacement = prefix->mBaseOffsets[1];
    auto *const vbptrSlot = reinterpret_cast<char *>(&prefix->mBaseOffsets);
    return reinterpret_cast<cIGZUnknown *>(vbptrSlot + displacement);
}

// Scoped release holder for an interface pointer whose slot 2 is Release().
template <class Iface> struct ScopedRelease {
    Iface *mPtr = nullptr;

    ~ScopedRelease() noexcept
    {
        if (mPtr != nullptr) mPtr->Release();
    }

    ScopedRelease() = default;
    ScopedRelease(const ScopedRelease &) = delete;
    ScopedRelease &operator=(const ScopedRelease &) = delete;
};

// Scoped release holder backed by RZAutoRef::Reset / ReleaseUnguarded (0x1dae60 / 0x1cbd45).
struct ScopedAutoRef {
    RZAutoRef mRef{nullptr};

    ~ScopedAutoRef() noexcept { mRef.ReleaseUnguarded(); }

    void **Reset() { return &mRef.Reset()->mObject; }
    void *Get() const { return mRef.mObject; }

    ScopedAutoRef() = default;
    ScopedAutoRef(const ScopedAutoRef &) = delete;
    ScopedAutoRef &operator=(const ScopedAutoRef &) = delete;
};

// Scoped release holder for an object whose cIGZUnknown base is virtual (vbptr at +4).
struct ScopedVirtualBaseRef {
    RZAutoRef mRef{nullptr};

    ~ScopedVirtualBaseRef() noexcept { mRef.ReleaseVirtualBase(); }

    void **Reset() { return &mRef.ResetVirtualBase()->mObject; }
    void *Get() const { return mRef.mObject; }

    ScopedVirtualBaseRef() = default;
    ScopedVirtualBaseRef(const ScopedVirtualBaseRef &) = delete;
    ScopedVirtualBaseRef &operator=(const ScopedVirtualBaseRef &) = delete;
};

nTSCASCore::SkinKey FamilyKeyForMonsterFlag(uint16_t mask)
{
    if (mask == kMonsterFlagVampire) return kVampireSkinFamilyGuid;
    if (mask == kMonsterFlagWerewolf) return kWerewolfSkinFamilyGuid;
    return nTSCASCore::SkinKey{};
}

} // namespace

// ---- cMonsterNakedOverlayKeyFilter ----

cMonsterNakedOverlayKeyFilter::cMonsterNakedOverlayKeyFilter(uint16_t mask)
    : mSkinCatalog(CachedSkinCatalog()), mFamilyKey(FamilyKeyForMonsterFlag(mask))
{
}

bool cMonsterNakedOverlayKeyFilter::IsKeyIncluded(const uint32_t *key)
{
    ScopedAutoRef partRef;
    const auto *const skinKey = reinterpret_cast<const nTSCASCore::SkinKey *>(key);
    if (!mSkinCatalog->ApplyEntry(skinKey, kSkinPartIid, partRef.Reset())) return false;

    auto *const part = As<nTSCASCore::cISkinPart>(partRef.Get());
    return !ResourceKeysDiffer(part->GetFamilyKey(), &mFamilyKey);
}

// ---- cMonsterSkinFilter ----

cMonsterSkinFilter::cMonsterSkinFilter(uint16_t mask, cISimOutfitMasksView *outfit, uint32_t categoryMask)
    : mAges(outfit->GetAges()), mGenders(outfit->GetGenders()), mStyles(outfit->GetStyleMask()),
      mCategoryMask(categoryMask), mFamilyKey(FamilyKeyForMonsterFlag(mask)), mFound(false)
{
}

bool cMonsterSkinFilter::QueryInterface(uint32_t /*riid*/, void ** /*out*/)
{
    return false;
}

uint32_t cMonsterSkinFilter::AddRef()
{
    return 0;
}

uint32_t cMonsterSkinFilter::Release()
{
    return 0;
}

bool cMonsterSkinFilter::Accept(nTSCASCore::cISkinPartFull *part)
{
    if (mFound || part == nullptr) return false;
    if ((mAges & part->GetProperties()->GetAges()) == 0u) return false;
    if ((mGenders & part->GetProperties()->GetGenders()) == 0u) return false;
    if ((mStyles & part->GetProperties()->GetStyles()) == 0u) return false;

    const uint32_t categories = part->GetProperties()->GetCategories();
    if (categories != 0u && (mCategoryMask & categories) == 0u) return false;

    const uint16_t parts = part->GetParts();
    if (parts != 0u && (parts & kOverlayPartFlags) == 0u) return false;

    if (ResourceKeysDiffer(part->GetFamilyKey(), &mFamilyKey)) return false;

    mFound = true;
    return true;
}

uint32_t cMonsterSkinFilter::GetCategoryMask()
{
    return mCategoryMask;
}

// ---- cWerewolfHairFilter ----

cWerewolfHairFilter::cWerewolfHairFilter(cISimOutfitMasksView *outfit)
    : mAges(outfit->GetAges()), mGenders(outfit->GetGenders()), mStyles(outfit->GetStyleMask()),
      mCategoryMask(kHairCategory), mFound(false)
{
}

bool cWerewolfHairFilter::QueryInterface(uint32_t /*riid*/, void ** /*out*/)
{
    return false;
}

uint32_t cWerewolfHairFilter::AddRef()
{
    return 0;
}

uint32_t cWerewolfHairFilter::Release()
{
    return 0;
}

bool cWerewolfHairFilter::Accept(nTSCASCore::cISkinPartFull *part)
{
    if (mFound || part == nullptr) return false;
    if ((mAges & part->GetProperties()->GetAges()) == 0u) return false;
    if ((mGenders & part->GetProperties()->GetGenders()) == 0u) return false;
    if ((mStyles & part->GetProperties()->GetStyles()) == 0u) return false;

    const uint32_t categories = part->GetProperties()->GetCategories();
    if (categories != 0u && (mCategoryMask & categories) == 0u) return false;

    if (ResourceKeysDiffer(part->GetFamilyKey(), &kWerewolfHairFamilyGuid)) return false;

    mFound = true;
    return true;
}

uint32_t cWerewolfHairFilter::GetCategoryMask()
{
    return mCategoryMask;
}

// ---- Free functions ----

bool ResourceKeysDiffer(const nTSCASCore::SkinKey *lhs, const nTSCASCore::SkinKey *rhs)
{
    return lhs->type != rhs->type || lhs->group != rhs->group || lhs->instance != rhs->instance ||
           lhs->resource != rhs->resource;
}

bool __cdecl LoadSimOutfit(cIPersonOverlayView *person, void **outOutfit)
{
    if (person == nullptr) return false;

    ifaces::cTSObject *const object = person->GetObject();
    ifaces::TokenObjectInfo *const info = object->GetObjectInfo();
    if (info == nullptr) return false;

    auto *const fileRef = As<cITSObjectFileRef>(info->GetFileRef());
    if (fileRef == nullptr) return false;

    const nTSCASCore::SkinKey key{kOutfitResourceType, fileRef->GetGroup(), 1u, 0u};
    return CachedPersistSystem()->GetResource(&key, kOutfitDataIid, outOutfit, 0u, 0u) != 0u;
}

uint32_t ObjectFlags(ifaces::cTSObject *simObject, uint16_t mask)
{
    ScopedRelease<cIPersonOverlayView> person;
    void *personRaw = nullptr;
    simObject->QueryInterface(kPersonIid, &personRaw);
    person.mPtr = As<cIPersonOverlayView>(personRaw);
    if (person.mPtr == nullptr) throw kErrorNotAPerson;

    const bool enable = (simObject->GetArgument(0u) != 0);
    uint16_t flags = person.mPtr->GetPersonData(kPersonDataMonsterFlags, kPersonDataAccessFlag);
    const bool alreadySet = ((flags & mask) == mask);
    if (enable == alreadySet) return 1u;

    if (!person.mPtr->GetSimObject()->GetObjectInfo()->IsPersonObject()) return 1u;

    if (enable) {
        flags = static_cast<uint16_t>(flags | mask);
    } else {
        flags = static_cast<uint16_t>(flags & static_cast<uint16_t>(~mask));
    }
    person.mPtr->SetPersonData(kPersonDataMonsterFlags, flags, kPersonDataAccessFlag);

    ScopedRelease<cISimOutfitOverlayView> outfit;
    void *outfitRaw = nullptr;
    LoadSimOutfit(person.mPtr, &outfitRaw);
    outfit.mPtr = As<cISimOutfitOverlayView>(outfitRaw);
    if (outfit.mPtr == nullptr) return 0u;

    nTSCASCore::cITSCASSystem *const casSystem = CachedCASSystem();
    casSystem->ShowFace(outfit.mPtr, 1u);

    static constexpr uint32_t kOverlayCategories[2] = {8u, 1u};
    if (enable) {
        nTSCASCore::cITSSkinCatalog *const skinCatalog = CachedSkinCatalog();
        for (uint32_t category : kOverlayCategories) {
            cMonsterSkinFilter filter(mask, outfit.mPtr, category);
            nTSCASCore::SkinPtrVector matches;
            skinCatalog->FindType1Matching(&matches, &filter, false, -1);
            if (!matches.empty()) {
                auto *const part = As<nTSCASCore::cISkinPartFull>(matches[0]);
                nTSCASCore::cISkinPartPropertiesMasks *const props = part->GetProperties();
                nTSCASCore::SkinKey resourceKey{};
                const nTSCASCore::SkinKey *const keyPtr = props->GetResourceKey(&resourceKey);
                outfit.mPtr->AddPartKey(category, kOverlayPartFlags, keyPtr);
            }
        }

        if (mask == kMonsterFlagWerewolf && person.mPtr->IsMale() != 0u) {
            cWerewolfHairFilter hairFilter(outfit.mPtr);
            nTSCASCore::SkinPtrVector hairMatches;
            skinCatalog->FindType1Matching(&hairMatches, &hairFilter, false, -1);
            if (!hairMatches.empty()) {
                auto *const part = As<nTSCASCore::cISkinPartFull>(hairMatches[0]);
                nTSCASCore::cISkinPartPropertiesMasks *const props = part->GetProperties();
                nTSCASCore::SkinKey resourceKey{};
                const nTSCASCore::SkinKey *const keyPtr = props->GetResourceKey(&resourceKey);
                const uint16_t partFlags = part->GetParts();
                outfit.mPtr->SetPartKey(kHairCategory, partFlags, keyPtr);
            }
        }
    } else {
        cMonsterNakedOverlayKeyFilter keyFilter(mask);
        for (uint32_t category : kOverlayCategories) {
            outfit.mPtr->RemoveMatchingPartKeys(category, kOverlayPartFlags, &keyFilter);
        }

        if (mask == kMonsterFlagWerewolf && person.mPtr->IsMale() != 0u) {
            outfit.mPtr->ClearPartKeys(kHairCategory, 0xffffffffu);
        }
    }

    std::vector<cRZString> morphGuids;
    if (mask == kMonsterFlagVampire) {
        morphGuids.emplace_back("c9864628-d24d-40b0-bf44-f15c7b881b37");
        morphGuids.emplace_back("5f20c195-0b99-4721-bed7-828e64c4b4fa");
    } else if (mask == kMonsterFlagWerewolf) {
        morphGuids.emplace_back("bec56531-354e-4501-a560-934f6cb6a312");
        morphGuids.emplace_back("d6062ed6-6f1a-4b7e-973a-0a129018e147");
    }

    nTSCASCore::cITSCASBodyPartSystem *const bodyPartSys = CachedBodyPartSystem();
    for (const cRZString &guid : morphGuids) {
        bodyPartSys->ApplyGuidText(guid.ToChar(), enable ? 1u : 0u, 0u);
    }

    const uint32_t dataIdForSnapshot = person.mPtr->GetSimObject()->GetObjectInfo()->GetDataId();
    bodyPartSys->SaveSnapshot(static_cast<int32_t>(dataIdForSnapshot));

    const uint32_t dataIdForJob = person.mPtr->GetSimObject()->GetObjectInfo()->GetDataId();
    if (!casSystem->RunOutfitJob(dataIdForJob, kOutfitJobKindMonster, nullptr, nullptr, 0u)) return 0u;

    bodyPartSys->ClearData(kBodyPartClearFlags);

    ScopedVirtualBaseRef component;
    person.mPtr->GetSimObject()->FindModelInterface(kPersonModelClassId, kPersonModelComponentIid, component.Reset());
    if (component.Get() != nullptr) {
        const int32_t outfitKind = static_cast<int16_t>(person.mPtr->GetPersonData(kPersonDataOutfitKind, kPersonDataAccessFlag));
        const int32_t low = static_cast<int16_t>(person.mPtr->GetPersonData(kPersonDataOutfitSourceLow, kPersonDataAccessFlag));
        const int32_t high = static_cast<int16_t>(person.mPtr->GetPersonData(kPersonDataOutfitSourceHigh, kPersonDataAccessFlag));
        const uint32_t packed = (static_cast<uint32_t>(high) << 16) | (static_cast<uint32_t>(low) & 0xffffu);
        const uint32_t hasPacked = (packed != 0u) ? 1u : 0u;
        As<cIPersonModelComponent>(component.Get())->ApplyAgeAndOutfit(outfitKind, hasPacked, packed, 0u, 1u);
    }

    return 1u;
}

// ---- RVA hook adapters ----

uint32_t __fastcall GscObjectFlagsAdapters::ObjectFlags(ifaces::cTSObject *object, void *, uint16_t mask)
{
    return gscflags::ObjectFlags(object, mask);
}

RZAutoRef *__fastcall GscObjectFlagsAdapters::ConstructVirtualBaseRef(RZAutoRef *self, void *, void *object)
{
    self->mObject = object;
    if (object != nullptr) VirtualBaseUnknown(object)->AddRef();
    return self;
}

RZAutoRef *__fastcall GscObjectFlagsAdapters::ConstructRefHolder(RZAutoRef *self, void *, void *object)
{
    self->mObject = object;
    if (object != nullptr) As<cIGZUnknown>(object)->AddRef();
    return self;
}

void *__fastcall GscObjectFlagsAdapters::HolderGet(const RZAutoRef *self, void *)
{
    return self->mObject;
}

bool __fastcall GscObjectFlagsAdapters::ResourceKeysDiffer(const nTSCASCore::SkinKey *lhs, void *,
                                                           const nTSCASCore::SkinKey *rhs)
{
    return gscflags::ResourceKeysDiffer(lhs, rhs);
}

void __fastcall GscObjectFlagsAdapters::DeallocateViaAllocatorService(void * /*allocator*/, void *, void *block,
                                                                      uint32_t /*count*/)
{
    CachedAllocatorService()->Free(block);
}

} // namespace gscflags
