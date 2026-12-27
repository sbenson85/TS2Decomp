// Load-finished states ("whenstate <menu|hood|lot> <command>", "state"; the decision in host/shared/loadstate.h) and the
// fast-present option at start (TS2HOST_PRESENT_EVERY; src/hook/frameshot.h). Both run from the frame counter's tick
// (host/control.cpp, OnFrame) on the main thread.
//
// What is read each tick while a "whenstate" waits (only reads; nothing of the game is hooked or called beyond the
// window slots the "wintree" command already calls, so -Reference runs see the same):
//   - the game state controller: the pointer cached at 0x10cc2a8 (filled by GetCachedSlot23 0x20dde0, the game's own
//     getter, and by ours, which keeps the same cell), then the state id at +0x14 (what the controller's slot 5,
//     0x149d00, returns; the ambience primitives "in lot" 0x235df1 and "in neighbourhood" 0x235e2a compare it). The
//     controller sets it through 0x20daf0 from its DoMessage (0xc31a9e): 0x0bea28c2 on messages 0xca62e86 / 0xca62789,
//     0xabea28c7 on 0x4eb8713a, each when the message's slot 14 (+0x38) is 1;
//   - three window chains below the game's top window (host/control_wintree.cpp: the root above the focused window),
//     each id a child of the one before and all visible;
//   - simulator frames (host/control_simtrace.cpp), counted from the first "whenstate lot" (its call-site patches are
//     the same ones "aftersimframes" installs).
// While a watch is pending, every change of the state id or of a chain's visibility is logged ("control: state: ..."),
// so a run's log shows when each signal came and went, and a state that never comes shows what was seen instead (the
// scenario's until: step is what times out; a pending watch only costs the reads).
#include "control.h"

#include "shared/loadstate.h"

#include "game/game.h"
#include "hook/frameshot.h"
#include "hook/log.h"

#define NOMINMAX
#include <windows.h>

#include <cstddef>
#include <string>
#include <vector>

namespace {

constexpr uint32_t kGameStateCache = 0x10cc2a8; // GetCachedSlot23's cell: the cTSGameStateController
constexpr uint32_t kGameStateOffset = 0x14;

struct Pending {
    loadstate::State state;
    std::string command;
    uint32_t since; // frame it was asked at
};

std::vector<Pending> gPending;
loadstate::Watch gWatch;
loadstate::Observation gLast;
bool gHaveLast = false;
bool gSimTried = false, gSimCounted = false;
std::string gPresentSpec; // TS2HOST_PRESENT_EVERY, until applied
uint32_t gPresentTries = 0;

uint32_t ReadGameState()
{
    __try {
        const auto *controller = *GameAddress<const uint8_t *>(kGameStateCache);
        return controller ? *reinterpret_cast<const uint32_t *>(controller + kGameStateOffset) : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

loadstate::Observation Observe()
{
    loadstate::Observation o;
    o.gameState = ReadGameState();
    if (void *top = GameTopWindow()) {
        o.menuUi = GameWindowPathVisible(top, loadstate::kMenuPath, 2);
        o.hoodUi = GameWindowPathVisible(top, loadstate::kHoodPath, 2);
        o.lotUi = GameWindowPathVisible(top, loadstate::kLotPath, 2);
        o.hoodView = GameWindowPathVisible(top, loadstate::kHoodViewPath, 1);
    }
    o.simCounted = gSimCounted;
    o.simFrames = gSimCounted ? SimFrames() : 0;
    return o;
}

void LogObservation(const char *what, uint32_t frame, const loadstate::Observation &o)
{
    Log("control: state: %s: game state 0x%08x, menu-ui %d hood-ui %d lot-ui %d hood-view %d (frame %u, sim frame %u%s)", what,
        o.gameState, o.menuUi, o.hoodUi, o.lotUi, o.hoodView, frame, o.simFrames, o.simCounted ? "" : ", not counted");
}

} // namespace

void StartLoadState()
{
    char value[64];
    const DWORD n = GetEnvironmentVariableA("TS2HOST_PRESENT_EVERY", value, sizeof(value));
    if (n == 0 || n >= sizeof(value)) return;
    unsigned every = 0;
    uint32_t intervalMs = 0;
    if (!frameshot::ParsePresentSpec(value, &every, &intervalMs)) {
        Log("control: TS2HOST_PRESENT_EVERY=\"%s\" is not N or Nms; ignored", value);
        return;
    }
    if (every == 0 && intervalMs == 0) return; // off
    gPresentSpec = value;
    Log("control: TS2HOST_PRESENT_EVERY=%s: applied once the Direct3D device exists", value);
}

void LoadStateOnFrame(uint32_t frame, void (*run)(const std::string &command))
{
    if (!gPresentSpec.empty()) {
        // Quiet until the device exists; then SetPresentEvery logs the patch.
        if (SetPresentEvery(gPresentSpec.c_str(), true)) {
            Log("control: TS2HOST_PRESENT_EVERY=%s applied at frame %u", gPresentSpec.c_str(), frame);
            gPresentSpec.clear();
        } else if (++gPresentTries == 3000) {
            Log("control: TS2HOST_PRESENT_EVERY=%s: still no Direct3D device at frame %u; still trying", gPresentSpec.c_str(), frame);
        }
    }
    if (gPending.empty()) {
        // Nothing waits: no reads. The next watch starts from fresh counts (a gap in observing could hide a break).
        gHaveLast = false;
        gWatch = loadstate::Watch{};
        return;
    }
    const loadstate::Observation o = Observe();
    gWatch.Observe(o);
    if (!gHaveLast || o.gameState != gLast.gameState || o.menuUi != gLast.menuUi || o.hoodUi != gLast.hoodUi || o.lotUi != gLast.lotUi ||
        o.hoodView != gLast.hoodView)
        LogObservation(gHaveLast ? "changed" : "watching", frame, o);
    gLast = o;
    gHaveLast = true;
    // Fire what is ready; a command may add a watch of its own (checked from the next tick).
    std::vector<Pending> due;
    for (size_t i = 0; i < gPending.size();) {
        if (gWatch.Ready(gPending[i].state)) {
            due.push_back(gPending[i]);
            gPending.erase(gPending.begin() + static_cast<std::ptrdiff_t>(i));
        } else {
            ++i;
        }
    }
    for (const Pending &p : due) {
        Log("control: state %s ready at frame %u (sim frame %u; held %u frames, %u simulator frames; asked at frame %u): %s",
            loadstate::Name(p.state), frame, o.simFrames, gWatch.Held(p.state), p.state == loadstate::State::Lot ? gWatch.LotSimFrames() : 0,
            p.since, p.command.c_str());
        run(p.command);
    }
}

bool LoadStateCommand(const std::string &command)
{
    if (command == "state") {
        LogObservation("now", ControlFrame(), Observe());
        return true;
    }
    if (command.rfind("whenstate", 0) != 0 || (command.size() > 9 && command[9] != ' ')) return false;
    loadstate::State state;
    std::string then;
    const char *error = nullptr;
    if (!loadstate::ParseWhenState(command.c_str() + 9, &state, &then, &error)) {
        Log("control: whenstate: %s in \"%s\"", error, command.c_str());
        return true;
    }
    if (state == loadstate::State::Lot && !gSimTried) {
        gSimTried = true;
        gSimCounted = StartSimFrameCounter();
        if (!gSimCounted) Log("control: whenstate lot: simulator frames can't be counted; lot is ready on the game state and panel alone");
    }
    gPending.push_back({state, then, ControlFrame()});
    Log("control: frame %u: \"%s\" waits for state %s", ControlFrame(), then.c_str(), loadstate::Name(state));
    return true;
}
