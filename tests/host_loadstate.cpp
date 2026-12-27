// Load-finished states (host/shared/loadstate.h; the "whenstate" control command, host/control_loadstate.cpp) on made-up
// observations, and the fast-present option's parsing and gate (src/hook/frameshot.h; "presentevery",
// TS2HOST_PRESENT_EVERY). Not differential tests (no original function): rva 0.
#include "difftest.h"

#include "../host/shared/loadstate.h"
#include "hook/frameshot.h"

#include <cstdint>
#include <string>

using loadstate::Observation;
using loadstate::State;
using loadstate::Watch;

namespace {

Observation Menu()
{
    Observation o;
    o.gameState = loadstate::kGameStateStart;
    o.menuUi = true;
    return o;
}

Observation Hood()
{
    Observation o;
    o.gameState = loadstate::kGameStateHood;
    o.hoodUi = true;
    return o;
}

Observation Lot(uint32_t simFrames, bool counted = true)
{
    Observation o;
    o.gameState = loadstate::kGameStateLot;
    o.lotUi = true;
    o.simCounted = counted;
    o.simFrames = simFrames;
    return o;
}

// The tick (1-based) at which `state` first becomes ready when `observe(tick)` is fed for up to `ticks` ticks, or 0.
template <typename F> uint32_t ReadyAt(State state, uint32_t ticks, F observe)
{
    Watch w;
    for (uint32_t t = 1; t <= ticks; ++t) {
        w.Observe(observe(t));
        if (w.Ready(state)) return t;
    }
    return 0;
}

} // namespace

DIFF_TEST(HostLoadState_Conditions, 0)
{
    // Facts the host relies on (from the image; loadstate.h): the controller's state ids and the window chains.
    if (loadstate::kGameStateStart != 0xcbea28f9 || loadstate::kGameStateHood != 0xabea28c7 || loadstate::kGameStateLot != 0x0bea28c2)
        ctx.Fail("state ids");
    if (loadstate::kMenuPath[0] != 0xcda360ce || loadstate::kMenuPath[1] != 0xcda360ce || loadstate::kHoodPath[0] != 0xc9615a3f ||
        loadstate::kHoodPath[1] != 0x4be6ed7d || loadstate::kLotPath[0] != 0x480e8304 || loadstate::kLotPath[1] != 0xf15c6b85)
        ctx.Fail("window chains");
    ++ctx.cases;

    // Menu: its panel, with the start-up state or none known yet; not once a neighbourhood or lot state is set.
    Observation o = Menu();
    if (!loadstate::Condition(State::Menu, o)) ctx.Fail("menu");
    o.gameState = 0;
    if (!loadstate::Condition(State::Menu, o)) ctx.Fail("menu, state not known yet");
    o.gameState = loadstate::kGameStateChooser;
    if (loadstate::kGameStateChooser != 0xebf16ba7 || !loadstate::Condition(State::Menu, o)) ctx.Fail("menu, the chooser's state");
    o.gameState = loadstate::kGameStateHood;
    if (loadstate::Condition(State::Menu, o)) ctx.Fail("menu in a neighbourhood state");
    o = Menu();
    o.menuUi = false;
    if (loadstate::Condition(State::Menu, o)) ctx.Fail("menu without its panel");
    ++ctx.cases;

    // Hood and lot: both the state id and the panel; neither alone.
    o = Hood();
    if (!loadstate::Condition(State::Hood, o) || loadstate::Condition(State::Lot, o) || loadstate::Condition(State::Menu, o)) ctx.Fail("hood");
    o.hoodUi = false;
    if (loadstate::Condition(State::Hood, o)) ctx.Fail("hood without its panel");
    o = Hood();
    o.gameState = loadstate::kGameStateLot;
    if (loadstate::Condition(State::Hood, o)) ctx.Fail("hood panel in the lot state");
    // The view under its notices: the state id and the view's top panel, without the puck; not the panel alone.
    o = Observation{};
    o.gameState = loadstate::kGameStateHood;
    if (loadstate::Condition(State::HoodView, o)) ctx.Fail("hoodview without the panel");
    o.hoodView = true;
    if (!loadstate::Condition(State::HoodView, o) || loadstate::Condition(State::Hood, o)) ctx.Fail("hoodview under a notice");
    o.gameState = loadstate::kGameStateChooser;
    if (loadstate::Condition(State::HoodView, o)) ctx.Fail("hoodview in the chooser's state");
    State parsed = State::Menu;
    if (!loadstate::Parse("hoodview", &parsed) || parsed != State::HoodView || std::string(loadstate::Name(State::HoodView)) != "hoodview" ||
        loadstate::kHoodViewPath[0] != 0xc9615a3f || sizeof(loadstate::kHoodViewPath) != sizeof(uint32_t))
        ctx.Fail("hoodview's name or path");
    o = Lot(0);
    if (!loadstate::Condition(State::Lot, o) || loadstate::Condition(State::Hood, o)) ctx.Fail("lot");
    o.lotUi = false;
    if (loadstate::Condition(State::Lot, o)) ctx.Fail("lot without its panel");
    o = Lot(0);
    o.gameState = loadstate::kGameStateHood;
    if (loadstate::Condition(State::Lot, o)) ctx.Fail("lot panel in the hood state");
    ++ctx.cases;
}

DIFF_TEST(HostLoadState_Settle, 0)
{
    const uint32_t settle = loadstate::kSettleFrames;
    if (settle < 2) ctx.Fail("settle %u", settle);
    // Ready after exactly kSettleFrames ticks in a row.
    uint32_t at = ReadyAt(State::Menu, 100, [](uint32_t) { return Menu(); });
    if (at != settle) ctx.Fail("menu ready at %u, expected %u", at, settle);
    // Signals that come late: counted from when both hold.
    at = ReadyAt(State::Hood, 200, [](uint32_t t) {
        Observation o = Hood();
        if (t < 50) o.hoodUi = false;              // the state first,
        if (t < 30) o.gameState = loadstate::kGameStateStart; // then the panel
        return o;
    });
    if (at != 50 + settle - 1) ctx.Fail("hood ready at %u, expected %u", at, 50 + settle - 1);
    ++ctx.cases;

    // A one-tick break starts the count again.
    at = ReadyAt(State::Hood, 200, [settle](uint32_t t) {
        Observation o = Hood();
        if (t == settle - 1) o.hoodUi = false;
        return o;
    });
    if (at != 2 * settle - 1) ctx.Fail("hood after a break ready at %u, expected %u", at, 2 * settle - 1);
    // Never ready when it never holds long enough.
    at = ReadyAt(State::Hood, 500, [settle](uint32_t t) {
        Observation o = Hood();
        o.hoodUi = t % settle != 0;
        return o;
    });
    if (at != 0) ctx.Fail("flickering hood ready at %u", at);
    // Other states don't become ready on a state's observations.
    if (ReadyAt(State::Lot, 100, [](uint32_t) { return Hood(); }) || ReadyAt(State::Menu, 100, [](uint32_t) { return Lot(0); }))
        ctx.Fail("ready on another state's signals");
    ++ctx.cases;

    // Held and the reset of a watch (the host makes a fresh Watch when nothing waits).
    Watch w;
    for (uint32_t t = 0; t < 3; ++t) w.Observe(Menu());
    if (w.Held(State::Menu) != 3 || w.Held(State::Hood) != 0) ctx.Fail("held %u/%u", w.Held(State::Menu), w.Held(State::Hood));
    w = Watch{};
    if (w.Held(State::Menu) != 0 || w.Ready(State::Menu)) ctx.Fail("fresh watch");
    ++ctx.cases;
}

DIFF_TEST(HostLoadState_LotSimulation, 0)
{
    const uint32_t settle = loadstate::kSettleFrames, sims = loadstate::kLotSimFrames;
    // Counted: the panel and state settled AND kLotSimFrames simulator frames since the condition first held.
    // Simulator frames start at 1000 when the condition starts and advance one per tick from tick 40.
    uint32_t at = ReadyAt(State::Lot, 500, [](uint32_t t) { return Lot(1000 + (t > 40 ? t - 40 : 0)); });
    if (at != 40 + sims) ctx.Fail("lot ready at %u, expected %u", at, 40 + sims);
    // Simulator frames that ran before the condition held don't count.
    at = ReadyAt(State::Lot, 500, [](uint32_t t) {
        Observation o = Lot(t * 5);
        if (t < 20) o.lotUi = false;
        return o;
    });
    // From tick 20 (frames 100) on, 5 a tick: 10 frames by tick 22, but settling needs tick 20 + settle - 1.
    if (at != 20 + settle - 1) ctx.Fail("lot (frames before the condition) ready at %u, expected %u", at, 20 + settle - 1);
    // A paused simulation (no simulator frames) never makes the lot ready.
    if (ReadyAt(State::Lot, 500, [](uint32_t) { return Lot(777); })) ctx.Fail("lot ready with no simulator frames");
    // Not counted (the counter couldn't start): ready on the state and panel alone.
    at = ReadyAt(State::Lot, 500, [](uint32_t) { return Lot(0, false); });
    if (at != settle) ctx.Fail("lot without the counter ready at %u, expected %u", at, settle);
    ++ctx.cases;

    // The condition breaks: simulator frames are counted again from the new start.
    Watch w;
    for (uint32_t t = 0; t < 30; ++t) w.Observe(Lot(t));
    if (!w.Ready(State::Lot) || w.LotSimFrames() != 29) ctx.Fail("lot sim frames %u", w.LotSimFrames());
    Observation off = Lot(30);
    off.lotUi = false;
    w.Observe(off);
    if (w.Ready(State::Lot) || w.LotSimFrames() != 0) ctx.Fail("lot after a break");
    for (uint32_t t = 0; t < settle; ++t) w.Observe(Lot(31 + t * 2));
    if (w.LotSimFrames() != (settle - 1) * 2) ctx.Fail("lot sim frames after a break %u", w.LotSimFrames());
    // The counter starts while the condition holds: frames counted from then, not from the uncounted zero.
    Watch late;
    for (uint32_t t = 0; t < 20; ++t) late.Observe(Lot(0, false));
    late.Observe(Lot(5000));
    if (late.Ready(State::Lot) || late.LotSimFrames() != 0) ctx.Fail("counter started late: %u", late.LotSimFrames());
    late.Observe(Lot(5000 + sims));
    if (!late.Ready(State::Lot)) ctx.Fail("counter started late: not ready after %u frames", sims);
    ++ctx.cases;
}

DIFF_TEST(HostLoadState_Parse, 0)
{
    State s = State::Menu;
    std::string command;
    const char *error = nullptr;
    if (!loadstate::ParseWhenState(" hood mark hood-ready", &s, &command, &error) || s != State::Hood || command != "mark hood-ready")
        ctx.Fail("hood: %s", command.c_str());
    if (!loadstate::ParseWhenState("lot  aftersimframes 300 frameshot lot", &s, &command, &error) || s != State::Lot ||
        command != "aftersimframes 300 frameshot lot")
        ctx.Fail("lot: %s", command.c_str());
    if (!loadstate::ParseWhenState("menu click 1004 660", &s, &command, &error) || s != State::Menu || command != "click 1004 660")
        ctx.Fail("menu: %s", command.c_str());
    if (!loadstate::ParseWhenState("neighbourhood mark x", &s, &command, &error) || s != State::Hood) ctx.Fail("neighbourhood");
    ++ctx.cases;
    command = "unchanged";
    if (loadstate::ParseWhenState("cas mark x", &s, &command, &error) || command != "unchanged" || !error) ctx.Fail("unknown state");
    if (loadstate::ParseWhenState("lot", &s, &command, &error) || loadstate::ParseWhenState("lot   ", &s, &command, &error)) ctx.Fail("no command");
    if (loadstate::ParseWhenState("", &s, &command, &error) || loadstate::ParseWhenState(nullptr, &s, &command, &error)) ctx.Fail("empty");
    if (loadstate::ParseWhenState("hoodx mark", &s, &command, &error)) ctx.Fail("hoodx");
    if (std::string(loadstate::Name(State::Menu)) != "menu" || std::string(loadstate::Name(State::Hood)) != "hood" ||
        std::string(loadstate::Name(State::Lot)) != "lot")
        ctx.Fail("names");
    ++ctx.cases;
}

DIFF_TEST(HostPresentGate_Spec, 0)
{
    struct Case {
        const char *text;
        bool ok;
        unsigned every;
        uint32_t ms;
    } cases[] = {
        {"10", true, 10, 0},     {" 4 ", true, 4, 0},   {"250ms", true, 0, 250}, {"250ms ", true, 0, 250}, {"2", true, 2, 0},
        {"1", true, 0, 0},       {"0", true, 0, 0},     {"0ms", true, 0, 0},     {"", false, 0, 0},       {"ms", false, 0, 0},
        {"10x", false, 0, 0},    {"-3", false, 0, 0},   {"10 ms", false, 0, 0},  {"25m", false, 0, 0},    {"99999999999", false, 0, 0},
        {"4294967295", true, 4294967295u, 0},
    };
    for (const Case &c : cases) {
        unsigned every = 77;
        uint32_t ms = 77;
        const bool ok = frameshot::ParsePresentSpec(c.text, &every, &ms);
        if (ok != c.ok || (ok && (every != c.every || ms != c.ms)) || (!ok && (every != 77 || ms != 77)))
            ctx.Fail("\"%s\": ok %d every %u ms %u", c.text, ok, every, ms);
        ++ctx.cases;
    }
    unsigned every = 0;
    uint32_t ms = 0;
    if (frameshot::ParsePresentSpec(nullptr, &every, &ms)) ctx.Fail("null");
}

DIFF_TEST(HostPresentGate_Pass, 0)
{
    // Off: every Present passes.
    frameshot::PresentGate off;
    for (int i = 0; i < 5; ++i)
        if (!off.Pass(false, 0)) ctx.Fail("off: present %d skipped", i);
    if (off.Active()) ctx.Fail("off is active");
    ++ctx.cases;

    // Every 4th: presents 4, 8, 12 pass; a capture always passes and isn't counted.
    frameshot::PresentGate gate;
    gate.every = 4;
    std::string seen;
    for (int i = 1; i <= 12; ++i) {
        const bool capture = i == 6;
        seen += gate.Pass(capture, 0) ? (capture ? 'C' : 'P') : '.';
    }
    if (seen != "...P.C..P...") ctx.Fail("every 4: %s", seen.c_str());
    if (!gate.Active()) ctx.Fail("every 4 not active");
    ++ctx.cases;

    // At most one per 100 ms: the first passes, then the first at or after 100 ms since the last pass.
    frameshot::PresentGate timed;
    timed.intervalMs = 100;
    const uint64_t times[] = {1000, 1040, 1099, 1100, 1150, 1199, 1250, 1300, 1301};
    std::string t;
    for (uint64_t now : times) t += timed.Pass(now == 1150, now) ? 'P' : '.';
    // 1000 P; 1040 .; 1099 .; 1100 P; 1150 capture P (resets the clock); 1199 .; 1250 P; 1300 .; 1301 .
    if (t != "P..PP.P..") ctx.Fail("every 100 ms: %s", t.c_str());
    ++ctx.cases;
}
