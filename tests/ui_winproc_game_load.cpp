// Differential tests for cTSWinProcGameLoad (0xc8 bytes, vtables 0xdd90a8, +4 0xdd90c0, +8 0xdd90d8), the screens the game
// shows while it starts. docs/subsystems/ui-game/game-state-and-save.md, "The loading screen and the Reia player".
//
// Each scenario runs on an object the original built and on ours, in the world of tests/ui_winproc_game_load_fx.h, and the
// logs must be the same: every call with an effect in its order, and all the screen holds after every message.
// tests/ui_winproc_game_load_states.cpp has the states (0x5c0d83).
//
// Narrowings: where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked: 0x5c1f6f asks the
//     picture for its area once for each edge (0x5c205c to 0x5c20a4), ours once.
//   - 0x5c014a leaves the window and its size unset (0x5c0188 stores +0x14 and 0x5c018f +0x1c, nothing +0x18, +0x20 or
//     +0x24), ours clears them: compared once 0x5c0b82 set them.
//   - 0x5c089b goes on without a decoder at 0x5c08e4 and crashes; the class is always there in the game. Ours gives up,
//     which TSWinProcGameLoad_StartMovie checks on our side alone.
//   - 0x5c07b2 is asked for fractions from 0 to 1 only, which is all 0x5c0d83 asks for.
#include "ui_winproc_game_load_fx.h"
#include "vt_pairs.h"

#include <cstdint>
#include <functional>
#include <initializer_list>
#include <random>
#include <string>
#include <vector>

using namespace loadfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcGameLoad+0", Loader::kOriginalVTable, &Loader::OwnVTable},
    {"cTSWinProcGameLoad+4", Loader::kOriginalWinProcVTable, &Loader::OwnWinProcVTable},
    {"cTSWinProcGameLoad+8", Loader::kOriginalMessageTargetVTable, &Loader::OwnMessageTargetVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

int32_t Pick(std::mt19937 &rng, int32_t from, int32_t to)
{
    return from + static_cast<int32_t>(rng() % static_cast<uint32_t>(to - from + 1));
}
bool Coin(std::mt19937 &rng) { return (rng() >> 7 & 1) != 0; }

// Any of the screen's parts, each there or not.
void GiveParts(Screen &screen, LoadWorld &world, uint32_t parts, std::mt19937 &rng)
{
    const auto place = [&rng](Control &control) {
        control.window.left = Pick(rng, -50, 900), control.window.top = Pick(rng, -50, 700);
        control.window.width = Pick(rng, 0, 1300), control.window.height = Pick(rng, 0, 1000);
    };
    if (parts & 1) place(world.Give(screen->mAnimation, kPlayerClass));
    if (parts & 2) place(world.Give(screen->mPicture, kBitmapClass));
    if (parts & 4) place(world.Give(screen->mSkipButton, kButtonClass));
    if (parts & 8) place(world.Give(screen->mBackground, kBitmapClass));
    if (parts & 16) place(world.Give(screen->mCopyright, kTextClass));
    if (parts & 32) {
        Control &bar = world.Give(screen->mTipBar, kFlatRectClass);
        place(bar);
        if (parts & 64) place(world.Give(screen->mLastTip, kTextClass, &bar.window));
        if (parts & 128) place(world.Give(screen->mTip, kTextClass, &bar.window));
    }
}
constexpr uint32_t kAllParts = 0x100;

} // namespace

DIFF_TEST(TSWinProcGameLoad_Lifetime, 0x5c014a) // and 0x5c0240
{
    LoadStands stands;
    const std::function<void(Loader &, World &)> fill = [](Loader &screen, World &world) {
        Fill(world, screen.mScript, "script"), Fill(world, screen.mMovie, "movie"), Fill(world, screen.mMovieFile, "file");
        Fill(world, screen.mAnimation, "animation"), Fill(world, screen.mUnidentified38, "unidentified");
        Fill(world, screen.mSkipButton, "button"), Fill(world, screen.mPicture, "picture");
        Fill(world, screen.mBackground, "background"), Fill(world, screen.mTipBar, "bar");
        Fill(world, screen.mLastTip, "last tip"), Fill(world, screen.mTip, "tip");
        Fill(world, screen.mCopyright, "copyright"), Fill(world, screen.mDeferredStep, "step");
    };
    CheckLifetime<Loader>(ctx, "GameLoad", fill, [](const Loader &loader) {
        auto &screen = const_cast<Loader &>(loader);
        screen.mWindow = nullptr; // see the narrowings
        screen.mWidth = screen.mHeight = 0;
        LogScreen(screen);
        Log("modes " + N(screen.mScrollWatch.mMode) + N(screen.mTipWatch.mMode) + N(screen.mStateWatch.mMode));
        for (uint32_t id : screen.mMessageIds) Log("listens to " + X(id));
    });
}

DIFF_TEST(TSWinProcGameLoad_Create, 0x5c0777) // and 0x5c0864, 0x5bead8
{
    LoadStands stands;
    std::vector<std::string> original;
    for (Route route : {Route::kOriginal, Route::kOurs}) {
        LoadWorld world(ctx);
        gLog.clear();
        const auto create = route == Route::kOriginal ? ctx.Original<cITSWinProcTransitionScreen *(__cdecl *)()>(0x5c0777)
                                                      : &Loader::Create;
        for (uint32_t references : {0u, 1u, 2u, 3u}) {
            difftest::AllocationCounter counter;
            auto *const screen = reinterpret_cast<uint8_t *>(create());
            auto &fields = *reinterpret_cast<Loader *>(screen);
            Log(N(static_cast<int32_t>(_msize(screen))) + " bytes, " + N(static_cast<int32_t>(fields.mRefCount)) + " references");
            fields.mWindow = nullptr; // see the narrowings
            fields.mWidth = fields.mHeight = 0;
            // Every face counts for the whole object and knows the others.
            for (uint32_t face : {0u, 4u, 8u}) {
                for (uint32_t iid : {1u, 0x2ca3dcdbu, 0x22e85d8eu, 0x452294aau, 0x4522949au, 0x999u, 0u}) {
                    void *out = reinterpret_cast<void *>(0x5a5a5a5a);
                    const bool known = CallSlot<bool>(screen + face, 0, iid, &out);
                    Log("+" + N(static_cast<int32_t>(face)) + " " + X(iid) + " " +
                        (known ? "is at +" + N(static_cast<int32_t>(U(out) - U(screen))) : "unknown, " + X(U(out))) + ", " +
                        N(static_cast<int32_t>(fields.mRefCount)) + " references");
                }
                Log("one more: " + N(static_cast<int32_t>(CallSlot<uint32_t>(screen + face, 1))));
                Log("one less: " + N(static_cast<int32_t>(CallSlot<uint32_t>(screen + face, 2))));
            }
            // Slots 3 and 4 of the first face, and the one of the window procedure that hears of no message.
            CallSlot<void>(screen, 3, 0x1234u);
            CallSlot<void>(screen, 4, 0x4321u);
            Log("hears " + N(CallSlot<bool>(screen + 4, 4, nullptr, 7u, 1u, 2u, 3u)));
            LogScreen(fields);

            fields.mRefCount = references;
            const uint32_t face = references % 3 * 4;
            bool freed = false;
            for (int release = 0; release < 3 && !freed; ++release) {
                difftest::FreeRecorder frees;
                const uint32_t left = CallSlot<uint32_t>(screen + face, 2);
                frees.Stop();
                freed = frees.Freed(screen);
                Log("released, " + N(static_cast<int32_t>(left)) + (freed ? ", gone" : ""));
            }
            const int64_t blocks = counter.Blocks();
            Expect(ctx, 0, static_cast<uint32_t>(blocks), "blocks left");
            Expect(ctx, 1, freed, "freed");
        }
        if (route == Route::kOriginal) original = gLog;
        else SameLogs(ctx, "create", original, gLog);
    }
}

DIFF_TEST(TSWinProcGameLoad_Messages, 0x5c06a6) // and 0x5c0d7a, 0x5c21cf
{
    LoadStands stands;
    CompareScreens(ctx, "every message", "message 0x1c 1", AsItIs, [](Screen &screen, LoadWorld &world) {
        for (const auto &[from, to] : {std::pair{0u, 0x60u}, std::pair{0xa2bf8ac0u, 0xa2bf8ae0u}}) {
            for (uint32_t id = from; id <= to; ++id) {
                for (uint32_t param1 : {0u, Loader::kCommandButtonClick, 0x187259f6u}) {
                    screen->mSkips = false;
                    screen->mState = State::kScript;
                    screen.Send(id, param1, param1);
                }
            }
        }
        for (uint32_t id : {uint32_t(WindowMessage::kCommand), 7u, 0x1cu, 0xa2bf8acfu, 0xa2bf8ad5u}) {
            WindowMessage message = Message(id, Loader::kCommandButtonClick);
            screen->mSkips = false;
            Log("without a window " + N(screen.subject.CallFace<bool>(4, 3, nullptr, &message)));
            LogScreen(*screen.subject.get());
        }
        for (uint32_t color : {0xff01233eu, 0x01ffffffu, 0x0001233eu, 0x80000000u, 0u}) {
            screen->mBackgroundColor = color;
            world.screen.width += 5;
            screen.Send(0xa2bf8aceu);
        }
    });
}

DIFF_TEST(TSWinProcGameLoad_AttachAndDetach, 0x5c0b82) // and 0x5c0c89
{
    LoadStands stands;
    uint64_t detached = 0;
    for (uint32_t seed : fuzz::Seeds(80)) {
        CompareScreens(ctx, "attach, seed " + std::to_string(seed), "game.SetDeferLoadStep(1)", AsItIs,
                       [&](Screen &screen, LoadWorld &world) {
                           std::mt19937 rng(seed);
                           if (seed % 5 == 0) world.MakePlain(world.screen);
                           screen->mWindow = nullptr;
                           world.desk.width = Pick(rng, 640, 2000), world.desk.height = Pick(rng, 480, 1200);
                           if (Coin(rng)) screen->mStateWatch.Start(), screen->mTipWatch.Start();
                           world.Wait(rng() % 5000);
                           screen.Send(0xa2bf8ad5u);
                           if (Coin(rng)) screen->mTipWatch.Start();
                           world.Wait(rng() % 5000);
                           GiveParts(screen, world, seed % 7 == 0 ? 0xff : rng() & 0xff, rng);
                           screen.Send(0xa2bf8ad6u);
                           detached += Holds("screen.DestroyWindow");
                       });
    }
    fuzz::RequireOccurred(ctx, "a part was destroyed with the screen", detached, 40);
}

DIFF_TEST(TSWinProcGameLoad_Layout, 0x5c1f6f)
{
    LoadStands stands;
    for (uint32_t seed : fuzz::Seeds(400)) {
        CompareScreens(ctx, "layout, seed " + std::to_string(seed), "message 0xa2bf8ad3 0", AsItIs,
                       [&](Screen &screen, LoadWorld &world) {
                           std::mt19937 rng(seed);
                           GiveParts(screen, world, rng() & 0xff, rng);
                           world.desk.left = Pick(rng, -9, 9), world.desk.top = Pick(rng, -9, 9);
                           world.desk.width = Pick(rng, 100, 2000), world.desk.height = Pick(rng, 100, 1200);
                           world.animationWidth = Pick(rng, 1, 1500), world.animationHeight = Pick(rng, 1, 1300);
                           screen.Send(0xa2bf8ad3u);
                       });
    }
}

DIFF_TEST(TSWinProcGameLoad_StartMovie, 0x5c089b)
{
    LoadStands stands;
    uint64_t played = 0;
    const std::vector<std::set<std::string>> places = {
        {}, {"first/a/m.movie"}, {"first/b/m.movie"}, {"other/a/m.movie"}, {"other/b/m.movie", "first/b/m.movie"}, {"m.movie"}};
    for (uint32_t seed : fuzz::Seeds(300)) {
        const auto build = [&](LoadWorld &world) {
            std::mt19937 rng(seed + 77);
            world.files = places[seed % places.size()];
            world.fileOpens = rng() % 6 != 0;
            if (rng() % 8 == 0) world.firstFolders.clear();
            if (rng() % 8 == 0) world.otherFolders.clear();
        };
        const auto start = [&](Screen &screen, LoadWorld &world) {
            std::mt19937 rng(seed);
            world.movieWidth = Pick(rng, 1, 1920), world.movieHeight = Pick(rng, 1, 1080);
            world.screen.width = Pick(rng, 1, 1920), world.screen.height = Pick(rng, 1, 1200);
            if (rng() % 3 == 0) world.Give(screen->mMovie, kMovieClass); // let go, but its window stays
            if (rng() % 3 == 0) screen->mMovieFile = world.MakeOf(kFileClass)->As<cIGZFile>();
            const cRZString name("m.movie");
            Log("started " + N(Member(ctx, screen.subject, 0x5c089b, &Loader::StartMovie, name, seed % 4 != 0)));
            played += Holds("Play");
        };
        CompareScreens(ctx, "start movie, seed " + std::to_string(seed), "started", build, start);
    }
    fuzz::RequireOccurred(ctx, "a movie was played", played, 200);

    // Exact width-fit boundary where integer truncation differs between > and >= (600*640/481 == 798 vs 798*481/640 == 599).
    CompareScreens(
        ctx, "start movie exact width boundary", "Play",
        [](LoadWorld &world) {
            world.files = {"first/a/m.movie"};
            world.fileOpens = true;
        },
        [&](Screen &screen, LoadWorld &world) {
            world.movieWidth = 640, world.movieHeight = 481;
            world.screen.width = 798, world.screen.height = 600;
            const cRZString name("m.movie");
            Log("started " + N(Member(ctx, screen.subject, 0x5c089b, &Loader::StartMovie, name, true)));
        });

    // Ours alone: without a decoder there is no movie.
    LoadWorld world(ctx);
    world.missingClasses = {kMovieClass};
    world.files = {"first/a/m.movie"};
    Subject<Loader> subject(ctx, Route::kOurs);
    subject->mWindow = world.screen.As<cIGZWin>();
    Expect(ctx, 0, subject->StartMovie(cRZString("m.movie"), true), "a movie without a decoder");
    Expect(ctx, 0, static_cast<uint32_t>(world.screen.children.size()), "windows without a decoder");
}

DIFF_TEST(TSWinProcGameLoad_CloseMovie, 0x5c03a1)
{
    LoadStands stands;
    for (int parts = 0; parts < 4; ++parts) {
        CompareScreens(ctx, "close movie " + N(parts), parts & 2 ? ".Close" : "state 0", AsItIs,
                       [&](Screen &screen, LoadWorld &world) {
                           if (parts & 1) world.Give(screen->mMovie, kMovieClass);
                           if (parts & 2) screen->mMovieFile = world.MakeOf(kFileClass)->As<cIGZFile>();
                           Member(ctx, screen.subject, 0x5c03a1, &Loader::CloseMovie);
                       });
    }
}

DIFF_TEST(TSWinProcGameLoad_BlendColors, 0x5c07b2)
{
    const auto original = ctx.Original<uint32_t *(__cdecl *)(uint32_t *, const uint32_t *, const uint32_t *, float)>(0x5c07b2);
    const auto check = [&](uint32_t from, uint32_t to, float fraction) {
        uint32_t blended = 0x5a5a5a5a;
        const uint32_t *const result = original(&blended, &from, &to, fraction);
        ++ctx.cases;
        if (result != &blended) ctx.Fail("the original gives another colour's address");
        const uint32_t ours = Loader::BlendColors(from, to, fraction);
        if (blended != ours) ctx.Fail("%x to %x, %a: original %x, ours %x", from, to, fraction, blended, ours);
    };
    for (uint32_t milliseconds = 0; milliseconds <= 1800; ++milliseconds) {
        check(0xffffffff, 0x00ffffff, static_cast<float>(milliseconds) / 1800);
        check(0x00ff7f01, 0xff00807f, static_cast<float>(milliseconds) / 1800);
    }
    for (uint32_t seed : fuzz::Seeds(20000)) {
        std::mt19937 rng(seed);
        const uint32_t from = rng(), to = rng();
        check(from, to, static_cast<float>(rng() & 0xffffff) / 0xffffff);
    }
}

DIFF_TEST(TSWinProcGameLoad_LoadSteps, 0x5c041c)
{
    LoadStands stands;
    uint64_t tips = 0, posted = 0, last = 0, hidden = 0;
    for (uint32_t seed : fuzz::Seeds(600)) {
        CompareScreens(ctx, "load step, seed " + std::to_string(seed), "step ", AsItIs, [&](Screen &screen, LoadWorld &world) {
            std::mt19937 rng(seed);
            GiveParts(screen, world, rng() % 3 ? 0xffu : rng() & 0xff, rng);
            screen->mState = seed % 5 ? State::kLoading : static_cast<State>(rng() % 14);
            screen->mTipIndex = Pick(rng, 0, 12);
            world.frameCount = seed % 4 ? 160 : Pick(rng, 1, 160);
            if (screen->mTip) world.SetCaption(*reinterpret_cast<Obj *>(screen->mTip.Get())->win, "the tip before");
            if (screen->mCopyright && seed % 3 == 0) reinterpret_cast<Obj *>(screen->mCopyright.Get())->win->flags = 0;
            screen->mTipWatch.Start();
            for (int step = 0; step < 4; ++step) {
                // Often right at one of the two limits.
                constexpr uint32_t kWaits[] = {0, 999, 1000, 1001, 3999, 4000, 4001};
                world.Wait(rng() % 3 ? kWaits[rng() % std::size(kWaits)] : rng() % 6000);
                const bool isLast = rng() % 5 == 0;
                screen.Step(isLast, 0x500 + step, rng() % 9 ? Loader::kMsgDeferredStep : Loader::kMsgLoadingScreenUp);
                last += isLast;
            }
            tips += Holds("PlayUntil"), posted += Holds("post 0x50"), hidden += Holds(".Hide");
        });
    }
    fuzz::RequireOccurred(ctx, "a tip was shown", tips, 200);
    fuzz::RequireOccurred(ctx, "a step went ahead at once", posted, 200);
    fuzz::RequireOccurred(ctx, "the last step", last, 100);
    fuzz::RequireOccurred(ctx, "the copyright line went", hidden, 100);
}
