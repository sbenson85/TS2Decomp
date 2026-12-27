#include "hook/hooks.h"
#include "sg/cLODLevels.h"

// nGZSceneGraph::cLODLevelsTable (lane QS; a real class since lane 261202a, src/sg/cLODLevels.h), its LOD command and
// the LOD store's factory. The table's constructor is the compiler's (C name); its deleting destructor, its own bodies
// and its faces' thunks are reached only through the image's vtables, which no live object carries once the
// constructor and the factory are hooked, so they are trapped (db/status/cLODLevels.jsonl), not hooked. The command
// Initialise registers stores the game's vtable, so its two slots are hooked at their RVAs. cLODLevelsStore is
// standalone-shaped: only its factory is hooked.
namespace {

const HookSpec kHooks[] = {
    {"nGZSceneGraph_cLODLevelsTable_Construct", 0xab6b00, 32, 0x6858d39f,
     const_cast<uint8_t *>(&AN_cLODLevelsTable_Constructor)},
    {"nGZSceneGraph::cLODLevelsTable_Create", 0xab6fa0, 32, 0xd8cefd95,
     reinterpret_cast<void *>(&nGZSceneGraph::cLODLevelsTable::Create)},
    {"nGZSceneGraph::cLODCommand_Execute", 0xab6e90, 32, 0xf8cec0c2, MemberAddress(&nGZSceneGraph::cLODCommand::Execute)},
    {"nGZSceneGraph::cLODCommand_GetName", 0xab7320, 6, 0x393ec8d3, MemberAddress(&nGZSceneGraph::cLODCommand::GetName)},
    // The COM director's factory for class 0x2c674b2c: every LOD store is ours from here.
    {"nGZSceneGraph_cLODLevelsStore_Create", 0xab6f40, 32, 0x4367d05d,
     reinterpret_cast<void *>(&nGZSceneGraph::cLODLevelsStore::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
