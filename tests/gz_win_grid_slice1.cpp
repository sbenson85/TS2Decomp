// Differential tests for cGZWinGrid slice 1 (src/gz/cGZWinGridHelpers.cpp, cGZWinGridWin.cpp): the helpers and the window
// slots. The tables, pools and records alone are in tests/gz_win_grid_slice1_matrix.cpp.
// fakes: cIGZWinGrid, cIGZWin, cIGZFont, cIGZBuffer, cIGZWinScrollbar, cIGZLegacyImage, cIGZWinCtrlMgr
//
// Each case builds the same random grid twice (a 0x2f0-byte block with its containers made in place; gz_win_grid_slice2.cpp
// has real ones), with drawfx fakes for both its interfaces, so every slot it calls of itself is logged and answered from the
// case. The original runs on one, ours on the other; calls, results and the grid afterwards (every byte outside the
// containers, the containers' contents, the free items of both pools) are compared. The base class's bodies that the slots
// end in (cGZWin::Activate 0x9317d9, Teardown 0x9330c1, SetArea 0x932914, SetFlag 0x932c88, DoMessage 0x930c91,
// OnFocusGained/Lost 0x930f25, SetNativeBackgroundColor 0x932c3a) are stood in for on both sides; they have their own tests.
// Under TeardownAndDelete (0x942da7), the deleting destructor at window-face slot 170 (0x941038) is stood in for
// by the fake on both sides.
//
// What the comparison leaves out:
// - cIGZFont::GetLineHeight's two arguments (no font reads them, cIGZFont.h slot 37): 0x9413ad passes the text, ours nothing.
// - cGZWin's slot 166 is what cGZWin makes of it (0x9328cd: the same message through slot 167): 0x943108 sends one of its
//   messages through it, ours all through slot 167.
// - DrawItem::mContext of a cell (0x9445c8 leaves the last line's or header's there, or nothing) and mContent of a header
//   (0x944147, 0x94430c, likewise): ours sets both. Nothing in the image reads them: the draw hook of a cell is asked with
//   the item, and the hook here notes the content of a cell and the context of a line.
//
// Preconditions (what the game keeps to, or where the original has undefined behaviour or no end):
// - 0x94183a (MoveCell) never moves onto a cell that is known and holds null: the original writes through that null pointer
//   (0x94195f). GZWinGrid_MoveOntoDropped checks ours, which gives the cell a content.
// - 0x942184 (DeleteContent): an image content has its image (0x9421d6 releases it unasked).
// - 0x949003, 0x94911c: a count is not negative, and INT_MAX with a size only for a limited grid from a line before its last:
//   they count up to it (2^31 lines).
// - 0x943aed (Draw): at least one column and row before the end of the view, and visible rows that do not end at -1: the
//   original's unsigned `end - 1` (0x943d8c, 0x943f3a) and row loop (0x944301) run through 2^32 otherwise. 0x943108: the same
//   for the cells' bounds in a header's click (0x943390, 0x9433e6). GZWinGrid_NothingInView checks that ours ends.
// - 0x943aed, 0x94285b: a style that text is drawn in has a font (0x9413ad reads it unasked), and a font's BreakLine takes at
//   least one character.
// - 0x9465ba (PlaceChildWindows): the cell of a child window holds a window (0x94668f calls it as one unasked).
// - 0x9483ba, 0x945b54, 0x941216: the control manager is there when a default font or a scrollbar is wanted of it.
// - 0x946818 (UpdateLayout): columns and rows have a size above 0 (an endless grid is measured until the area is full).
#include "code_patch.h"
#include "difftest.h"
#include "drawfx.h"
#include "game/game.h"
#include "gz/cGZWinGrid.h"
#include "gz/cGZWinCtrlMgr.h"
#include "ui/cIGZWinScrollbar.h"

#include <array>
#include <climits>
#include <cstring>
#include <iterator>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

using drawfx::Fake;
using drawfx::Iface;
using drawfx::kTestTable;
using drawfx::Note;
using drawfx::P;
using drawfx::Ret;
using drawfx::Slot;
using wingrid::CellContent;
using wingrid::CellIndex;
using wingrid::CellStyle;
using wingrid::DrawItem;
using wingrid::GridHit;
using wingrid::LineFormat;
using Grid = cGZWinGrid;

// ---- the fakes' tables ----

struct Named {
    unsigned slot;
    Slot is;
};
constexpr Slot Of(uint8_t words, const char *name, const char *kinds) { return {words, Ret::Int, true, name, kinds}; }
template <size_t N, size_t M> constexpr std::array<Slot, N> Table(const Named (&named)[M])
{
    std::array<Slot, N> slots{};
    for (Slot &slot : slots) slot = {0, Ret::Int, false, "", ""};
    slots[0] = Of(2, "QueryInterface", "ua");
    slots[1] = Of(0, "AddRef", "");
    slots[2] = Of(0, "Release", "");
    for (const Named &n : named) slots[n.slot] = n.is;
    return slots;
}

constexpr auto kGridSlots = Table<148>({
    {4, Of(0, "Teardown", "")},
    {8, Of(1, "GetGridArea", "a")},
    {9, Of(1, "GetCellsArea", "a")},
    {12, Of(1, "ClearFlags", "u")},
    {13, Of(1, "HasFlags", "u")},
    {15, Of(1, "SetFontObject", "a")},
    {37, Of(1, "ScrollRows", "u")},
    {38, Of(1, "ScrollColumns", "u")},
    {41, Of(1, "SetLeftColumn", "u")},
    {42, Of(1, "SetTopRow", "u")},
    {43, Of(2, "ScrollTo", "uu")},
    {50, Of(3, "SetCellSelected", "uub")},
    {51, Of(2, "IsCellSelected", "uu")},
    {52, Of(0, "ClearSelection", "")},
    {56, Of(1, "GetCellBounds", "a")},
    {57, Of(1, "GetVisibleCells", "a")},
    {60, Of(2, "IsValidCell", "uu")},
    {76, Of(2, "GetColumnsWidth", "uu")},
    {77, Of(2, "GetRowsHeight", "uu")},
    {78, Of(2, "GetColumnHeaderRect", "ua")},
    {79, Of(2, "GetRowHeaderRect", "ua")},
    {90, Of(3, "GetCellStyle", "uua")},
    {102, Of(2, "ClearCell", "uu")},
    {112, Of(3, "GetCellRect", "uua")},
    {116, Of(4, "HitTest", "uuaa")},
    {147, Of(1, "PlayEventSound", "u")},
});
constexpr Iface kGrid{"cIGZWinGrid", 148, kGridSlots.data(), false, kTestTable};

constexpr auto kWinSlots = Table<173>({
    {3, Of(1, "DoMessage", "a")},
    {19, Of(1, "InsertChild", "a")},
    {20, Of(1, "RemoveChild", "a")},
    {21, Of(1, "DestroyWindow", "a")},
    {29, Of(0, "MoveToEnd", "")},
    {49, Of(0, "GetWidth", "")},
    {50, Of(0, "GetHeight", "")},
    {60, Of(1, "SetWidth", "u")},
    {61, Of(1, "SetHeight", "u")},
    {64, Of(4, "SetArea", "uuuu")},
    {66, Of(2, "MoveTo", "uu")},
    {76, Of(3, "ConvertPointTo", "aW1W1")},
    {82, Of(1, "IsFlagSet", "u")},
    {83, Of(2, "SetFlag", "uu")},
    {84, Of(1, "SetVisible", "b")},
    {85, Of(0, "Hide", "")},
    {105, Of(0, "Invalidate", "")},
    {121, Of(3, "ConvertRGBToNative", "bbb")},
    {134, Of(2, "ContainsPoint", "uu")},
    {142, Of(0, "GetBackgroundColor", "")},
    {144, Of(1, "ColorToRGB", "u")},
    {167, Of(2, "SendMessageStruct", "aa")},
    {170, Of(1, "DeletingDestructor", "u")},
});
constexpr Iface kWin{"cIGZWin", 173, kWinSlots.data(), false, kTestTable};

constexpr auto kFontSlots = Table<54>({
    {37, Of(2, "GetLineHeight", "uu")},
    {41, Of(5, "BreakLine", "suuau")},
    {44, Of(3, "CountLines", "suu")},
    {53, Of(9, "DrawBox", "arsuuuura")},
});
constexpr Iface kFont{"cIGZFont", 54, kFontSlots.data(), false, kTestTable};

constexpr auto kBufferSlots = Table<30>({
    {6, Of(1, "Lock", "u")},
    {7, Of(1, "Unlock", "u")},
    {10, Of(0, "GetHeight", "")},
    {11, Of(1, "GetBounds", "a")},
    {12, Of(0, "GetBoundsPtr", "")},
    {20, Of(3, "FillRect", "urr")},
    {29, Of(4, "Blt", "arrr")},
});
constexpr Iface kBuffer{"cIGZBuffer", 30, kBufferSlots.data(), false, kTestTable};

constexpr auto kScrollbarSlots = Table<18>({
    {3, Of(0, "GetWindow", "")},
    {5, Of(1, "SetValue", "u")},
    {6, Of(0, "GetValue", "")},
    {7, Of(2, "SetRange", "uu")},
    {15, Of(2, "SetLinePageCount", "uu")},
    {17, Of(3, "SetImage", "rau")},
});
constexpr Iface kScrollbar{"cIGZWinScrollbar", 18, kScrollbarSlots.data(), false, kTestTable};

constexpr auto kLegacyImageSlots = Table<13>({{12, Of(0, "GetRect", "")}});
constexpr Iface kLegacyImage{"cIGZLegacyImage", 13, kLegacyImageSlots.data(), false, kTestTable};
constexpr auto kHookSlots = Table<4>({{3, Of(1, "DoMessage", "a")}});
constexpr Iface kHook{"cIGZMessageTarget", 4, kHookSlots.data(), false, kTestTable};
constexpr auto kControlsSlots = Table<18>({{5, Of(1, "GetFont", "u")}, {17, Of(5, "CreateScrollbar", "uuuuu")}});
constexpr Iface kControls{"cIGZWinCtrlMgr", 18, kControlsSlots.data(), false, kTestTable};
constexpr auto kLanguagesSlots = Table<8>({{7, Of(0, "GetLanguage", "")}});
constexpr Iface kLanguages{"cIGZLanguageManager", 8, kLanguagesSlots.data(), false, kTestTable};
constexpr auto kDataSlots = Table<3>({{1, Of(0, "AddRef", "")}});
constexpr Iface kData{"cIGZUnknown", 3, kDataSlots.data(), false, kTestTable};

// ---- the world ----

constexpr int kCells = 6;   // contents lie in columns and rows 0 to 5
constexpr int kWindows = 10; // that many of them at most are windows

alignas(8) uint8_t gBlock[sizeof(Grid)];
Grid &G() { return *reinterpret_cast<Grid *>(gBlock); }
void *Primary() { return gBlock; }
void *Window() { return gBlock + 4; } // the cGZWin face

Fake gFace, gWin, gChildren[kWindows], gBars[2], gBarWindows[2], gFonts[3], gImages[2], gScrollImages[2], gData[2], gHook;
Fake gTarget, gContext, gManager, gControls, gLanguages, gOwner;
void *gWinTable[173]; // the window face's vtable: gWin's thunks, and slot 166 as cGZWin has it

// What the grid's own slots answer in this case.
struct Answers {
    cGZRect gridArea, cellsArea, bounds, visible;
    bool boundsKnown;
    int32_t validColumns, validRows;
    CellStyle styles[4];
    bool styled;
    GridHit hit;
    bool hitResult;
    cGZRect imageBounds[2], imageRects[2];
    uint32_t salt;
    uint32_t calls;
    bool hookTurnsLines;
} gWorld;

uint32_t Hash(uint32_t a, uint32_t b = 0, uint32_t c = 0)
{
    uint32_t h = gWorld.salt ^ a * 0x9e3779b1u ^ b * 0x85ebca77u ^ c * 0xc2b2ae3du;
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    return h ^ h >> 13;
}
// A bool as a function leaves it in eax: only al counts.
uint32_t Bool(bool value) { return 0x5a5a5a00u | uint32_t(value); }
template <class T> T *At(uint32_t address) { return reinterpret_cast<T *>(uintptr_t(address)); }

void NoteRect(const char *label, const cGZRect *r)
{
    if (!r) Note(label, 0u);
    else Note(label, {1u, uint32_t(r->left), uint32_t(r->top), uint32_t(r->right), uint32_t(r->bottom)});
}
std::vector<uint32_t> StyleWords(const CellStyle &style)
{
    uint32_t words[sizeof style / 4];
    std::memcpy(words, &style, sizeof style);
    return {std::begin(words), std::end(words)};
}
void NoteWords(const char *label, const std::vector<uint32_t> &words)
{
    for (uint32_t word : words) Note(label, word);
}

// -- the grid's interface --
uint32_t GridArea(Fake &, const uint32_t *a) { return *At<cGZRect>(a[0]) = gWorld.gridArea, Bool(true); }
uint32_t CellsArea(Fake &, const uint32_t *a) { return *At<cGZRect>(a[0]) = gWorld.cellsArea, Bool(true); }
uint32_t ClearFlags(Fake &, const uint32_t *a) { return G().mGridFlags &= ~a[0], 0; }
uint32_t HasFlags(Fake &, const uint32_t *a) { return Bool((G().mGridFlags & a[0]) != 0); }
uint32_t SetCellSelected(Fake &, const uint32_t *a)
{
    if (a[2] & 0xff) G().mSelection.push_back({int32_t(a[0]), int32_t(a[1])});
    return Bool(true);
}
uint32_t IsCellSelected(Fake &, const uint32_t *a) { return Bool(Hash(a[0], a[1], 1) % 3 == 0); }
uint32_t ClearSelection(Fake &, const uint32_t *) { return G().mSelection.clear(), Bool(true); }
uint32_t CellBounds(Fake &, const uint32_t *a)
{
    if (gWorld.boundsKnown) *At<cGZRect>(a[0]) = gWorld.bounds;
    return Bool(gWorld.boundsKnown);
}
uint32_t VisibleCells(Fake &, const uint32_t *a) { return *At<cGZRect>(a[0]) = gWorld.visible, Bool(true); }
uint32_t IsValidCell(Fake &, const uint32_t *a)
{
    return Bool(int32_t(a[0]) >= 0 && int32_t(a[1]) >= 0 && int32_t(a[0]) < gWorld.validColumns && int32_t(a[1]) < gWorld.validRows);
}
uint32_t LinesSize(Fake &, const uint32_t *a) { return a[1] * 17 + a[0]; }
uint32_t HeaderRect(Fake &f, const uint32_t *a)
{
    const int32_t at = int32_t(a[0]) * 20;
    *At<cGZRect>(a[1]) = {at, 3, at + 18, 15 + int32_t(f.id)};
    return Bool(true);
}
uint32_t CellStyleOf(Fake &, const uint32_t *a)
{
    if (gWorld.styled) *At<CellStyle>(a[2]) = gWorld.styles[Hash(a[0], a[1], 2) % 4];
    return Bool(gWorld.styled);
}
uint32_t CellRect(Fake &, const uint32_t *a)
{
    const int32_t x = int32_t(a[0]) * 31, y = int32_t(a[1]) * 13;
    *At<cGZRect>(a[2]) = {x, y, x + 30, y + 12};
    return Bool(true);
}
uint32_t HitTest(Fake &, const uint32_t *a)
{
    *At<int32_t>(a[2]) = gWorld.hit.mPlace;
    *At<CellIndex>(a[3]) = gWorld.hit.mCell;
    return Bool(gWorld.hitResult);
}

// -- windows --
uint32_t ConvertPoint(Fake &, const uint32_t *a)
{
    const auto &window = *At<Fake>(a[0]);
    *At<int32_t>(a[1]) -= int32_t(window.value[0]);
    *At<int32_t>(a[2]) -= int32_t(window.value[1]);
    return Bool(true);
}
uint32_t IsFlagSet(Fake &f, const uint32_t *a) { return Bool((f.value[0] & a[0]) != 0); }
uint32_t VaryingSize(Fake &f, const uint32_t *) { return f.value[2] + 3 * ++gWorld.calls; }
uint32_t FromRGB(Fake &, const uint32_t *a) { return 0xff000000u | (a[0] & 0xff) << 16 | (a[1] & 0xff) << 8 | (a[2] & 0xff); }
uint32_t ToRGB(Fake &, const uint32_t *a) { return a[0] ^ 0x00ffffffu; }
uint32_t VaryingColor(Fake &, const uint32_t *) { return 0xff000000u + ++gWorld.calls; }
void NoteMessage(const uint32_t *message)
{
    Note("message", message[0]);
    Note("param1", message[1] == P(Primary()) ? 0x6 : message[1]);
    Note("param3", message[3]);
    switch (message[0]) {
    case Grid::kNotifyMoved: Note("cell", {At<uint32_t>(message[2])[0], At<uint32_t>(message[2])[1]}); break;
    case Grid::kNotifyClicked:
    case Grid::kNotifyDoubleClicked:
    case Grid::kNotifyHover:
        Note("hit", {At<uint32_t>(message[2])[0], At<uint32_t>(message[2])[1], At<uint32_t>(message[2])[2]});
        break;
    default: Note("param2", message[2]); break;
    }
}
uint32_t SendStruct(Fake &f, const uint32_t *a)
{
    NoteMessage(At<uint32_t>(a[1]));
    return f.ret[167];
}
uint32_t TakeMessage(Fake &f, const uint32_t *a)
{
    const auto *const m = At<uint32_t>(a[0]);
    Note("message to a window", {m[0], m[1], m[2], m[3]});
    return f.ret[3];
}
// cGZWin's slot 166 (0x9328cd): the message made up and sent through slot 167.
uint32_t __fastcall SendWords(cIGZWin *self, void *, ifaces::cIGZWin *target, uint32_t id, uint32_t p1, uint32_t p2, uint32_t p3)
{
    uint32_t words[4] = {id, p1, p2, p3};
    WindowMessage message;
    std::memcpy(&message, words, sizeof message);
    return self->SendMessageStruct(target, &message);
}

// -- drawing --
uint32_t LineHeight(Fake &f, const uint32_t *) { return f.value[0]; }
uint32_t BreakLine(Fake &, const uint32_t *a)
{
    const uint32_t taken = a[1] < 7 ? a[1] : 7;
    *At<uint32_t>(a[3]) = taken * 5;
    return taken;
}
uint32_t CountLines(Fake &, const uint32_t *a) { return 1 + a[1] * 5 / (a[2] ? a[2] : 1); }
uint32_t LockBuffer(Fake &, const uint32_t *a) { return Bool(Hash(a[0], ++gWorld.calls, 3) % 5 != 0); }
uint32_t ImageBounds(Fake &f, const uint32_t *a) { return *At<cGZRect>(a[0]) = gWorld.imageBounds[f.value[0]], a[0]; }
uint32_t ImageBoundsPtr(Fake &f, const uint32_t *) { return P(&gWorld.imageBounds[f.value[0]]); }
uint32_t ImageRect(Fake &f, const uint32_t *) { return P(&gWorld.imageRects[f.value[0]]); }
uint32_t AskHook(Fake &, const uint32_t *a)
{
    const auto *const m = At<uint32_t>(a[0]);
    Note("hook", {m[0], m[1] == P(Primary()), m[3]});
    const DrawItem &item = *At<DrawItem>(m[2]);
    Note("item", {item.mGrid == Primary(), uint32_t(item.mColumn), uint32_t(item.mRow), item.mSelected, item.mEnabled});
    NoteRect("item's place", item.mRect);
    NoteRect("item's clip", item.mClip);
    NoteRect("item's cells", item.mCells);
    Note("item's target", drawfx::Ptr(item.mTarget));
    if (m[0] == Grid::kDrawCell) Note("item's content", P(item.mContent));
    else Note("item's context", {drawfx::Ptr(item.mContext), P(item.mContent)});
    if (item.mStyle) NoteWords("item's style", StyleWords(*item.mStyle));
    const uint32_t answer = Hash(m[0], ++gWorld.calls, 4);
    if (gWorld.hookTurnsLines && answer % 7 == 0) G().mGridFlags ^= answer & 8 ? Grid::kColumnLines : Grid::kRowLines;
    return Bool(answer % 3 != 0);
}

// -- services --
uint32_t FontOf(Fake &f, const uint32_t *a) { return a[0] == Grid::kDefaultFontId ? f.value[0] : f.value[1]; }
uint32_t MakeScrollbar(Fake &f, const uint32_t *a) { return f.value[2] ? P(&gBars[a[1] == cIGZWinScrollbar::kHorizontal]) : 0; }

// ---- pools ----

// Both pools with room for a case, in one chunk of the test's own (0x945b09 has its own test).
template <uint32_t kRva, class Item, size_t kCount> struct Stock {
    alignas(8) uint8_t items[kCount][sizeof(Item)];
    uint8_t saved[sizeof(wingrid::Pool)];
    static wingrid::Pool &Pool() { return *GameAddress<wingrid::Pool>(kRva); }
    void Save() { std::memcpy(saved, &Pool(), sizeof saved); }
    void Restore() { std::memcpy(&Pool(), saved, sizeof saved); }
    void Fill()
    {
        Pool().elementSize = sizeof(Item);
        Pool().chunkBytes = sizeof(Item) * 128;
        Pool().chunks = nullptr;
        Pool().freeItems = nullptr;
        for (size_t i = kCount; i-- > 0;) Pool().Return(items[i]);
    }
    static bool IsFree(const void *item)
    {
        for (const wingrid::Pool::Item *at = Pool().freeItems; at; at = at->next)
            if (at == item) return true;
        return false;
    }
    static uint32_t FreeCount()
    {
        uint32_t count = 0;
        for (const wingrid::Pool::Item *at = Pool().freeItems; at; at = at->next) ++count;
        return count;
    }
};
Stock<0x106222c, CellContent, 160> gContents;
Stock<0x106220c, CellStyle, 160> gStyles;

// ---- building a case ----

struct Options {
    bool nullContents = false; // cells that are known and hold nothing
    bool nullObjects = false;  // windows, texts and images without theirs
    bool contents = true;
};

int32_t Small(std::mt19937 &rng, int32_t low, int32_t high) { return low + int32_t(rng() % uint32_t(high - low + 1)); }
template <class T, size_t N> T Pick(std::mt19937 &rng, const T (&of)[N]) { return of[rng() % N]; }

constexpr const char *kTexts[] = {"", "one", "fifteen chars..", "a text longer than a string's own buffer"};

uint32_t Color(std::mt19937 &rng) { return rng() % 4 ? rng() | 0x80000000u : wingrid::kColorNone; }

CellStyle Style(std::mt19937 &rng, bool font)
{
    CellStyle style;
    style.mFont = font || rng() % 2 ? reinterpret_cast<cIGZFont *>(&gFonts[rng() % 3]) : nullptr;
    for (uint32_t *color : {&style.mTextColor, &style.mBackColor, &style.mDisabledTextColor, &style.mDisabledBackColor,
                            &style.mSelectedTextColor, &style.mSelectedBackColor, &style.mUnidentified20})
        *color = Color(rng);
    style.mWrap = Pick(rng, {uint8_t(0), uint8_t(1), CellStyle::kWrapUnset});
    style.mHorizontalAlign = Pick(rng, {CellStyle::kUnset, CellStyle::kLeft, CellStyle::kCenter, CellStyle::kRight, CellStyle::kTop});
    style.mVerticalAlign = Pick(rng, {CellStyle::kUnset, CellStyle::kTop, CellStyle::kMiddle, CellStyle::kBottom});
    style.mUnidentified1f = uint8_t(rng() % 3);
    return style;
}

cGZRect Rect(std::mt19937 &rng, int32_t least = 0)
{
    const int32_t left = Small(rng, -20, 40), top = Small(rng, -20, 40);
    return {left, top, left + Small(rng, least, 220), top + Small(rng, least, 160)};
}

CellContent *Content(std::mt19937 &rng, const Options &options, int32_t column, int32_t row, int &windows)
{
    auto *const content = new CellContent;
    content->mType = Pick(rng, {uint32_t(CellContent::kNone), uint32_t(CellContent::kWindow), uint32_t(CellContent::kText),
                                uint32_t(CellContent::kText), uint32_t(CellContent::kImage)});
    if (content->mType == CellContent::kWindow && windows == kWindows) content->mType = CellContent::kText;
    content->mColumn = column;
    content->mRow = row;
    content->mFlags = rng() % 4;
    const bool none = options.nullObjects && rng() % 5 == 0;
    if (content->mType == CellContent::kText && !none) {
        content->mText = new cRZString(kTexts[rng() % 4]);
    } else if (content->mType == CellContent::kImage && !none) {
        content->mImage = reinterpret_cast<cIGZBuffer *>(&gImages[rng() % 2]);
    } else if (content->mType == CellContent::kWindow && !none) {
        content->mWindow = reinterpret_cast<cIGZWin *>(&gChildren[windows++]);
        if (rng() % 5)
            G().mChildWindows.insert(CellContent(CellContent::kWindow, column, row, content->mWindow, nullptr, nullptr));
    }
    if (rng() % 3 == 0) content->mStyle = new CellStyle(Style(rng, false));
    if (rng() % 3 == 0) content->mUserData = &gData[rng() % 2];
    return content;
}

template <class Container, class... Args> void Make(Container &at, Args &&...args) { ::new (&at) Container(args...); }

void SetWord(uint32_t offset, uint32_t value) { std::memcpy(gBlock + offset, &value, 4); }

void Build(uint32_t seed, const Options &options)
{
    std::mt19937 rng(seed * 7919u + 53);
    for (uint8_t &b : gBlock) b = uint8_t(rng());
    gContents.Fill();
    gStyles.Fill();

    gFace.Reset<kGrid>(1);
    gWin.Reset<kWin>(2);
    gOwner.Reset<kWin>(3);
    gTarget.Reset<kBuffer>(4);
    gContext.Reset<fx_slots::cIGZDrawContext>(5);
    gManager.Reset<fx_slots::cIGZWinMgr>(6);
    gControls.Reset<kControls>(7);
    gLanguages.Reset<kLanguages>(8);
    gHook.Reset<kHook>(9);
    for (int i = 0; i < kWindows; ++i) gChildren[i].Reset<kWin>(20 + i);
    for (int i = 0; i < 3; ++i) gFonts[i].Reset<kFont>(40 + i);
    for (int i = 0; i < 2; ++i) {
        gBars[i].Reset<kScrollbar>(50 + i);
        gBarWindows[i].Reset<kWin>(52 + i);
        gImages[i].Reset<kBuffer>(54 + i);
        gScrollImages[i].Reset<kLegacyImage>(56 + i);
        gData[i].Reset<kData>(58 + i);
    }

    // The answers.
    gWorld = {};
    gWorld.salt = rng();
    gWorld.gridArea = Rect(rng);
    gWorld.cellsArea = Rect(rng, rng() % 8 ? 0 : -30);
    gWorld.bounds = {Small(rng, 0, 2), Small(rng, 0, 2), Small(rng, 2, 7), Small(rng, 2, 7)};
    gWorld.boundsKnown = rng() % 5 != 0;
    gWorld.visible = {Small(rng, 0, 2), Small(rng, 0, 2), Small(rng, 1, 5), Small(rng, 1, 5)};
    gWorld.validColumns = Small(rng, 2, 8);
    gWorld.validRows = Small(rng, 2, 8);
    for (CellStyle &style : gWorld.styles) style = Style(rng, true);
    gWorld.styled = true;
    gWorld.hit = {Small(rng, 0, 5), {Small(rng, -1, 3), Small(rng, -1, 3)}};
    if (rng() % 2) gWorld.hit.mPlace = GridHit::kCell;
    gWorld.hitResult = rng() % 4 != 0;
    for (int i = 0; i < 2; ++i) {
        gWorld.imageBounds[i] = Rect(rng);
        gWorld.imageRects[i] = Rect(rng);
    }

    struct Handler {
        unsigned slot;
        drawfx::Handler fn;
    };
    for (const Handler &h : {Handler{8, GridArea}, {9, CellsArea}, {12, ClearFlags}, {13, HasFlags}, {50, SetCellSelected},
                             {51, IsCellSelected}, {52, ClearSelection}, {56, CellBounds}, {57, VisibleCells}, {60, IsValidCell},
                             {76, LinesSize}, {77, LinesSize}, {78, HeaderRect}, {79, HeaderRect}, {90, CellStyleOf},
                             {112, CellRect}, {116, HitTest}})
        gFace.On(h.slot, h.fn);
    for (unsigned slot : {4u, 37u, 38u, 41u, 42u, 43u, 102u, 147u}) gFace.Returns(slot, Bool(rng() % 2));
    for (const Handler &h : {Handler{49, VaryingSize}, {50, VaryingSize}, {76, ConvertPoint}, {82, IsFlagSet}, {121, FromRGB},
                             {142, VaryingColor}, {144, ToRGB}, {167, SendStruct}})
        gWin.On(h.slot, h.fn);
    gWin.value[0] = (rng() % 5 ? Grid::kFlagActivated : 0) | (rng() % 4 ? Grid::kFlagEnabled : 0);
    gWin.value[2] = uint32_t(Small(rng, 60, 300));
    gWin.Returns(134, Bool(rng() % 5 != 0));
    gWin.Returns(167, Bool(rng() % 2));
    for (Fake &child : gChildren) child.Returns(50, uint32_t(Small(rng, 0, 40)));
    for (Fake &font : gFonts) {
        font.value[0] = rng() % 6 ? uint32_t(Small(rng, 5, 20)) : 0;
        font.On(37, LineHeight);
        font.On(41, BreakLine);
        font.On(44, CountLines);
    }
    gTarget.On(6, LockBuffer);
    for (uint32_t i = 0; i < 2; ++i) {
        gImages[i].value[0] = gScrollImages[i].value[0] = i;
        gImages[i].Returns(10, uint32_t(Small(rng, 0, 40)));
        gImages[i].On(11, ImageBounds);
        gImages[i].On(12, ImageBoundsPtr);
        gScrollImages[i].On(12, ImageRect);
        gBars[i].Returns(3, P(&gBarWindows[i]));
        gBars[i].Returns(6, uint32_t(Small(rng, 0, 3)));
        gBarWindows[i].value[0] = uint32_t(Small(rng, -10, 60));
        gBarWindows[i].value[1] = uint32_t(Small(rng, -10, 60));
        gBarWindows[i].Returns(49, uint32_t(Small(rng, 5, 60)));
        gBarWindows[i].Returns(50, uint32_t(Small(rng, 5, 60)));
        gBarWindows[i].Returns(3, Bool(rng() % 2));
        gBarWindows[i].On(3, TakeMessage);
    }
    gHook.On(3, AskHook);
    gManager.Returns(29, rng() % 2 ? P(Window()) : P(&gOwner)); // the capture
    gManager.Returns(37, rng() % 2 ? P(&gOwner) : 0);           // the focus
    gManager.Returns(22, Bool(rng() % 2));
    gControls.value[0] = rng() % 4 ? P(&gFonts[0]) : 0;
    gControls.value[1] = rng() % 4 ? P(&gFonts[1]) : 0;
    gControls.value[2] = rng() % 5;
    gControls.On(5, FontOf);
    gControls.On(17, MakeScrollbar);
    gLanguages.Returns(7, uint32_t(Small(rng, 1, 30)));
    // InsertChild, RemoveChild: the grid discards the answer, so either one must do.
    for (unsigned slot : {19u, 20u}) gWin.Returns(slot, Bool(rng() % 2));

    // The grid.
    gFace.Embed(Primary());
    gWin.Embed(Window());
    std::memcpy(gWinTable, gWin.etable, sizeof gWinTable);
    gWinTable[166] = shape::CodeOf(&SendWords);
    SetWord(4, P(gWinTable));
    drawfx::AddRange(gBlock, sizeof gBlock, 0x7d000000);
    drawfx::AddRange(gContents.items, sizeof gContents.items, 0x7c000000);
    drawfx::AddRange(gStyles.items, sizeof gStyles.items, 0x7b000000);

    Grid &g = G();
    SetWord(4 + 0x04, P(&gManager));
    SetWord(4 + 0x5c, rng() % 5 ? P(&gOwner) : 0); // the window that takes the grid's messages
    SetWord(4 + 0x84, P(&gTarget));
    SetWord(4 + 0x88, P(&gContext));
    const cGZRect local = Rect(rng);
    std::memcpy(g.mLocalArea, &local, sizeof local);
    g.mGridFlags = rng() & 0x1fffff;
    g.mLayoutDirty = rng() % 2;
    g.mLayoutLocks = rng() % 5 ? 0 : 1;
    g.mRedrawRequested = rng() % 2;
    for (int32_t *side : {&g.mMargins.left, &g.mMargins.top, &g.mMargins.right, &g.mMargins.bottom, &g.mCellPadding.left,
                          &g.mCellPadding.top, &g.mCellPadding.right, &g.mCellPadding.bottom})
        *side = Small(rng, 0, 4);
    g.mColumnHeaderHeight = Small(rng, 0, 20);
    g.mRowHeaderWidth = Small(rng, 0, 30);
    g.mCellsHeight = Small(rng, 40, 200);
    g.mLeftColumn = Small(rng, 0, 3);
    g.mTopRow = Small(rng, 0, 3);
    g.mVisibleColumns = float(Small(rng, 1, 12)) * 0.5f;
    g.mVisibleRows = float(Small(rng, 1, 12)) * 0.5f;
    g.mColumnCount = rng() % 3 ? Small(rng, 4, 8) : -int32_t(rng() % 2);
    g.mRowCount = rng() % 3 ? Small(rng, 4, 8) : -int32_t(rng() % 2);
    g.mDefaultColumnWidth = Small(rng, 10, 60);
    g.mDefaultRowHeight = Small(rng, 6, 30);
    g.mFrameColor = rng();
    g.mColumnLineColor = Color(rng);
    g.mRowLineColor = Color(rng);
    g.mColumnLineWidth = rng() % 8 ? rng() % 4 : 0x90000000u;
    g.mRowLineWidth = rng() % 8 ? rng() % 4 : 0x90000000u;
    const auto maybe = [&](Fake &fake) -> void * { return rng() % 2 ? &fake : nullptr; };
    g.mBackgroundImage = static_cast<cIGZBuffer *>(maybe(gImages[0]));
    g.mDrawHook = static_cast<cIGZMessageTarget *>(maybe(gHook));
    g.mClickTimer.mMode = 4;
    g.mClickTimer.mStart = 0;
    g.mClickTimer.mAccumulated = 0;
    g.mUserDataMode = rng() % 2 ? Grid::kCountedUserData : rng() % 2;
    g.mCellStyle = Style(rng, false);
    g.mHeaderStyle = Style(rng, true);
    g.mLastClick = rng() % 2 ? gWorld.hit : GridHit{Small(rng, 0, 5), {Small(rng, 0, 1), Small(rng, 0, 1)}};
    g.mLastHover = rng() % 2 ? gWorld.hit : GridHit{Small(rng, 0, 5), {Small(rng, 0, 1), Small(rng, 0, 1)}};
    if (rng() % 3 == 0) g.mLastClick = g.mLastHover = gWorld.hit;
    if (rng() % 3 == 0) ++(rng() % 2 ? g.mLastClick.mCell.row : g.mLastHover.mCell.row);
    if (rng() % 3 == 0) ++(rng() % 2 ? g.mLastClick.mCell.column : g.mLastHover.mCell.column);
    g.mFontId = rng() % 2 ? rng() : 0;
    g.mVerticalScrollbar = static_cast<cIGZWinScrollbar *>(maybe(gBars[0]));
    g.mHorizontalScrollbar = static_cast<cIGZWinScrollbar *>(maybe(gBars[1]));
    g.mVerticalScrollImage = static_cast<cIGZLegacyImage *>(maybe(gScrollImages[0]));
    g.mHorizontalScrollImage = static_cast<cIGZLegacyImage *>(maybe(gScrollImages[1]));
    g.mVerticalScrollImageRect = rng() % 2 ? Rect(rng, 1) : cGZRect{};
    g.mHorizontalScrollImageRect = rng() % 2 ? Rect(rng, 1) : cGZRect{};

    Make(g.mSelection);
    Make(g.mColumnFormats);
    Make(g.mRowFormats);
    Make(g.mContents);
    Make(g.mChildWindows);
    for (auto *map : {&g.mRowData, &g.mColumnData}) Make(*map);
    Make(g.mColumnCaptions);
    Make(g.mRowCaptions);
    for (uint32_t i = rng() % 3; i > 0; --i) g.mSelection.push_back({Small(rng, 0, 7), Small(rng, 0, 7)});
    for (int32_t line = 0; line < 8; ++line) {
        for (auto *formats : {&g.mColumnFormats, &g.mRowFormats}) {
            if (rng() % 3) continue;
            LineFormat format(Style(rng, false));
            if (rng() % 3 == 0) format.mSize = int16_t(Small(rng, 5, 60));
            if (rng() % 2) format.mAutoSize = int16_t(Small(rng, 5, 60));
            const bool columns = formats == &g.mColumnFormats;
            formats->Set(columns ? line : 0, columns ? 0 : line, &format, nullptr);
        }
        if (rng() % 3 == 0) Make(g.mColumnCaptions.try_emplace(line).first->second, kTexts[rng() % 4]);
        if (rng() % 3 == 0) Make(g.mRowCaptions.try_emplace(line).first->second, kTexts[rng() % 4]);
    }
    if (!options.contents) return;
    int windows = 0;
    const uint32_t share = 1 + rng() % 3;
    for (int32_t column = 0; column < kCells; ++column)
        for (int32_t row = 0; row < kCells; ++row) {
            if (rng() % 5 >= share) continue;
            CellContent *content =
                options.nullContents && rng() % 5 == 0 ? nullptr : Content(rng, options, column, row, windows);
            g.mContents.Set(column, row, &content, nullptr);
        }
}

// ---- comparing a case ----

uint32_t TextHash(const std::string &text)
{
    uint32_t h = 2166136261u + uint32_t(text.size());
    for (char c : text) h = (h ^ uint8_t(c)) * 16777619u;
    return h;
}
void NoteContent(const CellContent &content)
{
    Note("content", {content.mType, uint32_t(content.mColumn), uint32_t(content.mRow), content.mFlags, P(content.mUserData)});
    if (content.mType == CellContent::kText && content.mText) Note("text", TextHash(content.mText->mString));
    else Note("object", P(content.mObject));
    if (content.mStyle) NoteWords("content's style", StyleWords(*content.mStyle));
}
void NoteGrid()
{
    Grid &g = G();
    for (const CellIndex &cell : g.mSelection) Note("selected", {uint32_t(cell.column), uint32_t(cell.row)});
    for (auto *formats : {&g.mColumnFormats, &g.mRowFormats})
        for (const auto &[line, entries] : formats->mLines)
            for (const auto &[at, entry] : entries.mEntries) {
                Note("format", {uint32_t(line), uint32_t(entries.mIndex), uint32_t(at), uint32_t(entry.mIndex),
                                uint32_t(entry.mValue.mSize), uint32_t(entry.mValue.mAutoSize)});
                NoteWords("format's style", StyleWords(entry.mValue.mStyle));
            }
    for (const auto &[line, entries] : g.mContents.mLines)
        for (const auto &[at, entry] : entries.mEntries) {
            const CellContent *const content = entry.mValue;
            const bool gone = content && gContents.IsFree(content);
            Note("cell", {uint32_t(line), uint32_t(entries.mIndex), uint32_t(at), uint32_t(entry.mIndex), !content ? 0u : gone ? 1u : 2u});
            if (content && !gone) NoteContent(*content);
        }
    for (const CellContent &child : g.mChildWindows) NoteContent(child);
    for (auto *captions : {&g.mColumnCaptions, &g.mRowCaptions})
        for (const auto &[line, caption] : *captions) Note("caption", {uint32_t(line), TextHash(caption.mString)});
    Note("free items", {gContents.FreeCount(), gStyles.FreeCount()});
    for (Fake *fake : drawfx::gFakes) Note("references", uint32_t(fake->refs));
}

template <class T> void Destroy(T &object) { object.~T(); }
// Lets go of what the case made (both sides' nodes and strings come from this runner's heap: GameHeap).
void Destroy()
{
    Grid &g = G();
    for (const auto &[line, entries] : g.mContents.mLines)
        for (const auto &[at, entry] : entries.mEntries)
            if (entry.mValue && !gContents.IsFree(entry.mValue) && entry.mValue->mType == CellContent::kText) delete entry.mValue->mText;
    Destroy(g.mSelection);
    Destroy(g.mColumnFormats);
    Destroy(g.mRowFormats);
    Destroy(g.mContents);
    Destroy(g.mChildWindows);
    for (auto *map : {&g.mRowData, &g.mColumnData}) Destroy(*map);
    Destroy(g.mColumnCaptions);
    Destroy(g.mRowCaptions);
}

// The grid's bytes that are compared as they are: all but its containers' own (NoteGrid has what they hold).
void PlainBytes(std::vector<uint8_t> &out)
{
    out.assign(gBlock, gBlock + sizeof gBlock);
    const auto hide = [&](const void *container, size_t size) {
        const size_t at = size_t(static_cast<const uint8_t *>(container) - gBlock);
        std::memset(out.data() + at, 0, size);
    };
    Grid &g = G();
    hide(&g.mSelection, sizeof g.mSelection);
    for (const void *matrix : {static_cast<const void *>(&g.mColumnFormats), static_cast<const void *>(&g.mRowFormats),
                               static_cast<const void *>(&g.mContents)})
        hide(matrix, sizeof(std::map<int32_t, int32_t>));
    hide(&g.mChildWindows, sizeof g.mChildWindows);
    hide(&g.mRowData, sizeof g.mRowData);
    hide(&g.mColumnData, sizeof g.mColumnData);
    hide(&g.mColumnCaptions, sizeof g.mColumnCaptions);
    hide(&g.mRowCaptions, sizeof g.mRowCaptions);
}

// ---- stand-ins ----

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

void NoteBase(const char *name, void *self) { Note(name, self == Window()); }
bool __fastcall BaseActivate(void *self, void *)
{
    NoteBase("cGZWin::Activate", self);
    gWin.value[0] |= Grid::kFlagActivated;
    return true;
}
uint32_t __fastcall BaseTeardown(void *self, void *) { return NoteBase("cGZWin::Teardown", self), Bool(gWorld.salt & 1); }
void __fastcall BaseSetArea(void *self, void *, int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    NoteBase("cGZWin::SetArea", self);
    Note("area", {uint32_t(left), uint32_t(top), uint32_t(right), uint32_t(bottom)});
}
uint32_t __fastcall BaseSetFlag(void *self, void *, uint32_t mask, uint32_t value)
{
    NoteBase("cGZWin::SetFlag", self);
    Note("flag", {mask, value});
    return gWorld.salt;
}
uint32_t __fastcall BaseDoMessage(void *self, void *, const uint32_t *message)
{
    NoteBase("cGZWin::DoMessage", self);
    Note("message", {message[0], message[1], message[2], message[3]});
    return Bool(gWorld.salt & 1);
}
uint32_t __fastcall BaseFocusGained(void *self, void *, void *previous)
{
    NoteBase("cGZWin::OnFocusGained", self);
    Note("previous", drawfx::Ptr(previous));
    return Bool(gWorld.salt & 1);
}
void __fastcall BaseSetBackground(void *self, void *, uint32_t native)
{
    NoteBase("cGZWin::SetNativeBackgroundColor", self);
    Note("colour", native);
}

uint64_t gCounter;
void Counter(uint64_t *out) { *out = gCounter; }
int32_t __cdecl ImageCounter(uint64_t *out) { return *out = gCounter, 1; }

struct BaseStands {
    void *const *base = static_cast<void *const *>(const_cast<void *>(cGZWin::OwnVTable()));
    shape::StandIn activate{0x9317d9, shape::VirtualMemberCode(&cGZWin::Activate, base), &BaseActivate};
    shape::StandIn teardown{0x9330c1, shape::VirtualMemberCode(&cGZWin::Teardown, base), &BaseTeardown};
    shape::StandIn setArea{0x932914, shape::VirtualMemberCode(&cGZWin::SetArea, base), &BaseSetArea};
    shape::StandIn setFlag{0x932c88, shape::VirtualMemberCode(&cGZWin::SetFlag, base), &BaseSetFlag};
    shape::StandIn doMessage{0x930c91, shape::VirtualMemberCode(&cGZWin::DoMessage, base), &BaseDoMessage};
    shape::StandIn focus{0x930f25, shape::VirtualMemberCode(&cGZWin::OnFocusGained, base), &BaseFocusGained};
    shape::StandIn background{0x932c3a, shape::VirtualMemberCode(&cGZWin::SetNativeBackgroundColor, base), &BaseSetBackground};
};

// What every case runs under.
struct Scope {
    shape::CodePatch news{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch deletes{0x824624, shape::CodeOf(&GameDelete)};
    shape::CodePatch counter{0x1c95c4, shape::CodeOf(&ImageCounter)};
    BaseStands base;
    drawfx::Cells cells;
    cRZStopwatch::CounterFn savedCounter = cRZStopwatch::sPerformanceCounterOverride;
    Scope()
    {
        gContents.Save();
        gStyles.Save();
        cRZStopwatch::sPerformanceCounterOverride = &Counter;
        cells.Set(cRZStopwatch::kOverheadRva, 0u);
        cells.Set(cRZStopwatch::kOverheadRva + 4, 0u);
        for (uint32_t i = 0; i < 5; ++i) cells.Set(cRZStopwatch::kScalesRva + 4 * i, 0x3f800000u); // a tick is a millisecond
        cells.Set(0x10c9378, 0u); // no framework to ask for a service that is not there
        cells.Set(0x10f51b0, &gControls);
        cells.Set(0x10f51c8, &gLanguages);
        cells.Set(0x10f4e14, 0u);
    }
    ~Scope()
    {
        cRZStopwatch::sPerformanceCounterOverride = savedCounter;
        gContents.Restore();
        gStyles.Restore();
    }
};
void SetCell(uint32_t rva, uint32_t value) { *GameAddress<uint32_t>(rva) = value; }

template <class Result = void, class... Args> Result Orig(difftest::Context &ctx, uint32_t rva, void *self, Args... args)
{
    return ctx.Original<Result(__thiscall *)(void *, Args...)>(rva)(self, args...);
}

// Runs `run(orig, grid, rng)` on `count` cases for both sides and compares them.
template <class Run>
void Compare(difftest::Context &ctx, const char *what, uint32_t count, const Options &options, Run &&run)
{
    Scope scope;
    for (uint32_t seed = 0; seed < count; ++seed) {
        drawfx::Log logs[2];
        std::vector<uint8_t> bytes[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side(
                [&] {
                    SetCell(0x10f51b0, P(&gControls));
                    SetCell(0x10f51c8, P(&gLanguages));
                    SetCell(0x10f4e14, 0);
                    Build(seed, options);
                },
                [&] {
                    std::mt19937 rng(seed * 2654435761u + 19);
                    run(side == 0, G(), rng);
                    NoteGrid();
                    Note("layout depth", *GameAddress<uint32_t>(0x10f4e14));
                    PlainBytes(bytes[side]);
                    Destroy();
                });
            logs[side] = std::move(out.first);
            for (drawfx::Call &call : logs[side])
                if (call.iface == &kFont && call.slot == 37) call.words.clear(); // GetLineHeight's arguments: see the top
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], what, seed, errors)) return;
        for (size_t i = 0; i < sizeof gBlock; ++i)
            if (bytes[0][i] != bytes[1][i])
                return ctx.Fail("%s seed %u: byte +%#x: orig %02x ours %02x", what, seed, unsigned(i), bytes[0][i], bytes[1][i]);
    }
}

constexpr Options kPlain{};
constexpr Options kNoContents{false, false, false};
constexpr Options kNullObjects{false, true, true};

CellIndex Cell(std::mt19937 &rng) { return {Small(rng, -1, kCells), Small(rng, -1, kCells)}; }
void Result(bool value) { Note("result", value); }

} // namespace

// ---------------------------------------------------------------------------------------------------------
// Contents

DIFF_TEST(GZWinGrid_DeleteAllContents, 0x9420f9)
{
    Compare(ctx, "DeleteAllContents", 150, kPlain, [&](bool orig, Grid &g, std::mt19937 &) {
        Result(orig ? Orig<bool>(ctx, 0x9420f9, &g) : g.DeleteAllContents());
    });
}

DIFF_TEST(GZWinGrid_DeleteContent, 0x942184)
{
    Compare(ctx, "DeleteContent", 600, {true, false, true}, [&](bool orig, Grid &g, std::mt19937 &rng) {
        const CellIndex cell = Cell(rng);
        const bool release = rng() % 2;
        CellContent **held = nullptr;
        CellContent *content = nullptr;
        if (rng() % 2 && g.mContents.Find(cell.column, cell.row, &held)) content = *held;
        Result(orig ? Orig<bool>(ctx, 0x942184, &g, cell.column, cell.row, content, release)
                    : g.DeleteContent(cell.column, cell.row, content, release));
    });
}

DIFF_TEST(GZWinGrid_CopyContent, 0x9419c9)
{
    Compare(ctx, "CopyContent", 600, kNullObjects, [&](bool orig, Grid &g, std::mt19937 &rng) {
        int windows = kWindows - 1;
        CellContent *const source = Content(rng, kNullObjects, 1, 2, windows);
        windows = kWindows;
        CellContent *const target = rng() % 5 ? Content(rng, kPlain, 3, 4, windows) : nullptr;
        const CellIndex to = Cell(rng);
        Result(orig ? Orig<bool>(ctx, 0x9419c9, &g, 1, 2, source, to.column, to.row, target)
                    : g.CopyContent(1, 2, source, to.column, to.row, target));
        NoteContent(*source);
        if (target) NoteContent(*target);
        for (CellContent *content : {source, target})
            if (content && content->mType == CellContent::kText) delete content->mText;
    });
}

DIFF_TEST(GZWinGrid_MoveCell, 0x94183a)
{
    Compare(ctx, "MoveCell", 1500, {true, false, true}, [&](bool orig, Grid &g, std::mt19937 &rng) {
        const CellIndex from = Cell(rng), to = rng() % 8 ? Cell(rng) : from;
        const bool copy = rng() % 2;
        CellContent **held;
        if (!copy && g.mContents.Find(to.column, to.row, &held) && !*held) *held = new CellContent; // see the top
        Result(orig ? Orig<bool>(ctx, 0x94183a, &g, from.column, from.row, to.column, to.row, copy)
                    : g.MoveCell(from.column, from.row, to.column, to.row, copy));
    });
}

// Ours alone: a cell moved onto one that ShiftCells dropped the content of (0x94183a writes through its null pointer).
DIFF_TEST(GZWinGrid_MoveOntoDropped, 0x94183a)
{
    Scope scope;
    drawfx::Side([&] { Build(1, kNoContents); },
                 [&] {
                     Grid &g = G();
                     gWorld.validColumns = gWorld.validRows = kCells;
                     auto *content = new CellContent(CellContent::kText, 1, 1, new cRZString("moved"), nullptr, nullptr);
                     CellContent *none = nullptr;
                     g.mContents.Set(1, 1, &content, nullptr);
                     g.mContents.Set(2, 3, &none, nullptr);
                     ++ctx.cases;
                     CellContent **held = nullptr;
                     if (!g.MoveCell(1, 1, 2, 3, false) || g.mContents.Find(1, 1, nullptr) || !g.mContents.Find(2, 3, &held) || !*held)
                         ctx.Fail("the cell was not moved");
                     else if ((*held)->mColumn != 2 || (*held)->mRow != 3 || (*held)->mText->mString != "moved")
                         ctx.Fail("the wrong content was moved");
                     else if (g.mContents.mCount != 1 || gContents.FreeCount() != 159)
                         ctx.Fail("a content was lost");
                     Destroy();
                 });
}

DIFF_TEST(GZWinGrid_ShiftCells, 0x946053)
{
    Compare(ctx, "ShiftCells", 2500, kPlain, [&](bool orig, Grid &g, std::mt19937 &rng) {
        const CellIndex cell = {Small(rng, 0, kCells), Small(rng, 0, kCells)};
        const int32_t count = Small(rng, -3, 4);
        const uint32_t mode = rng() % 7;
        Result(orig ? Orig<bool>(ctx, 0x946053, &g, cell.column, cell.row, count, mode)
                    : g.ShiftCells(cell.column, cell.row, count, mode));
    });
}

// Also 0x9464fd.
DIFF_TEST(GZWinGrid_ShiftLines, 0x946477)
{
    for (bool rows : {true, false})
        Compare(ctx, rows ? "ShiftCellsInRows" : "ShiftCellsInColumns", 700, kPlain, [&](bool orig, Grid &g, std::mt19937 &rng) {
            const int32_t at = Small(rng, 0, kCells), count = Small(rng, -2, 3);
            const uint32_t mode = rng() % 7;
            if (orig) Result(Orig<bool>(ctx, rows ? 0x946477 : 0x9464fd, &g, at, count, mode));
            else Result(rows ? g.ShiftCellsInRows(at, count, mode) : g.ShiftCellsInColumns(at, count, mode));
        });
}

// ---------------------------------------------------------------------------------------------------------
// Windows in cells

// Also 0x942804, 0x9424ae.
DIFF_TEST(GZWinGrid_ChildWindows, 0x94278d)
{
    Compare(ctx, "AddChildWindow", 400, kPlain, [&](bool orig, Grid &g, std::mt19937 &rng) {
        const CellIndex cell = Cell(rng);
        auto *const window = reinterpret_cast<cIGZWin *>(&gChildren[rng() % kWindows]);
        const bool width = rng() % 2, height = rng() % 2;
        if (orig) Orig(ctx, 0x94278d, &g, cell.column, cell.row, window, width, height);
        else g.AddChildWindow(cell.column, cell.row, window, width, height);
    });
    Compare(ctx, "RemoveChildWindow", 400, kPlain, [&](bool orig, Grid &g, std::mt19937 &rng) {
        const CellIndex cell = Cell(rng);
        auto *const window = reinterpret_cast<cIGZWin *>(&gChildren[rng() % 5]);
        if (orig) Orig(ctx, 0x942804, &g, cell.column, cell.row, window);
        else g.RemoveChildWindow(cell.column, cell.row, window);
    });
    Compare(ctx, "UpdateChildWindowCell", 400, kPlain, [&](bool orig, Grid &g, std::mt19937 &rng) {
        CellContent content(rng() % 5 ? CellContent::kWindow : CellContent::kText, 40, 50, &gChildren[rng() % 5], nullptr, nullptr);
        for (const CellContent &child : g.mChildWindows)
            if (rng() % 6 == 0) const_cast<CellContent &>(child).mType = CellContent::kText;
        if (orig) Orig(ctx, 0x9424ae, &g, &content);
        else g.UpdateChildWindowCell(&content);
    });
}

// Also 0x9465ba.
DIFF_TEST(GZWinGrid_PlaceChildWindows, 0x946704)
{
    Compare(ctx, "PlaceChildWindow", 400, kNoContents, [&](bool orig, Grid &g, std::mt19937 &rng) {
        const CellIndex cell = Cell(rng);
        auto *const window = reinterpret_cast<cIGZWin *>(&gChildren[0]);
        const bool width = rng() % 2, height = rng() % 2;
        if (orig) Orig(ctx, 0x946704, &g, cell.column, cell.row, window, width, height);
        else g.PlaceChildWindow(cell.column, cell.row, window, width, height);
    });
    Compare(ctx, "PlaceChildWindows", 600, {true, true, true}, [&](bool orig, Grid &g, std::mt19937 &rng) {
        for (const CellContent &child : g.mChildWindows) {
            auto &changed = const_cast<CellContent &>(child);
            if (rng() % 8 == 0) changed.mType = CellContent::kText;
            // Another cell's window or dropped content, or no content.
            const int32_t column = Small(rng, 0, kCells);
            CellContent **held = nullptr;
            const bool other = g.mContents.Find(column, child.mRow, &held) && *held && (*held)->mType != CellContent::kWindow;
            if (rng() % 4 == 0 && !other) changed.mColumn = column;
        }
        if (orig) Orig(ctx, 0x9465ba, &g);
        else g.PlaceChildWindows();
    });
}

// ---------------------------------------------------------------------------------------------------------
// Sizes

// Also 0x94592d.
DIFF_TEST(GZWinGrid_LineSizes, 0x94530e)
{
    Compare(ctx, "GetColumnWidth", 400, kNullObjects, [&](bool orig, Grid &g, std::mt19937 &rng) {
        const int32_t column = Small(rng, -1, 8);
        Note("width", uint32_t(orig ? Orig<int32_t>(ctx, 0x94530e, &g, column) : g.GetColumnWidth(column)));
    });
    Compare(ctx, "GetRowHeight", 1200, {true, true, true}, [&](bool orig, Grid &g, std::mt19937 &rng) {
        const int32_t row = Small(rng, -1, 8);
        Note("height", uint32_t(orig ? Orig<int32_t>(ctx, 0x94592d, &g, row) : g.GetRowHeight(row)));
    });
}

DIFF_TEST(GZWinGrid_MeasureCellHeight, 0x94148c)
{
    Compare(ctx, "MeasureCellHeight", 1200, {true, true, true}, [&](bool orig, Grid &g, std::mt19937 &rng) {
        const CellIndex cell = Cell(rng);
        gWorld.styled = rng() % 5 != 0;
        if (rng() % 5 == 0)
            for (CellStyle &style : gWorld.styles) style.mFont = nullptr;
        CellContent **held = nullptr;
        const CellContent *content = nullptr;
        if (rng() % 2 && g.mContents.Find(cell.column, cell.row, &held)) content = *held;
        Note("height", uint32_t(orig ? Orig<int32_t>(ctx, 0x94148c, &g, cell.column, cell.row, content)
                                     : g.MeasureCellHeight(cell.column, cell.row, content)));
    });
}

// Also 0x94911c.
DIFF_TEST(GZWinGrid_SetAutoSizes, 0x949003)
{
    for (bool columns : {true, false})
        Compare(ctx, columns ? "SetColumnAutoWidth" : "SetRowAutoHeight", 800, kNoContents,
                [&](bool orig, Grid &g, std::mt19937 &rng) {
                    const int32_t limit = columns ? g.mColumnCount : g.mRowCount;
                    const int32_t first = Small(rng, 0, 4);
                    int32_t size = rng() % 3 ? Small(rng, 1, 0x12345) : -1;
                    int32_t count = rng() % 2 ? Small(rng, 0, 4) : INT_MAX;
                    if (count == INT_MAX && limit <= 0) size = -1;
                    if (orig) Orig(ctx, columns ? 0x949003 : 0x94911c, &g, first, count, size);
                    else if (columns) g.SetColumnAutoWidth(first, count, size);
                    else g.SetRowAutoHeight(first, count, size);
                });
}

// ---------------------------------------------------------------------------------------------------------
// Layout

DIFF_TEST(GZWinGrid_UpdateLayout, 0x946818)
{
    Compare(ctx, "UpdateLayout", 1500, kPlain, [&](bool orig, Grid &g, std::mt19937 &rng) {
        SetCell(0x10f4e14, rng() % 4 ? 0 : rng() % 4);
        Result(orig ? Orig<bool>(ctx, 0x946818, &g) : g.UpdateLayout());
    });
}

// Also 0x946c4c, 0x949aac, 0x948d44, 0x948bdc.
DIFF_TEST(GZWinGrid_Scrollbars, 0x941216)
{
    Compare(ctx, "CreateScrollbars", 500, kNoContents, [&](bool orig, Grid &g, std::mt19937 &rng) {
        const bool vertical = rng() % 3, horizontal = rng() % 3;
        Result(orig ? Orig<bool>(ctx, 0x941216, &g, vertical, horizontal) : g.CreateScrollbars(vertical, horizontal));
    });
    Compare(ctx, "DestroyScrollbars", 200, kNoContents, [&](bool orig, Grid &g, std::mt19937 &rng) {
        const bool vertical = rng() % 3, horizontal = rng() % 3;
        Result(orig ? Orig<bool>(ctx, 0x946c4c, &g, vertical, horizontal) : g.DestroyScrollbars(vertical, horizontal));
    });
    const auto edges = [](Grid &g, std::mt19937 &rng) {
        // The number of lines just in view, and views of nothing or less (a grid too small for its margins).
        if (rng() % 3 == 0) g.mVisibleRows = float(rng() % 2 ? g.mRowCount : gWorld.bounds.bottom + 1);
        if (rng() % 3 == 0) g.mVisibleColumns = float(rng() % 2 ? g.mColumnCount : gWorld.bounds.right + 1);
        if (rng() % 6 == 0) g.mVisibleRows = Pick(rng, {0.0f, -0.6f});
        if (rng() % 6 == 0) g.mVisibleColumns = Pick(rng, {0.0f, -0.6f});
        if (rng() % 6 == 0) gWorld.bounds.left = -1;
    };
    Compare(ctx, "DecideScrollbars", 1200, kNoContents, [&](bool orig, Grid &g, std::mt19937 &rng) {
        edges(g, rng);
        Result(orig ? Orig<bool>(ctx, 0x949aac, &g) : g.DecideScrollbars());
    });
    Compare(ctx, "UpdateScrollbarRanges", 800, kNoContents, [&](bool orig, Grid &g, std::mt19937 &rng) {
        edges(g, rng);
        Result(orig ? Orig<bool>(ctx, 0x948d44, &g) : g.UpdateScrollbarRanges());
    });
    Compare(ctx, "PlaceScrollbars", 300, kNoContents, [&](bool orig, Grid &g, std::mt19937 &) {
        Result(orig ? Orig<bool>(ctx, 0x948bdc, &g) : g.PlaceScrollbars());
    });
}

// Also 0x942da7.
DIFF_TEST(GZWinGrid_RequestRedraw, 0x945e84)
{
    Compare(ctx, "RequestRedraw", 20, kNoContents, [&](bool orig, Grid &g, std::mt19937 &) {
        if (orig) Orig(ctx, 0x945e84, &g);
        else g.RequestRedraw();
    });
    Compare(ctx, "TeardownAndDelete", 5, kNoContents, [&](bool orig, Grid &g, std::mt19937 &) {
        if (orig) Orig(ctx, 0x942da7, &g);
        else g.TeardownAndDelete();
    });
}

DIFF_TEST(GZWinGrid_InitDefaultStyles, 0x9483ba)
{
    Compare(ctx, "InitDefaultStyles", 500, kNoContents, [&](bool orig, Grid &g, std::mt19937 &rng) {
        if (rng() % 2) g.mHeaderStyle.mFont = nullptr;
        if (orig) Orig(ctx, 0x9483ba, &g);
        else g.InitDefaultStyles();
    });
}

// ---------------------------------------------------------------------------------------------------------
// Keys

DIFF_TEST(GZWinGrid_MoveSelection, 0x94224d)
{
    Compare(ctx, "MoveSelection", 2500, kNoContents, [&](bool orig, Grid &g, std::mt19937 &rng) {
        const uint32_t key = 0x24 + rng() % 6, modifiers = rng() % 4;
        if (rng() % 3 == 0) g.mSelection.push_back({Small(rng, 0, 1), Small(rng, 0, 1)});
        if (orig) Orig(ctx, 0x94224d, &g, key, modifiers);
        else g.MoveSelection(key, modifiers);
    });
}

// Also 0x942767, 0x942721, 0x942729, 0x942757, 0x94275f.
DIFF_TEST(GZWinGrid_ScrollPages, 0x942731)
{
    Compare(ctx, "pages", 60, kNoContents, [&](bool orig, Grid &g, std::mt19937 &) {
        for (bool back : {false, true}) {
            if (orig) Orig(ctx, 0x942731, &g, back), Orig(ctx, 0x942767, &g, back);
            else g.ScrollPageColumns(back), g.ScrollPageRows(back);
        }
        if (orig) for (uint32_t rva : {0x942721u, 0x942729u, 0x942757u, 0x94275fu}) Orig(ctx, rva, &g);
        else g.PageDown(), g.PageLeft(), g.PageRight(), g.PageUp();
    });
}

// ---------------------------------------------------------------------------------------------------------
// Drawing

namespace {

struct ItemCase {
    cGZRect rect, clip, cells;
    CellStyle style;
    DrawItem item;
};
void MakeItem(std::mt19937 &rng, ItemCase &c)
{
    c.rect = Rect(rng);
    c.clip = Rect(rng);
    c.cells = Rect(rng);
    c.style = Style(rng, true);
    CellContent *content = nullptr;
    int windows = kWindows - 1;
    if (rng() % 6) content = Content(rng, kNullObjects, 0, 0, windows);
    c.item = {Primary(),
              Small(rng, 0, 5),
              Small(rng, 0, 5),
              &c.rect,
              rng() % 4 ? &c.clip : nullptr,
              &c.cells,
              reinterpret_cast<cIGZBuffer *>(&gTarget),
              reinterpret_cast<cIGZDrawContext *>(&gContext),
              &c.style,
              content,
              rng() % 2 == 0,
              rng() % 2 == 0};
}
void DropItem(ItemCase &c)
{
    if (c.item.mContent && c.item.mContent->mType == CellContent::kText) delete c.item.mContent->mText;
}

} // namespace

// Also 0x94285b.
DIFF_TEST(GZWinGrid_DrawItems, 0x942c43)
{
    Compare(ctx, "DrawItemBackground", 600, kNoContents, [&](bool orig, Grid &g, std::mt19937 &rng) {
        ItemCase c;
        MakeItem(rng, c);
        if (orig) Orig(ctx, 0x942c43, &g, &c.item);
        else g.DrawItemBackground(&c.item);
        DropItem(c);
    });
    Compare(ctx, "DrawCellItem", 2500, kNoContents, [&](bool orig, Grid &g, std::mt19937 &rng) {
        ItemCase c;
        MakeItem(rng, c);
        if (orig) Orig(ctx, 0x94285b, &g, &c.item);
        else g.DrawCellItem(&c.item);
        DropItem(c);
    });
}

DIFF_TEST(GZWinGrid_PrepareText, 0x9413ad)
{
    Compare(ctx, "PrepareText", 600, kNoContents, [&](bool orig, Grid &g, std::mt19937 &rng) {
        ItemCase c;
        MakeItem(rng, c);
        const cRZString text("text");
        cGZRect rect = Rect(rng);
        uint32_t align = 9, color = 9, background = 9;
        if (orig) Orig(ctx, 0x9413ad, &g, &text, &c.item, &rect, &align, &color, &background);
        else g.PrepareText(&text, &c.item, &rect, &align, &color, &background);
        NoteRect("rect", &rect);
        Note("text", {align, color, background});
        DropItem(c);
    });
}

DIFF_TEST(GZWinGrid_Draw, 0x943aed)
{
    Compare(ctx, "Draw", 1500, kPlain, [&](bool orig, Grid &g, std::mt19937 &rng) {
        gWorld.hookTurnsLines = rng() % 4 == 0;
        if (rng() % 2) g.mDrawHook = nullptr;
        // An endless grid's area must show something: see the top.
        if (gWorld.cellsArea.right - gWorld.cellsArea.left < 20) gWorld.cellsArea.right = gWorld.cellsArea.left + 20;
        if (gWorld.cellsArea.bottom - gWorld.cellsArea.top < 20) gWorld.cellsArea.bottom = gWorld.cellsArea.top + 20;
        if (rng() % 3 == 0) gWorld.bounds = {0, 0, g.mLeftColumn + int32_t(rng() % 4), g.mTopRow + int32_t(rng() % 4)};
        Result(orig ? Orig<bool>(ctx, 0x943aed, Window()) : g.cGZWinGrid::Draw());
    });
}

// Ours alone: what the original never ends with (see the top).
DIFF_TEST(GZWinGrid_NothingInView, 0x943aed)
{
    Scope scope;
    drawfx::Side([&] { Build(3, kNoContents); },
                 [&] {
                     Grid &g = G();
                     g.mGridFlags = Grid::kFixedColumns | Grid::kFixedRows | Grid::kColumnLines | Grid::kRowLines | Grid::kShowRowHeaders;
                     g.mColumnLineColor = g.mRowLineColor = 1;
                     g.mLayoutDirty = false;
                     g.mLeftColumn = g.mTopRow = 0;
                     g.mVisibleColumns = g.mVisibleRows = 0.0f;
                     gWorld.visible = {0, 0, -1, -1};
                     ++ctx.cases;
                     if (!g.cGZWinGrid::Draw()) ctx.Fail("Draw's result");
                     gManager.Returns(29, 0u);
                     gWin.value[0] = Grid::kFlagEnabled;
                     gWorld.boundsKnown = true;
                     gWorld.bounds = {0, 0, -1, -1};
                     for (int32_t place : {GridHit::kRowHeader, GridHit::kColumnHeader}) {
                         gWorld.hit = {place, {0, 0}};
                         ++ctx.cases;
                         g.cGZWinGrid::OnMouseDown(1, 1, 0);
                         if (!g.mSelection.empty()) ctx.Fail("something was selected");
                     }
                     for (const drawfx::Call &call : drawfx::gLog)
                         if (call.iface == &fx_slots::cIGZDrawContext && call.slot == 35) ctx.Fail("a line was drawn");
                     Destroy();
                 });
}

// ---------------------------------------------------------------------------------------------------------
// The window's slots

// Also 0x949287, 0x9471b2.
DIFF_TEST(GZWinGrid_Activate, 0x945b54)
{
    Compare(ctx, "Activate", 500, kPlain, [&](bool orig, Grid &g, std::mt19937 &rng) {
        if (rng() % 3) gWin.value[0] &= ~Grid::kFlagActivated;
        if (rng() % 4 == 0) SetCell(0x10f51c8, 0);
        if (rng() % 4 == 0) {
            SetCell(0x10f51b0, 0); // no control manager: then nothing may be wanted of it
            g.mCellStyle.mFont = reinterpret_cast<cIGZFont *>(&gFonts[2]);
            g.mGridFlags &= ~(Grid::kVerticalScroll | Grid::kHorizontalScroll);
        }
        Result(orig ? Orig<bool>(ctx, 0x945b54, &g) : g.cGZWinGrid::Activate());
    });
    Compare(ctx, "Teardown", 100, kPlain, [&](bool orig, Grid &g, std::mt19937 &) {
        Result(orig ? Orig<bool>(ctx, 0x949287, &g) : g.cGZWinGrid::Teardown());
    });
    Compare(ctx, "SetArea", 100, kNoContents, [&](bool orig, Grid &g, std::mt19937 &) {
        if (orig) Orig(ctx, 0x9471b2, &g, 1, 2, 30, 40);
        else g.cGZWinGrid::SetArea(1, 2, 30, 40);
    });
}

// Also 0x9487ca, 0x948771, 0x943aca, 0x9430e5, 0x9430ac, 0x943aab.
DIFF_TEST(GZWinGrid_SmallSlots, 0x9426a1)
{
    Compare(ctx, "DoMessage", 600, kNoContents, [&](bool orig, Grid &g, std::mt19937 &rng) {
        uint32_t message[4] = {rng() % 5 ? 3u : 4u, rng() % 5 ? uint32_t(Grid::kScrollbarMoved) : 1u,
                               Pick(rng, {Grid::kVerticalScrollbarId, Grid::kHorizontalScrollbarId, 7u}), rng()};
        cGZMessage *const passed = reinterpret_cast<cGZMessage *>(message);
        Result(orig ? Orig<bool>(ctx, 0x9426a1, Window(), passed) : g.cGZWinGrid::DoMessage(passed));
    });
    Compare(ctx, "SetFlag", 100, kNoContents, [&](bool orig, Grid &g, std::mt19937 &rng) {
        const uint32_t mask = rng() % 3 ? 2 : 1u << rng() % 5, value = rng() % 2;
        Note("result", orig ? Orig<uint32_t>(ctx, 0x9487ca, Window(), mask, value)
                            : g.cGZWinGrid::SetFlag(mask, value));
    });
    Compare(ctx, "SetNativeBackgroundColor", 40, kNoContents, [&](bool orig, Grid &g, std::mt19937 &rng) {
        const uint32_t color = rng();
        if (orig) Orig(ctx, 0x948771, Window(), color);
        else g.cGZWinGrid::SetNativeBackgroundColor(color);
    });
    Compare(ctx, "OnFocusGained", 40, kNoContents, [&](bool orig, Grid &g, std::mt19937 &) {
        auto *const other = reinterpret_cast<ifaces::cIGZWin *>(&gOwner);
        Result(orig ? Orig<bool>(ctx, 0x943aca, Window(), other) : g.cGZWinGrid::OnFocusGained(other));
    });
    Compare(ctx, "OnFocusLost", 40, kNoContents, [&](bool orig, Grid &g, std::mt19937 &) {
        auto *const other = reinterpret_cast<ifaces::cIGZWin *>(&gOwner);
        Result(orig ? Orig<bool>(ctx, 0x9430e5, Window(), other) : g.cGZWinGrid::OnFocusLost(other));
    });
    Compare(ctx, "OnKeyUp", 60, kNoContents, [&](bool orig, Grid &g, std::mt19937 &rng) {
        const uint32_t key = rng() % 3 ? 0x1b : rng() % 0x30, modifiers = rng();
        Result(orig ? Orig<bool>(ctx, 0x9430ac, Window(), key, modifiers) : g.cGZWinGrid::OnKeyUp(key, modifiers));
    });
    Compare(ctx, "OnMouseWheel", 60, kNoContents, [&](bool orig, Grid &g, std::mt19937 &rng) {
        const int32_t delta = Pick(rng, {120, -120, 99, -100, 360, 0});
        Result(orig ? Orig<bool>(ctx, 0x943aab, Window(), 1, 2, 3u, delta)
                    : g.cGZWinGrid::OnMouseWheel(1, 2, 3, delta));
    });
}

DIFF_TEST(GZWinGrid_OnKeyDown, 0x942ea7)
{
    Compare(ctx, "OnKeyDown", 1500, kNoContents, [&](bool orig, Grid &g, std::mt19937 &rng) {
        const uint32_t key = rng() % 6 ? Pick(rng, {0x1bu, 0x21u, 0x22u, 0x23u, 0x23u, 0x24u, 0x25u, 0x26u, 0x27u, 0x28u, 0x2du})
                                       : 0x1a + rng() % 0x16;
        const uint32_t modifiers = rng() % 8;
        Result(orig ? Orig<bool>(ctx, 0x942ea7, Window(), key, modifiers)
                    : g.cGZWinGrid::OnKeyDown(key, modifiers));
    });
}

namespace {

struct Mouse {
    int32_t x, y;
    uint32_t keys;
};
// A point in or around the scrollbars' windows, their edges included.
Mouse Point(std::mt19937 &rng)
{
    Mouse mouse{Small(rng, -15, 130), Small(rng, -15, 130), rng() % 8};
    const Fake &window = gBarWindows[rng() % 2];
    if (rng() % 3 == 0) mouse.x = int32_t(window.value[0]) + Pick(rng, {-1, 0, int32_t(window.ret[49]) - 1, int32_t(window.ret[49])});
    if (rng() % 3 == 0) mouse.y = int32_t(window.value[1]) + Pick(rng, {-1, 0, int32_t(window.ret[50]) - 1, int32_t(window.ret[50])});
    return mouse;
}

} // namespace

// Also 0x9438ba, 0x9435e6.
DIFF_TEST(GZWinGrid_Mouse, 0x943108)
{
    Compare(ctx, "OnMouseDown", 4000, kNoContents, [&](bool orig, Grid &g, std::mt19937 &rng) {
        const Mouse mouse = Point(rng);
        gCounter = 100000;
        if (rng() % 3) g.mClickTimer.mStart = gCounter - uint64_t(Pick(rng, {1, 498, 499, 500, 501, 2000}));
        if (rng() % 5 == 0) g.mClickTimer.mAccumulated = rng() % 300;
        Result(orig ? Orig<bool>(ctx, 0x943108, Window(), mouse.x, mouse.y, mouse.keys)
                    : g.cGZWinGrid::OnMouseDown(mouse.x, mouse.y, mouse.keys));
    });
    Compare(ctx, "OnMouseUp", 1200, kNoContents, [&](bool orig, Grid &g, std::mt19937 &rng) {
        const Mouse mouse = Point(rng);
        Result(orig ? Orig<bool>(ctx, 0x9438ba, Window(), mouse.x, mouse.y, mouse.keys)
                    : g.cGZWinGrid::OnMouseUp(mouse.x, mouse.y, mouse.keys));
    });
    Compare(ctx, "OnMouseMove", 2000, kNoContents, [&](bool orig, Grid &g, std::mt19937 &rng) {
        const Mouse mouse = Point(rng);
        Result(orig ? Orig<bool>(ctx, 0x9435e6, Window(), mouse.x, mouse.y, mouse.keys)
                    : g.cGZWinGrid::OnMouseMove(mouse.x, mouse.y, mouse.keys));
    });
}
