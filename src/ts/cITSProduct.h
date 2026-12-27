#pragma once
// The catalogue's product interfaces: what the catalogue, its parsers and the build and buy tools reach every product
// through. RVAs are 1.18.0.187; the ones beside a slot are cTSProduct's bodies (ts/cTSProduct.h). Both interfaces are
// virtual bases, so a product carries each once however many of its other interfaces derive from it.
#include "gz/cIGZUnknown.h"

#include <cstdint>

// cITSProduct (35 slots of its own): a product's catalogue entry. Texts are UTF-8; the pointers the getters hand out
// belong to the product and last until the text next changes. A product may have numbered variants (an object's colour
// options, a pattern's prices by wall height), each with a catalogue text, a build tip and a thumbnail; variant 0 is
// the product itself where a script gives only one.
class cITSProduct : public virtual cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x5adba5e3;

    virtual void SetCatalogText(const char *name, const char *description, uint32_t price) = 0; // 0  (0xc1f273)
    virtual void SetVisibleInCatalog(bool visible) = 0;                                         // 1  (0xc1f34f)
    virtual void SetSubsort(const char *subsort) = 0;                                           // 2  (0xc164c4)
    virtual void SetThumbnailResource(uint32_t variant, uint32_t group, uint32_t instance) = 0; // 3  (0xc1f361)
    virtual void SetVariantCatalogText(uint32_t variant, const char *name, const char *description,
                                       uint32_t price) = 0;                                     // 4  (0xc1f2a7)
    virtual void SetDeprecated(bool deprecated) = 0;                                            // 5  (0x9e5290)
    virtual void SetSubstitute(bool substitute) = 0;                                            // 6  (0xc1f33d)
    virtual void SetSortsFirst(bool sortsFirst) = 0;                                            // 7  (0xc1f32b)
    // 8 (0xc1f180): the variant's build tip, entry `tipId` of the build tips' string table; unchanged when it is missing.
    virtual void SetVariantBuildTip(uint32_t variant, uint32_t tipId) = 0;
    virtual void SetBuildTip(uint32_t tipId) = 0;                                               // 9  (0xc1f119)
    virtual void SetBuildTipFromTable(uint32_t table, uint32_t entry) = 0;                      // 10 (0xc1f1fe)
    virtual void SetScoreScale(float scale) = 0;                                                // 11 (0xa0c3f0)
    virtual void SetScoreBase(float base) = 0;                                                  // 12 (0xa0c330)
    // 13 (0xc1eb0f): puts the build tip at the end of the description, a blank line before it, and each variant's tip
    // at the end of that variant's description.
    virtual void AppendBuildTipsToDescriptions() = 0;
    virtual void SetFileName(const char *fileName) = 0;                                         // 14 (0xc1f31b)
    virtual void SetSortValue(uint32_t value) = 0;                                              // 15 (0x9d8f10)
    virtual void SetPrice(uint32_t price) = 0;                                                  // 16 (0x2b6da0)
    virtual const char *GetKeyText() = 0;                                                       // 17 (0x9529e5)
    virtual const char *GetNameText() = 0;                                                      // 18 (0xc1ed45)
    virtual const char *GetDescription() = 0;                                                   // 19 (0xc1effe)
    virtual uint32_t GetPrice() = 0;                                                            // 20 (0x25f0b0)
    virtual float GetScoreScale() = 0;                                                          // 21 (0xa0c010)
    virtual float GetScoreBase() = 0;                                                           // 22 (0xa0bf80)
    virtual bool IsVisibleInCatalog() = 0;                                                      // 23 (0xc1f390)
    virtual const char *GetSubsort() = 0;                                                       // 24 (0xc1f39c)
    // 25 (0xc1f3ac) and 26 (0xc1ecea): false when the variant has none. An out-pointer may be null.
    virtual bool GetThumbnailResource(uint32_t variant, uint32_t *group, uint32_t *instance) = 0;
    virtual bool GetVariantCatalogText(uint32_t variant, const char **name, const char **description,
                                       uint32_t *price) = 0;
    virtual bool IsDeprecated() = 0;                                                            // 27 (0x9e4ae0)
    virtual bool IsSubstitute() = 0; // 28 (0x9e4c70): stands in for a product that is not installed
    virtual bool SortsFirst() = 0;                                                              // 29 (0xc1f040)
    virtual const char *GetVariantBuildTip(uint32_t variant) = 0; // 30 (0xc1ec4e): null when the variant has none
    virtual const char *GetBuildTip() = 0;                                                      // 31 (0xc1ec72)
    virtual bool BuildTipExists(uint32_t tipId) = 0; // 32 (0xc1ec85): whether the build tips' table has the entry
    virtual const char *GetFileName() = 0;                                                      // 33 (0xc1f011)
    virtual bool GetSortValue(uint32_t *value) = 0; // 34 (0xc1f021): false while none has been set
};

// cITSProduct32BitGUID (5 slots of its own): a product known by a 32-bit id, and optionally the id of the product to use
// where this one is not installed. The RVAs are cTSProduct32BitGUID's bodies.
class cITSProduct32BitGUID : public virtual cITSProduct {
public:
    static constexpr uint32_t kIid = 0x0ce2cde3;

    // 0xc15755 (ret 4, the most-derived flag): out of line, because every product with an id constructs this part itself.
    cITSProduct32BitGUID();

    virtual void SetGuid(uint32_t guid) = 0;        // 0 (0xc1fb6c)
    virtual void SetDefaultGuid(uint32_t guid) = 0; // 1 (0xc1fc0a)
    virtual uint32_t GetGuid() = 0;                 // 2 (0x9d30c0)
    virtual uint32_t GetDefaultGuid() = 0;          // 3 (0x9d6290)
    virtual bool HasDefaultGuid() = 0;              // 4 (0x9e6df0)
};

// The constructor's address for the hook table.
extern "C" const uint8_t AN_cITSProduct32BitGUID_Constructor;
