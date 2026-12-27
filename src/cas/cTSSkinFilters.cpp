#include "cas/cTSSkinFilters.h"

#include "cas/cTSMeshOverlayEntry.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cITSSimOutfitData.h"

#include <cstring>
#include <new>

namespace nTSCASCore {

namespace {

bool SameKey(const cGZPersistResourceKey &a, const cGZPersistResourceKey &b)
{
    return std::memcmp(&a, &b, sizeof(cGZPersistResourceKey)) == 0;
}
bool IsZeroKey(const cGZPersistResourceKey &key) { return SameKey(key, *GetZeroResourceKey()); }


cITSSkinEntry *EntryOf(cISkinPartFull *skin) { return reinterpret_cast<cITSSkinEntry *>(skin); }

} // namespace

// ---- cTSCommonSkinFilterBase ------------------------------------------------------------------------------------------

cTSCommonSkinFilterBase::cTSCommonSkinFilterBase()
    : mCriteria(0), mSpecies(0), mAges(0), mGenders(0), mParts(0), mRequiredFlags(0), mExcludedFlags(0), mFamily{}
{
}

cTSCommonSkinFilterBase::~cTSCommonSkinFilterBase() {}

void cTSCommonSkinFilterBase::MatchOutfit(ifaces::cITSSimOutfitData *outfit)
{
    if (outfit == nullptr) return;
    SetSpecies(outfit->Dword50OrOne());
    SetAges(outfit->GetAges());
    SetGenders(outfit->GetGenders());
}

void cTSCommonSkinFilterBase::Reset()
{
    mCriteria = 0;
    mSpecies = 0;
    mAges = 0;
    mGenders = 0;
    mParts = 0;
    mRequiredFlags = 0;
    mExcludedFlags = 0;
    mFamily = *GetZeroResourceKey();
    mName.mString.clear();
}

void cTSCommonSkinFilterBase::SetCriteria(uint32_t bits, bool on)
{
    if (on) {
        mCriteria |= bits;
    } else {
        mCriteria &= ~bits;
    }
}

void cTSCommonSkinFilterBase::SetSpecies(uint32_t mask)
{
    mSpecies = mask;
    SetCriteria(kSpecies, true);
}

void cTSCommonSkinFilterBase::SetAges(uint32_t mask)
{
    mAges = mask;
    SetCriteria(kAges, true);
}

void cTSCommonSkinFilterBase::SetGenders(uint32_t mask)
{
    mGenders = mask;
    SetCriteria(kGenders, true);
}

void cTSCommonSkinFilterBase::SetFamily(const cGZPersistResourceKey &family)
{
    mFamily = family;
    SetCriteria(kFamily, true);
}

void cTSCommonSkinFilterBase::SetParts(uint32_t mask)
{
    mParts = mask;
    SetCriteria(kParts, mask != 0);
}

void cTSCommonSkinFilterBase::SetRequiredFlags(uint32_t flags)
{
    mRequiredFlags = flags;
    SetCriteria(kRequiredFlags, flags != 0);
}

void cTSCommonSkinFilterBase::SetExcludedFlags(uint32_t flags)
{
    mExcludedFlags = flags;
    SetCriteria(kExcludedFlags, flags != 0);
}

void cTSCommonSkinFilterBase::SetName(const char *name)
{
    mName.FromChar(name);
    SetCriteria(kName, !mName.IsEmpty());
}

bool cTSCommonSkinFilterBase::MatchesParts(uint32_t parts) const { return !Has(kParts) || MasksOverlap(mParts, parts); }

bool cTSCommonSkinFilterBase::HasRequiredFlags(uint32_t flags) const
{
    return !Has(kRequiredFlags) || (mRequiredFlags & flags) == mRequiredFlags;
}

bool cTSCommonSkinFilterBase::HasNoExcludedFlags(uint32_t flags) const
{
    return !Has(kExcludedFlags) || (mExcludedFlags & flags) == 0;
}

bool cTSCommonSkinFilterBase::MatchesFamily(const cGZPersistResourceKey &family) const
{
    return !Has(kFamily) || SameKey(mFamily, family);
}

bool cTSCommonSkinFilterBase::MatchesName(const char *name) const { return !Has(kName) || mName.IsEqual(name, false); }

bool cTSCommonSkinFilterBase::MasksOverlap(uint32_t a, uint32_t b) const { return a == 0 || b == 0 || (a & b) != 0; }

bool cTSCommonSkinFilterBase::KeysMatch(const cGZPersistResourceKey &a, const cGZPersistResourceKey &b) const
{
    return IsZeroKey(a) || IsZeroKey(b) || SameKey(a, b);
}

bool cTSCommonSkinFilterBase::MatchesEntry(cITSSkinEntryBase *entry) const
{
    // The original asks the entry for its species, age and gender whether or not they are criteria.
    const uint32_t species = entry->GetSpecies();
    if (Has(kSpecies) && (mSpecies & species) == 0) return false;
    const uint32_t age = entry->GetAge();
    if (Has(kAges) && (mAges & age) == 0) return false;
    const uint32_t gender = entry->GetGender();
    if (Has(kGenders) && (mGenders & gender) == 0) return false;
    return MatchesParts(entry->GetParts()) && HasRequiredFlags(entry->GetFlags()) && HasNoExcludedFlags(entry->GetFlags()) &&
           MatchesFamily(*entry->GetFamily()) && MatchesName(entry->GetName());
}

// ---- cTSSkinBaseFilter ------------------------------------------------------------------------------------------------

cTSSkinBaseFilter::cTSSkinBaseFilter() {}

bool cTSSkinBaseFilter::QueryInterface(uint32_t iid, void **out)
{
    if (out != nullptr && iid == cITSSkinBaseFilter::kInterfaceId) {
        *out = static_cast<cITSSkinBaseFilter *>(this);
        AddRef();
        return true;
    }
    return cRZUnknown::QueryInterface(iid, out);
}

uint32_t cTSSkinBaseFilter::AddRef() { return cRZUnknown::AddRef(); }
uint32_t cTSSkinBaseFilter::Release() { return cRZUnknown::Release(); }

bool cTSSkinBaseFilter::Accept(cITSSkinEntryBase *entry) { return entry != nullptr && MatchesEntry(entry); }

// ---- cTSOverlayFilter -------------------------------------------------------------------------------------------------

cTSOverlayFilter::cTSOverlayFilter() : mSkinTone{}, mHairTone{} {}

void cTSOverlayFilter::Reset()
{
    cTSSkinBaseFilter::Reset();
    mSkinTone = *GetZeroResourceKey();
    mHairTone = *GetZeroResourceKey();
}

void cTSOverlayFilter::SetSkinTone(const cGZPersistResourceKey &tone) { mSkinTone = tone; }
void cTSOverlayFilter::SetHairTone(const cGZPersistResourceKey &tone) { mHairTone = tone; }

bool cTSOverlayFilter::Accept(cITSSkinEntryBase *entry)
{
    if (!cTSSkinBaseFilter::Accept(entry)) return false;
    // Overlays must have the filter's tones; entries of the other types have none to compare.
    switch (entry->GetSkinType()) {
    case cTSTextureOverlayEntry::kSkinTypeTextureOverlay: {
        cRZAutoRefCount<cITSTextureOverlayEntry> overlay;
        entry->QueryInterface(cITSTextureOverlayEntry::kInterfaceId, overlay.AsPPVoid());
        return overlay && KeysMatch(mSkinTone, *overlay->GetSkinTone()) && KeysMatch(mHairTone, *overlay->GetHairTone());
    }
    case cTSMeshOverlayEntry::kSkinTypeMeshOverlay: {
        cRZAutoRefCount<cITSMeshOverlayEntry> overlay;
        entry->QueryInterface(cITSMeshOverlayEntry::kInterfaceId, overlay.AsPPVoid());
        return overlay && KeysMatch(mSkinTone, *overlay->GetSkinTone()) && KeysMatch(mHairTone, *overlay->GetHairTone());
    }
    default: return true;
    }
}

// ---- cTSSkinFilter ----------------------------------------------------------------------------------------------------

cTSSkinFilter::cTSSkinFilter(uint32_t parts) : mCategory(0), mSkinTone{}, mHairTone{} { SetParts(parts); }

bool cTSSkinFilter::QueryInterface(uint32_t iid, void **out)
{
    if (out != nullptr && iid == kSkinFilterInterfaceId) {
        *out = static_cast<cITSSkinFilter *>(this);
        AddRef();
        return true;
    }
    return cRZUnknown::QueryInterface(iid, out);
}

uint32_t cTSSkinFilter::AddRef() { return cRZUnknown::AddRef(); }
uint32_t cTSSkinFilter::Release() { return cRZUnknown::Release(); }

void cTSSkinFilter::MatchOutfit(ifaces::cITSSimOutfitData *outfit)
{
    cTSCommonSkinFilterBase::MatchOutfit(outfit);
    if (outfit == nullptr) return;
    SetSkinTone(*outfit->GetSkinTone());
    SetHairTone(*outfit->GetHairTone());
}

void cTSSkinFilter::Reset()
{
    cTSCommonSkinFilterBase::Reset();
    mCategory = 0;
    mSkinTone = *GetZeroResourceKey();
    mHairTone = *GetZeroResourceKey();
}

void cTSSkinFilter::SetCategory(uint32_t mask)
{
    mCategory = mask;
    SetCriteria(kCategory, mask != 0);
}

void cTSSkinFilter::SetSkinTone(const cGZPersistResourceKey &tone)
{
    mSkinTone = tone;
    SetCriteria(kSkinTone, !IsZeroKey(mSkinTone));
}

void cTSSkinFilter::SetHairTone(const cGZPersistResourceKey &tone)
{
    mHairTone = tone;
    SetCriteria(kHairTone, !IsZeroKey(mHairTone));
}

bool cTSSkinFilter::Accept(cISkinPartFull *skin)
{
    if (skin == nullptr) return false;
    cITSSkinEntry *const entry = EntryOf(skin);
    if (!MatchesEntry(entry->GetSkinEntryBase())) return false;
    if (Has(kCategory) && !MasksOverlap(mCategory, entry->GetCategory())) return false;
    if (Has(kSkinTone) && !KeysMatch(mSkinTone, *entry->GetSkinTone())) return false;
    return !Has(kHairTone) || KeysMatch(mHairTone, *entry->GetHairTone());
}

uint32_t cTSSkinFilter::GetCategoryMask() { return mParts; }

// ---- cTSOutfitMatchSkinFilter -----------------------------------------------------------------------------------------

cTSOutfitMatchSkinFilter::cTSOutfitMatchSkinFilter(ifaces::cITSSimOutfitData *outfit, uint32_t parts, uint32_t category)
    : cTSSkinFilter(parts), mRequireFlag4(false)
{
    cTSSkinFilter::MatchOutfit(outfit);
    SetCategory(category);
}

bool cTSOutfitMatchSkinFilter::Accept(cISkinPartFull *skin)
{
    constexpr uint32_t kNeverMatchedFlags = 0x9;
    if (!cTSSkinFilter::Accept(skin)) return false;
    const uint32_t flags = EntryOf(skin)->GetSkinEntryBase()->GetFlags();
    if ((flags & kNeverMatchedFlags) != 0) return false;
    return !mRequireFlag4 || (flags & 4) != 0;
}

// ---- adapters ---------------------------------------------------------------------------------------------------------

using A = cTSSkinFilterAdapters;

cTSCommonSkinFilterBase *__fastcall A::ConstructCommon(void *memory, void *) { return ::new (memory) cTSCommonSkinFilterBase; }
cTSSkinBaseFilter *__fastcall A::ConstructSkinBase(void *memory, void *) { return ::new (memory) cTSSkinBaseFilter; }
cTSOverlayFilter *__fastcall A::ConstructOverlay(void *memory, void *) { return ::new (memory) cTSOverlayFilter; }
cTSSkinFilter *__fastcall A::ConstructSkin(void *memory, void *, uint32_t parts) { return ::new (memory) cTSSkinFilter(parts); }
cTSOutfitMatchSkinFilter *__fastcall A::ConstructOutfitMatch(void *memory, void *, ifaces::cITSSimOutfitData *outfit,
                                                             uint32_t parts, uint32_t category)
{
    return ::new (memory) cTSOutfitMatchSkinFilter(outfit, parts, category);
}

void __fastcall A::DestructCommon(cTSCommonSkinFilterBase *self, void *)
{
    self->cTSCommonSkinFilterBase::~cTSCommonSkinFilterBase();
}
void *__fastcall A::DeleteCommon(cTSCommonSkinFilterBase *self, void *, uint32_t flags)
{
    self->cTSCommonSkinFilterBase::~cTSCommonSkinFilterBase();
    if (flags & 1) ::operator delete(self, sizeof(cTSCommonSkinFilterBase));
    return self;
}
void *__fastcall A::DeleteSkinBase(cTSSkinBaseFilter *self, void *, uint32_t flags)
{
    self->cTSSkinBaseFilter::~cTSSkinBaseFilter();
    if (flags & 1) ::operator delete(self, sizeof(cTSSkinBaseFilter));
    return self;
}
void *__fastcall A::DeleteOverlay(cTSOverlayFilter *self, void *, uint32_t flags)
{
    self->cTSOverlayFilter::~cTSOverlayFilter();
    if (flags & 1) ::operator delete(self, sizeof(cTSOverlayFilter));
    return self;
}
void *__fastcall A::DeleteSkin(cTSSkinFilter *self, void *, uint32_t flags)
{
    self->cTSSkinFilter::~cTSSkinFilter();
    if (flags & 1) ::operator delete(self, sizeof(cTSSkinFilter));
    return self;
}

bool __fastcall A::SkinBaseQueryInterface(cTSSkinBaseFilter *self, void *, uint32_t iid, void **out)
{
    return self->cTSSkinBaseFilter::QueryInterface(iid, out);
}
bool __fastcall A::SkinQueryInterface(cTSSkinFilter *self, void *, uint32_t iid, void **out)
{
    return self->cTSSkinFilter::QueryInterface(iid, out);
}
void __fastcall A::CommonMatchOutfit(cTSCommonSkinFilterBase *self, void *, ifaces::cITSSimOutfitData *outfit)
{
    self->cTSCommonSkinFilterBase::MatchOutfit(outfit);
}
void __fastcall A::SkinMatchOutfit(cTSSkinFilter *self, void *, ifaces::cITSSimOutfitData *outfit)
{
    self->cTSSkinFilter::MatchOutfit(outfit);
}
void __fastcall A::CommonReset(cTSCommonSkinFilterBase *self, void *) { self->cTSCommonSkinFilterBase::Reset(); }
void __fastcall A::OverlayReset(cTSOverlayFilter *self, void *) { self->cTSOverlayFilter::Reset(); }
void __fastcall A::SkinReset(cTSSkinFilter *self, void *) { self->cTSSkinFilter::Reset(); }

bool __fastcall A::SkinBaseAccept(cITSSkinBaseFilter *face, void *, cITSSkinEntryBase *entry)
{
    return static_cast<cTSSkinBaseFilter *>(face)->cTSSkinBaseFilter::Accept(entry);
}
bool __fastcall A::OverlayAccept(cITSSkinBaseFilter *face, void *, cITSSkinEntryBase *entry)
{
    return static_cast<cTSOverlayFilter *>(face)->cTSOverlayFilter::Accept(entry);
}
bool __fastcall A::SkinAccept(cITSSkinFilter *face, void *, cISkinPartFull *skin)
{
    return static_cast<cTSSkinFilter *>(face)->cTSSkinFilter::Accept(skin);
}
bool __fastcall A::OutfitMatchAccept(cITSSkinFilter *face, void *, cISkinPartFull *skin)
{
    return static_cast<cTSOutfitMatchSkinFilter *>(face)->cTSOutfitMatchSkinFilter::Accept(skin);
}

} // namespace nTSCASCore
