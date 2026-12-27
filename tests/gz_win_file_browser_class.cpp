// Differential tests for the class cGZWinFileBrowser (src/gz/cGZWinFileBrowser.size.cpp, ...Look, ...Parts, ...Lists): its
// constructor, its factory, its destructor and every slot of its own that is no shared body, on both faces.
//
// Each side makes its browser with its own constructor and is called through its own tables, in the world of
// tests/gz_win_file_browser_world.h: the controls, the window manager, the control manager, the registry, the graphics system,
// the fonts and the images are drawfx fakes, the searches of directories (0x1c54dd, 0x1c5678, 0x1c54b2) run over a made-up file
// system. The slots that a slot calls run for real on both sides, cGZWin's too. The calls on all fakes, the messages the owner
// hears, the results, everything the browser is afterwards and the blocks it leaves behind are compared. Calls without an effect
// are not compared: the graphics system's counting, and when a part is asked for its window (IsLeftOut).
//
// Reached through the tables: Release (0x96744b), OnFinalRelease (0x93c6cf) and the deleting destructor (0x9626da), and the
// adjustors of QueryInterface (0x96743b), Release (0x967463), the destructor (0x9626aa) and Draw (0x967443, the browser face's
// slot 109).
//
// Not compared:
// - 0x962283 (the constructor): mHidesRowLines and mHidesColumnLines, which the original leaves as they were (0x96243c);
//   ours clears them.
// - 0x966c8a (FillDrives): a drive whose name has fewer than two characters, whose entry the original leaks (0x966d78).
//   Windows gives none (GetLogicalDriveStrings: "c:\"). GZWinFileBrowser_ShortDrive checks ours.
// - 0x96508c (CreateNewFolder): a folder name with a '%', which the original takes for a format (0x965139).
//   GZWinFileBrowser_NewFolderPercent checks ours.
// - 0x96649f, 0x966702 (SelectFileRow, OpenFileRow): rows that are not in the list, which the original reads all the same
//   (0x9664b2, 0x966715). GZWinFileBrowser_NoSuchRow checks ours.
// - 0x967933 (SetFilterGroup): typing filters without a name line, which the original does not look for (0x9679c9).
//   GZWinFileBrowser_NoNameLine checks ours.
// - 0x966924 (Activate): a world without a control manager, which the original asks for the second button's image all the
//   same (0x966bf8). GZWinFileBrowser_NoControlManager checks ours.
//
// Preconditions:
// - 0x966017, 0x968012, 0x966025, 0x968038 (GetNameColor, SetNameColor, and both by RGB): a colour's index is below 6,
//   the number a style has: 0x96601b and 0x96801a use it unchecked.
// - 0x966290, 0x968332, 0x96629e, 0x968358 (the same of the extensions): a colour's index is below 6, the number a style
//   has: 0x966294 and 0x96833a use it unchecked.
// - 0x965dc1, 0x967b23, 0x965dcf, 0x967b49 (the same of the drives): a colour's index is below 6, the number a style has:
//   0x965dc5 and 0x967b2b use it unchecked.
// - 0x9680a8, 0x9683c8, 0x967bb9 (SetNameFontId, SetExtensionFontId, SetDriveFontId): there is a control manager:
//   0x9680ee, 0x96840e and 0x967bff ask it unchecked.
// - 0x968959 (FillFiles): there is a list of files and its rows have a height: 0x968999 reads the one unchecked, 0x968d4f
//   divides by the other. Activate makes the list, and only slot 11, which nothing calls, could take a part away.
// - 0x96860e, 0x966fbd (FillDrivePath, OpenDriveList): there is a drive part, likewise: 0x968852 and 0x96713c use it
//   unchecked.
// - 0x969376, 0x965c1f, 0x967d69, 0x967d4e, 0x96385a, 0x966352, 0x96640c, 0x9662d8, 0x9636f7, 0x96508c (Refresh and what
//   refreshes: Draw, SetBrowserFlags, SetFlags, ClearFlags, SelectDriveRow, OpenFolderRow, GoUp, ChangeDirectory,
//   CreateNewFolder): the same of both parts, through slots 117 and 118 (0x968999, 0x968852).
// - 0x966924, 0x9626fc (Activate, CreateParts): a buffer can be made for an image that the control manager has not:
//   neither side looks before it uses it (0x966bf5).
// - 0x9626fc (CreateParts): there is a control manager when the line with the filters is a cGZWinCombo of the side's own,
//   whose constructor asks it unchecked (0x956697).
// - 0x96529c (DoMessage): a notification's row is one of the list's (0x9664b2, 0x966715), a command of the line with the
//   filters comes while there is one (0x9652fb), and filters are typed only while there is a name line (0x9679c9).
#include "gz_win_file_browser_world.h"

#include "ui/cGZWinCombo.h"
#include "ui/cGZWinTextEdit.h"

namespace {

using namespace filebrowserworld;

const vtpair::Entry kPairs[] = {
    {"cGZWinFileBrowser", Browser::kVTable, &Browser::OwnVTable},
    {"cGZWinFileBrowser (cGZWin)", Browser::kWinVTable, &Browser::OwnWinVTable},
};
REGISTER_VT_PAIRS(kPairs);

void RandomAnswers(uint32_t seed)
{
    std::mt19937 rng(seed ^ 0x51ed270b);
    gAnswers = {};
    gAnswers.controls = rng() % 8 != 0;
    gAnswers.missingImages = rng() % 3 ? 0 : rng();
    gAnswers.missingFonts = rng() % 3 ? 0 : rng();
    gAnswers.buffers = rng() % 8 != 0;
    gAnswers.parent = rng() % 6 != 0;
    gAnswers.frame = rng() % 3 != 0;
    gAnswers.typed = rng() % 4 ? Any(kFileNames, rng) : "";
    gAnswers.selection = rng() % 5;
    gAnswers.selectedRow = int32_t(rng() % 6);
    gAnswers.createFails = rng() % 6 == 0;
    gAnswers.removeFails = rng() % 4 == 0;
    gAnswers.registered = rng() % 8 != 0;
}

void NoteBool(uint32_t result) { Note("al", result & 0xff); }

uint32_t RandomGroup(std::mt19937 &rng) { return rng() % 3 ? rng() % 5 : cIGZWinFileBrowser::kCurrentGroup; }

// ---- the slots ----

struct NamedSlot {
    unsigned slot;
    uint32_t rva;
    const char *name;
};

// The browser's own face.
constexpr NamedSlot kBrowserSlots[] = {
    {4, 0x96587b, "Close"},
    {5, 0x967d4e, "SetFlags"},
    {6, 0x967d69, "SetBrowserFlags"},
    {7, 0x96385a, "ClearFlags"},
    {8, 0x966e5d, "HasFlags"},
    {9, 0x3b3fe0, "GetBrowserFlags"},
    {10, 0x965d0d, "GetPartWindow"},
    {11, 0x965571, "ShowPart"},
    {12, 0x967e77, "SetIcon"},
    {13, 0x967773, "SetButtonImage"},
    {14, 0x965d55, "GetDefaultPath"},
    {15, 0x967a0d, "SetDefaultPath"},
    {16, 0x965d55, "GetDirectory"},
    {17, 0x96790f, "SetDirectory"},
    {18, 0x966157, "GetSelection"},
    {19, 0x96818c, "SetSelectedFile"},
    {20, 0x965f46, "GetFilterCount"},
    {21, 0x965ed0, "GetFilter"},
    {22, 0x9635a5, "AddFilter"},
    {23, 0x963671, "SetFilterGroupName"},
    {24, 0x967473, "RemoveFilter"},
    {25, 0x967511, "RemoveFilterByNumber"},
    {26, 0x96759e, "RemoveFilters"},
    {27, 0x96746b, "RemoveAllFilters"},
    {28, 0x967933, "SetFilterGroup"},
    {29, 0x965d83, "GetDefaultSelection"},
    {30, 0x967a7f, "SetDefaultSelection"},
    {31, 0x968104, "SetNewFolderName"},
    {32, 0x9662d8, "GoUp"},
    {33, 0x9636f7, "ChangeDirectory"},
    {34, 0x96508c, "CreateNewFolder"},
    {35, 0x96522f, "RemoveFolder"},
    {36, 0x965eb3, "GetFileSort"},
    {37, 0x967d1e, "SetFileSort"},
    {38, 0x965da8, "GetFolderSort"},
    {39, 0x967ae1, "SetFolderSort"},
    {40, 0x965e17, "GetColumns"},
    {41, 0x965e5e, "GetColumnOrder"},
    {42, 0x967c31, "SetColumns"},
    {43, 0x967c5b, "SetColumnOrder"},
    {44, 0x96604e, "GetNameFont"},
    {45, 0x966055, "GetNameFontId"},
    {46, 0x966025, "GetNameColorRGB"},
    {47, 0x966017, "GetNameColor"},
    {48, 0x96600f, "GetNameAlign"},
    {49, 0x96805f, "SetNameFont"},
    {50, 0x9680a8, "SetNameFontId"},
    {51, 0x968038, "SetNameColorRGB"},
    {52, 0x968012, "SetNameColor"},
    {53, 0x967ff1, "SetNameAlign"},
    {54, 0x5fd7a4, "GetExtensionFont"},
    {55, 0x9662c7, "GetExtensionFontId"},
    {56, 0x96629e, "GetExtensionColorRGB"},
    {57, 0x966290, "GetExtensionColor"},
    {58, 0x966288, "GetExtensionAlign"},
    {59, 0x96837f, "SetExtensionFont"},
    {60, 0x9683c8, "SetExtensionFontId"},
    {61, 0x968358, "SetExtensionColorRGB"},
    {62, 0x968332, "SetExtensionColor"},
    {63, 0x968311, "SetExtensionAlign"},
    {64, 0x965df8, "GetDriveFont"},
    {65, 0x965dff, "GetDriveFontId"},
    {66, 0x965dcf, "GetDriveColorRGB"},
    {67, 0x965dc1, "GetDriveColor"},
    {68, 0x965db9, "GetDriveAlign"},
    {69, 0x967b70, "SetDriveFont"},
    {70, 0x967bb9, "SetDriveFontId"},
    {71, 0x967b49, "SetDriveColorRGB"},
    {72, 0x967b23, "SetDriveColor"},
    {73, 0x967b02, "SetDriveAlign"},
    {74, 0x965fcb, "GetIconColumnWidth"},
    {75, 0x967eba, "SetIconColumnWidth"},
    {76, 0x966281, "GetExtensionColumnWidth"},
    {77, 0x9682f0, "SetExtensionColumnWidth"},
    {78, 0x534030, "GetRowHeight"},
    {79, 0x96816b, "SetRowHeight"},
    {80, 0x965fd2, "GetRowLines"},
    {81, 0x967edb, "SetRowLines"},
    {82, 0x965ffe, "GetRowLineColorRGB"},
    {83, 0x967f71, "SetRowLineColorRGB"},
    {84, 0x965d18, "GetColumnLines"},
    {85, 0x9677f1, "SetColumnLines"},
    {86, 0x965d44, "GetColumnLineColorRGB"},
    {87, 0x96788a, "SetColumnLineColorRGB"},
    {88, 0x965fae, "GetSelectedColors"},
    {89, 0x967e28, "SetSelectedColors"},
    {90, 0x965f85, "GetUnidentified188"},
    {91, 0x967df3, "SetUnidentified188"},
    {92, 0x965d7c, "GetDefaultFont"},
    {93, 0x967a5e, "SetDefaultFont"},
    {94, 0x96606d, "GetUpFolderText"},
    {95, 0x968141, "SetUpFolderText"},
    {96, 0x966066, "HasOutline"},
    {97, 0x968118, "SetOutline"},
    {98, 0x965e10, "GetVisibleDrives"},
    {99, 0x967c15, "SetVisibleDrives"},
    {100, 0x965cea, "GetBackColorRGB"},
    {101, 0x965cd6, "GetBackColor"},
    {102, 0x9676cd, "SetBackColorRGB"},
    {103, 0x96769a, "SetBackColor"},
    {104, 0x965cfb, "GetBackImage"},
    {105, 0x9676ee, "SetBackImage"},
    {106, 0x965d02, "IsBackgroundTransparent"},
    {107, 0x967737, "SetBackgroundTransparent"},
    {108, 0x965811, "SetTypesFilter"},
    {109, 0x965c1f, "Draw"},
    {111, 0x96624c, "GetListSelection"},
    {112, 0x9626fc, "CreateParts"},
    {113, 0x144910, "OnBeforeRefresh"},
    {114, 0x966c8a, "FillDrives"},
    {115, 0x966dfc, "ChooseDefaultDirectory"},
    {116, 0x969376, "Refresh"},
    {117, 0x968959, "FillFiles"},
    {118, 0x96860e, "FillDrivePath"},
    {119, 0x966fbd, "OpenDriveList"},
    {120, 0x9673e3, "CloseDriveList"},
    {121, 0x96640c, "OpenFolderRow"},
    {122, 0x966352, "SelectDriveRow"},
    {123, 0x96649f, "SelectFileRow"},
    {124, 0x966702, "OpenFileRow"},
    {125, 0x963780, "ClearFiles"},
    {126, 0x963750, "ClearDrives"},
    {127, 0x9637cf, "ClearFilters"},
};

void NoteSelection(const SelectionInfo &info)
{
    Note("info", {info.mKind, info.mNumber, Ptr(info.mPath), Ptr(info.mDirectory), Ptr(info.mName)});
}

// Calls a slot of the browser's face with random arguments and notes what it gives back.
void CallBrowserSlot(unsigned slot, std::mt19937 &rng)
{
    const uint32_t word = rng();
    const uint32_t index = rng() % 6;
    switch (slot) {
    case 4: BrowserSlot<void>(slot, word); break;
    case 5:
    case 6:
    case 7: BrowserSlot<void>(slot, rng() & 0x1f); break;
    case 8: NoteBool(BrowserSlot<uint32_t>(slot, rng() & 0x1f)); break;
    case 9:
    case 74:
    case 76:
    case 78:
    case 98: Note("number", BrowserSlot<uint32_t>(slot)); break;
    case 10: {
        const uint32_t id = Browser::kFirstPartId + rng() % 14;
        gBrowser->mChildren->windows.push_back(As<ifaces::cIGZWin>(&gParts[3].window.f));
        gBrowser->mChildren->windows.push_back(As<ifaces::cIGZWin>(&gParts[8].window.f));
        Note("window", Ptr(BrowserSlot<void *>(slot, id)));
        break;
    }
    case 11: {
        const uint32_t part = rng() % 14;
        for (unsigned i = 0; i < Browser::kPartCount; ++i)
            if (rng() % 4) gBrowser->mChildren->windows.push_back(As<ifaces::cIGZWin>(&gParts[i].window.f));
        BrowserSlot<void>(slot, Browser::kFirstPartId - (word % 16 == 0) + part, uint32_t(word % 4 == 1) | word << 8);
        break;
    }
    case 12: BrowserSlot<void>(slot, rng() % 8, word % 4 ? Image(rng()) : nullptr); break;
    case 13: BrowserSlot<void>(slot, rng() % 5, word % 4 ? Image(rng()) : nullptr); break;
    case 14:
    case 16:
    case 94: {
        cRZString out("before");
        NoteBool(BrowserSlot<uint32_t>(slot, static_cast<cIGZString *>(&out)));
        NoteText("text", out.mString);
        break;
    }
    case 15:
    case 17:
    case 33: {
        const cRZString path(Any(kPaths, rng));
        NoteBool(BrowserSlot<uint32_t>(slot, static_cast<const cIGZString *>(&path)));
        break;
    }
    case 35: {
        const cRZString path(rng() % 2 ? gBrowser->mDirectory.mString + Any(kFileNames, rng) : std::string(Any(kPaths, rng)));
        NoteBool(BrowserSlot<uint32_t>(slot, static_cast<const cIGZString *>(&path)));
        break;
    }
    case 18:
    case 111: {
        SelectionInfo info;
        NoteBool(BrowserSlot<uint32_t>(slot, &info));
        NoteSelection(info);
        break;
    }
    case 19: {
        const cRZString path(std::string(Any(kPaths, rng)) + Any(kFileNames, rng));
        NoteBool(BrowserSlot<uint32_t>(slot, static_cast<const cIGZString *>(&path)));
        break;
    }
    case 20: Note("filters", BrowserSlot<uint32_t>(slot, RandomGroup(rng))); break;
    case 21: {
        cRZString pattern("before");
        cIGZBuffer *icon = nullptr;
        uint32_t number = 77;
        const uint32_t at = rng() % 4, group = RandomGroup(rng);
        NoteBool(BrowserSlot<uint32_t>(slot, at, static_cast<cIGZString *>(&pattern), &icon, &number, group));
        NoteText("pattern", pattern.mString);
        Note("filter", {Ptr(icon), number});
        break;
    }
    case 22: {
        const cRZString pattern(Any(kPatterns, rng));
        cIGZBuffer *const icon = word % 3 ? Image(rng()) : nullptr;
        const uint32_t group = RandomGroup(rng);
        NoteBool(BrowserSlot<uint32_t>(slot, static_cast<const cIGZString *>(&pattern), icon, word, group));
        break;
    }
    case 23: {
        const cRZString name(rng() % 2 ? "Pictures" : "Pictures and all that goes with them");
        NoteBool(BrowserSlot<uint32_t>(slot, static_cast<const cIGZString *>(&name), RandomGroup(rng)));
        break;
    }
    case 24: {
        const cRZString pattern(Any(kPatterns, rng));
        NoteBool(BrowserSlot<uint32_t>(slot, static_cast<const cIGZString *>(&pattern), RandomGroup(rng)));
        break;
    }
    case 25: {
        const uint32_t number = rng() % 5;
        NoteBool(BrowserSlot<uint32_t>(slot, number, RandomGroup(rng)));
        break;
    }
    case 26: {
        const uint32_t first = rng() % 4, count = rng() % 6 ? rng() % 4 : 0xffffffffu;
        NoteBool(BrowserSlot<uint32_t>(slot, first, count, RandomGroup(rng)));
        break;
    }
    case 28:
        if (!gBrowser->mNameEdit) gBrowser->mTypesFilter = false; // 0x9679c9
        NoteBool(BrowserSlot<uint32_t>(slot, RandomGroup(rng)));
        break;
    case 29: {
        uint32_t kind = 77;
        cRZString name("before"), extension("before");
        NoteBool(BrowserSlot<uint32_t>(slot, &kind, static_cast<cIGZString *>(&name), static_cast<cIGZString *>(&extension)));
        Note("kind", kind);
        NoteText("name", name.mString);
        NoteText("extension", extension.mString);
        break;
    }
    case 30: {
        const cRZString name(Any(kFileNames, rng)), extension(rng() % 2 ? ".txt" : "");
        NoteBool(BrowserSlot<uint32_t>(slot, rng() % 4, static_cast<const cIGZString *>(&name),
                                       static_cast<const cIGZString *>(&extension)));
        break;
    }
    case 31:
    case 95: {
        const cRZString name(rng() % 2 ? "Up" : "a new name for a folder");
        NoteBool(BrowserSlot<uint32_t>(slot, static_cast<const cIGZString *>(&name)));
        break;
    }
    case 36:
    case 88: {
        uint32_t first = 77, second = 78;
        NoteBool(BrowserSlot<uint32_t>(slot, &first, &second));
        Note("two", {first, second});
        break;
    }
    case 37:
    case 89: {
        const uint32_t second = rng();
        NoteBool(BrowserSlot<uint32_t>(slot, word, second));
        break;
    }
    case 38:
    case 45:
    case 55:
    case 65:
    case 82:
    case 86:
    case 100: {
        uint32_t out = 77;
        NoteBool(BrowserSlot<uint32_t>(slot, &out));
        Note("one", out);
        break;
    }
    case 39:
    case 53:
    case 63:
    case 73:
    case 75:
    case 77:
    case 79:
    case 83:
    case 87:
    case 102:
    case 103: NoteBool(BrowserSlot<uint32_t>(slot, word)); break;
    case 99: NoteBool(BrowserSlot<uint32_t>(slot, word % 4 ? rng() % 8 : word)); break;
    case 40:
    case 90: {
        uint32_t out[3] = {77, 78, 79};
        NoteBool(BrowserSlot<uint32_t>(slot, &out[0], &out[1], &out[2]));
        Note("three", {out[0], out[1], out[2]});
        break;
    }
    case 41: {
        uint32_t out[9], count = rng() % 9;
        std::fill_n(out, std::size(out), 0x99u);
        NoteBool(BrowserSlot<uint32_t>(slot, out, &count));
        Note("count", count);
        for (const uint32_t column : out) Note("column", column);
        break;
    }
    case 42: {
        const uint32_t second = rng() % 7, third = rng() % 7;
        NoteBool(BrowserSlot<uint32_t>(slot, rng() % 7, second, third));
        break;
    }
    case 43: {
        uint32_t columns[8];
        for (uint32_t &column : columns) column = rng() % 8;
        NoteBool(BrowserSlot<uint32_t>(slot, static_cast<const uint32_t *>(columns), rng() % 9));
        break;
    }
    case 44:
    case 54:
    case 64:
    case 92:
    case 104: Note("object", Ptr(BrowserSlot<void *>(slot))); break;
    case 46:
    case 56:
    case 66: {
        uint32_t rgb = 77;
        NoteBool(BrowserSlot<uint32_t>(slot, index, &rgb));
        Note("rgb", rgb);
        break;
    }
    case 47:
    case 57:
    case 67: Note("color", BrowserSlot<uint32_t>(slot, index)); break;
    case 48:
    case 58:
    case 68: Note("align", BrowserSlot<uint32_t>(slot)); break;
    case 49:
    case 59:
    case 69:
    case 93: NoteBool(BrowserSlot<uint32_t>(slot, Font(rng()))); break;
    case 50:
    case 60:
    case 70:
        gAnswers.controls = true; // asked without looking
        NoteBool(BrowserSlot<uint32_t>(slot, rng() % 4));
        break;
    case 51:
    case 52:
    case 61:
    case 62:
    case 71:
    case 72: NoteBool(BrowserSlot<uint32_t>(slot, index, word)); break;
    case 80:
    case 84: {
        uint32_t color = 77;
        uint8_t hidden[4] = {9, 9, 9, 9};
        NoteBool(BrowserSlot<uint32_t>(slot, hidden, &color));
        Note("lines", {color, hidden[0], hidden[1]});
        break;
    }
    case 81:
    case 85: {
        const uint32_t color = rng();
        if (word % 5 == 0) gBrowser->mFileGrid = nullptr;
        NoteBool(BrowserSlot<uint32_t>(slot, word % 2 | word << 8, color));
        break;
    }
    case 91: {
        const uint32_t second = rng(), third = rng();
        NoteBool(BrowserSlot<uint32_t>(slot, word, second, third));
        break;
    }
    case 96:
    case 106:
    case 109:
    case 112:
    case 113:
    case 114:
    case 116:
    case 117:
    case 118:
    case 119:
    case 120:
    case 125:
    case 126:
    case 127:
    case 27:
    case 32:
    case 34: NoteBool(BrowserSlot<uint32_t>(slot)); break;
    case 97: NoteBool(BrowserSlot<uint32_t>(slot, word % 2 | word << 8)); break;
    case 101: Note("color", BrowserSlot<uint32_t>(slot)); break;
    case 105: NoteBool(BrowserSlot<uint32_t>(slot, word % 4 ? Image(rng()) : nullptr)); break;
    case 107:
    case 108: BrowserSlot<void>(slot, word % 2 | word << 8); break;
    case 115: BrowserSlot<void>(slot); break;
    case 121: NoteBool(BrowserSlot<uint32_t>(slot, word % 8 ? rng() % 7 : word)); break;
    case 122: NoteBool(BrowserSlot<uint32_t>(slot, int32_t(rng() % 8) - 1)); break;
    case 123:
    case 124: // only rows of the list (0x9664b2, 0x966715)
        if (!gBrowser->mFiles.empty()) NoteBool(BrowserSlot<uint32_t>(slot, rng() % uint32_t(gBrowser->mFiles.size())));
        break;
    }
}

// A message of one of the parts, or another.
void SendMessage(std::mt19937 &rng)
{
    static constexpr uint32_t kIds[] = {WindowMessage::kCommand,        WindowMessage::kCommand,
                                        cGZWinGrid::kNotifyMoved,       cGZWinGrid::kNotifyClicked,
                                        cGZWinGrid::kNotifyDoubleClicked, cGZWinGrid::kNotifyKey,
                                        cGZWinGrid::kNotifyClickedOutside, cGZWinTextEdit::kNotifyTextChanged,
                                        cGZWinGrid::kNotifyHover,       0x7abe0000};
    static constexpr unsigned kGrids[] = {Browser::kDrivePart, Browser::kDriveListPart, Browser::kFileListPart};
    WindowMessage message{};
    message.id = kIds[rng() % std::size(kIds)];
    message.object = &gParts[kGrids[rng() % 3]].face;
    const int32_t rows = int32_t(gBrowser->mFiles.size());
    wingrid::CellIndex cell{int32_t(rng() % 3), rows ? int32_t(rng() % uint32_t(rows)) : 0};
    wingrid::GridHit hit(rng() % 4 ? wingrid::GridHit::kCell : int32_t(rng() % 7), cell);
    switch (message.id) {
    case WindowMessage::kCommand: {
        static constexpr uint32_t kCommands[] = {0x287259f6, 0x287259f6, 0x287259f6, cGZWinCombo::kNotifySelectionChanged, 5};
        message.param1 = int32_t(kCommands[rng() % std::size(kCommands)]);
        message.param2 = int32_t(Browser::kFirstPartId + (rng() % 3 ? rng() % 10 : Browser::kFilterPart));
        if (!gBrowser->mFilterCombo) gBrowser->mFilterCombo = Face<cIGZWinCombo>(Browser::kFilterPart); // 0x9652fb
        break;
    }
    case cGZWinGrid::kNotifyMoved:
        if (rows == 0) cell.row = gBrowser->mFileRow; // 0x9664b2
        message.object2 = &cell;
        break;
    case cGZWinGrid::kNotifyClicked: message.object2 = &hit; break;
    case cGZWinGrid::kNotifyDoubleClicked:
        if (rows == 0) hit.mPlace = wingrid::GridHit::kNowhere; // 0x966715
        message.object2 = &hit;
        break;
    case cGZWinGrid::kNotifyKey: message.param2 = int32_t(rng() % 5 ? rng() % 2 ? 0xd : 0x1b : 0x20); break;
    case cGZWinTextEdit::kNotifyTextChanged:
        message.object = rng() % 4 ? static_cast<void *>(gBrowser->mNameEdit) : &gParts[Browser::kNamePart].face;
        if (!message.object) message.object = &gParts[Browser::kLookInPart].face;
        break;
    }
    if (!gBrowser->mNameEdit) gBrowser->mTypesFilter = false; // 0x9679c9
    message.param3 = rng();
    Note("message", {message.id, uint32_t(message.param2)});
    NoteBool(WindowSlot<uint32_t>(3, &message));
}

// One case: a browser with random contents, `act` on it, all it is afterwards, and its end.
template <class Act> bool RunCase(difftest::Context &ctx, const char *what, uint32_t seed, Act &&act)
{
    RandomAnswers(seed);
    return SameSides(ctx, what, seed, [&](bool orig, std::mt19937 &rng) {
        Browser &b = *MakeBrowser(ctx, orig);
        PlaceBrowser(b);
        FillBrowser(b, rng);
        act(rng);
        DumpBrowser(b, orig);
        DropFakeChildren();
        Note("released", BrowserSlot<uint32_t>(2));
    });
}

} // namespace

// ---- life cycle ----

DIFF_TEST(GZWinFileBrowser_Construct, 0x962283)
{
    Services services;
    for (uint32_t seed = 0; seed < 4; ++seed) {
        gAnswers = {};
        const bool same = SameSides(ctx, "constructor", seed, [&](bool orig, std::mt19937 &) {
            Browser &b = *MakeBrowser(ctx, orig);
            DumpBrowser(b, orig);
            Note("compares", P(reinterpret_cast<const void *>(b.mOrder.mCompare)) ==
                                 P(orig ? ctx.image.At<const void>(0x9658d0)
                                        : reinterpret_cast<const void *>(&winfilebrowser::CompareFiles)));
            // The end: the destructor alone, the deleting one of window slot 170, or the last Release.
            b.mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(&gManager);
            if (seed == 0) {
                if (orig) ctx.Original<void(__fastcall *)(void *)>(0x9625eb)(&b);
                else b.cGZWinFileBrowser::~cGZWinFileBrowser();
                ::operator delete(&b);
            } else if (seed < 3) {
                const bool deletes = seed == 1;
                Note("same", WindowSlot<void *>(170, uint32_t(deletes)) == static_cast<cGZWin *>(&b));
                if (!deletes) ::operator delete(&b);
            } else {
                b.mRefCount = 1;
                Note("released", WindowSlot<uint32_t>(2));
            }
        });
        if (!same) return;
    }
    // Ours alone: the lines are shown from the start.
    alignas(Browser) uint8_t memory[sizeof(Browser)];
    std::memset(memory, 0xcd, sizeof memory);
    Browser *const b = cGZWinFileBrowserAdapters::Construct(memory);
    ++ctx.cases;
    if (b->mHidesRowLines || b->mHidesColumnLines) ctx.Fail("lines are hidden from the start");
    b->cGZWinFileBrowser::~cGZWinFileBrowser();
}

DIFF_TEST(GZWinFileBrowser_Create, 0x92f76f)
{
    Services services;
    gAnswers = {};
    SameSides(ctx, "factory", 0, [&](bool orig, std::mt19937 &) {
        cGZWin *const window = orig ? ctx.Original<cGZWin *(__cdecl *)()>(0x92f76f)() : Browser::Create();
        gBrowser = static_cast<Browser *>(window);
        const auto *const words = reinterpret_cast<const uint32_t *>(gBrowser);
        const auto side = orig ? vtpair::Side::Original : vtpair::Side::Ours;
        Note("tables", {vtpair::IsTableOf(words[0], side, Browser::kVTable), vtpair::IsTableOf(words[1], side, Browser::kWinVTable)});
        NoteText("new folder", gBrowser->mNewFolderName.mString);
        gBrowser->mRefCount = 2;
        Note("released", BrowserSlot<uint32_t>(2));
        Note("released", BrowserSlot<uint32_t>(2));
    });
}

DIFF_TEST(GZWinFileBrowser_Faces, 0x967419)
{
    Services services;
    static constexpr uint32_t kIids[] = {cIGZWinFileBrowser::kIID, 1, 0x3aa52e65, 0x22baab07, 0x62ecd6fb, 0};
    for (uint32_t seed = 0; seed < std::size(kIids) * 2; ++seed) {
        const bool same = RunCase(ctx, "faces", seed, [&](std::mt19937 &) {
            void *out = nullptr;
            const uint32_t iid = kIids[seed / 2];
            NoteBool(seed % 2 ? WindowSlot<uint32_t>(0, iid, &out) : BrowserSlot<uint32_t>(0, iid, &out));
            Note("face", Ptr(out));
            Note("counts", {BrowserSlot<uint32_t>(1), WindowSlot<uint32_t>(1), WindowSlot<uint32_t>(2), BrowserSlot<uint32_t>(2)});
            Note("window", Ptr(BrowserSlot<void *>(3)));
            gBrowser->mRefCount = 1;
        });
        if (!same) return;
    }
}

DIFF_TEST(GZWinFileBrowser_Teardown, 0x968424)
{
    Services services;
    for (uint32_t seed = 0; seed < 200; ++seed) {
        const bool same = RunCase(ctx, "Teardown", seed, [&](std::mt19937 &) {
            NoteBool(WindowSlot<uint32_t>(5));
            if (seed % 2) NoteBool(WindowSlot<uint32_t>(5));
        });
        if (!same) return;
    }
}

DIFF_TEST(GZWinFileBrowser_Activate, 0x966924)
{
    Services services;
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        RandomAnswers(seed);
        gAnswers.controls = true; // 0x966bf8
        const bool same = SameSides(ctx, "Activate", seed, [&](bool orig, std::mt19937 &rng) {
            Browser &b = *MakeBrowser(ctx, orig);
            PlaceBrowser(b);
            if (seed % 5 == 4) b.mFont = Font(rng() % 4);
            if (seed % 3 == 1) b.mDirectory.mString = Any(kPaths, rng);
            if (seed % 4 == 3) {
                const cRZString pattern("*.package"), name("Packages");
                BrowserSlot<uint32_t>(22, static_cast<const cIGZString *>(&pattern), Image(3), 5u, 0u);
                BrowserSlot<uint32_t>(23, static_cast<const cIGZString *>(&name), 0u);
            }
            if (seed % 7 == 6) b.mBrowserFlags = rng() & 0xf; // by its slot the lists would be filled at once (0x967dea)
            NoteBool(WindowSlot<uint32_t>(4));
            DumpBrowser(b, orig);
            if (seed % 6 == 0) NoteBool(WindowSlot<uint32_t>(4)); // again: only the frame hears of it
            DumpBrowser(b, orig);
            DropFakeChildren();
            Note("released", BrowserSlot<uint32_t>(2));
        });
        if (!same) return;
    }
}

// ---- the slots ----

DIFF_TEST(GZWinFileBrowser_Slots, 0x967d69)
{
    Services services;
    for (const NamedSlot &slot : kBrowserSlots) {
        const uint32_t seeds = slot.slot >= 111 || slot.slot == 34 || slot.slot == 28 || slot.slot == 11 ? 700 : 120;
        for (uint32_t seed = 0; seed < seeds; ++seed) {
            const bool same = RunCase(ctx, slot.name, seed, [&](std::mt19937 &rng) { CallBrowserSlot(slot.slot, rng); });
            if (!same) return;
        }
    }
}

DIFF_TEST(GZWinFileBrowser_Messages, 0x96529c)
{
    Services services;
    for (uint32_t seed = 0; seed < 6000; ++seed)
        if (!RunCase(ctx, "DoMessage", seed, [&](std::mt19937 &rng) { SendMessage(rng); })) return;
}

DIFF_TEST(GZWinFileBrowser_Window, 0x96766d)
{
    Services services;
    for (uint32_t seed = 0; seed < 400; ++seed) {
        const bool same = RunCase(ctx, "SetArea and Draw", seed, [&](std::mt19937 &rng) {
            if (seed % 2) {
                NoteBool(WindowSlot<uint32_t>(101));
            } else {
                const int32_t left = Small(rng, -20, 200), top = Small(rng, -20, 200);
                WindowSlot<void>(64, left, top, left + Small(rng, 0, 500), top + Small(rng, 0, 400));
            }
        });
        if (!same) return;
    }
}

// Several calls after one another, as a dialog makes them.
DIFF_TEST(GZWinFileBrowser_Sequences, 0x969376)
{
    Services services;
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        const bool same = RunCase(ctx, "sequence", seed, [&](std::mt19937 &rng) {
            for (int step = 0; step < 6; ++step) {
                const NamedSlot &slot = kBrowserSlots[rng() % std::size(kBrowserSlots)];
                const bool grids = slot.slot == 11 || slot.slot == 10; // see the preconditions; and one window is a child once
                if (rng() % 4 == 0) SendMessage(rng);
                else if (!grids) CallBrowserSlot(slot.slot, rng);
                if (!gBrowser->mFileGrid) gBrowser->mFileGrid = Face<cIGZWinGrid>(Browser::kFileListPart);
                if (gBrowser->mRowHeight == 0) gBrowser->mRowHeight = 1;
            }
        });
        if (!same) return;
    }
}

// Every name for a new folder up to the last one is taken: the last is made all the same.
DIFF_TEST(GZWinFileBrowser_LastNewFolder, 0x96508c)
{
    Services services;
    RunCase(ctx, "last new folder", 0, [&](std::mt19937 &) {
        const std::string folder = "c:\\new folder";
        gDirectories["c:\\"] = gDirectories[folder + '\\'] = {{".", true}};
        for (int number = 2; number < 300; ++number)
            gDirectories[folder + " (" + std::to_string(number) + ")\\"] = {{".", true}};
        gBrowser->mDirectory.mString = "c:\\";
        gBrowser->mNewFolderName.mString = "New Folder";
        if (!gBrowser->mFileGrid) gBrowser->mFileGrid = Face<cIGZWinGrid>(Browser::kFileListPart);
        if (gBrowser->mRowHeight == 0) gBrowser->mRowHeight = 1;
        NoteBool(BrowserSlot<uint32_t>(34));
    });
}

// ---- the parts, real ones ----

template <class Control> void NoteOwnPart(Control *control)
{
    if (!control || std::ranges::any_of(drawfx::gFakes, [&](const Fake *fake) { return P(fake) == P(control); })) return;
    const cGZWin &window = *reinterpret_cast<const cGZWin *>(control->GetWindow());
    Note("part", {window.mID, window.mFlags, window.mRefCount, window.mBackgroundColor,
                  vtpair::ToGame(*reinterpret_cast<const uint32_t *>(&window))});
    if constexpr (std::is_same_v<Control, cIGZWinGrid>) Note("grid", static_cast<const cGZWinGrid &>(window).mGridFlags);
    NoteArea("part area", window.mArea);
    NoteText("part caption", window.mCaption.mString);
}

// The registry makes none of the controls, so each is a real one of the side's.
DIFF_TEST(GZWinFileBrowser_OwnParts, 0x9626fc)
{
    Services services;
    for (uint32_t seed = 0; seed < 64; ++seed) {
        RandomAnswers(seed);
        gAnswers.missingClasses = 0xffffffff;
        gAnswers.controls = true; // cGZWinCombo's constructor asks it unchecked (0x956697)
        // A real line for text (the combo has one too) is not taken in as a child: its Activate wants more than this world has.
        if (const uint32_t part = seed % Browser::kPartCount; part == Browser::kNamePart || part == Browser::kFilterPart)
            gAnswers.registered = false;
        const bool same = SameSides(ctx, "own parts", seed, [&](bool orig, std::mt19937 &rng) {
            Browser &b = *MakeBrowser(ctx, orig);
            PlaceBrowser(b);
            for (bool &shown : b.mPartShown) shown = false;
            const uint32_t part = seed % Browser::kPartCount;
            b.mPartShown[part] = true;
            b.mFont = Font(rng() % 4);
            if (part == Browser::kDriveListPart) {
                b.mDriveGrid = Face<cIGZWinGrid>(Browser::kDrivePart);
                NoteBool(BrowserSlot<uint32_t>(119));
            }
            NoteBool(BrowserSlot<uint32_t>(112));
            Note("children", uint32_t(b.mChildren->windows.size()));
            NoteOwnPart(b.mDriveGrid);
            NoteOwnPart(b.mDriveArrowButton);
            NoteOwnPart(b.mFileGrid);
            NoteOwnPart(b.mUpFolderButton);
            NoteOwnPart(b.mNewFolderButton);
            NoteOwnPart(b.mNameEdit);
            NoteOwnPart(b.mFilterCombo);
            NoteOwnPart(b.mOkButton);
            NoteOwnPart(b.mCancelButton);
            NoteOwnPart(b.mDriveListGrid);
            NoteOwnPart(b.mLookInLabel);
            NoteOwnPart(b.mNameLabel);
            NoteOwnPart(b.mFilterLabel);
            Note("released", BrowserSlot<uint32_t>(2));
        });
        if (!same) return;
    }
}

// ---- the order of the files ----

DIFF_TEST(GZWinFileBrowser_CompareFiles, 0x9658d0)
{
    Services services;
    using Fn = winfilebrowser::FileOrder::Compare;
    static const char *const kSorted[] = {"a", "A", "b.txt", "B.TXT", "a.txt", "c.pkg", "a.pkg", "", "c.txt", ".x"};
    static constexpr uint32_t kTypes[] = {FileEntry::kUpFolder, FileEntry::kFolder, FileEntry::kFile, FileEntry::kOtherFile, 0, 0xf2, 3};
    FileEntry a, b;
    for (const uint32_t typeA : kTypes) {
        for (const uint32_t typeB : kTypes) {
            for (const char *nameA : kSorted) {
                for (const char *nameB : kSorted) {
                    a.mType = typeA;
                    b.mType = typeB;
                    a.mName.mString = nameA;
                    b.mName.mString = nameB;
                    for (uint32_t rule = 0; rule < 5 * 5 * 5; ++rule) {
                        const uint32_t files = rule % 5, second = rule / 5 % 5, folders = rule / 25;
                        const bool orig = ctx.Original<Fn>(0x9658d0)(&a, &b, files, second, folders);
                        const bool ours = winfilebrowser::CompareFiles(&a, &b, files, second, folders);
                        ++ctx.cases;
                        if (orig != ours)
                            return ctx.Fail("%x \"%s\", %x \"%s\" by %u, %u, %u: orig %d ours %d", typeA, nameA, typeB, nameB, files,
                                            second, folders, orig, ours);
                    }
                }
            }
        }
    }
}

// ---- ours alone ----

DIFF_TEST(GZWinFileBrowser_NoSuchRow, 0x96649f)
{
    Services services;
    RandomAnswers(1);
    for (const int32_t row : {-1, 2, 3, 0x7fffffff}) {
        std::mt19937 rng(1);
        drawfx::Side([&] { BuildWorld(rng); }, [&] {
            Browser &b = *MakeBrowser(ctx, false);
            PlaceBrowser(b);
            for (int i = 0; i < 2; ++i) b.mFiles.push_back(RandomFile(rng));
            b.mFiles.push_back(nullptr); // row 2 has no entry
            // Right behind the list lies a file that a reader past its end would take for one of it.
            const std::unique_ptr<FileEntry> behind(RandomFile(rng));
            behind->mType = FileEntry::kFile;
            b.mFiles.push_back(behind.get());
            b.mFiles.pop_back();
            b.mFileRow = 1;
            ++ctx.cases;
            if (b.SelectFileRow(row) || b.OpenFileRow(row) || b.mFileRow != 1) ctx.Fail("row %d is taken", row);
            b.Release();
        });
    }
}

DIFF_TEST(GZWinFileBrowser_ShortDrive, 0x966c8a)
{
    Services services;
    gAnswers = {};
    std::mt19937 rng(5);
    drawfx::Side([&] { BuildWorld(rng); }, [&] {
        gDriveStrings.assign("c:\\\0x\0d:\0", 10);
        Browser &b = *MakeBrowser(ctx, false);
        PlaceBrowser(b);
        b.FillDrives();
        std::string names;
        for (const DriveEntry *drive : b.mDrives) names += drive->mName.mString + ' ';
        ++ctx.cases;
        if (names != "c: d: ") ctx.Fail("the drives are \"%s\"", names.c_str());
        b.Release();
    });
}

DIFF_TEST(GZWinFileBrowser_NoControlManager, 0x966924)
{
    Services services;
    gAnswers = {};
    gAnswers.controls = false;
    std::mt19937 rng(4);
    drawfx::Side([&] { BuildWorld(rng); }, [&] {
        Browser &b = *MakeBrowser(ctx, false);
        PlaceBrowser(b);
        ++ctx.cases;
        if (!static_cast<cGZWin &>(b).Activate()) ctx.Fail("not activated");
        for (const unsigned button : {winfilebrowser::kUpFolderButton, winfilebrowser::kNewFolderButton})
            if (!b.mButtonImages[button]) ctx.Fail("button %u has no image", button);
        DropFakeChildren();
        static_cast<cIGZWinFileBrowser &>(b).Release();
    });
}

DIFF_TEST(GZWinFileBrowser_NoNameLine, 0x967933)
{
    Services services;
    gAnswers = {};
    std::mt19937 rng(2);
    drawfx::Side([&] { BuildWorld(rng); }, [&] {
        Browser &b = *MakeBrowser(ctx, false);
        PlaceBrowser(b);
        b.mTypesFilter = true;
        b.mFilterGroups.resize(2);
        ++ctx.cases;
        if (!b.SetFilterGroup(1) || b.mFilterGroup != 1 || !b.mFilesDirty) ctx.Fail("the group is not taken");
        b.Release();
    });
}

DIFF_TEST(GZWinFileBrowser_NewFolderPercent, 0x96508c)
{
    Services services;
    gAnswers = {};
    std::mt19937 rng(3);
    drawfx::Side([&] { BuildWorld(rng); }, [&] {
        gDirectories["c:\\"] = {{".", true}};
        gDirectories["c:\\100%s\\"] = {{".", true}};
        Browser &b = *MakeBrowser(ctx, false);
        PlaceBrowser(b);
        b.mDriveGrid = Face<cIGZWinGrid>(Browser::kDrivePart);
        b.mFileGrid = Face<cIGZWinGrid>(Browser::kFileListPart);
        b.mDirectory.mString = "c:\\";
        b.mNewFolderName.mString = "100%s";
        ++ctx.cases;
        if (!b.CreateNewFolder() || !gDirectories.contains("c:\\100%s (2)\\")) ctx.Fail("no folder \"100%%s (2)\"");
        b.Release();
    });
}
