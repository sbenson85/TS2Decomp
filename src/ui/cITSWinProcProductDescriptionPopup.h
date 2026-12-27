#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "rz/cRZString.h"
#include "ts/cITSProduct.h"
#include "ts/cTSCatalog.h" // ProductRef
#include "ts/cTSObjectSelector.h"
#include "ui/cTSUICollectionsSupport.h" // CollectionItemId
#include "ui/cTSWinProcMaterialCatalog.h"
#include "ui/cTSWinProcPopup.h"

#include <cstddef>
#include <cstdint>

class cIGZBuffer;
class cIGZWinBitmap;
class cIGZWinText;

// cITSWinProcProductDescriptionPopup (iid 0xcbe06d21, 8 slots): the callout that describes a product of the catalogue.
class cITSWinProcProductDescriptionPopup : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xcbe06d21;

    virtual cITSWinProcPopup *GetPopup() = 0; // slot 3
    // slot 4: what to describe; its name has another colour while it can't be had.
    virtual void SetProduct(cITSProduct *product, bool available) = 0;
    // slot 5. The product is offered on a community lot (0x7522c6 hands on the catalogue's flag, +0x168): the
    // collection button then offers the community lots' collections.
    virtual void SetIsForCommunityLot(bool value) = 0;
    virtual void SetUsesBusinessPrice(bool uses) = 0; // slot 6: prices scaled by the price factor of the lot's business
    virtual void SetPrice(int32_t price) = 0;         // slot 7: instead of the product's own, from now on
};

// cTSWinProcProductDescriptionPopup (0x3a8 bytes; RVAs 1.18.0.187): the callout beside the build and buy catalogues, the
// rewards panel and the item picker: the product's name, price, description and ratings, its picture, the materials it can
// be had in (two grids, for the two parts of an object that can be recoloured), and a button that puts it in a collection.
//   +0x000 cTSWinProcPopup (the game's vtable 0xdfcf28, 31 slots; +0x08 0xdfcfa8)
//   +0x090 cITSWinProcProductDescriptionPopup (0xdfd000, 8 slots)
//
// A real class. Its constructor is hooked for the game's 0x6cba81 and 0x7522c6, so nothing reaches the game's own tables.
class cTSWinProcProductDescriptionPopup : public cTSWinProcPopup, public cITSWinProcProductDescriptionPopup {
public:
    static constexpr uint32_t kSize = 0x3a8;
    static constexpr uint32_t kOriginalVTable = 0xdfcf28;
    static constexpr uint32_t kOriginalPopupVTable = 0xdfcfa8;
    static constexpr uint32_t kOriginalDescriptionVTable = 0xdfd000;

    // The windows of the callout's script.
    enum Control : uint32_t {
        kOneCatalogFrame = 0x1000, // around the grid of materials
        kTwoCatalogsFrame = 0x2000,
        kNameText = 0x3000,
        kUnavailableNameColor = 0x3001, // children of the name; their background is its colour
        kAvailableNameColor = 0x3002,
        kDescriptionText = 0x4000,
        kRatingsText = 0x5000,
        kPathText = 0x6000,
        kCollectionButton = 0x7000,
        kPictureFrame = 0x8000,
        kPicture = 0x8001,
        kFirstMaterials = 0x9000,
        kSecondMaterials = 0xa000,
        kPriceIcon = 0xb000,
        kPriceText = 0xc000,
        kPackFlagsText = 0x7122a8b5,
        kMaterialsBackground = 0x2323, // in a material catalog's window
    };
    static constexpr uint32_t kRatingCount = 23;
    static constexpr uint32_t kMsgMaterialsShown = 0xcc5b52e5; // with the one or two materials the picture shows

    static const void *OwnVTable();
    static const void *OwnPopupVTable();
    static const void *OwnDescriptionVTable();

    explicit cTSWinProcProductDescriptionPopup(uint32_t scriptInstance); // 0x78144e
    ~cTSWinProcProductDescriptionPopup() noexcept override;              // 0x781503 (deleting: 0x7815a3)
    cTSWinProcProductDescriptionPopup(const cTSWinProcProductDescriptionPopup &) = delete;
    cTSWinProcProductDescriptionPopup &operator=(const cTSWinProcProductDescriptionPopup &) = delete;

    // cIGZUnknown (all three faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x783110
    uint32_t AddRef() override { return cTSWinProcPopup::AddRef(); }
    uint32_t Release() override { return cTSWinProcPopup::Release(); }

    // cTSWinProcPopup
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7834e6: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x783d27: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x783c05
    uint32_t GetScriptInstance() override { return mScriptInstance; }             // slot 25, folded 0x24bde0
    void OnBeforeShow() override;                                                 // slot 26, 0x7818d9: fills the window
    void OnBeforeHide() override { mProduct.Assign(nullptr); }                    // slot 27, 0x7818cb
    void UpdateLayout() override; // slot 28, 0x783163: the popup's, keeping the open parts under the mouse
    virtual bool OnButton(ifaces::cIGZWin *window, const WindowMessage *message); // slot 30, 0x783bc5

    // cITSWinProcProductDescriptionPopup
    cITSWinProcPopup *GetPopup() override { return this; }                                 // slot 3, folded 0x5d723b
    void SetProduct(cITSProduct *product, bool available) override;                        // slot 4, 0x783287
    void SetIsForCommunityLot(bool value) override { mIsForCommunityLot = value; }         // slot 5, folded 0x1520c0
    void SetUsesBusinessPrice(bool uses) override { mUsesBusinessPrice = uses; }           // slot 6, 0x7832a4
    void SetPrice(int32_t price) override;                                                 // slot 7, 0x783279

    uint32_t mScriptInstance; // +0x94
    // DEVIATION(init): 0x78144e leaves these two and mAvailable unset; attaching the window and SetProduct write them.
    uint32_t mMinHeight = 0;         // +0x98: the script's own height
    int32_t mCollectionButtonGap = 0; // +0x9c: from the collection button to the window's bottom edge
    bool mIsForCommunityLot = false; // +0xa0: 0x7815c5 reads it
    bool mAvailable = false;         // +0xa1
    bool mUsesBusinessPrice = false; // +0xa2
    bool mHasPrice = false;          // +0xa3: SetPrice was called
    int32_t mPrice = 0;              // +0xa4
    CollectionItemId mCollectionItem;                             // +0xa8: the product's, for the collection button
    cRZString mRatingTexts[kRatingCount];                         // +0xb8: formats, by cITSObjectSelector::GetCatalogFlag's index
    cRZAutoRefCount<cITSWinProcMaterialCatalog> mCatalogs[2];     // +0x398
    cRZAutoRefCount<cITSObjectSelector> mSelector;                // +0x3a0: the object the product sells, null for the others
    ProductRef mProduct;                                          // +0x3a4

private:
    // The materials an object has when it is new, and the names to list each part's materials by.
    struct Design {
        cRZString mSubset;
        cRZString mModel;
        cRZAutoRefCount<cITSModelMaterialEntry> mMaterial;
    };

    cITSProduct *Product() const;
    ifaces::cIGZWin *Window() const { return static_cast<ifaces::cIGZWin *>(mWindow.mObject); }
    ifaces::cIGZWin *PointerWindow() const { return static_cast<ifaces::cIGZWin *>(mPointerWindow.mObject); }
    cRZAutoRefCount<cIGZWinText> TextControl(uint32_t id) const;
    cRZAutoRefCount<ifaces::cIGZWin> ChildWindow(uint32_t id) const;

    cITSObjectSelector *FindSelector() const;
    int32_t GetShownPrice() const;

    // Each fills a part of the window. Those that take a `top` stand below each other: the answer is where the next starts.
    void ShowPrice(cIGZWinText *text, cIGZWinText *name, int32_t price);
    int32_t ShowName(cIGZWinText *text, const cRZString &priceSuffix);
    int32_t ShowDescription(cIGZWinText *text, int32_t top);
    int32_t ShowPackFlags(int32_t top); // 0x781692
    int32_t ShowRatings(cIGZWinText *text, int32_t top);
    int32_t ShowMaterials(int32_t top);
    int32_t ShowPath(cIGZWinText *text, int32_t top);
    void ShowCollectionButton(cIGZWinText *description);
    void PlaceBesideMaterials(ifaces::cIGZWin *button);
    void PlaceBelowDescription(ifaces::cIGZWin *button, cIGZWinText *description);
    void ShowPicture();
    void CenterPictureFrame();

    cRZString GetRatingsText() const;
    cRZString GetPathText() const;
    void GetNewObjectDesign(Design (&designs)[2]) const;
    cRZAutoRefCount<cIGZBuffer> MakePicture(ifaces::cIGZWin *control) const;
    ifaces::cIGZWin *ShownCatalogWindow(uint32_t catalog) const;
    cITSModelMaterialEntry *ShownMaterial(uint32_t catalog) const;
    void OnMaterialChanged();  // 0x7832ae
    void PostShownMaterials() const;
    void AddToCollection();    // 0x7815c5
};
static_assert(sizeof(cTSWinProcProductDescriptionPopup) == cTSWinProcProductDescriptionPopup::kSize, "size");
static_assert(offsetof(cTSWinProcProductDescriptionPopup, mScriptInstance) == 0x94, "layout");
static_assert(offsetof(cTSWinProcProductDescriptionPopup, mMinHeight) == 0x98, "layout");
static_assert(offsetof(cTSWinProcProductDescriptionPopup, mCollectionButtonGap) == 0x9c, "layout");
static_assert(offsetof(cTSWinProcProductDescriptionPopup, mIsForCommunityLot) == 0xa0, "layout");
static_assert(offsetof(cTSWinProcProductDescriptionPopup, mAvailable) == 0xa1, "layout");
static_assert(offsetof(cTSWinProcProductDescriptionPopup, mUsesBusinessPrice) == 0xa2, "layout");
static_assert(offsetof(cTSWinProcProductDescriptionPopup, mHasPrice) == 0xa3, "layout");
static_assert(offsetof(cTSWinProcProductDescriptionPopup, mPrice) == 0xa4, "layout");
static_assert(offsetof(cTSWinProcProductDescriptionPopup, mCollectionItem) == 0xa8, "layout");
static_assert(offsetof(cTSWinProcProductDescriptionPopup, mRatingTexts) == 0xb8, "layout");
static_assert(offsetof(cTSWinProcProductDescriptionPopup, mCatalogs) == 0x398, "layout");
static_assert(offsetof(cTSWinProcProductDescriptionPopup, mSelector) == 0x3a0, "layout");
static_assert(offsetof(cTSWinProcProductDescriptionPopup, mProduct) == 0x3a4, "layout");

extern "C" const uint8_t cTSWinProcProductDescriptionPopup_Constructor; // 0x78144e

extern "C" const OwnedVTable ts2_cTSWinProcProductDescriptionPopup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcProductDescriptionPopup_popup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcProductDescriptionPopup_description_vftable;
inline const void *cTSWinProcProductDescriptionPopup::OwnVTable()
{
    return &ts2_cTSWinProcProductDescriptionPopup_vftable;
}
inline const void *cTSWinProcProductDescriptionPopup::OwnPopupVTable()
{
    return &ts2_cTSWinProcProductDescriptionPopup_popup_vftable;
}
inline const void *cTSWinProcProductDescriptionPopup::OwnDescriptionVTable()
{
    return &ts2_cTSWinProcProductDescriptionPopup_description_vftable;
}
