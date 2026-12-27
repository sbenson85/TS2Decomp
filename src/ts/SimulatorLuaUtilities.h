#pragma once
#include "gz/cGZLua5Api.h"

// The functions a simulator script calls without an instance (SimulatorLuaCommands registers them): texts, object ids, bits, messages, the
// state of the game and its settings, and the businesses of lots. Each takes its arguments from the stack (1 is the first) and answers the
// number of its results; all are __cdecl. RVAs are 1.18.0.187.
namespace nTSSimulatorLua {

// ---- Global functions ----

int __cdecl GetString(lua_State *state);           // 0x567dc0: string table, entry, resource group
int __cdecl GetStringBySelector(lua_State *state); // 0x567e90: string table, entry, the GUID of the object whose table it is
int __cdecl CreateObjectGuid(lua_State *state);    // 0x5605c0: high half, low half
int __cdecl SplitObjectGuid(lua_State *state);     // 0x572a70: GUID; its high half and its low half
int __cdecl RoundFloat(lua_State *state);          // 0x5700e0: number; the nearest integer, of two the even one

// On whole numbers of 32 bits; the results are unsigned. A script counts the bits from 1.
int __cdecl IsBitSet(lua_State *state);   // 0x56b4a0 (also IsFlagSet): number, bit
int __cdecl SetBit(lua_State *state);     // 0x5708b0 (also SetFlag): number, bit
int __cdecl ClearBit(lua_State *state);   // 0x55f420 (also ClearFlag): number, bit
int __cdecl BitwiseAnd(lua_State *state); // 0x55f150: two numbers
int __cdecl BitwiseOr(lua_State *state);  // 0x55f1b0: two numbers
int __cdecl BitwiseXOr(lua_State *state); // 0x55f210: two numbers
int __cdecl ShiftLeft(lua_State *state);  // 0x55f090: number, count
int __cdecl ShiftRight(lua_State *state); // 0x55f0f0: number, count; zeros come in

// ---- nMessaging ----

// Has the object run its tree of this name when the message is sent. ORIGINAL-BUG: UnsubscribeMessage is this function too (0x573030),
// so a script cannot take a subscription back.
int __cdecl SubscribeMessage(lua_State *state);  // 0x573030: object id, message, tree name
int __cdecl PostScriptMessage(lua_State *state); // 0x56ce50 (PostMessage): message, up to four data words and among them one text

// ---- nGameState ----

int __cdecl GetLotTripInfo(lua_State *state);        // 0x563e40: whether a lot transition is under way, a word, the lot it started from
int __cdecl GetTransitionsEnabled(lua_State *state); // 0x569350
int __cdecl GetSaveLotEnabled(lua_State *state);     // 0x5677a0
int __cdecl GetCurrentState(lua_State *state);       // 0x5620c0: the id of the game's mode
int __cdecl GetInstalledEps(lua_State *state);       // 0x562f70: a bit for each expansion pack
int __cdecl IsEpInstalled(lua_State *state);         // 0x56b420: the pack's bit, from 0
int __cdecl GetGameProperty(lua_State *state);       // 0x567110 (GetProperty): name of a setting; nil when there is none
int __cdecl SetGameProperty(lua_State *state);       // 0x571580 (SetProperty): name, value; a number keeps the type the setting has

// ---- nBusiness ----

int __cdecl LotHasBusiness(lua_State *state); // 0x56c0a0: lot
int __cdecl CreateBusiness(lua_State *state); // 0x55fa20: lot, which has none
int __cdecl RemoveBusiness(lua_State *state); // 0x56fb70: lot; whether it had one

} // namespace nTSSimulatorLua
