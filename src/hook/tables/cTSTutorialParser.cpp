#include "hook/hooks.h"
#include "ui/cTSTutorialParser.h"

namespace {

// cTSTutorialParser (lane 261221aq): hooking the constructor (0x7c93b0, sole caller 0x7233b3) puts
// our compiler-generated vtables on every instance, so the destructor, all own slots, cBaseParser
// overrides, cTSTutorialEpisodeInfo, and the 10 tutorial commands are in effect through callers.
const HookSpec kHooks[] = {
    {"cTSTutorialParser_Construct", 0x7c93b0, 32, 0x6e7fb4ff,
     reinterpret_cast<void *>(&cTSTutorialParserAdapters::Construct)},
};
REGISTER_HOOKS(kHooks);

} // namespace
