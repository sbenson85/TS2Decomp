#pragma once
// cTSUICASComponentClothing: Create-a-Sim's panel of clothes. A row of tabs chooses the outfit category, another the part
// of the body, and the buttons what is worn there. RVAs are 1.18.0.187.
#include "cas/cTSSimOutfitData.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/CASClothesPanelParts.h"
#include "ui/cIGZWinGrid.h"
#include "ui/cTSUICASComponent.h"

#include <cstddef>
#include <cstdint>

namespace nTSUICAS {

class cITSUICASComponentClothing { // no slots, not even IUnknown's: it says that the panel is one of clothes
public:
    static constexpr uint32_t kIid = 0x8c6bd3ed;
};

// cTSUICASComponentClothing (0x3b4 bytes; vtables +0 0xddc264, +0xf8 0xddc544, +0x168 0xddc55c, +0x16c 0xddc5b8). The COM
// director makes the panel through Create (class id 0x8c6bd3f5, src/rz/COMDirectorData.cpp).
class cTSUICASComponentClothing : public cTSUICASComponent, public cITSUICASComponentClothing {
public:
    static constexpr uint32_t kSize = 0x3b4;
    static constexpr uint32_t kOriginalVTable = 0xddc264;
    static constexpr uint32_t kOriginalHandlerVTable = 0xddc544;
    static constexpr uint32_t kOriginalComponentVTable = 0xddc55c;
    static constexpr uint32_t kOriginalFilterVTable = 0xddc5b8;
    static const void *OwnVTable();
    static const void *OwnHandlerVTable();
    static const void *OwnComponentVTable();
    static const void *OwnFilterVTable();
    static cITSUICASComponent *__cdecl Create(); // 0x5ec872: the director's factory

    // cITSUICASComponent::SetFlags. The first and the last are on from the start.
    enum Flag : uint32_t {
        kOpensOnEveryday = 0x1,     // Open goes back to the first category
        kStartsWithoutCategory = 0x2, // Init leaves no category's tab chosen
        kClosesToEveryday = 0x4,    // Close dresses the Sim in its everyday clothes again
    };

    // The controls of the panel's script.
    static constexpr uint32_t kGridWindow = 0x0bd73da0;
    static constexpr uint32_t kNextPageButton = 0x120;
    static constexpr uint32_t kPreviousPageButton = 0x121;
    static constexpr uint32_t kPageScrollbar = 0xec8d06ff;
    // The tabs of the categories: three of everyday clothes, then one for each other category. Each shows its own window.
    static constexpr uint32_t kFirstCategoryTab = 0x2000000;
    static constexpr uint32_t kCategoryTabCount = 10;
    static constexpr uint32_t kEverydayTabCount = 3;
    static constexpr uint32_t kOuterwearTab = 0x2000009;
    static constexpr uint32_t kFirstCategoryWindow = 0x0de60000;
    // The tabs of the parts.
    static constexpr uint32_t kTopTab = 0x1000000;
    static constexpr uint32_t kBottomTab = 0x1000001;
    static constexpr uint32_t kBodyTab = 0x1000002;
    static constexpr uint32_t kPartTabCount = 3;
    static constexpr uint32_t kFirstItemButton = 0x10000000; // the id of an item's button (with the item's index)

    static constexpr uint32_t kNoCategory = 0xffffffffu;

    cTSUICASComponentClothing();                    // 0x5ebdb0
    ~cTSUICASComponentClothing() noexcept override; // 0x5ebea5 (deleting: slot 170, 0x5ebf71)

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x5ecf40
    uint32_t AddRef() override { return cTSUICASComponent::AddRef(); }
    uint32_t Release() override { return cTSUICASComponent::Release(); }
    void RefreshItems() override { Open(); } // slot 175 (folded 0x5ec867)

    // cITSUICASComponent
    bool Init(cITSUISimEditor *editor) override; // slot 3, 0x5eccfe
    bool Shutdown() override;                    // slot 4, 0x5ecfbf
    bool Open() override;                        // slot 6, 0x5ebf93
    bool Close() override;                       // slot 7, 0x5ec830
    void NotifyPanels(uint32_t event) override;  // slot 8, 0x5ed12b
    // Slot 13, 0x5ec8c0: the first item on the page that is worn; false, and nothing in `key`, without one.
    bool GetSelectedKey(cGZPersistResourceKey *key) override;

    // The buttons' handlers.
    void OnItemButton(uint32_t buttonId); // 0x5ec98f
    void OnPageButton(uint32_t buttonId); // 0x5eca86
    void OnCategoryTab(uint32_t tabId);   // 0x5ecae1: entered or left
    void OnPartTab(uint32_t tabId);       // 0x5ecc81: entered or left

    uint8_t mPart = 0;                               // +0x290 nTSCASCore::OutfitPart. DEVIATION(init): not set by 0x5ebdb0
    uint32_t mCategory = kNoCategory;                // +0x294 nTSCASCore::OutfitCategory
    cTSUITabGroup mCategoryTabs;                     // +0x298
    cTSUITabGroup mPartTabs;                         // +0x310
    cRZAutoRefCount<cIGZWinGrid> mGrid;              // +0x388
    clothespanel::ItemMap mItems;                    // +0x38c
    bool mHasSeparates = true;                       // +0x3ac there are tops, bottoms and whole outfits to choose from
    cRZAutoRefCount<nTSCASCore::cITSBinInfo> mCollection; // +0x3b0 listed alone; null: everything

private:
    // The settings of the script for the chosen part.
    struct PageStyle {
        const char *mItemsPerPage;
        const char *mColumnCount;
        const char *mThumbnailScript;
    };
    const PageStyle *GetPageStyle() const; // null for a part without a tab
    uint32_t GetItemsPerPage() const;      // 0 for a part without a tab

    void StartCategory();
    bool HasPartsOf(uint32_t part); // in the chosen category
    bool HasEveryPart();
    void ListItems();
    void ShowPage();
    bool IsWorn(const nTSCASCore::CASItem &item);
    void UpdateToggles(); // 0x5ecfef
};
static_assert(sizeof(cTSUICASComponentClothing) == cTSUICASComponentClothing::kSize, "layout");
static_assert(offsetof(cTSUICASComponentClothing, mPart) == 0x290, "layout");
static_assert(offsetof(cTSUICASComponentClothing, mCategoryTabs) == 0x298, "layout");
static_assert(offsetof(cTSUICASComponentClothing, mPartTabs) == 0x310, "layout");
static_assert(offsetof(cTSUICASComponentClothing, mItems) == 0x38c, "layout");
static_assert(offsetof(cTSUICASComponentClothing, mCollection) == 0x3b0, "layout");

// The game's RVA of slot 0 (src/hook/tables/TSUICAS.cpp).
struct cTSUICASComponentClothingAdapters {
    static bool __fastcall QueryInterface(cTSUICASComponentClothing *self, void *, uint32_t riid, void **ppv);
};

} // namespace nTSUICAS
