// The filters of Create-a-Sim's panels of hair and clothes (src/ui/CASPartFilters.h).
#include "ui/CASPartFilters.h"

#include "cas/cTSCASBodyPartSystem.h" // PartKindBit, PartSubKindCode
#include "cas/cTSSimOutfitData.h" // kCategorySkinTone
#include "cas/cTSSkinEntry.h"
#include "ui/ClothingDialogShared.h" // SameKey

namespace nTSUICAS {
namespace {

using nTSCASCore::CASItem;
using nTSCASCore::cITSSkinEntry;

cITSSkinEntry *SkinOf(const CASItem &item) { return static_cast<cITSSkinEntry *>(item.refs[CASItem::kRefBinSkin].Get()); }

} // namespace

bool cTSFragmentFilterBase::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSFragmentFilter::kIid) return cRZUnknown::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSFragmentFilter *>(this);
    AddRef();
    return true;
}

bool cTSClothingFilter::Accept(const CASItem *item)
{
    cITSSkinEntry *const skin = SkinOf(*item);
    return skin && (skin->GetCategory() & nTSCASCore::kCategorySkinTone) == 0;
}

bool cTSHairFilter::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIid) return cTSFragmentFilterBase::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

bool cTSHairFilter::Accept(const CASItem *item)
{
    cITSSkinEntry *const skin = SkinOf(*item);
    if (!skin) return false;
    if (!mOnlyCustom) return true;
    const cGZPersistResourceKey &tone = *skin->GetHairTone();
    if (clothing::SameKey(tone, kDyedTone)) return mShowsDyed;
    if (clothing::IsZeroKey(tone)) return false;
    nTSCASCore::SkinKey color;
    nTSCASCore::HairColorKey(&color, mAges, mGenders, clothing::AsSkinKey(&tone));
    return !clothing::SameKey(tone, *As<cGZPersistResourceKey>(&color));
}

void cTSHairFilter::SetAge(uint32_t code) { mAges = nTSCASCore::PartKindBit(code); }

void cTSHairFilter::SetGender(uint32_t code) { mGenders = nTSCASCore::PartSubKindCode(code); }

bool __fastcall CASPartFilterAdapters::QueryBaseInterface(cTSFragmentFilterBase *self, void *, uint32_t riid, void **ppv)
{
    return self->cTSFragmentFilterBase::QueryInterface(riid, ppv);
}

bool __fastcall CASPartFilterAdapters::QueryHairInterface(cTSHairFilter *self, void *, uint32_t riid, void **ppv)
{
    return self->cTSHairFilter::QueryInterface(riid, ppv);
}

} // namespace nTSUICAS
