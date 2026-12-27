#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZRefCount.h"
#include "ts/cTSInventory.h"

#include <cstddef>
#include <cstdint>
#include <map>

class cITSObject;

// cTSInventoryManager (0x18 bytes; RVAs 1.18.0.187): the objects behind the tokens of one inventory, made when they are
// asked for. A token's index in the inventory is its key here.
//   +0x00 cRZUnknown (vtable 0xdd878c, 6 slots, all but the destructor cRZUnknown's)
//
// A real class. Its constructor is hooked, so that the managers the game still makes are ours too; the members that only
// our own classes call are in effect through them.
class cTSInventoryManager : public cRZUnknown {
public:
    static constexpr uint32_t kSize = 0x18;
    static constexpr uint32_t kOriginalVTable = 0xdd878c;

    static const void *OwnVTable();

    explicit cTSInventoryManager(bool purgesTokens); // 0x5b3970
    ~cTSInventoryManager() noexcept override;        // slot 3; inlined into the deleting destructor 0x5b3a00

    void SetInventory(cITSInventory *inventory) { mInventory = inventory; } // folded 0x4043a0

    // 0x5b3cb0: deletes the tokens taken out of the inventory, and every object made that is not out in the world.
    void Reset();

    // 0x5b3d40: the token's object, made on the first call: as it was put into the inventory, or else a new one of the
    // token's kind. Null when neither can be; a sim is never made.
    cITSObject *LoadObject(int16_t token);

    // 0x5b4370: the token of an object made here, -1 for any other.
    int16_t FindToken(int16_t objectId);

    // 0x5b3b10: puts the object into the inventory, back to its old token if it came from here. The token, or negative.
    int16_t ReturnObject(int16_t objectId);
    // 0x5b3f50: as a new token. Negative when there is no room for it.
    int16_t StoreObject(cITSObject *object);

    cRZAutoRefCount<cITSInventory> mInventory;               // +0x08
    std::map<int16_t, cRZAutoRefCount<cITSObject>> mObjects; // +0x0c: by token
    bool mPurgesTokens;                                      // +0x14: Reset when the last reference goes

private:
    uint16_t MakeObject(int16_t tokenIndex);
    void DeleteObject(int16_t token, cITSObject *object); // 0x5b4100
};

static_assert(sizeof(cTSInventoryManager) == cTSInventoryManager::kSize, "size");
static_assert(offsetof(cTSInventoryManager, mInventory) == 0x08, "layout");
static_assert(offsetof(cTSInventoryManager, mObjects) == 0x0c, "layout");
static_assert(offsetof(cTSInventoryManager, mPurgesTokens) == 0x14, "layout");

extern "C" const uint8_t cTSInventoryManager_Constructor; // 0x5b3970
extern "C" const OwnedVTable ts2_cTSInventoryManager_vftable;
inline const void *cTSInventoryManager::OwnVTable() { return &ts2_cTSInventoryManager_vftable; }
