#pragma once
// cTSUICASComponentPetGenetics: Create-a-Sim's panel of a pet's shape, with a row of tabs for dogs and one for cats. A tab
// has up to four panels of its own; the panel itself changes the eye colours and the shape of the ears. RVAs are 1.18.0.187.
#include "cas/cTSSimOutfitData.h" // CoatShapeMod
#include "ui/cITSUICASComponentOverlays.h"
#include "ui/cTSUICASComponent.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <unordered_map>

namespace nTSUICAS {

// What the panel is asked for: a face without functions or data of its own.
class cITSUICASComponentPetGenetics {
public:
    static constexpr uint32_t kIid = 0x11390e39;
};

// cTSUICASComponentPetGenetics (0x3e0 bytes; vtables +0 0xddf7bc, +0xf8 0xddfa9c, +0x168 0xddfab4, +0x16c 0xddfb10). The COM
// director makes the panel through Create (src/rz/COMDirectorData.cpp has the class id).
class cTSUICASComponentPetGenetics : public cTSUICASComponent, public cITSUICASComponentPetGenetics {
public:
    using Key = cGZPersistResourceKey;
    static constexpr uint32_t kSize = 0x3e0;
    static constexpr uint32_t kOriginalVTable = 0xddf7bc;
    static constexpr uint32_t kOriginalHandlerVTable = 0xddfa9c;
    static constexpr uint32_t kOriginalComponentVTable = 0xddfab4;
    static constexpr uint32_t kOriginalFilterVTable = 0xddfb10;
    static const void *OwnVTable();
    static const void *OwnHandlerVTable();
    static const void *OwnComponentVTable();
    static const void *OwnFilterVTable();
    static cITSUICASComponent *__cdecl Create(); // 0x5ffc27: the director's factory

    // The tabs: the row's first id and the tab's index.
    static constexpr uint32_t kFirstDogTab = 0x4cb80000;
    static constexpr uint32_t kFirstCatTab = 0x4cb40000;
    static constexpr uint32_t kTabCount = 10; // the script has no tab 8
    static constexpr uint32_t kEyesTab = 1;
    static constexpr uint32_t kEarShapeTab = 6; // only dogs have it
    static constexpr uint32_t kFurAccessoriesTab = 7; // the fur accessories; Open (0x5ff9a7) shows its button
    static constexpr uint32_t kStartTab = 9;
    static constexpr uint32_t kDogTabsWindow = 0xca0;
    static constexpr uint32_t kCatTabsWindow = 0xca1;

    // The buttons for which eye the colour is for.
    static constexpr uint32_t kBothEyesButton = 0xf179f443;
    static constexpr uint32_t kAltEyeButton = 0xf179f455;
    static constexpr uint32_t kMainEyeButton = 0x1179f46f;
    enum EyeChoice : uint32_t { kBothEyes = 0, kAltEye = 1, kMainEye = 2 };

    // The ears: a button for none and for each of the shapes, and how strong the shape is.
    static constexpr uint32_t kNoShapeButton = 0x51e50000;
    static constexpr uint32_t kShapeCount = 7;
    static constexpr uint32_t kWeakerButton = 0x51e500f1;
    static constexpr uint32_t kStrongerButton = 0x51e500f2;
    static constexpr uint32_t kShapeSlider = 0x51e500f3;

    cTSUICASComponentPetGenetics();                    // 0x5ff7e6
    ~cTSUICASComponentPetGenetics() noexcept override; // 0x5ff8d8 (deleting: slot 170, 0x5ff985)

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x600f33

    bool DoMessage(cGZMessage *message) override; // slot 3, 0x5ffb6d
    void RefreshItems() override;                 // slot 175, 0x5ffb38: the panels of the edited pet's tab

    // cITSUICASComponent
    bool Init(cITSUISimEditor *editor) override; // slot 3, 0x6004b2
    bool Shutdown() override;                    // slot 4, 0x60119f
    bool Update(uint32_t time) override;         // slot 5, 0x600cf6: the ears follow the slider
    bool Open() override;                        // slot 6, 0x5ff9a7
    bool Close() override;                       // slot 7 (folded 0x5ef3e1)
    void NotifyPanels(uint32_t event) override;  // slot 8, 0x6015c3: SimEditorChange bits

    // cIGZWinMessageFilter
    bool FilterMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x5ffbdd: the eyes' buttons

    // The controls' handlers.
    void OnTab(uint32_t tabId);         // 0x60002f, 0x6001fd, 0x600248, 0x60041c, 0x600467: entered or left
    void OnEyesTab(uint32_t tabId);     // 0x60007a
    void OnEarShapeTab(uint32_t tabId); // 0x6000ed
    void OnShapeButton(uint32_t buttonId);                // 0x5ffc95
    void OnShapeSlider(uint32_t sliderId, bool released); // 0x5fffdc

    // The panels of a tab, by their place in it; null for one it lacks. mPanels counts them.
    using TabPanels = std::array<cITSUICASComponent *, 4>;

    std::unordered_map<uint32_t, TabPanels> mDogPanels;         // +0x290 by the tab's id
    std::unordered_map<uint32_t, TabPanels> mCatPanels;         // +0x2b0
    cTSUITabGroup mDogTabs;                                     // +0x2d0
    cTSUITabGroup mCatTabs;                                     // +0x348
    uint32_t mEyeChoice = kBothEyes;                            // +0x3c0
    Key mEyeColor{};                                            // +0x3c4: of that eye
    bool mRecordsUndo = true;                                   // +0x3d4: Update does when it has changed the ears
    bool mSliderMoved = false;                                  // +0x3d5
    bool mIsUpdating = false;                                   // +0x3d6
    float mShapeAmount = 1.0f; // +0x3d8: for the next shape. DEVIATION(init): 0x5ff7e6 leaves it as the memory had it
    cRZAutoRefCount<cITSUICASComponentOverlays> mEyeOverlays;   // +0x3dc

private:
    using ShapeMod = nTSCASCore::CoatShapeMod;

    bool ShowsCats(); // 0x600cdd
    cTSUITabGroup &ShownTabs() { return ShowsCats() ? mCatTabs : mDogTabs; }
    void ShowSpeciesTabs();                                                     // 0x601460
    void TakeTabPanels(uint32_t windowId, uint32_t dogTab, uint32_t catTab);    // 0x600a71
    void SetUpTabs(cTSUITabGroup &tabs, uint32_t firstTab);
    void RequestTabCamera(uint32_t tabId);
    void ShowTabPanels(uint32_t tabId);                                         // 0x600293
    void ChooseEye(uint32_t choice, bool always);                               // 0x600f8c
    void OnEyeButton(uint32_t buttonId);                                        // 0x5ffe9d
    void OnEyeColorChosen(uint32_t panelId);                                    // 0x5ffed3; the id is not used
    void UpdateShapeControls(const ShapeMod &shape, bool isNewTab);             // 0x6011de
    void RefreshBody();
};
static_assert(sizeof(cTSUICASComponentPetGenetics) == cTSUICASComponentPetGenetics::kSize, "layout");
static_assert(offsetof(cTSUICASComponentPetGenetics, mDogPanels) == 0x290, "layout");
static_assert(offsetof(cTSUICASComponentPetGenetics, mDogTabs) == 0x2d0, "layout");
static_assert(offsetof(cTSUICASComponentPetGenetics, mEyeChoice) == 0x3c0, "layout");
static_assert(offsetof(cTSUICASComponentPetGenetics, mShapeAmount) == 0x3d8, "layout");
static_assert(offsetof(cTSUICASComponentPetGenetics, mEyeOverlays) == 0x3dc, "layout");

// The game's RVA of slot 0 (src/hook/tables/TSUICAS.cpp).
struct cTSUICASComponentPetGeneticsAdapters {
    static bool __fastcall QueryInterface(cTSUICASComponentPetGenetics *self, void *, uint32_t riid, void **ppv);
};

} // namespace nTSUICAS
