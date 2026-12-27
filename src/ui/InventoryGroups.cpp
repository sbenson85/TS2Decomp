// The stacks of an inventory's tokens (src/ui/InventoryGroups.h).
#include "ui/InventoryGroups.h"

#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"

#include <algorithm>

namespace {

cITSInventoryToken *TokenAt(cITSInventory *inventory, int32_t token)
{
    return inventory->GetTokenAt(static_cast<int16_t>(token));
}

} // namespace

// A new stack (0xc25420) is as this leaves one without an inventory.
void InventoryGroup::Reset(cITSInventory *inventory)
{
    mInventory = inventory;
    mTokens.clear();
}

bool InventoryGroup::TryAdd(int32_t token)
{
    if (!mInventory) return false;
    if (!mTokens.empty()) {
        cITSInventoryToken *const added = TokenAt(mInventory.Get(), token);
        if (!added) return false;
        const uint32_t guid = added->GetGuid();
        cITSInventoryToken *const first = TokenAt(mInventory.Get(), mTokens.front());
        if (!first || first->GetGuid() != guid) return false;
    }
    if (std::find(mTokens.begin(), mTokens.end(), token) == mTokens.end()) mTokens.push_back(token);
    return true;
}

bool InventoryGroup::Remove(int32_t token)
{
    const auto found = std::find(mTokens.begin(), mTokens.end(), token);
    if (found == mTokens.end()) return false;
    mTokens.erase(found);
    return true;
}

// The stacks go as they do in the destructor (0x667cfa): each lets go of the inventory and its tokens (0x667cb6).
void InventoryGroups::Reset(cITSInventory *inventory)
{
    mInventory = inventory;
    mGroups.clear();
}

// A new stack is copied (0x6676a6) behind the others.
int32_t InventoryGroups::Add(int32_t token)
{
    if (!mInventory || !TokenAt(mInventory.Get(), token)) return -1;
    for (size_t i = 0; i < mGroups.size(); ++i) {
        if (mGroups[i].TryAdd(token)) return static_cast<int32_t>(i);
    }
    InventoryGroup stack;
    stack.Reset(mInventory.Get());
    stack.TryAdd(token);
    mGroups.push_back(stack);
    return static_cast<int32_t>(mGroups.size()) - 1;
}

bool InventoryGroups::Remove(int32_t token)
{
    if (!mInventory || !TokenAt(mInventory.Get(), token)) return false;
    for (auto stack = mGroups.begin(); stack != mGroups.end(); ++stack) {
        if (!stack->Remove(token)) continue;
        if (stack->GetCount() == 0) mGroups.erase(stack);
        return true;
    }
    return false;
}
