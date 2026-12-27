#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "ifaces/cIGZWin.h"
#include "ts/cITSProduct.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSWinProcGridThumbnail.h"

#include <cstddef>
#include <cstdint>

// cTSWinProcCatalogThumbnail (iid 0x0bd78a90, 0x44 bytes; RVAs 1.18.0.187): one cell of the build and buy catalogue: the
// picture of a product in a frame that shows whether it is selected, under the mouse, and can be paid for, with the price
// in the button's tooltip.
//   +0x00 cTSWinProcGridThumbnail (the game's vtable 0xe023d0, 30 slots)
//
// A real class. Its constructor is hooked for the game's 0x7d8cde, so nothing reaches the game's own table; so is
// SetProduct, which that function calls as well.
class cTSWinProcCatalogThumbnail : public cTSWinProcGridThumbnail {
public:
    static constexpr uint32_t kIID = 0x0bd78a90;
    static constexpr uint32_t kSize = 0x44;
    static constexpr uint32_t kOriginalVTable = 0xe023d0;
    static constexpr uint32_t kNoItem = 0xffffffff;

    // The windows of the thumbnail's script, beside the picture and the button.
    enum Control : uint32_t {
        kFrame = 1,
        kSortsFirstMark = 4,
        kUnavailableMask = 5, // its image has the shape the picture of an unavailable product is cut to
        kBusinessFrame = 6,
        kNotForSaleFrame = 7,
    };

    static const void *OwnVTable();

    cTSWinProcCatalogThumbnail();                    // 0x7ce1f2
    ~cTSWinProcCatalogThumbnail() noexcept override; // 0x7ce241 (deleting: 0x7ce2e4)
    cTSWinProcCatalogThumbnail(const cTSWinProcCatalogThumbnail &) = delete;
    cTSWinProcCatalogThumbnail &operator=(const cTSWinProcCatalogThumbnail &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override;                      // slot 0, 0x7ce31f
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7ce9c3: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x7cec18: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x7ceb83
    uint32_t GetItemId() override { return mItemIndex; }                          // slot 25 (folded)
    uint32_t GetItemData() override { return mIsNotForSale ? 1 : 0; }             // slot 26, 0x7ce316
    void SetSelected(bool selected) override;                                     // slot 27, 0x7ce56d

    ifaces::cIGZWin *GetWindow() const { return mWindow.Get(); }

    // 0x7ce733: shows the product, which is the catalogue's item `index`; false without one, or without a window.
    // `available`: whether the lot has a use for it.
    bool SetProduct(cITSProduct *product, uint32_t index, bool available);
    void Clear();            // 0x7ce303
    void UpdateAffordable(); // 0x7ce98f: again, when the family's funds changed

    cRZAutoRefCount<cITSProduct> mProduct;                 // +0x14
    cRZAutoRefCount<cITSUIThumbnailService> mThumbnails;   // +0x18
    cRZAutoRefCount<cIGZWinBitmap> mFrame;                 // +0x1c: its image has the four frames side by side
    cRZAutoRefCount<cIGZWinBitmap> mBusinessFrame;         // +0x20: instead, with the prices of the lot's business
    cRZAutoRefCount<cIGZWinBitmap> mNotForSaleFrame;       // +0x24: instead, for what a business can't buy
    cRZAutoRefCount<cIGZBuffer> mUnavailableMask;          // +0x28
    cRZAutoRefCount<ifaces::cIGZWin> mSortsFirstMark;      // +0x2c
    // DEVIATION(init): 0x7ce1f2 leaves this one unset; SetProduct writes it.
    bool mIsAvailable = false;      // +0x30
    bool mIsAffordable = false;     // +0x31
    bool mIsSelected = false;       // +0x32
    bool mUsesBusinessPrice = false; // +0x33
    bool mIsNotForSale = false;     // +0x34
    uint32_t mCellIndex = 0;        // +0x38: of the cell in the grid
    uint32_t mItemIndex = kNoItem;  // +0x3c
    uint32_t mUnidentified40 = 0;   // +0x40: unused: only the constructor (0x7ce1f2) writes it

private:
    // The frames in mFrame's image.
    enum class ThumbnailFrame : uint32_t { Unaffordable = 0, Normal = 1, Selected = 2, UnderMouse = 3 };

    void ShowPicture();                    // 0x7ce34d
    void ShowFrame(ThumbnailFrame frame);  // 0x7ce5a7
    void SetUnderMouse(bool under);        // 0x7ce718
    void OnMouseEntered();                 // 0x7ceb47
    void OnMouseLeft();                    // 0x7ceb65
    void ShowPrice();
};
static_assert(sizeof(cTSWinProcCatalogThumbnail) == cTSWinProcCatalogThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcCatalogThumbnail, mProduct) == 0x14, "layout");
static_assert(offsetof(cTSWinProcCatalogThumbnail, mThumbnails) == 0x18, "layout");
static_assert(offsetof(cTSWinProcCatalogThumbnail, mFrame) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcCatalogThumbnail, mBusinessFrame) == 0x20, "layout");
static_assert(offsetof(cTSWinProcCatalogThumbnail, mNotForSaleFrame) == 0x24, "layout");
static_assert(offsetof(cTSWinProcCatalogThumbnail, mUnavailableMask) == 0x28, "layout");
static_assert(offsetof(cTSWinProcCatalogThumbnail, mSortsFirstMark) == 0x2c, "layout");
static_assert(offsetof(cTSWinProcCatalogThumbnail, mIsAvailable) == 0x30, "layout");
static_assert(offsetof(cTSWinProcCatalogThumbnail, mIsAffordable) == 0x31, "layout");
static_assert(offsetof(cTSWinProcCatalogThumbnail, mIsSelected) == 0x32, "layout");
static_assert(offsetof(cTSWinProcCatalogThumbnail, mUsesBusinessPrice) == 0x33, "layout");
static_assert(offsetof(cTSWinProcCatalogThumbnail, mIsNotForSale) == 0x34, "layout");
static_assert(offsetof(cTSWinProcCatalogThumbnail, mCellIndex) == 0x38, "layout");
static_assert(offsetof(cTSWinProcCatalogThumbnail, mItemIndex) == 0x3c, "layout");
static_assert(offsetof(cTSWinProcCatalogThumbnail, mUnidentified40) == 0x40, "layout");

extern "C" const uint8_t cTSWinProcCatalogThumbnail_Constructor; // 0x7ce1f2
extern "C" const OwnedVTable ts2_cTSWinProcCatalogThumbnail_vftable;
inline const void *cTSWinProcCatalogThumbnail::OwnVTable() { return &ts2_cTSWinProcCatalogThumbnail_vftable; }

// The game's RVA of SetProduct (src/hook/tables/cTSWinProcCatalog.cpp).
struct cTSWinProcCatalogThumbnailAdapters {
    static bool __fastcall SetProduct(cTSWinProcCatalogThumbnail *self, void *, cITSProduct *product, uint32_t index,
                                      bool available); // 0x7ce733
};
