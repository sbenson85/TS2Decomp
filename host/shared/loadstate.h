#pragma once
// Load-finished states for scripted runs (the "whenstate <state> <command>" control command, host/control_loadstate.cpp;
// docs/coverage.md "Where the time goes"): run a command once the game has reached the main menu, a neighbourhood or a
// lot and finished loading it, instead of at a fixed frame. The decision is kept here, free of the game, so the
// difftest runner checks it on made-up observations (tests/host_loadstate.cpp); the host only fills in an Observation
// each framework tick, by reading the game's objects (nothing is hooked, so it works the same in -Reference runs).
//
// What is observed (host/control_loadstate.cpp says how each is read):
//   gameState  the game state controller's current state id (cTSGameStateController +0x14, the value its slot 5
//              returns; the controller is the object cached at 0x10cc2a8 by GetCachedSlot23 0x20dde0). Ids seen in the
//              image: 0xcbea28f9 set by the controller's constructor (no neighbourhood or lot: start-up, the menu),
//              0xabea28c7 neighbourhood (the ambience primitive "in neighbourhood", 0x235e2a, tests it), 0x0bea28c2 lot
//              ("in lot", 0x235df1). 0 when the cache is still empty.
//   menuUi     the neighbourhood chooser's windows are up and visible: below the top window, 0xcda360ce then
//              0xcda360ce again (the "Main menu" panel; ids from the window tree dumps, docs/ui-testing.md)
//   hoodUi     the neighbourhood view's panel: 0xc9615a3f then 0x4be6ed7d ("nbh puck")
//   lotUi      the lot's control panel: 0x480e8304 then 0xf15c6b85 (the Live/Buy/Build buttons)
//   simFrames  simulator frames (ticks in which a SimAntics primitive ran; host/control_simtrace.cpp), when counted
//
// A state is ready when its condition has held for kSettleFrames ticks in a row:
//   menu  menuUi, and the game state is the start-up one (or not known yet)
//   hood  gameState is the neighbourhood's and hoodUi
//   hoodview  gameState is the neighbourhood's and the view's top panel (0xc9615a3f alone) is visible: the
//         neighbourhood is on screen, but a notice dialog may still cover it. The puck that `hood` waits for stays
//         hidden until the start-up notices are dismissed (seen 2026-11-22: game state hood with hood-ui 0 for as long
//         as the notices were up), so a scenario clicks the notices away on `hoodview` and then waits for `hood`.
//   lot   gameState is the lot's and lotUi, and (when simulator frames are counted) at least kLotSimFrames simulator
//         frames have run since the condition first held: the lot's simulation is running, so loading is over.
#include <cstdint>
#include <string>

namespace loadstate {

enum class State { Menu, Hood, Lot, HoodView };
constexpr int kStates = 4;

constexpr uint32_t kGameStateStart = 0xcbea28f9, kGameStateHood = 0xabea28c7, kGameStateLot = 0x0bea28c2;
// The neighbourhood chooser (the main menu), as the first game run showed (2026-11-22: 0xebf16ba7 with the menu's
// windows visible, about 190 frames after the start value).
constexpr uint32_t kGameStateChooser = 0xebf16ba7;
constexpr uint32_t kSettleFrames = 10;
constexpr uint32_t kLotSimFrames = 10;

// Window id paths below the top window (each id a child of the one before, every window on the path visible).
constexpr uint32_t kMenuPath[] = {0xcda360ce, 0xcda360ce};
constexpr uint32_t kHoodPath[] = {0xc9615a3f, 0x4be6ed7d};
constexpr uint32_t kLotPath[] = {0x480e8304, 0xf15c6b85};
constexpr uint32_t kHoodViewPath[] = {0xc9615a3f};

const char *Name(State state);
// "menu", "hood", "lot", "hoodview" (also "neighborhood", "neighbourhood").
bool Parse(const std::string &word, State *state);

struct Observation {
    uint32_t gameState = 0;
    bool menuUi = false, hoodUi = false, lotUi = false, hoodView = false;
    bool simCounted = false;
    uint32_t simFrames = 0;
};

// The condition alone, without settling or the simulator's progress.
bool Condition(State state, const Observation &o);

class Watch {
public:
    // Call once per framework tick with that tick's observation.
    void Observe(const Observation &o);
    bool Ready(State state) const;
    // Ticks in a row the state's condition has held (0: not now).
    uint32_t Held(State state) const { return mHeld[static_cast<int>(state)]; }
    // Simulator frames since the lot condition first held (0 when it doesn't hold).
    uint32_t LotSimFrames() const { return mLotSimRun; }

private:
    uint32_t mHeld[kStates] = {};
    uint32_t mLotSimStart = 0, mLotSimRun = 0;
    bool mLotSimCounted = false;
};

// "whenstate" arguments: "<state> <command>". False (with *error saying why) for an unknown state or no command.
bool ParseWhenState(const char *arguments, State *state, std::string *command, const char **error);

} // namespace loadstate
