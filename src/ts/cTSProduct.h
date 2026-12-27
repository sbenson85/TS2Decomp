#pragma once
// cTSProduct and cTSProduct32BitGUID: the base classes of the catalogue's products (patterns, objects, fences, walls,
// roofs, ...). A product parser (ts/cTSProductParser.h) or the catalogue builds one per catalogue entry and fills it in
// through cITSProduct. RVAs are 1.18.0.187.
//
// The compiler's layout and tables are the original's. The interfaces are virtual bases, so in a derived product they
// sit further out; the game's derived products reach these bodies through vtordisp thunks that hand over the face as it
// sits in a whole cTSProduct (or cTSProduct32BitGUID), which is what the adapters below undo.
#include "rz/cRZString.h"
#include "ts/cITSProduct.h"

#include <cstddef>
#include <cstdint>
#include <map>

// cTSProduct (0x110 bytes; tables 0xe95fdc at +0 with 5 slots, 0xe95ff4 at +0x100 for cIGZUnknown, 0xe96004 at +0x108 for
// cITSProduct; vbtable 0xe96090 at +4).
class cTSProduct : public virtual cITSProduct {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe95fdc;
    static constexpr uint32_t kRootVTable = 0xe95ff4;
    static constexpr uint32_t kProductVTable = 0xe96004;
    static constexpr size_t kRootFace = 0x100;
    static constexpr size_t kProductFace = 0x108;
    static constexpr size_t kSize = 0x110;

    // What the catalogue shows for one variant.
    struct CatalogText {
        CatalogText() = default;
        CatalogText(const char *name, const char *description, uint32_t price)
            : mName(name), mDescription(description), mPrice(price)
        {
        }
        // 0x5de4ae: the texts and the price; the strings' reference counts stay.
        CatalogText &operator=(const CatalogText &other);

        cRZString mName;        // +0
        cRZString mDescription; // +0x20
        uint32_t mPrice = 0;    // +0x40
    };
    struct ResourceId {
        uint32_t mGroup = 0;
        uint32_t mInstance = 0;
    };

    cTSProduct(); // 0xc1e86d

    // ---- The primary table. ----
    virtual ~cTSProduct();                                                    // 0 (0xc1eacf; the body 0xc1ea12)
    virtual void SetVariantBuildTipText(uint32_t variant, const char *text);  // 1 (0xc1f0f0)
    virtual void SetBuildTipText(const char *text);                           // 2 (0x62a1ef)
    // 3 (0xc1ed50): gives `target` this product's catalogue entry, reading and writing both through their virtuals. The
    // sort value is not copied.
    virtual void CopyTo(cTSProduct *target);
    // 4 (0xc1f263): the text form of what identifies the product (cTSProduct32BitGUID: its id in hexadecimal).
    virtual void SetKeyText(const char *text);

    // ---- cIGZUnknown. ----
    bool QueryInterface(uint32_t iid, void **out) override; // 0xc1f04c
    uint32_t AddRef() override;                             // 0xc1eaf9
    uint32_t Release() override;                            // 0xc1f0be

    // ---- cITSProduct. ----
    void SetCatalogText(const char *name, const char *description, uint32_t price) override;
    void SetVisibleInCatalog(bool visible) override;
    void SetSubsort(const char *subsort) override;
    void SetThumbnailResource(uint32_t variant, uint32_t group, uint32_t instance) override;
    void SetVariantCatalogText(uint32_t variant, const char *name, const char *description, uint32_t price) override;
    void SetDeprecated(bool deprecated) override;
    void SetSubstitute(bool substitute) override;
    void SetSortsFirst(bool sortsFirst) override;
    void SetVariantBuildTip(uint32_t variant, uint32_t tipId) override;
    void SetBuildTip(uint32_t tipId) override;
    void SetBuildTipFromTable(uint32_t table, uint32_t entry) override;
    void SetScoreScale(float scale) override;
    void SetScoreBase(float base) override;
    void AppendBuildTipsToDescriptions() override;
    void SetFileName(const char *fileName) override;
    void SetSortValue(uint32_t value) override;
    void SetPrice(uint32_t price) override;
    const char *GetKeyText() override;
    const char *GetNameText() override;
    const char *GetDescription() override;
    uint32_t GetPrice() override;
    float GetScoreScale() override;
    float GetScoreBase() override;
    bool IsVisibleInCatalog() override;
    const char *GetSubsort() override;
    bool GetThumbnailResource(uint32_t variant, uint32_t *group, uint32_t *instance) override;
    bool GetVariantCatalogText(uint32_t variant, const char **name, const char **description, uint32_t *price) override;
    bool IsDeprecated() override;
    bool IsSubstitute() override;
    bool SortsFirst() override;
    const char *GetVariantBuildTip(uint32_t variant) override;
    const char *GetBuildTip() override;
    bool BuildTipExists(uint32_t tipId) override;
    const char *GetFileName() override;
    bool GetSortValue(uint32_t *value) override;

private:
    friend struct cTSProductLayout;

    static constexpr uint32_t kNoSortValue = 0xffffffff;

    uint32_t mRefCount = 0;                         // +0x08
    cRZString mKeyText;                             // +0x0c
    cRZString mName;                                // +0x2c
    cRZString mDescription;                         // +0x4c
    cRZString mBuildTip;                            // +0x6c
    cRZString mFileName;                            // +0x8c the script the product was read from
    uint32_t mPrice = 0;                            // +0xac
    float mScoreScale = 1.0f;                       // +0xb0
    float mScoreBase = 0.0f;                        // +0xb4
    bool mVisibleInCatalog = true;                  // +0xb8
    cRZString mSubsort;                             // +0xbc
    std::map<uint32_t, ResourceId> mThumbnails;     // +0xdc by variant, as the next two
    std::map<uint32_t, CatalogText> mCatalogTexts;  // +0xe4
    std::map<uint32_t, cRZString> mVariantBuildTips; // +0xec
    bool mDeprecated = false;                       // +0xf4
    bool mSubstitute = false;                       // +0xf5
    bool mSortsFirst = false;                       // +0xf6
    uint32_t mSortValue = kNoSortValue;             // +0xf8
};

// cTSProduct32BitGUID (0x128 bytes; tables 0xe961ac at +0 with 6 slots, 0xe961c8 at +0x10c for cIGZUnknown, 0xe961d8 at
// +0x114 for cITSProduct, 0xe96268 at +0x120 for cITSProduct32BitGUID; vbtable 0xe9627c at +4).
class cTSProduct32BitGUID : public cTSProduct, public virtual cITSProduct32BitGUID {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe961ac;
    static constexpr uint32_t kRootVTable = 0xe961c8;
    static constexpr uint32_t kProductVTable = 0xe961d8;
    static constexpr uint32_t kGuidVTable = 0xe96268;
    static constexpr size_t kRootFace = 0x10c;
    static constexpr size_t kProductFace = 0x114;
    static constexpr size_t kGuidFace = 0x120;
    static constexpr size_t kSize = 0x128;

    cTSProduct32BitGUID();           // 0xc1f870
    ~cTSProduct32BitGUID() override; // 0xc1f9b8 (the body 0xc1f952)

    using cTSProduct::CopyTo;
    // Primary slot 5 (0xc1f5de): cTSProduct's copy, then the id, and the default id when there is one.
    virtual void CopyTo(cTSProduct32BitGUID *target);

    bool QueryInterface(uint32_t iid, void **out) override; // 0xc1faa2

    void SetGuid(uint32_t guid) override; // the id, and its hexadecimal digits as the key text
    void SetDefaultGuid(uint32_t guid) override;
    uint32_t GetGuid() override;
    uint32_t GetDefaultGuid() override;
    bool HasDefaultGuid() override;

private:
    friend struct cTSProductLayout;

    static constexpr uint32_t kNoGuid = 0xffffffff;

    uint32_t mGuid = kNoGuid;        // +0xfc
    uint32_t mDefaultGuid = kNoGuid; // +0x100
    bool mHasDefaultGuid = false;    // +0x104
};

struct cTSProductLayout {
    using P = cTSProduct;
    using G = cTSProduct32BitGUID;
    static_assert(sizeof(P::CatalogText) == 0x44 && offsetof(P::CatalogText, mDescription) == 0x20 &&
                  offsetof(P::CatalogText, mPrice) == 0x40);
    static_assert(sizeof(P::ResourceId) == 8);
    static_assert(offsetof(P, mRefCount) == 0x08 && offsetof(P, mKeyText) == 0x0c && offsetof(P, mName) == 0x2c &&
                  offsetof(P, mDescription) == 0x4c && offsetof(P, mBuildTip) == 0x6c && offsetof(P, mFileName) == 0x8c &&
                  offsetof(P, mPrice) == 0xac && offsetof(P, mScoreScale) == 0xb0 && offsetof(P, mScoreBase) == 0xb4 &&
                  offsetof(P, mVisibleInCatalog) == 0xb8 && offsetof(P, mSubsort) == 0xbc);
    static_assert(offsetof(P, mThumbnails) == 0xdc && offsetof(P, mCatalogTexts) == 0xe4 &&
                  offsetof(P, mVariantBuildTips) == 0xec && offsetof(P, mDeprecated) == 0xf4 &&
                  offsetof(P, mSubstitute) == 0xf5 && offsetof(P, mSortsFirst) == 0xf6 && offsetof(P, mSortValue) == 0xf8);
    static_assert(sizeof(P) == P::kSize);
    static_assert(offsetof(G, mGuid) == 0xfc && offsetof(G, mDefaultGuid) == 0x100 && offsetof(G, mHasDefaultGuid) == 0x104);
    static_assert(sizeof(G) == G::kSize);
};

// The compiler's constructors and destructors under C names (src/hook/tables/cTSProductBases.cpp): the game's derived
// products call them on their own cTSProduct part, whose virtual bases are already placed.
extern "C" const uint8_t AN_cTSProduct_Constructor, AN_cTSProduct_Destructor;
extern "C" const uint8_t AN_cTSProduct32BitGUID_Constructor, AN_cTSProduct32BitGUID_Destructor;

// The entry points the game's tables reach: `this` in ecx is the slot's face at its offset in a whole object of the class.
// Each runs the class's own body (a qualified call).
struct cTSProductAdapters {
    using CatalogText = cTSProduct::CatalogText;
    static CatalogText *__fastcall AssignCatalogText(CatalogText *self, void *, const CatalogText *other);

    static cTSProduct *__fastcall DeletingDestructor(cTSProduct *self, void *, uint32_t flags);
    static void __fastcall SetVariantBuildTipText(cTSProduct *self, void *, uint32_t variant, const char *text);
    static void __fastcall CopyTo(cTSProduct *self, void *, cTSProduct *target);
    static void __fastcall SetKeyText(cTSProduct *self, void *, const char *text);

    static bool __fastcall QueryInterface(void *rootFace, void *, uint32_t iid, void **out);
    static uint32_t __fastcall AddRef(void *rootFace, void *);
    static uint32_t __fastcall Release(void *rootFace, void *);

    static void __fastcall SetCatalogText(void *productFace, void *, const char *name, const char *description, uint32_t price);
    static void __fastcall SetVisibleInCatalog(void *productFace, void *, bool visible);
    static void __fastcall SetSubsort(void *productFace, void *, const char *subsort);
    static void __fastcall SetThumbnailResource(void *productFace, void *, uint32_t variant, uint32_t group, uint32_t instance);
    static void __fastcall SetVariantCatalogText(void *productFace, void *, uint32_t variant, const char *name,
                                                 const char *description, uint32_t price);
    static void __fastcall SetSubstitute(void *productFace, void *, bool substitute);
    static void __fastcall SetSortsFirst(void *productFace, void *, bool sortsFirst);
    static void __fastcall SetVariantBuildTip(void *productFace, void *, uint32_t variant, uint32_t tipId);
    static void __fastcall SetBuildTip(void *productFace, void *, uint32_t tipId);
    static void __fastcall SetBuildTipFromTable(void *productFace, void *, uint32_t table, uint32_t entry);
    static void __fastcall AppendBuildTipsToDescriptions(void *productFace, void *);
    static void __fastcall SetFileName(void *productFace, void *, const char *fileName);
    static const char *__fastcall GetNameText(void *productFace, void *);
    static const char *__fastcall GetDescription(void *productFace, void *);
    static const char *__fastcall GetSubsort(void *productFace, void *);
    static bool __fastcall GetThumbnailResource(void *productFace, void *, uint32_t variant, uint32_t *group, uint32_t *instance);
    static bool __fastcall GetVariantCatalogText(void *productFace, void *, uint32_t variant, const char **name,
                                                 const char **description, uint32_t *price);
    static const char *__fastcall GetVariantBuildTip(void *productFace, void *, uint32_t variant);
    static const char *__fastcall GetBuildTip(void *productFace, void *);
    static bool __fastcall BuildTipExists(void *productFace, void *, uint32_t tipId);
    static const char *__fastcall GetFileName(void *productFace, void *);
    static bool __fastcall GetSortValue(void *productFace, void *, uint32_t *value);
};

struct cTSProduct32BitGUIDAdapters {
    static cTSProduct32BitGUID *__fastcall DeletingDestructor(cTSProduct32BitGUID *self, void *, uint32_t flags);
    static void __fastcall CopyTo(cTSProduct32BitGUID *self, void *, cTSProduct32BitGUID *target);
    static bool __fastcall QueryInterface(void *rootFace, void *, uint32_t iid, void **out);
    static void __fastcall SetGuid(void *guidFace, void *, uint32_t guid);
    static void __fastcall SetDefaultGuid(void *guidFace, void *, uint32_t guid);
};
