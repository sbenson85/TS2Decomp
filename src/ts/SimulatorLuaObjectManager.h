#pragma once
#include "ts/cTSLuaBinding.h"
#include "ts/cTSPerson.h" // ReachableRoomSet

#include <cstdint>
#include <new>

// What a simulator script finds, makes and removes objects with: `ObjectManager.new()` has no state of its own, its methods work on
// the object table, the object definitions and the neighbours. Objects and neighbours go to a script as ids and definitions as GUIDs;
// a list is a table numbered from 1. RVAs are 1.18.0.187.
namespace nTSSimulatorLua {

// Constructor function 0x560220.
class cTSLuaObjectManager : public nTSLua::cTSLuaObject {
public:
    static constexpr char kClassName[] = "ObjectManager";
    static constexpr uint32_t kOriginalVTable = 0xdd5c10;

    ~cTSLuaObjectManager() noexcept override {} // deleting destructor 0x55e820

    // cTSLuaObject.
    bool Init(lua_State *) override { return true; }     // folded 0x148260
    bool Shutdown(lua_State *) override { return true; } // folded 0x148260

    int GetObjectIdFromGuid(lua_State *state); // 0x565dc0: GUID; the first object of the definition, 0 for none
    int GetPersonIdFromGuid(lua_State *state); // 0x566c20: GUID; the same for people
    int GetGuidOfObject(lua_State *state);     // 0x565cc0: object
    // 0x565ec0: [query], the query's parameters..., [include all]. The queries are the kQuery_ constants of the class: all objects,
    // those of a GUID, the parts of an object, those with a value in a data field, and those in the rooms a neighbour can walk to.
    // Without `include all` the objects that are out of the world are left out.
    int GetObjectIds(lua_State *state);
    int GetNeighborIds(lua_State *state);           // 0x564ab0: [mask]
    int GetPersonIds(lua_State *state);             // 0x566d30: [include all], [mask of species]
    int IsObject(lua_State *state);                 // 0x573a40: object
    int IsNeighbor(lua_State *state);               // 0x5739e0: neighbour
    int GetDistance(lua_State *state);              // 0x5625a0: object, object
    int GetDirection(lua_State *state);             // 0x5623f0: from object, to object; a facing: eighths of a turn
    int IsWallBetween(lua_State *state);            // 0x569700: object, object
    int GetDefinitionGuids(lua_State *state);       // 0x565be0
    int IsDefinition(lua_State *state);             // 0x56bd60: GUID
    int Create(lua_State *state);                   // 0x5603b0: GUID; the new object
    int Remove(lua_State *state);                   // 0x56fd50: object; 1
    int GetRelatedNeighborIds(lua_State *state);    // 0x5651c0: neighbour; those it has a relationship to
    int GetLoadBearingRoom(lua_State *state);       // 0x563580: object; the room it stands in
};
static_assert(sizeof(cTSLuaObjectManager) == 8);

} // namespace nTSSimulatorLua

// The set of rooms as the original's code that is not replaced makes and destroys it (our code uses the container).
struct ReachableRoomSetAdapters {
    // 0x55dbc0: the largest load factor it is given is not used (1 is), and an allocator has no state.
    static ReachableRoomSet *__fastcall Construct(void *memory, void *, const float *, const void *) { return ::new (memory) ReachableRoomSet; }
    // 0x55df20
    static void __fastcall Destruct(ReachableRoomSet *rooms, void *) { rooms->~unordered_set(); }
};
