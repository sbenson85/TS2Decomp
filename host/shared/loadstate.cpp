#include "loadstate.h"

namespace loadstate {

const char *Name(State state)
{
    switch (state) {
    case State::Menu: return "menu";
    case State::Hood: return "hood";
    case State::Lot: return "lot";
    case State::HoodView: return "hoodview";
    }
    return "?";
}

bool Parse(const std::string &word, State *state)
{
    if (word == "menu") *state = State::Menu;
    else if (word == "hood" || word == "neighborhood" || word == "neighbourhood") *state = State::Hood;
    else if (word == "lot") *state = State::Lot;
    else if (word == "hoodview") *state = State::HoodView;
    else return false;
    return true;
}

bool Condition(State state, const Observation &o)
{
    switch (state) {
    case State::Menu: return o.menuUi && (o.gameState == 0 || o.gameState == kGameStateStart || o.gameState == kGameStateChooser);
    case State::Hood: return o.hoodUi && o.gameState == kGameStateHood;
    case State::Lot: return o.lotUi && o.gameState == kGameStateLot;
    case State::HoodView: return o.hoodView && o.gameState == kGameStateHood;
    }
    return false;
}

void Watch::Observe(const Observation &o)
{
    for (int i = 0; i < kStates; ++i) {
        if (Condition(static_cast<State>(i), o)) ++mHeld[i];
        else mHeld[i] = 0;
    }
    const uint32_t lot = mHeld[static_cast<int>(State::Lot)];
    if (lot == 0) {
        mLotSimRun = 0;
        mLotSimCounted = false;
    } else if (lot == 1 || mLotSimCounted != o.simCounted) {
        // The condition starts holding (or the counter has just started): count simulator frames from here.
        mLotSimStart = o.simFrames;
        mLotSimRun = 0;
        mLotSimCounted = o.simCounted;
    } else if (o.simCounted) {
        mLotSimRun = o.simFrames - mLotSimStart;
    }
}

bool Watch::Ready(State state) const
{
    if (Held(state) < kSettleFrames) return false;
    if (state == State::Lot && mLotSimCounted) return mLotSimRun >= kLotSimFrames;
    return true;
}

bool ParseWhenState(const char *arguments, State *state, std::string *command, const char **error)
{
    std::string text = arguments ? arguments : "";
    size_t start = text.find_first_not_of(' ');
    if (start == std::string::npos) {
        *error = "no state (menu, hood, hoodview or lot)";
        return false;
    }
    size_t end = text.find(' ', start);
    const std::string word = text.substr(start, end == std::string::npos ? std::string::npos : end - start);
    if (!Parse(word, state)) {
        *error = "unknown state (menu, hood, hoodview or lot)";
        return false;
    }
    start = end == std::string::npos ? std::string::npos : text.find_first_not_of(' ', end);
    if (start == std::string::npos) {
        *error = "no command";
        return false;
    }
    *command = text.substr(start);
    return true;
}

} // namespace loadstate
