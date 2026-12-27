#include "hook/hooks.h"
#include "ts/cTSEffectsParser.h"

// cTSEffectsParser (lanes WU, 261202a; src/ts/cTSEffectsParser.h). The class is real C++ since lane 261202a: the constructor
// 0xbcce40 and the destructor 0xbcd2e0 are hooked to the compiler's, so every live parser (the framework's factory 0xbcf7a0
// makes it) carries our tables, and all its commands are ours. The image's other bodies (the deleting destructor, the
// overrides, the commands and what they call) and its faces' thunks are reached only through the image's tables and are
// trapped (src/hook/trap_table.cpp). The aliases live here, not beside the
// class: nothing else in the host names the class, so its object is linked only through these rows.
#pragma comment(linker, "/alternatename:_AN_cTSEffectsParser_Constructor=??0cTSEffectsParser@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSEffectsParser_Destructor=??1cTSEffectsParser@@UAE@XZ")

namespace {

const HookSpec kHooks[] = {
    {"cTSEffectsParser_Construct", 0xbcce40, 32, 0xb30931c5, const_cast<uint8_t *>(&AN_cTSEffectsParser_Constructor)},
    {"cTSEffectsParser_Destruct", 0xbcd2e0, 32, 0x6e321514, const_cast<uint8_t *>(&AN_cTSEffectsParser_Destructor)},
    {"cTSEffectsParser_Create", 0xbcf7a0, 32, 0xb0243eca, reinterpret_cast<void *>(&cTSEffectsParser::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
