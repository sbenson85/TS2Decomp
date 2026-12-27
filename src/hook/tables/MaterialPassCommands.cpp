// The material script's fixed-function pass commands (gz/MaterialPassCommands.h): the scale helper and the name table
// lookup that does not throw, both also called by code that is not ours yet. The commands' own slot bodies are in effect
// through the pass and defaultState blocks, which build our classes.
#include "gz/CommandParser.h"
#include "gz/MaterialPassCommands.h"
#include "hook/hooks.h"

namespace {
namespace cp = nGZCommandParser;
namespace sg = nGZSceneGraph;
const HookSpec kHooks[] = {
    {"nGZSceneGraph_ParseIndexedFloat", 0xadc1a0, 32, 0xa30e27a0, reinterpret_cast<void *>(&sg::ParseIndexedFloat)},
    {"nGZCommandParser_EnumTable_TryLookup", 0xaf6ec0, 32, 0xe928da10, MemberAddress(&cp::EnumTable::TryLookup)},
};
REGISTER_HOOKS(kHooks);
} // namespace
