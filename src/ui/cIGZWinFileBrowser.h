#pragma once

#include <cstdint>

#include "gz/cIGZUnknown.h"

class cIGZBuffer;
class cIGZFont;
class cIGZString;
class cIGZWin;
class cRZString;
namespace ifaces {
class cIGZWin;
} // namespace ifaces

namespace winfilebrowser {

// The pictures of the rows of the list of files and of the drives (slot 12): the up folder is the ".." row's.
enum ListIcon : uint32_t {
    kUpFolderIcon = 0,
    kFolderIcon = 1,
    kFileIcon = 2,
    kHardDriveIcon = 3,
    kNetworkDriveIcon = 4,
    kCdDriveIcon = 5,
    kRemovableDriveIcon = 6,
    kListIconCount = 7,
};

// The buttons that take an image (slot 13): a strip of the button's states.
enum ButtonImage : uint32_t {
    kOkButton = 0,
    kCancelButton = 1,
    kUpFolderButton = 2,
    kNewFolderButton = 3,
    kButtonImageCount = 4,
};

// What is chosen, as slots 18 and 111 give it and the browser's messages carry it. The texts are the browser's own.
struct SelectionInfo {
    uint32_t mKind;              // +0x00 a Selection::Kind
    uint32_t mNumber;            // +0x04
    const cRZString *mPath;      // +0x08 the directory and the name
    const cRZString *mDirectory; // +0x0c with a slash at its end
    const cRZString *mName;      // +0x10
};
static_assert(sizeof(SelectionInfo) == 0x14, "SelectionInfo layout");

} // namespace winfilebrowser

// The file browser's own face (iid 0x3aa52e64, cGZWinFileBrowser's vtable 0xe592a0 at +0, 128 slots).
//
// The three styles (the name, the extension and the drive column's) take six colours by the index of wingrid::CellStyle,
// native ones unless the name says RGB, and an alignment of wingrid::CellStyle. A `group` is a filter group's index;
// kCurrentGroup is the one in use.
class cIGZWinFileBrowser : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x3aa52e64;
    static constexpr uint32_t kCurrentGroup = 0xffffffff;

    virtual cIGZWin *GetWindow() = 0;                 // 3: not counted
    virtual void Close(uint32_t result) = 0;          // 4: ends the modal loop, else asks the parent to destroy the window
    virtual void SetFlags(uint32_t mask) = 0;         // 5
    virtual void SetBrowserFlags(uint32_t flags) = 0; // 6: all of them
    virtual void ClearFlags(uint32_t mask) = 0;       // 7
    virtual bool HasFlags(uint32_t mask) = 0;         // 8: any of them
    virtual uint32_t GetBrowserFlags() = 0;           // 9
    virtual ifaces::cIGZWin *GetPartWindow(uint32_t id) = 0;             // 10: a part's window by its id, null: not shown
    virtual void ShowPart(uint32_t id, bool shown) = 0;                  // 11: takes a part away, or lets slot 112 make it
    virtual void SetIcon(uint32_t icon, cIGZBuffer *image) = 0;          // 12: a ListIcon; the image is counted
    virtual void SetButtonImage(uint32_t button, cIGZBuffer *strip) = 0; // 13: a ButtonImage, likewise

    // ---- the directory and what is chosen ----
    virtual bool GetDefaultPath(cIGZString *path) = 0;                        // 14: the current directory
    virtual bool SetDefaultPath(const cIGZString *path) = 0;                  // 15: false (the default one) if there is none
    virtual bool GetDirectory(cIGZString *path) = 0;                          // 16: slot 14's body
    virtual bool SetDirectory(const cIGZString *path) = 0;                    // 17: slot 15, and the lists redone
    virtual bool GetSelection(winfilebrowser::SelectionInfo *selection) = 0;  // 18: with the name line's text, if any
    virtual bool SetSelectedFile(const cIGZString *path) = 0;                 // 19: false if its directory is missing

    // ---- the filters ----
    virtual uint32_t GetFilterCount(uint32_t group) = 0; // 20
    virtual bool GetFilter(uint32_t index, cIGZString *pattern, cIGZBuffer **icon, uint32_t *number, uint32_t group) = 0; // 21
    virtual bool AddFilter(const cIGZString *pattern, cIGZBuffer *icon, uint32_t number, uint32_t group) = 0;             // 22
    virtual bool SetFilterGroupName(const cIGZString *name, uint32_t group) = 0; // 23
    virtual bool RemoveFilter(const cIGZString *pattern, uint32_t group) = 0;    // 24: false when there is none
    virtual bool RemoveFilterByNumber(uint32_t number, uint32_t group) = 0;      // 25
    virtual bool RemoveFilters(uint32_t first, uint32_t count, uint32_t group) = 0; // 26
    virtual bool RemoveAllFilters() = 0;                                         // 27: slot 127
    virtual bool SetFilterGroup(uint32_t group) = 0;                             // 28

    // ---- folders ----
    virtual bool GetDefaultSelection(uint32_t *kind, cIGZString *name, cIGZString *extension) = 0; // 29: leaves `extension`
    virtual bool SetDefaultSelection(uint32_t kind, const cIGZString *name, const cIGZString *extension) = 0; // 30
    virtual bool SetNewFolderName(const cIGZString *name) = 0; // 31
    virtual bool GoUp() = 0;                                   // 32
    virtual bool ChangeDirectory(const cIGZString *path) = 0;  // 33: false and nothing done if there is none
    virtual bool CreateNewFolder() = 0;                        // 34
    virtual bool RemoveFolder(const cIGZString *path) = 0;     // 35: one below the current directory

    // ---- the look ----
    virtual bool GetFileSort(uint32_t *files, uint32_t *second) = 0;            // 36: FileOrder's first two
    virtual bool SetFileSort(uint32_t files, uint32_t second) = 0;              // 37
    virtual bool GetFolderSort(uint32_t *folders) = 0;                          // 38
    virtual bool SetFolderSort(uint32_t folders) = 0;                           // 39
    virtual bool GetColumns(uint32_t *first, uint32_t *second, uint32_t *third) = 0; // 40: 5 for none
    virtual bool GetColumnOrder(uint32_t *columns, uint32_t *count) = 0;        // 41: `count` is the room, then how many
    virtual bool SetColumns(uint32_t first, uint32_t second, uint32_t third) = 0; // 42
    virtual bool SetColumnOrder(const uint32_t *columns, uint32_t count) = 0;   // 43: false (icon, name) without a name
    virtual cIGZFont *GetNameFont() = 0;                               // 44: not counted
    virtual bool GetNameFontId(uint32_t *id) = 0;                      // 45
    virtual bool GetNameColorRGB(uint32_t index, uint32_t *rgb) = 0;   // 46
    virtual uint32_t GetNameColor(uint32_t index) = 0;                 // 47
    virtual int32_t GetNameAlign() = 0;                                // 48
    virtual bool SetNameFont(cIGZFont *font) = 0;                      // 49
    virtual bool SetNameFontId(uint32_t id) = 0;                       // 50: 0 is the default font
    virtual bool SetNameColorRGB(uint32_t index, uint32_t rgb) = 0;    // 51
    virtual bool SetNameColor(uint32_t index, uint32_t color) = 0;     // 52
    virtual bool SetNameAlign(uint32_t align) = 0;                     // 53
    virtual cIGZFont *GetExtensionFont() = 0;                             // 54
    virtual bool GetExtensionFontId(uint32_t *id) = 0;                    // 55
    virtual bool GetExtensionColorRGB(uint32_t index, uint32_t *rgb) = 0; // 56
    virtual uint32_t GetExtensionColor(uint32_t index) = 0;               // 57
    virtual int32_t GetExtensionAlign() = 0;                              // 58
    virtual bool SetExtensionFont(cIGZFont *font) = 0;                    // 59
    virtual bool SetExtensionFontId(uint32_t id) = 0;                     // 60
    virtual bool SetExtensionColorRGB(uint32_t index, uint32_t rgb) = 0;  // 61
    virtual bool SetExtensionColor(uint32_t index, uint32_t color) = 0;   // 62
    virtual bool SetExtensionAlign(uint32_t align) = 0;                   // 63
    virtual cIGZFont *GetDriveFont() = 0;                              // 64
    virtual bool GetDriveFontId(uint32_t *id) = 0;                     // 65
    virtual bool GetDriveColorRGB(uint32_t index, uint32_t *rgb) = 0;  // 66
    virtual uint32_t GetDriveColor(uint32_t index) = 0;                // 67
    virtual int32_t GetDriveAlign() = 0;                               // 68
    virtual bool SetDriveFont(cIGZFont *font) = 0;                     // 69
    virtual bool SetDriveFontId(uint32_t id) = 0;                      // 70
    virtual bool SetDriveColorRGB(uint32_t index, uint32_t rgb) = 0;   // 71
    virtual bool SetDriveColor(uint32_t index, uint32_t color) = 0;    // 72
    virtual bool SetDriveAlign(uint32_t align) = 0;                    // 73
    virtual int32_t GetIconColumnWidth() = 0;               // 74
    virtual bool SetIconColumnWidth(int32_t width) = 0;     // 75
    virtual int32_t GetExtensionColumnWidth() = 0;          // 76
    virtual bool SetExtensionColumnWidth(int32_t width) = 0; // 77
    virtual int32_t GetRowHeight() = 0;                     // 78
    virtual bool SetRowHeight(int32_t height) = 0;          // 79
    // The lines of the list of files, in a native colour. `hidden` is what the legacy scripts call "enabled".
    virtual bool GetRowLines(bool *hidden, uint32_t *color) = 0;    // 80
    virtual bool SetRowLines(bool hidden, uint32_t color) = 0;      // 81
    virtual bool GetRowLineColorRGB(uint32_t *rgb) = 0;             // 82
    virtual bool SetRowLineColorRGB(uint32_t rgb) = 0;              // 83
    virtual bool GetColumnLines(bool *hidden, uint32_t *color) = 0; // 84
    virtual bool SetColumnLines(bool hidden, uint32_t color) = 0;   // 85
    virtual bool GetColumnLineColorRGB(uint32_t *rgb) = 0;          // 86
    virtual bool SetColumnLineColorRGB(uint32_t rgb) = 0;           // 87
    virtual bool GetSelectedColors(uint32_t *text, uint32_t *background) = 0; // 88: a selected row's
    virtual bool SetSelectedColors(uint32_t text, uint32_t background) = 0;   // 89
    // Three words that are only kept: the browser sets 5, 5, 5 (0x966aac) and reads them nowhere.
    virtual bool GetUnidentified188(uint32_t *first, uint32_t *second, uint32_t *third) = 0; // 90
    virtual bool SetUnidentified188(uint32_t first, uint32_t second, uint32_t third) = 0;    // 91
    virtual cIGZFont *GetDefaultFont() = 0;                    // 92: where a style has none; not counted
    virtual bool SetDefaultFont(cIGZFont *font) = 0;           // 93
    virtual bool GetUpFolderText(cIGZString *text) = 0;        // 94: the ".." row's
    virtual bool SetUpFolderText(const cIGZString *text) = 0;  // 95
    virtual bool HasOutline() = 0;                             // 96: a frame around the lists
    virtual bool SetOutline(bool on) = 0;                      // 97
    virtual uint32_t GetVisibleDrives() = 0;                   // 98: the rows of the list of drives
    virtual bool SetVisibleDrives(uint32_t rows) = 0;          // 99: at least 4
    virtual bool GetBackColorRGB(uint32_t *rgb) = 0;           // 100
    virtual uint32_t GetBackColor() = 0;                       // 101
    virtual bool SetBackColorRGB(uint32_t rgb) = 0;            // 102
    virtual bool SetBackColor(uint32_t color) = 0;             // 103
    virtual cIGZBuffer *GetBackImage() = 0;                    // 104: not counted
    virtual bool SetBackImage(cIGZBuffer *image) = 0;          // 105
    virtual bool IsBackgroundTransparent() = 0;                // 106
    virtual void SetBackgroundTransparent(bool on) = 0;        // 107
    virtual void SetTypesFilter(bool on) = 0;                  // 108: the name line is one for a filter

    // ---- the browser's own steps, virtual for a derived one ----
    virtual bool Draw() = 0;                                                      // 109: cIGZWin slot 101
    virtual void OnFinalRelease() = 0;                                            // 110: torn down and deleted
    virtual bool GetListSelection(winfilebrowser::SelectionInfo *selection) = 0;  // 111: as the lists have it
    virtual bool CreateParts() = 0;                                               // 112
    virtual bool OnBeforeRefresh() = 0;                                           // 113: does nothing here
    virtual bool FillDrives() = 0;                                                // 114
    virtual void ChooseDefaultDirectory() = 0;                                    // 115
    virtual bool Refresh() = 0;                                                   // 116: both lists, and the parent told
    virtual bool FillFiles() = 0;                                                 // 117
    virtual bool FillDrivePath() = 0;                                             // 118
    virtual bool OpenDriveList() = 0;                                             // 119
    virtual bool CloseDriveList() = 0;                                            // 120
    virtual bool OpenFolderRow(uint32_t row) = 0;                                 // 121
    virtual bool SelectDriveRow(int32_t row) = 0;                                 // 122
    virtual bool SelectFileRow(int32_t row) = 0;                                  // 123
    virtual bool OpenFileRow(int32_t row) = 0;                                    // 124
    virtual bool ClearFiles() = 0;                                                // 125
    virtual bool ClearDrives() = 0;                                               // 126
    virtual bool ClearFilters() = 0;                                              // 127
};
