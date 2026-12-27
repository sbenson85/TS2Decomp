#pragma once
// The world cGZWinFileBrowser's own tests run in (tests/gz_win_file_browser_class.cpp): the controls it is made of, the
// services it asks and a file system, all of them fakes that log, and a browser with random contents.
// fakes: cIGZWinGrid, cIGZWinBtn, cIGZWinText, cIGZWinTextEdit, cIGZWinCombo, cIGZWinCtrlMgr, cIGZFont, cIGZCOM, cIGZWinGen
#define NOMINMAX
#include "gz_win_file_browser_fx.h"
#include "impfx.h"

#include "app/AppServices2.h"
#include "app/ReportBlockers.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cGZWinFileBrowser.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFont.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "gz/cRZCursor.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "rz/DirectoryScan.h"
#include "rz/cRZCallbackTimer.h"
#include "rz/cRZCriticalSection.h"
#include "rz/MiscHelpersB.h"
#include "rz/PathFileOps.h"
#include "rz/StaticGetters.h"
#include "ui/cIGZWinCombo.h"
#include "ui/cIGZWinGen.h"
#include "ui/cIGZWinTextEdit.h"
#include "vt_pairs.h"
#include "winfx.h"

#include <algorithm>
#include <iterator>
#include <map>
#include <set>

namespace filebrowserworld {

using namespace filebrowserfx;
using Browser = cGZWinFileBrowser;
using winfilebrowser::DriveEntry;
using winfilebrowser::FileEntry;
using winfilebrowser::FilterEntry;
using winfilebrowser::SelectionInfo;

// ---- the interfaces ----

inline constexpr auto kGridSlots = Table<148>({
    {5, Of(0, "GetWindow", "")},
    {6, Of(0, "LayOutNow", "")},
    {10, Of(1, "SetFlags", "u")},
    {12, Of(1, "ClearFlags", "u")},
    {15, Of(1, "SetFontObject", "a")},
    {20, Of(2, "SetColor", "uu")},
    {28, Of(4, "SetMargins", "uuuu")},
    {31, Of(2, "SetOuterFrame", "bu")},
    {36, Of(3, "SetUpList", "uub")},
    {42, Of(1, "SetTopRow", "u")},
    {48, Of(2, "GetFirstSelectedCell", "W0W0")},
    {49, Of(2, "SelectCell", "uu")},
    {50, Of(3, "SetCellSelected", "uub")},
    {52, Of(0, "ClearSelection", "")},
    {56, Of(1, "GetCellBounds", "W0")},
    {62, Of(1, "SetFillColor", "u")},
    {64, Of(2, "SetLineColors", "uu")},
    {71, Of(3, "SetColumnWidth", "uuu")},
    {73, Of(3, "SetRowHeight", "uuu")},
    {91, Of(3, "SetCellStyle", "uua")},
    {104, Of(0, "ClearAllCells", "")},
    {110, Of(2, "IsCellVisible", "uu")},
    {114, Of(2, "SetFirstVisibleCell", "uu")},
    {117, Of(3, "GetCellText", "uuS")},
    {118, Of(6, "SetCellText", "uusuub")},
    {120, Of(4, "SetCellImage", "uuau")},
    {145, Of(0, "EnableDragSelect", "")},
});
inline constexpr Iface kGrid{"cIGZWinGrid", 148, kGridSlots.data(), false, kTestTable};
inline constexpr auto kButtonSlots = Table<18>({
    {3, Of(0, "GetWindow", "")},
    {5, Of(2, "SetStyle", "ub")},
    {12, Of(3, "SetImage", "uar")},
    {17, Of(1, "SetImageResource", "a")},
});
inline constexpr Iface kButton{"cIGZWinBtn", 18, kButtonSlots.data(), false, kTestTable};
inline constexpr auto kTextSlots =
    Table<16>({{3, Of(0, "GetWindow", "")}, {7, Of(2, "SetStyle", "ub")}, {10, Of(1, "SetTextColor", "u")}});
inline constexpr Iface kText{"cIGZWinText", 16, kTextSlots.data(), false, kTestTable};
inline constexpr auto kEditSlots = Table<83>({
    {5, Of(0, "GetWindow", "")},
    {9, Of(1, "SetFontObject", "a")},
    {12, Of(2, "SetColor", "uu")},
    {47, Of(1, "GetText", "S")},
    {48, Of(0, "GetInitialValue", "")},
    {50, Of(2, "SetText", "Sb")},
    {51, Of(3, "SetTextRaw", "sub")},
    {82, Of(1, "SetFlagBits", "u")},
});
inline constexpr Iface kEdit{"cIGZWinTextEdit", 83, kEditSlots.data(), false, kTestTable};
inline constexpr auto kComboSlots = Table<46>({
    {3, Of(0, "GetWindow", "")},
    {11, Of(1, "SetFontObject", "a")},
    {18, Of(1, "SetEditable", "b")},
    {23, Of(3, "AddElement", "Suu")},
    {24, Of(2, "SetInitialSelection", "ub")},
    {26, Of(0, "GetInitialSelection", "")},
    {41, Of(2, "SetColor", "uu")},
    {45, Of(1, "SetHighlightColor", "u")},
});
inline constexpr Iface kCombo{"cIGZWinCombo", 46, kComboSlots.data(), false, kTestTable};
inline constexpr auto kRegistrySlots = Table<4>({{3, Of(3, "GetClassObject", "uuW0")}});
inline constexpr Iface kRegistry{"cIGZCOM", 4, kRegistrySlots.data(), false, kTestTable};
inline constexpr auto kControlsSlots = Table<36>({
    {5, Of(1, "GetFont", "u")},
    {7, Of(1, "GetImage", "u")},
    {17, Of(5, "CreateScrollbar", "uuuuu")}, // for a real grid: there is none
    {29, Of(1, "GetSoundAlias", "u")},
    {32, Of(1, "GetColor", "u")},
    {35, Of(1, "GetText", "u")},
});
inline constexpr Iface kControls{"cIGZWinCtrlMgr", 36, kControlsSlots.data(), false, kTestTable};
// Of an interface of tests/fx_slots.h, with some slots more exact.
template <const Iface &I, size_t M> constexpr std::array<Slot, I.count> With(const Named (&named)[M])
{
    std::array<Slot, I.count> slots{};
    std::copy_n(I.slots, I.count, slots.begin());
    for (const Named &n : named) slots[n.slot] = n.is;
    return slots;
}
inline constexpr auto kFontSlots = With<fx_slots::cIGZFont>(
    {{37, Of(2, "GetLineHeight", "uu")}, {42, Of(4, "FitChars", "suua")}, {48, Of(3, "GetExtent", "suW0")}});
inline constexpr Iface kFont{"cIGZFont", fx_slots::cIGZFont.count, kFontSlots.data(), false, kTestTable};
inline constexpr auto kManagerSlots = With<fx_slots::cIGZWinMgr>({{7, Of(3, "SendInputEvent", "uau")}});
inline constexpr Iface kManager{"cIGZWinMgr", fx_slots::cIGZWinMgr.count, kManagerSlots.data(), false, kTestTable};
inline constexpr auto kCursorsSlots = Table<10>({{9, Of(2, "GetCursor", "uu")}});
inline constexpr Iface kCursors{"cIGZCursorManager", 10, kCursorsSlots.data(), false, kTestTable};
inline constexpr auto kFrameSlots = Table<7>({{6, Of(2, "SetGenFlag", "ub")}});
inline constexpr Iface kFrame{"cIGZWinGen", 7, kFrameSlots.data(), false, kTestTable};
inline constexpr auto kAsBufferSlots = Table<10>({{4, Of(0, "GetContext", "")}});
inline constexpr Iface kAsBuffer{"cIGZDrawContextAsBuffer", 10, kAsBufferSlots.data(), false, kTestTable};

// The windows: cIGZWin with what the arguments of SetParent, SetAreaRect and SetNativeBackgroundColor are.
inline constexpr auto kPartWindowSlots = With<fx_slots::cIGZWin>(
    {{12, Of(1, "SetParent", "a")}, {63, Of(1, "SetAreaRect", "r")}, {119, Of(1, "SetNativeBackgroundColor", "u")}});
inline constexpr Iface kPartWindow{"cIGZWin", fx_slots::cIGZWin.count, kPartWindowSlots.data(), false, kTestTable};

// ---- the fakes ----

inline constexpr uint32_t kBlockTag = 0x0b000000;
inline constexpr unsigned kPartControls = Browser::kPartCount, kMadeControls = 20;
inline constexpr unsigned kImages = 10, kMadeBuffers = 32;

struct Control {
    Fake face;
    winfx::Win window;
};
inline Control gParts[kPartControls]; // the browser's from the start, by Browser::Part
inline Control gMade[kMadeControls];  // what the registry makes
inline winfx::Win gParent, gOwner;    // the parent window; the one that hears of the browser (the user data)
inline Fake gFrame, gManager, gCursors, gControls, gRegistry, gGraphics, gDraw, gScreenFace, gFonts[4];
inline BufferFake gImages[kImages], gBuffers[kMadeBuffers], gScreen;

// What the world answers; set before a side is built, the same for both.
struct Answers {
    uint32_t salt = 0;
    bool controls = true;        // there is a control manager
    bool registered = true;      // the window manager knows the windows that messages go to
    uint32_t missingImages = 0;  // by the low bits of the image's id: the control manager has none
    uint32_t missingFonts = 0;   // likewise
    uint32_t missingClasses = 0; // by the control's number: the registry does not make it
    bool buffers = true;         // the registry makes buffers, else the graphics system does
    bool parent = true, frame = true;
    std::string typed;           // in the name line
    uint32_t selection = 0;      // of the line with the filters
    int32_t selectedRow = 0;     // of the list of drives
    bool createFails = false, removeFails = false;
};
inline Answers gAnswers;
inline unsigned gMadeCount, gBufferCount;

inline uint32_t Hash(uint32_t a, uint32_t b = 0)
{
    return (((a + 1) * 2654435761u) ^ gAnswers.salt) * 2246822519u + b * 3266489917u;
}

inline void NoteText(const char *label, const std::string &text)
{
    difftest::NotCounted bookkeeping;
    drawfx::Call call;
    call.note = label;
    call.words.push_back(uint32_t(text.size()));
    for (size_t at = 0; at < text.size(); at += 4) {
        uint32_t word = 0;
        std::memcpy(&word, text.data() + at, std::min<size_t>(4, text.size() - at));
        call.words.push_back(word);
    }
    drawfx::gLog.push_back(std::move(call));
}

enum class Kind { Grid, Button, Text, Edit, Combo };
inline Kind KindOf(uint32_t part)
{
    switch (part) {
    case Browser::kDrivePart:
    case Browser::kDriveListPart:
    case Browser::kFileListPart: return Kind::Grid;
    case Browser::kNamePart: return Kind::Edit;
    case Browser::kFilterPart: return Kind::Combo;
    case Browser::kLookInPart:
    case Browser::kNameLabelPart:
    case Browser::kFilterLabelPart: return Kind::Text;
    default: return Kind::Button;
    }
}

inline Browser *gBrowser; // the side's

template <class R, class... Args> R CallAt(void *face, unsigned slot, Args... args)
{
    return reinterpret_cast<R(__thiscall *)(void *, Args...)>((*static_cast<void ***>(face))[slot])(face, args...);
}

inline void ResetControl(Control &control, Kind kind, uint32_t id, uint32_t windowId)
{
    Fake &face = control.face;
    winfx::Win &window = control.window;
    window.Reset(id + 0x100, windowId);
    window.f.iface = &kPartWindow;
    for (const unsigned slot : {4u, 7u, 8u, 12u}) window.f.Returns(slot, 1u);
    for (int32_t i = 0; i < 4; ++i) window.area[i] = 10 + i * int32_t(40 + Hash(id, i) % 90);
    const uint32_t itself = P(&window.f);
    switch (kind) {
    case Kind::Grid:
        face.Reset<kGrid>(id);
        face.Returns(5, itself);
        for (const unsigned slot : {6u, 20u, 28u, 36u, 42u, 49u, 50u, 52u, 62u, 64u, 71u, 73u, 91u, 104u, 114u, 118u, 120u, 145u})
            face.Returns(slot, Bool(true));
        face.On(48, [](Fake &, const uint32_t *a) {
            *At<int32_t>(a[0]) = 1;
            *At<int32_t>(a[1]) = gAnswers.selectedRow;
            return Bool(true);
        });
        face.On(56, [](Fake &, const uint32_t *a) {
            *At<cGZRect>(a[0]) = {0, 0, 3, int32_t(gBrowser->mFiles.size()) - 1};
            return Bool(true);
        });
        face.On(110, [](Fake &f, const uint32_t *a) { return Bool(Hash(a[0] + f.id, a[1]) >> 9 & 1); });
        face.On(117, [](Fake &, const uint32_t *a) {
            if (a[1] >= gBrowser->mFiles.size()) return Bool(false);
            At<cRZString>(a[2])->mString = gBrowser->mFiles[a[1]]->mName.mString;
            return Bool(true);
        });
        break;
    case Kind::Button:
        face.Reset<kButton>(id);
        face.Returns(3, itself);
        break;
    case Kind::Text:
        face.Reset<kText>(id);
        face.Returns(3, itself);
        break;
    case Kind::Edit:
        face.Reset<kEdit>(id);
        face.Returns(5, itself);
        face.Returns(48, gAnswers.typed.c_str());
        face.On(47, [](Fake &, const uint32_t *a) {
            At<cRZString>(a[0])->mString = gAnswers.typed;
            return 0u;
        });
        break;
    case Kind::Combo:
        face.Reset<kCombo>(id);
        face.Returns(3, itself);
        face.Returns(26, gAnswers.selection);
        break;
    }
}

inline uint32_t MakeObject(Fake &, const uint32_t *a)
{
    void **const out = At<void *>(a[2]);
    if (a[0] == Browser::kBufferClass) {
        if (!gAnswers.buffers || gBufferCount == kMadeBuffers) return Bool(false);
        *out = &gBuffers[gBufferCount++].fake;
        return Bool(true);
    }
    Kind kind;
    switch (a[0]) {
    case 0xdaa6b9bf: kind = Kind::Grid; break;
    case 0x22ecfc47: kind = Kind::Button; break;
    case 0x592: kind = Kind::Text; break;
    case cIGZWinTextEdit::kClassID: kind = Kind::Edit; break;
    case cIGZWinCombo::kClassID: kind = Kind::Combo; break;
    default: return Bool(false);
    }
    const unsigned number = gMadeCount++;
    if (number >= kMadeControls || gAnswers.missingClasses >> number & 1) return Bool(false);
    ResetControl(gMade[number], kind, 0x500 + number, 0);
    *out = &gMade[number].face;
    return Bool(true);
}

// The window manager's DestroyWindow: the parent lets go of the window, as the real one has it. A window that it does not know
// it leaves alone; here it is taken from the browser's list all the same, for the browser destroys its children until it has none.
inline uint32_t DestroyWindow(Fake &, const uint32_t *a)
{
    auto *const window = At<ifaces::cIGZWin>(a[0]);
    auto &children = gBrowser->mChildren->windows;
    if (!gAnswers.registered) {
        children.remove(window);
        return Bool(false);
    }
    if (std::ranges::find(children, window) != children.end())
        return CallAt<uint32_t>(static_cast<cGZWin *>(gBrowser), 22, window); // RemoveAndDestroyChild
    const bool isFake = std::ranges::any_of(drawfx::gFakes, [&](const Fake *fake) { return P(fake) == a[0]; });
    ifaces::cIGZWin *const parent = isFake ? nullptr : static_cast<ifaces::cIGZWin *>(window->GetParent()); // a control has some too
    return Bool(parent && parent->RemoveAndDestroyChild(window));
}

// What the owner hears.
inline uint32_t HearMessage(Fake &, const uint32_t *a)
{
    const auto &message = *At<WindowMessage>(a[0]);
    Note("heard", {message.id, uint32_t(message.param1)});
    if (message.id == Browser::kNotifyRefresh) {
        NoteText("heard directory", static_cast<const cRZString *>(message.object2)->mString);
    } else if (message.id == Browser::kNotifySelected || message.id == Browser::kNotifyOpened) {
        const auto &info = *static_cast<const SelectionInfo *>(message.object2);
        Note("heard kind", {info.mKind, info.mNumber});
        NoteText("heard path", info.mPath->mString);
        NoteText("heard folder", info.mDirectory->mString);
        NoteText("heard name", info.mName->mString);
    } else {
        Note("heard command", uint32_t(message.param2));
    }
    return 1;
}

// ---- the file system ----

using Listing = std::vector<std::pair<std::string, bool>>; // the names, and whether each is a folder
inline std::map<std::string, Listing> gDirectories;        // by their lower case path with its slash
struct OpenSearch {
    const Listing *listing;
    size_t next;
};
inline std::vector<OpenSearch> gSearches;

inline std::string Lower(std::string text)
{
    for (char &c : text) c = c >= 'A' && c <= 'Z' ? char(c + 32) : c;
    return text;
}

inline bool __cdecl SearchNext(as2::FindNode *node)
{
    difftest::NotCounted bookkeeping;
    OpenSearch &search = gSearches[P(node->mHandle) - 1];
    if (search.next == search.listing->size()) return false;
    const auto &[name, folder] = (*search.listing)[search.next++];
    node->mName.mString = name;
    node->mIsDirectory = folder;
    return true;
}
inline as2::FindNode *__cdecl SearchFirst(cRZString *pattern)
{
    const std::string &text = pattern->mString;
    NoteText("search", text);
    difftest::NotCounted bookkeeping;
    const size_t slash = text.find_last_of("\\/");
    const auto found = gDirectories.find(Lower(text.substr(0, slash + 1)));
    if (found == gDirectories.end() || found->second.empty()) return nullptr;
    gSearches.push_back({&found->second, 0});
    auto *const node = new as2::FindNode;
    node->mHandle = At<void>(uint32_t(gSearches.size()));
    SearchNext(node);
    return node;
}
inline void __cdecl SearchClose(as2::FindNode *node)
{
    difftest::NotCounted bookkeeping;
    delete node;
}
inline uint32_t __cdecl CreateFolders(cRZString *path)
{
    NoteText("create", path->mString);
    if (gAnswers.createFails) return Bool(false);
    difftest::NotCounted bookkeeping;
    gDirectories.try_emplace(Lower(path->mString), Listing{{".", true}, {"..", true}});
    const std::string whole = path->mString.substr(0, path->mString.size() - 1);
    const size_t slash = whole.find_last_of('\\');
    const auto in = gDirectories.find(Lower(whole.substr(0, slash + 1)));
    if (slash != std::string::npos && in != gDirectories.end()) in->second.push_back({whole.substr(slash + 1), true});
    return Bool(true);
}
inline bool __cdecl RemoveFolders(const cRZString *path, bool recursive)
{
    NoteText("remove", path->mString);
    Note("recursive", recursive);
    if (gAnswers.removeFails) return false;
    difftest::NotCounted bookkeeping;
    gDirectories.erase(Lower(path->mString));
    return true;
}

inline std::string gDriveStrings; // with the zero that ends each
inline DWORD WINAPI DriveStrings(DWORD size, char *out)
{
    if (out) std::memcpy(out, gDriveStrings.c_str(), std::min<size_t>(size, gDriveStrings.size() + 1));
    return DWORD(gDriveStrings.size() + (out ? 0 : 1));
}
inline UINT WINAPI DriveTypeByLetter(const char *root)
{
    switch (root[0]) {
    case 'a': return DRIVE_REMOVABLE;
    case 'c':
    case 'e': return DRIVE_FIXED;
    case 'd': return DRIVE_CDROM;
    case 'n': return DRIVE_REMOTE;
    case 'r': return DRIVE_RAMDISK;
    default: return DRIVE_UNKNOWN;
    }
}

// ---- the services ----

inline void *__cdecl GameNew(size_t n) { return std::memset(::operator new(n), 0xcd, n); }
inline void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }
inline void __cdecl GameFree(void *p) { ::operator delete(p); }
inline cIGZCOM *__cdecl Registry() { return reinterpret_cast<cIGZCOM *>(&gRegistry); }
inline void *__cdecl ControlManager() { return gAnswers.controls ? &gControls : nullptr; }
inline void *__fastcall GiveGraphics(void **ref)
{
    *ref = &gGraphics;
    return ref;
}
inline ScopedRef *__cdecl GiveGraphicsToOurs(ScopedRef *ref)
{
    ref->mObject = &gGraphics;
    return ref;
}

// The set of the timers there are, and its lock, which an initialiser the mapped image never ran makes: the buttons have timers.
struct LiveTimers {
    alignas(4) uint8_t saved[0x14];
    using Set = std::set<const cRZCallbackTimer *>;
    LiveTimers()
    {
        std::memcpy(saved, GameAddress<uint8_t>(cRZCallbackTimer::kLiveSetRva), sizeof saved);
        new (GameAddress<void>(cRZCallbackTimer::kLiveSetRva)) Set;
        GameAddress<cRZCriticalSection>(cRZCallbackTimer::kLiveLockRva)->Construct();
    }
    ~LiveTimers()
    {
        GameAddress<cRZCriticalSection>(cRZCallbackTimer::kLiveLockRva)->Destruct();
        std::destroy_at(GameAddress<Set>(cRZCallbackTimer::kLiveSetRva));
        std::memcpy(GameAddress<uint8_t>(cRZCallbackTimer::kLiveSetRva), saved, sizeof saved);
    }
};

struct Services {
    LiveTimers timers;
    shape::CodePatch news{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch deletes{0x824624, shape::CodeOf(&GameDelete)};
    shape::CodePatch frees{0x82540f, shape::CodeOf(&GameFree)};
    shape::CodePatch graphics{0x7ae7f4, shape::CodeOf(&GiveGraphics)};
    shape::CodePatch oursGraphics{shape::CodeOf(&AcquireGraphicSystem), shape::CodeOf(&GiveGraphicsToOurs)};
    shape::StandIn registry{0x1ae18d, &GZCOM, &Registry};
    shape::StandIn controls{0x9c5baa, &GetCachedServiceObjectB, &ControlManager};
    shape::StandIn first{0x1c54dd, &as2::FindFirst, &SearchFirst};
    shape::StandIn next{0x1c5678, &dscan::FindNext, &SearchNext};
    shape::StandIn close{0x1c54b2, &as2::CloseFind, &SearchClose};
    shape::StandIn create{0x1c4caf, &appbase::CreateDirectories, &CreateFolders};
    shape::StandIn remove{0x1c5fa0, &RemoveDirectoryPath, &RemoveFolders};
    drawfx::Cells cells;
    Services()
    {
        cells.Set(0x10c9378, 0u); // no framework: the cached services answer
        cells.Set(0x10f51ac, static_cast<const void *>(&gManager));
        cells.Set(0x10f51a4, static_cast<const void *>(&gGraphics));
        cells.Set(0xd9a248, reinterpret_cast<const void *>(&DriveStrings));      // GetLogicalDriveStringsA
        cells.Set(0xd9a23c, reinterpret_cast<const void *>(&DriveTypeByLetter)); // GetDriveTypeA
        // cRZFileName completes a relative path, as ours does through the CRT.
        cells.Set(impfx::FindImport("GetCurrentDirectoryW"), reinterpret_cast<const void *>(&::GetCurrentDirectoryW));
        cells.Set(impfx::FindImport("GetDriveTypeW"), reinterpret_cast<const void *>(&::GetDriveTypeW));
        cells.Set(impfx::FindImport("GetFullPathNameW"), reinterpret_cast<const void *>(&::GetFullPathNameW));
    }
};

inline const char *const kFolders[] = {"c:\\", "c:\\Docs\\", "c:\\Docs\\Inner Folder\\", "d:\\", "c:\\New Folder\\", "a:\\"};
inline const char *const kFileNames[] = {"b.package", "A.Package", "readme.txt", "README", "noext.", ".hidden", "Zoo.TXT",
                                         "a file with quite a long name.package", "inner", "x.y.z", "two.p", "Two.P"};
inline const char *const kPaths[] = {"c:\\", "c:\\Docs\\", "c:\\Docs\\Inner Folder\\", "C:\\docs", "d:\\", "c:\\nowhere\\", "",
                                     "c:\\New Folder\\", "x", "\\\\host\\share\\", "c:\\Docs\\Inner Folder", "z:\\Docs\\",
                                     "c:\\Docs\\Inner Folder\\deeper\\and deeper\\"};
inline const char *const kPatterns[] = {"*", "*.package", "*.txt", "*.P*", "a*", "nothing", ""};
template <size_t N> const char *Any(const char *const (&texts)[N], std::mt19937 &rng) { return texts[rng() % N]; }

inline void BuildFiles(std::mt19937 &rng)
{
    gSearches.clear();
    gDirectories.clear();
    for (const char *path : kFolders) {
        if (rng() % 6 == 0) continue;
        Listing &listing = gDirectories[Lower(path)];
        if (rng() % 3) listing = {{".", true}, {"..", true}};
        for (const char *name : kFileNames)
            if (rng() % 3 == 0) listing.push_back({name, rng() % 4 == 0});
        std::shuffle(listing.begin(), listing.end(), rng);
    }
    if (const auto root = gDirectories.find("c:\\"); root != gDirectories.end()) root->second.push_back({"Docs", true});
    if (const auto docs = gDirectories.find("c:\\docs\\"); docs != gDirectories.end())
        docs->second.push_back({"Inner Folder", true});
    gDriveStrings.clear();
    for (const char *drive : {"a:\\", "c:\\", "d:\\", "e:\\", "n:\\", "q:\\", "r:\\"})
        if (rng() % 4) gDriveStrings.append(drive, 4);
}

inline void BuildWorld(std::mt19937 &rng)
{
    gAnswers.salt = rng();
    gMadeCount = gBufferCount = 0;
    for (unsigned i = 0; i < kImages; ++i) gImages[i].Reset(0x100 + i, i ? 72 + int32_t(i) : 126, 17);
    for (unsigned i = 0; i < kMadeBuffers; ++i) gBuffers[i].Reset(0x140 + i, 100, 40);
    for (unsigned i = 0; i < std::size(gFonts); ++i) {
        gFonts[i].Reset<kFont>(0x180 + i);
        gFonts[i].Returns(37, 11 + Hash(i) % 20);
        gFonts[i].On(42, [](Fake &f, const uint32_t *a) {
            return std::min(a[1], uint32_t(std::max(int32_t(a[2]), 0)) / (5 + f.id % 4));
        });
        gFonts[i].On(48, [](Fake &f, const uint32_t *a) {
            *At<cGZRect>(a[2]) = {0, 0, int32_t(a[1] * (5 + f.id % 4)), 12};
            return 0u;
        });
    }
    gParent.Reset(0x300, 0x77);
    gOwner.Reset(0x301, 0x78);
    for (winfx::Win *window : {&gParent, &gOwner}) {
        window->f.iface = &kPartWindow;
        window->f.On(3, &HearMessage);
        for (const unsigned slot : {56u, 59u}) // GetAreaPtr, GetScreenAreaPtr
            window->f.On(slot, [](Fake &f, const uint32_t *) { return P(static_cast<winfx::Win *>(f.owner)->area); });
        window->area[2] = 500 + int32_t(rng() % 200);
        window->area[3] = 400 + int32_t(rng() % 200);
    }
    gFrame.Reset<kFrame>(0x302);
    if (gAnswers.frame) gParent.f.AddFace(cIGZWinGen::kIID, gFrame);
    gManager.Reset<kManager>(0x303);
    gCursors.Reset<kCursors>(0x30a);
    gManager.Returns(33, &gCursors); // GetCursorManager
    gManager.On(21, &DestroyWindow);
    gManager.Returns(22, uint32_t(gAnswers.registered)); // IsWindowRegistered
    gDraw.Reset<fx_slots::cIGZDrawContext>(0x304);
    gGraphics.Reset<fx_slots::cIGZGraphicSystem>(0x305);
    gGraphics.On(34, [](Fake &, const uint32_t *a) {
        return (a[0] & 0xf8) << 8 | (a[1] & 0xfc) << 3 | (a[2] & 0xf8) >> 3; // 5-6-5
    });
    gGraphics.On(36, [](Fake &, const uint32_t *a) {
        *At<uint8_t>(a[1]) = uint8_t(a[0] >> 8);
        *At<uint8_t>(a[2]) = uint8_t(a[0] >> 3);
        *At<uint8_t>(a[3]) = uint8_t(a[0] << 3);
        return Bool(true);
    });
    gGraphics.On(3, [](Fake &, const uint32_t *a) {
        *At<void *>(a[0]) = gBufferCount < kMadeBuffers ? &gBuffers[gBufferCount++].fake : nullptr;
        return Bool(true);
    });
    gScreen.Reset(0x308, 800, 600);
    gScreenFace.Reset<kAsBuffer>(0x309);
    gScreenFace.Returns(4, &gDraw);
    gScreen.fake.AddFace(0xab300b2b, gScreenFace);
    gGraphics.Returns(8, &gScreen.fake);
    gRegistry.Reset<kRegistry>(0x306);
    gRegistry.On(3, &MakeObject);
    gControls.Reset<kControls>(0x307);
    gControls.On(5, [](Fake &, const uint32_t *a) {
        return gAnswers.missingFonts >> (a[0] & 31) & 1 ? 0u : P(&gFonts[a[0] % std::size(gFonts)]);
    });
    gControls.On(7, [](Fake &, const uint32_t *a) {
        if (gAnswers.missingImages >> (a[0] & 31) & 1) return 0u;
        return P(&gImages[a[0] == Browser::kIconStripImageId ? 0 : 1 + a[0] % (kImages - 1)].fake);
    });
    for (unsigned part = 0; part < kPartControls; ++part)
        ResetControl(gParts[part], KindOf(part), 0x400 + part, Browser::kFirstPartId + part);
    BuildFiles(rng);
}

// ---- the browser ----

inline cIGZBuffer *Image(unsigned i) { return gImages[i % kImages].Face(); }
inline cIGZFont *Font(uint32_t i) { return i % 5 == 4 ? nullptr : reinterpret_cast<cIGZFont *>(&gFonts[i % 5]); }
template <class Interface> Interface *Face(unsigned part) { return reinterpret_cast<Interface *>(&gParts[part].face); }

// A browser of the side, as its constructor makes it, on memory of 0xcd bytes.
inline Browser *MakeBrowser(difftest::Context &ctx, bool orig)
{
    void *const memory = std::memset(::operator new(sizeof(Browser)), 0xcd, sizeof(Browser));
    drawfx::AddRange(memory, sizeof(Browser), kBlockTag);
    gBrowser = orig ? static_cast<Browser *>(ctx.Original<void *(__fastcall *)(void *)>(0x962283)(memory))
                    : cGZWinFileBrowserAdapters::Construct(memory);
    // The original sets neither (0x96243c).
    gBrowser->mHidesRowLines = gBrowser->mHidesColumnLines = false;
    return gBrowser;
}

// The windows and services around it.
inline void PlaceBrowser(Browser &b)
{
    b.mRefCount = 1;
    b.mID = 0x4711;
    b.mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(&gManager);
    b.mDrawContext = reinterpret_cast<cIGZDrawContext *>(&gDraw);
    b.mParent = gAnswers.parent ? reinterpret_cast<ifaces::cIGZWin *>(&gParent.f) : nullptr;
    b.mUserData = P(&gOwner.f);
    const int32_t area[4] = {20, 30, 420, 280};
    std::memcpy(b.mArea, area, sizeof area);
    std::memcpy(b.mAnchorArea, area, sizeof area);
    std::memcpy(b.mScreenArea, area, sizeof area);
    std::memcpy(b.mClipArea, area, sizeof area);
    const int32_t local[4] = {2, 3, 402, 253};
    std::memcpy(b.mLocalArea, local, sizeof local);
}

inline FileEntry *RandomFile(std::mt19937 &rng)
{
    static constexpr uint32_t kTypes[] = {FileEntry::kUpFolder, FileEntry::kFolder,    FileEntry::kFile,
                                          FileEntry::kFile,     FileEntry::kOtherFile, 0};
    auto *const file = new FileEntry;
    file->mType = kTypes[rng() % 30 ? rng() % 5 : 5];
    file->mNumber = rng() % 5;
    file->mIcon = rng() % 4 ? nullptr : Image(rng());
    file->mName.mString = rng() % 12 ? Any(kFileNames, rng) : rng() % 2 ? "Docs" : "";
    if (rng() % 9 == 0) file->mName.mString += rng() % 2 ? '\\' : '/';
    return file;
}

// Random contents: everything a slot reads or changes. The two grids that slots 116 to 119 need are always there.
inline void FillBrowser(Browser &b, std::mt19937 &rng)
{
    const auto shown = [&] { return rng() % 8 != 0; };
    b.mDriveGrid = Face<cIGZWinGrid>(Browser::kDrivePart);
    b.mFileGrid = Face<cIGZWinGrid>(Browser::kFileListPart);
    if (shown()) b.mDriveListGrid = Face<cIGZWinGrid>(Browser::kDriveListPart);
    if (shown()) b.mDriveArrowButton = Face<cIGZWinBtn>(Browser::kDriveArrowPart);
    if (shown()) b.mUpFolderButton = Face<cIGZWinBtn>(Browser::kUpFolderPart);
    if (shown()) b.mNewFolderButton = Face<cIGZWinBtn>(Browser::kNewFolderPart);
    if (shown()) b.mNameEdit = Face<cIGZWinTextEdit>(Browser::kNamePart);
    if (shown()) b.mFilterCombo = Face<cIGZWinCombo>(Browser::kFilterPart);
    if (shown()) b.mOkButton = Face<cIGZWinBtn>(Browser::kOkPart);
    if (shown()) b.mCancelButton = Face<cIGZWinBtn>(Browser::kCancelPart);
    if (shown()) b.mLookInLabel = Face<cIGZWinText>(Browser::kLookInPart);
    if (shown()) b.mNameLabel = Face<cIGZWinText>(Browser::kNameLabelPart);
    if (shown()) b.mFilterLabel = Face<cIGZWinText>(Browser::kFilterLabelPart);
    for (bool &part : b.mPartShown) part = rng() % 5 != 0;

    for (uint32_t n = rng() % 7; n > 0; --n) b.mFiles.push_back(RandomFile(rng));
    b.mOrder.mFiles = rng() % 5;
    b.mOrder.mSecond = rng() % 5;
    b.mOrder.mFolders = rng() % 5;
    b.mFilterGroups.resize(rng() % 4);
    for (winfilebrowser::FilterGroup &group : b.mFilterGroups) {
        for (uint32_t n = rng() % 4; n > 0; --n) {
            auto *const filter = new FilterEntry;
            filter->mNumber = rng() % 4;
            filter->mIcon = rng() % 3 ? Image(rng()) : nullptr;
            filter->mPattern.mString = Any(kPatterns, rng);
            group.push_back(filter);
        }
    }
    b.mFilterGroupNames.resize(rng() % 4);
    for (cRZString &name : b.mFilterGroupNames) name.mString = rng() % 2 ? "Packages" : "All the files there are, of any kind";
    b.mFilterGroup = b.mFilterGroups.empty() ? 0 : rng() % uint32_t(b.mFilterGroups.size());
    for (const char *name : {"a:", "c:", "D:", "n:"}) {
        if (rng() % 5 == 0) continue;
        auto *const drive = new DriveEntry;
        drive->mName.mString = name;
        drive->mKind = rng() % 5;
        drive->mIcon = rng() % 4 ? Image(rng()) : nullptr;
        b.mDrives.push_back(drive);
        if (name[0] != 'c') continue;
        for (int32_t depth = 1, n = int32_t(rng() % 4); depth <= n; ++depth) {
            auto *const folder = new DriveEntry;
            folder->mName.mString = depth == 1 ? "Docs" : "Inner Folder";
            folder->mKind = winfilebrowser::kPathFolder;
            folder->mIcon = rng() % 4 ? Image(rng()) : nullptr;
            folder->mDepth = depth;
            b.mDrives.push_back(folder);
        }
    }
    b.mCaseSensitiveFilter = rng() % 2;
    b.mBrowserFlags = rng() % 4 ? 0xdu : rng() & 0x1f;
    for (uint32_t &word : b.mUnidentified188) word = rng();
    b.mDirectory.mString = Any(kPaths, rng);
    b.mDefaultDirectory.mString = Any(kPaths, rng);
    b.mDefaultSelectionKind = rng() % 4;
    b.mDefaultSelectionName.mString = rng() % 2 ? "" : Any(kFileNames, rng);
    b.mDriveRow = int32_t(rng() % 6);
    if (rng() % 3 == 0) b.mUpFolderText.mString = "up, to the folder that this one is in";
    if (rng() % 3 == 0) b.mNewFolderName.mString = "Docs";
    for (winfilebrowser::ColumnPlace &column : b.mColumns) {
        column.mVisible = rng() % 3 != 0;
        column.mColumn = Small(rng, -1, 5);
        column.mWidth = int32_t(rng() % 60);
    }
    b.mRowHeight = 1 + int32_t(rng() % 40);
    b.mColumnCount = int32_t(rng() % 7);
    b.mFileRow = int32_t(rng() % 6);
    b.mVisibleDrives = rng() % 9;
    b.mDriveColumnCount = int32_t(rng() % 7);
    for (Browser::CellStyle *style : {&b.mNameStyle, &b.mExtensionStyle, &b.mIconStyle, &b.mDriveStyle}) {
        const uint32_t font = rng() % 9;
        style->mFont = style == &b.mIconStyle || font > 4 ? nullptr : Font(font);
        for (uint32_t i = 0; i < Browser::CellStyle::kColorCount; ++i) style->Color(i) = rng();
        style->mHorizontalAlign = uint8_t(rng());
    }
    b.mNameFontId = rng() % 3;
    b.mExtensionFontId = rng() % 3;
    b.mDriveFontId = rng() % 3;
    b.mFont = Font(rng());
    for (cIGZBuffer *&icon : b.mIcons) icon = rng() % 6 ? Image(rng()) : nullptr;
    for (cIGZBuffer *&image : b.mButtonImages) image = rng() % 4 ? Image(rng()) : nullptr;
    b.mRowLineColor = rng();
    b.mColumnLineColor = rng();
    b.mHidesRowLines = rng() % 2;
    b.mHidesColumnLines = rng() % 2;
    b.mHasOutline = rng() % 2;
    b.mHasBackground = rng() % 2;
    b.mBackColor = rng();
    b.mBackImage = rng() % 2 ? Image(rng()) : nullptr;
    b.mScrollbarWidth = int32_t(rng() % 30);
    b.mFilesDirty = rng() % 2;
    b.mSelection.mKind = rng() % 3;
    b.mSelection.mNumber = rng() % 9;
    b.mSelection.mDirectory.mString = Any(kPaths, rng);
    b.mSelection.mName.mString = Any(kFileNames, rng);
    b.mSelection.mPath.mString = "the path that was there";
    b.mUsesFilterGroup = rng() % 2;
    b.mTypesFilter = rng() % 2;
    b.mTypedFilter.mString = Any(kPatterns, rng);
    b.mFlags = rng() % 2 ? b.mFlags | cGZWin::kFlagActivated : b.mFlags;
    b.mFlags = rng() % 2 ? b.mFlags | 0x1000 : b.mFlags; // a modal loop runs for it (Close)
}

template <class Interface> uint32_t Ptr(Interface *p) { return drawfx::Ptr(static_cast<const void *>(p)); }

inline void DumpStyle(const char *label, Browser::CellStyle &style)
{
    Note(label, {Ptr(style.mFont), style.mTextColor, style.mBackColor, style.mDisabledTextColor, style.mDisabledBackColor,
                 style.mSelectedTextColor, style.mSelectedBackColor, style.mWrap, style.mHorizontalAlign, style.mVerticalAlign,
                 style.mUnidentified1f, style.mUnidentified20});
}

inline void NoteArea(const char *label, const int32_t *area)
{
    Note(label, {uint32_t(area[0]), uint32_t(area[1]), uint32_t(area[2]), uint32_t(area[3])});
}

// All that a browser is.
inline void DumpBrowser(Browser &b, bool orig)
{
    const auto *const words = reinterpret_cast<const uint32_t *>(&b);
    const auto side = orig ? vtpair::Side::Original : vtpair::Side::Ours;
    Note("tables", {vtpair::IsTableOf(words[0], side, Browser::kVTable), vtpair::IsTableOf(words[1], side, Browser::kWinVTable)});
    Note("window", {b.mRefCount, b.mID, b.mFlags, b.mStyle, b.mTag, b.mBackgroundColor, b.mNeedsRedraw, Ptr(b.mWinMgr),
                    Ptr(b.mParent), Ptr(b.mBuffer), Ptr(b.mTargetBuffer), Ptr(b.mDrawContext)});
    NoteArea("area", b.mArea);
    NoteArea("anchor area", b.mAnchorArea);
    NoteArea("local area", b.mLocalArea);
    for (ifaces::cIGZWin *child : b.mChildren->windows) Note("child", Ptr(child));

    for (const FileEntry *file : b.mFiles) {
        Note("file", {file->mType, file->mNumber, Ptr(file->mIcon)});
        NoteText("file name", file->mName.mString);
        NoteText("file 2c", file->mUnused2c.mString);
        NoteText("file 4c", file->mUnused4c.mString);
    }
    Note("grids", {Ptr(b.mDriveGrid), Ptr(b.mDriveListGrid), Ptr(b.mFileGrid)});
    Note("buttons",
         {Ptr(b.mDriveArrowButton), Ptr(b.mUpFolderButton), Ptr(b.mNewFolderButton), Ptr(b.mOkButton), Ptr(b.mCancelButton)});
    Note("lines", {Ptr(b.mNameEdit), Ptr(b.mFilterCombo), Ptr(b.mLookInLabel), Ptr(b.mNameLabel), Ptr(b.mFilterLabel)});
    for (const bool shown : b.mPartShown) Note("part", shown);
    Note("order", {b.mOrder.mFiles, b.mOrder.mSecond, b.mOrder.mFolders, b.mOrder.mCompare != nullptr});
    for (const winfilebrowser::FilterGroup &group : b.mFilterGroups) {
        Note("group", uint32_t(group.size()));
        for (const FilterEntry *filter : group) {
            Note("filter", {filter->mNumber, Ptr(filter->mIcon)});
            NoteText("pattern", filter->mPattern.mString);
        }
    }
    for (const cRZString &name : b.mFilterGroupNames) NoteText("group name", name.mString);
    for (const DriveEntry *drive : b.mDrives) {
        Note("drive", {drive->mKind, Ptr(drive->mIcon), uint32_t(drive->mDepth)});
        NoteText("drive name", drive->mName.mString);
    }
    Note("settings", {b.mFilterGroup, b.mCaseSensitiveFilter, b.mBrowserFlags, b.mUnidentified188[0], b.mUnidentified188[1],
                      b.mUnidentified188[2], b.mDefaultSelectionKind, uint32_t(b.mDriveRow)});
    NoteText("directory", b.mDirectory.mString);
    NoteText("default directory", b.mDefaultDirectory.mString);
    NoteText("default selection", b.mDefaultSelectionName.mString);
    NoteText("up folder", b.mUpFolderText.mString);
    NoteText("new folder", b.mNewFolderName.mString);
    for (const winfilebrowser::ColumnPlace &column : b.mColumns)
        Note("column", {column.mVisible, uint32_t(column.mColumn), uint32_t(column.mWidth)});
    Note("sizes", {uint32_t(b.mRowHeight), uint32_t(b.mColumnCount), uint32_t(b.mFileRow), b.mVisibleDrives,
                   uint32_t(b.mDriveColumnCount), uint32_t(b.mFirstColumnWidth), uint32_t(b.mUnused358),
                   uint32_t(b.mScrollbarWidth), uint32_t(b.mUnused384)});
    DumpStyle("name style", b.mNameStyle);
    DumpStyle("extension style", b.mExtensionStyle);
    DumpStyle("icon style", b.mIconStyle);
    DumpStyle("drive style", b.mDriveStyle);
    Note("fonts", {b.mNameFontId, b.mExtensionFontId, b.mDriveFontId, Ptr(b.mFont)});
    for (cIGZBuffer *icon : b.mIcons) Note("icon", Ptr(icon));
    for (cIGZBuffer *image : b.mButtonImages) Note("button image", Ptr(image));
    Note("look", {b.mRowLineColor, b.mColumnLineColor, b.mHidesRowLines, b.mHidesColumnLines, b.mHasOutline, b.mHasBackground,
                  b.mBackColor, Ptr(b.mBackImage), b.mFilesDirty});
    Note("selection", {b.mSelection.mKind, b.mSelection.mNumber, b.mSelection.mPath.mRefCount,
                       b.mSelection.mDirectory.mRefCount, b.mSelection.mName.mRefCount});
    NoteText("selected path", b.mSelection.mPath.mString);
    NoteText("selected directory", b.mSelection.mDirectory.mString);
    NoteText("selected name", b.mSelection.mName.mString);
    Note("typing", {b.mUsesFilterGroup, b.mTypesFilter});
    NoteText("typed filter", b.mTypedFilter.mString);
}

// Slots of the side's own tables.
template <class R, class... Args> R BrowserSlot(unsigned slot, Args... args)
{
    return CallAt<R>(static_cast<cIGZWinFileBrowser *>(gBrowser), slot, args...);
}
template <class R, class... Args> R WindowSlot(unsigned slot, Args... args)
{
    return CallAt<R>(static_cast<cGZWin *>(gBrowser), slot, args...);
}

// Children that are fakes have nothing to be taken apart by the window's destructor.
inline void DropFakeChildren()
{
    gBrowser->mChildren->windows.remove_if([](ifaces::cIGZWin *child) {
        return std::ranges::any_of(drawfx::gFakes, [child](const Fake *fake) { return P(fake) == P(child); });
    });
}

// Calls that change nothing and are not compared: the graphics system's own counting (0x962709), and when a part is asked for
// its window (0x967154). What is done to that window is compared.
inline bool IsLeftOut(const drawfx::Call &call)
{
    if (!call.iface) return false;
    if (call.object == gGraphics.id) return call.slot <= 2;
    return call.slot < call.iface->count && std::string_view(call.iface->slots[call.slot].name) == "GetWindow";
}

// Runs a case on both sides and compares the logs.
template <class Run> bool SameSides(difftest::Context &ctx, const char *what, uint32_t seed, Run &&run)
{
    drawfx::Log logs[2];
    std::vector<std::string> errors;
    const Answers answers = gAnswers; // a case may change them on its way
    for (const bool orig : {true, false}) {
        gAnswers = answers;
        std::mt19937 rng(seed);
        auto side = drawfx::Side([&] { BuildWorld(rng); }, [&] {
            difftest::AllocationCounter heap;
            run(orig, rng);
            heap.Stop();
            Note("blocks left", uint32_t(heap.Blocks()));
        });
        drawfx::Log &log = logs[orig ? 0 : 1];
        for (drawfx::Call &call : side.first)
            if (!IsLeftOut(call)) log.push_back(std::move(call));
        errors.insert(errors.end(), side.second.begin(), side.second.end());
    }
    return drawfx::Same(ctx, logs[0], logs[1], what, seed, errors);
}

} // namespace filebrowserworld
