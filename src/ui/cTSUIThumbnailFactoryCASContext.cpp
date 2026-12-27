// cTSUIThumbnailFactoryCASContext (src/ui/cTSUIThumbnailFactoryCASContext.h).
#include "ui/cTSUIThumbnailFactoryCASContext.h"

#include "cas/AgeBits.h"
#include "game/owned.h"

#pragma comment(linker, "/alternatename:_ts2_cTSUIThumbnailFactoryCASContext_vftable=??_7cTSUIThumbnailFactoryCASContext@@6B@")

extern "C" const OwnedVTable ts2_cTSUIThumbnailFactoryCASContext_vftable;
const void *cTSUIThumbnailFactoryCASContext::OwnVTable() { return &ts2_cTSUIThumbnailFactoryCASContext_vftable; }

cITSUIThumbnailFactoryCASContext *__cdecl cTSUIThumbnailFactoryCASContext::Create()
{
    return new cTSUIThumbnailFactoryCASContext;
}

cTSUIThumbnailFactoryCASContext::cTSUIThumbnailFactoryCASContext() {}

cTSUIThumbnailFactoryCASContext::~cTSUIThumbnailFactoryCASContext() noexcept {}

bool cTSUIThumbnailFactoryCASContext::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSUIThumbnailFactoryCASContext::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

void cTSUIThumbnailFactoryCASContext::SetOutfit(nTSCASCore::cITSSimOutfitData *outfit)
{
    mOutfit.Assign(outfit);
    if (!mOutfit) return;
    SetSpecies(SpeciesFlagsToCode(mOutfit->GetSpecies()));
    SetAge(AgeFlagsToCode(mOutfit->GetAges()));
    SetGender(GenderFlagsToCode(mOutfit->GetGenders()));
    SetSkinTone(mOutfit->GetSkinTone());
    SetHairTone(mOutfit->GetHairTone());
    SetCategory(mOutfit->GetActiveCategory());
}

void cTSUIThumbnailFactoryCASContext::SetMorphName(const char *name)
{
    if (name) mMorphName.mString = name;
}

uint64_t cTSUIThumbnailFactoryCASContext::GetThumbnailId()
{
    return static_cast<uint64_t>(mCacheKey.resource) << 32 | mCacheKey.instance;
}

void cTSUIThumbnailFactoryCASContext::SetThumbnailId(uint64_t id)
{
    mCacheKey.instance = static_cast<uint32_t>(id);
    mCacheKey.resource = static_cast<uint32_t>(id >> 32);
}

uint32_t cTSUIThumbnailFactoryCASContext::GetDefaultParts(uint32_t mask) { return mDefaultParts.Get(mask); }

void cTSUIThumbnailFactoryCASContext::SetDefaultParts(uint32_t mask, uint32_t choice) { mDefaultParts.Set(mask, choice); }

uint32_t cTSUIThumbnailFactoryCASContext::DefaultPartChoices::Get(uint32_t mask) const
{
    if ((mMade & mask) == 0) return caspicture::kDefaultPartsIfFaceless;
    return (mWanted & mask) != 0 ? caspicture::kWithDefaultParts : caspicture::kWithoutDefaultParts;
}

void cTSUIThumbnailFactoryCASContext::DefaultPartChoices::Set(uint32_t mask, uint32_t choice)
{
    switch (choice) {
    case caspicture::kWithoutDefaultParts:
        mWanted &= ~mask;
        mMade |= mask;
        break;
    case caspicture::kWithDefaultParts:
        mWanted |= mask;
        mMade |= mask;
        break;
    case caspicture::kDefaultPartsIfFaceless:
        mWanted &= ~mask;
        mMade &= ~mask;
        break;
    default: break;
    }
}
