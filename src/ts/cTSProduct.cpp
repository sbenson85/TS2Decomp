#include "ts/cTSProduct.h"

#include "ts/cTSString.h"

// The compiler's constructors and destructors for the hook table.
#pragma comment(linker, "/alternatename:_AN_cITSProduct32BitGUID_Constructor=??0cITSProduct32BitGUID@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProduct_Constructor=??0cTSProduct@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProduct_Destructor=??1cTSProduct@@UAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProduct32BitGUID_Constructor=??0cTSProduct32BitGUID@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProduct32BitGUID_Destructor=??1cTSProduct32BitGUID@@UAE@XZ")

namespace {

constexpr uint32_t kCatalogTextGroup = 0x7f606c7a; // the string tables' group
constexpr uint32_t kBuildTipTable = 0x91;

// Whether the string table `table` has an entry `entry`; its text is left in `text`.
bool LoadCatalogString(cTSString &text, uint32_t table, uint32_t entry)
{
    text.Construct(static_cast<uint16_t>(table), static_cast<uint16_t>(entry), kCatalogTextGroup,
                   cTSString::kStringTableType);
    return text.mLoaded != 0;
}

// Adds `tip` to the end of a description, a blank line between them.
void AppendTip(cRZString &description, const cRZString &tip)
{
    if (tip.IsEmpty()) return;
    cRZString paragraph;
    paragraph.Sprintf("\n\n%s", tip.ToChar());
    description.Append(*paragraph.AsInterface());
}

} // namespace

// ---- cITSProduct32BitGUID ----

cITSProduct32BitGUID::cITSProduct32BitGUID() {} // 0xc15755

// ---- cTSProduct ----

cTSProduct::CatalogText &cTSProduct::CatalogText::operator=(const CatalogText &other) // 0x5de4ae
{
    mName.mString = other.mName.mString;
    mDescription.mString = other.mDescription.mString;
    mPrice = other.mPrice;
    return *this;
}

cTSProduct::cTSProduct() {}  // 0xc1e86d
cTSProduct::~cTSProduct() {} // 0xc1ea12

void cTSProduct::SetVariantBuildTipText(uint32_t variant, const char *text) // 0xc1f0f0
{
    mVariantBuildTips[variant].FromChar(text);
}

void cTSProduct::SetBuildTipText(const char *text) { mBuildTip.FromChar(text); } // 0x62a1ef

void cTSProduct::CopyTo(cTSProduct *target) // 0xc1ed50
{
    target->SetCatalogText(GetNameText(), GetDescription(), GetPrice());
    target->SetScoreScale(GetScoreScale());
    target->SetScoreBase(GetScoreBase());
    target->SetVisibleInCatalog(IsVisibleInCatalog());
    target->SetSubsort(GetSubsort());
    for (const auto &[variant, thumbnail] : mThumbnails) {
        target->SetThumbnailResource(variant, thumbnail.mGroup, thumbnail.mInstance);
    }
    for (const auto &[variant, text] : mCatalogTexts) {
        target->SetVariantCatalogText(variant, text.mName.ToChar(), text.mDescription.ToChar(), text.mPrice);
    }
    target->SetBuildTipText(GetBuildTip());
    for (const auto &[variant, tip] : mVariantBuildTips) {
        target->SetVariantBuildTipText(variant, tip.ToChar());
    }
    target->SetKeyText(GetKeyText());
    target->SetDeprecated(IsDeprecated());
    target->SetSubstitute(IsSubstitute());
    target->SetFileName(GetFileName());
    target->SetSortsFirst(SortsFirst());
}

void cTSProduct::SetKeyText(const char *text) { mKeyText.FromChar(text); } // 0xc1f263

bool cTSProduct::QueryInterface(uint32_t iid, void **out) // 0xc1f04c
{
    constexpr uint32_t kUnknownIid = 1;
    if (!out) return false;
    if (iid == kUnknownIid) {
        *out = static_cast<cIGZUnknown *>(this);
    } else if (iid == cITSProduct::kIid) {
        *out = static_cast<cITSProduct *>(this);
    } else {
        return false;
    }
    AddRef();
    return true;
}

uint32_t cTSProduct::AddRef() { return ++mRefCount; } // 0xc1eaf9

uint32_t cTSProduct::Release() // 0xc1f0be
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

void cTSProduct::SetCatalogText(const char *name, const char *description, uint32_t price) // 0xc1f273
{
    mName.FromChar(name);
    mDescription.FromChar(description);
    mPrice = price;
}

void cTSProduct::SetVisibleInCatalog(bool visible) { mVisibleInCatalog = visible; }
void cTSProduct::SetSubsort(const char *subsort) { mSubsort.FromChar(subsort); }

void cTSProduct::SetThumbnailResource(uint32_t variant, uint32_t group, uint32_t instance) // 0xc1f361
{
    ResourceId &thumbnail = mThumbnails[variant];
    thumbnail.mGroup = group;
    thumbnail.mInstance = instance;
}

void cTSProduct::SetVariantCatalogText(uint32_t variant, const char *name, const char *description, uint32_t price) // 0xc1f2a7
{
    const CatalogText text(name, description, price);
    mCatalogTexts[variant] = text;
}

void cTSProduct::SetDeprecated(bool deprecated) { mDeprecated = deprecated; }
void cTSProduct::SetSubstitute(bool substitute) { mSubstitute = substitute; }
void cTSProduct::SetSortsFirst(bool sortsFirst) { mSortsFirst = sortsFirst; }

void cTSProduct::SetVariantBuildTip(uint32_t variant, uint32_t tipId) // 0xc1f180
{
    cTSString text;
    if (LoadCatalogString(text, kBuildTipTable, tipId)) {
        mVariantBuildTips[variant].mString = text.mString.mString;
    }
}

void cTSProduct::SetBuildTip(uint32_t tipId) // 0xc1f119
{
    cTSProduct::SetBuildTipFromTable(kBuildTipTable, tipId);
}

void cTSProduct::SetBuildTipFromTable(uint32_t table, uint32_t entry) // 0xc1f1fe
{
    cTSString text;
    if (LoadCatalogString(text, table, entry)) mBuildTip.mString = text.mString.mString;
}

void cTSProduct::SetScoreScale(float scale) { mScoreScale = scale; }
void cTSProduct::SetScoreBase(float base) { mScoreBase = base; }

void cTSProduct::AppendBuildTipsToDescriptions() // 0xc1eb0f
{
    AppendTip(mDescription, mBuildTip);
    for (auto &[variant, text] : mCatalogTexts) {
        const auto tip = mVariantBuildTips.find(variant);
        if (tip != mVariantBuildTips.end()) AppendTip(text.mDescription, tip->second);
    }
}

void cTSProduct::SetFileName(const char *fileName) { mFileName.FromChar(fileName); }
void cTSProduct::SetSortValue(uint32_t value) { mSortValue = value; }
void cTSProduct::SetPrice(uint32_t price) { mPrice = price; }

const char *cTSProduct::GetKeyText() { return mKeyText.ToChar(); }
const char *cTSProduct::GetNameText() { return mName.ToChar(); }
const char *cTSProduct::GetDescription() { return mDescription.ToChar(); }
uint32_t cTSProduct::GetPrice() { return mPrice; }
float cTSProduct::GetScoreScale() { return mScoreScale; }
float cTSProduct::GetScoreBase() { return mScoreBase; }
bool cTSProduct::IsVisibleInCatalog() { return mVisibleInCatalog; }
const char *cTSProduct::GetSubsort() { return mSubsort.ToChar(); }

bool cTSProduct::GetThumbnailResource(uint32_t variant, uint32_t *group, uint32_t *instance) // 0xc1f3ac
{
    const auto found = mThumbnails.find(variant);
    if (found == mThumbnails.end()) return false;
    if (group) *group = found->second.mGroup;
    if (instance) *instance = found->second.mInstance;
    return true;
}

bool cTSProduct::GetVariantCatalogText(uint32_t variant, const char **name, const char **description,
                                       uint32_t *price) // 0xc1ecea
{
    const auto found = mCatalogTexts.find(variant);
    if (found == mCatalogTexts.end()) return false;
    const CatalogText &text = found->second;
    if (name) *name = text.mName.ToChar();
    if (description) *description = text.mDescription.ToChar();
    if (price) *price = text.mPrice;
    return true;
}

bool cTSProduct::IsDeprecated() { return mDeprecated; }
bool cTSProduct::IsSubstitute() { return mSubstitute; }
bool cTSProduct::SortsFirst() { return mSortsFirst; }

const char *cTSProduct::GetVariantBuildTip(uint32_t variant) // 0xc1ec4e
{
    const auto found = mVariantBuildTips.find(variant);
    return found == mVariantBuildTips.end() ? nullptr : found->second.ToChar();
}

const char *cTSProduct::GetBuildTip() { return mBuildTip.ToChar(); }

bool cTSProduct::BuildTipExists(uint32_t tipId) // 0xc1ec85
{
    cTSString text;
    return LoadCatalogString(text, kBuildTipTable, tipId);
}

const char *cTSProduct::GetFileName() { return mFileName.ToChar(); }

bool cTSProduct::GetSortValue(uint32_t *value) // 0xc1f021
{
    if (mSortValue == kNoSortValue) return false;
    *value = mSortValue;
    return true;
}

// ---- cTSProduct32BitGUID ----

cTSProduct32BitGUID::cTSProduct32BitGUID() {}  // 0xc1f870
cTSProduct32BitGUID::~cTSProduct32BitGUID() {} // 0xc1f952

void cTSProduct32BitGUID::CopyTo(cTSProduct32BitGUID *target) // 0xc1f5de
{
    cTSProduct::CopyTo(target);
    target->SetGuid(GetGuid());
    if (HasDefaultGuid()) target->SetDefaultGuid(GetDefaultGuid());
}

bool cTSProduct32BitGUID::QueryInterface(uint32_t iid, void **out) // 0xc1faa2
{
    if (!out) return false;
    if (iid != cITSProduct32BitGUID::kIid) return cTSProduct::QueryInterface(iid, out);
    *out = static_cast<cITSProduct32BitGUID *>(this);
    AddRef();
    return true;
}

void cTSProduct32BitGUID::SetGuid(uint32_t guid) // 0xc1fb6c
{
    mGuid = guid;
    cRZString digits;
    digits.Sprintf("%x", guid);
    SetKeyText(digits.ToChar());
}

void cTSProduct32BitGUID::SetDefaultGuid(uint32_t guid) // 0xc1fc0a
{
    mDefaultGuid = guid;
    mHasDefaultGuid = true;
}

uint32_t cTSProduct32BitGUID::GetGuid() { return mGuid; }
uint32_t cTSProduct32BitGUID::GetDefaultGuid() { return mDefaultGuid; }
bool cTSProduct32BitGUID::HasDefaultGuid() { return mHasDefaultGuid; }

// ---- Adapters ----

namespace {

template <class Product, size_t Face> Product *FromFace(void *face)
{
    return reinterpret_cast<Product *>(static_cast<uint8_t *>(face) - Face);
}
cTSProduct *FromRoot(void *face) { return FromFace<cTSProduct, cTSProduct::kRootFace>(face); }
cTSProduct *FromProduct(void *face) { return FromFace<cTSProduct, cTSProduct::kProductFace>(face); }
cTSProduct32BitGUID *FromGuid(void *face) { return FromFace<cTSProduct32BitGUID, cTSProduct32BitGUID::kGuidFace>(face); }

} // namespace

using A = cTSProductAdapters;

A::CatalogText *__fastcall A::AssignCatalogText(CatalogText *self, void *, const CatalogText *other) { return &(*self = *other); }

cTSProduct *__fastcall A::DeletingDestructor(cTSProduct *self, void *, uint32_t flags)
{
    self->cTSProduct::~cTSProduct();
    if (flags & 1) ::operator delete(self, sizeof(cTSProduct));
    return self;
}
void __fastcall A::SetVariantBuildTipText(cTSProduct *self, void *, uint32_t variant, const char *text)
{
    self->cTSProduct::SetVariantBuildTipText(variant, text);
}
void __fastcall A::CopyTo(cTSProduct *self, void *, cTSProduct *target) { self->cTSProduct::CopyTo(target); }
void __fastcall A::SetKeyText(cTSProduct *self, void *, const char *text) { self->cTSProduct::SetKeyText(text); }

bool __fastcall A::QueryInterface(void *face, void *, uint32_t iid, void **out)
{
    return FromRoot(face)->cTSProduct::QueryInterface(iid, out);
}
uint32_t __fastcall A::AddRef(void *face, void *) { return FromRoot(face)->cTSProduct::AddRef(); }
uint32_t __fastcall A::Release(void *face, void *) { return FromRoot(face)->cTSProduct::Release(); }

void __fastcall A::SetCatalogText(void *face, void *, const char *name, const char *description, uint32_t price)
{
    FromProduct(face)->cTSProduct::SetCatalogText(name, description, price);
}
void __fastcall A::SetVisibleInCatalog(void *face, void *, bool visible) { FromProduct(face)->cTSProduct::SetVisibleInCatalog(visible); }
void __fastcall A::SetSubsort(void *face, void *, const char *subsort) { FromProduct(face)->cTSProduct::SetSubsort(subsort); }
void __fastcall A::SetThumbnailResource(void *face, void *, uint32_t variant, uint32_t group, uint32_t instance)
{
    FromProduct(face)->cTSProduct::SetThumbnailResource(variant, group, instance);
}
void __fastcall A::SetVariantCatalogText(void *face, void *, uint32_t variant, const char *name, const char *description,
                                         uint32_t price)
{
    FromProduct(face)->cTSProduct::SetVariantCatalogText(variant, name, description, price);
}
void __fastcall A::SetSubstitute(void *face, void *, bool substitute) { FromProduct(face)->cTSProduct::SetSubstitute(substitute); }
void __fastcall A::SetSortsFirst(void *face, void *, bool sortsFirst) { FromProduct(face)->cTSProduct::SetSortsFirst(sortsFirst); }
void __fastcall A::SetVariantBuildTip(void *face, void *, uint32_t variant, uint32_t tipId)
{
    FromProduct(face)->cTSProduct::SetVariantBuildTip(variant, tipId);
}
void __fastcall A::SetBuildTip(void *face, void *, uint32_t tipId) { FromProduct(face)->cTSProduct::SetBuildTip(tipId); }
void __fastcall A::SetBuildTipFromTable(void *face, void *, uint32_t table, uint32_t entry)
{
    FromProduct(face)->cTSProduct::SetBuildTipFromTable(table, entry);
}
void __fastcall A::AppendBuildTipsToDescriptions(void *face, void *) { FromProduct(face)->cTSProduct::AppendBuildTipsToDescriptions(); }
void __fastcall A::SetFileName(void *face, void *, const char *fileName) { FromProduct(face)->cTSProduct::SetFileName(fileName); }
const char *__fastcall A::GetNameText(void *face, void *) { return FromProduct(face)->cTSProduct::GetNameText(); }
const char *__fastcall A::GetDescription(void *face, void *) { return FromProduct(face)->cTSProduct::GetDescription(); }
const char *__fastcall A::GetSubsort(void *face, void *) { return FromProduct(face)->cTSProduct::GetSubsort(); }
bool __fastcall A::GetThumbnailResource(void *face, void *, uint32_t variant, uint32_t *group, uint32_t *instance)
{
    return FromProduct(face)->cTSProduct::GetThumbnailResource(variant, group, instance);
}
bool __fastcall A::GetVariantCatalogText(void *face, void *, uint32_t variant, const char **name, const char **description,
                                         uint32_t *price)
{
    return FromProduct(face)->cTSProduct::GetVariantCatalogText(variant, name, description, price);
}
const char *__fastcall A::GetVariantBuildTip(void *face, void *, uint32_t variant)
{
    return FromProduct(face)->cTSProduct::GetVariantBuildTip(variant);
}
const char *__fastcall A::GetBuildTip(void *face, void *) { return FromProduct(face)->cTSProduct::GetBuildTip(); }
bool __fastcall A::BuildTipExists(void *face, void *, uint32_t tipId) { return FromProduct(face)->cTSProduct::BuildTipExists(tipId); }
const char *__fastcall A::GetFileName(void *face, void *) { return FromProduct(face)->cTSProduct::GetFileName(); }
bool __fastcall A::GetSortValue(void *face, void *, uint32_t *value) { return FromProduct(face)->cTSProduct::GetSortValue(value); }

using GuidA = cTSProduct32BitGUIDAdapters;

cTSProduct32BitGUID *__fastcall GuidA::DeletingDestructor(cTSProduct32BitGUID *self, void *, uint32_t flags)
{
    self->cTSProduct32BitGUID::~cTSProduct32BitGUID();
    if (flags & 1) ::operator delete(self, sizeof(cTSProduct32BitGUID));
    return self;
}
void __fastcall GuidA::CopyTo(cTSProduct32BitGUID *self, void *, cTSProduct32BitGUID *target)
{
    self->cTSProduct32BitGUID::CopyTo(target);
}
bool __fastcall GuidA::QueryInterface(void *face, void *, uint32_t iid, void **out)
{
    return FromFace<cTSProduct32BitGUID, cTSProduct32BitGUID::kRootFace>(face)->cTSProduct32BitGUID::QueryInterface(iid, out);
}
void __fastcall GuidA::SetGuid(void *face, void *, uint32_t guid) { FromGuid(face)->cTSProduct32BitGUID::SetGuid(guid); }
void __fastcall GuidA::SetDefaultGuid(void *face, void *, uint32_t guid) { FromGuid(face)->cTSProduct32BitGUID::SetDefaultGuid(guid); }
