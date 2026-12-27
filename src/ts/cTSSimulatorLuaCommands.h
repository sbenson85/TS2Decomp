#pragma once
class cIGZLua5Thread;
struct lua_State;

// What the simulator's scripts can use: the classes, libraries and functions registered with a Lua interpreter. RVAs are
// 1.18.0.187.
namespace nTSSimulatorLua {

// 0x56e280: what every script gets: reading and changing people, neighbours, objects, the lot and the neighbourhood. The
// functions that load code, and the output of print, are taken away. False without a thread.
bool __cdecl RegisterSimulatorLibrary(cIGZLua5Thread *thread);
// 0x56f980: the functions for the script a behaviour tree runs: its temps, locals, parameters, return value and error
// reports, and running trees. False without a thread.
bool __cdecl RegisterLuaCommands(cIGZLua5Thread *thread);

// Parts of RegisterSimulatorLibrary.
void __cdecl RegisterBusinessClasses(lua_State *state);    // 0x56d210
void __cdecl RegisterInventoryClasses(lua_State *state);   // 0x56d940
void __cdecl RegisterObjectManagerClass(lua_State *state); // 0x56df20

} // namespace nTSSimulatorLua
