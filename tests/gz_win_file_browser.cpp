// Differential tests for cGZWinFileBrowser slice 1 (src/gz/cGZWinFileBrowserImages.size.cpp, cGZWinFileBrowserHelpers.size.cpp):
// the pictures the browser draws for itself, the records of its lists and its other helpers. The shapes of the CD drive's icon
// alone are in gz_win_file_browser_shapes.cpp.
// fakes: cIGZWinFileBrowser, cIGZWin, cIGZBuffer, cIGZGraphicSystem, cIGZCOM, cIGZWinCtrlMgr, cIGZFont, cIGZWinGrid,
// cIGZWinTextEdit
//
// The browser is a 0x418-byte block whose two interfaces answer through drawfx fakes: its own slots 12 and 13 and the window's
// 105 and 121 are logged. Each case runs on the original and on ours from the same block; the calls, the results, the pixels
// and the block afterwards are compared. The COM registry (0x1ae18d) is stood in for on both sides, as are the game's
// operator new and delete (0x824632, 0x824624, 0x82540f); GetLogicalDriveStringsA and GetDriveTypeA are scripted.
//
// What the comparison leaves out:
// - 0x1c3847 (SplitPathParts): the parts' bytes behind the end of their text, and all parts when it fails. The original
//   copies a part before it looks at its length (0x1c38fb, 0x1c390a) and writes a second zero behind a slash it adds
//   (0x1c392b, 0x1c3994). Its three callers (0x966305, 0x968722, 0x968a51) read as many parts as it counts, which is none
//   after a failure (0x1c39af), as C strings (0x96631e, 0x96874a).
// - The bytes of a destroyed record (0x9626b2, 0x962593, 0x9625bf): the blocks freed are compared.
//
// Preconditions:
// - 0x1c3847: a part of the path is shorter than the room of a part (0x104): the original copies it whole (0x1c38fb), over the
//   next part or past the end of the last. GZWinFileBrowser_LongParts checks ours with longer ones.
// - 0x965acf (FitText): a font does not take more characters than it is given (0x965bee erases from there; std::string throws).
#define NOMINMAX
#include "gz_win_file_browser_fx.h"

#include "gz/cGZWinFileBrowser.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFont.h"
#include "rz/StaticGetters.h"

#include <windows.h>

#include <iterator>
#include <list>
#include <memory>

namespace {

using namespace filebrowserfx;
using Browser = cGZWinFileBrowser;

// ---- the fakes ----

constexpr auto kFaceSlots = Table<128>({{12, Of(2, "SetIcon", "ua")}, {13, Of(2, "SetButtonImage", "ua")}});
constexpr Iface kFace{"cIGZWinFileBrowser", 128, kFaceSlots.data(), false, kTestTable};
constexpr auto kWinSlots = Table<173>({{105, Of(0, "Invalidate", "")}, {121, Of(3, "ConvertRGBToNative", "bbb")}});
constexpr Iface kWin{"cIGZWin", 173, kWinSlots.data(), false, kTestTable};
constexpr auto kGraphicsSlots = Table<4>({{3, Of(1, "CreateBuffer", "W0")}});
constexpr Iface kGraphics{"cIGZGraphicSystem", 4, kGraphicsSlots.data(), false, kTestTable};
constexpr auto kRegistrySlots = Table<4>({{3, Of(3, "GetClassObject", "uuW0")}});
constexpr Iface kRegistry{"cIGZCOM", 4, kRegistrySlots.data(), false, kTestTable};
constexpr auto kControlsSlots = Table<36>({{7, Of(1, "GetImage", "u")}, {35, Of(1, "GetText", "u")}});
constexpr Iface kControls{"cIGZWinCtrlMgr", 36, kControlsSlots.data(), false, kTestTable};
constexpr auto kFontSlots = Table<49>({{42, Of(4, "FitChars", "suua")}, {48, Of(3, "GetExtent", "suW0")}});
constexpr Iface kFont{"cIGZFont", 49, kFontSlots.data(), false, kTestTable};
constexpr auto kGridSlots = Table<118>({{56, Of(1, "GetCellBounds", "W0")}, {117, Of(3, "GetCellText", "uuS")}});
constexpr Iface kGrid{"cIGZWinGrid", 118, kGridSlots.data(), false, kTestTable};
constexpr auto kEditSlots = Table<49>({{48, Of(0, "GetInitialValue", "")}});
constexpr Iface kEdit{"cIGZWinTextEdit", 49, kEditSlots.data(), false, kTestTable};

// ---- the world ----

constexpr uint32_t kGraphicSystemCell = 0x10f51a4, kControlsCell = 0x10f51b0, kFrameworkCell = 0x10c9378;

alignas(8) uint8_t gBlock[sizeof(Browser)];
Browser &B() { return *reinterpret_cast<Browser *>(gBlock); }
void *Primary() { return gBlock; }
void *Window() { return gBlock + 4; }

Fake gFace, gWin, gGraphics, gRegistry, gControls, gFont, gGrid, gEdit;
BufferFake gNew, gOther, gStrip; // the buffer that is made, one that was there before, the control manager's image

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }
void __cdecl GameFree(void *p) { ::operator delete(p); }
cIGZCOM *__cdecl Registry() { return reinterpret_cast<cIGZCOM *>(&gRegistry); }

struct Services {
    shape::CodePatch news{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch deletes{0x824624, shape::CodeOf(&GameDelete)};
    shape::CodePatch frees{0x82540f, shape::CodeOf(&GameFree)};
    shape::StandIn registry{0x1ae18d, &GZCOM, &Registry};
    drawfx::Cells cells;
    Services() { cells.Set(kFrameworkCell, 0u); }
};

template <class Fn, class... Args> auto Orig(difftest::Context &ctx, uint32_t rva, void *self, Args... args)
{
    using Method = Fn(__thiscall *)(void *, Args...);
    return ctx.Original<Method>(rva)(self, args...);
}

void NoteText(const char *label, const std::string &text)
{
    Note(label, uint32_t(text.size()));
    for (size_t at = 0; at < text.size(); at += 4) {
        uint32_t word = 0;
        std::memcpy(&word, text.data() + at, std::min<size_t>(4, text.size() - at));
        Note(label, word);
    }
}

// Runs a case on both sides and compares the logs.
template <class Build, class Run>
bool SameRuns(difftest::Context &ctx, const char *what, uint32_t seed, Build &&build, Run &&run)
{
    auto orig = drawfx::Side([&] { build(); }, [&] { run(true); });
    auto ours = drawfx::Side([&] { build(); }, [&] { run(false); });
    ours.second.insert(ours.second.end(), orig.second.begin(), orig.second.end());
    return drawfx::Same(ctx, orig.first, ours.first, what, seed, ours.second);
}

void BuildBrowser()
{
    std::memset(gBlock, 0x5c, sizeof gBlock);
    gFace.Reset<kFace>(1);
    gWin.Reset<kWin>(2);
    gFace.Embed(Primary());
    gWin.Embed(Window());
    gWin.On(121, [](Fake &, const uint32_t *a) { return (a[0] & 0xff) << 16 | (a[1] & 0xff) << 8 | (a[2] & 0xff) | 0xc3000000u; });
}

// ---- the pictures ----

struct BufferSource {
    uint32_t registry; // 0: none, 1: a buffer, 2: none, but says so
    uint32_t graphics; // 0: no graphics system, 1: a buffer, 2: none
    bool init;
    uint32_t failingLocks;
};

uint32_t gRegistryAnswer, gGraphicsAnswer;

void BuildPictures(drawfx::Cells &cells, const BufferSource &from, bool controls, bool image)
{
    BuildBrowser();
    gNew.Reset(3, 100, 40);
    gOther.Reset(4, 100, 40);
    gStrip.Reset(5, 126, 17);
    gNew.failingLocks = from.failingLocks;
    gNew.fake.Returns(3, Bool(from.init));
    gRegistry.Reset<kRegistry>(6);
    gGraphics.Reset<kGraphics>(7);
    gControls.Reset<kControls>(8);
    gRegistryAnswer = from.registry;
    gGraphicsAnswer = from.graphics;
    gRegistry.On(3, [](Fake &, const uint32_t *a) {
        if (gRegistryAnswer == 1) *At<void *>(a[2]) = &gNew.fake;
        return Bool(gRegistryAnswer != 0);
    });
    gGraphics.On(3, [](Fake &, const uint32_t *a) {
        if (gGraphicsAnswer == 1) *At<void *>(a[0]) = &gNew.fake;
        return Bool(gGraphicsAnswer == 1);
    });
    gControls.Returns(7, image ? &gStrip.fake : nullptr);
    cells.Set(kGraphicSystemCell, from.graphics ? &gGraphics : nullptr);
    cells.Set(kControlsCell, controls ? &gControls : nullptr);
}

void NotePixels(const Pixels &pixels)
{
    uint32_t hash = 2166136261u;
    for (uint16_t pixel : pixels.memory) hash = (hash ^ pixel) * 16777619u;
    Note("pixels", hash);
}

BufferSource RandomSource(std::mt19937 &rng)
{
    const bool plain = rng() % 2;
    return {plain ? 1u : rng() % 3, plain ? 1u : rng() % 3, plain || rng() % 4 != 0, rng() % 2 ? 0u : rng() & rng()};
}

} // namespace

DIFF_TEST(GZWinFileBrowser_DrawListIcon, 0x96428b)
{
    Services services;
    for (uint32_t seed = 0; seed < 900; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t icon = seed % 9 == 8 ? rng() : seed % 9; // 7 and up: none
        const cGZRect area = {Small(rng, -3, 3), Small(rng, -3, 3), Small(rng, 10, 20), Small(rng, 10, 20)};
        const uint32_t failing = seed < 9 ? 0 : seed < 100 ? 1u << (seed / 9 - 1) : rng() & rng();
        const bool same = SameRuns(
            ctx, "DrawListIcon", seed,
            [&] {
                BuildBrowser();
                gNew.Reset(3, 18, 17, int32_t(seed % 3));
                gNew.failingLocks = failing;
            },
            [&](bool orig) {
                cIGZBuffer *const buffer = seed % 50 == 49 ? nullptr : gNew.Face();
                const cGZRect *const at = seed % 7 == 6 ? nullptr : &area;
                Note("result", orig ? Orig<bool>(ctx, 0x96428b, Primary(), icon, buffer, at) : B().DrawListIcon(icon, buffer, at));
                NotePixels(gNew.pixels);
            });
        if (!same) return;
    }
}

DIFF_TEST(GZWinFileBrowser_CreateListIcon, 0x966e6d)
{
    Services services;
    for (uint32_t seed = 0; seed < 900; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t icon = seed % 9;
        const BufferSource from = RandomSource(rng);
        const bool controls = rng() % 4 != 0, image = rng() % 3 != 0;
        const bool same = SameRuns(
            ctx, "CreateListIcon", seed, [&] { BuildPictures(services.cells, from, controls, image); },
            [&](bool orig) {
                Note("result", orig ? Orig<bool>(ctx, 0x966e6d, Primary(), icon) : B().CreateListIcon(icon));
                Note("references", {uint32_t(gNew.fake.refs), uint32_t(gStrip.fake.refs)});
                NotePixels(gNew.pixels);
            });
        if (!same) return;
    }
}

DIFF_TEST(GZWinFileBrowser_CreateButtonStrip, 0x9639d8)
{
    Services services;
    for (uint32_t seed = 0; seed < 900; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t button = seed % 6 == 5 ? rng() : seed % 6;
        const BufferSource from = RandomSource(rng);
        const bool before = rng() % 4 == 0; // the caller's pointer is not null
        const bool same = SameRuns(
            ctx, "CreateButtonStrip", seed, [&] { BuildPictures(services.cells, from, false, false); },
            [&](bool orig) {
                cIGZBuffer *out = before ? gOther.Face() : nullptr;
                Note("result", orig ? Orig<bool>(ctx, 0x9639d8, Primary(), button, &out) : B().CreateButtonStrip(button, &out));
                Note("strip", drawfx::Ptr(out));
                Note("references", {uint32_t(gNew.fake.refs), uint32_t(gOther.fake.refs)});
            });
        if (!same) return;
    }
}

DIFF_TEST(GZWinFileBrowser_CreateArrowStrip, 0x963877)
{
    Services services;
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed);
        const BufferSource from = RandomSource(rng);
        const bool before = rng() % 4 == 0;
        const bool same = SameRuns(
            ctx, "CreateArrowStrip", seed, [&] { BuildPictures(services.cells, from, false, false); },
            [&](bool orig) {
                cIGZBuffer *out = before ? gOther.Face() : nullptr;
                Note("result", orig ? Orig<bool>(ctx, 0x963877, Primary(), &out) : B().CreateArrowStrip(&out));
                Note("strip", drawfx::Ptr(out));
                Note("references", {uint32_t(gNew.fake.refs), uint32_t(gOther.fake.refs)});
            });
        if (!same) return;
    }
}

// ---- texts and paths ----

DIFF_TEST(GZWinFileBrowser_FitText, 0x965acf)
{
    Services services;
    static const char *const kTexts[] = {"", "a", "name.package", "a name with spaces      and more of it.txt", "   ", "x \t\r\n y"};
    static uint32_t charWidth, extentLeft;
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 rng(seed);
        const std::string start = kTexts[rng() % std::size(kTexts)];
        const int32_t width = Small(rng, -5, 60);
        const uint32_t ellipsisKind = rng() % 4; // 0: the control manager's, 1: an empty one, 2: it has none, 3: no manager
        cRZString ellipsis(ellipsisKind == 1 ? "" : rng() % 2 ? "~" : "a longer ellipsis");
        charWidth = 1 + rng() % 5;
        extentLeft = rng() % 4;
        const bool noFont = seed % 40 == 39;
        const bool same = SameRuns(
            ctx, "FitText", seed,
            [&] {
                gFont.Reset<kFont>(1);
                gControls.Reset<kControls>(2);
                gControls.Returns(35, ellipsisKind < 2 ? static_cast<cIGZString *>(&ellipsis) : nullptr);
                services.cells.Set(kControlsCell, ellipsisKind == 3 ? nullptr : &gControls);
                gFont.On(42, [](Fake &, const uint32_t *a) {
                    const int32_t room = int32_t(a[2]);
                    return room <= 0 ? 0u : std::min(uint32_t(room) / charWidth, a[1]);
                });
                gFont.On(48, [](Fake &, const uint32_t *a) {
                    *At<cGZRect>(a[2]) = {int32_t(extentLeft), 3, int32_t(extentLeft + a[1] * charWidth), 14};
                    return 0u;
                });
            },
            [&](bool orig) {
                cRZString text(start.c_str());
                cIGZFont *const font = noFont ? nullptr : reinterpret_cast<cIGZFont *>(&gFont);
                using Fn = void(__cdecl *)(cRZString *, int32_t, cIGZFont *);
                (orig ? ctx.Original<Fn>(0x965acf) : &winfilebrowser::FitText)(&text, width, font);
                NoteText("text", text.mString);
            });
        if (!same) return;
    }
}

namespace {

using winfilebrowser::kPathPartSize;
using SplitFn = bool(__cdecl *)(const char *, char (*)[kPathPartSize], int32_t *);
constexpr int32_t kMostParts = 8;

} // namespace

DIFF_TEST(GZWinFileBrowser_SplitPathParts, 0x1c3847)
{
    static const char *const kPaths[] = {
        "", "\\", "/", "a", "ab", "c:\\", "c:", "c:\\one", "c:\\one\\", "c:\\one\\two\\three\\", "c:/one/two/three", "\\\\server\\share\\",
        "one\\\\two\\", "\\one\\two\\", "/a/b/c/d/e/f/g/h/", "\\\\", "a\\\\", "\\a", "a\\b",
    };
    static char parts[2][kMostParts][kPathPartSize];
    for (uint32_t seed = 0; seed < 6000; ++seed) {
        std::mt19937 rng(seed);
        std::string path;
        int32_t room = Small(rng, 0, kMostParts);
        if (seed < std::size(kPaths) * 9) {
            path = kPaths[seed / 9];
            room = int32_t(seed % 9) - (seed % 9 == 8 ? 9 : 0); // 0 to 7, and -1
        } else {
            for (int32_t part = Small(rng, 0, 9); part > 0; --part) {
                // Some at the longest a part may be, and just past it.
                const int32_t length = rng() % 12 == 0 ? Small(rng, 0xfc, 0x101) : Small(rng, rng() % 8 ? 1 : 0, 12);
                for (int32_t i = 0; i < length; ++i) path += char('a' + rng() % 26);
                if (part > 1 || rng() % 2) path += rng() % 3 ? '\\' : '/';
            }
        }
        int32_t counts[2] = {room, room};
        std::memset(parts, 0x7e, sizeof parts);
        const bool orig = ctx.Original<SplitFn>(0x1c3847)(path.c_str(), parts[0], &counts[0]);
        const bool ours = winfilebrowser::SplitPathParts(path.c_str(), parts[1], &counts[1]);
        ++ctx.cases;
        if (orig != ours || counts[0] != counts[1])
            return ctx.Fail("path %u \"%s\" with room for %d: orig %d with %d parts, ours %d with %d", seed, path.c_str(), room, orig,
                            counts[0], ours, counts[1]);
        for (int32_t i = 0; ours && i < counts[1]; ++i)
            if (std::strcmp(parts[0][i], parts[1][i]) != 0)
                return ctx.Fail("path %u \"%s\" part %d: orig \"%s\" ours \"%s\"", seed, path.c_str(), i, parts[0][i], parts[1][i]);
    }
}

// Ours alone: a part too long for its room is not written anywhere.
DIFF_TEST(GZWinFileBrowser_LongParts, 0x1c3847)
{
    static char parts[2][kPathPartSize];
    for (const size_t length : {0xfeu, 0xffu, 0x104u, 0x400u}) {
        for (const bool first : {false, true}) { // the part at the front of the path, or the one behind it
            const std::string longPart(length, 'x');
            const std::string path = first ? longPart + "\\" : "c:\\" + longPart + "\\";
            std::memset(parts, 0x7e, sizeof parts);
            int32_t count = 1;
            const bool result = winfilebrowser::SplitPathParts(path.c_str(), parts, &count);
            ++ctx.cases;
            const bool fits = first && length <= 0xfe;
            if (result != fits || count != int32_t(fits)) return ctx.Fail("a part of %zu characters: %d, %d parts", length, result, count);
            if (!fits && (parts[0][0] != 0x7e || parts[1][0] != 0x7e)) return ctx.Fail("a part of %zu characters is written", length);
        }
    }
}

// ---- the drives ----

namespace {

std::string gDrives; // with the zero that ends each
bool gNoDrives, gSecondFails;

DWORD WINAPI FakeDriveStrings(DWORD size, char *out)
{
    Note("GetLogicalDriveStrings", size);
    if (!out) return gNoDrives ? 0 : DWORD(gDrives.size() + 1);
    if (gSecondFails) return 0;
    std::memcpy(out, gDrives.c_str(), std::min<size_t>(size, gDrives.size() + 1));
    return DWORD(gDrives.size());
}
UINT WINAPI FakeDriveType(const char *root)
{
    NoteText("GetDriveType", root);
    return UINT(uint8_t(root[0]) + std::strlen(root)) % 8;
}

} // namespace

DIFF_TEST(GZWinFileBrowser_ListDrives, 0x1c5736)
{
    Services services;
    services.cells.Set(0xd9a248, reinterpret_cast<const void *>(&FakeDriveStrings));
    services.cells.Set(0xd9a23c, reinterpret_cast<const void *>(&FakeDriveType));
    using Fn = bool(__cdecl *)(std::list<cRZString> *, std::list<uint32_t> *);
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed);
        gDrives.clear();
        for (uint32_t n = rng() % 12; n > 0; --n) {
            gDrives += rng() % 6 ? char((rng() % 2 ? 'A' : 'a') + rng() % 26) : char(1 + rng() % 255);
            if (rng() % 5) gDrives += ":\\";
            if (rng() % 9 == 0) gDrives += "a much longer name than the short string has room for\\";
            gDrives += '\0';
        }
        gNoDrives = seed % 20 == 19;
        gSecondFails = seed % 20 == 18;
        const bool same = SameRuns(ctx, "ListDrives", seed, [] {}, [&](bool orig) {
            difftest::AllocationCounter heap;
            {
                std::list<cRZString> names(rng() % 3, cRZString("old"));
                std::list<uint32_t> types(2, 77u);
                Note("result", (orig ? ctx.Original<Fn>(0x1c5736) : &winfilebrowser::ListDrives)(&names, &types));
                Note("counts", {uint32_t(names.size()), uint32_t(types.size())});
                for (const cRZString &name : names) NoteText("name", name.mString);
                for (uint32_t type : types) Note("type", type);
            }
            heap.Stop();
            Note("blocks left", uint32_t(heap.Blocks()));
        });
        if (!same) return;
    }
}

// ---- the lists ----

namespace {

const char *const kNames[] = {"", "one.package", "Two", "two", "a file with quite a long name.txt"};
uint32_t gSalt;
int32_t gLastRow;

uint32_t RowHash(uint32_t row) { return (row + 1) * 2654435761u ^ gSalt; }

} // namespace

DIFF_TEST(GZWinFileBrowser_FindFileRow, 0x966094)
{
    Services services;
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed);
        gSalt = rng();
        gLastRow = Small(rng, -4, 12);
        const uint32_t visible = rng() % 8 ? 0x100 | rng() % 255 + 1 : 0x100;
        const int32_t column = Small(rng, -1, 5);
        const bool grid = rng() % 10 != 0;
        // A name that no row has, now and then: all rows are looked at.
        const cRZString name(rng() % 5 ? kNames[rng() % std::size(kNames)] : "nowhere");
        const bool same = SameRuns(
            ctx, "FindFileRow", seed,
            [&] {
                BuildBrowser();
                gGrid.Reset<kGrid>(3);
                gGrid.On(56, [](Fake &, const uint32_t *a) {
                    *At<cGZRect>(a[0]) = {1, 2, 3, gLastRow};
                    return Bool(true);
                });
                gGrid.On(117, [](Fake &, const uint32_t *a) {
                    const uint32_t hash = RowHash(a[1]) >> 8;
                    At<cRZString>(a[2])->mString = kNames[hash % std::size(kNames)];
                    return Bool(hash / 16 % 4 != 0);
                });
                B().mFileGrid = grid ? reinterpret_cast<cIGZWinGrid *>(&gGrid) : nullptr;
                gBlock[0x248] = uint8_t(visible);
                B().mColumns[Browser::kNameColumn].mColumn = column;
            },
            [&](bool orig) {
                difftest::AllocationCounter heap;
                const int32_t row = orig ? Orig<int32_t>(ctx, 0x966094, Primary(), &name) : B().FindFileRow(&name);
                heap.Stop();
                Note("row", uint32_t(row));
                Note("blocks left", uint32_t(heap.Blocks()));
            });
        if (!same) return;
    }
}

DIFF_TEST(GZWinFileBrowser_ApplyTypedFilter, 0x969316)
{
    Services services;
    static const char *const kTyped[] = {"", "*", "**", "*.package", "*.pack*", "name", "a name that is longer than fifteen", "* "};
    for (uint32_t seed = 0; seed < 64; ++seed) {
        const bool same = SameRuns(
            ctx, "ApplyTypedFilter", seed,
            [&] {
                BuildBrowser();
                gWin.On(105, [](Fake &, const uint32_t *) { // it may draw at once: all is set by then
                    Note("set", {B().mUsesFilterGroup, B().mFilesDirty, uint32_t(B().mTypedFilter.mString.size())});
                    return 0u;
                });
                gEdit.Reset<kEdit>(3);
                gEdit.Returns(48, kTyped[seed % std::size(kTyped)]);
                B().mNameEdit = reinterpret_cast<cIGZWinTextEdit *>(&gEdit);
                B().mUsesFilterGroup = seed / 8 % 2;
                B().mFilesDirty = seed / 16 % 2;
                ::new (&B().mTypedFilter) cRZString(seed / 32 ? "the filter that was there before" : "");
            },
            [&](bool orig) {
                if (orig) Orig<void>(ctx, 0x969316, Primary());
                else B().ApplyTypedFilter();
                NoteText("filter", B().mTypedFilter.mString);
                B().mTypedFilter.cRZString::~cRZString();
                std::memset(static_cast<void *>(&B().mTypedFilter), 0, sizeof(cRZString));
                for (size_t at = 8; at < sizeof gBlock; at += 4) // behind the two vtable words
                    Note("browser", {uint32_t(at), *reinterpret_cast<uint32_t *>(gBlock + at) == P(&gEdit)
                                                       ? 3u : *reinterpret_cast<uint32_t *>(gBlock + at)});
            });
        if (!same) return;
    }
}

// ---- the records ----

namespace {

template <class Record> struct Texts;
template <> struct Texts<winfilebrowser::DriveEntry> { static constexpr size_t at[] = {0x0}; };
template <> struct Texts<winfilebrowser::FileEntry> { static constexpr size_t at[] = {0xc, 0x2c, 0x4c}; };
template <> struct Texts<winfilebrowser::Selection> { static constexpr size_t at[] = {0x8, 0x28, 0x48}; };

// A constructor on memory of 0xcd bytes: the texts are empty strings with a vtable of their side, the rest is the same.
template <class Record> void SameConstructor(difftest::Context &ctx, uint32_t rva, Record *(__fastcall *ours)(void *))
{
    Services services;
    const cRZString plain;
    const uint32_t vtables[2] = {P(ctx.image.At<void>(cRZString::kVTable)), *reinterpret_cast<const uint32_t *>(&plain)};
    alignas(8) uint8_t memory[2][sizeof(Record) + 8];
    std::memset(memory, 0xcd, sizeof memory);
    const bool results[2] = {ctx.Original<void *(__fastcall *)(void *)>(rva)(memory[0]) == memory[0], ours(memory[1]) == static_cast<void *>(memory[1])};
    ++ctx.cases;
    if (!results[0] || !results[1]) return ctx.Fail("%x does not give the record back", rva);
    for (int side = 0; side < 2; ++side) {
        for (const size_t at : Texts<Record>::at) {
            uint8_t *const text = memory[side] + at;
            const std::string &chars = reinterpret_cast<cRZString *>(text)->mString;
            if (*reinterpret_cast<uint32_t *>(text) != vtables[side] || !chars.empty() || chars.capacity() != 15)
                return ctx.Fail("%x side %d: the text at %zx is not an empty string", rva, side, at);
            std::memset(text, 0, 0x1c); // the count of references stays
        }
    }
    for (size_t i = 0; i < sizeof memory[0]; ++i)
        if (memory[0][i] != memory[1][i]) return ctx.Fail("%x: byte %zx: orig %02x ours %02x", rva, i, memory[0][i], memory[1][i]);
}

// A destructor: every text that is on the heap is freed, once, and the record itself when `deletes` says so.
template <class Record, class Call> void SameDestructor(difftest::Context &ctx, uint32_t rva, bool deletes, Call &&call)
{
    constexpr size_t kTexts = std::size(Texts<Record>::at);
    shape::CodePatch news{0x824632, shape::CodeOf(&GameNew)};
    shape::DeleteRecorder recorder;
    for (uint32_t onHeap = 0; onHeap < 1u << kTexts; ++onHeap) {
        for (const bool orig : {true, false}) {
            auto *const record = new Record;
            std::vector<std::pair<const void *, uint32_t>> expected; // the blocks and their sizes
            for (size_t i = 0; i < kTexts; ++i) {
                std::string &chars = reinterpret_cast<cRZString *>(reinterpret_cast<uint8_t *>(record) + Texts<Record>::at[i])->mString;
                chars = "short";
                if (!(onHeap >> i & 1)) continue;
                chars.assign(40 + i * 16, 'x');
                expected.push_back({chars.data(), uint32_t(chars.capacity() + 1)});
            }
            if (deletes) expected.push_back({record, uint32_t(sizeof(Record))});
            recorder.Begin();
            call(orig, record);
            recorder.End();
            ++ctx.cases;
            bool same = recorder.Count() == int(expected.size());
            for (const auto &[block, size] : expected) {
                bool found = false;
                for (int i = 0; i < recorder.Count(); ++i) found |= recorder.Is(i, block, size);
                same &= found;
            }
            // The record itself goes last.
            if (deletes && same) same = recorder.At(recorder.Count() - 1).block == record;
            const int count = recorder.Count();
            recorder.Release();
            if (!deletes) ::operator delete(record);
            if (!same) return ctx.Fail("%x %s, texts %x: %d blocks freed, or others", rva, orig ? "orig" : "ours", onHeap, count);
        }
    }
}

} // namespace

DIFF_TEST(GZWinFileBrowser_ConstructDrive, 0x962224) { SameConstructor(ctx, 0x962224, &cGZWinFileBrowserAdapters::ConstructDrive); }
DIFF_TEST(GZWinFileBrowser_ConstructFile, 0x96223b) { SameConstructor(ctx, 0x96223b, &cGZWinFileBrowserAdapters::ConstructFile); }
DIFF_TEST(GZWinFileBrowser_ConstructSelection, 0x962264)
{
    SameConstructor(ctx, 0x962264, &cGZWinFileBrowserAdapters::ConstructSelection);
}

DIFF_TEST(GZWinFileBrowser_DeleteDrive, 0x9626b2)
{
    using winfilebrowser::DriveEntry;
    for (const uint32_t flags : {0u, 1u, 2u, 3u}) {
        SameDestructor<DriveEntry>(ctx, 0x9626b2, flags & 1, [&](bool orig, DriveEntry *record) {
            void *const result = orig ? Orig<void *>(ctx, 0x9626b2, record, flags)
                                      : cGZWinFileBrowserAdapters::DeletingDestructDrive(record, nullptr, flags);
            if (result != record) ctx.Fail("the deleting destructor does not give the record back");
        });
    }
}

DIFF_TEST(GZWinFileBrowser_DestructFile, 0x962593)
{
    using winfilebrowser::FileEntry;
    SameDestructor<FileEntry>(ctx, 0x962593, false, [&](bool orig, FileEntry *record) {
        if (orig) Orig<void>(ctx, 0x962593, record);
        else cGZWinFileBrowserAdapters::DestructFile(record);
    });
}

DIFF_TEST(GZWinFileBrowser_DestructSelection, 0x9625bf)
{
    using winfilebrowser::Selection;
    SameDestructor<Selection>(ctx, 0x9625bf, false, [&](bool orig, Selection *record) {
        if (orig) Orig<void>(ctx, 0x9625bf, record);
        else cGZWinFileBrowserAdapters::DestructSelection(record);
    });
}
