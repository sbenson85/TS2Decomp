#pragma once
// cTSUICASComponentAccessories: Create-a-Sim's panel of what is worn on the face and of jewelry. It lists nothing itself:
// its tabs tell the panels of overlays inside it (cITSUICASComponentOverlays) what to list. RVAs are 1.18.0.187.
#include "ui/cITSUICASComponentOverlays.h"
#include "ui/cTSUICASComponent.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <set>

namespace nTSUICAS {

class cITSUICASComponentAccessories { // no slots, as cITSUICASComponentClothing
public:
    static constexpr uint32_t kIid = 0x4c6c0893;
};

// cTSUICASComponentAccessories (0x398 bytes; vtables +0 0xddcf5c, +0xf8 0xddd23c, +0x168 0xddd254, +0x16c 0xddd2b0). The
// COM director makes the panel through Create (class id 0x4c6c0899, src/rz/COMDirectorData.cpp).
class cTSUICASComponentAccessories : public cTSUICASComponent, public cITSUICASComponentAccessories {
public:
    static constexpr uint32_t kSize = 0x398;
    static constexpr uint32_t kOriginalVTable = 0xddcf5c;
    static constexpr uint32_t kOriginalHandlerVTable = 0xddd23c;
    static constexpr uint32_t kOriginalComponentVTable = 0xddd254;
    static constexpr uint32_t kOriginalFilterVTable = 0xddd2b0;
    static const void *OwnVTable();
    static const void *OwnHandlerVTable();
    static const void *OwnComponentVTable();
    static const void *OwnFilterVTable();
    static cITSUICASComponent *__cdecl Create(); // 0x5f0566: the director's factory

    // The tabs: one for each kind of overlay on the face, the one that comes up first, which has none, and jewelry's.
    static constexpr uint32_t kFirstTab = 0x6c6e0000;
    static constexpr uint32_t kTabCount = 7;
    static constexpr uint32_t kStartTab = 0x6c6e0002;
    static constexpr uint32_t kJewelryTab = 0x6c6e0006;
    // The window a tab shows is its own, when the script has one with this bit, or the one they share; and one more.
    static constexpr uint32_t kTabWindowBit = 0x1000;
    static constexpr uint32_t kSharedTabWindow = 0x6c6e1000;
    static constexpr uint32_t kFirstTabWindow = 0x0de60000;
    // The tabs of the kinds of jewelry.
    static constexpr uint32_t kEarringsTab = 0x6600;
    static constexpr uint32_t kNecklacesTab = 0x6601;
    static constexpr uint32_t kBraceletsTab = 0x6602;
    static constexpr uint32_t kRingsTab = 0x6603;
    static constexpr uint32_t kFaceJewelryTab = 0x6604;
    static constexpr uint32_t kJewelryTabCount = 5;
    // Jewelry worn left and right has a panel for each side; the rest has one.
    static constexpr uint32_t kPairWindow = 0x10006600;
    static constexpr uint32_t kSingleWindow = 0x10006601;
    // The panels of overlays.
    static constexpr uint32_t kOverlaysPanel = 0x6ca52066;
    static constexpr uint32_t kSinglePanel = 0x6ca52070;
    static constexpr uint32_t kLeftPanel = 0x6ca52071;
    static constexpr uint32_t kRightPanel = 0x6ca52072;

    cTSUICASComponentAccessories();                    // 0x5efdc3
    ~cTSUICASComponentAccessories() noexcept override; // 0x5efe3f (deleting: slot 170, 0x5efeec)

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x5f1471
    uint32_t AddRef() override { return cTSUICASComponent::AddRef(); }
    uint32_t Release() override { return cTSUICASComponent::Release(); }
    void RefreshItems() override; // slot 175, 0x5f0524

    // cITSUICASComponent
    bool Init(cITSUISimEditor *editor) override; // slot 3, 0x5f0fac
    bool Shutdown() override { return cTSUICASComponent::Shutdown(); } // slot 4, 0x5f1b6f
    bool Open() override;                        // slot 6, 0x5eff0e
    bool Close() override;                       // slot 7, 0x5f04d3

    // The buttons' handlers.
    void OnTab(uint32_t tabId);                    // 0x5f0b9f: entered or left
    void OnJewelryTab(uint32_t tabId);             // 0x5f079f: entered or left
    void OnCategoryButton(uint32_t buttonId);      // 0x5f0602
    void OnAllCategoriesButton(uint32_t buttonId); // 0x5f075d: which of the two does not matter

    uint32_t mCategory = 0;         // +0x290 the index of the outfit category jewelry is chosen for. DEVIATION(init): this and
    uint32_t mPreviousCategory = 0; // +0x294 the next two are not set by 0x5efdc3
    bool mAllCategories = false;    // +0x298 jewelry is worn in all of them
    cTSUITabGroup mFaceTabs;        // +0x29c kFirstTab...
    cTSUITabGroup mJewelryTabs;     // +0x314 kEarringsTab...
    // +0x38c: unused: cleared by 0x5efdc3 and let go by 0x5efe3f; nothing sets them
    cRZAutoRefCount<cIGZUnknown> mUnidentified38c[3];

private:
    using Numbers = std::list<uint32_t>;

    void AddOverlaysPanel(uint32_t id);
    void SetUpJewelry(); // 0x5f11b2 (it answers 1)
    void EnableTabs();
    void EnableJewelryTabs();
    void SelectFirstTab();
    // 0x5f0d97: whether the edited Sim can wear an overlay of one of the subtypes, in one of the bins, or for none in any.
    bool HasOverlays(const std::set<uint32_t> &subtypes, const std::set<uint32_t> &bins);
    void UpdateCategoryButtons(); // 0x5f14ca

    // What the panels of jewelry list: the overlays of the subtypes in the given bins.
    void ShowSingle(Numbers subtypes, Numbers bins);               // 0x5f1790
    void ShowPair(Numbers subtypes, Numbers left, Numbers right); // 0x5f1956
    void OpenJewelryPanel(uint32_t id, const Numbers &subtypes, const Numbers &bins);
    void SetPanelCategory(uint32_t id);
};
static_assert(sizeof(cTSUICASComponentAccessories) == cTSUICASComponentAccessories::kSize, "layout");
static_assert(offsetof(cTSUICASComponentAccessories, mCategory) == 0x290, "layout");
static_assert(offsetof(cTSUICASComponentAccessories, mFaceTabs) == 0x29c, "layout");
static_assert(offsetof(cTSUICASComponentAccessories, mJewelryTabs) == 0x314, "layout");
static_assert(offsetof(cTSUICASComponentAccessories, mUnidentified38c) == 0x38c, "layout");

// The game's RVA of slot 0 (src/hook/tables/TSUICAS.cpp).
struct cTSUICASComponentAccessoriesAdapters {
    static bool __fastcall QueryInterface(cTSUICASComponentAccessories *self, void *, uint32_t riid, void **ppv);
};

} // namespace nTSUICAS
