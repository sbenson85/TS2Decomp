// Differential tests of cGZWinTextTicker and TickerMessage (src/ui/cGZWinTextTicker.h).
//
// A ticker is made by either side's factory and taken through random use: messages added, removed and clicked, drawn with
// and without a step being due, other fonts, speeds, locks that fail. Every call on the services and the whole of the
// ticker's and its messages' state are compared after each act.
//
// Narrowed (ours alone is checked there, WinTextTicker_NoMessages; DEVIATION(ub-fix) in the source):
// - 0x9603a8: a step always has a message to write, 0x9604ba reads one from the list's end otherwise.
// - 0x960ac2: the current message, when it is the last, does not leave with none waiting, 0x960b17 frees the message that
//   0x960b07 has just picked again.
// Not compared:
// - 0x95ff56: mExtent's top and bottom. It sets only left and right (0x95ffc2, 0x95ffc9) and leaves those two as the heap
//   had them; nothing reads them.
//
// Covers: 0x92f6c0, 0x95fffe, 0x9600d7, 0x960142, 0x9608b2, 0x9601d5, 0x960164, 0x96075b, 0x9608e4, 0x9602f2, 0x960928,
//   0x960769, 0x960244, 0x96079b, 0x96096d, 0x9606fa, 0x9603a8, 0x9606b9, 0x960682, 0x960ac2, 0x9609e2, 0x95ff56,
//   0x9600ac, 0x960123; adjustor thunks 0x96011b, 0x9608dc.
#include "gz_win_director_fx.h"
#include "fuzz_helpers.h"

#include "ui/cGZWinTextTicker.h"
#include "vt_pairs.h"

#include <iterator>

namespace {

using namespace directorfx;

const vtpair::Entry kPairs[] = {
    {"TickerMessage", TickerMessage::kVTable, &TickerMessage::OwnVTable},
    {"cGZWinTextTicker", cGZWinTextTicker::kVTable, &cGZWinTextTicker::OwnVTable},
    {"cGZWinTextTicker cGZWin", cGZWinTextTicker::kWinVTable, &cGZWinTextTicker::OwnWinVTable},
};
REGISTER_VT_PAIRS(kPairs);

uint32_t TableAt(const void *object, uint32_t offset)
{
    uint32_t word;
    std::memcpy(&word, static_cast<const uint8_t *>(object) + offset, 4);
    return word;
}

void __cdecl Clicked(uint32_t id, void *data) { Note("clicked", {id, P(data)}); }

void NoteMessage(const TickerMessage &message)
{
    Note("message", {TableAt(&message, 0), message.mId, message.mFlags, Ptr(message.mText), Ptr(message.mFont),
                     uint32_t(message.mExtent.left), uint32_t(message.mExtent.right), message.mForeColor, message.mBackColor,
                     message.mUnidentified2c, message.mUnidentified30, message.mNotify.mId, message.mNotify.mData1,
                     message.mNotify.mNumber, message.mNotify.mData3, message.mCallback == &Clicked, P(message.mCallbackData)});
}

uint32_t IndexOfCurrent(cGZWinTextTicker &ticker)
{
    uint32_t index = 0;
    for (auto it = ticker.mActive.begin(); it != ticker.mActive.end(); ++it, ++index)
        if (it == ticker.mCurrent) return index;
    return ticker.mCurrent == ticker.mActive.end() ? 0x100 : 0x200; // 0x200: null at first, or of a message that is gone
}

void NoteTicker(cGZWinTextTicker &ticker)
{
    Note("tables", {TableAt(&ticker, 0), TableAt(&ticker, 4)});
    NoteWindow(ticker);
    Note("ticker", {uint32_t(ticker.mTimer.mMode), uint32_t(ticker.mTimer.mAccumulated), uint32_t(ticker.mCharacterOffset),
                    Ptr(ticker.mScrollBuffer), ticker.mMessageFlags, uint32_t(ticker.mEncoding), IndexOfCurrent(ticker),
                    Ptr(ticker.mNextCharacter), ticker.mLastId, Ptr(ticker.mFont), Ptr(ticker.mCurrentFont), ticker.mForeColor,
                    ticker.mBackColor, ticker.mSpeed, ticker.mFrequency});
    Note("active", uint32_t(ticker.mActive.size()));
    for (const TickerMessage *message : ticker.mActive) NoteMessage(*message);
    Note("pending", uint32_t(ticker.mPending.size()));
    for (const TickerMessage *message : ticker.mPending) NoteMessage(*message);
}

// The class's slots, by face.
struct Use {
    cGZWinTextTicker *ticker;
    void *Face() const { return ticker; }
    void *Win() const { return static_cast<cGZWin *>(ticker); }
};

Use Make(difftest::Context &ctx, bool ours)
{
    using Create = cIGZWinTextTicker *(__cdecl *)();
    cIGZWinTextTicker *const face = ours ? cGZWinTextTicker::Create() : ctx.Original<Create>(0x92f6c0)();
    return {reinterpret_cast<cGZWinTextTicker *>(face)};
}

// Whether the next step would leave the original without a message.
bool RunsOut(cGZWinTextTicker &ticker)
{
    if (!ticker.mPending.empty()) return false;
    return ticker.mActive.empty() ||
           (ticker.mCurrent == std::prev(ticker.mActive.end()) && (*ticker.mCurrent)->mExtent.right < int32_t(ticker.mSpeed));
}

uint32_t AddMessage(const Use &use, std::mt19937 &rng)
{
    static constexpr uint32_t kColors[] = {kTransparent, 0, 0xffffff, 0x808080};
    cIGZString *const text = gTexts[rng() % 8 ? rng() % 3 : 3].Face(); // now and then an empty one
    const uint32_t fore = kColors[rng() % 4], back = kColors[rng() % 4], flags = rng() % 4;
    if (rng() % 2) {
        const cGZMessage notify{rng() % 3 ? 0x1234 + rng() % 9 : 0, rng(), nullptr, rng()};
        return CallAt<uint32_t>(use.Face(), 3, text, fore, back, flags, rng() % 4 ? &notify : nullptr);
    }
    return CallAt<uint32_t>(use.Face(), 4, text, fore, back, flags, rng() % 4 ? &Clicked : nullptr,
                            reinterpret_cast<void *>(uintptr_t(rng() % 0x10000)));
}

// A draw with `waited` milliseconds since the last step (mode 1: the raw count, so the clock is not read).
void Draw(const Use &use, uint32_t waited)
{
    Around(*use.ticker); // Activate and Teardown take these from the window's parents, of which there are none
    cRZStopwatch &timer = use.ticker->mTimer;
    timer.mMode = 1;
    timer.mStart = 0;
    timer.mAccumulated = waited;
    Note("drawn", CallAt<bool>(use.Win(), 101));
    Note("restarted", timer.mStart != 0);
}

} // namespace

DIFF_TEST(WinTextTicker_Run, 0x9603a8)
{
    Services services;
    for (const uint32_t seed : fuzz::Seeds(400)) {
        const auto run = [&](bool ours) {
            std::mt19937 rng(seed);
            const int32_t width = 20 + int32_t(rng() % 60);
            World(services, width);
            if (rng() % 8 == 0) gCharacterWidth = 0; // messages that are out before they are written
            if (rng() % 8 == 0) gFonts[rng() % 2].Returns(56, Bool(false));

            const Use use = Make(ctx, ours);
            cGZWinTextTicker &ticker = *use.ticker;
            NoteTicker(ticker);
            Around(ticker);
            if (rng() % 2) CallAt<void>(use.Win(), 64, 5, 7, 5 + width, 30); // SetArea
            if (rng() % 4 == 0) Note("no font", AddMessage(use, rng));
            Note("font", CallAt<bool>(use.Face(), 7, &gFonts[0]));
            CallAt<void>(use.Face(), 8, uint32_t(1 + rng() % (rng() % 4 ? 12 : 70)));
            for (uint32_t i = rng() % 3; i > 0; --i) Note("id", AddMessage(use, rng));

            gMade.fake.Returns(3, Bool(seed % 16 != 0));
            gMade.failingLocks = rng() % 4 ? 0 : rng();
            ticker.mCharacterOffset = int32_t(rng() % 9); // as a step before the activation leaves it
            Note("activated", CallAt<bool>(use.Win(), 4));
            Note("started", ticker.mTimer.mStart != 0);
            NoteTicker(ticker);
            if (seed % 16 == 0) gMade.fake.Returns(3, Bool(true)), Note("activated", CallAt<bool>(use.Win(), 4));

            for (uint32_t act = 0; act < 80; ++act) {
                const uint32_t what = rng() % 32;
                if (what == 0) {
                    Note("id", AddMessage(use, rng));
                } else if (what == 1) {
                    Note("removed", CallAt<bool>(use.Face(), 5, 1 + rng() % (ticker.mLastId + 1)));
                } else if (what == 2) {
                    Note("font", CallAt<bool>(use.Face(), 7, &gFonts[rng() % 2]));
                } else if (what == 3) {
                    if (rng() % 3 == 0) Note("cleared", CallAt<bool>(use.Face(), 6));
                } else if (what == 4) {
                    CallAt<void>(use.Face(), 9, uint32_t(rng() % 100));
                    Note("frequency", CallAt<uint32_t>(use.Face(), 11));
                    Note("speed", CallAt<uint32_t>(use.Face(), 10));
                } else if (what < 8) {
                    // On and next to a message's sides, and anywhere.
                    int32_t x = int32_t(rng() % 120) - 10;
                    if (!ticker.mActive.empty() && rng() % 2)
                        x = (rng() % 2 ? ticker.mActive.front()->mExtent.left : ticker.mActive.back()->mExtent.right) - int32_t(rng() % 2);
                    Note("mouse", CallAt<bool>(use.Win(), 155, x, 3, 0u));
                } else if (what == 8) {
                    CallAt<void>(use.Face(), 14, nullptr);
                } else if (what == 9) {
                    gMade.failingLocks = rng() % 2 ? 0 : rng();
                } else if (RunsOut(ticker)) {
                    Draw(use, ticker.mFrequency);
                } else {
                    Draw(use, ticker.mFrequency + 1 - uint32_t(rng() % 8 == 0));
                }
                NoteTicker(ticker);
            }

            if (rng() % 2) Note("torn down", CallAt<bool>(use.Win(), 5));
            NoteTicker(ticker);
            const uint32_t flags = seed & 1;
            difftest::FreeRecorder frees;
            void *const returned = CallAt<void *>(use.Win(), 170, flags);
            Note("destroyed", {returned == use.ticker || returned == use.Win(), uint32_t(frees.Count())});
            if (!flags) ::operator delete(static_cast<void *>(use.ticker));
        };
        if (!Both(ctx, "WinTextTicker_Run", seed, run)) return;
    }
}

DIFF_TEST(WinTextTicker_Slots, 0x9608b2)
{
    Services services;
    for (const uint32_t seed : fuzz::Seeds(8)) {
        const auto run = [&](bool ours) {
            World(services);
            const Use use = Make(ctx, ours);
            Around(*use.ticker);
            CallAt<bool>(use.Face(), 7, &gFonts[0]);
            CallAt<bool>(use.Face(), 7, nullptr);
            CallAt<bool>(use.Face(), 7, &gFonts[1]);
            for (void *const face : {use.Face(), use.Win()}) {
                for (const uint32_t iid : {cIGZWinTextTicker::kIID, cIGZWin::kIid, 1u, cIGZMessageTarget::kIid, 0x12345u}) {
                    void *out = nullptr;
                    const bool found = CallAt<bool>(face, 0, iid, &out);
                    Note("found", {found, P(out) ? P(out) - P(use.ticker) : 0xffffu, use.ticker->cGZWin::mRefCount});
                }
                Note("counts", {CallAt<uint32_t>(face, 1), CallAt<uint32_t>(face, 2)});
            }
            Note("null out", CallAt<bool>(use.Face(), 0, cIGZWinTextTicker::kIID, static_cast<void **>(nullptr)));
            Note("window", CallAt<uint32_t>(use.Face(), 12) - P(use.ticker));
            const cRZString caption("not kept");
            CallAt<void>(use.Win(), 90, &caption);
            gManager.Returns(10, Bool(seed & 1));
            Note("key down", CallAt<bool>(use.Win(), 151, 0x41u + seed, seed * 3));
            Note("key up", CallAt<bool>(use.Win(), 152, 0x41u + seed, seed * 5));

            // The messages' two slots of its own, on their own.
            std::mt19937 rng(seed);
            CallAt<void>(use.Face(), 13);
            for (uint32_t i = 0; i < 3; ++i) AddMessage(use, rng);
            CallAt<void>(use.Face(), 13);
            NoteTicker(*use.ticker);
            CallAt<void>(use.Face(), 13);
            NoteTicker(*use.ticker);
            for (int32_t x = 60; x < 120; x += 1 + int32_t(rng() % 5)) CallAt<bool>(use.Win(), 155, x, 0, 0u);
            CallAt<void *>(use.Win(), 170, 1u);
        };
        if (!Both(ctx, "WinTextTicker_Slots", seed, run)) return;
    }
}

// The deviations: a step with nothing to show moves the line and stops, also when the last message leaves in it.
DIFF_TEST(WinTextTicker_NoMessages, 0)
{
    Services services;
    ++ctx.cases;
    auto out = drawfx::Side([&] { World(services); }, [&] {
        const Use use = Make(ctx, true);
        cGZWinTextTicker &ticker = *use.ticker;
        CallAt<void>(use.Win(), 64, 0, 0, 60, 12); // SetArea
        CallAt<bool>(use.Face(), 7, &gFonts[0]);
        CallAt<bool>(use.Win(), 4);
        const auto step = [&] { Draw(use, ticker.mFrequency + 1); };
        for (uint32_t i = 0; i < 3; ++i) step();
        if (ticker.mNextCharacter || ticker.mCharacterOffset != 3 * int32_t(ticker.mSpeed))
            ctx.Fail("the ticker without messages has a character to write, or did not move");

        CallAt<uint32_t>(use.Face(), 3, gTexts[0].Face(), 1u, 2u, 0u, nullptr);
        step();
        if (ticker.mActive.size() != 1 || ticker.mCurrent != ticker.mActive.begin()) return ctx.Fail("the message was not started");
        ticker.mActive.front()->mExtent.right = 0;
        step();
        if (!ticker.mActive.empty() || ticker.mNextCharacter) ctx.Fail("the message did not leave");
        step();

        // The one being written leaves before an older one: that is written again.
        CallAt<uint32_t>(use.Face(), 3, gTexts[0].Face(), 1u, 2u, 0u, nullptr);
        step();
        CallAt<uint32_t>(use.Face(), 3, gTexts[2].Face(), 1u, 2u, 0u, nullptr);
        for (uint32_t i = 0; i < 100 && ticker.mActive.size() < 2; ++i) step();
        if (ticker.mActive.size() != 2) return ctx.Fail("the second message was not started");
        ticker.mActive.front()->mExtent.right = 500;
        ticker.mActive.back()->mExtent.right = 0;
        step();
        if (ticker.mActive.size() != 1 || ticker.mCurrent != ticker.mActive.begin() || ticker.mActive.front()->mText != gTexts[0].Face())
            ctx.Fail("the older message is not written again");
        CallAt<void *>(use.Win(), 170, 1u);
    });
    uint32_t moved = 0;
    for (const drawfx::Call &call : out.first) moved += call.object == gMade.fake.id && call.slot == 29;
    if (moved < 9) ctx.Fail("the line was moved only %u times", moved);
    for (const std::string &error : out.second) ctx.Fail("%s", error.c_str());
}
