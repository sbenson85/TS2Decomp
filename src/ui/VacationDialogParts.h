#pragma once
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "ts/cTSString.h"
#include "ui/cTSUIPropertyTable.h"

#include <cstdint>

class cIGZBuffer;
class cIGZLegacyImage;
class cIGZWinProc;
namespace ifaces {
class cIGZWin;
class cIGZWinMgr;
} // namespace ifaces

// What the go-on-vacation dialog and the vacation-benefits dialog do alike. The game has each of these inlined in, or
// compiled once for, each class, so none has an RVA of its own.
namespace vacation_ui {

// A text of the game's string tables, loaded where it is made.
class TableText : public cTSString {
public:
    TableText(uint16_t table, uint16_t entry, uint32_t group) { Construct(table, entry, group, kStringTableType); }
    const char *ToChar() const { return mString.ToChar(); }
};

// The row colours of a list box, by the row's state, and the selected row's background.
struct ListColors {
    static constexpr uint32_t kBlack = 0xff000000;
    uint32_t mText[4] = {kBlack, kBlack, kBlack, kBlack}; // normal, selected, highlighted, disabled
    uint32_t mSelectedRow = kBlack;

    // The kListBoxTextColor* and kListBoxSelectedRowColor properties; one that is missing keeps its colour.
    void Load(cTSUIPropertyTable &properties);
};
static_assert(sizeof(ListColors) == 0x14, "layout");

// What a list box is set up with.
struct ListStyle {
    cIGZUnknown *mFont;
    uint32_t mRowHeight;
    cIGZLegacyImage *mScrollbarArrows;
    cIGZLegacyImage *mScrollbarContainer;
    cIGZLegacyImage *mScrollbarThumb;
    uint32_t mSelectedRowColor;
};

// The UI image whose id is the property `key` (hex), into `image`; what it held is let go first.
template <class Image>
void LoadPropertyImage(const cTSUIPropertyTable &properties, const char *key, cRZAutoRefCount<Image> &image);

// The font of the kListBoxFont property, or the default list font.
void LoadListFont(const cTSUIPropertyTable &properties, cRZAutoRefCount<cIGZUnknown> &font);

// Sets up the list box `id` of `window` in `style`: as many rows as fit, a transparent background and a scroll bar that
// shows when needed. Hands out `iid` of it; false without that child.
bool SetUpListBox(ifaces::cIGZWin *window, uint32_t id, const ListStyle &style, uint32_t iid, void **out);

// Builds the window of a UI script, takes it from its parent and makes `procedure` its window procedure (which is told
// so with kGenMessage5).
void LoadScriptWindow(uint32_t scriptInstance, cIGZWinProc *procedure);

// Puts `window` in the middle of the main window, if there is one.
void CenterInMainWindow(ifaces::cIGZWinMgr *manager, ifaces::cIGZWin *window);

// Shows the portrait of the Sim with this person data id in the dialog's picture frame, cut to the frame's mask.
void ShowPortrait(ifaces::cIGZWin *window, uint32_t personDataId);

} // namespace vacation_ui
