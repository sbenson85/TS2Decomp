#pragma once
#include "gz/cGZLua5Api.h"
#include "ts/cTSObject.h" // TSObjectWordArray

#include <cstdint>

// The functions a simulator script reads and writes the data of the game with: that of people, neighbours, objects and object
// definitions, the relationships of neighbours, the constants of behaviours and the globals of the simulator. An object, a
// neighbour or a definition that is not there, and an index that is out of range, end the script with an error. A comment gives a
// function's arguments; "definition" is the GUID of an object definition. RVAs are 1.18.0.187.
namespace nTSSimulatorLua::nDataAccess {

int __cdecl SetPersonData(lua_State *state);         // 0x574700: person, index, value
int __cdecl GetPersonData(lua_State *state);         // 0x573f20: person, index
int __cdecl SetPersonMotive(lua_State *state);       // 0x574810: person, motive, value
int __cdecl GetPersonMotive(lua_State *state);       // 0x574040: person, motive
int __cdecl SetNeighborPersonData(lua_State *state); // 0x5743d0: neighbour, index, value
int __cdecl GetNeighborPersonData(lua_State *state); // 0x573ac0: neighbour, index

int __cdecl SetObjectData(lua_State *state);          // 0x574520: object, index, value
int __cdecl GetObjectData(lua_State *state);          // 0x573c20: object, index
int __cdecl GetObjectIdInSlot(lua_State *state);      // 0x573d90: object, slot; the object in the slot, 0 for none
int __cdecl SetObjectAttribute(lua_State *state);     // 0x574460: object, index, value
int __cdecl GetObjectAttribute(lua_State *state);     // 0x573b60: object, index
int __cdecl SetObjectSemiAttribute(lua_State *state); // 0x574640: object, index, value
int __cdecl GetObjectSemiAttribute(lua_State *state); // 0x573e60: object, index
int __cdecl GetObjectName(lua_State *state);          // 0x566100: object
int __cdecl GetNumObjectArrays(lua_State *state);     // 0x565a00: object
int __cdecl GetObjectArrayCopy(lua_State *state);     // 0x565a80: object, array; a table numbered from 1
int __cdecl SetObjectArray(lua_State *state);         // 0x571170: object, array, table: its values, in the table's own order
int __cdecl GetObjectGroupID(lua_State *state);       // 0x565d40: object
// 0x56cc80: object, instance, source, force: gives the object another tree table; whether it has one now. An object that is being
// animated keeps its own unless `force`, which is an error when the person who runs the script is interacting with the object.
int __cdecl OverrideTreeTable(lua_State *state);

int __cdecl SetObjectDefinitionField(lua_State *state); // 0x5745b0: definition, field, value
int __cdecl GetObjectDefinitionField(lua_State *state); // 0x573cc0: definition, field
int __cdecl GetCatalogName(lua_State *state);           // 0x561640: definition; nil for none
int __cdecl GetCatalogDescription(lua_State *state);    // 0x561570: definition; nil for none
int __cdecl GetMasterSelector(lua_State *state);        // 0x564110: definition; that of the lead tile of a multi-tile object

int __cdecl GetNeighborData(lua_State *state); // 0x564a20: neighbour, query
// 0x564bf0: neighbour, neighbour, index, [create]; false for a relationship that is not there, which `create` makes.
int __cdecl GetNeighborRelationship(lua_State *state);
int __cdecl SetNeighborRelationship(lua_State *state); // 0x570fe0: neighbour, neighbour, index, value

// The constants of the behaviour that runs the script, or of an object definition's.
int __cdecl GetConstant(lua_State *state);             // 0x561750: table, index
int __cdecl GetNumConstants(lua_State *state);         // 0x565330: table
int __cdecl GetConstantWithGuid(lua_State *state);     // 0x561980: definition, table, index
int __cdecl GetNumConstantsWithGuid(lua_State *state); // 0x565420: definition, table
int __cdecl GetConstantsTableByGuid(lua_State *state); // 0x561ae0: definition, table; a table numbered from 1

int __cdecl GetSimulatorGlobal(lua_State *state); // 0x567940: index
int __cdecl SetSimulatorGlobal(lua_State *state); // 0x571c90: index, value

int __cdecl GetCustomStationNames(lua_State *state); // 0x562100: the player's own radio stations; a table numbered from 1
int __cdecl StartSound(lua_State *state);            // 0x572af0: object, sound; true

} // namespace nTSSimulatorLua::nDataAccess

// A full array of words makes room for one more, as the original's code that is not replaced asks it to (our code uses the container).
struct ObjectWordArrayAdapters {
    // 0x256300: puts `value` before `where`; the new element.
    static int16_t *__fastcall EmplaceReallocate(TSObjectWordArray *array, void *, int16_t *where, const int16_t *value);
};
