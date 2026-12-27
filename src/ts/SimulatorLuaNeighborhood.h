#pragma once
#include "gz/cRZAutoRefCount.h"
#include "sg/cILightingManager.h"
#include "ts/cEdithObjectDefinition.h"
#include "ts/cTSLuaBinding.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSNeighborhoodGroupData.h"
#include "ts/cTSNeighborhoodManager.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>

class cITSLotInfo;
class cITSNeighbor;
class cITSNeighborhoodInfo;
class cITSObject;

// The neighbourhood, its lots and what is around them, as a simulator script can hold them. See SimulatorLuaPeople.h for how a script uses
// such a class; the names it calls the methods by are in cTSSimulatorLuaCommands.cpp. RVAs are 1.18.0.187.
namespace nTSSimulatorLua {

// Constructor function 0x5601a0.
class cTSLuaObjectDefinition : public nTSLua::cTSLuaObject {
public:
    static constexpr char kClassName[] = "ObjectDefinition";
    static constexpr uint32_t kOriginalVTable = 0xdd5768;

    ~cTSLuaObjectDefinition() noexcept override {} // deleting destructor 0x55e7b0

    // cTSLuaObject.
    bool Init(lua_State *state) override;                                        // 0x56af10: the object's GUID
    bool Shutdown(lua_State *) override { mDefinition = nullptr; return true; }  // folded 0x572920
    int PushDescription(lua_State *state) override;                              // 0x573510: every field, from key 1

    int GetField(lua_State *state); // 0x562920: field

private:
    cRZAutoRefCount<cITSObjectDefinition> mDefinition; // +8
};
static_assert(sizeof(cTSLuaObjectDefinition) == 0xc);

// Constructor function 0x55fdd0.
class cTSLuaLightingManager : public nTSLua::cTSLuaObject {
public:
    static constexpr char kClassName[] = "LightingManager";
    static constexpr uint32_t kOriginalVTable = 0xdd6040;

    ~cTSLuaLightingManager() noexcept override {} // deleting destructor 0x55e440

    // cTSLuaObject.
    bool Init(lua_State *state) override;                                      // 0x56a700
    bool Shutdown(lua_State *) override { mLighting = nullptr; return true; }  // folded 0x572920

    int SetPlacementRoomLightPercent(lua_State *state); // 0x571a30: room, percent

private:
    cRZAutoRefCount<nTSSG::cILightingManager> mLighting; // +8
};
static_assert(sizeof(cTSLuaLightingManager) == 0xc);

// Constructor function 0x560000. Neighbourhoods are named by their numbers, the types of neighbourhoods by a word.
class cTSLuaNeighborhoodManager : public nTSLua::cTSLuaObject {
public:
    static constexpr char kClassName[] = "NeighborhoodManager";
    static constexpr uint32_t kOriginalVTable = 0xdd60a4;

    ~cTSLuaNeighborhoodManager() noexcept override {} // deleting destructor 0x55e670

    // cTSLuaObject.
    bool Init(lua_State *state) override;                                     // 0x56a960
    bool Shutdown(lua_State *) override { mManager = nullptr; return true; }  // 0x5729d0

    int CountNeighborhoodsOfType(lua_State *state);    // 0x565650: type, number (any when left out)
    int GetCurrentNeighborhoodType(lua_State *state);  // 0x561ee0
    int GetNeighborhoodType(lua_State *state);         // 0x565070: neighbourhood
    int GetNeighborhoodIds(lua_State *state);          // 0x564ee0: {main neighbourhood, those that belong to it...}
    int IsValidNeighborhood(lua_State *state);         // 0x56bce0: neighbourhood
    int GetLotIdsByNeighborhood(lua_State *state);     // 0x5639a0: neighbourhood
    int GetLotIdsInAllNeighborhoods(lua_State *state); // 0x563ba0
    int GetNeighborhoodIdFromLotId(lua_State *state);  // 0x564e50: lot
    int GetSeasonOfQuadrant(lua_State *state);         // 0x567890: neighbourhood, quadrant; -1 without the neighbourhood

private:
    const char *TypeName(cITSNeighborhoodInfo *info) const;

    std::unordered_map<std::string, uint32_t> mKinds;  // +0x08: cITSNeighborhoodInfo::GetKind by the word for it
    cRZAutoRefCount<cITSNeighborhoodManager> mManager; // +0x28
};
static_assert(sizeof(cTSLuaNeighborhoodManager) == 0x2c);

// Constructor function 0x55ff80. The neighbourhood that is loaded. Lots are named by their numbers.
class cTSLuaNeighborhood : public nTSLua::cTSLuaObject {
public:
    static constexpr char kClassName[] = "Neighborhood";
    static constexpr uint32_t kOriginalVTable = 0xdd6274;

    ~cTSLuaNeighborhood() noexcept override {} // deleting destructor 0x55e5f0

    // cTSLuaObject.
    bool Init(lua_State *state) override;                                                    // 0x56a8f0
    bool Shutdown(lua_State *) override { mNeighborhood = nullptr; mGroup = nullptr; return true; } // folded 0x572970

    int GetLotType(lua_State *state);                  // 0x563ed0: lot
    int GetLotOwner(lua_State *state);                 // 0x563cd0: lot
    int SetLotOwner(lua_State *state);                 // 0x570bf0: lot, owner
    int GetLotValue(lua_State *state);                 // 0x563f50: lot
    int GetLotName(lua_State *state);                  // 0x563c60: lot
    int IsValidLot(lua_State *state);                  // 0x56bca0: lot
    int GetLotIds(lua_State *state);                   // 0x5638e0
    int GetLotIdsInAllNeighborhoods(lua_State *state); // 0x563ae0
    int GetNeighborhoodIdFromLotId(lua_State *state);  // 0x564dd0: lot
    int IsHobbyFlagSet(lua_State *state);              // 0x56b4f0: lot, hobby from 1
    // The apartments of an apartment house: arrays from key 0 with an element for each.
    int GetApartmentLinkedFamilies(lua_State *state);     // 0x5633c0: lot
    int GetApartmentLinkedLots(lua_State *state);         // 0x5634a0: lot
    int GetApartmentLinkedControlRooms(lua_State *state); // 0x5632e0: lot
    int GetRoommateId(lua_State *state);                  // 0x567640: lot
    int SetApartmentControlRoom(lua_State *state);        // 0x570510: lot, apartment, room
    int SetRoommateId(lua_State *state);                  // 0x571b10: lot, apartment, neighbour id
    int GetApartmentBaseLot(lua_State *state);            // 0x561400: lot
    int SetApartmentMaxRent(lua_State *state);            // 0x570430: lot, rent
    int SetApartmentMinRent(lua_State *state);            // 0x5704a0: lot, rent
    int SetMaxApartments(lua_State *state);               // 0x5703c0: lot, count
    int GetWitchLotType(lua_State *state);                // 0x569ba0: 1 when this is the lot of the good witches, 2 of the bad, else 0
    int UpdateLotClass(lua_State *state);                 // 0x573720: lot
    int IsApartmentResident(lua_State *state);            // 0x56b210: object id of a person
    int IsApartmentDoor(lua_State *state);                // 0x56b1d0: object id
    int IsRoommate(lua_State *state);                     // 0x56bbb0: object id of a person
    int IsNeighborsApartment(lua_State *state);           // 0x56b7d0: neighbour id, object id of a door
    int GetNeighborsApartment(lua_State *state);          // 0x564820: neighbour id; the object id of the door, or 0

private:
    // The lot whose number is the first argument; a script error when there is none.
    cITSLotInfo *LotArgument(cIGZLua5Thread *thread) const;
    int PushConnections(lua_State *state, int32_t (cITSLotInfo::*get)(int32_t index)) const;

    // The class of a lot drawn towards the average class of the lots near (x, y).
    uint32_t SmoothedLotClass(uint32_t lotClass, int32_t x, int32_t y) const; // 0x56c250
    // Marks the lot as one of a low, middle or high class, and tells the simulator.
    void MarkLotClass(cITSLotInfo *lot, uint32_t lotClass) const;             // 0x5709b0

    bool IsDoorOfApartment(uint32_t objectId) const;                    // 0x574c50: false away from an apartment lot
    bool IsApartmentOf(cITSObject *door, cITSNeighbor *neighbor) const; // 0x574cf0

    cRZAutoRefCount<cITSNeighborhood> mNeighborhood;   // +0x8
    cRZAutoRefCount<cITSNeighborhoodGroupData> mGroup; // +0xc: the lots of every neighbourhood that belongs to it
};
static_assert(sizeof(cTSLuaNeighborhood) == 0x10);

} // namespace nTSSimulatorLua
