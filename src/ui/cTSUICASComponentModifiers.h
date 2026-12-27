#pragma once
// cTSUICASComponentModifiers: Create-a-Sim's panel of sliders that each change one thing about the edited Sim's face or
// body ("modifiers"), with a button at both ends for a step that way. RVAs are 1.18.0.187.
#include "ui/CASPanelParts.h"
#include "ui/cTSUICASComponent.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <set>
#include <unordered_map>

namespace nTSCASCore {
class cITSBinInfo;
class cITSPartModifierEntry;
} // namespace nTSCASCore

namespace nTSUICAS {

// What a modifiers panel is asked for: which modifiers it lists.
class cITSUICASComponentModifiers : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xcca4d188;

    virtual void SetGroups(const std::list<uint32_t> *groups) = 0; // slot 3: the modifiers' group numbers; empty for all
    virtual void SetBin(const char *name) = 0;                     // slot 4: null for every bin's
    virtual cITSUICASComponent *GetComponent() = 0;                // slot 5: this panel, not counted
};

// cTSUICASComponentModifiers (0x32c bytes; vtables +0 0xdde020, +0xf8 0xdde300, +0x168 0xdde318, +0x16c 0xdde374, +0x290
// 0xdde388). The COM director makes the panel through Create (src/rz/COMDirectorData.cpp has the class id).
class cTSUICASComponentModifiers : public cTSUICASComponent, public cITSUICASComponentModifiers {
public:
    static constexpr uint32_t kSize = 0x32c;
    static constexpr uint32_t kOriginalVTable = 0xdde020;
    static constexpr uint32_t kOriginalHandlerVTable = 0xdde300;
    static constexpr uint32_t kOriginalComponentVTable = 0xdde318;
    static constexpr uint32_t kOriginalFilterVTable = 0xdde374;
    static constexpr uint32_t kOriginalModifiersVTable = 0xdde388;
    static const void *OwnVTable();
    static const void *OwnHandlerVTable();
    static const void *OwnComponentVTable();
    static const void *OwnFilterVTable();
    static const void *OwnModifiersVTable();
    static cITSUICASComponent *__cdecl Create(); // 0x5f857f: the director's factory

    static constexpr uint32_t kSettings = 0xaca51846; // the child whose captions hold the panel's settings
    // The ids of an item's window (with the item's index), of its slider and of its buttons.
    static constexpr uint32_t kFirstItemWindow = 0x88000000;
    static constexpr uint32_t kItemSlider = 0x20000;
    static constexpr uint32_t kLessButton = 0x10000;
    static constexpr uint32_t kMoreButton = 0x100000;

    // The sides of zero a modifier can go to (cITSPartModifierEntry::GetValidRange).
    enum ValidRange : uint32_t { kPositiveRange = 1, kNegativeRange = 2, kWholeRange = 3 };

    cTSUICASComponentModifiers();                    // 0x5f7147
    ~cTSUICASComponentModifiers() noexcept override; // 0x5f721a (deleting: slot 170, 0x5f72f2)

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x5f8da6
    uint32_t AddRef() override { return cTSUICASComponent::AddRef(); }
    uint32_t Release() override { return cTSUICASComponent::Release(); }
    bool DoMessage(cGZMessage *message) override; // slot 3, 0x5f84f5
    void RefreshItems() override { Open(); }      // slot 175 (folded 0x5ec867)

    // cITSUICASComponent
    bool Init(cITSUISimEditor *editor) override; // slot 3, 0x5f8a19
    bool Shutdown() override;                    // slot 4, 0x5f8e99
    bool Update(uint32_t time) override;         // slot 5, 0x5f8be3
    bool Open() override;                        // slot 6, 0x5f7314
    bool Close() override;                       // slot 7, 0x5f84d4
    void NotifyPanels(uint32_t event) override;  // slot 8, 0x5f8ef7

    // cITSUICASComponentModifiers
    void SetGroups(const std::list<uint32_t> *groups) override;  // slot 3, 0x5f8e4b
    void SetBin(const char *name) override;                      // slot 4, 0x5f8e0a
    cITSUICASComponent *GetComponent() override { return this; } // slot 5 (folded 0x5f2c13)

    // The buttons' handlers.
    void OnPageButton(uint32_t buttonId); // 0x5f876e
    void OnStepButton(uint32_t buttonId); // 0x5f85c8

    // The found modifiers of one side of zero by the item's index: several when an age or a body has its own.
    using SideItems = std::unordered_map<uint32_t, nTSCASCore::CASItemVector>;

    uint32_t mSelectedItem;                        // +0x294 its window's id
    float mMinimumWeight;                          // +0x298 of the last item touched
    float mMaximumWeight;                          // +0x29c
    SliderPosition mSliderPosition;                // +0x2a0
    bool mIsApplying;                              // +0x2b0
    bool mHasMoved;                                // +0x2b1 a slider, since the last Update
    ItemWindows mItemWindows;                      // +0x2b4
    cRZAutoRefCount<cIGZWinGrid> mGrid;            // +0x2d4
    cRZAutoRefCount<cIGZWinSlider> mSlider;        // +0x2d8 the one that moved
    std::set<uint32_t> mGroups;                    // +0x2dc
    cRZAutoRefCount<nTSCASCore::cITSBinInfo> mBin; // +0x2e4
    SideItems mPositiveItems;                      // +0x2e8
    SideItems mNegativeItems;                      // +0x308
    bool mIsLetGo;                                 // +0x328 no slider is being dragged: a change is an undo step
    bool mIsReversed = false;                      // +0x329 the sliders have the positive side on the left

private:
    // One modifier on the page: its two sides, either of which can be missing (null).
    struct PageItem {
        const cRZString &mName;
        const nTSCASCore::CASItemVector *mPositive;
        const nTSCASCore::CASItemVector *mNegative;
        nTSCASCore::cITSPartModifierEntry *mModifier; // the positive side's, else the negative one's
    };
    struct Tooltips {
        cRZString mPositive;
        cRZString mNegative;
    };

    void OnSliderMoved(uint32_t sliderId); // 0x5f88e7
    void SnapSliderToZero();
    void ApplySlider();
    void ChangeWeight(uint32_t itemId, float change); // 0x5f87b1
    void ReadLimits(uint32_t index);

    void ListItems();
    void ShowPage();
    bool IsAllowed(const PageItem &item) const;
    void DescribeItem(const PageItem &item, const cRZString &groups, bool showsHidden, Tooltips &tooltips);
    void DescribeSide(const nTSCASCore::CASItem &side, const PageItem &item, const char *title, uint32_t sideIndex,
                      const cRZString &groups, cRZString *out);
    cRZString GroupsText() const;
    // 0x5f805f: the window of a new thumbnail in `out`.
    void MakeThumbnail(const PageItem &item, uint32_t id, float weight, const Tooltips &tooltips, bool isEnabled, void **out);
};
static_assert(sizeof(cTSUICASComponentModifiers) == cTSUICASComponentModifiers::kSize, "layout");
static_assert(offsetof(cTSUICASComponentModifiers, mSelectedItem) == 0x294, "layout");
static_assert(offsetof(cTSUICASComponentModifiers, mIsApplying) == 0x2b0, "layout");
static_assert(offsetof(cTSUICASComponentModifiers, mItemWindows) == 0x2b4, "layout");
static_assert(offsetof(cTSUICASComponentModifiers, mGroups) == 0x2dc, "layout");
static_assert(offsetof(cTSUICASComponentModifiers, mPositiveItems) == 0x2e8, "layout");
static_assert(offsetof(cTSUICASComponentModifiers, mIsLetGo) == 0x328, "layout");

// The game's RVA of slot 0 (src/hook/tables/TSUICAS.cpp).
struct cTSUICASComponentModifiersAdapters {
    static bool __fastcall QueryInterface(cTSUICASComponentModifiers *self, void *, uint32_t riid, void **ppv);
};

} // namespace nTSUICAS
