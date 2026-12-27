#pragma once
// Four kinds of catalogue product: roof patterns, user tool proxies, objects and neighbourhood decorations. The scripts'
// parsers (ts/cTSProductCatalogObjectsParser.h) build and fill in the first two; the catalogue makes the objects from the
// object definitions (ts/cTSCatalogLoad.cpp), and roof patterns and decorations from packages. RVAs are 1.18.0.187.
//
// The compiler's layout and tables are the original's; as in ts/cTSProduct.h the interfaces are virtual bases, so each class
// has them behind its own members. A slot's RVA is beside its interface's declaration (ts/cITSProductCatalogObjects.h).
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ts/cITSProductCatalogObjects.h"
#include "ts/cTSProduct.h"

#include <cstddef>
#include <cstdint>

// 0x1d8 bytes; vbtable 0xe92f10 at +4. A pattern's id is its product's. Texture names are kept in lower case.
class cTSProductRoofPattern : public cTSProduct32BitGUID, public virtual cITSProductRoofPattern {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe92e04; // 6 slots
    static constexpr uint32_t kRootVTable = 0xe92e20;    // at +0x1b0, cIGZUnknown
    static constexpr uint32_t kProductVTable = 0xe92e30; // at +0x1b8, cITSProduct
    static constexpr uint32_t kGuidVTable = 0xe92ec0;    // at +0x1c4, cITSProduct32BitGUID
    static constexpr uint32_t kOwnVTable = 0xe92ed8;     // at +0x1d0, cITSProductRoofPattern
    static constexpr size_t kSize = 0x1d8;

    cTSProductRoofPattern();           // 0xc1655f
    ~cTSProductRoofPattern() override; // 0xc1677e (the body 0xc1669d)

    bool QueryInterface(uint32_t iid, void **out) override; // 0xc168b7

    void SetRoofPatternId(uint32_t id) override;
    void SetTopTexture(const char *name) override;
    void SetTopBumpTexture(const char *name) override;
    void SetMayUseBump(bool mayUseBump) override;
    void SetUnderTexture(const char *name) override;
    void SetEdgesTexture(const char *name) override;
    void SetTrimTexture(const char *name) override;
    uint32_t GetRoofPatternId() override;
    const char *GetTopTexture() override;
    const char *GetTopBumpTexture() override;
    bool MayUseBump() override;
    const char *GetUnderTexture() override;
    const char *GetEdgesTexture() override;
    const char *GetTrimTexture() override;

private:
    friend struct cTSProductCatalogObjectsLayout;

    cRZString mTopTexture;     // +0x108
    cRZString mTopBumpTexture; // +0x128
    cRZString mUnderTexture;   // +0x148
    cRZString mEdgesTexture;   // +0x168
    cRZString mTrimTexture;    // +0x188
    bool mMayUseBump = false;  // +0x1a8
};

// 0x120 bytes; vbtable 0xe98090 at +4.
class cTSProductUserToolProxy : public cTSProduct, public virtual cITSProductUserToolProxy {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe97fd0; // 5 slots
    static constexpr uint32_t kRootVTable = 0xe97fe8;    // at +0x104, cIGZUnknown
    static constexpr uint32_t kProductVTable = 0xe97ff8; // at +0x10c, cITSProduct
    static constexpr uint32_t kOwnVTable = 0xe98088;     // at +0x118, cITSProductUserToolProxy
    static constexpr size_t kSize = 0x120;

    cTSProductUserToolProxy();           // 0xc24c6e
    ~cTSProductUserToolProxy() override; // 0xc24da1 (the body 0xc24d3b)

    bool QueryInterface(uint32_t iid, void **out) override; // 0xc24dcb

    void SetUserToolClassId(uint32_t classId) override;
    uint32_t GetUserToolClassId() override;

private:
    friend struct cTSProductCatalogObjectsLayout;

    // DEVIATION(ub-fix): 0xc24c6e leaves it as the memory was; every maker sets it before anything reads it.
    uint32_t mUserToolClassId = 0; // +0xfc
};

// 0x120 bytes; vbtable 0xe924f4 at +4. Its name, description and price are the object definition's, so the interface's
// setters for the catalogue text and the subsort do nothing.
class cTSProductObject : public cTSProduct, public virtual cITSProductObject {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe92434; // 5 slots
    static constexpr uint32_t kRootVTable = 0xe9244c;    // at +0x104, cIGZUnknown
    static constexpr uint32_t kProductVTable = 0xe9245c; // at +0x10c, cITSProduct
    static constexpr uint32_t kOwnVTable = 0xe924ec;     // at +0x118, cITSProductObject
    static constexpr size_t kSize = 0x120;

    cTSProductObject();                    // 0xc15270
    ~cTSProductObject() noexcept override; // 0xc153f8 (the body 0xc15355)

    bool QueryInterface(uint32_t iid, void **out) override; // 0xc154e2

    void SetCatalogText(const char *name, const char *description, uint32_t price) override; // 0x377e0: nothing
    void SetSubsort(const char *subsort) override;                                           // 0x300a0: nothing

    void SetSelector(cITSObjectSelector *selector) override;
    cITSObjectSelector *GetSelector() override;

private:
    friend struct cTSProductCatalogObjectsLayout;

    cRZAutoRefCount<cITSObjectSelector> mSelector; // +0xfc
};

// 0x164 bytes; vbtable 0xe93150 at +4.
class cTSProductNeighborhoodObject : public cTSProduct32BitGUID,
                                     public virtual nTSCatalogProducts::cITSProductNeighborhoodObject {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe93044; // 6 slots
    static constexpr uint32_t kRootVTable = 0xe93060;    // at +0x13c, cIGZUnknown
    static constexpr uint32_t kProductVTable = 0xe93070; // at +0x144, cITSProduct
    static constexpr uint32_t kGuidVTable = 0xe93100;    // at +0x150, cITSProduct32BitGUID
    static constexpr uint32_t kOwnVTable = 0xe93118;     // at +0x15c, cITSProductNeighborhoodObject
    static constexpr size_t kSize = 0x164;

    cTSProductNeighborhoodObject();           // 0xc16b86
    ~cTSProductNeighborhoodObject() override; // 0xc16d55 (the body 0xc16cbb)

    bool QueryInterface(uint32_t iid, void **out) override; // 0xc16e79

    void SetKind(NeighborhoodObjectKind kind) override;
    void SetModelName(const cIGZString &name) override;
    void SetAllowedInLot(bool allowed) override;
    void SetRemovedOnLotPlop(bool removed) override;
    void SetAllowedOnRoad(bool allowed) override;
    void SetPlacementSurface(NeighborhoodPlacementSurface surface) override;
    void SetHeight(float height) override;
    NeighborhoodObjectKind GetKind() override;
    const cIGZString *GetModelName() override;
    bool IsAllowedInLot() override;
    bool IsRemovedOnLotPlop() override;
    bool IsAllowedOnRoad() override;
    NeighborhoodPlacementSurface GetPlacementSurface() override;
    float GetHeight() override;

private:
    friend struct cTSProductCatalogObjectsLayout;

    static constexpr float kNotMeasured = -100.0f;

    NeighborhoodObjectKind mKind = NeighborhoodObjectKind::Flora;                       // +0x108
    cRZString mModelName;                                                               // +0x10c
    bool mAllowedInLot = true;                                                          // +0x12c
    bool mAllowedOnRoad = false;                                                        // +0x12d
    bool mRemovedOnLotPlop = false;                                                     // +0x12e
    NeighborhoodPlacementSurface mPlacementSurface = NeighborhoodPlacementSurface::Any; // +0x130
    float mHeight = kNotMeasured;                                                       // +0x134
};

struct cTSProductCatalogObjectsLayout {
    using Pattern = cTSProductRoofPattern;
    using Decoration = cTSProductNeighborhoodObject;
    static_assert(offsetof(Pattern, mTopTexture) == 0x108 && offsetof(Pattern, mTopBumpTexture) == 0x128 &&
                  offsetof(Pattern, mUnderTexture) == 0x148 && offsetof(Pattern, mEdgesTexture) == 0x168 &&
                  offsetof(Pattern, mTrimTexture) == 0x188 && offsetof(Pattern, mMayUseBump) == 0x1a8);
    static_assert(offsetof(cTSProductUserToolProxy, mUserToolClassId) == 0xfc);
    static_assert(offsetof(cTSProductObject, mSelector) == 0xfc);
    static_assert(offsetof(Decoration, mKind) == 0x108 && offsetof(Decoration, mModelName) == 0x10c &&
                  offsetof(Decoration, mAllowedInLot) == 0x12c && offsetof(Decoration, mAllowedOnRoad) == 0x12d &&
                  offsetof(Decoration, mRemovedOnLotPlop) == 0x12e && offsetof(Decoration, mPlacementSurface) == 0x130 &&
                  offsetof(Decoration, mHeight) == 0x134);
    static_assert(sizeof(Pattern) == Pattern::kSize && sizeof(cTSProductUserToolProxy) == cTSProductUserToolProxy::kSize &&
                  sizeof(cTSProductObject) == cTSProductObject::kSize && sizeof(Decoration) == Decoration::kSize);
};

// The compiler's constructors under C names, for the hook table and the tests; the destructors for the tests.
extern "C" const uint8_t AN_cITSProductRoofPattern_Constructor, AN_cITSProductUserToolProxy_Constructor,
    AN_cITSProductObject_Constructor, AN_cITSProductNeighborhoodObject_Constructor;
extern "C" const uint8_t AN_cTSProductRoofPattern_Constructor, AN_cTSProductRoofPattern_Destructor;
extern "C" const uint8_t AN_cTSProductUserToolProxy_Constructor, AN_cTSProductUserToolProxy_Destructor;
extern "C" const uint8_t AN_cTSProductObject_Constructor, AN_cTSProductObject_Destructor;
extern "C" const uint8_t AN_cTSProductNeighborhoodObject_Constructor, AN_cTSProductNeighborhoodObject_Destructor;
