#pragma once
// What the panels of Create-a-Sim that change faces and bodies share (cTSUICASComponentArchetypes, ...Modifiers and
// ...Overlays): the entries of their thumbnails' windows, their items by family, their grids. RVAs are 1.18.0.187.
#include "cas/cITSCASBodyPartSystem.h"
#include "cas/cTSBodyPartData.h" // PartPointVector
#include "cas/cTSCASSystem.h"    // CASItem
#include "gz/cGZPersistResourceManager.h"
#include "rz/cRZString.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/ClothingDialogShared.h" // KeyLess

#include <cstdint>
#include <map>
#include <unordered_map>
#include <vector>

class cIGZScriptableControlSet;
class cIGZWinBtn;
class cIGZWinFlatRect;
class cIGZWinGrid;
class cIGZWinSlider;
class cTSUIPropertyTable;

namespace nTSUICAS {

nTSCASCore::cITSCASBodyPartSystem *BodyPartSystem();

// The controls every panel's script has.
constexpr uint32_t kPreviousItemsButton = 0x4008;
constexpr uint32_t kNextItemsButton = 0x4009;
constexpr uint32_t kItemGrid = 0x4011;
constexpr uint32_t kItemScrollbar = 0xec8d06ff;

// ---- the windows of a panel's items ----------------------------------------------------------------------------------

// Where a slider is.
struct SliderPosition {
    int32_t mValue;
    int32_t mMinimum;
    int32_t mMaximum;
    uint32_t mUnidentifiedC; // unused: neither panel with sliders reads or writes it (0x5f698e, 0x5f8be3)

    void Read(cIGZWinSlider *slider);
};

// What a panel knows of the window it made for an item: the weight the item has on the Sim and between what it can be.
struct ItemWindow {
    ifaces::cIGZWin *mWindow = nullptr; // not counted: the grid holds it
    float mMinimum = 0.0f;
    float mMaximum = 0.0f;
    float mWeight = 0.0f;
    bool mIsTwoSided = false; // the weight goes both ways from 0, each its own distance (ScaleAboutZero)

    float WeightAt(const SliderPosition &position, bool reversed) const;
};

class ItemWindows : public std::unordered_map<uint32_t, ItemWindow> { // by the window's id
public:
    // `window` is a new one of `panel`'s, which handles what its controls send.
    void Add(ifaces::cIGZWin *window, ifaces::cIGZWin *panel, float minimum, float maximum, float weight, bool isTwoSided);
};

// An item's thumbnail made by a UI script of its own. Its windows stay when this goes.
class ItemThumbnail {
public:
    explicit ItemThumbnail(uint32_t script);

    cRZAutoRefCount<cIGZScriptableControlSet> mControls; // none without the script
    cRZAutoRefCount<cIGZWinFlatRect> mFrame;             // round all of it; none when the script has none
};

// Fills a grid with windows, row by row, each cell as big as its window.
class GridFiller {
public:
    GridFiller(cIGZWinGrid *grid, uint32_t columnCount) : mGrid(grid), mColumnCount(columnCount) {}
    void Add(ifaces::cIGZWin *window);

private:
    cIGZWinGrid *mGrid;
    uint32_t mColumnCount;
    uint32_t mColumn = 0;
    int32_t mRow = 0;
};

// The UI script a panel's setting names, or `otherwise`.
uint32_t ThumbnailScript(const cTSUIPropertyTable &properties, const char *setting, uint32_t otherwise);

// Presses or lets go a button that is not as it should be.
void SetButtonOn(cIGZWinBtn *button, bool on);

// ---- items by family -------------------------------------------------------------------------------------------------

// The items found for a panel, one entry for each family: an item for each age, gender and so on.
class ItemFamilies {
public:
    using Key = cGZPersistResourceKey;
    struct Family {
        Key mKey;
        nTSCASCore::CASItemVector mItems;
    };

    void Add(const Key &family, const nTSCASCore::CASItem &item);
    const std::vector<Family> &InOrder() const { return mFamilies; } // of the first item of each

private:
    std::vector<Family> mFamilies;
    std::map<Key, size_t, clothing::KeyLess> mIndices;
};

cRZString KeyText(const cGZPersistResourceKey &key); // as SkinKeyToText writes it: what the panels name an item by

// ---- the game's free functions ---------------------------------------------------------------------------------------

// 0x74c358: `value` scaled from one range to another whose zeros are the same, each side of zero on its own, and never
// past the end of its side. `reversed`: the sides change places.
float __cdecl ScaleAboutZero(float value, float fromMinimum, float fromMaximum, float toMinimum, float toMaximum,
                             bool reversed);

// 0x74d5b1: the context for the picture of a face archetype, asked for `iid`. `region`: the part of the face to show
// ("nose", "eyes", ...; the text can go on after the word). False when there is no such archetype.
bool __cdecl CreateArchetypeThumbnailContext(const cGZPersistResourceKey *archetype, const cIGZString *region, uint32_t iid,
                                             void **out);

// 0x5f5027: where the points come that go on past `to` by `amount` of the way from `from`. `out` is left alone unless
// there are as many of each.
void ExtendPoints(const nTSCASCore::PartPointVector &from, const nTSCASCore::PartPointVector &to,
                  nTSCASCore::PartPointVector &out, float amount);

// 0x75888d (a panel's member in the game, which it does not use): the image a key names. False without one.
bool LoadImageByKey(const cGZPersistResourceKey *key, uint32_t iid, void **out);

// 0x5f97a7: whether two keys differ in any word.
bool KeysDiffer(const cGZPersistResourceKey &a, const cGZPersistResourceKey &b);

// The game's RVAs of the two others call (src/hook/tables/cTSUICASComponentPanelsA.cpp).
struct CASPanelPartsAdapters {
    static bool __fastcall LoadImageByKey(void *panel, void *, const cGZPersistResourceKey *key, uint32_t iid, void **out);
    static bool __fastcall KeysDiffer(const cGZPersistResourceKey *a, void *, const cGZPersistResourceKey *b);
};

} // namespace nTSUICAS
