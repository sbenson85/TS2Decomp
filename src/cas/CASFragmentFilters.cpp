// The filters cTSCASSystem's gathers hand the bin catalog (src/cas/CASFragmentFilters.h).
#include "cas/CASFragmentFilters.h"
#include "cas/cTSSkinBase.h"

#include "cas/cTSBinCatalog.h"
#include "cas/cTSCASSystem.h" // CASItem
#include "cas/cTSMeshOverlayEntry.h"
#include "cas/cTSSimFragment.h"
#include "cas/cTSSimOutfitData.h"
#include "cas/cTSSkinCatalog.h"
#include "cas/cTSSkinEntry.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "game/original.h"
#include "gz/PadSlots.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/ServiceGetters.h"

#include <cstring>
#include <new>

namespace nTSCASCore {

namespace {
constexpr uint32_t kUnknownIid = 1;
constexpr uint32_t kFilterIid = 0xcec03a70;

constexpr uint32_t kPropertiesIid = 0x8c1571d6; // a fragment's property set (the skin catalog's slot 37)
constexpr uint32_t kPartIid = 0xebcf3e20;       // a skin fragment's part resource
constexpr uint32_t kTextureIid = 0x2c1fd89d;    // an overlay's texture face (and resource)
constexpr uint32_t kMeshIid = 0x0c1fe23e;       // an overlay's mesh face (and resource)

constexpr uint32_t kTypeArchetype = 0x8c93e35c;
constexpr uint32_t kTypeModifier = 0x0c93e3de;
constexpr uint32_t kTypeSkinTone = 0x4c158081;
constexpr uint32_t kTypeBodyOptions = 0xd1954460;
constexpr uint32_t kTypeBinSkin = 0xebcf3e27;
constexpr uint32_t kTypeMeshOverlay = 0x0c1fe246;
constexpr uint32_t kTypeTextureOverlay = 0x2c1fd8a1;

// Local typed views over CAS resource/catalog faces not yet declared in their owning class headers.
class cISimFragmentView : public padslots::PurePadAfter<cIGZUnknown, 18> {
public:
    virtual const SkinKey *GetOutfitKey() = 0; // slot 21
};
class cISimFragmentFullView : public padslots::PurePadAfter<cISimFragmentView, 5> {
public:
    virtual int16_t GetLayer() = 0; // slot 27 (0 for custom content)
};

class cIBinInfoView : public padslots::PurePadAfter<cIGZUnknown, 9> {
public:
    virtual uint32_t GetTypeMask() = 0; // slot 12
};
class cIBinInfoKeyView : public padslots::PurePadAfter<cIBinInfoView, 3> {
public:
    virtual const SkinKey *GetBinKey() = 0; // slot 16
};
class cIBinInfoFullView : public padslots::PurePadAfter<cIBinInfoKeyView, 10> {
public:
    virtual uint8_t GetFlags() = 0; // slot 27
};

class cIFragmentPropertiesView : public padslots::PurePadAfter<cIGZUnknown, 13> {
public:
    virtual const SkinKey *GetKey() = 0; // slot 16
};
class cIFragmentPropertiesFullView : public padslots::PurePadAfter<cIFragmentPropertiesView, 2> {
public:
    virtual uint32_t GetAges() = 0;       // slot 19
    virtual uint32_t GetGenders() = 0;    // slot 20
    virtual uint32_t GetStyles() = 0;     // slot 21
    virtual uint32_t GetCategories() = 0; // slot 22
};
class cIFragmentPropertiesFlagsView : public padslots::PurePadAfter<cIFragmentPropertiesFullView, 2> {
public:
    virtual uint32_t GetFlags() = 0; // slot 25
};

class cIHasPropertiesView : public cIGZUnknown {
public:
    virtual cIFragmentPropertiesFlagsView *GetProperties() = 0; // slot 3
};

class cIBinSkinPartView : public padslots::PurePadAfter<cIHasPropertiesView, 1> {
public:
    virtual const SkinKey *GetKeyA() = 0; // slot 5
    virtual const SkinKey *GetKeyB() = 0; // slot 6
    virtual uint16_t GetParts() = 0;      // slot 7
};

class cIMeshOverlayView : public padslots::PurePadAfter<cIHasPropertiesView, 1> {
public:
    virtual const SkinKey *GetKeyC() = 0; // slot 5
};
class cIMeshOverlayKeysView : public padslots::PurePadAfter<cIMeshOverlayView, 1> {
public:
    virtual const SkinKey *GetKeyB() = 0; // slot 7
    virtual const SkinKey *GetKeyA() = 0; // slot 8
};
class cIMeshOverlayFullView : public padslots::PurePadAfter<cIMeshOverlayKeysView, 1> {
public:
    virtual uint16_t GetParts() = 0; // slot 10
};

class cITextureOverlayView : public padslots::PurePadAfter<cIHasPropertiesView, 1> {
public:
    virtual const SkinKey *GetKeyC() = 0; // slot 5
};
class cITextureOverlayKeysView : public padslots::PurePadAfter<cITextureOverlayView, 2> {
public:
    virtual const SkinKey *GetKeyB() = 0; // slot 8
    virtual const SkinKey *GetKeyA() = 0; // slot 9
};
class cITextureOverlayFullView : public padslots::PurePadAfter<cITextureOverlayKeysView, 3> {
public:
    virtual uint16_t GetParts() = 0; // slot 13
};

cITSSkinCatalog *SkinCatalog()
{
    return static_cast<cITSSkinCatalog *>(
        CachedServiceGetter<ts2_rva_10faf74, cTSSkinCatalog::kServiceId, cTSSkinCatalog::kIid>());
}
cITSBinCatalog *BinCatalog()
{
    return static_cast<cITSBinCatalog *>(
        CachedServiceGetter<ts2_rva_10faf78, cTSBinCatalog::kServiceId, cTSBinCatalog::kIid>());
}

const SkinKey *ZeroKey()
{
    thread_local SkinKey key{};
    std::memcpy(&key, nTSCASCore::GetZeroResourceKey(), sizeof(key));
    return &key;
}
bool SameKey(const SkinKey *a, const SkinKey *b) { return std::memcmp(a, b, sizeof(SkinKey)) == 0; } // Blob4<16>::operator==

// The resource a key names, as the filters ask it: the out reference emptied first, then the skin catalog's slot 37.
bool LoadFor(const SkinKey *key, uint32_t iid, cRZAutoRefCount<cIGZUnknown> &out)
{
    cITSSkinCatalog *const service = SkinCatalog();
    return service->ApplyEntry(key, iid, out.AsPPVoid());
}
} // namespace

// ---- cTSSimFragmentFilterBase ----

bool cTSSimFragmentFilterBase::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kUnknownIid && riid != kFilterIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSSimFragmentFilterBase::AddRef() { return ++mRefs; }

uint32_t cTSSimFragmentFilterBase::Release()
{
    if (mRefs > 1) return --mRefs;
    delete this;
    return 0;
}

// The keys remembered go with the filter: its destructor, 0xb64720, has nothing else to do.
bool cTSSimFragmentFilterBase::SeenBefore(const SkinKey *key)
{
    if (!mDropDuplicates) return false;
    return !mSeen.insert(*key).second;
}

namespace {
// The base by itself, as a filter that is still game code has it until it sets its own vtable.
class BareFilterBase : public cTSSimFragmentFilterBase {
public:
    using cTSSimFragmentFilterBase::cTSSimFragmentFilterBase;
    bool Accept(cIGZUnknown *) override { return false; }
};
} // namespace

cTSSimFragmentFilterBase *__fastcall CASFilterAdapters::ConstructBase(void *memory, void *, bool dropDuplicates)
{
    return ::new (memory) BareFilterBase(dropDuplicates);
}
void __fastcall CASFilterAdapters::DestroyBase(cTSSimFragmentFilterBase *self, void *)
{
    self->cTSSimFragmentFilterBase::~cTSSimFragmentFilterBase();
}

// ---- cTSDuplicateObjectFragmentFilter ----

// 0x505660: a fragment whose key (its slot 21) was not seen before.
bool cTSDuplicateObjectFragmentFilter::Accept(cIGZUnknown *fragment)
{
    return !SeenBefore(static_cast<cISimFragmentFullView *>(fragment)->GetOutfitKey());
}

// ---- cTSBinFilterBase ----

bool cTSBinFilterBase::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kUnknownIid && riid != kFilterIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSBinFilterBase::AddRef() { return ++mRefs; }

// 0xb64c70: at a count of 1 or below the 8-byte base block is freed (nothing else is destroyed).
uint32_t cTSBinFilterBase::Release()
{
    if (mRefs > 1) return --mRefs;
    ::operator delete(static_cast<void *>(this), 8);
    return 0;
}

// ---- cTSBinNameFilter ----

// 0x504a30: a bin without bit 1 in the low byte of its slot 27 whose key (slot 16) is not all zero.
bool cTSBinNameFilter::Accept(cIGZUnknown *bin)
{
    if (!bin) return false;
    auto *const info = static_cast<cIBinInfoFullView *>(bin);
    if (info->GetFlags() & 2) return false;
    const SkinKey *const key = info->GetBinKey();
    return key->type || key->group || key->instance || key->resource;
}

// ---- cTSCASBinFilter ----

// 0x4ff7c0: the type, and the catalog's bin for it (its slot 19; counted here).
cTSCASBinFilter::cTSCASBinFilter(uint32_t type) : mType(type)
{
    cITSBinCatalog *const catalog = BinCatalog();
    mTypeBin.Assign(static_cast<cIGZUnknown *>(catalog->FindBinType(type)));
}

// 0x504a70: a bin of the type (cTSBinTypeFilter's 0xb64930: its slot 12 has a bit of it) that is the type's own bin or
// has neither bit 0 nor bit 1 in the low byte of its slot 27.
bool cTSCASBinFilter::Accept(cIGZUnknown *bin)
{
    if (!bin) return false;
    auto *const info = static_cast<cIBinInfoFullView *>(bin);
    if (!(info->GetTypeMask() & mType)) return false;
    if (bin == mTypeBin.Get()) return true;
    return (info->GetFlags() & 3) == 0;
}

// ---- the filters of slots 26 to 31 ----

// 0x504cb0 (thiscall on the key): the key is the zero key (0x4f8e50's).
bool IsZeroKey(const SkinKey *key) { return SameKey(key, ZeroKey()); }
bool __fastcall CASFilterAdapters::IsZeroKey(const SkinKey *key, void *) { return nTSCASCore::IsZeroKey(key); }

// ---- cTSAGSFragFilter ----

bool cTSAGSFragFilter::AcceptProperties(cIGZUnknown *properties)
{
    if (!properties) return false;
    auto *const props = static_cast<cIFragmentPropertiesFlagsView *>(properties);
    if (!(mAges & props->GetAges()) || !(mGenders & props->GetGenders()) || !(mStyles & props->GetStyles()))
        return false;
    // GetFlags() is called twice here to match the original's exact virtual call sequence (checked by CASSystem tests).
    if (mFlags && props->GetFlags() && !(mFlags & props->GetFlags())) return false;
    return true;
}

bool cTSAGSFragFilter::AcceptFragment(cIGZUnknown *fragment)
{
    auto *const frag = static_cast<cISimFragmentFullView *>(fragment);
    if (!mAllowCustom && frag->GetLayer() == 0) return false;
    const SkinKey *const key = frag->GetOutfitKey();
    if (SeenBefore(key)) return false;
    cRZAutoRefCount<cIGZUnknown> properties;
    return LoadFor(key, kPropertiesIid, properties) && AcceptProperties(properties.Get());
}

bool cTSAGSFragFilter::AcceptItemAt(const CASItem *item, unsigned ref, bool customTest)
{
    cIGZUnknown *const fragment = item->refs[CASItem::kRefFragment].Get();
    cIGZUnknown *const resource = item->refs[ref].Get();
    if (!fragment || !resource) return false;
    if (customTest && !mAllowCustom && item->flag) return false;
    if (SeenBefore(static_cast<cISimFragmentFullView *>(fragment)->GetOutfitKey())) return false;
    return AcceptProperties(static_cast<cIHasPropertiesView *>(resource)->GetProperties());
}

bool cTSAGSFragFilter::AcceptOfType(cIGZUnknown *fragment, uint32_t type)
{
    return fragment && static_cast<cISimFragmentFullView *>(fragment)->GetOutfitKey()->type == type &&
           AcceptFragment(fragment);
}

bool __fastcall CASFilterAdapters::AcceptFragment(cTSAGSFragFilter *self, void *, cIGZUnknown *fragment)
{
    return self->AcceptFragment(fragment);
}

bool cTSArchetypesFragFilter::Accept(cIGZUnknown *fragment) { return AcceptOfType(fragment, kTypeArchetype); }
bool cTSArchetypesFragFilter::AcceptItem(const CASItem *item) { return AcceptItemAt(item, CASItem::kRefArchetype, false); }
bool cTSModifierFragFilter::Accept(cIGZUnknown *fragment) { return AcceptOfType(fragment, kTypeModifier); }
bool cTSModifierFragFilter::AcceptItem(const CASItem *item) { return AcceptItemAt(item, CASItem::kRefModifier, false); }
bool cTSSkinTonesFragFilter::Accept(cIGZUnknown *fragment) { return AcceptOfType(fragment, kTypeSkinTone); }
bool cTSSkinTonesFragFilter::AcceptItem(const CASItem *item) { return AcceptItemAt(item, CASItem::kRefSkinTone, true); }
bool cTSBodyOptionsFragFilter::Accept(cIGZUnknown *fragment) { return AcceptOfType(fragment, kTypeBodyOptions); }
bool cTSBodyOptionsFragFilter::AcceptItem(const CASItem *item) { return AcceptItemAt(item, CASItem::kRefBodyOptions, true); }

// ---- cTSSpecialOutfitFragFilter ----

namespace {
const SkinKey *AsSkinKey(const cGZPersistResourceKey *key) { return reinterpret_cast<const SkinKey *>(key); }

// A skin goes with any tone when it names none.
bool FitsTone(const cGZPersistResourceKey *tone, const SkinKey &wanted)
{
    return IsZeroKey(AsSkinKey(tone)) || SameKey(AsSkinKey(tone), &wanted);
}
} // namespace

cTSSpecialOutfitFragFilter::cTSSpecialOutfitFragFilter(const SkinKey &bin, cITSSimOutfitData *outfit, bool matchSkinTone)
    : cTSAGSFragFilter(outfit->GetAges(), outfit->GetGenders(), outfit->GetSpecies(), 0, true), mBin(bin),
      mParts(outfit->GetAllowedParts()), mSkinTone(*AsSkinKey(outfit->GetSkinTone())),
      mHairTone(*AsSkinKey(outfit->GetHairTone())), mMatchSkinTone(matchSkinTone)
{
}

bool cTSSpecialOutfitFragFilter::Accept(cIGZUnknown *fragment)
{
    return SameKey(AsSkinKey(&static_cast<cITSSimFragment *>(fragment)->GetBinKey()), &mBin) && AcceptFragment(fragment);
}

bool cTSSpecialOutfitFragFilter::AcceptItem(const CASItem *item)
{
    auto *const fragment = static_cast<cITSSimFragment *>(item->refs[CASItem::kRefFragment].Get());
    if (!fragment || !SameKey(AsSkinKey(&fragment->GetBinKey()), &mBin)) return false;
    if (!mAllowCustom && item->flag) return false;
    if (SeenBefore(AsSkinKey(&fragment->GetObjectKey()))) return false;
    // The item's resource, whichever it has; an overlay is its own property set, the others hand theirs out.
    for (const CASItem::RefSlot slot : {CASItem::kRefArchetype, CASItem::kRefBodyOptions, CASItem::kRefSkinToneAlt,
                                        CASItem::kRefModifier, CASItem::kRefOverlay, CASItem::kRefBinSkin, CASItem::kRefSkinTone}) {
        cIGZUnknown *const resource = item->refs[slot].Get();
        if (!resource) continue;
        return AcceptProperties(slot == CASItem::kRefOverlay ? resource : static_cast<cIHasPropertiesView *>(resource)->GetProperties());
    }
    return false;
}

template <class Entry> bool cTSSpecialOutfitFragFilter::FitsTones(cITSSkinEntryBase *skin) const
{
    cRZAutoRefCount<Entry> entry;
    skin->QueryInterface(Entry::kInterfaceId, entry.AsPPVoid());
    return entry && (!mMatchSkinTone || FitsTone(entry->GetSkinTone(), mSkinTone)) && FitsTone(entry->GetHairTone(), mHairTone);
}

bool cTSSpecialOutfitFragFilter::AcceptProperties(cIGZUnknown *properties)
{
    if (!cTSAGSFragFilter::AcceptProperties(properties)) return false;
    auto *const skin = static_cast<cITSSkinEntryBase *>(properties);
    if (mParts && skin->GetParts() && !(mParts & skin->GetParts())) return false;
    switch (skin->GetSkinType()) {
    case cTSSkinEntry::kSkinTypeSkin: return FitsTones<cITSSkinEntry>(skin);
    case cTSTextureOverlayEntry::kSkinTypeTextureOverlay: return FitsTones<cITSTextureOverlayEntry>(skin);
    case cTSMeshOverlayEntry::kSkinTypeMeshOverlay: return FitsTones<cITSMeshOverlayEntry>(skin);
    default: return true;
    }
}

// ---- cTSBinSkinFragFilter ----

bool cTSBinSkinFragFilter::Accept(cIGZUnknown *fragment)
{
    if (!fragment) return false;
    auto *const frag = static_cast<cISimFragmentFullView *>(fragment);
    if (!mAllowCustom && frag->GetLayer() == 0) return false;
    const SkinKey *const key = frag->GetOutfitKey();
    if (key->type != kTypeBinSkin || SeenBefore(key)) return false;
    cRZAutoRefCount<cIGZUnknown> part;
    return LoadFor(key, kPartIid, part) && part && MatchesPart(part.Get());
}

bool cTSBinSkinFragFilter::AcceptItem(const CASItem *item)
{
    cIGZUnknown *const fragment = item->refs[CASItem::kRefFragment].Get();
    cIGZUnknown *const part = item->refs[CASItem::kRefBinSkin].Get();
    if (!fragment || !part) return false;
    if (!mAllowCustom && item->flag) return false;
    if (SeenBefore(static_cast<cISimFragmentFullView *>(fragment)->GetOutfitKey())) return false;
    return MatchesPart(part);
}

bool cTSBinSkinFragFilter::MatchesPart(cIGZUnknown *part)
{
    if (!part) return false;
    auto *const skinPart = static_cast<cIBinSkinPartView *>(part);
    // GetProperties() is intentionally re-queried on each access to match the original's virtual call sequence
    // (verified by CASSystem_Run / CASSystem_Refresh / CASSystem_EditorQuery).
    const auto properties = [&] { return skinPart->GetProperties(); };
    const uint32_t flags = properties()->GetFlags();
    if (!(mAges & properties()->GetAges()) || !(mGenders & properties()->GetGenders())) return false;
    // A key given must be the part's, unless the part has the zero key there.
    if (mKeyA && !IsZeroKey(skinPart->GetKeyA()) && !SameKey(mKeyA, skinPart->GetKeyA())) return false;
    if (mKeyB && !IsZeroKey(skinPart->GetKeyB()) && !SameKey(mKeyB, skinPart->GetKeyB())) return false;
    if (properties()->GetStyles() && !(mStyles & properties()->GetStyles())) return false;
    if (properties()->GetCategories() && !(mCategories & properties()->GetCategories())) return false;
    if (skinPart->GetParts() && !(mParts & skinPart->GetParts())) return false;
    if ((mAllowedFlags & flags) != flags) return false;
    if (mKeyC && !SameKey(mKeyC, properties()->GetKey())) return false;
    return true;
}

// ---- the overlay filters ----

void cTSOutfitDataFragmentFilterBase::SetDropDuplicates(bool drop)
{
    mDropDuplicates = drop;
    if (!drop) mSeen.clear();
}

bool cTSOutfitDataFragmentFilterBase::Matches(uint32_t ages, uint32_t genders, uint32_t styles, uint32_t parts,
                                              uint32_t flags, const SkinKey *keyA, const SkinKey *keyB)
{
    if ((mTests & kTestAges) && (mAges & ages) != mAges) return false;
    if ((mTests & kTestGenders) && (mGenders & genders) != mGenders) return false;
    if ((mTests & kTestStyles) && (mStyles & styles) != mStyles) return false;
    if ((mTests & kTestParts) && (mParts & parts) != mParts) return false;
    if ((mTests & kTestFlags) && mFlags && (mFlags & flags) != flags) return false;
    if ((mTests & kTestKeyA) && !IsZeroKey(keyA) && !SameKey(keyA, &mKeyA)) return false;
    if ((mTests & kTestKeyB) && !IsZeroKey(keyB) && !SameKey(keyB, &mKeyB)) return false;
    return true;
}

namespace {
// The mesh and texture filters' shape: a fragment of the key type, not seen, whose resource of `iid` loads; then the
// resource's property set (its slot 3) and its own values, handed to Matches.
template <typename OverlayView>
bool AcceptOverlay(cTSOutfitDataFragmentFilterBase &filter, cIGZUnknown *fragment, uint32_t type, uint32_t iid)
{
    const SkinKey *const key = static_cast<cISimFragmentFullView *>(fragment)->GetOutfitKey();
    if (key->type != type || filter.Seen(key)) return false;
    cRZAutoRefCount<cIGZUnknown> resource;
    if (!LoadFor(key, iid, resource)) return false;
    // The original reads the resource without a null test (0xb649d9 / 0xb64b89).
    OverlayView *const overlay = static_cast<OverlayView *>(resource.Get());
    // GetProperties() is intentionally called four times to match the original's virtual call sequence.
    cIFragmentPropertiesFlagsView *const forFlags = overlay->GetProperties();
    cIFragmentPropertiesFlagsView *const forStyles = overlay->GetProperties();
    cIFragmentPropertiesFlagsView *const forGenders = overlay->GetProperties();
    cIFragmentPropertiesFlagsView *const forAges = overlay->GetProperties();
    const SkinKey *const keyB = overlay->GetKeyB();
    const SkinKey *const keyA = overlay->GetKeyA();
    const uint32_t flags = forFlags->GetCategories();
    const uint32_t parts = overlay->GetParts();
    const uint32_t styles = forStyles->GetStyles();
    const uint32_t genders = forGenders->GetGenders();
    const uint32_t ages = forAges->GetAges();
    return filter.Matches(ages, genders, styles, parts, flags, keyA, keyB);
}
} // namespace

bool cTSMeshOverlayFragmentFilter::Accept(cIGZUnknown *fragment)
{
    return AcceptOverlay<cIMeshOverlayFullView>(*this, fragment, kTypeMeshOverlay, kMeshIid);
}

bool cTSTextureOverlayFragmentFilter::Accept(cIGZUnknown *fragment)
{
    return AcceptOverlay<cITextureOverlayFullView>(*this, fragment, kTypeTextureOverlay, kTextureIid);
}

bool __fastcall CASFilterAdapters::MeshAccept(cTSMeshOverlayFragmentFilter *self, void *, cIGZUnknown *fragment)
{
    return self->cTSMeshOverlayFragmentFilter::Accept(fragment);
}

cTSOverlayFragmentFilter::cTSOverlayFragmentFilter()
{
    mTexture.SetDropDuplicates(false);
    mMesh.SetDropDuplicates(false);
}

void cTSOverlayFragmentFilter::Prepare()
{
    for (cTSOutfitDataFragmentFilterBase *part : {static_cast<cTSOutfitDataFragmentFilterBase *>(&mTexture),
                                                  static_cast<cTSOutfitDataFragmentFilterBase *>(&mMesh)}) {
        part->mAges = mAges;
        part->mGenders = mGenders;
        part->mParts = mParts;
        part->mKeyA = mKeyA;
        part->mKeyB = mKeyB;
        part->mTests = mTests;
    }
}

bool cTSOverlayFragmentFilter::Accept(cIGZUnknown *fragment)
{
    if (!mPrepared) {
        Prepare();
        mPrepared = true;
    }
    const SkinKey *const key = static_cast<cISimFragmentFullView *>(fragment)->GetOutfitKey();
    if (SeenBefore(key)) return false;
    if (key->type == kTypeMeshOverlay) return mMesh.Accept(fragment);
    if (key->type == kTypeTextureOverlay) return mTexture.Accept(fragment);
    return false;
}

// ---- cTSCosmeticsFragFilter ----

cTSCosmeticsFragFilter::cTSCosmeticsFragFilter(uint32_t ages, uint32_t genders, uint32_t styles, const SkinKey *keyB,
                                               const SkinKey *keyA, const SkinKey *keyC, uint32_t parts, uint32_t flags)
    : mCosmeticStyles(styles), mAllowedFlags(flags), mKeyC(keyC)
{
    mAges = ages;
    mGenders = genders;
    mParts = parts;
    if (keyA) mKeyA = *keyA;
    if (keyB) mKeyB = *keyB;
    mTests = 0;
}

bool cTSCosmeticsFragFilter::Accept(cIGZUnknown *fragment)
{
    if (!fragment) return false;
    auto *const frag = static_cast<cISimFragmentFullView *>(fragment);
    if (!mAllowCustom && frag->GetLayer() == 0) return false;
    if (!cTSOverlayFragmentFilter::Accept(fragment)) return false;
    cRZAutoRefCount<cIGZUnknown> properties;
    const SkinKey *const key = frag->GetOutfitKey();
    return LoadFor(key, kPropertiesIid, properties) && properties && MatchesProperties(properties.Get());
}

bool cTSCosmeticsFragFilter::AcceptItem(const CASItem *item)
{
    cIGZUnknown *const fragment = item->refs[CASItem::kRefFragment].Get();
    cIGZUnknown *const properties = item->refs[CASItem::kRefOverlay].Get();
    if (!fragment || !properties) return false;
    if (!mAllowCustom && item->flag) return false;
    if (SeenBefore(static_cast<cISimFragmentFullView *>(fragment)->GetOutfitKey())) return false;
    return MatchesProperties(properties);
}

bool cTSCosmeticsFragFilter::MatchesProperties(cIGZUnknown *properties)
{
    if (!properties) return false;
    auto *const props = static_cast<cIFragmentPropertiesFlagsView *>(properties);
    if (!(mAges & props->GetAges()) || !(mGenders & props->GetGenders())) return false;
    if (mCosmeticStyles && props->GetStyles() && !(mCosmeticStyles & props->GetStyles())) return false;
    if (mAllowedFlags && props->GetFlags() && (~mAllowedFlags & props->GetFlags())) return false;
    // The texture face, else the mesh face (released in that order's reverse).
    cRZAutoRefCount<cIGZUnknown> texture, mesh;
    if (!properties->QueryInterface(kTextureIid, texture.AsPPVoid()) &&
        !properties->QueryInterface(kMeshIid, mesh.AsPPVoid()))
        return false;
    const auto keyB = [&] {
        return mesh ? static_cast<cIMeshOverlayFullView *>(mesh.Get())->GetKeyB()
                    : static_cast<cITextureOverlayFullView *>(texture.Get())->GetKeyB();
    };
    const auto keyA = [&] {
        return mesh ? static_cast<cIMeshOverlayFullView *>(mesh.Get())->GetKeyA()
                    : static_cast<cITextureOverlayFullView *>(texture.Get())->GetKeyA();
    };
    if (!IsZeroKey(&mKeyB)) {
        const SkinKey *const k = keyB();
        if (!IsZeroKey(k) && !SameKey(&mKeyB, k)) return false;
    }
    if (!IsZeroKey(&mKeyA)) {
        const SkinKey *const k = keyA();
        if (!IsZeroKey(k) && !SameKey(&mKeyA, k)) return false;
    }
    if (mKeyC) {
        const SkinKey *const k = mesh ? static_cast<cIMeshOverlayFullView *>(mesh.Get())->GetKeyC()
                                      : static_cast<cITextureOverlayFullView *>(texture.Get())->GetKeyC();
        if (!SameKey(mKeyC, k)) return false;
    }
    if (mParts) {
        const uint16_t parts = mesh ? static_cast<cIMeshOverlayFullView *>(mesh.Get())->GetParts()
                                    : static_cast<cITextureOverlayFullView *>(texture.Get())->GetParts();
        if (parts && !(mParts & parts)) return false;
    }
    return true;
}

} // namespace nTSCASCore
