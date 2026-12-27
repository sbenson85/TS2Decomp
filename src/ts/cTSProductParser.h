#pragma once
// cTSProductParser and cTSProduct32BitGUIDParser: the base classes of the parsers that read the catalogue's product
// scripts (the pattern, wall, fence, roof, ... parsers). A derived parser adds the commands that make its kind of
// product and hands each new one to AddProduct; the commands registered here then fill in the last product added:
//   catalogTextResource <file> <string set instance>   the string set the catalogue texts come from
//   catalogTextIndex <index>                           the product's texts (see ReadCatalogText) and build tip
//   catalogTextIndices <index> ...                     the same for variants 0, 1, ...
//   buildTipIndex <tip>                                the build tip the catalogTextIndex commands after it use
//   buildTipIndices <tip> ...                          the same for variants 0, 1, ...
//   notInCatalog | deprecated                          flags of the product
//   subsort <name>
//   thumbnailResource [<variant>] <group> <instance>
//   default                                            the last product is the script's default one
// RVAs are 1.18.0.187. The layout and tables are the compiler's and the original's; the virtual bases (cIGZUnknown and
// cIBaseParser) sit further out in a derived parser that adds members.
#include "gz/cBaseParser.h"
#include "gz/cRZAutoRefCount.h"
#include "ts/cITSProduct.h"
#include "ts/cTSStringSet.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

// cTSProductParser (0x1e0 bytes; tables 0xe93754 at +0 with 17 slots, 0xe9379c at +0x1d0 for cIGZUnknown, 0xe937ac at
// +0x1d8 for cIBaseParser; vbtable 0xe93878 at +8).
class cTSProductParser : public nGZCommandParser::cBaseParser {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe93754;
    static constexpr uint32_t kRootVTable = 0xe9379c;
    static constexpr uint32_t kParserVTable = 0xe937ac;
    static constexpr size_t kRootFace = 0x1d0;
    static constexpr size_t kParserFace = 0x1d8;
    static constexpr size_t kSize = 0x1e0;

    cTSProductParser();                    // 0xc17946
    ~cTSProductParser() noexcept override; // 0xc17ad6 (the body 0xc17a39)

    // ---- The primary table, after cBaseParser's five slots. ----
    // 5 (0xc1863c): interface `iid` of the product at `index`, which must be one of them.
    virtual bool GetProductAt(int32_t index, uint32_t iid, void **out);
    virtual int32_t GetProductCount(); // 6 (0xc18433)
    // 7 (0x18a7a0) and 8 (0x147480): whether a product already added is the same one as `product`, and whether any two
    // are. A plain product has nothing to compare: no.
    virtual bool HasProduct(cITSProduct *product);
    virtual bool HasDuplicateProducts();
    // 9 (0xc17bcf): as GetProductAt for the script's default product; false when it names none.
    virtual bool GetDefaultProduct(uint32_t iid, void **out);
    virtual uint32_t GetBuildTipId(uint32_t variant); // 10 (0xc17b8d): -1 when none was given
    // 11 (0xc17af8): false when HasProduct says it is there already; otherwise the product is told the script's name and
    // kept.
    virtual bool AddProduct(cITSProduct *product);
    // 12 (0xc18728): the string set `instance` (the last one asked for when negative) of the group of the file `path`.
    virtual bool LoadStringSet(const char *path, int32_t instance);
    virtual bool SetProductCatalogText(cITSProduct *product, int32_t index);                          // 13 (0xc18443)
    virtual bool SetVariantCatalogText(uint32_t variant, cITSProduct *product, int32_t index);        // 14 (0xc184d5)
    virtual void SetDefaultProductIndex(int32_t index);                                               // 15 (0xc187a0)
    // 16 (0xc1866f): false, and nothing changed, when the build tips' string table has no such entry.
    virtual bool SetBuildTipId(uint32_t variant, uint32_t tipId);

    // ---- cIBaseParser. ----
    // 0 (0xc1812c): cBaseParser's (its result is not looked at), then the ten commands above. Always true.
    bool Initialise(uint8_t caseSensitive) override;
    // 9 (0xc17bb0): cBaseParser's, then the products and the string set dropped. The build tips and the default product's
    // index stay.
    void Reset() override;

private:
    friend struct cTSProductParserLayout;
    friend struct cTSProductParserAdapters;

    static constexpr uint32_t kNoBuildTip = 0xffffffff;

    // 0xc1856b (ret 0x10): the texts at `index` of the string set, each entry being three strings: the price in decimal
    // (0 when empty), the name and the description. A null out-pointer skips its text. False without a string set and
    // when a text is missing.
    bool ReadCatalogText(int32_t index, cIGZString *name, cIGZString *description, int32_t *price);
    void ReleaseStringSet(); // 0xc18661

    int32_t mStringSetInstance = -1;                      // +0x1ac
    std::vector<cRZAutoRefCount<cITSProduct>> mProducts;  // +0x1b0
    int32_t mDefaultProduct = -1;                         // +0x1bc
    cRZAutoRefCount<cITSStringSet> mStringSet;            // +0x1c0
    std::map<uint32_t, uint32_t> mBuildTipIds;            // +0x1c4 by variant
};

// cTSProduct32BitGUIDParser (0x1e0 bytes, nothing of its own; tables 0xe968b4, 0xe968fc and 0xe9690c): products are the
// same when their ids are. Every product added must be a cITSProduct32BitGUID.
class cTSProduct32BitGUIDParser : public cTSProductParser {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe968b4;
    static constexpr uint32_t kRootVTable = 0xe968fc;
    static constexpr uint32_t kParserVTable = 0xe9690c;

    cTSProduct32BitGUIDParser();                    // 0xc211d0
    ~cTSProduct32BitGUIDParser() noexcept override; // 0xc212c1 (the body 0xc21269)

    bool HasProduct(cITSProduct *product) override; // 0xc213c7
    bool HasDuplicateProducts() override;           // 0xc212e3
};

struct cTSProductParserLayout {
    using P = cTSProductParser;
    static_assert(offsetof(P, mStringSetInstance) == 0x1ac && offsetof(P, mProducts) == 0x1b0 &&
                  offsetof(P, mDefaultProduct) == 0x1bc && offsetof(P, mStringSet) == 0x1c0 &&
                  offsetof(P, mBuildTipIds) == 0x1c4);
    static_assert(sizeof(P) == P::kSize && sizeof(cTSProduct32BitGUIDParser) == P::kSize);
};

// The compiler's constructors and destructors under C names (src/hook/tables/cTSProductBases.cpp): the game's derived
// parsers call them on their own cTSProductParser part.
extern "C" const uint8_t AN_cTSProductParser_Constructor, AN_cTSProductParser_Destructor;
extern "C" const uint8_t AN_cTSProduct32BitGUIDParser_Constructor, AN_cTSProduct32BitGUIDParser_Destructor;

// The entry points the game's tables reach, as cTSProductAdapters (ts/cTSProduct.h).
struct cTSProductParserAdapters {
    using Self = cTSProductParser;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall GetProductAt(Self *self, void *, int32_t index, uint32_t iid, void **out);
    static int32_t __fastcall GetProductCount(Self *self, void *);
    static bool __fastcall GetDefaultProduct(Self *self, void *, uint32_t iid, void **out);
    static uint32_t __fastcall GetBuildTipId(Self *self, void *, uint32_t variant);
    static bool __fastcall AddProduct(Self *self, void *, cITSProduct *product);
    static bool __fastcall LoadStringSet(Self *self, void *, const char *path, int32_t instance);
    static bool __fastcall SetProductCatalogText(Self *self, void *, cITSProduct *product, int32_t index);
    static bool __fastcall SetVariantCatalogText(Self *self, void *, uint32_t variant, cITSProduct *product, int32_t index);
    static void __fastcall SetDefaultProductIndex(Self *self, void *, int32_t index);
    static bool __fastcall SetBuildTipId(Self *self, void *, uint32_t variant, uint32_t tipId);
    static bool __fastcall ReadCatalogText(Self *self, void *, int32_t index, cIGZString *name, cIGZString *description,
                                           int32_t *price);
    static void __fastcall ReleaseStringSet(Self *self, void *);
    static bool __fastcall Initialise(void *parserFace, void *, uint8_t caseSensitive);
    static void __fastcall Reset(void *parserFace, void *);
};

struct cTSProduct32BitGUIDParserAdapters {
    using Self = cTSProduct32BitGUIDParser;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall HasProduct(Self *self, void *, cITSProduct *product);
    static bool __fastcall HasDuplicateProducts(Self *self, void *);
};
