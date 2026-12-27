#pragma once
#include <cstddef>
#include <cstdint>
#include <list>
#include <vector>

#include "game/owned.h"
#include "gz/cGZWin.h"
#include "gz/cGZWinGrid.h"
#include "gz/cIGZBuffer.h"
#include "rz/cRZString.h"
#include "ui/cIGZWinFileBrowser.h"

class cIGZFont;
class cIGZWinBtn;
class cIGZWinCombo;
class cIGZWinCtrlMgr;
class cIGZWinGrid;
class cIGZWinText;
class cIGZWinTextEdit;
class DirectoryScan;

// cGZWinFileBrowser (RVAs 1.18.0.187): the control of an "open file" dialog. A list of drives that drops down, the files of
// the current directory in a grid, a line for the file's name and one with the filters. Made by the window class factory
// 0x92f76f and by the legacy scripts (0x866410 sets it up, 0x87117a writes it).
//
// Faces (RTTI order): cIGZWinFileBrowser at +0 (vtable 0xe592a0, 128 slots), cGZWin at +4 (0xe594a4, 173 slots). 0x418 bytes.
//
// By file: cGZWinFileBrowser.size.cpp life cycle, messages and drawing; ...Parts the controls it is made of; ...Look fonts,
// colours, columns and pictures set from outside; ...Lists directories, filters, the lists and what is chosen; ...Helpers the
// records and what the lists are filled with; ...Images the pictures it draws for itself.
//
// Its parent (the user data's window, cGZWin::FocusFallback) hears of it by three messages: param1 the browser's id, param2 a
// SelectionInfo (kNotifySelected, kNotifyOpened) or the directory's cRZString (kNotifyRefresh).

// The browser's texts, each through a pointer of the image's data.
TS2_OWNED_STATIC(const char *, 1062258); // the pattern for everything
TS2_OWNED_STATIC(const char *, 106225c); // the up folder's row
TS2_OWNED_STATIC(const char *, 1062260); // the default ellipsis
TS2_OWNED_STATIC(const char *, 1062264); // the name of a new folder
TS2_OWNED_STATIC(const char *, 1062268); // the captions: OK
TS2_OWNED_STATIC(const char *, 106226c); // cancel
TS2_OWNED_STATIC(const char *, 1062270); // look in
TS2_OWNED_STATIC(const char *, 1062274); // the name line's
TS2_OWNED_STATIC(const char *, 1062278); // the name line's while it is one for a filter
TS2_OWNED_STATIC(const char *, 106227c); // the line's with the filters

namespace winfilebrowser {

// What a row of the list of drives is, with the icon it gets (0x96860e).
enum DriveKind : uint32_t {
    kHardDrive = 0,
    kRemovableDrive = 1,
    kCdDrive = 2,
    kNetworkDrive = 3,
    kOtherDrive = 4,
    kPathFolder = 5, // a folder of the current directory's path, below its drive
};

// What Windows says a drive is, as ListDrives gives it.
enum DriveType : uint32_t {
    kUnknownDriveType = 0,
    kFixedDriveType = 1,
    kRemovableDriveType = 2,
    kCdDriveType = 3,
    kRamDriveType = 4,
    kRemoteDriveType = 5,
};

// A row of the list of drives.
struct DriveEntry {
    DriveEntry();  // 0x962224
    ~DriveEntry(); // inline in the image; with the delete, 0x9626b2

    cRZString mName;             // +0x00 the drive or folder, without a slash at its end
    uint32_t mKind = kHardDrive; // +0x20 a DriveKind
    cIGZBuffer *mIcon = nullptr; // +0x24 the browser's, not counted
    int32_t mDepth = 0;          // +0x28 0 for a drive, else how many folders deep in the path
};
static_assert(sizeof(DriveEntry) == 0x2c && offsetof(DriveEntry, mKind) == 0x20, "DriveEntry layout");

// A row of the list of files.
struct FileEntry {
    // The low four bits order the list: folders before files, or after them (CompareFiles).
    static constexpr uint32_t kUpFolder = 0xbaa88501;
    static constexpr uint32_t kFolder = 0xbaa88502;
    static constexpr uint32_t kFile = 0xbaa88503;
    static constexpr uint32_t kOtherFile = 0xbaa88513; // taken for a file (0x9664df, 0x9659bc), but nothing makes one

    FileEntry();  // 0x96223b
    ~FileEntry(); // 0x962593

    uint32_t mType = 0;          // +0x00
    uint32_t mNumber = 0;        // +0x04 goes to Selection::mNumber (0x9664fb); always 0, as 0x968959 leaves it
    cIGZBuffer *mIcon = nullptr; // +0x08 not counted; null: the browser's file icon
    cRZString mName;             // +0x0c
    // Two unused texts: 0x968959, which lists the files, leaves them empty.
    cRZString mUnused2c;   // +0x2c
    cRZString mUnused4c;   // +0x4c
};
static_assert(sizeof(FileEntry) == 0x6c && offsetof(FileEntry, mName) == 0xc, "FileEntry layout");

// What is chosen. The browser sends it with the message that says so.
struct Selection {
    enum Kind : uint32_t { kUpFolder = 0, kFolder = 1, kFile = 2 };

    Selection();  // 0x962264: the texts alone; the browser clears the rest before
    ~Selection(); // 0x9625bf

    uint32_t mKind;       // +0x00
    uint32_t mNumber;     // +0x04 FileEntry's
    cRZString mPath;      // +0x08 the directory and the name
    cRZString mDirectory; // +0x28 with a slash at its end
    cRZString mName;      // +0x48
};
static_assert(sizeof(Selection) == 0x68 && offsetof(Selection, mName) == 0x48, "Selection layout");

// One pattern of a filter group, which owns it. Slot 22 adds one from its arguments and slot 21 gives them back.
struct FilterEntry {
    uint32_t mNumber = 0;        // +0x00 the caller's
    cIGZBuffer *mIcon = nullptr; // +0x04 counted
    cRZString mPattern;          // +0x08
};
static_assert(sizeof(FilterEntry) == 0x28 && offsetof(FilterEntry, mPattern) == 8, "FilterEntry layout");
using FilterGroup = std::vector<FilterEntry *>;

// How files are sorted, by CompareFiles.
enum FileSort : uint32_t { kByName = 0, kByNameDown = 1, kByExtension = 2, kByExtensionDown = 3 };
// Where the folders go, and their own order by name.
enum FolderSort : uint32_t { kFoldersFirst = 0, kFoldersFirstDown = 1, kFoldersLast = 2, kFoldersLastDown = 3 };

// 0x9658d0: whether `a` comes before `b`: the up folder, then folders and files as `folders` says. Files go by `files`, and
// by `second` where they are the same for that. Case does not count.
bool __cdecl CompareFiles(const FileEntry *a, const FileEntry *b, uint32_t files, uint32_t second, uint32_t folders);

// The order of the list of files, handed whole to std::sort (0x962203).
struct FileOrder {
    using Compare = bool(__cdecl *)(const FileEntry *a, const FileEntry *b, uint32_t files, uint32_t second, uint32_t folders);

    bool operator()(const FileEntry *a, const FileEntry *b) const { return mCompare(a, b, mFiles, mSecond, mFolders); }

    uint32_t mFiles = kByName;         // +0x0 a FileSort (slots 36, 37)
    uint32_t mSecond = kByExtension;   // +0x4 a FileSort
    uint32_t mFolders = kFoldersFirst; // +0x8 a FolderSort (slots 38, 39)
    Compare mCompare = &CompareFiles;  // +0xc
};
static_assert(sizeof(FileOrder) == 0x10, "FileOrder layout");

// A column of the list of files.
struct ColumnPlace {
    bool mVisible = false; // +0x0
    int32_t mColumn = -1;  // +0x4 in the grid; -1: none
    int32_t mWidth = 10;   // +0x8
};
static_assert(sizeof(ColumnPlace) == 0xc, "ColumnPlace layout");

// 0x965acf: cuts the text so that it is at most `width` wide in the font, with an ellipsis (the control manager's text
// 0x5377be31, else 0x1062260's) at its end; nothing is left when not even that fits. Without a font the text stays.
void FitText(cRZString *text, int32_t width, cIGZFont *font);

constexpr uint32_t kPathPartSize = 0x104;

// 0x1c3847: the last parts of a path, the last one first, each with a slash at its end: "c:\one\two\" gives "two\", "one\",
// "c:\". `count` is how many `parts` has room for; what is left of the path goes to the last of them whole. Gives the
// count of parts found; false and no parts for an empty path or a part of more than 0xfe characters.
bool SplitPathParts(const char *path, char (*parts)[kPathPartSize], int32_t *count);

// 0x1c5736: the drives of the computer ("c:\") with the DriveType of each; false when Windows gives none.
bool ListDrives(std::list<cRZString> *names, std::list<uint32_t> *types);

} // namespace winfilebrowser

class cGZWinFileBrowser : public cIGZWinFileBrowser, public cGZWin {
public:
    using CellStyle = wingrid::CellStyle;

    static constexpr uint32_t kVTable = 0xe592a0;             // the browser's face
    static constexpr uint32_t kWinVTable = 0xe594a4;          // cGZWin's at +4
    static constexpr uint32_t kSize = 0x418;
    static constexpr uint32_t kBufferClass = 0xc470d325;      // the framework's cGZBuffer
    static constexpr uint32_t kIconStripImageId = 0xa8963eea; // the control manager's image with the list icons side by side
    static constexpr int32_t kListIconWidth = 18;
    static constexpr int32_t kListIconHeight = 17;

    // The messages to the parent.
    static constexpr uint32_t kNotifySelected = 0x7abe7203;
    static constexpr uint32_t kNotifyOpened = 0x7abe7204;
    static constexpr uint32_t kNotifyRefresh = 0x7abe7205;

    // What the browser does (slots 5 to 9).
    static constexpr uint32_t kListsUpFolder = 0x1;  // a row for the parent folder
    static constexpr uint32_t kUsesOwnBuffer = 0x2; // drawn into a buffer of its own
    static constexpr uint32_t kListsFolders = 0x4;   // folders are listed
    static constexpr uint32_t kListsFiles = 0x8;     // files are

    // The parts of the control, by the id of their windows (from kFirstPartId) and their place in mPartShown (slot 11).
    enum Part : uint32_t {
        kDrivePart, kDriveListPart, kDriveArrowPart, kUpFolderPart, kNewFolderPart, kFileListPart, kNamePart, kFilterPart,
        kOkPart, kCancelPart, kLookInPart, kNameLabelPart, kFilterLabelPart,
        kPartCount
    };
    static constexpr uint32_t kFirstPartId = 0xbaa55d50;
    static constexpr uint32_t PartId(Part part) { return kFirstPartId + part; }

    // The columns of the list of files.
    enum Column : uint32_t { kIconColumn = 0, kNameColumn = 1, kExtensionColumn = 2, kGapColumn = 5, kColumnCount = 6 };

    cGZWinFileBrowser();                    // 0x962283
    ~cGZWinFileBrowser() noexcept override; // 0x9625eb (deleting: window slot 170, 0x9626da)
    cGZWinFileBrowser(const cGZWinFileBrowser &) = delete;
    cGZWinFileBrowser &operator=(const cGZWinFileBrowser &) = delete;
    static cGZWin *__cdecl Create();        // 0x92f76f: the window class factory's
    static const void *OwnVTable();         // ours, for both faces
    static const void *OwnWinVTable();

    // ---- cIGZUnknown, one body for both faces ----
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0x967419
    uint32_t AddRef() override { return cGZWin::AddRef(); }  // 1 (folded, 0x146a40)
    uint32_t Release() override;                             // 2, 0x96744b

    // ---- cIGZWinFileBrowser (ui/cIGZWinFileBrowser.h) ----
    cIGZWin *GetWindow() override { return this; }           // 3 (folded, 0x1c04e0)
    void Close(uint32_t result) override;                    // 4, 0x96587b
    void SetFlags(uint32_t mask) override;                   // 5, 0x967d4e
    void SetBrowserFlags(uint32_t flags) override;           // 6, 0x967d69
    void ClearFlags(uint32_t mask) override;                 // 7, 0x96385a
    bool HasFlags(uint32_t mask) override;                   // 8, 0x966e5d
    uint32_t GetBrowserFlags() override { return mBrowserFlags; } // 9 (folded, 0x3b3fe0)
    ifaces::cIGZWin *GetPartWindow(uint32_t id) override;    // 10, 0x965d0d
    void ShowPart(uint32_t id, bool shown) override;         // 11, 0x965571
    void SetIcon(uint32_t icon, cIGZBuffer *image) override; // 12, 0x967e77
    void SetButtonImage(uint32_t button, cIGZBuffer *strip) override; // 13, 0x967773

    bool GetDefaultPath(cIGZString *path) override;          // 14, 0x965d55
    bool SetDefaultPath(const cIGZString *path) override;    // 15, 0x967a0d
    bool GetDirectory(cIGZString *path) override;            // 16, 0x965d55
    bool SetDirectory(const cIGZString *path) override;      // 17, 0x96790f
    bool GetSelection(winfilebrowser::SelectionInfo *selection) override; // 18, 0x966157
    bool SetSelectedFile(const cIGZString *path) override;   // 19, 0x96818c

    uint32_t GetFilterCount(uint32_t group) override;        // 20, 0x965f46
    bool GetFilter(uint32_t index, cIGZString *pattern, cIGZBuffer **icon, uint32_t *number, uint32_t group) override; // 21, 0x965ed0
    bool AddFilter(const cIGZString *pattern, cIGZBuffer *icon, uint32_t number, uint32_t group) override; // 22, 0x9635a5
    bool SetFilterGroupName(const cIGZString *name, uint32_t group) override; // 23, 0x963671
    bool RemoveFilter(const cIGZString *pattern, uint32_t group) override;    // 24, 0x967473
    bool RemoveFilterByNumber(uint32_t number, uint32_t group) override;      // 25, 0x967511
    bool RemoveFilters(uint32_t first, uint32_t count, uint32_t group) override; // 26, 0x96759e
    bool RemoveAllFilters() override;                        // 27, 0x96746b
    bool SetFilterGroup(uint32_t group) override;            // 28, 0x967933

    bool GetDefaultSelection(uint32_t *kind, cIGZString *name, cIGZString *extension) override;             // 29, 0x965d83
    bool SetDefaultSelection(uint32_t kind, const cIGZString *name, const cIGZString *extension) override; // 30, 0x967a7f
    bool SetNewFolderName(const cIGZString *name) override;  // 31, 0x968104
    bool GoUp() override;                                    // 32, 0x9662d8
    bool ChangeDirectory(const cIGZString *path) override;   // 33, 0x9636f7
    bool CreateNewFolder() override;                         // 34, 0x96508c
    bool RemoveFolder(const cIGZString *path) override;      // 35, 0x96522f

    bool GetFileSort(uint32_t *files, uint32_t *second) override; // 36, 0x965eb3
    bool SetFileSort(uint32_t files, uint32_t second) override;   // 37, 0x967d1e
    bool GetFolderSort(uint32_t *folders) override;          // 38, 0x965da8
    bool SetFolderSort(uint32_t folders) override;           // 39, 0x967ae1
    bool GetColumns(uint32_t *first, uint32_t *second, uint32_t *third) override; // 40, 0x965e17
    bool GetColumnOrder(uint32_t *columns, uint32_t *count) override;       // 41, 0x965e5e
    bool SetColumns(uint32_t first, uint32_t second, uint32_t third) override; // 42, 0x967c31
    bool SetColumnOrder(const uint32_t *columns, uint32_t count) override;  // 43, 0x967c5b

    cIGZFont *GetNameFont() override;                        // 44, 0x96604e
    bool GetNameFontId(uint32_t *id) override;               // 45, 0x966055
    bool GetNameColorRGB(uint32_t index, uint32_t *rgb) override; // 46, 0x966025
    uint32_t GetNameColor(uint32_t index) override;          // 47, 0x966017
    int32_t GetNameAlign() override;                         // 48, 0x96600f
    bool SetNameFont(cIGZFont *font) override;               // 49, 0x96805f
    bool SetNameFontId(uint32_t id) override;                // 50, 0x9680a8
    bool SetNameColorRGB(uint32_t index, uint32_t rgb) override; // 51, 0x968038
    bool SetNameColor(uint32_t index, uint32_t color) override;  // 52, 0x968012
    bool SetNameAlign(uint32_t align) override;              // 53, 0x967ff1
    cIGZFont *GetExtensionFont() override;                   // 54 (folded, 0x5fd7a4)
    bool GetExtensionFontId(uint32_t *id) override;          // 55, 0x9662c7
    bool GetExtensionColorRGB(uint32_t index, uint32_t *rgb) override; // 56, 0x96629e
    uint32_t GetExtensionColor(uint32_t index) override;     // 57, 0x966290
    int32_t GetExtensionAlign() override;                    // 58, 0x966288
    bool SetExtensionFont(cIGZFont *font) override;          // 59, 0x96837f
    bool SetExtensionFontId(uint32_t id) override;           // 60, 0x9683c8
    bool SetExtensionColorRGB(uint32_t index, uint32_t rgb) override; // 61, 0x968358
    bool SetExtensionColor(uint32_t index, uint32_t color) override;  // 62, 0x968332
    bool SetExtensionAlign(uint32_t align) override;         // 63, 0x968311
    cIGZFont *GetDriveFont() override;                       // 64, 0x965df8
    bool GetDriveFontId(uint32_t *id) override;              // 65, 0x965dff
    bool GetDriveColorRGB(uint32_t index, uint32_t *rgb) override; // 66, 0x965dcf
    uint32_t GetDriveColor(uint32_t index) override;         // 67, 0x965dc1
    int32_t GetDriveAlign() override;                        // 68, 0x965db9
    bool SetDriveFont(cIGZFont *font) override;              // 69, 0x967b70
    bool SetDriveFontId(uint32_t id) override;               // 70, 0x967bb9
    bool SetDriveColorRGB(uint32_t index, uint32_t rgb) override; // 71, 0x967b49
    bool SetDriveColor(uint32_t index, uint32_t color) override;  // 72, 0x967b23
    bool SetDriveAlign(uint32_t align) override;             // 73, 0x967b02

    int32_t GetIconColumnWidth() override;                   // 74, 0x965fcb
    bool SetIconColumnWidth(int32_t width) override;         // 75, 0x967eba
    int32_t GetExtensionColumnWidth() override;              // 76, 0x966281
    bool SetExtensionColumnWidth(int32_t width) override;    // 77, 0x9682f0
    int32_t GetRowHeight() override;                         // 78 (folded, 0x534030)
    bool SetRowHeight(int32_t height) override;              // 79, 0x96816b
    bool GetRowLines(bool *hidden, uint32_t *color) override;    // 80, 0x965fd2
    bool SetRowLines(bool hidden, uint32_t color) override;      // 81, 0x967edb
    bool GetRowLineColorRGB(uint32_t *rgb) override;             // 82, 0x965ffe
    bool SetRowLineColorRGB(uint32_t rgb) override;              // 83, 0x967f71
    bool GetColumnLines(bool *hidden, uint32_t *color) override; // 84, 0x965d18
    bool SetColumnLines(bool hidden, uint32_t color) override;   // 85, 0x9677f1
    bool GetColumnLineColorRGB(uint32_t *rgb) override;          // 86, 0x965d44
    bool SetColumnLineColorRGB(uint32_t rgb) override;           // 87, 0x96788a
    bool GetSelectedColors(uint32_t *text, uint32_t *background) override; // 88, 0x965fae
    bool SetSelectedColors(uint32_t text, uint32_t background) override;   // 89, 0x967e28
    bool GetUnidentified188(uint32_t *first, uint32_t *second, uint32_t *third) override; // 90, 0x965f85
    bool SetUnidentified188(uint32_t first, uint32_t second, uint32_t third) override;    // 91, 0x967df3
    cIGZFont *GetDefaultFont() override;                     // 92, 0x965d7c
    bool SetDefaultFont(cIGZFont *font) override;            // 93, 0x967a5e
    bool GetUpFolderText(cIGZString *text) override;         // 94, 0x96606d
    bool SetUpFolderText(const cIGZString *text) override;   // 95, 0x968141
    bool HasOutline() override;                              // 96, 0x966066
    bool SetOutline(bool on) override;                       // 97, 0x968118
    uint32_t GetVisibleDrives() override;                    // 98, 0x965e10
    bool SetVisibleDrives(uint32_t rows) override;           // 99, 0x967c15
    bool GetBackColorRGB(uint32_t *rgb) override;            // 100, 0x965cea
    uint32_t GetBackColor() override;                        // 101, 0x965cd6
    bool SetBackColorRGB(uint32_t rgb) override;             // 102, 0x9676cd
    bool SetBackColor(uint32_t color) override;              // 103, 0x96769a
    cIGZBuffer *GetBackImage() override;                     // 104, 0x965cfb
    bool SetBackImage(cIGZBuffer *image) override;           // 105, 0x9676ee
    bool IsBackgroundTransparent() override;                 // 106, 0x965d02
    void SetBackgroundTransparent(bool on) override;         // 107, 0x967737
    void SetTypesFilter(bool on) override;                   // 108, 0x965811

    bool Draw() override;                                    // 109 and cGZWin's 101, 0x965c1f
    void OnFinalRelease() override;                          // 110, 0x93c6cf
    bool GetListSelection(winfilebrowser::SelectionInfo *selection) override; // 111, 0x96624c
    bool CreateParts() override;                             // 112, 0x9626fc
    bool OnBeforeRefresh() override { return true; }         // 113 (folded, 0x144910)
    bool FillDrives() override;                              // 114, 0x966c8a
    void ChooseDefaultDirectory() override;                  // 115, 0x966dfc
    bool Refresh() override;                                 // 116, 0x969376
    bool FillFiles() override;                               // 117, 0x968959
    bool FillDrivePath() override;                           // 118, 0x96860e
    bool OpenDriveList() override;                           // 119, 0x966fbd
    bool CloseDriveList() override;                          // 120, 0x9673e3
    bool OpenFolderRow(uint32_t row) override;               // 121, 0x96640c
    bool SelectDriveRow(int32_t row) override;               // 122, 0x966352
    bool SelectFileRow(int32_t row) override;                // 123, 0x96649f
    bool OpenFileRow(int32_t row) override;                  // 124, 0x966702
    bool ClearFiles() override;                              // 125, 0x963780
    bool ClearDrives() override;                             // 126, 0x963750
    bool ClearFilters() override;                            // 127, 0x9637cf

    // ---- cGZWin ----
    bool DoMessage(cGZMessage *message) override;            // 3, 0x96529c: the parts' notifications
    bool Activate() override;                                // 4, 0x966924
    bool Teardown() override;                                // 5, 0x968424
    void SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom) override; // 64, 0x96766d

    // ---- pictures ----
    // 0x966e6d: makes one of the list's icons (a ListIcon) and sets it: from the control manager's image, else drawn.
    bool CreateListIcon(uint32_t icon);
    // 0x96428b: draws it in `area` of a buffer (null: nothing) on the transparent colour. Always true.
    bool DrawListIcon(uint32_t icon, cIGZBuffer *buffer, const cGZRect *area);
    // 0x9639d8: a new image of the up folder's or the new folder's button (a ButtonImage): four tiles, the first greyed.
    bool CreateButtonStrip(uint32_t button, cIGZBuffer **out);
    // 0x963877: a new image of the arrow that drops the list of drives down, four times the same.
    bool CreateArrowStrip(cIGZBuffer **out);

    // ---- the lists ----
    int32_t FindFileRow(const cRZString *name); // 0x966094: the row of the list of files with that name, 0 when there is none
    void ApplyTypedFilter();                    // 0x969316: the text of the name line becomes the filter

private:
    static bool CreateBuffer(cIGZBuffer **out, int32_t width, int32_t height);
    uint32_t TransparentColor() { return ConvertRGBToNative(255, 0, 255); }

    // ---- life cycle ----
    void UseOwnBuffer(bool on);  // the window's flags for a buffer of its own, or for one shared with what is behind
    void LoadButtonImage(uint32_t button, cIGZWinCtrlMgr *controls, uint32_t imageId); // the manager's image, else a drawn one
    void NotifyParent(uint32_t message, void *object);
    void NotifySelection(uint32_t message); // with what slot 111 gives
    void OnCommandMessage(cGZMessage *message);

    // ---- the look ----
    void RefillFiles(); // the next draw lists the files again
    bool SetStyleFont(CellStyle &style, cIGZFont *font);
    bool SetStyleColor(CellStyle &style, uint32_t index, uint32_t color);
    bool SetStyleAlign(CellStyle &style, uint32_t align);
    bool NeedsFontNow(uint32_t &heldId, uint32_t id, const CellStyle &style); // keeps the id; whether its font is wanted yet
    cIGZFont *FontOf(const CellStyle &style) { return style.mFont ? style.mFont : mFont; }
    void UpdateLineColors(); // of the list of files

    // ---- the parts ----
    uint32_t NativeLineColor(bool hidden, uint32_t rgb);
    void CreateDrivePart(uint32_t black, uint32_t white);
    void CreateArrowPart();
    void CreateFileListPart(uint32_t black, uint32_t white);
    void CreateToolButton(cIGZWinBtn *&button, Part part, cIGZBuffer *image);
    void CreateNamePart(uint32_t black, uint32_t white);
    void CreateFilterPart(uint32_t black, uint32_t white);
    void CreateDialogButton(cIGZWinBtn *&button, Part part, const char *caption, cIGZBuffer *image);
    void CreateLabel(cIGZWinText *&label, Part part, const char *caption, uint32_t color);
    template <class Control> void InsertPart(Control *control);

    // ---- the lists ----
    winfilebrowser::FilterGroup *FindFilterGroup(uint32_t group); // kCurrentGroup: the one in use; null: there is none
    uint32_t MakeFilterGroup(uint32_t group);                     // makes the ones up to it too, and gives its index
    void ListFolders(DirectoryScan &scan);
    void ListFiles(DirectoryScan &scan);
    bool IsListed(const cRZString &path);
    void SizeFileColumns();
    void FillFileRow(int32_t row, const winfilebrowser::FileEntry &file);
    bool IsDefaultSelection(const winfilebrowser::FileEntry &file);
    void ShowDrive(const winfilebrowser::DriveEntry &drive);
    void FillDriveListRow(int32_t row, const winfilebrowser::DriveEntry &drive);
    bool ChooseFile(const winfilebrowser::FileEntry *file); // into mSelection; false for none or an unknown one

public:
    std::vector<winfilebrowser::FileEntry *> mFiles; // +0x0fc owned
    // The controls, each counted, null while it is not shown.
    cIGZWinGrid *mDriveGrid = nullptr;               // +0x108 one row: the current drive or folder
    cIGZWinGrid *mDriveListGrid = nullptr;           // +0x10c the list dropped down (slot 119 makes it, 120 takes it away)
    cIGZWinBtn *mDriveArrowButton = nullptr;         // +0x110
    cIGZWinBtn *mUpFolderButton = nullptr;           // +0x114
    cIGZWinBtn *mNewFolderButton = nullptr;          // +0x118
    cIGZWinGrid *mFileGrid = nullptr;                // +0x11c
    cIGZWinTextEdit *mNameEdit = nullptr;            // +0x120 the file's name, or the filter to type (mTypesFilter)
    cIGZWinCombo *mFilterCombo = nullptr;            // +0x124
    cIGZWinBtn *mOkButton = nullptr;                 // +0x128
    cIGZWinBtn *mCancelButton = nullptr;             // +0x12c
    cIGZWinText *mLookInLabel = nullptr;             // +0x130
    cIGZWinText *mNameLabel = nullptr;               // +0x134
    cIGZWinText *mFilterLabel = nullptr;             // +0x138
    bool mPartShown[kPartCount];                     // +0x13c by Part
    winfilebrowser::FileOrder mOrder;                // +0x14c
    std::vector<winfilebrowser::FilterGroup> mFilterGroups; // +0x15c
    std::vector<cRZString> mFilterGroupNames;        // +0x168
    uint32_t mFilterGroup = 0;                       // +0x174 the one in use
    std::list<winfilebrowser::DriveEntry *> mDrives; // +0x178 owned
    bool mCaseSensitiveFilter = false;               // +0x180
    uint32_t mBrowserFlags = kListsUpFolder | kListsFolders | kListsFiles; // +0x184
    // Slots 90 and 91 only store and give them back; nothing in the browser reads them
    uint32_t mUnidentified188[3] = {}; // +0x188
    cRZString mDirectory;                            // +0x194 the current one, with a slash at its end
    cRZString mDefaultDirectory;                     // +0x1b4 taken when the current one is not there
    uint32_t mDefaultSelectionKind = winfilebrowser::Selection::kUpFolder; // +0x1d4 slots 29, 30
    int32_t mDriveRow = 0;                           // +0x1d8 the current row of the list of drives
    cRZString mDefaultSelectionName;                 // +0x1dc empty: the first of its kind
    cRZString mUpFolderText;                         // +0x1fc slots 94, 95
    cRZString mNewFolderName;                        // +0x21c
    winfilebrowser::ColumnPlace mColumns[kColumnCount]; // +0x23c by Column
    int32_t mRowHeight = 20;                         // +0x284
    int32_t mColumnCount = 0;                        // +0x288
    int32_t mFileRow = 0;                            // +0x28c the current row of the list of files
    uint32_t mVisibleDrives = 8;                     // +0x290 the most rows the list dropped down shows (slots 98, 99)
    int32_t mDriveColumnCount = 0;                   // +0x294 a folder of the path is a column further right than the last
    CellStyle mNameStyle;                            // +0x298 slots 44 to 53
    CellStyle mExtensionStyle;                       // +0x2bc slots 54 to 63
    CellStyle mIconStyle;                            // +0x2e0 of the icon column
    CellStyle mDriveStyle;                           // +0x304 slots 64 to 73
    uint32_t mNameFontId = 0;                        // +0x328 the control manager's fonts of three of them, 0: the default
    uint32_t mExtensionFontId = 0;                   // +0x32c
    uint32_t mDriveFontId = 0;                       // +0x330
    cIGZFont *mFont = nullptr;                       // +0x334 where a style has none (slots 92, 93)
    cIGZBuffer *mIcons[winfilebrowser::kListIconCount] = {}; // +0x338 counted, by ListIcon
    int32_t mFirstColumnWidth = 20;                  // +0x354 of the icons and the extensions when the window is activated
    int32_t mUnused358 = 20;                   // +0x358 unused: 20 from the constructor (0x962422), never read
    cIGZBuffer *mButtonImages[winfilebrowser::kButtonImageCount] = {}; // +0x35c counted, by ButtonImage
    uint32_t mRowLineColor = 0xff000000;             // +0x36c RGB, slots 80 to 83
    uint32_t mColumnLineColor = 0xff000000;          // +0x370 RGB, slots 84 to 87
    // DEVIATION(init): 0x96243c skips these two; they can be read (slots 80, 84) before Activate sets them.
    bool mHidesRowLines = false;                     // +0x374
    bool mHidesColumnLines = false;                  // +0x375
    bool mHasOutline = false;                        // +0x376 slots 96, 97
    bool mHasBackground = false;                     // +0x377 slots 101 to 107: false: what is behind shows through
    uint32_t mBackColor = 0xffffffff;                // +0x378 RGB
    cIGZBuffer *mBackImage = nullptr;                // +0x37c counted (slot 105)
    int32_t mScrollbarWidth = 20;                    // +0x380
    int32_t mUnused384 = 20;                   // +0x384 unused: 20 from the constructor (0x96244e), never read
    bool mFilesDirty = false;                        // +0x388 the next draw lists the files again
    winfilebrowser::Selection mSelection;            // +0x38c
    bool mUsesFilterGroup = true;                    // +0x3f4 else mTypedFilter
    bool mTypesFilter = false;                       // +0x3f5 the name line is one for a filter
    cRZString mTypedFilter;                          // +0x3f8
};
static_assert(offsetof(cGZWinFileBrowser, mFiles) == 0xfc && offsetof(cGZWinFileBrowser, mFileGrid) == 0x11c,
              "cGZWinFileBrowser layout");
static_assert(offsetof(cGZWinFileBrowser, mPartShown) == 0x13c && offsetof(cGZWinFileBrowser, mOrder) == 0x14c,
              "cGZWinFileBrowser layout");
static_assert(offsetof(cGZWinFileBrowser, mFilterGroups) == 0x15c && offsetof(cGZWinFileBrowser, mDrives) == 0x178,
              "cGZWinFileBrowser layout");
static_assert(offsetof(cGZWinFileBrowser, mDirectory) == 0x194 && offsetof(cGZWinFileBrowser, mDriveRow) == 0x1d8,
              "cGZWinFileBrowser layout");
static_assert(offsetof(cGZWinFileBrowser, mColumns) == 0x23c && offsetof(cGZWinFileBrowser, mRowHeight) == 0x284,
              "cGZWinFileBrowser layout");
static_assert(offsetof(cGZWinFileBrowser, mNameStyle) == 0x298 && offsetof(cGZWinFileBrowser, mNameFontId) == 0x328,
              "cGZWinFileBrowser layout");
static_assert(offsetof(cGZWinFileBrowser, mIcons) == 0x338 && offsetof(cGZWinFileBrowser, mButtonImages) == 0x35c,
              "cGZWinFileBrowser layout");
static_assert(offsetof(cGZWinFileBrowser, mBackImage) == 0x37c && offsetof(cGZWinFileBrowser, mFilesDirty) == 0x388,
              "cGZWinFileBrowser layout");
static_assert(offsetof(cGZWinFileBrowser, mSelection) == 0x38c && offsetof(cGZWinFileBrowser, mTypedFilter) == 0x3f8,
              "cGZWinFileBrowser layout");
static_assert(sizeof(cGZWinFileBrowser) == 0x418, "cGZWinFileBrowser: 0x418 bytes");

static_assert(offsetof(cGZWinFileBrowser, mRowLineColor) == 0x36c && offsetof(cGZWinFileBrowser, mBackColor) == 0x378,
              "cGZWinFileBrowser layout");

// The hooks' entry points of the constructors and destructors (`this` in ecx).
struct cGZWinFileBrowserAdapters {
    static cGZWinFileBrowser *__fastcall Construct(void *memory);
    static winfilebrowser::DriveEntry *__fastcall ConstructDrive(void *memory);
    static winfilebrowser::DriveEntry *__fastcall DeletingDestructDrive(winfilebrowser::DriveEntry *self, void *, uint32_t flags);
    static winfilebrowser::FileEntry *__fastcall ConstructFile(void *memory);
    static void __fastcall DestructFile(winfilebrowser::FileEntry *self);
    static winfilebrowser::Selection *__fastcall ConstructSelection(void *memory);
    static void __fastcall DestructSelection(winfilebrowser::Selection *self);
};
