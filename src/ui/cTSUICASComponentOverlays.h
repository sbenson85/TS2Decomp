#pragma once
// cTSUICASComponentOverlays: Create-a-Sim's panel of what is laid over a Sim's skin ("overlays"): make-up, facial hair,
// eye colours, glasses, jewelry. Its buttons put them on the edited Sim and take them off, or give the one chosen to
// another panel. RVAs are 1.18.0.187.
#include "ui/CASPanelParts.h"
#include "ui/cITSUICASComponentOverlays.h"
#include "ui/cTSUICASComponent.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <map>
#include <set>
#include <unordered_map>

namespace nTSCASCore {
class cITSBinInfo;
class cITSSkinEntryBase;
} // namespace nTSCASCore

namespace nTSUICAS {

// cTSUICASComponentOverlays (0x338 bytes; vtables +0 0xdde564, +0xf8 0xdde844, +0x168 0xdde85c, +0x16c 0xdde8b8, +0x290
// 0xdde8cc). The COM director makes the panel through Create (src/rz/COMDirectorData.cpp has the class id).
class cTSUICASComponentOverlays : public cTSUICASComponent, public cITSUICASComponentOverlays {
public:
    static constexpr uint32_t kSize = 0x338;
    static constexpr uint32_t kOriginalVTable = 0xdde564;
    static constexpr uint32_t kOriginalHandlerVTable = 0xdde844;
    static constexpr uint32_t kOriginalComponentVTable = 0xdde85c;
    static constexpr uint32_t kOriginalFilterVTable = 0xdde8b8;
    static constexpr uint32_t kOriginalOverlaysVTable = 0xdde8cc;
    static const void *OwnVTable();
    static const void *OwnHandlerVTable();
    static const void *OwnComponentVTable();
    static const void *OwnFilterVTable();
    static const void *OwnOverlaysVTable();
    static cITSUICASComponent *__cdecl Create(); // 0x5fa752: the director's factory

    static constexpr uint32_t kSettings = 0xaca52919;        // the child whose captions hold the panel's settings
    static constexpr uint32_t kFirstItemButton = 0x20000000; // the id of an item's button (with the item's index)
    static constexpr uint32_t kStrengthSlider = 0xd1ae6b18;

    // The subtypes the panel does something of its own for.
    enum Subtype : uint32_t { kEyeColor = 3, kJewelry = 8 };
    // The layers of jewelry, a place on the body each.
    static constexpr uint32_t kFirstJewelryLayer = 0x32;
    static constexpr uint32_t kLastJewelryLayer = 0x40;

    cTSUICASComponentOverlays();                    // 0x5f94f3
    ~cTSUICASComponentOverlays() noexcept override; // 0x5f9678 (deleting: slot 170, 0x5f980a)

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x5fb48e
    uint32_t AddRef() override { return cTSUICASComponent::AddRef(); }
    uint32_t Release() override { return cTSUICASComponent::Release(); }
    bool DoMessage(cGZMessage *message) override; // slot 3, 0x5fa6e6
    void RefreshItems() override { Open(); }      // slot 175 (folded 0x5ec867)

    // cITSUICASComponent
    bool Init(cITSUISimEditor *editor) override; // slot 3, 0x5fafbb
    bool Shutdown() override;                    // slot 4, 0x5fbb0b
    bool Update(uint32_t time) override;         // slot 5, 0x5fb453
    bool Open() override;                        // slot 6, 0x5f982c
    bool Close() override;                       // slot 7, 0x5fa6d0
    void NotifyPanels(uint32_t event) override;  // slot 8, 0x5fbfc0
    // Slot 13, 0x5fa828: whether an overlay on the page is on the Sim or chosen. It leaves `key` alone.
    bool GetSelectedKey(Key *key) override;

    // cITSUICASComponentOverlays
    void SetSubtypes(const std::list<uint32_t> *subtypes) override; // slot 3, 0x5fbabd
    void SetLayers(const std::list<uint32_t> *layers) override;     // slot 4, 0x5fba6f
    bool SetStrength(int32_t strength, bool isShown) override;      // slot 5, 0x5fb757
    int32_t GetStrength() override;                                 // slot 6, 0x5fa79b
    void SetTarget(cITSUICASComponent *target) override { mTarget.Assign(target); } // slot 7, 0x5fb74f (eax-ignored)
    void SetChosenFamily(const Key *family) override;               // slot 8, 0x5fb801
    const Key *GetChosenFamily() override { return &mChosenFamily; } // slot 9 (folded 0x474200)
    void SetHousehold(cITSFamily *household) override;              // slot 10, 0x5fb7f9 (eax-ignored)
    cITSUICASComponent *GetComponent() override { return this; }    // slot 11 (folded 0x5f2c13)
    void SetCategory(uint32_t category) override;                   // slot 12, 0x5fb81e

    // The buttons' handlers.
    void OnPageButton(uint32_t buttonId);         // 0x5fa9ae
    void OnItemButton(uint32_t buttonId);         // 0x5fa99a
    void OnDisabledItemButton(uint32_t) {}        // (folded with every empty one)

    bool mIsClicked;                                                       // +0x294 an item, since the last Update
    bool mHasRemoveButton;                                                 // +0x295 the first item takes everything off
    bool mDisablesItems;                                                   // +0x296 those that would not be seen
    bool mHasOverlay;                                                      // +0x297 one of the items is on or chosen
    uint32_t mClickedItem;                                                 // +0x298 its button's id
    // +0x29c: unused: no method touches it, nor does 0x5f94f3 set it
    uint32_t mUnidentified29c;
    ItemWindows mItemWindows;                                              // +0x2a0
    std::set<uint32_t> mSubtypes;                                          // +0x2c0
    std::set<uint32_t> mLayers;                                            // +0x2c8
    cRZAutoRefCount<cIGZWinGrid> mGrid;                                    // +0x2d0
    Key mChosenFamily{};                                                   // +0x2d4 for the target
    cRZAutoRefCount<cITSUICASComponent> mTarget;                           // +0x2e4
    cRZAutoRefCount<cITSFamily> mHousehold;                                // +0x2e8
    cRZAutoRefCount<nTSCASCore::cITSBinInfo> mJewelryBin;                  // +0x2ec
    std::unordered_map<uint32_t, nTSCASCore::CASItemVector> mItems;        // +0x2f0 by the button's id
    std::map<uint32_t, SimOverlayKeys> mJewelryChosen;                     // +0x310 families by category and layer
    uint32_t mCategory;                                                    // +0x318 the index of an outfit category
    uint32_t mPreviousCategory;                                            // +0x31c
    uint32_t mJewelryLayer;                                                // +0x320 of the jewelry clicked last
    // +0x324: unused, as +0x29c (0x5f94f3 clears it)
    Key mUnidentified324{};
    uint32_t mUnidentified334;                                             // +0x334: unused, as +0x29c

private:
    using SkinEntry = nTSCASCore::cITSSkinEntryBase;
    struct Thumbnail;

    bool HasSubtype(uint32_t subtype) const { return mSubtypes.count(subtype) != 0; } // 0x5fb41b
    void SetJewelryBin(const char *name);                                             // 0x5fb706
    std::list<uint32_t> ReadNumbers(const char *setting) const;
    void SendToTarget(int32_t command, uint32_t value);

    nTSCASCore::CASItemVector FindOverlays();
    bool ListsOverlay(SkinEntry *overlay) const;
    void ListItems(const nTSCASCore::CASItemVector &found);
    void ShowPage();
    void DescribeItem(const cRZString &name, const nTSCASCore::CASItemVector &items, bool showsHidden, Thumbnail &thumbnail);
    bool CanBeSeen(const nTSCASCore::CASItemVector &items);

    SkinEntry *OverlayOfItem(uint32_t id) const;
    bool IsOnSim(const cRZString &name); // an overlay, by the name the body part system knows its family by
    bool IsOnOrChosen(const cRZString &name, SkinEntry *overlay);
    void UpdateToggles();        // 0x5fbd04
    void UpdateJewelryToggles(); // 0x5fbb53: from what the editor says the Sim wears in the category

    void ClickItem(uint32_t id); // 0x5fa9e4
    void ChooseForTarget(uint32_t id, const cRZString &name);
    void TakeAllOff();
    void ToggleOnSim(uint32_t id, const cRZString &name, cIGZWinBtn *button);
    void WearJewelry(SkinEntry *overlay);
    void TakeOff(const cRZString &name);
    void ForgetJewelry(uint32_t partKind, uint32_t partSubKind, const char *name); // 0x5fb4fa: the editor's keys of a family's
    void WearCategoryJewelry(uint32_t category, bool on);
    uint32_t EditedCategory();
    void ShowOnSim(int32_t changes);
};
static_assert(sizeof(cTSUICASComponentOverlays) == cTSUICASComponentOverlays::kSize, "layout");
static_assert(offsetof(cTSUICASComponentOverlays, mIsClicked) == 0x294, "layout");
static_assert(offsetof(cTSUICASComponentOverlays, mItemWindows) == 0x2a0, "layout");
static_assert(offsetof(cTSUICASComponentOverlays, mSubtypes) == 0x2c0, "layout");
static_assert(offsetof(cTSUICASComponentOverlays, mChosenFamily) == 0x2d4, "layout");
static_assert(offsetof(cTSUICASComponentOverlays, mItems) == 0x2f0, "layout");
static_assert(offsetof(cTSUICASComponentOverlays, mJewelryChosen) == 0x310, "layout");
static_assert(offsetof(cTSUICASComponentOverlays, mUnidentified334) == 0x334, "layout");

// The game's RVA of slot 0 (src/hook/tables/TSUICAS.cpp).
struct cTSUICASComponentOverlaysAdapters {
    static bool __fastcall QueryInterface(cTSUICASComponentOverlays *self, void *, uint32_t riid, void **ppv);
};

} // namespace nTSUICAS
