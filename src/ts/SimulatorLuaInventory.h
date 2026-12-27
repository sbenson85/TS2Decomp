#pragma once
#include "gz/cRZAutoRefCount.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryManager.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSLuaBinding.h"

#include <cstddef>
#include <cstdint>

// The inventories of the game as a simulator script can hold them: `Inventory.new(kind, owner)`, and from that its tokens. See
// SimulatorLuaPeople.h for how a script uses such a class; the names it calls the methods by are in cTSSimulatorLuaCommands.cpp. A script
// counts tokens and their properties from 1, the methods that say "place" from 0, as the game does. RVAs are 1.18.0.187.
namespace nTSSimulatorLua {

// Whose inventory: the first argument of `new`, and what cITSInventory::GetOwnerKind answers.
enum InventoryKind : uint32_t { kGlobalInventory, kLotInventory, kFamilyInventory, kNeighborInventory, kGameWideInventory };

// Which tokens a script asks for.
struct TokenFilter {
    static constexpr int32_t kAny = -1;

    int32_t guid = kAny;
    int32_t flags = kAny; // exactly these
    int16_t category = 0; // of the tokens that stand for one object; the counted ones have none

    bool Accepts(cITSInventoryToken *token) const; // whatever the category
};
static_assert(sizeof(TokenFilter) == 0xc);

// Constructor function 0x55fd30.
class cTSLuaInventory : public nTSLua::cTSLuaObject {
public:
    class cTSLuaInventoryToken;

    static constexpr char kClassName[] = "Inventory";
    static constexpr uint32_t kOriginalVTable = 0xdd5800;

    ~cTSLuaInventory() noexcept override {} // deleting destructor 0x55e350

    // cTSLuaObject.
    bool Init(lua_State *state) override;                                                     // 0x56a530: kind, owner
    bool Shutdown(lua_State *) override { mInventory = nullptr; mObjects = nullptr; return true; } // folded 0x572970

    int AddToken(lua_State *state);             // 0x55ec90: GUID, properties (a table, or one by one); whether there was room
    int AddTokenWithCategory(lua_State *state); // 0x55ee10: GUID, category, properties
    int RemoveTokensOfGuid(lua_State *state);   // 0x56fea0: GUID, flags, mask; whether any went
    int RemoveMarkedTokens(lua_State *state);   // 0x56fe90
    int FindToken(lua_State *state);            // 0x560e60: GUID, flags, mask, backwards; an InventoryToken or nil
    int GetTokenAtIndex(lua_State *state);      // 0x569100: index; an InventoryToken or nil
    int CopyToken(lua_State *state);            // 0x55f6c0: place, kind and owner of the inventory to copy from (this one)
    int CopyCountedToken(lua_State *state);     // 0x55f5c0: the same for a counted token

    // Tables of InventoryTokens by index, {} for none. The first four are of the tokens of one category (0 unless they are asked for one).
    int GetTokens(lua_State *state);               // 0x5679c0
    int GetTokensByCategory(lua_State *state);     // 0x5679f0: category
    int GetTokensByFlags(lua_State *state);        // 0x567a40: flags
    int GetTokensByGuid(lua_State *state);         // 0x567a80: GUID, flags (0)
    int GetCountedTokens(lua_State *state);        // 0x561c70
    int GetCountedTokensByFlags(lua_State *state); // 0x561ca0: flags
    int GetCountedTokensByGuid(lua_State *state);  // 0x561ce0: GUID, flags (0)
    int CountAllTokens(lua_State *state);          // 0x55f810
    int CountTokensByFlags(lua_State *state);      // 0x55f890: flags
    int CountTokensByGuid(lua_State *state);       // 0x55f900: GUID, flags (0)

    int GetTokenArchiveGuids(lua_State *state);  // 0x568f30: index; the GUIDs of the records kept of its object
    int CreateTokenFromObject(lua_State *state); // 0x560bd0: object id; the token's place, or -1
    int CreateObjectFromToken(lua_State *state); // 0x560560: place; the object's id, or 0

private:
    int PushTokens(lua_State *state, const TokenFilter &filter) const;            // 0x567af0
    int PushCountedTokens(lua_State *state, const TokenFilter &filter) const;     // 0x561d50
    int32_t CountTokens(lua_State *state, const TokenFilter &filter) const;       // 0x55f990
    int PushAddedToken(cIGZLua5Thread *thread, cITSInventoryToken *token) const;
    // The inventory the arguments of a copy name; a script error when there is none.
    cITSInventory *CopySource(cIGZLua5Thread *thread) const;

    cRZAutoRefCount<cITSInventory> mInventory;     // +0x8
    cRZAutoRefCount<cTSInventoryManager> mObjects; // +0xc: the objects made from its tokens
};
static_assert(sizeof(cTSLuaInventory) == 0x10);

// Only an Inventory makes one.
class cTSLuaInventory::cTSLuaInventoryToken : public nTSLua::cTSLuaObject {
public:
    static constexpr char kClassName[] = "InventoryToken";
    static constexpr uint32_t kOriginalVTable = 0xdd57cc;

    explicit cTSLuaInventoryToken(cITSInventoryToken *token) : mToken(token) {}
    ~cTSLuaInventoryToken() noexcept override {} // deleting destructor 0x55e3d0

    static int __cdecl RefuseNew(lua_State *state); // the constructor function 0x55fdb0: a script error

    // cTSLuaObject.
    bool Init(lua_State *) override { return true; }                         // folded 0x148260
    bool Shutdown(lua_State *) override { mToken = nullptr; return true; }   // folded 0x572920
    const char *UnidentifiedSlot10() override { return UnidentifiedText(); } // 0x5731e0: as the base's
    int PushDescription(lua_State *state) override;                          // 0x573200: GUID, Flags and the properties

    int GetGuid(lua_State *state);         // 0x562b30
    int GetFlags(lua_State *state);        // 0x5629a0
    int SetFlag(lua_State *state);         // 0x570910: flags
    int TestFlag(lua_State *state);        // 0x573180: flags; whether it has one of them
    int ClearFlag(lua_State *state);       // 0x55f480: flags
    int GetCategory(lua_State *state);     // 0x561710
    int SetCategory(lua_State *state);     // 0x570820: category
    int CountProperties(lua_State *state); // 0x55f7d0
    int ClearProperties(lua_State *state); // 0x55f4b0
    int SetProperty(lua_State *state);     // 0x571500: index, value
    int GetProperty(lua_State *state);     // 0x567090: index
    int PushProperty(lua_State *state);    // 0x56d190: value
    int PopProperty(lua_State *state);     // 0x56cdf0: whether there was one, and the last one
    int GetProperties(lua_State *state);   // 0x566fc0: {value, ...}
    int SetProperties(lua_State *state);   // 0x571400: values (a table, or one by one)

private:
    // The place of the property the first argument names; a script error when there is none.
    int16_t PropertyArgument(cIGZLua5Thread *thread) const;

    cRZAutoRefCount<cITSInventoryToken> mToken; // +8
};
static_assert(sizeof(cTSLuaInventory::cTSLuaInventoryToken) == 0xc);

} // namespace nTSSimulatorLua
