// Differential tests of the last windows of cGZWinCOMDirector and cGZUIScriptCOMDirector: the debug display's windows
// (src/gz/cGZWinDebugDisplay.h) and the custom window (src/ui/cGZWinCustom.h); and of the seven factories that finish those
// two directors and cGZExpatCOMDirector. The ticker (tests/gz_win_text_ticker.cpp) and the expat tester
// (tests/gz_expat_tester.cpp) have their own files.
//
// The debug display's window is taken through random use over a real display service (ours on both sides: it is verified,
// tests/gz_realtime_debug_display.cpp), whose entries come and go; after each act the statics, the window, the entries'
// windows and the counts of what they hold are compared, and every call on the services around them.
//
// Narrowed:
// - 0x9344aa: at most 16 numbers in an entry, 0x934762 reads behind the table of colours for more (DEVIATION(ub-fix); ours
//   alone is checked there, WinDebugDisplay_ManyValues).
// - 0x970924: the end of mKeptValues is not compared, 0x970943 only reserves the room and 0x970993 writes past the end.
// - 0x9342be: there is a parent, 0x9342d9 dereferences it unchecked.
// - 0x9342b3: there is a parent, 0x9342b6 dereferences it unchecked.
// - 0x86e431: there is a focus fallback, 0x86e454 dereferences it unchecked.
// - 0x86e45e: there is a focus fallback, 0x86e481 dereferences it unchecked.
//
// Covers: 0x92f60e, 0x92f7de, 0x957de9, 0x92f627, 0x92f6c0, 0x85b28c, 0x1ab28e; 0x934027, 0x934108, 0x9341e4, 0x9348c4,
//   0x934f8d, 0x934f6f, 0x9342ee, 0x934284, 0x9342be, 0x934f59, 0x934f3f, 0x934b0f, 0x93408b, 0x93414d, 0x934977, 0x93502e,
//   0x93430d, 0x9342b3, 0x9340da, 0x934173, 0x934aab, 0x93507b, 0x9344aa, 0x970924; 0x86e3aa, 0x86e4c0, 0x86e3ec, 0x86e48b,
//   0x86e431, 0x86e45e, 0x86e38e; deleting destructors 0x93417e, 0x9341a0, 0x9341c2, 0x86e3ca; adjustor thunk 0x86e4fa.
#include "gz_win_director_fx.h"
#include "code_patch.h"
#include "free_recorder.h"
#include "fuzz_helpers.h"
#include "hooked_table.h"

#include "gz/cGZExpatTester.h"
#include "gz/cGZWinDebugDisplay.h"
#include "ui/cGZWinCustom.h"
#include "ui/cGZWinMsgBox.h"
#include "ui/cGZWinSlider.h"
#include "ui/cGZWinTextTicker.h"
#include "vt_pairs.h"

#include <iterator>
#include <limits>
#include <new>

namespace {

using namespace directorfx;

const vtpair::Entry kPairs[] = {
    {"cGZWinRTDEntry", cGZWinRTDEntry::kVTable, &cGZWinRTDEntry::OwnVTable},
    {"cGZWinRTDGraphEntry", cGZWinRTDGraphEntry::kVTable, &cGZWinRTDGraphEntry::OwnVTable},
    {"cGZWinDebugDisplay", cGZWinDebugDisplay::kVTable, &cGZWinDebugDisplay::OwnVTable},
    {"cGZWinCustom", cGZWinCustom::kVTable, &cGZWinCustom::OwnVTable},
    {"cGZWinCustom cIGZWinCustom", cGZWinCustom::kCustomVTable, &cGZWinCustom::OwnCustomVTable},
};
REGISTER_VT_PAIRS(kPairs);

constexpr unsigned kActivate = 4, kTeardown = 5, kSetArea = 64, kSetVisible = 84, kDraw = 101, kOnKeyDown = 151,
                   kOnKeyUp = 152, kOnMouseMove = 159, kDestroy = 170, kUnidentified173 = 173, kSetGrowsUp = 174;

// ---- the debug display ----

using Service = cGZRealtimeDebugDisplay;

constexpr uint32_t kFlagsCell = 0x10f4d90; // three bools and a byte nothing reads
constexpr uint32_t kBlackCell = 0x10f4d98, kColorsCell = 0x10f4da0, kTextColorCell = 0x10621f0;

// The windows' statics as the image has them, or as a first activated window left them.
void SetStatics(Services &services, bool metricsRead)
{
    services.cells.Set(kFlagsCell, metricsRead ? 1u : 0u);
    services.cells.Set(kBlackCell, metricsRead ? 0x1000000u : 0u);
    for (uint32_t i = 0; i < debug_display::kGraphColorCount; ++i) services.cells.Set(kColorsCell + 4 * i, 0u);
    const uint32_t first[] = {0xffffffff, 384, 15, 384, 4}, read[] = {0x108dc9a, 300, 13, 200, 4};
    for (uint32_t i = 0; i < 5; ++i) services.cells.Set(kTextColorCell + 4 * i, (metricsRead ? read : first)[i]);
}
void NoteStatics()
{
    const uint32_t *const texts = GameAddress<uint32_t>(kTextColorCell);
    const uint32_t *const colors = GameAddress<uint32_t>(kColorsCell);
    Note("statics", {*GameAddress<uint32_t>(kFlagsCell), *GameAddress<uint32_t>(kBlackCell), texts[0], texts[1], texts[2],
                     texts[3], texts[4]});
    Note("colours", {colors[0], colors[1], colors[2], colors[3], colors[4], colors[5], colors[6], colors[7], colors[8],
                     colors[9], colors[10], colors[11], colors[12], colors[13], colors[14], colors[15]});
}

void NoteEntryWindow(cGZWinRTDEntry &window, bool isGraph)
{
    Note("entry window", {vtpair::WordAt(&window), Ptr(window.mEntry), window.mEntry ? window.mEntry->mRefs : 0xffffu,
                          Ptr(window.mGraph), uint32_t(window.mMaxWidth), uint32_t(window.mTextWidth), Ptr(window.mFont)});
    NoteText("font", window.mFontName.mString);
    NoteWindow(window);
    if (isGraph) Note("value entry", Ptr(static_cast<cGZWinRTDGraphEntry &>(window).mValueEntry));
}
void NoteDisplay(cGZWinDebugDisplay &display)
{
    NoteStatics();
    Note("display", {vtpair::WordAt(&display), display.mShown, display.mGrowsUp, Ptr(display.mDisplay),
                     uint32_t(display.mGraphWidth), uint32_t(display.mEntries.size())});
    NoteText("unidentified", display.mUnused100.mString);
    NoteText("font", display.mFontName.mString);
    NoteWindow(display);
    for (cGZWinRTDEntry *const window : display.mEntries) NoteEntryWindow(*window, window->mEntry->mKind == 1);
}

cGZWinDebugDisplay *MakeDisplay(difftest::Context &ctx, bool ours, bool byFactory)
{
    using Create = cGZWinDebugDisplay *(__cdecl *)();
    using Construct = cGZWinDebugDisplay *(__fastcall *)(void *, void *);
    if (byFactory) return ours ? cGZWinDebugDisplay::Create() : ctx.Original<Create>(0x92f627)();
    void *const memory = ::operator new(sizeof(cGZWinDebugDisplay));
    std::memset(memory, 0xcd, sizeof(cGZWinDebugDisplay));
    return (ours ? &cGZWinDebugDisplayAdapters::Construct : ctx.Original<Construct>(0x934027))(memory, nullptr);
}
void Destroy(cGZWinDebugDisplay *display, bool deleting)
{
    void *const returned = CallAt<void *>(display, kDestroy, uint32_t(deleting));
    Note("destroyed", returned == display);
    if (!deleting) ::operator delete(static_cast<void *>(display));
}

struct Counted {
    uint32_t added = 0, removed = 0, graphsDrawn = 0, textsDrawn = 0, shrunk = 0, bothHeld = 0;
};

// Values that move by less than 1, by more, or not at all.
struct Values {
    float at[4][debug_display::kGraphColorCount];
    void Fill(std::mt19937 &rng)
    {
        for (auto &entry : at)
            for (float &value : entry) value = float(rng() % 600) / 8.0f;
    }
    void Move(std::mt19937 &rng)
    {
        static constexpr float kSteps[] = {0.5f, -0.5f, 1.0f, -1.0f, 1.25f, -1.25f, 40.0f, 0.0f};
        const uint32_t entry = rng() % 4, value = rng() % 6;
        at[entry][value] += kSteps[rng() % 8];
    }
};

void AddEntry(Service &service, Values &values, std::mt19937 &rng)
{
    const uint32_t kind = rng() % 8, which = rng() % 4;
    if (kind < 4) {
        service.AddEntry0(rng() % 8 ? gTexts[which].Face() : nullptr);
    } else if (kind < 7) {
        const uint32_t few = 1 + rng() % 6;
        service.AddEntry1(values.at[which], rng() % 8 ? few : debug_display::kGraphColorCount);
    } else {
        service.AddEntry2(values.at[which], 3);
    }
}
void RemoveEntry(Service &service, std::mt19937 &rng)
{
    if (service.mEntries.empty()) return;
    auto it = service.mEntries.begin();
    std::advance(it, rng() % service.mEntries.size());
    const gz::cGZRTDEntry &entry = **it;
    if (entry.mKind == 0) service.RemoveEntry0(entry.mKey);
    else if (entry.mKind == 1) service.RemoveEntry1(static_cast<const gz::cGZRTDValueEntry &>(entry).mValues);
    else service.RemoveEntry2(static_cast<const gz::cGZRTDValueEntry &>(entry).mValues);
}
bool SendTo(cGZWinDebugDisplay *display, uint32_t id)
{
    cGZMessage message{id, 1, nullptr, 3};
    return CallAt<bool>(display, 3, &message);
}

void DrawEntries(cGZWinDebugDisplay &display, Values &values, std::mt19937 &rng, Counted &counted)
{
    for (cGZWinRTDEntry *const window : display.mEntries) {
        const bool isGraph = window->mEntry->mKind == 1;
        window->mTargetBuffer = gTarget.Face();
        // A graph's window loads no font and its entry has no text: drawn only if somebody gives it both.
        if (isGraph && !window->mFont && rng() % 8 == 0) {
            window->mFont = reinterpret_cast<cIGZFont *>(&gFonts[0]);
            if (rng() % 2) window->mEntry->mKey = gTexts[1].Face();
        }
        // A text's font may not have been found.
        cIGZFont *const kept = window->mFont;
        if (!isGraph && rng() % 8 == 0) window->mFont = nullptr;
        Note("entry drawn", CallAt<bool>(window, kDraw));
        window->mFont = kept;
        ++(isGraph ? counted.graphsDrawn : counted.textsDrawn);
        if (isGraph) values.Move(rng);
        if (display.mParent && rng() % 4 == 0) {
            Note("entry key", CallAt<bool>(window, kOnKeyDown, rng() % 2 ? 0x52u : 0x33u, 1u));
            Note("entry mouse", CallAt<bool>(window, kOnMouseMove, 3, 4, 1u));
        }
    }
}

void RunDisplay(difftest::Context &ctx, bool ours, uint32_t seed, Services &services, Counted &counted)
{
    std::mt19937 rng(seed);
    World(services, 40 + int32_t(rng() % 200), 4);
    SetStatics(services, rng() % 3 != 0);
    static uint32_t font;
    font = rng() % 2;
    gFontSys.On(11, [](Fake &, const uint32_t *) { return P(&gFonts[font]); });
    static constexpr uint32_t kWidths[] = {1024, 800, 200, 0x12345};
    gScreenWidth = kWidths[rng() % 4];
    gParent.Returns(20, Bool(true));

    difftest::AllocationCounter heap;
    {
        Service service;
        service.mServer = reinterpret_cast<cIGZUnknown *>(&gServer); // held: Shutdown is not run
        service.AddRef();                                            // the framework's
        Values values;
        values.Fill(rng);
        services.cells.Set(kRealtimeDisplayCell, P(static_cast<cIGZRealtimeDebugDisplay *>(&service)));
        for (uint32_t i = rng() % 5; i > 0; --i) AddEntry(service, values, rng);

        cGZWinDebugDisplay *const display = MakeDisplay(ctx, ours, rng() % 2);
        NoteDisplay(*display);
        Around(*display);
        if (rng() % 4) display->mParent = reinterpret_cast<ifaces::cIGZWin *>(&gParent);
        CallAt<void>(display, kSetArea, 100, 200, 400, 200 + int32_t(rng() % 90));
        if (rng() % 2) {
            display->SetGraphWidth(int32_t(rng() % 300));
            display->SetFontName(cRZString("Verdana, a longer list"));
        }
        Note("activated", CallAt<bool>(display, kActivate));
        NoteDisplay(*display);

        for (uint32_t act = 0; act < 40; ++act) {
            const uint32_t what = rng() % 20;
            const size_t windows = display->mEntries.size();
            const int32_t height = display->GetHeight();
            if (what < 3) {
                AddEntry(service, values, rng);
            } else if (what < 5) {
                RemoveEntry(service, rng);
            } else if (what < 8) {
                Note("changed", SendTo(display, Service::kChangedMessage));
            } else if (what == 8) {
                const bool show = rng() % 4 != 0;
                show ? service.Show() : service.Hide();
                Note("told", SendTo(display, show ? Service::kShownMessage : Service::kHiddenMessage));
            } else if (what == 9) {
                gParent.Returns(3, Bool(rng() % 2));
                Note("other", SendTo(display, 0x428e9071 + rng() % 2 * 2));
            } else if (what == 10) {
                CallAt<void>(display, kSetVisible, uint32_t(rng() % 2));
            } else if (what == 11) {
                static constexpr uint32_t kKeys[] = {0x1b, 0x52, 0x52, 0x51};
                Note("key", CallAt<bool>(display, kOnKeyDown, kKeys[rng() % 4], 2u));
            } else if (what == 12) {
                CallAt<void>(display, kSetGrowsUp, uint32_t(rng() % 2));
            } else if (what == 13) {
                if (!display->mParent) continue;
                gParent.Returns(kOnMouseMove, Bool(rng() % 2));
                const int32_t x = int32_t(rng() % 300), y = int32_t(rng() % 300);
                Note("mouse", CallAt<bool>(display, kOnMouseMove, x, y, 5u));
            } else if (what == 14) {
                gMade.failingLocks = rng() % 2 ? 0 : rng();
                gTarget.failingLocks = rng() % 2 ? 0 : rng();
            } else {
                Note("drawn", CallAt<bool>(display, kDraw));
                DrawEntries(*display, values, rng, counted);
            }
            counted.added += display->mEntries.size() > windows;
            counted.removed += display->mEntries.size() < windows;
            counted.shrunk += display->GetHeight() < height;
            NoteDisplay(*display);
        }

        const cRZString text("whatever it is for");
        CallAt<void>(display, kUnidentified173, &text);
        NoteText("unidentified", display->mUnused100.mString);
        // A text's window makes no graph of its own; given one, it lets go of its entry, then the graph, then the font. The
        // entries are the service's and log nothing, so their counts are noted when the graph is released.
        static Service *entriesOf;
        entriesOf = &service;
        gMade.fake.On(2, [](Fake &, const uint32_t *) {
            for (const gz::cGZRTDEntry *entry : entriesOf->mEntries) Note("held at the graph's release", entry->mRefs);
            return 0u;
        });
        for (cGZWinRTDEntry *const window : display->mEntries) {
            if (window->mEntry->mKind != 0 || !window->mFont || rng() % 2) continue;
            window->mGraph = reinterpret_cast<cIGZBuffer *>(gMade.Face());
            ++counted.bothHeld;
        }
        Note("torn down", CallAt<bool>(display, kTeardown));
        NoteDisplay(*display);
        for (const gz::cGZRTDEntry *entry : service.mEntries) Note("entry", {entry->mKind, entry->mRefs});
        Destroy(display, rng() % 2);
    }
    heap.Stop();
    Note("blocks left", uint32_t(heap.Blocks()));
}

} // namespace

DIFF_TEST(WinDebugDisplay_Run, 0x934b0f)
{
    Services services;
    Counted counted;
    for (const uint32_t seed : fuzz::Seeds(400)) {
        if (!Both(ctx, "WinDebugDisplay_Run", seed, [&](bool ours) { RunDisplay(ctx, ours, seed, services, counted); })) return;
    }
    fuzz::RequireOccurred(ctx, "windows were made", counted.added, 100);
    fuzz::RequireOccurred(ctx, "windows were dropped", counted.removed, 100);
    fuzz::RequireOccurred(ctx, "the display got lower", counted.shrunk, 100);
    fuzz::RequireOccurred(ctx, "graphs were drawn", counted.graphsDrawn, 100);
    fuzz::RequireOccurred(ctx, "texts were drawn", counted.textsDrawn, 100);
    fuzz::RequireOccurred(ctx, "a window held a graph and a font", counted.bothHeld, 100);
}

// Without a display service: activated and torn down.
DIFF_TEST(WinDebugDisplay_NoService, 0x934f8d)
{
    Services services;
    for (const uint32_t seed : fuzz::Seeds(4)) {
        const auto run = [&](bool ours) {
            World(services);
            SetStatics(services, false);
            cGZWinDebugDisplay *const display = MakeDisplay(ctx, ours, seed & 1);
            Around(*display);
            Note("activated", CallAt<bool>(display, kActivate));
            Note("drawn", CallAt<bool>(display, kDraw));
            NoteDisplay(*display);
            Note("torn down", CallAt<bool>(display, kTeardown));
            NoteDisplay(*display);
            Destroy(display, seed & 2);
        };
        if (!Both(ctx, "WinDebugDisplay_NoService", seed, run)) return;
    }
}

// The deviation: a 17th value has the first's colour again.
DIFF_TEST(WinDebugDisplay_ManyValues, 0)
{
    Services services;
    ++ctx.cases;
    auto out = drawfx::Side([&] { World(services, 100, 4), SetStatics(services, true); }, [&] {
        const float values[debug_display::kGraphColorCount + 2] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18};
        Service service;
        service.mServer = reinterpret_cast<cIGZUnknown *>(&gServer);
        service.AddRef();
        services.cells.Set(kRealtimeDisplayCell, P(static_cast<cIGZRealtimeDebugDisplay *>(&service)));
        service.AddEntry1(values, uint32_t(std::size(values)));
        cGZWinDebugDisplay *const display = cGZWinDebugDisplay::Create();
        Around(*display);
        display->Activate();
        SendTo(display, Service::kShownMessage);
        display->mEntries.front()->mTargetBuffer = gTarget.Face();
        display->mEntries.front()->Draw();
        display->Teardown();
        delete display;
    });
    std::vector<uint32_t> bars;
    for (const drawfx::Call &call : out.first)
        if (call.object == gMade.fake.id && call.slot == 20) bars.push_back(call.words[0]);
    if (bars.size() != debug_display::kGraphColorCount + 2) ctx.Fail("%zu bars drawn", bars.size());
    else if (bars[16] != bars[0] || bars[17] != bars[1] || bars[0] == bars[1]) ctx.Fail("the 17th and 18th bars' colours differ");
    for (const std::string &error : out.second) ctx.Fail("%s", error.c_str());
}

DIFF_TEST(RTDValueEntry_KeepChangedValues, 0x970924)
{
    using Keep = bool(__thiscall *)(gz::cGZRTDValueEntry *);
    uint32_t kept = 0, unchanged = 0;
    for (const uint32_t seed : fuzz::Seeds(300)) {
        std::mt19937 rng(seed);
        float values[8];
        for (float &value : values) value = float(int32_t(rng() % 2000) - 1000) / 8.0f;
        const uint32_t count = rng() % 9;
        gz::cGZRTDValueEntry original(values, count), ours(values, count);
        for (uint32_t step = 0; step < 12; ++step) {
            ++ctx.cases;
            const bool a = ctx.Original<Keep>(0x970924)(&original), b = ours.KeepChangedValues();
            ++(a ? kept : unchanged);
            if (a != b) return ctx.Fail("seed %u step %u: %d, ours %d", seed, step, a, b);
            // By its first word: the original's vector believes that it is empty.
            const auto *const originals = reinterpret_cast<const float *>(uintptr_t(vtpair::WordAt(&original.mKeptValues)));
            if (count && std::memcmp(originals, ours.mKeptValues.data(), count * sizeof(float)) != 0)
                return ctx.Fail("seed %u step %u: other values kept", seed, step);
            static constexpr float kSteps[] = {0.5f, -0.5f, 1.0f, -1.0f, 1.125f, -1.125f, 0.0f, 0.0f};
            const uint32_t which = rng() % 8;
            values[which] += kSteps[rng() % 8];
        }
    }
    fuzz::RequireOccurred(ctx, "values kept", kept, 50);
    fuzz::RequireOccurred(ctx, "nothing had moved", unchanged, 50);
}

// ---- the custom window ----

DIFF_TEST(WinCustom_Run, 0x86e3ec)
{
    using Create = cIGZWinCustom *(__cdecl *)();
    Services services;
    for (const uint32_t seed : fuzz::Seeds(60)) {
        const auto run = [&](bool ours) {
            std::mt19937 rng(seed);
            World(services);
            difftest::AllocationCounter heap;
            cIGZWinCustom *const face = ours ? cGZWinCustom::Create() : ctx.Original<Create>(0x85b28c)();
            auto &window = *static_cast<cGZWinCustom *>(face);
            void *const win = static_cast<cGZWin *>(&window);
            Note("tables", {vtpair::WordAt(&window), vtpair::WordAt(face)});
            NoteWindow(window);
            Around(window);
            CallAt<void>(win, kSetArea, 11, 23, 111, 90);
            CallAt<uint32_t>(win, 1);
            Note("window", CallAt<uint32_t>(face, 3) - P(&window));
            for (void *const from : {win, static_cast<void *>(face)}) {
                for (const uint32_t iid : {cIGZWinCustom::kIID, cIGZWin::kIid, 1u, cIGZMessageTarget::kIid, 0x12345u}) {
                    void *out = nullptr;
                    const bool found = CallAt<bool>(from, 0, iid, &out);
                    Note("found", {found, out ? P(out) - P(&window) : 0xffffu, window.mRefCount});
                }
                Note("null out", CallAt<bool>(from, 0, cIGZWinCustom::kIID, static_cast<void **>(nullptr)));
                const uint32_t added = CallAt<uint32_t>(from, 1), released = CallAt<uint32_t>(from, 2);
                Note("counts", {added, released});
            }

            if (seed % 4) window.mParent = reinterpret_cast<ifaces::cIGZWin *>(&gParent);
            gParent.Returns(3, Bool(seed & 1));
            gParent.Returns(20, Bool(true));
            gFallback.Returns(3, Bool(seed & 2));
            for (uint32_t id = 0; id < 20; ++id) {
                cGZMessage message{id, uint32_t(rng() % 500), nullptr, 77};
                message.mNumber = rng() % 500;
                Note("handled", CallAt<bool>(win, 3, &message));
                Note("message", {message.mId, message.mData1, uint32_t(message.mNumber), message.mData3});
            }
            Note("key down", CallAt<bool>(win, kOnKeyDown, uint32_t(0x40 + seed % 64), uint32_t(seed % 8)));
            Note("key up", CallAt<bool>(win, kOnKeyUp, uint32_t(0x50 + seed % 64), uint32_t(seed % 5)));
            Note("drawn", CallAt<bool>(win, kDraw));
            NoteWindow(window);

            if (seed & 1) {
                void *const returned = CallAt<void *>(win, kDestroy, 0u);
                Note("destroyed", returned == win);
                ::operator delete(static_cast<void *>(&window));
            } else {
                uint32_t left;
                do Note("released", left = CallAt<uint32_t>(face, 2));
                while (left);
            }
            heap.Stop();
            Note("blocks left", uint32_t(heap.Blocks()));
        };
        if (!Both(ctx, "WinCustom_Run", seed, run)) return;
    }
}

// ---- the factories ----

namespace {

// operator new, filling its blocks with 0xcd and failing one on request.
struct Heap {
    struct Block {
        uint8_t *at;
        size_t size;
    };
    static inline Block blocks[64];
    static inline uint32_t count, failing;

    static void *__cdecl New(size_t size)
    {
        if (count == failing || count == std::size(blocks)) return nullptr;
        auto *const block = static_cast<uint8_t *>(std::malloc(size));
        std::memset(block, 0xcd, size);
        blocks[count++] = {block, size};
        return block;
    }
    static void *__cdecl NewNothrow(size_t size, const std::nothrow_t &) { return New(size); }
    static void *__cdecl NewThrowing(size_t size)
    {
        void *const block = New(size);
        if (!block) throw std::bad_alloc();
        return block;
    }

    shape::CodePatch image{0x824632u, reinterpret_cast<const void *>(&New)};
    shape::CodePatch throwing{reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&::operator new)),
                              reinterpret_cast<const void *>(&NewThrowing)};
    shape::CodePatch nothrow{
        reinterpret_cast<void *>(static_cast<void *(*)(size_t, const std::nothrow_t &) noexcept>(&::operator new)),
        reinterpret_cast<const void *>(&NewNothrow)};

    explicit Heap(uint32_t fail = ~0u) { count = 0, failing = fail; }

    static bool Holds(uint32_t word)
    {
        for (uint32_t i = 0; i < count; ++i)
            if (word - P(blocks[i].at) < blocks[i].size) return true;
        return false;
    }
};

// What a factory made: the first block that it asked for, and where in it the answer points.
struct Made {
    size_t size = 0;
    uint32_t face = 0;
    std::vector<uint32_t> words;
};
constexpr uint32_t kUntouched = 0xcdcdcdcd, kIntoABlock = 0xb10c0000; // the object itself, or a block it asked for
Made MakeBy(void *(__cdecl *factory)())
{
    Made made;
    void *object;
    {
        Heap heap;
        object = factory();
    }
    if (Heap::count == 0) return made;
    const Heap::Block &first = Heap::blocks[0];
    made.size = first.size;
    made.face = P(object) - P(first.at);
    for (size_t at = 0; at + 4 <= first.size; at += 4) {
        const uint32_t word = vtpair::WordAt(first.at, at);
        made.words.push_back(Heap::Holds(word) ? kIntoABlock : word);
    }
    return made;
}

struct Factory {
    const char *name;
    uint32_t rva;
    size_t size;
};
const Factory kFactories[] = {
    {"cGZWin", 0x92f60e, sizeof(cGZWin)},
    {"cGZWinMsgBox", 0x92f7de, sizeof(cGZWinMsgBox)},
    {"cGZWinSlider", 0x957de9, sizeof(cGZWinSlider)},
    {"cGZWinDebugDisplay", 0x92f627, sizeof(cGZWinDebugDisplay)},
    {"cGZWinTextTicker", 0x92f6c0, sizeof(cGZWinTextTicker)},
    {"cGZWinCustom", 0x85b28c, sizeof(cGZWinCustom)},
    {"cGZExpatTester", 0x1ab28e, sizeof(cGZExpatTester)},
};

} // namespace

// Each factory's object, word by word, and null when there is no memory for it. The objects are left alone after that: the
// classes' own tests destroy theirs. Ours is what the hook row at the factory installs.
DIFF_TEST(WinDirectors_Factories, 0x92f60e)
{
    Services services; // the ticker asks for a buffer
    for (const Factory &factory : kFactories) {
        ++ctx.cases;
        const auto original = ctx.Original<void *(__cdecl *)()>(factory.rva);
        const HookSpec *const row = hookedtable::HookAt(factory.rva);
        if (!row) {
            ctx.Fail("%s: no hook row", factory.name);
            continue;
        }
        const auto ours = reinterpret_cast<void *(__cdecl *)()>(row->replacement);
        Made a, b;
        const auto first = drawfx::Side([&] { World(services); }, [&] { a = MakeBy(original); });
        const auto second = drawfx::Side([&] { World(services); }, [&] { b = MakeBy(ours); });
        drawfx::Same(ctx, first.first, second.first, factory.name, 0, first.second);
        if (a.size != factory.size || b.size != factory.size) {
            ctx.Fail("%s: %zu bytes, ours %zu, not %zu", factory.name, a.size, b.size, factory.size);
            continue;
        }
        if (a.face != b.face || a.face >= a.size) ctx.Fail("%s: answers +%x, ours +%x", factory.name, a.face, b.face);
        for (size_t i = 0; i < a.words.size(); ++i) {
            // What the original leaves as the heap had it, ours may set.
            if (a.words[i] != kUntouched && !vtpair::Same(a.words[i], b.words[i]))
                ctx.Fail("%s: word %zx is %08x, ours %08x", factory.name, i * 4, a.words[i], b.words[i]);
        }

        ++ctx.cases;
        const auto without = [](void *(__cdecl *make)()) {
            const Heap none(0);
            return make();
        };
        if (without(original) || without(ours)) ctx.Fail("%s: an object without memory", factory.name);
    }
}
