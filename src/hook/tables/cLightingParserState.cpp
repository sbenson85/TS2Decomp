#include "hook/hooks.h"
#include "sg/cLightingParserState.h"

// The lighting file's parser states (lanes 261110y, 261202a; scenegraph LG3g and LG7f; src/sg/cLightingParserState.h).
// Both classes are real C++ since lane 261202a: the constructor 0xb3ce70 (cLightingManager's table) and the destructor
// 0xb3d3e0 are hooked to the compiler's, and the derived class's constructor is inline in the manager's Init (ours), so every
// live parser carries our tables. The image's other bodies (the deleting destructors, FindState, the overrides) and the
// face thunks into them are reached only through the image's tables and are trapped (src/hook/trap_table.cpp). The
// destructor stays hooked: an exception funclet of the original jumps to it. The commands Initialise registers are
// real classes built with `new` (src/gz/LightingCommands.h), so their help slots need no hooks.
namespace {

const HookSpec kHooks[] = {
    // ---- cTSLightingParserState and its parts
    {"cTSLightingParserState_Destruct", 0xb3d3e0, 32, 0xba6088dc, const_cast<uint8_t *>(&AN_cTSLightingParserState_Destructor)},
    {"LightingSettingsEntry_CopyConstruct", 0xb3d190, 32, 0x8f323ce3, MemberAddress(&LightingSettingsEntry::CopyConstruct)},
    {"LightingState_operator_assign", 0xb3d510, 32, 0xad183d1d, MemberAddress(&LightingState::operator=)},
    {"nTSSG_cLightingParserState_RunAppLightingOption", 0xb41a80, 32, 0x086cefc1, reinterpret_cast<void *>(&nTSSG::cLightingParserState::RunAppLightingOption)},
};
REGISTER_HOOKS(kHooks);

} // namespace
