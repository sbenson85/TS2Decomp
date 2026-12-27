// Differential tests for the states of the loading screen (cTSWinProcGameLoad's tick, 0x5c0d83): the start of the game
// from the first notice to the end of the fade-out, each state on its own, and random walks. The world and the narrowings
// are those of tests/ui_winproc_game_load.cpp.
//
// Narrowings of its own:
//   - Getters without an effect are not compared, neither how often nor in which order they are asked: 0x5c0d83 asks the
//     controls for their windows before each use (the bar at 0x5c1b81, 0x5c1bc8 and 0x5c1c34), ours once.
//   - After the end of the fade-out (0x5c1e9b destroys the window, and the procedure goes with it) nothing more is sent.
#include "ui_winproc_game_load_fx.h"

#include <cstdint>
#include <functional>
#include <random>
#include <string>
#include <utility>
#include <vector>

using namespace loadfx;

namespace {

constexpr uint32_t kSimplifiedChinese = 0x11;
constexpr const char *kLogo = "first/b/ealogo_audio.movie";
constexpr const char *kIntro = "other/a/intro_eng_audio.movie";

void WithMovies(LoadWorld &world) { world.files = {kLogo, kIntro}; }
void WithLogoOnly(LoadWorld &world) { world.files = {kLogo}; }
void WithNotices(LoadWorld &world)
{
    world.languageId = kSimplifiedChinese;
    world.Text_(kStringGroup, 0x99, 0x1c, "the first notice");
    world.Text_(kStringGroup, 0x99, 0x1d, "the second notice, which is a little longer");
}
bool IsGone(const LoadWorld &world) { return world.desk.children.empty(); }

void TickFor(Screen &screen, LoadWorld &world, uint32_t milliseconds, uint32_t step)
{
    for (uint32_t passed = 0; passed < milliseconds && !IsGone(world); passed += step) {
        world.Wait(step);
        screen.Tick();
    }
}

// The whole start of the game: notices, logo, intro, the loading screen with its tips, and the fade-out.
void RunWholeStart(Screen &screen, LoadWorld &world, bool skipsIntro)
{
    screen.Send(0xa2bf8ad5u);
    screen.Tick(); // the first notice
    TickFor(screen, world, 5200, 400);
    screen.Tick(); // the second
    TickFor(screen, world, 5200, 400);
    screen.Tick(); // the logo starts
    TickFor(screen, world, 900, 300);
    world.moviePlaying = false;
    TickFor(screen, world, 900, 100);
    world.moviePlaying = true;
    TickFor(screen, world, 900, 300); // the intro
    if (skipsIntro) screen.Send(WindowMessage::kCommand, Loader::kCommandButtonClick);
    else world.moviePlaying = false;
    TickFor(screen, world, 200, 100); // the loading screen
    screen.Step(false, 0x501);
    TickFor(screen, world, 2400, 90); // the movie fades, the first tip comes in
    world.animationPlaying = true;
    for (uint32_t step = 0; step < 9; ++step) {
        screen.Step(false, 0x510 + step);
        TickFor(screen, world, 700, 70);
        world.animationPlaying = !world.animationPlaying;
        TickFor(screen, world, 600, 100);
        screen.Send(0xa2bf8aceu);
    }
    screen.Step(true, 0x520);
    TickFor(screen, world, 500, 50);
    world.animationPlaying = true;
    TickFor(screen, world, 300, 100);
    world.animationPlaying = false;
    TickFor(screen, world, 1800, 50); // the fade-out
}

} // namespace

DIFF_TEST(TSWinProcGameLoad_WholeStart, 0x5c0d83)
{
    LoadStands stands;
    const std::vector<Variant<LoadWorld>> variants = {
        {"all there", [](LoadWorld &w) { WithMovies(w), WithNotices(w); }},
        {"no notices", WithMovies},
        {"no movies", WithNotices},
        {"no logo", [](LoadWorld &w) { w.files = {kIntro}; }},
        {"no intro", [](LoadWorld &w) { w.files = {kLogo}; }},
        {"nothing", AsItIs},
        {"no animation", [](LoadWorld &w) { WithMovies(w), w.animationThere = false; }},
        {"no player", [](LoadWorld &w) { WithMovies(w), w.missingClasses = {kPlayerClass}; }},
        {"a short animation", [](LoadWorld &w) { WithMovies(w), w.frameCount = 50; }},
    };
    // Every way leads to the message the startup controller waits for, and in the end the screen's window goes.
    for (const char *milestone : {"post 0x4ce93d2d", "desk.DestroyWindow(screen)"}) {
        for (const auto &variant : variants) {
            for (bool skipsIntro : {false, true}) {
                CompareScreens(ctx, "whole start, " + variant.name + (skipsIntro ? ", skipped" : ""), milestone, variant.tweak,
                               [&](Screen &screen, LoadWorld &world) { RunWholeStart(screen, world, skipsIntro); });
            }
        }
    }
    // The way through the movies.
    uint64_t logo = 0, intro = 0, fading = 0;
    CompareScreens(ctx, "whole start, the movies", "post 0xeded3807", WithMovies, [&](Screen &screen, LoadWorld &world) {
        RunWholeStart(screen, world, false);
        logo += Holds("state 3,"), intro += Holds("state 7,"), fading += Holds("movie3.win.SetTag");
    });
    fuzz::RequireOccurred(ctx, "the logo played", logo, 2);
    fuzz::RequireOccurred(ctx, "the intro played", intro, 2);
}

DIFF_TEST(TSWinProcGameLoad_Notices, 0x5c0d83)
{
    LoadStands stands;
    const std::vector<Variant<LoadWorld>> variants = {
        {"both", WithNotices},
        {"another language", [](LoadWorld &w) { WithNotices(w), w.languageId = 0x12; }},
        {"no languages", [](LoadWorld &w) { WithNotices(w), w.hasLanguages = false; }},
        {"empty", [](LoadWorld &w) { WithNotices(w), w.Text_(kStringGroup, 0x99, 0x1c, ""); }},
        {"empty second", [](LoadWorld &w) { WithNotices(w), w.Text_(kStringGroup, 0x99, 0x1d, ""); }},
        {"no text class", [](LoadWorld &w) { WithNotices(w), w.missingClasses = {kTextClass}; }},
        {"no font", [](LoadWorld &w) { WithNotices(w), w.missingFonts[0x4a9c7970] = true; }},
    };
    for (const auto &variant : variants) {
        for (State state : {State::kFirstNotice, State::kSecondNotice}) {
            CompareScreens(ctx, "notice, " + variant.name + N(static_cast<int32_t>(state)), "message 0x1c 1", variant.tweak,
                           [&](Screen &screen, LoadWorld &world) {
                               screen->mState = state;
                               screen->mBackgroundColor = 0x12345678;
                               screen.Tick();
                               for (uint32_t wait : {4999u, 1u, 1u, 0u, 5000u, 1u}) {
                                   if (screen->mState == State::kStartLogo) break;
                                   world.Wait(wait);
                                   screen.Tick();
                               }
                           });
        }
    }
}

DIFF_TEST(TSWinProcGameLoad_Script, 0x5c0d83)
{
    LoadStands stands;
    for (int32_t size : {0, 100, 555, 1500}) {
        CompareScreens(ctx, "script " + N(size), "page.SetArea", AsItIs, [&](Screen &screen, LoadWorld &world) {
            auto &page = world.Make<Win>("page", 0x90);
            world.Equip(page);
            page.width = size, page.height = size * 2 / 3;
            {
                difftest::NotCounted quiet;
                world.scripts[0x0d373dfa] = &page;
            }
            screen->mState = State::kOpenScript;
            screen->mBackgroundColor = 0x12345678;
            screen.Tick();
            for (uint32_t wait : {0u, 4000u, 1u, 1u}) {
                if (screen->mState != State::kScript) break;
                world.Wait(wait);
                screen.Tick();
            }
        });
    }
}

// The intro starts, or is skipped, while the logo is still there.
DIFF_TEST(TSWinProcGameLoad_StartIntro, 0x5c0d83)
{
    LoadStands stands;
    for (bool skips : {false, true}) {
        for (bool hasIntro : {false, true}) {
            CompareScreens(ctx, std::string("intro") + (skips ? ", skipped" : "") + (hasIntro ? "" : ", not there"),
                           skips ? "skips 1" : "screen.DestroyWindow", hasIntro ? WithMovies : WithLogoOnly,
                           [&](Screen &screen, LoadWorld &world) {
                               screen->mState = State::kStartLogo;
                               screen.Tick();
                               screen->mState = State::kStartIntro;
                               screen->mSkips = skips;
                               LogScreen(*screen.subject.get());
                               for (int i = 0; i < 3; ++i) world.Wait(50), screen.Tick();
                           });
        }
    }
}

// Each part of the loading screen may be missing.
DIFF_TEST(TSWinProcGameLoad_Build, 0x5c0d83)
{
    LoadStands stands;
    const std::vector<Variant<LoadWorld>> variants = {
        {"all there", AsItIs},
        {"no bitmaps", [](LoadWorld &w) { w.missingClasses = {kBitmapClass}; }},
        {"no texts", [](LoadWorld &w) { w.missingClasses = {kTextClass}; }},
        {"no texts and bar", [](LoadWorld &w) { w.missingClasses = {kTextClass, kFlatRectClass}; }},
        {"no player", [](LoadWorld &w) { w.missingClasses = {kPlayerClass}; }},
        {"no animation", [](LoadWorld &w) { w.animationThere = false; }},
        {"no fonts", [](LoadWorld &w) { w.missingFonts[0x0a9c7973] = w.missingFonts[0x4a809916] = true; }},
        {"another year", [](LoadWorld &w) { w.Text_(kStringGroup, 0x9a, 6, "(c) 2010"); }},
        {"a year at the start", [](LoadWorld &w) { w.Text_(kStringGroup, 0x9a, 6, "2009 and 2009"); }},
        {"no line", [](LoadWorld &w) { w.Text_(kStringGroup, 0x9a, 6, ""); }},
        {"a small window", [](LoadWorld &w) { w.desk.width = 300, w.desk.height = 200; }},
    };
    for (const auto &variant : variants) {
        for (bool hasButton : {false, true}) {
            CompareScreens(ctx, "build, " + variant.name + N(hasButton), "post 0x4ce93d2d", variant.tweak,
                           [&](Screen &screen, LoadWorld &world) {
                               if (hasButton) world.Give(screen->mSkipButton, kButtonClass);
                               screen->mState = State::kBuildLoadingScreen;
                               screen.Tick();
                           });
        }
    }
    // The intro without its button.
    const auto withoutButton = [](LoadWorld &w) { WithMovies(w), w.missingClasses = {kButtonClass}; };
    CompareScreens(ctx, "intro without a button", "state 7,", withoutButton, [](Screen &screen, LoadWorld &world) {
        screen->mState = State::kStartIntro;
        TickFor(screen, world, 300, 100);
    });
}

// Any order of ticks, waits, clicks, load steps and movies that end, from any state the screen can be in.
DIFF_TEST(TSWinProcGameLoad_Walk, 0x5c0d83)
{
    LoadStands stands;
    uint64_t built = 0, gone = 0, scrolled = 0, faded = 0, skipped = 0, waited = 0;
    for (uint32_t seed : fuzz::Seeds(250)) {
        const auto build = [&](LoadWorld &world) {
            std::mt19937 rng(seed * 31 + 7);
            if (rng() % 4) world.files.insert(kLogo);
            if (rng() % 4) world.files.insert(kIntro);
            if (rng() % 3 == 0) WithNotices(world);
            world.animationThere = rng() % 5 != 0;
            world.frameCount = 1 + rng() % 200;
            world.screen.width = 300 + rng() % 1500, world.screen.height = 200 + rng() % 1000;
            world.desk.width = world.screen.width, world.desk.height = world.screen.height;
            world.movieWidth = 1 + rng() % 1500, world.movieHeight = 1 + rng() % 1000;
        };
        CompareScreens(ctx, "walk, seed " + std::to_string(seed), "message 0x1c 1", build, [&](Screen &screen, LoadWorld &world) {
            std::mt19937 rng(seed);
            constexpr State kStarts[] = {State::kFirstNotice, State::kStartLogo, State::kStartIntro, State::kBuildLoadingScreen};
            screen->mState = kStarts[rng() % std::size(kStarts)];
            if (seed % 3 == 0) screen->mStateWatch.Start(); // the states stop it before the next one uses it
            uint32_t sent = 0;
            for (int step = 0; step < 120 && !IsGone(world); ++step) {
                switch (rng() % 12) {
                case 0: screen.Step(rng() % 6 == 0, 0x500 + sent++); break;
                case 1: world.moviePlaying = rng() % 2 != 0; break;
                case 2: world.animationPlaying = rng() % 3 == 0; break;
                case 3:
                    if (rng() % 3 == 0) screen.Send(rng() % 2 ? WindowMessage::kMouseDown : WindowMessage::kKeyDown);
                    break;
                case 4: screen.Send(0xa2bf8aceu); break;
                case 5: world.Wait(rng() % 5100); break;
                case 6: world.Wait(400); break;
                default:
                    world.Wait(rng() % 120);
                    screen.Tick();
                }
            }
            built += Holds("post 0x4ce93d2d"), gone += IsGone(world), scrolled += Holds(".MoveTo("), faded += Holds(".SetTag(");
            skipped += Holds("skips 1"), waited += Holds("a step waits");
        });
    }
    fuzz::RequireOccurred(ctx, "the loading screen was built", built, 200);
    fuzz::RequireOccurred(ctx, "the screen went", gone, 60);
    fuzz::RequireOccurred(ctx, "a tip scrolled", scrolled, 200);
    fuzz::RequireOccurred(ctx, "something faded", faded, 100);
    fuzz::RequireOccurred(ctx, "a movie was skipped", skipped, 50);
    fuzz::RequireOccurred(ctx, "a step waited", waited, 100);
}
