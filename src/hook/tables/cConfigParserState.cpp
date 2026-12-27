#include "hook/hooks.h"
#include "sg/cConfigParserState.h"

// nTSSG::cConfigParserState, the scene graph's command-file parser state, and its four commands (lane 261126n; a real
// class since lane 261201s, src/sg/cConfigParserState.h). The constructor and destructor are the compiler's (C names);
// every other member is reached only through the image's vtables, which no live object carries once those two are
// hooked, so their bodies are trapped (db/status/cConfigParserState.jsonl), not hooked. The commands Initialise registers are
// real classes of ours (their slots in the image are trapped too).
namespace {

const HookSpec kHooks[] = {
    // ---- bodies
    {"nTSSG_cConfigParserState_Construct", 0x3a1ae0, 32, 0x515458d4, const_cast<uint8_t *>(&AN_cConfigParserState_Constructor)},
    {"nTSSG_cConfigParserState_Destruct", 0x3a1c00, 32, 0x03008ea6, const_cast<uint8_t *>(&AN_cConfigParserState_Destructor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
