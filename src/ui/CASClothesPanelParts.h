#pragma once
// What Create-a-Sim's panels of hair, clothes, accessories and pets' ears and tails share (cTSUICASComponentHair,
// ...Clothing, ...Accessories and ...BodyOptions): the buttons of the outfit categories, the query for the parts a Sim can
// wear, a page of thumbnails. RVAs are 1.18.0.187.
#include "cas/cTSCASSystem.h" // CASItem
#include "cas/cTSSkinBase.h"
#include "cas/cTSSkinEntry.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ui/cIGZWinGrid.h"
#include "ui/cTSUICASComponent.h"

#include <cstdint>
#include <unordered_map>

class cIGZWinBtn;

namespace nTSUICAS::clothespanel {

using Key = cGZPersistResourceKey;
using ItemMap = std::unordered_map<uint32_t, nTSCASCore::CASItem>; // by the id of the item's button

// The setting of every panel: a thumbnail leaves the Sim's body parts as they were.
constexpr const char *kKeepsBody = "kCASThumbnailSaveAndRestoreBPS";

// ---- the buttons of the outfit categories ----------------------------------------------------------------------------

// The buttons are cTSWinProcVanityDialog's, by the names it has for them.

// For Init: `pick` for each category's button, `toggle` for the two that change between all categories and one.
void SetCategoryHandlers(cTSUIWinHandler &panel, cTSUIButtonHandler pick, cTSUIButtonHandler toggle);
// Only `button` is down.
void PressCategoryButton(cTSUICASComponent &panel, uint32_t button);
// The category's button is down, and each can be used when a category is changed on its own and there are clothes for it.
void UpdateCategoryButtons(cTSUICASComponent &panel, uint32_t category, bool allCategories);

// ---- the tabs --------------------------------------------------------------------------------------------------------

// Members of cTSUITabGroup in the game (0x745df6, 0x745fa0, 0x745e48).
bool IsEmpty(const cTSUITabGroup &tabs);
void Deselect(cTSUITabGroup &tabs);                 // no tab, and the one that was is left
void SetEnabled(cTSUITabGroup &tabs, bool enabled); // every button

// ---- the items a Sim can wear ----------------------------------------------------------------------------------------

// Members of cTSUICASComponent in the game.

// 0x757412: the edited Sim's.
const Key *GetHairTone(const cTSUICASComponent &panel);
// 0x7584fb: whether the edited Sim has something for one of the `parts` in one of the `categories`.
bool HasParts(cTSUICASComponent &panel, uint32_t parts, uint32_t categories);
// 0x757705: cITSCASSystem::QueryFragments, of what the panel's filter lets through when it has one that is enabled. The
// items are added to `out`; their number.
int32_t QueryFragments(cTSUICASComponent &panel, nTSCASCore::cITSBinInfo *bin, nTSCASCore::CASItemVector *out, uint32_t ages,
                       uint32_t genders, const Key *skinTone, const Key *hairTone, uint32_t ageBit, uint32_t parts,
                       uint32_t categories, uint32_t flags, uint32_t unused);
// The same for the edited Sim, with `hairTone` or, for null, any.
int32_t FindParts(cTSUICASComponent &panel, nTSCASCore::cITSBinInfo *bin, nTSCASCore::CASItemVector &out, const Key *hairTone,
                  uint32_t parts, uint32_t categories);

nTSCASCore::cITSSkinEntry *SkinOf(const nTSCASCore::CASItem &item);
Key KeyOf(nTSCASCore::cITSSkinEntry *skin);
// The caption of a skin's button: `format` with the group and the instance of its key.
cRZString SkinText(const char *format, nTSCASCore::cITSSkinEntry *skin);

// ---- a page of thumbnails --------------------------------------------------------------------------------------------

// The cells of a grid, filled row by row, each as big as the window put in it.
class ItemCells {
public:
    ItemCells(cIGZWinGrid *grid, uint32_t columnCount) : mGrid(grid), mColumnCount(columnCount) {}

    void Add(ifaces::cIGZWin *window);
    uint32_t GetRow() const { return mRow; }

private:
    cIGZWinGrid *mGrid;
    uint32_t mColumnCount;
    uint32_t mColumn = 0;
    uint32_t mRow = 0;
};

// The window of a new thumbnail of a piece of clothing or a hair style; null without one. `isWorn`: its button is down.
// `namesUnbadged`: the tooltip has the name of an item without a pack's badge, and not only what the editor shows of
// hidden content.
cRZAutoRefCount<ifaces::cIGZWin> AddSkinThumbnail(cTSUICASComponent &panel, const cRZString &name, uint32_t id,
                                                  const nTSCASCore::CASItem &item, bool isWorn, uint32_t script,
                                                  bool namesUnbadged);

// The panel's setting for thumbnails goes to a new one's description.
void ApplyKeepsBody(const cTSUIWinHandler &panel, cITSUIThumbnailFactoryCASContext *context);

// The button of an item in the grid; null without one.
cRZAutoRefCount<cIGZWinBtn> FindItemButton(cIGZWinGrid *grid, uint32_t id);
// Presses or lets go a button that is not as it should be.
void SetPressed(cIGZWinBtn *button, bool pressed);

// 0x74dac8: the description of the picture of a pet's ears or tail, asked for `iid`. False when there is no such option.
bool __cdecl CreateBodyOptionThumbnailContext(const cGZPersistResourceKey *option, uint32_t iid, void **out);

} // namespace nTSUICAS::clothespanel
