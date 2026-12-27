#pragma once
#include "game/owned.h"
#include "gz/cIGZWin.h"
#include "gz/cRZAutoRefCount.h"
#include "misc/UtilitiesC.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZString.h"
#include "ui/VacationDialogParts.h"

#include <cstdint>

class cIGZLegacyImage;
class cIGZScriptableControlSet;
class cIGZWinBitmap;
class cRZWinProc4;
class cITSUIServiceManager;
class cITSWinListBox;
class cTSUIPropertyTable;

namespace ifaces {
class cIGZWin;
class cIGZWinMgr;
} // namespace ifaces

// The names of the terrain types: "Desert", "Temperate", "Dirt" and "Concrete" (built at start-up,
// app/StaticInitRZStrings.cpp).
TS2_OWNED_STATIC(cRZString, 10df288);
TS2_OWNED_STATIC(cRZString, 10df2a8);
TS2_OWNED_STATIC(cRZString, 10df2c8);
TS2_OWNED_STATIC(cRZString, 10df2e8);

// What the neighbourhood chooser's three smaller dialogs share: the one that previews a neighbourhood
// (cTSWinProcNeighborhoodPreview), the one that lists the tutorials (cTSWinProcNeighborhoodLearn) and the one that lists
// the terrains to import (cTSWinProcNeighborhoodImport, with cTSWinProcNeighborhoodImportNameAndDescr). RVAs are
// 1.18.0.187.
namespace nhood_preview {

constexpr uint32_t kStringGroup = 0x7f3a262a; // the UI's string tables

constexpr uint32_t kCommandButtonClick = 0x287259f6; // param2 the button
constexpr uint32_t kCommandRowSelected = 0x1949781a; // param2 the list box's window
constexpr uint32_t kKeyTab = 0x09;
constexpr uint32_t kKeyEnter = 0x0d;
constexpr uint32_t kKeyEscape = 0x1b;

constexpr uint32_t kFlagShown = 1; // the window flags the dialogs set (cIGZWin::SetFlag)
constexpr uint32_t kFlagEnabled = 2;

constexpr uint32_t kIndexScript = 0xcc870a1b;  // its windows name the scripts of the others by kind and category
constexpr uint32_t kDefaultImage = 0xccc30155; // for a neighbourhood without a picture
constexpr uint32_t kPropertiesWindow = 0xcccc; // the child whose children hold the list box's style
constexpr uint32_t kEditFlags = 0x8000;        // cIGZWinTextEdit::SetFlagBits, for every text the player edits

// The message a press of `button` gives a dialog's OnButtonClick.
WindowMessage ButtonClick(uint32_t button);

// The window manager, held.
class WindowManagerRef {
public:
    WindowManagerRef() { mHolder.QueryWithIdsA(); }
    ~WindowManagerRef() noexcept(false) { mHolder.ReleaseObject(); }
    WindowManagerRef(const WindowManagerRef &) = delete;
    WindowManagerRef &operator=(const WindowManagerRef &) = delete;
    ifaces::cIGZWinMgr *Get() const { return static_cast<ifaces::cIGZWinMgr *>(mHolder.mObject); }
    ifaces::cIGZWinMgr *operator->() const { return Get(); }
    explicit operator bool() const { return mHolder.mObject != nullptr; }

private:
    ServiceQueryHolder mHolder{};
};

// The UI's services, held.
class UIServicesRef {
public:
    UIServicesRef() { mHolder.AcquireUIServiceManagerRef(); }
    ~UIServicesRef() noexcept(false) { mHolder.ReleaseObject(); }
    UIServicesRef(const UIServicesRef &) = delete;
    UIServicesRef &operator=(const UIServicesRef &) = delete;
    cITSUIServiceManager *operator->() const;
    explicit operator bool() const { return mHolder.mObject != nullptr; }

private:
    ScopedRef mHolder{};
};

// The font and the scroll bar's pictures of a list box.
struct ListParts {
    cRZAutoRefCount<cIGZUnknown> mFont;                   // +0x00
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarContainer; // +0x04
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarArrows;    // +0x08
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarThumb;     // +0x0c

    void Clear();
};
static_assert(sizeof(ListParts) == 0x10, "layout");

// Its colours and the height of a row.
struct ListStyle {
    vacation_ui::ListColors mColors;                                  // +0x00
    uint32_t mHighlightedRow = vacation_ui::ListColors::kBlack;       // +0x14
    uint32_t mNormalRow = vacation_ui::ListColors::kBlack;            // +0x18
    uint32_t mDisabledRow = vacation_ui::ListColors::kBlack;          // +0x1c
    // DEVIATION(init): the game's constructors leave this as the block had it; the dialog writes it before it reads it.
    uint32_t mRowHeight = 0;                                          // +0x20
};
static_assert(sizeof(ListStyle) == 0x24, "layout");

// Reads both from the kListBox* properties.
void LoadListStyle(cTSUIPropertyTable &properties, ListParts &parts, ListStyle &style);

// Sets up the list box `id` of `window` and hands out `iid` of it: as many rows as fit, no background, a scroll bar when
// there are pictures for it. False without that child.
bool SetUpListBox(ifaces::cIGZWin *window, uint32_t id, const ListParts &parts, const ListStyle &style, uint32_t iid,
                  void **out);

// Gives the list box its two columns: a narrow empty one and the text's.
void AddListColumns(cITSWinListBox *list);

// Appends a row with `text` in the second column.
void AddTextRow(cITSWinListBox *list, const cIGZString *text, const ListStyle &style, uint32_t rowKey);

// Runs the UI script `instance`, takes the window it built from its parent and makes `procedure` its window procedure,
// which gets the window through OnGenMessage5. The script's controls go to *controls. False when any of that fails.
bool LoadDialogWindow(uint32_t instance, cRZWinProc4 *procedure, cIGZScriptableControlSet **controls);

// The UI image kDefaultImage, scaled to `picture`'s window, into `image`; `picture` is only asked when there is one.
void LoadDefaultImage(cIGZWinBitmap *picture, cRZAutoRefCount<cIGZLegacyImage> &image);

struct TerrainType {
    const cRZString *mName;
    const char *mFileSuffix; // of the pictures of a terrain with this ground
    uint32_t mButton;        // of the name and description dialog
};
const TerrainType &TemperateTerrain();
const TerrainType *FindTerrainType(const cIGZString &name); // null for no terrain type's name
const TerrainType *FindTerrainType(uint32_t button);

// The terrain type of a terrain file the city game came with, in any case; null for any other. `arbordale` is the name
// one of them is looked for under.
const TerrainType *TerrainTypeOfFile(const cIGZString &fileName, const char *arbordale = "Arbordale.sc4");

// 0x935140 (__cdecl): copies the caption of the child `id`, at any depth, to *caption. False without that child.
bool __cdecl GetChildCaption(ifaces::cIGZWin *window, uint32_t id, cIGZString *caption);

// 0x935174 (__cdecl): whether the child `id`, at any depth, is enabled. False without that child.
bool __cdecl IsChildEnabled(ifaces::cIGZWin *window, uint32_t id);

} // namespace nhood_preview
