// Differential tests for the live mode panel's season wheel (docs/subsystems/ui-game.md, "UI bridge and live mode panels"):
//   - cTSUIMultiButton                 (0x10 bytes, vtable 0xe0361c)
//   - cTSUISeasonMultiButton           (0x10 bytes, vtable 0xe029a8)
//   - cTSWinProcSeasonProgressionCtrl  (0x64 bytes, vtable 0xe029b0)
//
// A scenario runs on an object the original built, on ours, and on ours with the image's table and the hook rows in it
// (tests/ui_vacation_dialogs_fx.h); functions that are no slots are the original's code or what their hook row installs.
// The windows, buttons and pictures are fakes that keep state and log what is done to them; the three logs must be the same
// and every reference given back.
// Only calls with an effect are logged: a getter's answer shows in what is done with it.
//
// Slots: cTSUIMultiButton 0 0x7d45fa; cTSWinProcSeasonProgressionCtrl 5 0x7d4619, 6 0x7d4dc0, 7 0x7d4e6e, 13 0x7d4e52.
#include "ui_live_panel_fx.h"

#include "ui/cTSUIMultiButton.h"
#include "ui/cTSWinProcSeasonProgressionCtrl.h"

#include <cstdint>
#include <functional>
#include <string>

using namespace livefx;
using Multi = cTSUIMultiButton;
using Season = cTSUISeasonMultiButton;
using Wheel = cTSWinProcSeasonProgressionCtrl;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSUIMultiButton", Multi::kOriginalVTable, &Multi::OwnVTable},
    {"cTSUISeasonMultiButton", Season::kOriginalVTable, &Season::OwnVTable},
    {"cTSWinProcSeasonProgressionCtrl", Wheel::kOriginalVTable, &Wheel::OwnVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const ClassFacts kMulti{0x10, 0x7dc581, 0x7dc59a, {{0, 0xe0361c, 1}}};
const ClassFacts kSeason{0x10, 0x7d44fe, 0x7dc59a, {{0, 0xe029a8, 1}}};
const ClassFacts kWheel{0x64, 0x7d4516, 0x7d458c, {{0, 0xe029b0, 25}}};

} // namespace

namespace vacdlg {
template <> const ClassFacts &FactsOf<Multi>() { return kMulti; }
template <> const ClassFacts &FactsOf<Season>() { return kSeason; }
template <> const ClassFacts &FactsOf<Wheel>() { return kWheel; }
} // namespace vacdlg

namespace {

// ---- cTSUIMultiButton ------------------------------------------------------------------------------------------------

struct ButtonsWorld : SeasonsWorld {
    Win row{"row", 0x10};
    std::vector<std::unique_ptr<SeasonButton>> buttons;
    explicit ButtonsWorld(difftest::Context &ctx) : SeasonsWorld(ctx) { watched.push_back(&row); }
    void Add(uint32_t id)
    {
        buttons.push_back(std::make_unique<SeasonButton>("button" + X(id), id));
        row.children.push_back(buttons.back().get());
        watched.push_back(buttons.back().get());
    }
};

template <class T> struct Calls {
    difftest::Context &ctx;
    Subject<T> &subject;
    template <class R, class... A> R operator()(uint32_t rva, A... a)
    {
        return CallRva<R>(ctx, subject.route, rva, subject.get(), a...);
    }
};

// Everything the buttons can be asked.
template <class T> void LogButtons(Calls<T> &call, ButtonsWorld &world)
{
    for (uint32_t index = 0; index < 6; ++index) {
        uint32_t id = 0x5555;
        const bool found = call.template operator()<bool>(0x7dc5a8, index, &id);
        Log("button " + N(index) + ": " + N(found) + " " + X(id));
    }
    for (uint32_t id : {0u, 0xa000u, 0xa001u, 0xa002u, 0xa003u, 0xa004u, 0xa007u})
        Log("index of " + X(id) + ": " + N(call.template operator()<int8_t>(0x7dc5dc, id)));
    for (uint32_t rva : {0x7dc61cu, 0x7dc66bu}) {
        uint32_t id = 0x5555;
        const bool found = call.template operator()<bool>(rva, &id);
        Log(X(rva) + ": " + N(found) + " " + X(id));
    }
    Log("on: " + N(call.template operator()<bool>(0x7dc7a7)));
    for (const auto &button : world.buttons)
        Log(button->name + (button->isOn ? " on" : " off") + ((button->window.flags & 1) ? " shown" : " hidden"));
}

template <class T, class Scenario>
void CompareButtons(difftest::Context &ctx, const std::string &what, const std::string &expected,
                    std::initializer_list<uint32_t> ids, Scenario scenario)
{
    Compare<T, ButtonsWorld>(
        ctx, what, expected,
        [&](ButtonsWorld &world) {
            for (uint32_t id : ids) world.Add(id);
        },
        [&](Subject<T> &subject, ButtonsWorld &world) {
            Calls<T> call{ctx, subject};
            scenario(call, world);
        });
}

} // namespace

DIFF_TEST(TSUIMultiButton_Construct, 0x7dc581)
{
    Stands stands;
    CheckConstructor<Multi>(ctx, 0x7dc581, 0x7dc59a, {});
    CheckConstructor<Season>(ctx, 0x7d44fe, 0x7dc59a, {});
    CheckDeleting<Multi>(ctx, 0);
    CheckDeleting<Season>(ctx, 0);
}

DIFF_TEST(TSUIMultiButton_Attach, 0x7dc6c4)
{
    Stands stands;
    struct Case {
        uint32_t first, last, shown;
    };
    for (const Case &c : {Case{0xa000, 0xa003, 0}, Case{0xa000, 0xa003, 0xa002}, Case{0xa000, 0xa003, 0xa009}, Case{0xa001, 0xa002, 0},
                          Case{0xa003, 0xa003, 0}, Case{0xa004, 0xa003, 0}, Case{0xb000, 0xb003, 0}, Case{0xa000, 0xa005, 0xa000}}) {
        const std::string what = X(c.first) + " to " + X(c.last) + ", shown " + X(c.shown);
        const auto attach = [&](Calls<Multi> &call, ButtonsWorld &world) {
            Log("attached " + N(call.operator()<int32_t>(0x7dc6c4, world.row.As<ifaces::cIGZWin>(), c.first, c.last, c.shown)));
            LogButtons(call, world);
        };
        CompareButtons<Multi>(ctx, what, "attached ", {0xa000, 0xa001, 0xa002, 0xa003}, attach);
        CompareButtons<Multi>(ctx, what + ", with gaps", "attached ", {0xa001, 0xa003, 0xa005}, attach);
    }
    CompareButtons<Multi>(ctx, "no window", "attached -1", {0xa000}, [](Calls<Multi> &call, ButtonsWorld &world) {
        Log("attached " + N(call.operator()<int32_t>(0x7dc6c4, static_cast<void *>(nullptr), 0xa000u, 0xa003u, 0u)));
        LogButtons(call, world);
    });
    CompareButtons<Multi>(ctx, "twice", "attached 4", {0xa000, 0xa001}, [](Calls<Multi> &call, ButtonsWorld &world) {
        for (int i = 0; i < 2; ++i)
            Log("attached " + N(call.operator()<int32_t>(0x7dc6c4, world.row.As<ifaces::cIGZWin>(), 0xa000u, 0xa003u, 0u)));
        LogButtons(call, world);
    });
}

DIFF_TEST(TSUIMultiButton_SetOn, 0x7dc7b3)
{
    Stands stands;
    const auto attach = [](Calls<Multi> &call, ButtonsWorld &world) {
        call.operator()<int32_t>(0x7dc6c4, world.row.As<ifaces::cIGZWin>(), 0xa000u, 0xa003u, 0u);
    };
    for (uint32_t on : {0u, 1u, 0x100u, 0x80u}) {
        CompareButtons<Multi>(ctx, "set " + X(on), "SetO", {0xa000, 0xa001, 0xa002}, [&](Calls<Multi> &call, ButtonsWorld &world) {
            attach(call, world);
            for (uint32_t shown : {0xa000u, 0xa002u}) {
                Log("show " + N(call.operator()<bool>(0x7dc821, shown)));
                Log("set " + N(call.operator()<bool>(0x7dc7b3, on)));
                LogButtons(call, world);
            }
            Log("off " + N(call.operator()<bool>(0x7dc7b3, 0u)));
            LogButtons(call, world);
        });
    }
    CompareButtons<Multi>(ctx, "none shown", "set 0", {0xa000, 0xa001}, [&](Calls<Multi> &call, ButtonsWorld &world) {
        attach(call, world);
        Log("show " + N(call.operator()<bool>(0x7dc821, 0xa007u)));
        Log("set " + N(call.operator()<bool>(0x7dc7b3, 1u)));
        LogButtons(call, world);
    });
    CompareButtons<Multi>(ctx, "one is on already", "SetOn", {0xa000, 0xa001, 0xa002}, [&](Calls<Multi> &call, ButtonsWorld &world) {
        attach(call, world);
        world.buttons[1]->isOn = true;
        LogButtons(call, world);
        Log("show " + N(call.operator()<bool>(0x7dc821, 0xa002u)));
        LogButtons(call, world);
        for (const auto &button : world.buttons) button->window.flags |= 1; // more than one is shown
        Log("set " + N(call.operator()<bool>(0x7dc7b3, 1u)));
        LogButtons(call, world);
    });
    CompareButtons<Multi>(ctx, "no buttons", "set 0", {}, [&](Calls<Multi> &call, ButtonsWorld &world) {
        Log("show " + N(call.operator()<bool>(0x7dc821, 0xa000u)));
        Log("set " + N(call.operator()<bool>(0x7dc7b3, 1u)));
        LogButtons(call, world);
    });
}

DIFF_TEST(TSUISeasonMultiButton_Season, 0x7dc8f5)
{
    Stands stands;
    const auto run = [](Calls<Season> &call, ButtonsWorld &world) {
        Log("season " + N(call.operator()<uint32_t>(0x7dc88f)));
        Log("attached " + N(call.operator()<int32_t>(0x7dc8c7, world.row.As<ifaces::cIGZWin>())));
        for (uint32_t season : {0u, 1u, 2u, 3u, 4u, 0xffffffffu}) {
            Log("set " + N(season) + ": " + N(call.operator()<bool>(0x7dc8f5, season)));
            Log("season " + N(call.operator()<uint32_t>(0x7dc88f)));
        }
        for (const auto &button : world.buttons) button->window.flags &= ~1u;
        Log("none shown: " + N(call.operator()<uint32_t>(0x7dc88f)));
        LogButtons(call, world);
    };
    CompareButtons<Season>(ctx, "four", "season 3", {0xa000, 0xa001, 0xa002, 0xa003}, run);
    CompareButtons<Season>(ctx, "two", "season 1", {0xa001, 0xa003}, run);
    CompareButtons<Season>(ctx, "none", "season 4", {}, run);
    CompareButtons<Season>(ctx, "no window", "attached -1", {}, [](Calls<Season> &call, ButtonsWorld &) {
        Log("attached " + N(call.operator()<int32_t>(0x7dc8c7, static_cast<void *>(nullptr))));
    });
    // A fifth button is past the last season.
    CompareButtons<Season>(ctx, "a fifth", "season 4", {0xa000, 0xa001, 0xa002, 0xa003}, [](Calls<Season> &call, ButtonsWorld &world) {
        for (int i = 0; i < 2; ++i) call.operator()<int32_t>(0x7dc8c7, world.row.As<ifaces::cIGZWin>());
        world.buttons[3]->window.flags &= ~1u;
        {
            difftest::NotCounted quiet;
            world.Add(0xa004);
        }
        call.operator()<int32_t>(0x7dc6c4, world.row.As<ifaces::cIGZWin>(), 0xa004u, 0xa004u, 0xa004u);
        Log("season " + N(call.operator()<uint32_t>(0x7dc88f)));
    });
}

// ---- cTSWinProcSeasonProgressionCtrl ---------------------------------------------------------------------------------

namespace {

struct WheelWorld : SeasonsWorld {
    WheelWindow wheel;
    explicit WheelWorld(difftest::Context &ctx) : SeasonsWorld(ctx) { wheel.Watch(*this); }
    template <class T> void RemovePart(T &part)
    {
        for (Win *parent : {&wheel.window, wheel.quarters[0].get(), wheel.quarters[1].get()})
            std::erase(parent->children, static_cast<Obj *>(&part));
    }
};

using Tweak = std::function<void(WheelWorld &)>;
const Tweak kAsItIs = [](WheelWorld &) {};

template <class Scenario>
void CompareWheel(difftest::Context &ctx, const std::string &what, const std::string &expected, const Tweak &tweak,
                  Scenario scenario)
{
    Compare<Wheel, WheelWorld>(ctx, what, expected, tweak, [&](Subject<Wheel> &subject, WheelWorld &world) {
        Calls<Wheel> call{ctx, subject};
        scenario(call, world);
    });
}
int32_t Attach(Calls<Wheel> &call, WheelWorld &world)
{
    return call.operator()<int32_t>(0x7d4638, world.wheel.window.gen.As<ifaces::cIGZWin>());
}
void LogState(Calls<Wheel> &call)
{
    const Wheel *const wheel = call.subject.get();
    Log("quadrant " + N(wheel->mQuadrant) + ", " + N(wheel->mPercent) + "%, window " + NameOf(U(wheel->mWindow.Get())));
}

const int32_t kDays[][2] = {{0, 0}, {1, 0}, {3, 0}, {5, 0}, {6, 0}, {10, 0}, {19, 0}, {20, 0}, {21, 0}, {2, 1}, {0, 1}, {1, 4},
                            {4, 6}, {0, -1}, {3, -1}, {-1, 0}, {-1, -1}, {3, -2}, {0, 100}, {2, 0}, {7, 3}};

} // namespace

DIFF_TEST(TSSeasonWheel_Construct, 0x7d4516)
{
    Stands stands;
    CheckConstructor<Wheel>(ctx, 0x7d4516, 0x7d458c, {});
    CheckDeleting<Wheel>(ctx, 5);
}

DIFF_TEST(TSSeasonWheel_Attach, 0x7d4638)
{
    Stands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"no tooltip button 1", [](WheelWorld &w) { w.RemovePart(*w.wheel.tooltips[1]); }},
        {"no season button", [](WheelWorld &w) { w.RemovePart(*w.wheel.buttons[0]), w.RemovePart(*w.wheel.buttons[5]); }},
        {"no quarter 2", [](WheelWorld &w) { w.RemovePart(*w.wheel.quarters[2]); }},
    };
    for (const auto &[what, tweak] : variants) {
        CompareWheel(ctx, what, "attached 0", tweak, [](Calls<Wheel> &call, WheelWorld &world) {
            gLogReleases = true;
            Log("attached " + N(Attach(call, world)));
            for (const auto &button : call.subject->mTooltipButtons) Log("tooltip " + NameOf(U(button.Get())));
            for (const auto &buttons : call.subject->mSeasonButtons) Log(N(static_cast<int32_t>(buttons.mButtons.size())) + " buttons");
            LogState(call);
            Log("detached " + N(call.subject.Call<bool>(7, world.wheel.window.As<void>(), static_cast<void *>(nullptr))));
            for (const auto &button : call.subject->mTooltipButtons) Log("tooltip " + NameOf(U(button.Get())));
            for (const auto &buttons : call.subject->mSeasonButtons) Log(N(static_cast<int32_t>(buttons.mButtons.size())) + " buttons");
            LogState(call);
            Log("attached again " + N(Attach(call, world)));
        });
        gLogReleases = false;
    }
    CompareWheel(ctx, "no window", "attached -1", kAsItIs, [](Calls<Wheel> &call, WheelWorld &) {
        Log("attached " + N(call.operator()<int32_t>(0x7d4638, static_cast<void *>(nullptr))));
        Log("told of none " + N(call.subject.Call<bool>(6, static_cast<void *>(nullptr), static_cast<void *>(nullptr))));
        LogState(call);
    });
    CompareWheel(ctx, "refused", "attached -1", [](WheelWorld &w) { w.wheel.window.gen.On<7, 1>([](const uint32_t *) { return 0u; }); },
                 [](Calls<Wheel> &call, WheelWorld &world) { Log("attached " + N(Attach(call, world))); });
    CompareWheel(ctx, "commands", "command 0", kAsItIs, [](Calls<Wheel> &call, WheelWorld &world) {
        for (int32_t command : {0, 0x287259f6, 0x13}) {
            WindowMessage message{};
            message.id = WindowMessage::kCommand;
            message.param1 = command;
            message.param2 = command;
            Log("command " + N(call.subject.Call<bool>(13, world.wheel.window.As<void>(), &message)));
        }
    });
}

DIFF_TEST(TSSeasonWheel_Refresh, 0x7d465a)
{
    Stands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"no weather", [](WheelWorld &w) { w.weatherObj = nullptr; }},
        {"no neighbourhood", [](WheelWorld &w) { w.neighborhoodObj = nullptr; }},
        {"no neighbourhood info", [](WheelWorld &w) { w.neighborhoodInfoObj = nullptr; }},
        {"other seasons", [](WheelWorld &w) { w.seasonOf[0] = 3, w.seasonOf[1] = 3, w.seasonOf[2] = 0, w.seasonOf[3] = 5, w.quadrant = 0; }},
        {"an endless season", [](WheelWorld &w) { w.daysAdded = -1; }},
        {"added days", [](WheelWorld &w) { w.daysAdded = 4, w.quadrant = 1; }},
    };
    for (const auto &[what, tweak] : variants) {
        CompareWheel(ctx, what, "refreshed ", tweak, [](Calls<Wheel> &call, WheelWorld &world) {
            Attach(call, world);
            Log("refreshed " + N(call.operator()<bool>(0x7d465a)));
            LogState(call);
        });
    }
    CompareWheel(ctx, "no globals", "refreshed 0", kAsItIs, [](Calls<Wheel> &call, WheelWorld &world) {
        Attach(call, world);
        world.cells.Set(0x10cc288, nullptr);
        world.cells.Set(0x10c9378, nullptr); // nor a framework to ask for them
        Log("refreshed " + N(call.operator()<bool>(0x7d465a)));
    });
}

DIFF_TEST(TSSeasonWheel_Quarters, 0x7d4c2e)
{
    Stands stands;
    CompareWheel(ctx, "quadrants", "set 1", kAsItIs, [](Calls<Wheel> &call, WheelWorld &world) {
        Attach(call, world);
        for (uint32_t quadrant : {0u, 3u, 1u, 2u, 4u, 0xffffffffu}) {
            Log("set " + N(call.operator()<bool>(0x7d4c2e, quadrant)));
            LogState(call);
        }
    });
    CompareWheel(ctx, "seasons", "set 1", kAsItIs, [](Calls<Wheel> &call, WheelWorld &world) {
        Attach(call, world);
        for (uint32_t quadrant : {0u, 3u, 4u, 0xffffffffu})
            for (uint32_t season : {0u, 0u, 2u, 3u, 1u, 4u, 0xffffffffu})
                Log("set " + N(quadrant) + " to " + N(season) + ": set " + N(call.operator()<bool>(0x7d4bf4, quadrant, season)));
    });
}

DIFF_TEST(TSSeasonWheel_Progress, 0x7d4b48)
{
    Stands stands;
    for (uint32_t quadrant : {0u, 1u, 2u, 3u, 4u, 0xffffffffu}) {
        for (const auto &days : kDays) {
            const std::string what = "quadrant " + N(quadrant) + ", " + N(days[0]) + " days and " + N(days[1]);
            CompareWheel(ctx, what, "set ", kAsItIs, [&](Calls<Wheel> &call, WheelWorld &world) {
                Attach(call, world);
                Log("set " + N(call.operator()<bool>(0x7d4b48, quadrant, days[0], days[1])));
                LogState(call);
            });
        }
    }
    const std::pair<const char *, Tweak> variants[] = {
        {"no neighbourhood", [](WheelWorld &w) { w.neighborhoodObj = nullptr; }},
        {"no season lengths", [](WheelWorld &w) { w.records.clear(); }},
        {"a season of no days", [](WheelWorld &w) { w.SetLengths({0, 0, 0, 0}); }},
        {"a season of one day", [](WheelWorld &w) { w.SetLengths({1, 1, 1, 1}); }},
        {"a negative length", [](WheelWorld &w) { w.SetLengths({-3, -3, -3, -3}); }},
        {"no such length", [](WheelWorld &w) { w.seasonOf[1] = 4; }},
        {"an unset season", [](WheelWorld &w) { w.seasonOf[1] = 0xffffffff; }},
        {"no image", [](WheelWorld &w) { w.RemovePart(*w.wheel.images[1]); }},
        {"no other image", [](WheelWorld &w) { w.RemovePart(*w.wheel.images[3]); }},
    };
    for (const auto &[what, tweak] : variants) {
        CompareWheel(ctx, what, "set ", tweak, [](Calls<Wheel> &call, WheelWorld &world) {
            Attach(call, world);
            for (const auto &days : {std::pair{0, 0}, {2, 5}, {1, -1}})
                Log("set " + N(call.operator()<bool>(0x7d4b48, 1u, days.first, days.second)));
            LogState(call);
        });
    }
}

DIFF_TEST(TSSeasonWheel_ProgressImages, 0x7d4c9c)
{
    Stands stands;
    CompareWheel(ctx, "percents", "SetImageRect", kAsItIs, [](Calls<Wheel> &call, WheelWorld &world) {
        Attach(call, world);
        for (uint32_t percent : {0u, 1u, 24u, 25u, 49u, 50u, 74u, 75u, 99u, 100u, 101u, 127u, 128u, 254u, 255u}) {
            Log(N(percent) + "%: set " + N(call.operator()<bool>(0x7d4b25, percent % 5, percent)));
            LogState(call);
            Log(N(percent) + "%: image " + N(call.operator()<bool>(0x7d4c9c, 2u, percent)));
        }
        Log("all " + N(call.operator()<bool>(0x7d4c62)));
    });
    CompareWheel(ctx, "no image", "image 0", [](WheelWorld &w) { w.RemovePart(*w.wheel.images[2]); },
                 [](Calls<Wheel> &call, WheelWorld &world) {
                     Attach(call, world);
                     for (uint32_t percent : {0u, 40u, 255u})
                         Log(N(percent) + "%: image " + N(call.operator()<bool>(0x7d4c9c, 2u, percent)));
                     Log("all " + N(call.operator()<bool>(0x7d4c62)));
                 });
}

DIFF_TEST(TSSeasonWheel_Tooltips, 0x7d47be)
{
    Stands stands;
    for (uint32_t season : {0u, 1u, 2u, 3u, 4u}) {
        CompareWheel(ctx, "season " + N(season), season < 4 ? "SetTooltip(" : "SetTooltip()", kAsItIs,
                     [&](Calls<Wheel> &call, WheelWorld &world) {
                         Attach(call, world);
                         for (uint32_t quadrant : {0u, 3u, 4u}) {
                             if (quadrant < 4) call.operator()<bool>(0x7d4bf4, quadrant, season);
                             if (season == 4 && quadrant < 4)
                                 for (const auto &button : world.wheel.buttons) button->window.flags = 0; // none is shown
                             for (const auto &days : kDays) call.operator()<void>(0x7d47be, quadrant, days[0], days[1]);
                         }
                     });
    }
}
