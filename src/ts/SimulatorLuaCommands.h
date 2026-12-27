#pragma once
#include "gz/cGZLua5Api.h"

#include <cstdint>

class cRZString;

// The commands of a simulator script: its answer to the behaviour tree that runs it, the trees it runs in turn, and the locals, temps
// and parameters of the tree and its object. A script that no tree runs has neither: it reads zeros and its writes are lost. A comment
// gives a function's arguments. RVAs are 1.18.0.187.
namespace nTSSimulatorLua::nCommands {

// What the script's node is answered, and whether the answer is good for the next time too (with these temps of the object).
int __cdecl SetScriptReturnValue(lua_State *state); // 0x571ba0: answer
int __cdecl SetCacheable(lua_State *state);         // 0x570760: cacheable
int __cdecl SetCacheableTemps(lua_State *state);    // 0x570790: temps...

int __cdecl GetStackObjectId(lua_State *state);     // 0x567d70
int __cdecl GetRunningObjectId(lua_State *state);   // 0x567720
int __cdecl GetRunningOnObjectId(lua_State *state); // 0x567760

// Run a tree of the object, or of an object definition (its GUID), with the object that runs the script; the tree's answer. The
// stack object is the script's own unless given.
int __cdecl RunTree(lua_State *state);         // 0x570140: tree name, [stack object, up to eight arguments]
int __cdecl RunTreeWithGuid(lua_State *state); // 0x570240: definition, tree name, [stack object, up to eight arguments]

// 0x56c880: factor, [motive]: scales what the interaction being weighed advertises to the person, in one motive or in all; 0.
int __cdecl MultiplyAdValues(lua_State *state);
int __cdecl KissingPointsUnlock(lua_State *state);  // 0x56c010: the reward drawn and unlocked, -1 for none
int __cdecl KissingPointsNumLeft(lua_State *state); // 0x56beb0: how many rewards are locked

int __cdecl SetLocal(lua_State *state);              // 0x574950: index, value
int __cdecl GetLocal(lua_State *state);              // 0x574190: index
int __cdecl SetTemp(lua_State *state);               // 0x5749d0: index, value
int __cdecl GetTemp(lua_State *state);               // 0x5742b0: index
int __cdecl SetTreeParameter(lua_State *state);      // 0x574a40: index, value
int __cdecl GetTreeParameter(lua_State *state);      // 0x574330: index
int __cdecl GetPrimitiveParameter(lua_State *state); // 0x574220: index; of the node that runs the script

// End the script with an error; its text, made as print makes it, goes to the simulator system.
int __cdecl ObjectError(lua_State *state);  // 0x56caa0: values...
int __cdecl ObjectAssert(lua_State *state); // 0x56c9e0: condition, values...: only when the condition is false

// 0xb641b0: appends the arguments from `first` on as print shows them, with tabs between them. True.
bool __cdecl AppendArguments(lua_State *state, cRZString &text, int32_t first);

} // namespace nTSSimulatorLua::nCommands
