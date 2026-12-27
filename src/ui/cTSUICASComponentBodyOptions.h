#pragma once
// cTSUICASComponentBodyOptions: Create-a-Sim's panel of the ears or the tails a pet can have. RVAs are 1.18.0.187.
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cRZAutoRefCount.h"
#include "ui/CASClothesPanelParts.h"
#include "ui/cIGZWinGrid.h"
#include "ui/cTSUICASComponent.h"

#include <cstddef>
#include <cstdint>

class cIGZBuffer;

namespace nTSUICAS {

class cITSUICASComponentBodyOptions : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x719a9d02;

    virtual void SetSubtype(uint32_t subtype) = 0;                    // slot 3: 0 ears, 1 tails
    virtual void SetChosen(const cGZPersistResourceKey *family) = 0;  // slot 4: the button that is down
    virtual const cGZPersistResourceKey *GetChosen() = 0;             // slot 5: zero without one
    virtual cITSUICASComponent *GetComponent() = 0;                   // slot 6: this panel, not counted
};

// cTSUICASComponentBodyOptions (0x2d8 bytes; vtables +0 0xde0634, +0xf8 0xde0914, +0x168 0xde092c, +0x16c 0xde0988, +0x290
// 0xde099c). The COM director makes the panel through Create (class id 0x719a9d09, src/rz/COMDirectorData.cpp).
class cTSUICASComponentBodyOptions : public cTSUICASComponent, public cITSUICASComponentBodyOptions {
public:
    using Key = cGZPersistResourceKey;
    static constexpr uint32_t kSize = 0x2d8;
    static constexpr uint32_t kOriginalVTable = 0xde0634;
    static constexpr uint32_t kOriginalHandlerVTable = 0xde0914;
    static constexpr uint32_t kOriginalComponentVTable = 0xde092c;
    static constexpr uint32_t kOriginalFilterVTable = 0xde0988;
    static constexpr uint32_t kOriginalOptionsVTable = 0xde099c;
    static const void *OwnVTable();
    static const void *OwnHandlerVTable();
    static const void *OwnComponentVTable();
    static const void *OwnFilterVTable();
    static const void *OwnOptionsVTable();
    static cITSUICASComponent *__cdecl Create(); // 0x605d63: the director's factory

    // The controls of the panel's script, and the one whose captions are the panel's settings.
    static constexpr uint32_t kGridWindow = 0x4011;
    static constexpr uint32_t kNextPageButton = 0x4009;
    static constexpr uint32_t kPreviousPageButton = 0x4008;
    static constexpr uint32_t kPageScrollbar = 0xec8d06ff;
    static constexpr uint32_t kSettings = 0x919d8269;
    static constexpr uint32_t kFirstItemButton = 0x20000000; // the id of an option's button (with the option's index)

    cTSUICASComponentBodyOptions();                    // 0x605559
    ~cTSUICASComponentBodyOptions() noexcept override; // 0x6055fe (deleting: slot 170, 0x605689)

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x60610f
    uint32_t AddRef() override { return cTSUICASComponent::AddRef(); }
    uint32_t Release() override { return cTSUICASComponent::Release(); }
    void RefreshItems() override { Open(); } // slot 175 (folded 0x5ec867)

    // cITSUICASComponent
    bool Init(cITSUISimEditor *editor) override; // slot 3, 0x605fb0
    bool Shutdown() override;                    // slot 4, 0x6061ab
    bool Update(uint32_t time) override;         // slot 5, 0x6060dc: does what the last click asked for
    bool Open() override;                        // slot 6, 0x6056ab
    void NotifyPanels(uint32_t event) override;  // slot 8, 0x606305
    bool GetSelectedKey(Key *key) override;      // slot 13, 0x605dac: the chosen option's own key, if it is listed

    // cITSUICASComponentBodyOptions
    void SetSubtype(uint32_t subtype) override;                  // slot 3, 0x606190
    void SetChosen(const Key *family) override;                  // slot 4, 0x606173
    const Key *GetChosen() override { return &mChosen; }         // slot 5 (folded 0x158f90)
    cITSUICASComponent *GetComponent() override { return this; } // slot 6 (folded 0x5f2c13)

    // The buttons' handlers.
    void OnItemButton(uint32_t buttonId); // (folded 0x5fa99a, cTSUICASComponentOverlays' too)
    void OnPageButton(uint32_t buttonId); // 0x605e29

    // An option is known by its family: the options that are the same for Sims of other ages and genders share it.
    // DEVIATION(init): 0x605559 leaves mIsClicked, mClickedItem and mHasChosen as the memory had them.
    bool mIsClicked = false;            // +0x294 mClickedItem waits for the next Update
    uint32_t mClickedItem = 0;          // +0x298
    uint32_t mSubtype = 0;              // +0x29c
    cRZAutoRefCount<cIGZWinGrid> mGrid; // +0x2a0
    bool mHasChosen = false;            // +0x2a4
    Key mChosen{};                      // +0x2a8 a family
    clothespanel::ItemMap mItems;       // +0x2b8

private:
    uint32_t GetItemsPerPage() const;
    bool ListItems(); // false when there are none at all
    void ShowPage();
    cRZAutoRefCount<ifaces::cIGZWin> AddItemThumbnail(uint32_t id, const nTSCASCore::CASItem &item);
    void ChooseItem(uint32_t id); // 0x605e5f
    void UpdateToggles();         // 0x6061ce
};
static_assert(sizeof(cTSUICASComponentBodyOptions) == cTSUICASComponentBodyOptions::kSize, "layout");
static_assert(offsetof(cTSUICASComponentBodyOptions, mIsClicked) == 0x294, "layout");
static_assert(offsetof(cTSUICASComponentBodyOptions, mSubtype) == 0x29c, "layout");
static_assert(offsetof(cTSUICASComponentBodyOptions, mChosen) == 0x2a8, "layout");
static_assert(offsetof(cTSUICASComponentBodyOptions, mItems) == 0x2b8, "layout");

// The game's RVA of slot 0 (src/hook/tables/TSUICAS.cpp).
struct cTSUICASComponentBodyOptionsAdapters {
    static bool __fastcall QueryInterface(cTSUICASComponentBodyOptions *self, void *, uint32_t riid, void **ppv);
};

} // namespace nTSUICAS
