#include "ts/cTSProductParser.h"

#include "gz/CommandBase.h"
#include "gz/CommandParser.h"
#include "gz/cArguments.h"
#include "rz/ServiceGetters.h"
#include "rz/StringKeyParser.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSProduct.h"

#include <cstdlib>
#include <limits>

// The compiler's constructors and destructors for the hook table.
#pragma comment(linker, "/alternatename:_AN_cTSProductParser_Constructor=??0cTSProductParser@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductParser_Destructor=??1cTSProductParser@@UAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProduct32BitGUIDParser_Constructor=??0cTSProduct32BitGUIDParser@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProduct32BitGUIDParser_Destructor=??1cTSProduct32BitGUIDParser@@UAE@XZ")

namespace {

constexpr uint32_t kStringSetType = 0x53545223; // 'STR#'

// The base of the product commands: they work on the parser they run in.
class cProductCommand : public gzcmd::cCommandT {
protected:
    cTSProductParser *Parser() const { return static_cast<cTSProductParser *>(mState); }

    // The product the script is describing: the last one added. Null when it has no cITSProduct.
    cRZAutoRefCount<cITSProduct> LastProduct() const
    {
        cRZAutoRefCount<cITSProduct> product;
        cTSProductParser *const parser = Parser();
        parser->GetProductAt(parser->GetProductCount() - 1, cITSProduct::kIid, product.AsPPVoid());
        return product;
    }
};

constexpr uint32_t kAnyNumber = std::numeric_limits<int32_t>::max(); // of arguments

class cCatalogTextResourceCommand : public cProductCommand {
public:
    void Execute(nGZCommandParser::cIArguments *arguments) override // 0xc17e9a
    {
        const char *const *const words = arguments->PositionalExactly(2);
        cTSProductParser *const parser = Parser();
        const uint32_t instance = parser->EvalUint(words[1]);
        if (!parser->LoadStringSet(words[0], static_cast<int32_t>(instance))) {
            throw nGZCommandParser::cError("Failed to set catalog text");
        }
    }
    const char *GetName() override { return "catalogTextResource"; } // 0xc1840f
};

class cCatalogTextIndexCommand : public cProductCommand {
public:
    void Execute(nGZCommandParser::cIArguments *arguments) override // 0xc17ce2
    {
        const char *const *const words = arguments->PositionalExactly(1);
        const cRZAutoRefCount<cITSProduct> product = LastProduct();
        cTSProductParser *const parser = Parser();
        if (!parser->SetProductCatalogText(product.Get(), static_cast<int32_t>(parser->EvalUint(words[0])))) {
            throw nGZCommandParser::cError("Failed to parse catalog text");
        }
        product->SetBuildTip(parser->GetBuildTipId(0));
        product->AppendBuildTipsToDescriptions();
    }
    const char *GetName() override { return "catalogTextIndex"; } // 0xc18403
};

class cCatalogTextIndicesCommand : public cProductCommand {
public:
    void Execute(nGZCommandParser::cIArguments *arguments) override // 0xc17db2
    {
        uint32_t count;
        const char *const *const words = arguments->Positional(&count, 0, kAnyNumber);
        const cRZAutoRefCount<cITSProduct> product = LastProduct();
        cTSProductParser *const parser = Parser();
        for (uint32_t variant = 0; variant < count; ++variant) {
            const uint32_t index = parser->EvalUint(words[variant]);
            if (!parser->SetVariantCatalogText(variant, product.Get(), static_cast<int32_t>(index))) {
                throw nGZCommandParser::cError("Failed to parse catalog text");
            }
            product->SetVariantBuildTip(variant, parser->GetBuildTipId(variant));
        }
        product->AppendBuildTipsToDescriptions();
    }
    const char *GetName() override { return "catalogTextIndices"; } // 0xc18409
};

class cBuildTipIndexCommand : public cProductCommand {
public:
    void Execute(nGZCommandParser::cIArguments *arguments) override // 0xc17c0d
    {
        const char *const *const words = arguments->PositionalExactly(1);
        cTSProductParser *const parser = Parser();
        if (!parser->SetBuildTipId(0, parser->EvalUint(words[0]))) {
            throw nGZCommandParser::cError("Failed to set build tip text index");
        }
    }
    const char *GetName() override { return "buildTipIndex"; } // 0xc183f7
};

class cBuildTipIndicesCommand : public cProductCommand {
public:
    void Execute(nGZCommandParser::cIArguments *arguments) override // 0xc17c6b
    {
        uint32_t count;
        const char *const *const words = arguments->Positional(&count, 0, kAnyNumber);
        cTSProductParser *const parser = Parser();
        for (uint32_t variant = 0; variant < count; ++variant) {
            if (!parser->SetBuildTipId(variant, parser->EvalUint(words[variant]))) {
                throw nGZCommandParser::cError("Failed to set build tip text index");
            }
        }
    }
    const char *GetName() override { return "buildTipIndices"; } // 0xc183fd
};

class cNotInCatalogCommand : public cProductCommand {
public:
    void Execute(nGZCommandParser::cIArguments *) override { LastProduct()->SetVisibleInCatalog(false); } // 0xc17f82
    const char *GetName() override { return "notInCatalog"; }                                            // 0xc18421
};

class cSubsortCommand : public cProductCommand {
public:
    void Execute(nGZCommandParser::cIArguments *arguments) override // 0xc17fea
    {
        const char *const *const words = arguments->PositionalExactly(1);
        LastProduct()->SetSubsort(words[0]);
    }
    const char *GetName() override { return "subsort"; } // 0xc18427
};

class cThumbnailResourceCommand : public cProductCommand {
public:
    void Execute(nGZCommandParser::cIArguments *arguments) override // 0xc1805f
    {
        uint32_t count;
        const char *const *const words = arguments->Positional(&count, 2, 3);
        const cRZAutoRefCount<cITSProduct> product = LastProduct();
        if (!product) return;
        const uint32_t variant = count > 2 ? Parser()->EvalUint(words[0]) : 0;
        const uint32_t group = StringKeyParser::ParseNumber(words[count - 2]);
        const uint32_t instance = StringKeyParser::ParseNumber(words[count - 1]);
        product->SetThumbnailResource(variant, group, instance);
    }
    const char *GetName() override { return "thumbnailResource"; } // 0xc1842d
};

class cDeprecatedCommand : public cProductCommand {
public:
    void Execute(nGZCommandParser::cIArguments *) override // 0xc17f16
    {
        if (const cRZAutoRefCount<cITSProduct> product = LastProduct()) product->SetDeprecated(true);
    }
    const char *GetName() override { return "deprecated"; } // 0xc1841b
};

class cDefaultProxyCommand : public cProductCommand {
public:
    void Execute(nGZCommandParser::cIArguments *) override // 0xc17efd
    {
        Parser()->SetDefaultProductIndex(Parser()->GetProductCount() - 1);
    }
    const char *GetName() override { return "default"; } // 0xc18415
};

} // namespace

// ---- cTSProductParser ----

cTSProductParser::cTSProductParser() {} // 0xc17946

cTSProductParser::~cTSProductParser() noexcept { cBaseParser::Shutdown(); } // 0xc17a39

bool cTSProductParser::GetProductAt(int32_t index, uint32_t iid, void **out) // 0xc1863c
{
    return mProducts[index]->QueryInterface(iid, out);
}

int32_t cTSProductParser::GetProductCount() { return static_cast<int32_t>(mProducts.size()); } // 0xc18433

bool cTSProductParser::HasProduct(cITSProduct *) { return false; }
bool cTSProductParser::HasDuplicateProducts() { return false; }

bool cTSProductParser::GetDefaultProduct(uint32_t iid, void **out) // 0xc17bcf
{
    if (mDefaultProduct < 0 || mDefaultProduct >= GetProductCount()) return false;
    return mProducts[mDefaultProduct]->QueryInterface(iid, out);
}

uint32_t cTSProductParser::GetBuildTipId(uint32_t variant) // 0xc17b8d
{
    const auto found = mBuildTipIds.find(variant);
    return found == mBuildTipIds.end() ? kNoBuildTip : found->second;
}

bool cTSProductParser::AddProduct(cITSProduct *product) // 0xc17af8
{
    if (HasProduct(product)) return false;
    if (const char *const fileName = GetFileName()) product->SetFileName(fileName);
    mProducts.push_back(cRZAutoRefCount<cITSProduct>(product));
    return true;
}

bool cTSProductParser::LoadStringSet(const char *path, int32_t instance) // 0xc18728
{
    if (instance >= 0) mStringSetInstance = instance;
    auto *const persist = CachedService<cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
    const uint32_t group = persist->GetGroupIdForPathChars(path);
    void **const set = mStringSet.AsPPVoid();
    const uint32_t key[4]{kStringSetType, group, static_cast<uint32_t>(mStringSetInstance), 0};
    return static_cast<uint8_t>(persist->GetResource(key, cITSStringSet::kIid, set, 0, 0)) != 0;
}

bool cTSProductParser::ReadCatalogText(int32_t index, cIGZString *name, cIGZString *description, int32_t *price) // 0xc1856b
{
    if (!mStringSet) return false;
    constexpr int32_t kCurrentLanguage = -1;
    const uint32_t first = static_cast<uint32_t>(index) * 3 + 1; // the set counts from 1
    cRZString priceText;
    if (!mStringSet->GetStringInto(&priceText, first, kCurrentLanguage)) return false;
    if (price) *price = priceText.IsEmpty() ? 0 : std::atoi(priceText.ToChar());
    if (name && !mStringSet->GetStringInto(name, first + 1, kCurrentLanguage)) return false;
    return !description || mStringSet->GetStringInto(description, first + 2, kCurrentLanguage);
}

bool cTSProductParser::SetProductCatalogText(cITSProduct *product, int32_t index) // 0xc18443
{
    cRZString name, description;
    int32_t price = 0;
    if (!ReadCatalogText(index, &name, &description, &price)) return false;
    product->SetCatalogText(name.ToChar(), description.ToChar(), static_cast<uint32_t>(price));
    return true;
}

bool cTSProductParser::SetVariantCatalogText(uint32_t variant, cITSProduct *product, int32_t index) // 0xc184d5
{
    cRZString name, description;
    int32_t price = 0;
    if (!ReadCatalogText(index, &name, &description, &price)) return false;
    product->SetVariantCatalogText(variant, name.ToChar(), description.ToChar(), static_cast<uint32_t>(price));
    return true;
}

void cTSProductParser::SetDefaultProductIndex(int32_t index) { mDefaultProduct = index; } // 0xc187a0

bool cTSProductParser::SetBuildTipId(uint32_t variant, uint32_t tipId) // 0xc1866f
{
    // A product is what knows the build tips' string table.
    const cRZAutoRefCount<cITSProduct> product(new cTSProduct);
    if (!product->BuildTipExists(tipId)) return false;
    mBuildTipIds[variant] = tipId;
    return true;
}

bool cTSProductParser::Initialise(uint8_t caseSensitive) // 0xc1812c
{
    cBaseParser::Initialise(caseSensitive);
    RegisterCommand(new cCatalogTextResourceCommand);
    RegisterCommand(new cCatalogTextIndexCommand);
    RegisterCommand(new cCatalogTextIndicesCommand);
    RegisterCommand(new cBuildTipIndexCommand);
    RegisterCommand(new cBuildTipIndicesCommand);
    RegisterCommand(new cNotInCatalogCommand);
    RegisterCommand(new cSubsortCommand);
    RegisterCommand(new cThumbnailResourceCommand);
    RegisterCommand(new cDeprecatedCommand);
    RegisterCommand(new cDefaultProxyCommand);
    return true;
}

void cTSProductParser::Reset() // 0xc17bb0
{
    cBaseParser::Reset();
    mProducts.clear();
    ReleaseStringSet();
}

void cTSProductParser::ReleaseStringSet() { mStringSet = nullptr; } // 0xc18661

// ---- cTSProduct32BitGUIDParser ----

cTSProduct32BitGUIDParser::cTSProduct32BitGUIDParser() {} // 0xc211d0

cTSProduct32BitGUIDParser::~cTSProduct32BitGUIDParser() noexcept { cBaseParser::Shutdown(); } // 0xc21269

bool cTSProduct32BitGUIDParser::HasProduct(cITSProduct *product) // 0xc213c7
{
    cRZAutoRefCount<cITSProduct32BitGUID> candidate, other;
    product->QueryInterface(cITSProduct32BitGUID::kIid, candidate.AsPPVoid());
    const uint32_t guid = candidate->GetGuid();
    const int32_t count = GetProductCount();
    for (int32_t i = 0; i < count; ++i) {
        GetProductAt(i, cITSProduct32BitGUID::kIid, other.AsPPVoid());
        if (other->GetGuid() == guid) return true;
    }
    return false;
}

bool cTSProduct32BitGUIDParser::HasDuplicateProducts() // 0xc212e3
{
    cRZAutoRefCount<cITSProduct32BitGUID> first, second;
    const int32_t count = GetProductCount();
    for (int32_t i = 0; i < count; ++i) {
        GetProductAt(i, cITSProduct32BitGUID::kIid, first.AsPPVoid());
        const uint32_t guid = first->GetGuid();
        for (int32_t j = 0; j < count; ++j) {
            if (i == j) continue;
            GetProductAt(j, cITSProduct32BitGUID::kIid, second.AsPPVoid());
            if (second->GetGuid() == guid) return true;
        }
    }
    return false;
}

// ---- Adapters ----

using A = cTSProductParserAdapters;

namespace {
cTSProductParser *FromParser(void *face)
{
    return reinterpret_cast<cTSProductParser *>(static_cast<uint8_t *>(face) - cTSProductParser::kParserFace);
}
} // namespace

cTSProductParser *__fastcall A::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSProductParser::~cTSProductParser();
    if (flags & 1) ::operator delete(self, sizeof(cTSProductParser));
    return self;
}
bool __fastcall A::GetProductAt(Self *self, void *, int32_t index, uint32_t iid, void **out)
{
    return self->cTSProductParser::GetProductAt(index, iid, out);
}
int32_t __fastcall A::GetProductCount(Self *self, void *) { return self->cTSProductParser::GetProductCount(); }
bool __fastcall A::GetDefaultProduct(Self *self, void *, uint32_t iid, void **out)
{
    return self->cTSProductParser::GetDefaultProduct(iid, out);
}
uint32_t __fastcall A::GetBuildTipId(Self *self, void *, uint32_t variant) { return self->cTSProductParser::GetBuildTipId(variant); }
bool __fastcall A::AddProduct(Self *self, void *, cITSProduct *product) { return self->cTSProductParser::AddProduct(product); }
bool __fastcall A::LoadStringSet(Self *self, void *, const char *path, int32_t instance)
{
    return self->cTSProductParser::LoadStringSet(path, instance);
}
bool __fastcall A::SetProductCatalogText(Self *self, void *, cITSProduct *product, int32_t index)
{
    return self->cTSProductParser::SetProductCatalogText(product, index);
}
bool __fastcall A::SetVariantCatalogText(Self *self, void *, uint32_t variant, cITSProduct *product, int32_t index)
{
    return self->cTSProductParser::SetVariantCatalogText(variant, product, index);
}
void __fastcall A::SetDefaultProductIndex(Self *self, void *, int32_t index)
{
    self->cTSProductParser::SetDefaultProductIndex(index);
}
bool __fastcall A::SetBuildTipId(Self *self, void *, uint32_t variant, uint32_t tipId)
{
    return self->cTSProductParser::SetBuildTipId(variant, tipId);
}
bool __fastcall A::ReadCatalogText(Self *self, void *, int32_t index, cIGZString *name, cIGZString *description, int32_t *price)
{
    return self->ReadCatalogText(index, name, description, price);
}
void __fastcall A::ReleaseStringSet(Self *self, void *) { self->ReleaseStringSet(); }
bool __fastcall A::Initialise(void *face, void *, uint8_t caseSensitive)
{
    return FromParser(face)->cTSProductParser::Initialise(caseSensitive);
}
void __fastcall A::Reset(void *face, void *) { FromParser(face)->cTSProductParser::Reset(); }

using GuidA = cTSProduct32BitGUIDParserAdapters;

cTSProduct32BitGUIDParser *__fastcall GuidA::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSProduct32BitGUIDParser::~cTSProduct32BitGUIDParser();
    if (flags & 1) ::operator delete(self, sizeof(cTSProduct32BitGUIDParser));
    return self;
}
bool __fastcall GuidA::HasProduct(Self *self, void *, cITSProduct *product)
{
    return self->cTSProduct32BitGUIDParser::HasProduct(product);
}
bool __fastcall GuidA::HasDuplicateProducts(Self *self, void *) { return self->cTSProduct32BitGUIDParser::HasDuplicateProducts(); }
