#include "hook/hooks.h"
#include "ts/cTSWeatherInfo.h"

// Standalone shape (docs/standalone-shape.md): every weather object comes from the class factory 0x4f4570 (operator new and the
// constructor inline; the game has no separate constructor), so that hook gives them all our vtables. The other functions are
// reached only through the game's vtables, which no object carries while the factory hook is on: they are trapped under
// Hooks.cTSWeatherInfo_Create=1 ("in_effect": "callers"). GetGZCLSID's one direct caller, the cTSSimCOMDirector constructor
// 0x415ae0, is ours too.
namespace {

const HookSpec kHooks[] = {
    {"cTSWeatherInfo_Create", 0x4f4570, 32, 0x206715da, reinterpret_cast<void *>(&cTSWeatherInfo::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
