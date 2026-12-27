#pragma once
// cTSUICASComponentHair: Create-a-Sim's panel of hair. Its tabs choose the colour, its buttons the outfit category and the
// style. RVAs are 1.18.0.187.
#include "gz/cRZAutoRefCount.h"
#include "ui/CASClothesPanelParts.h"
#include "ui/cIGZWinGrid.h"
#include "ui/cTSUICASComponent.h"

#include <cstddef>
#include <cstdint>

namespace nTSUICAS {

class cITSUICASComponentHair { // without IUnknown's slots
public:
    static constexpr uint32_t kIid = 0x0ced66f0;

    virtual cITSUICASComponent *GetComponent() = 0; // slot 0: this panel, not counted
};

// cTSUICASComponentHair (0x33c bytes; vtables +0 0xddee9c, +0xf8 0xddf180, +0x168 0xddf198, +0x16c 0xddf1f4, +0x290
// 0xddf208). The COM director makes the panel through Create (class id 0x0ced66f4, src/rz/COMDirectorData.cpp).
class cTSUICASComponentHair : public cTSUICASComponent, public cITSUICASComponentHair {
public:
    static constexpr uint32_t kSize = 0x33c;
    static constexpr uint32_t kOriginalVTable = 0xddee9c;
    static constexpr uint32_t kOriginalHandlerVTable = 0xddf180;
    static constexpr uint32_t kOriginalComponentVTable = 0xddf198;
    static constexpr uint32_t kOriginalFilterVTable = 0xddf1f4;
    static constexpr uint32_t kOriginalHairVTable = 0xddf208;
    static const void *OwnVTable();
    static const void *OwnHandlerVTable();
    static const void *OwnComponentVTable();
    static const void *OwnFilterVTable();
    static const void *OwnHairVTable();
    static cITSUICASComponent *__cdecl Create(); // 0x5fd75b: the director's factory

    // The controls of the panel's script.
    static constexpr uint32_t kGridWindow = 0x8cb8c2b9;
    static constexpr uint32_t kNextPageButton = 0xacb8c2cf;
    static constexpr uint32_t kPreviousPageButton = 0x8cb8c2c3;
    static constexpr uint32_t kPageScrollbar = 0xacb8c2e2;
    // The tabs of the colours. A tab's caption is the hair tone it stands for, save the one of the players' own colours.
    static constexpr uint32_t kFirstColorTab = 0x8800;
    static constexpr uint32_t kColorTabCount = 6;
    static constexpr uint32_t kCustomColorTab = 0x8804;
    static constexpr uint32_t kGrayTab = 0x8805;
    static constexpr uint32_t kFirstItemButton = 0x40000000; // the id of a style's button (with the style's index)

    cTSUICASComponentHair();                    // 0x5fd001
    ~cTSUICASComponentHair() noexcept override; // 0x5fd09c (deleting: slot 170, 0x5fd151)

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x5fe291
    uint32_t AddRef() override { return cTSUICASComponent::AddRef(); }
    uint32_t Release() override { return cTSUICASComponent::Release(); }
    bool DoMessage(cGZMessage *message) override; // slot 3 (folded 0x5ef431)
    void RefreshItems() override { Open(); }      // slot 175 (folded 0x5ec867)

    // cITSUICASComponent
    bool Init(cITSUISimEditor *editor) override; // slot 3, 0x5fdd02
    bool Shutdown() override;                    // slot 4, 0x5fe5c5
    bool Update(uint32_t time) override;         // slot 5 (folded 0x5efa3e)
    bool Open() override;                        // slot 6, 0x5fd173
    bool Close() override;                       // slot 7, 0x5fd721
    void NotifyPanels(uint32_t event) override;  // slot 8, 0x5fe9ed
    // Slot 13, 0x5fd7ab: the hair worn in the category; whether it is on the page.
    bool GetSelectedKey(cGZPersistResourceKey *key) override;

    // cITSUICASComponentHair
    cITSUICASComponent *GetComponent() override { return this; } // slot 0 (folded 0x5f2c13)

    // The buttons' handlers.
    void OnItemButton(uint32_t buttonId);          // 0x5fd888
    void OnPageButton(uint32_t buttonId);          // 0x5fda1a
    void OnCategoryButton(uint32_t buttonId);      // 0x5fda5f
    void OnAllCategoriesButton(uint32_t buttonId); // 0x5fdb9b: which of the two does not matter
    void OnColorTab(uint32_t tabId);               // 0x5fdbdd: entered or left

    clothespanel::ItemMap mItems;       // +0x294
    cRZAutoRefCount<cIGZWinGrid> mGrid; // +0x2b4
    bool mShowsCustomColors = false;    // +0x2b8 kCustomColorTab is chosen
    bool mShowsDyed = false;            // +0x2b9 the script's setting: cTSHairFilter::SetShowsDyed
    bool mAllCategories = false;        // +0x2ba a style is for all outfit categories. DEVIATION(init): not set by 0x5fd001
    uint32_t mCategory = 0;             // +0x2bc the index of the outfit category. DEVIATION(init): as mAllCategories
    uint32_t mShownCategory = 0;        // +0x2c0 of the last Open. DEVIATION(init): as mAllCategories
    cTSUITabGroup mColorTabs;           // +0x2c4

private:
    void MaskColorTabs();
    void ListItems();
    void ShowPage();
    void UpdateFilter();          // 0x5fe5db
    void UpdateCategoryButtons(); // 0x5fe312
    void UpdateToggles();         // 0x5fe69f: the tab of the Sim's hair tone and the button of its hair
    void SelectColorTab();
    void SetHair(const cGZPersistResourceKey &hair);
};
static_assert(sizeof(cTSUICASComponentHair) == cTSUICASComponentHair::kSize, "layout");
static_assert(offsetof(cTSUICASComponentHair, mItems) == 0x294, "layout");
static_assert(offsetof(cTSUICASComponentHair, mGrid) == 0x2b4, "layout");
static_assert(offsetof(cTSUICASComponentHair, mShowsDyed) == 0x2b9, "layout");
static_assert(offsetof(cTSUICASComponentHair, mCategory) == 0x2bc, "layout");
static_assert(offsetof(cTSUICASComponentHair, mColorTabs) == 0x2c4, "layout");

// The game's RVA of slot 0 (src/hook/tables/TSUICAS.cpp).
struct cTSUICASComponentHairAdapters {
    static bool __fastcall QueryInterface(cTSUICASComponentHair *self, void *, uint32_t riid, void **ppv);
};

} // namespace nTSUICAS
