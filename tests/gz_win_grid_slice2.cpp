// Differential tests for cGZWinGrid slice 2 (src/gz/cGZWinGridSlots.cpp): construction, destruction, the factory and the
// grid's own interface (ui/cIGZWinGrid.h, vtable 0xe557d0).
// fakes: cIGZWinMgr, cIGZWinCtrlMgr, cIGZLanguageManager, cIGZSndSys, cIGZWin, cIGZWinTextEdit, cIGZWinScrollbar, cIGZFont,
// cIGZBuffer, cIGZLegacyImage, cIGZMessageTarget, cIGZDrawContext, cIGZGraphicSystem
//
// Both sides use a real grid in the same block: the image's constructor 0x940ae3 makes one with the image's vtables, ours
// one with ours, and every slot is called through the grid's own vtable, so the slots it calls of itself, the helpers of
// slice 1 and the whole of cGZWin run on their own side. GZWinGrid_Slots runs random sequences of the operations below
// (kOperations names each one's RVA) and compares, after every one, its results, the calls the fakes got, every byte of the
// grid outside its containers, the containers' contents, the free items of both pools and the fakes' reference counts. Every
// sequence ends with the destructor (0x940d9b, ours by its own name).
//
// The window manager knows the grid and the windows of the case (tests/win_messages.h), so cGZWin's own InsertChild and
// RemoveChild take the windows of cells and the scrollbars in and let them go; in one case of eight it knows none, and the
// grid keeps the windows it could not insert. GZWinGrid_AdoptedWindows says what the original makes of each.
//
// Stood in for on both sides: the text edit window that SetCellText makes (0x94cb2e with 0x11ff; ours cGZWinTextEdit::Create,
// which makes one with those flags), the performance counter 0x1c95c4, and the image's operator new and delete.
//
// Preconditions (what the game keeps to, or where the original has undefined behaviour or no end):
// - 0x94934c, 0x949703 (the sorts): the sorted column (row) has contents in every row (column) from 0 on without a gap, and
//   every content that moves knows its cell: the original sorts line numbers and uses them as indices of the contents
//   (0x940fa3), so with a gap it reads other contents or past their end. GZWinGrid_SortWithGaps checks ours.
// - 0x944fce, 0x947b7b: a text content has its text and a window content its window (0x944ff9, 0x947be5 and 0x945043 read them
//   unasked; CopyContent 0x9419c9 can leave a content without). 0x941ac7 and 0x941c7c do not copy a window over an image, which
//   leaves an image content without its image (0x9421d4). GZWinGrid_ContentsWithoutObject checks ours.
// - 0x942dbe (FindText): a content has the text, or the grid holds none at all (0x942e09 does not see the end behind a last
//   content and reads on). GZWinGrid_FindNothing checks ours.
// - A cell that is known and holds no content (0x946053 leaves one until slots 118, 120 and 122 fill it) never stays: the
//   setters of a style (0x9475e0 and on), 0x94506a and 0x944b50 read it unasked.
// - 0x9475e0 (SetCellColor): the index is below 6 (0x947659 writes at any). 0x949236: an event is not negative; 0x9448da: it
//   is below 3.
// - 0x945a7f: the room is not negative. 0x946cd4, 0x941ac7, 0x941c7c: a count is not negative, or above 0 for a move (they
//   count down to 0, or step to their last line, through 2^32).
// - 0x9470c2, 0x94713a (SetLeftColumn, SetTopRow) and 0x946e31, 0x946f55: a count of columns or rows is -1, 0 or above (they
//   disagree on what -2 is).
// - 0x947381, 0x947b7b and 0x947e2d make no room where 0x946053 leaves a window in the cell they fill (it moves the last cell
//   into the place right behind it, 0x9460ee; it moves nothing out of the first place, or with a count of 0): the window's
//   entry then names a cell of another content, which 0x94662c takes for a window. GZWinGrid_WindowInTheWay checks ours.
// - 0x945555's INT_MAX in 0x947381, 0x947b7b and 0x947e2d: no content is in column INT_MAX, which kAppend names.
// - 0x948369: the control manager is there (0x9483a7 asks it unasked).
// - The sizes of columns and rows are above 0 where the grid has no end (0x946818 measures until the area is full).
#include "code_patch.h"
#include "difftest.h"
#include "drawfx.h"
#include "game/game.h"
#include "gz/cGZWinGrid.h"
#include "ui/cGZWinTextEdit.h"
#include "win_messages.h"

#include <algorithm>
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
using wingrid::ContentMatrix;
using wingrid::LineFormat;
using Grid = cGZWinGrid;
using Rng = std::mt19937;
constexpr int32_t kAppend = cIGZWinGrid::kAppend;

constexpr uint32_t kConstructor = 0x940ae3;
constexpr uint32_t kDestructor = 0x940d9b;
constexpr uint32_t kFactory = 0x92f659;

// ---- the vtables ----

const void *VptrOf(const void *face)
{
    const void *word;
    std::memcpy(&word, face, sizeof word);
    return word;
}
const Grid *Sample()
{
    static const Grid *const sample = new Grid;
    return sample;
}
const void *OwnGridTable() { return VptrOf(static_cast<const cIGZWinGrid *>(Sample())); }
const void *OwnWindowTable() { return VptrOf(static_cast<const cGZWin *>(Sample())); }
const vtpair::Entry kPairs[] = {
    {"cGZWinGrid (cIGZWinGrid)", 0xe557d0, &OwnGridTable},
    {"cGZWinGrid (cGZWin)", 0xe55a24, &OwnWindowTable},
};
REGISTER_VT_PAIRS(kPairs);

// ---- the fakes ----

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

constexpr auto kFontSlots = Table<66>({
    {37, Of(2, "GetLineHeight", "uu")},
    {41, Of(5, "BreakLine", "suuau")},
    {44, Of(3, "CountLines", "suu")},
});
constexpr Iface kFont{"cIGZFont", 66, kFontSlots.data(), false, kTestTable};
constexpr auto kBufferSlots = Table<64>({
    {10, Of(0, "GetHeight", "")},
    {12, Of(0, "GetRect", "")},
    {30, Of(3, "ConvertRGBValueToNative", "bbb")},
    {31, Of(4, "ConvertNativeValueToRGB", "uaaa")},
});
constexpr Iface kBuffer{"cIGZBuffer", 64, kBufferSlots.data(), false, kTestTable}; // and cIGZLegacyImage
constexpr auto kScrollbarSlots = Table<40>({
    {3, Of(0, "GetWindow", "")},
    {5, Of(1, "SetValue", "u")},
    {6, Of(0, "GetValue", "")},
    {7, Of(2, "SetRange", "uu")},
    {15, Of(2, "SetLinePageCount", "uu")},
    {17, Of(3, "SetImage", "rau")},
});
constexpr Iface kScrollbar{"cIGZWinScrollbar", 40, kScrollbarSlots.data(), false, kTestTable};
constexpr auto kTextEditSlots = Table<100>({{47, Of(1, "GetText", "a")}, {51, Of(3, "SetTextRaw", "sub")}});
constexpr Iface kTextEdit{"cIGZWinTextEdit", 100, kTextEditSlots.data(), false, kTestTable};
constexpr auto kControlsSlots = Table<64>({{5, Of(1, "GetFont", "u")}, {17, Of(5, "CreateScrollbar", "uuuuu")}});
constexpr Iface kControls{"cIGZWinCtrlMgr", 64, kControlsSlots.data(), false, kTestTable};
constexpr auto kLanguagesSlots = Table<32>({{7, Of(0, "GetLanguage", "")}});
constexpr Iface kLanguages{"cIGZLanguageManager", 32, kLanguagesSlots.data(), false, kTestTable};
constexpr auto kSoundsSlots = Table<14>({{12, Of(1, "QueueEvent", "a")}, {13, Of(7, "CreateEvent", "uuauuuu")}});
constexpr Iface kSounds{"cIGZSndSys", 14, kSoundsSlots.data(), false, kTestTable};
constexpr auto kObjectSlots = Table<4>({{3, Of(1, "DoMessage", "a")}});
constexpr Iface kObject{"cIGZUnknown", 4, kObjectSlots.data(), false, kTestTable};

constexpr int kWindows = 8;
Fake gManager, gControls, gLanguages, gSounds, gEvent, gHook, gTarget, gContext, gGraphics, gEdit, gEditWindow;
Fake gChildren[kWindows], gEdits[kWindows], gBars[2], gBarWindows[2], gFonts[3], gImages[2], gObjects[4];
cGZRect gImageRects[2];
alignas(8) uint8_t gEditBlock[sizeof(cGZWinTextEdit)];
constexpr size_t kEditFace = 0xf8;

// ---- the grid under test ----

uint8_t *gBlock; // the same block for both sides, so that every pointer into it is
Grid &G() { return *reinterpret_cast<Grid *>(gBlock); }
// The two faces, called through the vtables that are in the block.
cIGZWinGrid &Face() { return *reinterpret_cast<cIGZWinGrid *>(gBlock); }
cIGZWin &Window() { return *reinterpret_cast<cIGZWin *>(gBlock + 4); }

struct Case {
    difftest::Context &ctx;
    bool orig;
    Rng rng;
    bool verbose = false; // every compared word by itself, to say what differs
};

template <class T> T *At(uint32_t address) { return reinterpret_cast<T *>(uintptr_t(address)); }
uint32_t Bool(bool value) { return 0x5a5a5a00u | uint32_t(value); } // only al counts

int32_t Small(Rng &rng, int32_t low, int32_t high) { return low + int32_t(rng() % uint32_t(high - low + 1)); }
template <class T, size_t N> T &Pick(Rng &rng, T (&of)[N]) { return of[rng() % N]; }
template <class T> T *Maybe(Rng &rng, Fake &fake) { return rng() % 4 ? reinterpret_cast<T *>(&fake) : nullptr; }

constexpr const char *kTexts[] = {"", "one", "One", "two", "fifteen chars..", "a text longer than a string's own buffer", "ne"};
constexpr int32_t kLast = 6; // columns and rows 0 to 6 are used, and some past them

int32_t Line(Rng &rng) { return rng() % 12 ? Small(rng, 0, kLast) : Small(rng, -2, kLast + 3); }
int32_t LineOrAppend(Rng &rng) { return rng() % 5 ? Line(rng) : kAppend; }
uint32_t Color(Rng &rng) { return rng() % 4 ? rng() : wingrid::kColorNone; }
cIGZFont *Font(Rng &rng) { return Maybe<cIGZFont>(rng, Pick(rng, gFonts)); }
void *Object(Rng &rng) { return Maybe<void>(rng, Pick(rng, gObjects)); }

CellStyle Style(Rng &rng)
{
    CellStyle style;
    style.mFont = Font(rng);
    for (uint32_t *color : {&style.mTextColor, &style.mBackColor, &style.mDisabledTextColor, &style.mDisabledBackColor,
                            &style.mSelectedTextColor, &style.mSelectedBackColor, &style.mUnidentified20})
        *color = Color(rng);
    const uint8_t wraps[] = {0, 1, CellStyle::kWrapUnset};
    style.mWrap = Pick(rng, wraps);
    style.mHorizontalAlign = uint8_t(rng() % 5);
    style.mVerticalAlign = rng() % 3 ? uint8_t(Small(rng, 5, 7)) : CellStyle::kUnset;
    style.mUnidentified1f = uint8_t(rng() % 3);
    return style;
}

// -- pools: both with room for a case, in one chunk of the test's own (0x945b09 has its own test) --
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
    static uint32_t FreeCount()
    {
        uint32_t count = 0;
        for (const wingrid::Pool::Item *at = Pool().freeItems; at; at = at->next) ++count;
        return count;
    }
};
Stock<0x106222c, CellContent, 400> gContents;
Stock<0x106220c, CellStyle, 400> gStyles;

// -- the fakes' answers --
uint32_t FontOf(Fake &f, const uint32_t *a) { return a[0] == Grid::kDefaultFontId ? f.value[0] : f.value[1]; }
uint32_t MakeScrollbar(Fake &, const uint32_t *a) { return P(&gBars[a[1] == 1]); }
uint32_t LineHeight(Fake &f, const uint32_t *) { return f.value[0]; }
uint32_t BreakLine(Fake &, const uint32_t *a)
{
    const uint32_t taken = a[1] < 7 ? a[1] : 7;
    *At<uint32_t>(a[3]) = taken * 5;
    return taken;
}
uint32_t CountLines(Fake &, const uint32_t *a) { return 1 + a[1] * 5 / (a[2] ? a[2] : 1); }
uint32_t ImageRect(Fake &f, const uint32_t *) { return P(&gImageRects[f.value[0]]); }
uint32_t ToRGB(Fake &, const uint32_t *a)
{
    for (int i = 0; i < 3; ++i) *At<uint8_t>(a[1 + i]) = uint8_t(a[0] >> 8 * i);
    return Bool(true);
}
uint32_t GetText(Fake &f, const uint32_t *a) { return At<cIGZString>(a[0])->FromChar(kTexts[f.value[0]]), 0; }
uint32_t MakeEvent(Fake &f, const uint32_t *a)
{
    if (f.value[0]) *At<uint32_t>(a[2]) = P(&gEvent), ++gEvent.refs;
    return Bool(f.value[1]);
}
// The capture is what the grid made it.
uint32_t GetCapture(Fake &f, const uint32_t *) { return f.value[0]; }
uint32_t SetCapture(Fake &f, const uint32_t *a) { return f.value[0] = a[0], Bool(true); }
uint32_t ReleaseCapture(Fake &f, const uint32_t *) { return f.value[0] = 0, Bool(true); }

// -- the text edit window SetCellText makes --
void *TextEditStandIn(uint32_t flags)
{
    Note("text edit made", flags);
    gEdit.Embed(gEditBlock + kEditFace);
    return gEditBlock;
}
void *__fastcall ImageTextEdit(void *memory, void *, uint32_t flags)
{
    ::operator delete(memory);
    return TextEditStandIn(flags);
}
cGZWinTextEdit *__cdecl OurTextEdit() { return static_cast<cGZWinTextEdit *>(TextEditStandIn(cGZWinTextEdit::kDefaultFlags)); }

void Counter(uint64_t *out) { *out = 1000; }
int32_t __cdecl ImageCounter(uint64_t *out) { return *out = 1000, 1; }
void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

// What every case runs under.
struct Scope {
    shape::CodePatch news{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch deletes{0x824624, shape::CodeOf(&GameDelete)};
    shape::CodePatch counter{0x1c95c4, shape::CodeOf(&ImageCounter)};
    shape::CodePatch imageEdit{0x94cb2e, shape::CodeOf(&ImageTextEdit)};
    shape::CodePatch ourEdit{shape::CodeOf(&cGZWinTextEdit::Create), shape::CodeOf(&OurTextEdit)};
    drawfx::Cells cells;
    cRZStopwatch::CounterFn savedCounter = cRZStopwatch::sPerformanceCounterOverride;
    uint8_t *block = static_cast<uint8_t *>(::operator new(sizeof(Grid)));
    Scope()
    {
        gContents.Save();
        gStyles.Save();
        cRZStopwatch::sPerformanceCounterOverride = &Counter;
        cells.Set(cRZStopwatch::kOverheadRva, 0u);
        cells.Set(cRZStopwatch::kOverheadRva + 4, 0u);
        for (uint32_t i = 0; i < 5; ++i) cells.Set(cRZStopwatch::kScalesRva + 4 * i, 0x3f800000u);
        cells.Set(0x10c9378, 0u); // no framework to ask for a service that is not there
        cells.Set(0x10f51a4, &gGraphics);
        cells.Set(0x10f51ac, &gManager);
        cells.Set(0x10f51b0, &gControls);
        cells.Set(0x10f51b4, &gSounds);
        cells.Set(0x10f51c8, &gLanguages);
        cells.Set(0x10f4e14, 0u);
        gBlock = block;
    }
    ~Scope()
    {
        ::operator delete(block);
        cRZStopwatch::sPerformanceCounterOverride = savedCounter;
        gContents.Restore();
        gStyles.Restore();
    }
};

// What the window manager knows: the grid's window and every window a cell or a scrollbar brings, or nothing.
void KnowWindows(bool registered)
{
    if (!registered) return winmsg::Know(gManager, {});
    winmsg::Know(gManager, {gBlock + 4, &gEditWindow, &gBarWindows[0], &gBarWindows[1], &gChildren[0], &gChildren[1], &gChildren[2],
                            &gChildren[3], &gChildren[4], &gChildren[5], &gChildren[6], &gChildren[7]});
    static_assert(std::size(gChildren) == 8);
}

// The world of one side: the fakes, the pools and a block of junk. No grid yet.
void BuildWorld(uint32_t seed)
{
    Rng rng(seed * 7919u + 53);
    gContents.Fill();
    gStyles.Fill();
    gManager.Reset<fx_slots::cIGZWinMgr>(1);
    KnowWindows(seed % 8 != 7);
    winmsg::DestroysWindows(gManager);
    gControls.Reset<kControls>(2);
    gLanguages.Reset<kLanguages>(3);
    gSounds.Reset<kSounds>(4);
    gEvent.Reset<kObject>(5);
    gHook.Reset<kObject>(6);
    gTarget.Reset<kBuffer>(7);
    gTarget.On(31, ToRGB);
    gContext.Reset<fx_slots::cIGZDrawContext>(8);
    gGraphics.Reset<fx_slots::cIGZGraphicSystem>(11);
    gGraphics.On(36, ToRGB);
    gEdit.Reset<kTextEdit>(9);
    gEditWindow.Reset<fx_slots::cIGZWin>(10);
    winmsg::Adoptable(gEditWindow);
    for (int i = 0; i < kWindows; ++i) {
        gChildren[i].Reset<fx_slots::cIGZWin>(20 + i);
        winmsg::Adoptable(gChildren[i]);
        gEdits[i].Reset<kTextEdit>(30 + i);
        gEdits[i].value[0] = rng() % std::size(kTexts);
        gEdits[i].On(47, GetText);
        gChildren[i].Returns(49, uint32_t(Small(rng, 0, 90)));
        gChildren[i].Returns(50, uint32_t(Small(rng, 0, 40)));
        gChildren[i].Returns(78, 0x100u + uint32_t(i));
        if (i % 2) gChildren[i].AddFace(cIGZWinTextEdit::kIID, gEdits[i]);
    }
    if (rng() % 8) gEdit.AddFace(cIGZWin::kIid, gEditWindow);
    for (int i = 0; i < 3; ++i) {
        gFonts[i].Reset<kFont>(40 + i);
        gFonts[i].value[0] = uint32_t(Small(rng, 5, 20));
        gFonts[i].On(37, LineHeight);
        gFonts[i].On(41, BreakLine);
        gFonts[i].On(44, CountLines);
    }
    for (int i = 0; i < 2; ++i) {
        gBars[i].Reset<kScrollbar>(50 + i);
        gBarWindows[i].Reset<fx_slots::cIGZWin>(52 + i);
        winmsg::Adoptable(gBarWindows[i]);
        gImages[i].Reset<kBuffer>(54 + i);
        gImages[i].value[0] = uint32_t(i);
        gImages[i].Returns(10, uint32_t(Small(rng, 0, 40)));
        gImages[i].On(12, ImageRect);
        gImageRects[i] = {i, 2, 30 + i, 40};
        gBars[i].Returns(3, P(&gBarWindows[i]));
        gBars[i].Returns(6, uint32_t(Small(rng, 0, 3)));
        gBarWindows[i].Returns(49, uint32_t(Small(rng, 5, 30)));
        gBarWindows[i].Returns(50, uint32_t(Small(rng, 5, 30)));
    }
    for (int i = 0; i < 4; ++i) {
        gObjects[i].Reset<kObject>(60 + i);
        gObjects[i].AddFace(0x700u + uint32_t(i), gObjects[i]);
    }
    gManager.On(29, GetCapture);
    gManager.On(30, SetCapture);
    gManager.On(31, ReleaseCapture);
    gControls.value[0] = P(&gFonts[0]);
    gControls.value[1] = rng() % 4 ? P(&gFonts[1]) : 0;
    gControls.On(5, FontOf);
    gControls.On(17, MakeScrollbar);
    gLanguages.Returns(7, uint32_t(Small(rng, 1, 30)));
    gSounds.value[0] = rng() % 4;
    gSounds.value[1] = rng() % 4;
    gSounds.On(13, MakeEvent);
    gSounds.Returns(12, Bool(rng() % 2));
    for (size_t i = 0; i < sizeof(Grid); ++i) gBlock[i] = uint8_t(rng());
    drawfx::AddRange(gBlock, sizeof(Grid), 0x7d000000);
    drawfx::AddRange(gEditBlock, sizeof gEditBlock, 0x7a000000);
}

void Construct(const Case &c, uint32_t flags)
{
    void *const made = c.orig ? c.ctx.Original<void *(__thiscall *)(void *, uint32_t)>(kConstructor)(gBlock, flags)
                              : cGZWinGridAdapters::Construct(gBlock, nullptr, flags);
    Note("constructed", made == gBlock);
}
void Destroy(const Case &c)
{
    if (c.orig) c.ctx.Original<void(__thiscall *)(void *)>(kDestructor)(gBlock);
    else G().cGZWinGrid::~cGZWinGrid();
}

// ---- comparing a grid ----

uint32_t Fold(uint32_t h, uint32_t word)
{
    h = (h ^ word) * 16777619u;
    return h ^ h >> 15;
}
uint32_t TextHash(const std::string &text)
{
    uint32_t h = 2166136261u + uint32_t(text.size());
    for (char c : text) h = Fold(h, uint8_t(c));
    return h;
}

// The grid's state: noted word by word, or as one number.
class State {
public:
    explicit State(bool verbose) : mVerbose(verbose) {}
    void Put(const char *label, std::initializer_list<uint32_t> words)
    {
        if (mVerbose) Note(label, words);
        for (uint32_t word : words) mHash = Fold(mHash, word);
        mHash = Fold(mHash, uint32_t(words.size()));
    }
    void PutStyle(const char *label, const CellStyle &style)
    {
        uint32_t w[sizeof style / 4];
        std::memcpy(w, &style, sizeof style);
        Put(label, {w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8]});
    }
    void PutContent(const CellContent &content)
    {
        Put("content", {content.mType, uint32_t(content.mColumn), uint32_t(content.mRow), content.mFlags, P(content.mUserData)});
        if (content.mType == CellContent::kText && content.mText) Put("text", {TextHash(content.mText->mString)});
        else Put("object", {P(content.mObject)});
        if (content.mStyle) PutStyle("content's style", *content.mStyle);
    }
    void PutGrid();
    uint32_t Hash() const { return mHash; }

private:
    bool mVerbose;
    uint32_t mHash = 2166136261u;
};

void State::PutGrid()
{
    Grid &g = G();
    std::vector<uint32_t> words(sizeof(Grid) / 4);
    std::memcpy(words.data(), gBlock, sizeof(Grid));
    const auto hide = [&](const auto &member) {
        const auto at = reinterpret_cast<const uint8_t *>(&member) - gBlock;
        std::memset(reinterpret_cast<uint8_t *>(words.data()) + at, 0, sizeof member);
    };
    // The two vtables (GZWinGrid_Construct compares them) and the containers' own words; what they hold follows.
    words[0] = words[1] = 0;
    hide(g.mChildren);
    hide(g.mCaption);
    hide(g.mProperties);
    hide(g.mMessageHooks);
    hide(g.mRemovedHooks);
    hide(g.mSelection);
    hide(g.mColumnFormats.mLines);
    hide(g.mRowFormats.mLines);
    hide(g.mContents.mLines);
    hide(g.mChildWindows);
    hide(g.mRowData);
    hide(g.mColumnData);
    hide(g.mColumnCaptions);
    hide(g.mRowCaptions);
    for (size_t i = 0; i < words.size(); ++i) Put("word at", {uint32_t(i * 4), words[i]});

    for (const CellIndex &cell : g.mSelection) Put("selected", {uint32_t(cell.column), uint32_t(cell.row)});
    for (auto *formats : {&g.mColumnFormats, &g.mRowFormats})
        for (const auto &[line, entries] : formats->mLines)
            for (const auto &[at, entry] : entries.mEntries) {
                Put("format", {formats == &g.mRowFormats, uint32_t(line), uint32_t(entries.mIndex), uint32_t(at),
                               uint32_t(entry.mIndex), uint32_t(entry.mValue.mSize), uint32_t(entry.mValue.mAutoSize)});
                PutStyle("format's style", entry.mValue.mStyle);
            }
    for (const auto &[line, entries] : g.mContents.mLines)
        for (const auto &[at, entry] : entries.mEntries) {
            Put("cell", {uint32_t(line), uint32_t(entries.mIndex), uint32_t(at), uint32_t(entry.mIndex), entry.mValue != nullptr});
            if (entry.mValue) PutContent(*entry.mValue);
        }
    for (const CellContent &child : g.mChildWindows) PutContent(child);
    Put("children locked", {g.mChildren->lockCount});
    for (const ifaces::cIGZWin *child : g.mChildren->windows) Put("child", {P(child)});
    for (auto *captions : {&g.mColumnCaptions, &g.mRowCaptions})
        for (const auto &[line, caption] : *captions)
            Put("caption", {captions == &g.mRowCaptions, line, TextHash(caption.mString)});
    for (auto *data : {&g.mColumnData, &g.mRowData})
        for (const auto &[line, held] : *data) Put("line's data", {data == &g.mRowData, line, P(held)});
    Put("layout depth", {*GameAddress<uint32_t>(0x10f4e14)});
}
void NoteState(bool verbose, bool withGrid)
{
    State state(verbose);
    if (withGrid) state.PutGrid();
    state.Put("free items", {gContents.FreeCount(), gStyles.FreeCount()});
    for (Fake *fake : drawfx::gFakes) state.Put("references", {fake->id, uint32_t(fake->refs)});
    Note("state", state.Hash());
}

constexpr uint32_t kOperation = 0x0be7a7e5; // marks the note of an operation and its RVA

// Runs `run(case)` for both sides on `count` seeds and compares what they note; a seed that differs runs again to say where.
template <class Run> void Compare(difftest::Context &ctx, const char *what, uint32_t count, Run &&run)
{
    Scope scope;
    for (uint32_t seed = 0; seed < count; ++seed) {
        for (const bool verbose : {false, true}) {
            drawfx::Log logs[2];
            std::vector<std::string> errors;
            for (int side = 0; side < 2; ++side) {
                gBlock = scope.block;
                auto out = drawfx::Side([&] { BuildWorld(seed); },
                                        [&] {
                                            Case c{ctx, side == 0, Rng(seed * 2654435761u + 19), verbose};
                                            run(c);
                                        });
                logs[side] = std::move(out.first);
                for (std::string &e : out.second) errors.push_back(std::move(e));
            }
            if (!verbose && errors.empty() && logs[0] == logs[1]) {
                ++ctx.cases;
                break;
            }
            if (!verbose) continue;
            const auto at = std::mismatch(logs[0].begin(), logs[0].end(), logs[1].begin(), logs[1].end()).first;
            const char *operation = nullptr;
            for (auto it = logs[0].begin(); it != at; ++it)
                if (it->words.size() == 2 && it->words[0] == kOperation) operation = it->note;
            if (operation) ctx.Fail("%s seed %u: in the operation %s", what, seed, operation);
            if (drawfx::Same(ctx, logs[0], logs[1], what, seed, errors)) ctx.Fail("%s seed %u: differs only once", what, seed);
            return;
        }
    }
}

// ---- the operations ----

void Result(uint32_t value) { Note("result", value); }
void NoteRect(const cGZRect &r) { Note("rect", {uint32_t(r.left), uint32_t(r.top), uint32_t(r.right), uint32_t(r.bottom)}); }
void NoteCell(int32_t column, int32_t row) { Note("cell", {uint32_t(column), uint32_t(row)}); }
void NoteFormat(const LineFormat *format)
{
    if (format) State(true).PutStyle("format", format->mStyle);
}

const CellContent *ContentAt(int32_t column, int32_t row)
{
    CellContent **held;
    return G().mContents.Find(column, row, &held) ? *held : nullptr;
}
// Half the time a cell with a content.
CellIndex Cell(Rng &rng)
{
    ContentMatrix &contents = G().mContents;
    if (rng() % 2 && !contents.mLines.empty()) {
        const auto line = std::next(contents.mLines.begin(), rng() % contents.mLines.size());
        const auto &entries = line->second.mEntries;
        return {std::next(entries.begin(), rng() % entries.size())->first, line->first};
    }
    const int32_t column = Line(rng);
    return {column, Line(rng)};
}
// A text or a window whose object is there (see the preconditions).
bool HasObject(int32_t column, int32_t row)
{
    const CellContent *const content = ContentAt(column, row);
    return !content || content->mObject || (content->mType != CellContent::kText && content->mType != CellContent::kWindow);
}

// Whether no window can be copied over an image (see the preconditions).
bool CanCopy()
{
    if (G().mChildWindows.empty()) return true;
    for (const auto &[row, line] : G().mContents.mLines)
        for (const auto &[column, entry] : line.mEntries)
            if (entry.mValue && entry.mValue->mType == CellContent::kImage) return false;
    return true;
}
// How a setter makes room at a cell; not at all where a window would stay in the way (see the preconditions).
uint32_t ShiftMode(Rng &rng, int32_t column, int32_t row)
{
    const uint32_t mode = rng() % 3 ? 0 : rng() % 6;
    if (mode < Grid::kDeleteLeft || G().mChildWindows.empty()) return mode;
    if (G().mColumnCount == 0 || G().mRowCount == 0 || column == kAppend || row == kAppend) return 0;
    const auto isWindow = [](int32_t atColumn, int32_t atRow) {
        const CellContent *const content = ContentAt(atColumn, atRow);
        return content && content->mType == CellContent::kWindow;
    };
    if (mode == Grid::kDeleteLeft || mode == Grid::kDeleteUp) return isWindow(column, row) ? 0 : mode;
    if (ContentAt(column, row)) return mode;
    return mode == Grid::kInsertRight ? (isWindow(column - 1, row) ? 0 : mode) : (isWindow(column, row - 1) ? 0 : mode);
}
// Whether FindText has something to find.
bool HasText(const char *text, uint32_t length, const cGZRect &cells, bool whole)
{
    const std::string wanted = length == 0 || length == UINT32_MAX ? std::string(text) : std::string(text, length);
    for (const auto &[row, line] : G().mContents.mLines)
        for (const auto &[column, entry] : line.mEntries) {
            const CellContent *const content = entry.mValue;
            if (!content || content->mType != CellContent::kText || !content->mText) continue;
            if (content->mColumn < cells.left || content->mColumn >= cells.right) continue;
            if (content->mRow < cells.top || content->mRow >= cells.bottom) continue;
            const std::string &held = content->mText->mString;
            if (!held.empty() && (whole ? held == wanted : held.find(wanted) != std::string::npos)) return true;
        }
    return false;
}

struct Operation {
    const char *name;
    uint32_t rva;
    void (*run)(cIGZWinGrid &g, Rng &rng);
};

// A setter of one kind of line or cell gets its arguments in the order they are drawn: both sides run the same code.
const Operation kOperations[] = {
    // ---- cIGZUnknown and the window's ----
    {"QueryInterface", 0x9467ee,
     [](cIGZWinGrid &g, Rng &rng) {
         constexpr uint32_t kIds[] = {0xdaa6b9be, 0x22ba0121, 0xe98b2f57, 1, 0x12345678, 0xdaa6b9bf};
         void *out = nullptr;
         Result(rng() % 2 ? g.QueryInterface(Pick(rng, kIds), &out) : Window().QueryInterface(Pick(rng, kIds), &out));
         Note("face", drawfx::Ptr(out));
     }},
    {"AddRef", 0x146a40, [](cIGZWinGrid &g, Rng &rng) { Result(rng() % 2 ? g.AddRef() : Window().AddRef()); }},
    {"Release", 0x946ae8,
     [](cIGZWinGrid &g, Rng &rng) {
         if (G().mRefCount > 1) Result(rng() % 2 ? g.Release() : Window().Release());
     }},
    {"GetWindow", 0x1c04e0, [](cIGZWinGrid &g, Rng &) { Note("window", drawfx::Ptr(g.GetWindow())); }},
    {"SetArea", 0x9471b2, [](cIGZWinGrid &g, Rng &rng) { g.SetArea(3, 4, Small(rng, 60, 300), Small(rng, 60, 200)); }},
    {"Activate", 0x945b54, [](cIGZWinGrid &g, Rng &) { Result(g.Activate()); }},
    {"LayOutNow", 0x946ad5, [](cIGZWinGrid &g, Rng &) { Result(g.LayOutNow()); }},
    {"GetGridArea", 0x945430,
     [](cIGZWinGrid &g, Rng &) {
         cGZRect r{};
         Result(g.GetGridArea(&r));
         NoteRect(r);
     }},
    {"GetCellsArea", 0x94496b,
     [](cIGZWinGrid &g, Rng &) {
         cGZRect r{};
         Result(g.GetCellsArea(&r));
         NoteRect(r);
     }},
    // ---- flags ----
    {"SetFlags", 0x948824, [](cIGZWinGrid &g, Rng &rng) { g.SetFlags(1u << rng() % 21 | (rng() % 3 ? 0 : 1u << rng() % 21)); }},
    {"SetGridFlags", 0x94883f,
     [](cIGZWinGrid &g, Rng &rng) { g.SetGridFlags(rng() % 3 ? G().mGridFlags ^ 1u << rng() % 21 : rng() & 0x1fffff); }},
    {"ClearFlags", 0x9417fb, [](cIGZWinGrid &g, Rng &rng) { g.ClearFlags(1u << rng() % 21 | (rng() % 3 ? 0 : 1u << rng() % 21)); }},
    {"HasFlags", 0x936a5c, [](cIGZWinGrid &g, Rng &rng) { Result(g.HasFlags(1u << rng() % 21 | 1u << rng() % 21)); }},
    {"GetGridFlags", 0x255140, [](cIGZWinGrid &g, Rng &) { Result(g.GetGridFlags()); }},
    {"EnableDragSelect", 0x946046, [](cIGZWinGrid &g, Rng &) { Result(g.EnableDragSelect()); }},
    // ---- the cells' font and colours ----
    {"SetFontObject", 0x9481b9, [](cIGZWinGrid &g, Rng &rng) { g.SetFontObject(Font(rng)); }},
    {"GetFontObject", 0x945380, [](cIGZWinGrid &g, Rng &) { Note("font", drawfx::Ptr(g.GetFontObject())); }},
    {"SetFontId", 0x948369, [](cIGZWinGrid &g, Rng &rng) { Result(g.SetFontId(rng() % 2 ? 0x55 : 0)); }},
    {"GetFontId", 0x9453d6,
     [](cIGZWinGrid &g, Rng &) {
         uint32_t id = 7;
         Result(g.GetFontId(&id));
         Note("id", id);
     }},
    {"SetColorRGB", 0x9481fc,
     [](cIGZWinGrid &g, Rng &rng) {
         const uint32_t index = rng() % 8;
         Result(g.SetColorRGB(index, rng()));
     }},
    {"SetColor", 0x94822a,
     [](cIGZWinGrid &g, Rng &rng) {
         const uint32_t color = Color(rng);
         Result(g.SetColor(color, rng() % 8));
     }},
    {"GetColorRGB", 0x9453a8,
     [](cIGZWinGrid &g, Rng &rng) {
         uint32_t color = 7;
         Result(g.GetColorRGB(rng() % 8, &color));
         Note("colour", color);
     }},
    {"GetColor", 0x945387,
     [](cIGZWinGrid &g, Rng &rng) {
         uint32_t color = 7;
         Result(g.GetColor(&color, rng() % 8));
         Note("colour", color);
     }},
    {"SetColumnColor", 0x948247,
     [](cIGZWinGrid &g, Rng &rng) {
         const uint32_t color = Color(rng), index = rng() % 8;
         const int32_t first = Line(rng);
         Result(g.SetColumnColor(color, index, first, Small(rng, -1, 3)));
     }},
    {"SetRowColor", 0x9482d8,
     [](cIGZWinGrid &g, Rng &rng) {
         const uint32_t color = Color(rng), index = rng() % 8;
         const int32_t first = Line(rng);
         Result(g.SetRowColor(color, index, first, Small(rng, -1, 3)));
     }},
    // ---- looks ----
    {"SetSingleLine", 0x9486e5, [](cIGZWinGrid &g, Rng &rng) { Result(g.SetSingleLine(rng() % 2)); }},
    {"IsSingleLine", 0x9453ee, [](cIGZWinGrid &g, Rng &) { Result(g.IsSingleLine()); }},
    {"GetMargins", 0x9454a7,
     [](cIGZWinGrid &g, Rng &) {
         cGZRect r{};
         Result(g.GetMargins(&r.left, &r.top, &r.right, &r.bottom));
         NoteRect(r);
     }},
    {"SetMargins", 0x9488fe,
     [](cIGZWinGrid &g, Rng &rng) {
         const int32_t at = Small(rng, 0, 3);
         Result(g.SetMargins(at, at + 1, at + 2, at + 3));
     }},
    {"GetCellPadding", 0x944d6e,
     [](cIGZWinGrid &g, Rng &) {
         cGZRect r{};
         Result(g.GetCellPadding(&r.left, &r.top, &r.right, &r.bottom));
         NoteRect(r);
     }},
    {"SetCellPadding", 0x947b35,
     [](cIGZWinGrid &g, Rng &rng) {
         const int32_t at = Small(rng, 0, 3);
         Result(g.SetCellPadding(at, at + 1, at + 2, at + 3));
     }},
    {"SetOuterFrame", 0x9489ab,
     [](cIGZWinGrid &g, Rng &rng) {
         const bool on = rng() % 2;
         g.SetOuterFrame(on, Color(rng));
     }},
    {"ReadFrameColor", 0x945798,
     [](cIGZWinGrid &g, Rng &) {
         uint32_t color = 7;
         Result(g.ReadFrameColor(&color));
         Note("colour", color);
     }},
    {"GetFrameColor", 0x1427a0, [](cIGZWinGrid &g, Rng &) { Result(g.GetFrameColor()); }},
    {"SetFrameColor", 0x94899c, [](cIGZWinGrid &g, Rng &rng) { Result(g.SetFrameColor(Color(rng))); }},
    {"LockLayout", 0x9465a2, [](cIGZWinGrid &g, Rng &rng) { g.LockLayout(G().mLayoutLocks <= 0 && rng() % 3 == 0); }},
    {"SetUpList", 0x94105a,
     [](cIGZWinGrid &g, Rng &rng) {
         const int32_t columns = Small(rng, 1, 6), most = Small(rng, -1, 3);
         Result(g.SetUpList(columns, most, rng() % 2));
     }},
    // ---- scrolling ----
    {"ScrollRows", 0x946f55, [](cIGZWinGrid &g, Rng &rng) { Result(g.ScrollRows(Small(rng, -4, 6))); }},
    {"ScrollColumns", 0x946e31, [](cIGZWinGrid &g, Rng &rng) { Result(g.ScrollColumns(Small(rng, -4, 6))); }},
    {"ScrollRowsFast", 0x94708c, [](cIGZWinGrid &g, Rng &rng) { Result(g.ScrollRowsFast(Small(rng, -2, 2))); }},
    {"ScrollColumnsFast", 0x947079, [](cIGZWinGrid &g, Rng &rng) { Result(g.ScrollColumnsFast(Small(rng, -2, 2))); }},
    {"SetLeftColumn", 0x9470c2, [](cIGZWinGrid &g, Rng &rng) { Result(g.SetLeftColumn(Small(rng, 0, 9))); }},
    {"SetTopRow", 0x94713a, [](cIGZWinGrid &g, Rng &rng) { Result(g.SetTopRow(Small(rng, 0, 9))); }},
    {"ScrollTo", 0x94709f,
     [](cIGZWinGrid &g, Rng &rng) {
         const int32_t column = Small(rng, 0, 5);
         Result(g.ScrollTo(column, Small(rng, 0, 5)));
     }},
    {"IsCellVisible", 0x945ea0,
     [](cIGZWinGrid &g, Rng &rng) {
         const int32_t column = Small(rng, 0, 9);
         Result(g.IsCellVisible(column, Small(rng, 0, 9)));
     }},
    {"EnsureCellVisible", 0x945fdd,
     [](cIGZWinGrid &g, Rng &rng) {
         const int32_t column = Small(rng, 0, 9);
         Result(g.EnsureCellVisible(column, Small(rng, 0, 9)));
     }},
    {"GetFirstVisibleCell", 0x945413,
     [](cIGZWinGrid &g, Rng &) {
         int32_t column = 77, row = 78;
         Result(g.GetFirstVisibleCell(&column, &row));
         NoteCell(column, row);
     }},
    {"SetFirstVisibleCell", 0x948795,
     [](cIGZWinGrid &g, Rng &rng) {
         const int32_t column = Small(rng, 0, 3);
         Result(g.SetFirstVisibleCell(column, Small(rng, 0, 3)));
     }},
    {"GetVisibleCounts", 0x945aec,
     [](cIGZWinGrid &g, Rng &) {
         float columns = 0, rows = 0;
         Result(g.GetVisibleCounts(&columns, &rows));
         drawfx::NoteFloat("columns", columns);
         drawfx::NoteFloat("rows", rows);
     }},
    {"GetVisibleCells", 0x945103,
     [](cIGZWinGrid &g, Rng &) {
         cGZRect r{};
         Result(g.GetVisibleCells(&r));
         NoteRect(r);
     }},
    // ---- selection ----
    {"GetSelectionRules", 0x945acf,
     [](cIGZWinGrid &g, Rng &) {
         int32_t rule = 77, most = 78;
         Result(g.GetSelectionRules(&rule, &most));
         NoteCell(rule, most);
     }},
    {"SetSelectionRules", 0x948fe2,
     [](cIGZWinGrid &g, Rng &rng) {
         const int32_t rule = Small(rng, 0, 3);
         Result(g.SetSelectionRules(rule, Small(rng, -1, 6)));
     }},
    {"GetSelectionCount", 0x945ac8, [](cIGZWinGrid &g, Rng &) { Result(g.GetSelectionCount()); }},
    {"GetSelectedCells", 0x945a7f,
     [](cIGZWinGrid &g, Rng &rng) {
         CellIndex cells[8] = {};
         int32_t count = Small(rng, 0, 8);
         Result(g.GetSelectedCells(rng() % 4 ? cells : nullptr, &count));
         Note("count", uint32_t(count));
         for (const CellIndex &cell : cells) NoteCell(cell.column, cell.row);
     }},
    {"GetFirstSelectedCell", 0x945a4b,
     [](cIGZWinGrid &g, Rng &) {
         int32_t column = 77, row = 78;
         Result(g.GetFirstSelectedCell(&column, &row));
         NoteCell(column, row);
     }},
    {"SelectCell", 0x948f8a,
     [](cIGZWinGrid &g, Rng &rng) {
         const auto [column, row] = Cell(rng);
         Result(g.SelectCell(column, row));
         if (rng() % 2) Result(g.SelectCell(column, row));
     }},
    {"SetCellSelected", 0x9410f5,
     [](cIGZWinGrid &g, Rng &rng) {
         for (int i = 0; i < 3; ++i) {
             const auto [column, row] = Cell(rng);
             Result(g.SetCellSelected(column, row, rng() % 3));
         }
     }},
    {"IsCellSelected", 0x944da3,
     [](cIGZWinGrid &g, Rng &rng) {
         const auto [column, row] = Cell(rng);
         Result(g.IsCellSelected(column, row));
     }},
    {"ClearSelection", 0x941818, [](cIGZWinGrid &g, Rng &) { Result(g.ClearSelection()); }},
    // ---- columns and rows ----
    {"SetCountsFixed", 0x942d31,
     [](cIGZWinGrid &g, Rng &rng) {
         const bool columns = rng() % 2;
         Result(g.SetCountsFixed(columns, rng() % 2));
     }},
    {"SetCounts", 0x947b62,
     [](cIGZWinGrid &g, Rng &rng) {
         const int32_t columns = rng() % 3 ? Small(rng, 4, 8) : Small(rng, -1, 0);
         Result(g.SetCounts(columns, rng() % 3 ? Small(rng, 4, 8) : Small(rng, -1, 0)));
     }},
    {"GetCounts", 0x944e0b,
     [](cIGZWinGrid &g, Rng &) {
         int32_t columns = 77, rows = 78;
         Result(g.GetCounts(&columns, &rows));
         NoteCell(columns, rows);
     }},
    {"GetCellBounds", 0x94509d,
     [](cIGZWinGrid &g, Rng &) {
         cGZRect r{9, 9, 9, 9};
         Result(g.GetCellBounds(&r));
         NoteRect(r);
     }},
    {"IsValidColumn", 0x945f2a, [](cIGZWinGrid &g, Rng &rng) { Result(g.IsValidColumn(Small(rng, -1, 8))); }},
    {"IsValidRow", 0x945f4f, [](cIGZWinGrid &g, Rng &rng) { Result(g.IsValidRow(Small(rng, -1, 8))); }},
    {"IsValidCell", 0x945efb,
     [](cIGZWinGrid &g, Rng &rng) {
         const int32_t column = Small(rng, -1, 8);
         Result(g.IsValidCell(column, Small(rng, -1, 8)));
     }},
    {"GetLastSetCell", 0x945777,
     [](cIGZWinGrid &g, Rng &) {
         int32_t column = 77, row = 78;
         Result(g.GetLastSetCell(&column, &row));
         NoteCell(column, row);
     }},
    // ---- background, lines and sizes ----
    {"SetFillColor", 0x94726d, [](cIGZWinGrid &g, Rng &rng) { Result(g.SetFillColor(Color(rng))); }},
    {"SetBackgroundImage", 0x94723e,
     [](cIGZWinGrid &g, Rng &rng) { Result(g.SetBackgroundImage(Maybe<cIGZBuffer>(rng, Pick(rng, gImages)))); }},
    {"SetLineColors", 0x9488c8,
     [](cIGZWinGrid &g, Rng &rng) {
         const uint32_t column = Color(rng);
         Result(g.SetLineColors(column, Color(rng)));
     }},
    {"GetLineColors", 0x94548c,
     [](cIGZWinGrid &g, Rng &) {
         uint32_t column = 7, row = 8;
         g.GetLineColors(&column, &row);
         Note("colours", {column, row});
     }},
    {"SetTextAlign", 0x948602, [](cIGZWinGrid &g, Rng &rng) { Result(g.SetTextAlign(Small(rng, 0, 9))); }},
    {"GetTextAlign", 0x9453e7, [](cIGZWinGrid &g, Rng &) { Result(uint32_t(g.GetTextAlign())); }},
    {"SetColumnAlign", 0x948611,
     [](cIGZWinGrid &g, Rng &rng) {
         const int32_t first = Line(rng), count = Small(rng, -1, 3);
         Result(g.SetColumnAlign(first, count, uint8_t(rng() % 5)));
     }},
    {"SetRowAlign", 0x94867b,
     [](cIGZWinGrid &g, Rng &rng) {
         const int32_t first = Line(rng), count = Small(rng, -1, 3);
         Result(g.SetRowAlign(first, count, uint8_t(rng() % 5)));
     }},
    {"SetDefaultColumnWidth", 0x7d8d4e, [](cIGZWinGrid &g, Rng &rng) { g.SetDefaultColumnWidth(Small(rng, 20, 60)); }},
    {"GetDefaultColumnWidth", 0x75d5f7, [](cIGZWinGrid &g, Rng &) { Result(uint32_t(g.GetDefaultColumnWidth())); }},
    {"SetDefaultRowHeight", 0x7c5b30, [](cIGZWinGrid &g, Rng &rng) { g.SetDefaultRowHeight(Small(rng, 10, 40)); }},
    {"GetDefaultRowHeight", 0x142844, [](cIGZWinGrid &g, Rng &) { Result(uint32_t(g.GetDefaultRowHeight())); }},
    {"SetColumnWidth", 0x948143,
     [](cIGZWinGrid &g, Rng &rng) {
         const int32_t first = Line(rng), count = Small(rng, -1, 3);
         Result(g.SetColumnWidth(first, count, Small(rng, -3, 90)));
     }},
    {"SetRowHeight", 0x948a86,
     [](cIGZWinGrid &g, Rng &rng) {
         const int32_t first = Line(rng), count = Small(rng, -1, 3);
         Result(g.SetRowHeight(first, count, Small(rng, -3, 50)));
     }},
    {"GetColumnsWidth", 0x9452e1,
     [](cIGZWinGrid &g, Rng &rng) {
         const int32_t first = Line(rng);
         Result(uint32_t(g.GetColumnsWidth(first, Small(rng, -1, 6))));
     }},
    {"GetRowsHeight", 0x945900,
     [](cIGZWinGrid &g, Rng &rng) {
         const int32_t first = Line(rng);
         Result(uint32_t(g.GetRowsHeight(first, Small(rng, -1, 6))));
     }},
    {"GetCellRect", 0x944f13,
     [](cIGZWinGrid &g, Rng &rng) {
         cGZRect r{};
         const auto [column, row] = Cell(rng);
         Result(g.GetCellRect(column, row, &r));
         NoteRect(r);
     }},
    {"HitTest", 0x9424fb,
     [](cIGZWinGrid &g, Rng &rng) {
         for (int i = 0; i < 4; ++i) {
             int32_t place = 77;
             CellIndex cell = {78, 79};
             int32_t x = rng() % 2 ? Small(rng, -5, 310) : Small(rng, 0, 90);
             int32_t y = rng() % 2 ? Small(rng, -5, 210) : Small(rng, 0, 30);
             if (rng() % 3 == 0) { // where one cell ends and the next begins
                 cGZRect edge{};
                 const auto [column, row] = Cell(rng);
                 g.GetCellRect(column, row, &edge);
                 x = edge.right;
                 y = edge.bottom;
             }
             Result(g.HitTest(x, y, &place, &cell));
             Note("place", uint32_t(place));
             NoteCell(cell.column, cell.row);
         }
     }},
    // ---- headers ----
    {"GetColumnHeaderRect", 0x94520a,
     [](cIGZWinGrid &g, Rng &rng) {
         cGZRect r{9, 9, 9, 9};
         Result(g.GetColumnHeaderRect(rng() % 3 ? Line(rng) : -1, &r));
         NoteRect(r);
     }},
    {"GetRowHeaderRect", 0x94582c,
     [](cIGZWinGrid &g, Rng &rng) {
         cGZRect r{9, 9, 9, 9};
         Result(g.GetRowHeaderRect(rng() % 3 ? Line(rng) : -1, &r));
         NoteRect(r);
     }},
    {"ShowHeaders", 0x942d76,
     [](cIGZWinGrid &g, Rng &rng) {
         const bool columns = rng() % 3;
         Result(g.ShowHeaders(columns, rng() % 3));
     }},
    {"GetHeaderSizes", 0x9454dc,
     [](cIGZWinGrid &g, Rng &) {
         int32_t height = 77, width = 78;
         Result(g.GetHeaderSizes(&height, &width));
         NoteCell(height, width);
     }},
    {"SetHeaderSizes", 0x948937,
     [](cIGZWinGrid &g, Rng &rng) {
         const int32_t height = Small(rng, 10, 40);
         Result(g.SetHeaderSizes(height, Small(rng, 10, 60)));
     }},
    {"SetHeaderStyle", 0x94895c,
     [](cIGZWinGrid &g, Rng &rng) {
         const CellStyle style = Style(rng);
         Result(g.SetHeaderStyle(&style));
     }},
    {"GetColumnCaption", 0x9452af,
     [](cIGZWinGrid &g, Rng &rng) {
         cRZString text("before");
         Result(g.GetColumnCaption(Line(rng), &text));
         Note("text", TextHash(text.mString));
     }},
    {"SetColumnCaption", 0x948112,
     [](cIGZWinGrid &g, Rng &rng) {
         const cRZString text(Pick(rng, kTexts));
         Result(g.SetColumnCaption(Line(rng), &text));
     }},
    {"GetRowCaption", 0x9458ce,
     [](cIGZWinGrid &g, Rng &rng) {
         cRZString text("before");
         Result(g.GetRowCaption(Line(rng), &text));
         Note("text", TextHash(text.mString));
     }},
    {"SetRowCaption", 0x948a55,
     [](cIGZWinGrid &g, Rng &rng) {
         const cRZString text(Pick(rng, kTexts));
         Result(g.SetRowCaption(Line(rng), &text));
     }},
    {"ClearRowCaptions", 0x941622, [](cIGZWinGrid &g, Rng &) { Result(g.ClearRowCaptions()); }},
    {"ClearColumnCaptions", 0x941614, [](cIGZWinGrid &g, Rng &) { Result(g.ClearColumnCaptions()); }},
    // ---- styles ----
    {"GetCellStyle", 0x944b50,
     [](cIGZWinGrid &g, Rng &rng) {
         CellStyle style;
         const auto [column, row] = Cell(rng);
         Result(g.GetCellStyle(column, row, &style));
         State(true).PutStyle("style", style);
     }},
    {"SetCellStyle", 0x947917,
     [](cIGZWinGrid &g, Rng &rng) {
         auto [column, row] = Cell(rng);
         if (rng() % 4 == 0) column = -1;
         if (rng() % 4 == 0) row = -1;
         for (int i = 0; i < 2; ++i) { // the second replaces a style, on a grid laid out since
             const CellStyle style = Style(rng);
             Result(g.SetCellStyle(column, row, &style));
             Note("lays out", G().mLayoutDirty);
             G().mLayoutDirty = false;
         }
     }},
    {"ClearCellStyle", 0x941691,
     [](cIGZWinGrid &g, Rng &rng) {
         const auto [column, row] = Cell(rng);
         Result(g.ClearCellStyle(column, row));
     }},
    {"FindColumnFormat", 0x945178,
     [](cIGZWinGrid &g, Rng &rng) {
         LineFormat *format = nullptr;
         Result(g.FindColumnFormat(Line(rng), &format));
         NoteFormat(format);
     }},
    {"FindRowFormat", 0x9457a9,
     [](cIGZWinGrid &g, Rng &rng) {
         LineFormat *format = nullptr;
         Result(g.FindRowFormat(Line(rng), &format));
         NoteFormat(format);
     }},
    {"FindLineFormat", 0x9451b2,
     [](cIGZWinGrid &g, Rng &rng) {
         LineFormat *format = nullptr;
         const auto [column, row] = Cell(rng);
         Result(g.FindLineFormat(column, row, &format));
         NoteFormat(format);
     }},
    {"SetCellFont", 0x9477fa,
     [](cIGZWinGrid &g, Rng &rng) {
         const auto [column, row] = Cell(rng);
         Result(g.SetCellFont(column, row, Font(rng)));
     }},
    {"SetCellColor", 0x9475e0,
     [](cIGZWinGrid &g, Rng &rng) {
         const auto [column, row] = Cell(rng);
         const uint32_t index = rng() % 6;
         Result(g.SetCellColor(column, row, index, Color(rng)));
     }},
    {"SetCellWrap", 0x947fdb,
     [](cIGZWinGrid &g, Rng &rng) {
         const auto [column, row] = Cell(rng);
         Result(g.SetCellWrap(column, row, uint8_t(rng() % 2)));
     }},
    {"SetCellAlign", 0x947281,
     [](cIGZWinGrid &g, Rng &rng) {
         const auto [column, row] = Cell(rng);
         const auto across = uint8_t(rng() % 5);
         Result(g.SetCellAlign(column, row, across, uint8_t(rng() % 8)));
     }},
    {"SetCellUnidentified", 0x9474e0,
     [](cIGZWinGrid &g, Rng &rng) {
         const auto [column, row] = Cell(rng);
         const auto unidentified1f = uint8_t(rng());
         Result(g.SetCellUnidentified(column, row, unidentified1f, Color(rng)));
     }},
    // ---- contents ----
    {"GetCellType", 0x94506a,
     [](cIGZWinGrid &g, Rng &rng) {
         uint32_t type = 77;
         const auto [column, row] = Cell(rng);
         Result(g.GetCellType(column, row, &type));
         Note("type", type);
     }},
    {"ClearCell", 0x941630,
     [](cIGZWinGrid &g, Rng &rng) {
         const auto [column, row] = Cell(rng);
         Result(g.ClearCell(column, row));
     }},
    {"ClearCells", 0x941720,
     [](cIGZWinGrid &g, Rng &rng) {
         const int32_t column = Line(rng), row = Line(rng), columns = Small(rng, 0, 3);
         Result(g.ClearCells(column, row, columns, Small(rng, 0, 3)));
     }},
    {"ClearAllCells", 0x9415bc,
     [](cIGZWinGrid &g, Rng &rng) {
         if (rng() % 4) return;
         Result(g.ClearAllCells());
         if (rng() % 2) Result(g.SetCellText(kAppend, kAppend, "first", 0, 0, false)); // where an empty grid appends
     }},
    {"Unidentified105", 0x147110, [](cIGZWinGrid &g, Rng &) { Result(g.Unidentified105(1, 2, 3, 4)); }},
    {"DeleteColumns", 0x941e78,
     [](cIGZWinGrid &g, Rng &rng) {
         const int32_t first = Small(rng, 0, kLast), count = Small(rng, -1, 3);
         Result(g.DeleteColumns(first, count, rng() % 7));
     }},
    {"DeleteRows", 0x941fb8,
     [](cIGZWinGrid &g, Rng &rng) {
         const int32_t first = Small(rng, 0, kLast), count = Small(rng, -1, 3);
         Result(g.DeleteRows(first, count, rng() % 7));
     }},
    {"MoveColumns", 0x941ac7,
     [](cIGZWinGrid &g, Rng &rng) {
         const int32_t from = Small(rng, 0, kLast), to = Small(rng, 0, kLast), count = Small(rng, 1, 4);
         const bool move = rng() % 2 || !CanCopy();
         Result(g.MoveColumns(from, to, count, move));
     }},
    {"MoveRows", 0x941c7c,
     [](cIGZWinGrid &g, Rng &rng) {
         const int32_t from = Small(rng, 0, kLast), to = Small(rng, 0, kLast), count = Small(rng, 1, 4);
         const bool move = rng() % 2 || !CanCopy();
         Result(g.MoveRows(from, to, count, move));
     }},
    {"GetCellText", 0x944fce,
     [](cIGZWinGrid &g, Rng &rng) {
         cRZString text("before");
         const auto [column, row] = Cell(rng);
         if (HasObject(column, row)) Result(g.GetCellText(column, row, &text));
         Note("text", TextHash(text.mString));
     }},
    {"SetCellText", 0x947b7b,
     [](cIGZWinGrid &g, Rng &rng) {
         const auto [column, row] = rng() % 2 ? Cell(rng) : CellIndex{LineOrAppend(rng), LineOrAppend(rng)};
         const char *const text = rng() % 8 ? Pick(rng, kTexts) : nullptr;
         uint32_t length = rng() % 2 ? 0u : UINT32_MAX;
         if (text && rng() % 3 == 0) length = rng() % uint32_t(std::strlen(text) + 1);
         const uint32_t mode = ShiftMode(rng, column, row);
         const bool editable = rng() % 4 == 0;
         if (HasObject(column, row)) Result(g.SetCellText(column, row, text, length, mode, editable));
     }},
    {"GetCellImage", 0x944a24,
     [](cIGZWinGrid &g, Rng &rng) {
         cIGZLegacyImage *image = nullptr;
         const auto [column, row] = Cell(rng);
         Result(g.GetCellImage(column, row, &image));
         Note("image", drawfx::Ptr(image));
     }},
    {"SetCellImage", 0x947381,
     [](cIGZWinGrid &g, Rng &rng) {
         const int32_t column = LineOrAppend(rng), row = LineOrAppend(rng);
         auto *const image = Maybe<cIGZLegacyImage>(rng, Pick(rng, gImages));
         Result(g.SetCellImage(column, row, image, ShiftMode(rng, column, row)));
     }},
    {"GetCellWindow", 0x94513f,
     [](cIGZWinGrid &g, Rng &rng) {
         cIGZWin *window = nullptr;
         const auto [column, row] = Cell(rng);
         Result(g.GetCellWindow(column, row, &window));
         Note("window", drawfx::Ptr(window));
     }},
    {"SetCellWindow", 0x947e2d,
     [](cIGZWinGrid &g, Rng &rng) {
         const int32_t column = LineOrAppend(rng), row = LineOrAppend(rng);
         auto *const window = rng() % 8 ? reinterpret_cast<cIGZWin *>(&Pick(rng, gChildren)) : nullptr;
         const bool width = rng() % 2, height = rng() % 2;
         Result(g.SetCellWindow(column, row, window, width, height, ShiftMode(rng, column, row)));
     }},
    {"FindCellWindow", 0x945f74,
     [](cIGZWinGrid &g, Rng &rng) {
         int32_t column = 77, row = 78;
         auto *const window = rng() % 2 ? reinterpret_cast<cIGZWin *>(&Pick(rng, gChildren)) : nullptr;
         const uint32_t id = 0x100 + rng() % kWindows;
         int32_t *const rowOut = rng() % 4 ? &row : nullptr;
         Result(g.FindCellWindow(window, id, rng() % 4 ? &column : nullptr, rowOut));
         NoteCell(column, row);
     }},
    {"FitColumnsToWindows", 0x946cd4,
     [](cIGZWinGrid &g, Rng &rng) {
         const int32_t first = Small(rng, 0, kLast);
         g.FitColumnsToWindows(first, Small(rng, 0, 4));
     }},
    // ---- user data ----
    {"SetCellData", 0x9476d4,
     [](cIGZWinGrid &g, Rng &rng) {
         const auto [column, row] = Cell(rng);
         Result(g.SetCellData(column, row, Object(rng)));
     }},
    {"GetCellData", 0x944ade,
     [](cIGZWinGrid &g, Rng &rng) {
         const auto [column, row] = Cell(rng);
         Note("data", drawfx::Ptr(g.GetCellData(column, row)));
     }},
    {"SetColumnData", 0x9480c5,
     [](cIGZWinGrid &g, Rng &rng) {
         const int32_t column = Line(rng);
         Result(g.SetColumnData(column, Object(rng)));
     }},
    {"GetColumnData", 0x9451e3, [](cIGZWinGrid &g, Rng &rng) { Note("data", drawfx::Ptr(g.GetColumnData(Line(rng)))); }},
    {"SetRowData", 0x948a08,
     [](cIGZWinGrid &g, Rng &rng) {
         const int32_t row = Line(rng);
         Result(g.SetRowData(row, Object(rng)));
     }},
    {"GetRowData", 0x945805, [](cIGZWinGrid &g, Rng &rng) { Note("data", drawfx::Ptr(g.GetRowData(Line(rng)))); }},
    {"SetGridData", 0x948722, [](cIGZWinGrid &g, Rng &rng) { g.SetGridData(Object(rng)); }},
    {"GetGridData", 0x9453f9, [](cIGZWinGrid &g, Rng &) { Note("data", drawfx::Ptr(g.GetGridData())); }},
    {"GetCellObject", 0x944b0f,
     [](cIGZWinGrid &g, Rng &rng) {
         void *out = nullptr;
         const auto [column, row] = Cell(rng);
         Result(g.GetCellObject(column, row, 0x700 + rng() % 4, &out));
         Note("object", drawfx::Ptr(out));
     }},
    {"SetCellObject", 0x947772,
     [](cIGZWinGrid &g, Rng &rng) {
         const auto [column, row] = Cell(rng);
         Result(g.SetCellObject(column, row, static_cast<cIGZUnknown *>(Object(rng))));
     }},
    {"GetGridObject", 0x945400,
     [](cIGZWinGrid &g, Rng &rng) {
         void *out = nullptr;
         Result(g.GetGridObject(0x700 + rng() % 4, &out));
         Note("object", drawfx::Ptr(out));
     }},
    {"SetGridObject", 0x948738, [](cIGZWinGrid &g, Rng &rng) { Result(g.SetGridObject(static_cast<cIGZUnknown *>(Object(rng)))); }},
    // ---- the rest ----
    {"FindText", 0x942dbe,
     [](cIGZWinGrid &g, Rng &rng) {
         int32_t column = 77, row = 78;
         const char *const text = rng() % 8 ? Pick(rng, kTexts) : nullptr;
         uint32_t length = rng() % 2 ? 0u : UINT32_MAX;
         if (text && rng() % 3 == 0) length = rng() % uint32_t(std::strlen(text) + 1);
         const int32_t firstColumn = Small(rng, 0, 4), firstRow = Small(rng, 0, 4);
         const int32_t columns = rng() % 2 ? kAppend : Small(rng, 0, 4), rows = rng() % 2 ? kAppend : Small(rng, 0, 4);
         const bool whole = rng() % 3 == 0;
         const cGZRect cells = {firstColumn, firstRow, columns == kAppend ? kAppend : firstColumn + columns,
                                rows == kAppend ? kAppend : firstRow + rows};
         if (text && !G().mContents.mLines.empty() && !HasText(text, length, cells, whole)) return;
         Result(g.FindText(text, length, firstColumn, columns, firstRow, rows, &column, &row, whole));
         NoteCell(column, row);
     }},
    {"SetDrawHook", 0x9489d9, [](cIGZWinGrid &g, Rng &rng) { Result(g.SetDrawHook(Maybe<cIGZMessageTarget>(rng, gHook))); }},
    {"GetDrawTarget", 0x94494b,
     [](cIGZWinGrid &g, Rng &) {
         cIGZBuffer *buffer = nullptr;
         cGZRect area{};
         Result(g.GetDrawTarget(&buffer, &area));
         Note("buffer", drawfx::Ptr(buffer));
         NoteRect(area);
     }},
    {"SetVerticalScrollImage", 0x948b6c,
     [](cIGZWinGrid &g, Rng &rng) { Result(g.SetVerticalScrollImage(Maybe<cIGZLegacyImage>(rng, Pick(rng, gImages)), 3)); }},
    {"SetHorizontalScrollImage", 0x948afc,
     [](cIGZWinGrid &g, Rng &rng) { Result(g.SetHorizontalScrollImage(Maybe<cIGZLegacyImage>(rng, Pick(rng, gImages)), 3)); }},
    {"SetEventSound", 0x949236,
     [](cIGZWinGrid &g, Rng &rng) {
         const int32_t event = Small(rng, 0, 4);
         Result(g.SetEventSound(event, rng() % 3));
     }},
    {"PlayEventSound", 0x9448da,
     [](cIGZWinGrid &g, Rng &rng) {
         for (uint32_t event = rng() % 2; event < 3; ++event) Result(g.PlayEventSound(event));
     }},
    {"GetContents", 0x945520,
     [](cIGZWinGrid &g, Rng &) {
         ContentMatrix *contents = nullptr;
         Result(g.GetContents(&contents));
         Note("contents", drawfx::Ptr(contents));
     }},
};

void PutAnything(Rng &rng, int32_t column, int32_t row, int &windows)
{
    const uint32_t kind = rng() % 8;
    if (kind == 0) {
        Face().SetCellImage(column, row, reinterpret_cast<cIGZLegacyImage *>(&gImages[rng() % 2]), 0);
    } else if (kind == 1 && windows < kWindows) {
        auto *const window = reinterpret_cast<cIGZWin *>(&gChildren[windows++]);
        Face().SetCellWindow(column, row, window, true, true, 0);
    } else {
        Face().SetCellText(column, row, Pick(rng, kTexts), 0, 0, false);
    }
}

// A grid with an area, and half the time activated, as every sequence starts.
void Start(Case &c)
{
    Construct(c, c.rng() % 3 ? Grid::kDefaultFlags : c.rng() & 0x1fffff);
    G().mTargetBuffer = reinterpret_cast<cIGZBuffer *>(&gTarget);
    G().mDrawContext = reinterpret_cast<cIGZDrawContext *>(&gContext);
    G().mRefCount = 2;
    if (c.rng() % 2) (c.rng() % 2 ? G().mVerticalScrollImageRect : G().mHorizontalScrollImageRect) = {3, 5, 20, 30};
    Face().SetArea(0, 0, Small(c.rng, 60, 300), Small(c.rng, 60, 200));
    if (c.rng() % 2) Face().Activate();
}
void Finish(const Case &c)
{
    Destroy(c);
    NoteState(c.verbose, false);
}

} // namespace

// ---------------------------------------------------------------------------------------------------------
// Construction and destruction

DIFF_TEST(GZWinGrid_Construct, 0x940ae3)
{
    const void *tables[2][2] = {};
    Compare(ctx, "constructor", 60, [&](Case &c) {
        Construct(c, c.rng());
        tables[!c.orig][0] = VptrOf(gBlock);
        tables[!c.orig][1] = VptrOf(gBlock + 4);
        NoteState(c.verbose, true);
        Finish(c);
    });
    if (!vtpair::Same(tables[0][0], tables[1][0])) ctx.Fail("the grid's own vtable is not 0xe557d0's pair");
    if (!vtpair::Same(tables[0][1], tables[1][1])) ctx.Fail("the window's vtable is not 0xe55a24's pair");
}

DIFF_TEST(GZWinGrid_Create, 0x92f659)
{
    Compare(ctx, "factory", 10, [&](Case &c) {
        void *const made = c.orig ? c.ctx.Original<void *(__cdecl *)()>(kFactory)() : static_cast<void *>(Grid::Create());
        uint8_t *const block = gBlock;
        gBlock = static_cast<uint8_t *>(made);
        KnowWindows(true);
        drawfx::AddRange(gBlock, sizeof(Grid), 0x79000000);
        const Grid &g = G();
        Note("what the flags decide", {g.mGridFlags, uint32_t(g.mColumnCount), uint32_t(g.mDefaultColumnWidth), g.mRefCount});
        Note("its window", drawfx::Ptr(Face().GetWindow()));
        Finish(c);
        ::operator delete(made);
        gBlock = block;
    });
}

// The last Release (0x946ae8) and the deleting destructor (0x941038, the window's slot 170) take the grid down and free it.
DIFF_TEST(GZWinGrid_LastRelease, 0x941038)
{
    Scope scope;
    shape::DeleteRecorder deletes;
    for (uint32_t seed = 0; seed < 60; ++seed) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            bool freed = true;
            auto out = drawfx::Side(
                [&] {
                    gBlock = static_cast<uint8_t *>(::operator new(sizeof(Grid)));
                    BuildWorld(seed);
                },
                [&] {
                    Case c{ctx, side == 0, Rng(seed)};
                    Start(c);
                    for (int i = 0; i < 4; ++i) Face().SetCellText(i, i, "text", 0, 0, false);
                    Face().SetCellWindow(5, 1, reinterpret_cast<cIGZWin *>(&gChildren[0]), true, true, 0);
                    G().mRefCount = seed % 3; // 0 goes like 1
                    if (seed % 3 == 2) Note("left", Face().Release());
                    void *const block = gBlock;
                    const bool onlyDestroyed = seed % 5 == 0;
                    deletes.Begin();
                    if (onlyDestroyed) static_cast<cGZWin &>(Window()).~cGZWin(); // slot 170 without the flag to free
                    else if (seed % 2) Note("left", Face().Release());
                    else Note("left", Window().Release());
                    deletes.End();
                    freed = deletes.Deleted(block) == !onlyDestroyed;
                    if (!onlyDestroyed) freed = freed && deletes.Is(deletes.Count() - 1, block, sizeof(Grid));
                    deletes.Release();
                    if (onlyDestroyed) ::operator delete(block);
                    NoteState(false, false);
                });
            if (!freed) ctx.Fail("last release seed %u: %s: the block is not what is freed last", seed, side ? "ours" : "original");
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "last release", seed, errors)) return;
    }
}

// ---------------------------------------------------------------------------------------------------------
// The interface

DIFF_TEST(GZWinGrid_Slots, 0x9467ee)
{
    Compare(ctx, "slots", 2500, [&](Case &c) {
        Start(c);
        // Something to work on, then anything.
        int windows = 0;
        for (int i = 0; i < 9; ++i) {
            const int32_t column = Small(c.rng, 0, kLast), row = Small(c.rng, 0, kLast);
            PutAnything(c.rng, column, row, windows);
        }
        for (int i = 0; i < 45; ++i) {
            const Operation &operation = Pick(c.rng, kOperations);
            Note(operation.name, {kOperation, operation.rva});
            // As a grid that was drawn or laid out since: a request for either shows again.
            if (c.rng() % 2) G().mRedrawRequested = false;
            if (c.rng() % 4 == 0) G().mLayoutDirty = false;
            operation.run(Face(), c.rng);
            NoteState(c.verbose, true);
        }
        Finish(c);
    });
}

// The windows of cells and the scrollbars as the grid's children: a child once it is put in (0x94278d, 0x941216), and no
// more once its cell is cleared (0x942804), the scrollbars go (0x946c4c) or the grid is torn down; never a child where the
// manager does not know the window, or the window refuses.
DIFF_TEST(GZWinGrid_AdoptedWindows, 0x947e2d)
{
    // Through 0x94278d (AddChildWindow), 0x942804 (RemoveChildWindow), 0x941216 (CreateScrollbars) and 0x946c4c
    // (DestroyScrollbars), with cGZWin's own InsertChild, RemoveChild and DestroyWindow under them.
    // testselect: src/gz/cGZWinGridHelpers.cpp
    enum { kTaken, kUnknown, kKeepsParent, kInactive };
    Compare(ctx, "child windows", 48, [&](Case &c) {
        const uint32_t which = c.rng() % 4;
        Fake &window = gChildren[c.rng() % kWindows];
        KnowWindows(which != kUnknown);
        for (Fake *refusing : {&window, &gBarWindows[0], &gBarWindows[1]}) {
            refusing->Returns(12, uint32_t(which != kKeepsParent));
            refusing->Returns(4, uint32_t(which != kInactive));
        }
        Start(c);
        Face().Activate();
        const auto &children = G().mChildren->windows;
        const auto expect = [&](const char *when, Fake &of, bool child) {
            const bool is = std::ranges::count(children, P(&of), [](const ifaces::cIGZWin *w) { return P(w); }) == 1;
            Note(when, {is, uint32_t(of.refs)});
            if (is != child || (of.value[0] == P(gBlock + 4)) != child)
                ctx.Fail("child windows: %s, the %s's window is%s a child", when, c.orig ? "original" : "grid", is ? "" : " not");
        };
        Face().SetGridFlags(0);
        Face().LayOutNow();
        Face().SetCellWindow(2, 1, reinterpret_cast<cIGZWin *>(&window), true, true, 0);
        expect("put in a cell", window, which == kTaken);
        // More columns and rows than the area holds: a scrollbar for either.
        Face().SetGridFlags(Grid::kVerticalScroll | Grid::kHorizontalScroll | Grid::kFixedColumns | Grid::kFixedRows);
        Face().SetCounts(60, 60);
        Face().LayOutNow();
        for (Fake &bar : gBarWindows) expect("scrollbars made", bar, which == kTaken);
        NoteState(c.verbose, true);
        Face().SetGridFlags(0);
        Face().LayOutNow();
        for (Fake &bar : gBarWindows) expect("scrollbars gone", bar, false);
        Face().ClearCell(2, 1);
        expect("cell cleared", window, false);
        Face().SetCellWindow(1, 1, reinterpret_cast<cIGZWin *>(&window), false, false, 0);
        expect("in another cell", window, which == kTaken);
        NoteState(c.verbose, true);
        Finish(c);
        Note("window's references", uint32_t(window.refs));
        if (window.value[0]) ctx.Fail("child windows: a window has a grid that is gone for its parent");
    });
}

// ---------------------------------------------------------------------------------------------------------
// Sorting

namespace {

// A caller's own order: by length, asked with what the grid holds.
int __cdecl ByLength(const CellContent *a, const CellContent *b)
{
    Note("asked", {uint32_t(a->mRow), uint32_t(b->mRow), uint32_t(a->mColumn), uint32_t(b->mColumn)});
    const auto length = [](const CellContent *content) {
        return content->mType == CellContent::kText ? int(content->mText->mString.size()) : -1;
    };
    return length(a) - length(b);
}

} // namespace

// 0x94934c, 0x949703, with 0x941e31 (the order of texts) for no order of the caller's.
DIFF_TEST(GZWinGrid_Sort, 0x94934c)
{
    Compare(ctx, "sort", 700, [&](Case &c) {
        Rng &rng = c.rng;
        Start(c);
        cIGZWinGrid &g = Face();
        g.SetCounts(-1, -1);
        const bool rows = rng() % 2; // sorted: the rows by a column, or the columns by a row
        const int32_t key = Small(rng, 0, 3), lines = rng() % 4 ? Small(rng, 0, 6) : 0;
        const auto at = [&](int32_t line, int32_t across) { return rows ? CellIndex{across, line} : CellIndex{line, across}; };
        int windows = 0;
        for (int32_t line = lines == 0 ? Small(rng, 0, 1) : 0; line < lines + 2; ++line)
            for (int32_t across = 0; across < 5; ++across) {
                if (across == key ? line >= lines : rng() % 2) continue;
                const CellIndex cell = at(line, across);
                PutAnything(rng, cell.column, cell.row, windows);
                if (rng() % 5 == 0) g.SetCellColor(cell.column, cell.row, 1, rng());
            }
        g.SetSelectionRules(2, 9);
        for (int i = 0; i < 4; ++i) {
            const CellIndex cell = at(Small(rng, 0, lines + 3), rng() % 2 ? key : Small(rng, 0, 4));
            g.SetCellSelected(cell.column, cell.row, true);
        }
        if (rng() % 2) g.SetRowHeight(0, 3, 12);
        if (rng() % 4) G().SetRowAutoHeight(0, 3, 15); // as the layout measures them
        G().mLayoutDirty = false;
        for (int i = 0; i < 2; ++i) {
            const int32_t order = Small(rng, 0, 2);
            const bool whole = rng() % 2;
            const auto compare = rng() % 3 ? nullptr : &ByLength;
            if (rows) g.SortRows(key, order, whole, compare);
            else g.SortColumns(key, order, whole, compare);
            NoteState(c.verbose, true);
        }
        Finish(c);
    });
}

DIFF_TEST(GZWinGrid_CompareTexts, 0x941e31)
{
    auto *const orig = ctx.Original<int(__cdecl *)(const CellContent *, const CellContent *)>(0x941e31);
    cRZString texts[] = {cRZString("one"), cRZString("ONE"), cRZString("two"), cRZString(""), cRZString("one more")};
    for (uint32_t aType : {0u, 1u, 2u, 4u})
        for (uint32_t bType : {1u, 2u, 4u})
            for (size_t a = 0; a <= std::size(texts); ++a)
                for (size_t b = 0; b <= std::size(texts); ++b) {
                    const CellContent first(aType, 0, 0, a < std::size(texts) ? &texts[a] : nullptr, nullptr, nullptr);
                    const CellContent second(bType, 0, 1, b < std::size(texts) ? &texts[b] : nullptr, nullptr, nullptr);
                    const int theirs = orig(&first, &second), ours = Grid::CompareTexts(&first, &second);
                    ++ctx.cases;
                    if ((theirs > 0) - (theirs < 0) != (ours > 0) - (ours < 0))
                        ctx.Fail("types %u %u texts %zu %zu: orig %d ours %d", aType, bType, a, b, theirs, ours);
                }
}

// ---------------------------------------------------------------------------------------------------------
// Ours alone, where the original has undefined behaviour

namespace {

template <class Run> void Ours(difftest::Context &ctx, Run &&run)
{
    Scope scope;
    BuildWorld(1);
    Case c{ctx, false, Rng(1)};
    Construct(c, Grid::kDefaultFlags);
    run();
    ++ctx.cases;
    Destroy(c);
    for (const std::string &e : drawfx::gErrors) ctx.Fail("%s", e.c_str());
    drawfx::gErrors.clear();
}

} // namespace

// The original (0x940fa3) takes the row numbers 1, 4 and 6 for indices of three contents.
DIFF_TEST(GZWinGrid_SortWithGaps, 0x949703)
{
    drawfx::ResetAll();
    Ours(ctx, [&] {
        cIGZWinGrid &g = Face();
        const struct {
            int32_t line;
            const char *text;
        } kCells[] = {{1, "c"}, {4, "a"}, {6, "b"}};
        for (const auto &cell : kCells) {
            g.SetCellText(2, cell.line, cell.text, 0, 0, false);
            g.SetCellText(cell.line + 10, 9, cell.text, 0, 0, false);
        }
        g.SetCellText(3, 5, "beside a gap", 0, 0, false);
        g.SortRows(2, 0, true, nullptr);
        g.SortColumns(9, 0, false, nullptr);
        const auto is = [&](int32_t column, int32_t row, const char *text) {
            cRZString held;
            if (!g.GetCellText(column, row, &held) || held.mString != text)
                ctx.Fail("cell %d, %d holds \"%s\", not \"%s\"", column, row, held.mString.c_str(), text);
        };
        is(2, 0, "a");
        is(2, 1, "b");
        is(2, 2, "c");
        is(3, 3, "beside a gap"); // the next row free behind the sorted ones
    });
}

// An image put behind the last cell takes the window there along (0x9460ee), and over it.
DIFF_TEST(GZWinGrid_WindowInTheWay, 0x9465ba)
{
    drawfx::ResetAll();
    Ours(ctx, [&] {
        cIGZWinGrid &g = Face();
        g.SetArea(0, 0, 300, 200);
        g.Activate();
        g.SetCellWindow(2, 1, reinterpret_cast<cIGZWin *>(&gChildren[0]), true, true, 0);
        g.SetCellImage(2, 2, reinterpret_cast<cIGZLegacyImage *>(&gImages[0]), Grid::kInsertDown);
        g.LayOutNow(); // the image has no slot of a window
        uint32_t type = 0;
        if (!g.GetCellType(2, 2, &type) || type != CellContent::kImage) ctx.Fail("cell 2, 2 holds %u", type);
    });
}

DIFF_TEST(GZWinGrid_FindNothing, 0x942dbe)
{
    drawfx::ResetAll();
    Ours(ctx, [&] {
        Face().SetCellText(1, 2, "one", 0, 0, false);
        Face().SetCellText(3, 4, "two", 0, 0, false);
        int32_t column = 77, row = 78;
        if (Face().FindText("three", 0, 0, kAppend, 0, kAppend, &column, &row, false) || column != 77 || row != 78)
            ctx.Fail("found what is not there at %d, %d", column, row);
    });
}

// A window moved over a text leaves its cell with a content without object (0x9419c9), which the original reads.
DIFF_TEST(GZWinGrid_ContentsWithoutObject, 0x944fce)
{
    drawfx::ResetAll();
    Ours(ctx, [&] {
        cIGZWinGrid &g = Face();
        for (const uint32_t type : {uint32_t(CellContent::kText), uint32_t(CellContent::kWindow)}) {
            const int32_t row = int32_t(type);
            auto *content = new CellContent(type, 0, row, nullptr, nullptr, nullptr);
            G().mContents.Set(0, row, &content, nullptr);
            cRZString text("before");
            if (g.GetCellText(0, row, &text) || text.mString != "before") ctx.Fail("type %u: a text out of nothing", type);
        }
        auto *image = new CellContent(CellContent::kImage, 5, 5, nullptr, nullptr, nullptr);
        G().mContents.Set(5, 5, &image, nullptr);
        g.ClearCell(5, 5);
        if (!g.SetCellText(0, CellContent::kWindow, "now", 0, 0, true)) ctx.Fail("no text edit");
        cIGZWin *window = nullptr;
        if (!g.GetCellWindow(0, CellContent::kWindow, &window) || P(window) != P(&gEditWindow)) ctx.Fail("no text edit in the cell");
    });
}
