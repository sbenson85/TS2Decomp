#pragma once
#include "gz/cRZAutoRefCount.h"
#include "ts/cTSInventory.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// The items of an inventory as the panels show them, in groups: tokens of one guid lie on one stack. A token is given by
// its index in the inventory. RVAs are 1.18.0.187. In effect through cTSWinProcInventoryNew and
// cTSWinProcStackableInventoryPopup, the only classes that use them.

// One stack, a group of tokens (0x10 bytes; the copy constructor 0x6676a6, the destructor 0x667cb6 and the assignment
// 0x784edc are the compiler's own).
class InventoryGroup {
public:
    void Reset(cITSInventory *inventory); // 0xc25560: with no tokens of it yet

    // 0xc25450: true when the token is on the stack afterwards; false for one of another guid.
    bool TryAdd(int32_t token);
    bool Remove(int32_t token); // 0xc25520: false when it was not there

    int32_t GetCount() const { return static_cast<int32_t>(mTokens.size()); } // folded 0x16db20
    int32_t GetLast() const { return mTokens.empty() ? -1 : mTokens.back(); } // 0xc25500: the one on top, -1 for none

    cRZAutoRefCount<cITSInventory> mInventory; // +0x00
    std::vector<int32_t> mTokens;              // +0x04
};

static_assert(sizeof(InventoryGroup) == 0x10, "size");
static_assert(offsetof(InventoryGroup, mTokens) == 0x04, "layout");

// All the stacks of an inventory (0x10 bytes; destructor 0x667cfa).
class InventoryGroups {
public:
    void Reset(cITSInventory *inventory); // 0xc25af0: with no stacks yet

    int32_t Add(int32_t token);                      // 0xc25880: the index of the token's stack, or -1
    bool Remove(int32_t token);                      // 0xc259d0: an empty stack goes too
    void Clear() { mGroups.clear(); }                // 0xc25990
    InventoryGroup &At(uint32_t index) { return mGroups[index]; }           // 0xc259c0
    uint32_t GetCount() const { return static_cast<uint32_t>(mGroups.size()); } // folded 0x9acb40's

    cRZAutoRefCount<cITSInventory> mInventory; // +0x00
    std::vector<InventoryGroup> mGroups;       // +0x04
};

static_assert(sizeof(InventoryGroups) == 0x10, "size");
static_assert(offsetof(InventoryGroups, mGroups) == 0x04, "layout");
