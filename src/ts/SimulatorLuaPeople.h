#pragma once
#include "gz/cRZAutoRefCount.h"
#include "ts/cTSFamily.h"
#include "ts/cTSLuaBinding.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSPerson.h"

#include <cstddef>
#include <cstdint>

// The people a simulator script can hold: a family, a person on the lot and a character of the neighbourhood. A script makes one with
// `CachedFamily.new(id)` and calls the methods below by the names in cTSSimulatorLuaCommands.cpp; the instance keeps the game's object
// until Lua collects it. A method takes its arguments from the stack (1 is the first) and answers the number of its results. RVAs are
// 1.18.0.187.
namespace nTSSimulatorLua {

// Constructor function 0x55fcb0.
class cTSLuaFamily : public nTSLua::cTSLuaObject {
public:
    static constexpr char kClassName[] = "CachedFamily";
    static constexpr uint32_t kOriginalVTable = 0xdd52e0;

    ~cTSLuaFamily() noexcept override {} // deleting destructor 0x55e2e0

    // cTSLuaObject.
    bool Init(lua_State *state) override;                                    // 0x56a4b0: the family's id
    bool Shutdown(lua_State *) override { mFamily = nullptr; return true; }  // folded 0x572920

    int GetId(lua_State *state);              // 0x5628b0
    int GetLotId(lua_State *state);           // 0x5638a0: its home
    int GetCurrentLotId(lua_State *state);    // 0x561ea0
    int GetVacationLotId(lua_State *state);   // 0x569480
    int SetVacationLotId(lua_State *state);   // 0x572420: lot; 0 ends the vacation
    int GetName(lua_State *state);            // 0x5628f0
    int GetMembers(lua_State *state);         // 0x564410: {neighbour id, ...}
    int CountMembers(lua_State *state);       // 0x565610
    int GetFunds(lua_State *state);           // 0x562af0
    int GetLastSavedFunds(lua_State *state);  // 0x5632a0
    int IsNeighborInFamily(lua_State *state); // 0x56b760: neighbour id
    int AddMemberClothing(lua_State *state);  // 0x55ec20: neighbour id; whether there is such a neighbour
    int FindFamilyInLot(lua_State *state);    // 0x56b160: lot; the id of the family that is there now, or -1

private:
    cRZAutoRefCount<cITSFamily> mFamily; // +8
};
static_assert(sizeof(cTSLuaFamily) == 0xc);

// Constructor function 0x560290.
class cTSLuaPerson : public nTSLua::cTSLuaObject {
public:
    static constexpr char kClassName[] = "CachedPerson";
    static constexpr uint32_t kOriginalVTable = 0xdd55a0;

    ~cTSLuaPerson() noexcept override {} // deleting destructor 0x55e850

    // cTSLuaObject.
    bool Init(lua_State *state) override;                                    // 0x56afa0: the person's object id
    bool Shutdown(lua_State *) override { mPerson = nullptr; return true; }  // folded 0x572920
    int PushDescription(lua_State *state) override;                          // 0x5735b0

    int GetPersonData(lua_State *state); // 0x566bd0: index
    int SetPersonData(lua_State *state); // 0x571320: index, value
    int GetMotive(lua_State *state);     // 0x5647a0: motive
    int SetMotive(lua_State *state);     // 0x570d30: motive, value
    int GetGuid(lua_State *state);       // 0x562bb0
    // The interactions that wait in the person's queue, by their place in it.
    int CountQueuedInteractions(lua_State *state);      // 0x565550
    int GetQueuedInteractionId(lua_State *state);       // 0x562fb0: place
    int GetQueuedInteractionObjectId(lua_State *state); // 0x563020: place
    int CancelQueuedInteraction(lua_State *state);      // 0x55f390: place; 1 when it was cancelled
    // The interactions that run one inside the other.
    int CountSubQueuedInteractions(lua_State *state);      // 0x565830
    int GetQueuedSubInteractionId(lua_State *state);       // 0x567f80: place
    int GetQueuedSubInteractionObjectId(lua_State *state); // 0x568000: place
    int UnlockVacationCollectible(lua_State *state);       // 0x5736c0: collectible, from 1
    int GetFriendsRequiredForPromotion(lua_State *state);  // 0x5629e0
    int IsAccessibleRoom(lua_State *state);                // 0x563120: room
    int IsQueuedObjectAdvertising(lua_State *state);       // 0x56baf0: motive

private:
    cRZAutoRefCount<cITSPerson> mPerson; // +8
};
static_assert(sizeof(cTSLuaPerson) == 0xc);

// Constructor function 0x55fe50.
class cTSLuaNeighbor : public nTSLua::cTSLuaObject {
public:
    static constexpr char kClassName[] = "CachedNeighbor";
    static constexpr uint32_t kOriginalVTable = 0xdd53f0;

    ~cTSLuaNeighbor() noexcept override {} // deleting destructor 0x55e4b0

    // cTSLuaObject.
    bool Init(lua_State *state) override;                                     // 0x56a780: the neighbour's id
    bool Shutdown(lua_State *) override { mNeighbor = nullptr; return true; } // folded 0x572920
    int PushDescription(lua_State *state) override;                           // 0x573340

    int GetPersonData(lua_State *state);     // 0x566b80: index
    int SetPersonData(lua_State *state);     // 0x5712e0: index, value
    int GetGuid(lua_State *state);           // 0x562b70
    int GetOutfitProperty(lua_State *state); // 0x566b20: outfit, property
    // The texts of the character's catalog resource; no result when there is none.
    int GetName(lua_State *state);    // 0x564970
    int GetSurname(lua_State *state); // 0x568090
    int GetBio(lua_State *state);     // 0x561470
    // These change and save the character of a user: an error for one of the game.
    int SetName(lua_State *state);     // 0x570da0: text
    int SetSurname(lua_State *state);  // 0x571d30: text
    int SetBio(lua_State *state);      // 0x5705a0: text
    int GetFullName(lua_State *state); // 0x562a20

private:
    cITSObjectSelector *Character() const;

    cRZAutoRefCount<cITSNeighbor> mNeighbor; // +8
};
static_assert(sizeof(cTSLuaNeighbor) == 0xc);

} // namespace nTSSimulatorLua
