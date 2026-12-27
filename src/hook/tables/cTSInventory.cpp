#include "hook/hooks.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"

// cTSInventory and cTSInventoryToken in the standalone shape (docs/standalone-shape.md): the factories 0x4e9b50 and
// 0x4eb300 build our classes, so the game reaches our slots directly; the slot entries are adapters for direct calls
// (the inventory's devirtualized calls into its tokens) and for objects still carrying the game's vtables. Folded
// bodies shared with unrelated classes (shared_vf_*) and bodies under 5 bytes are not hooked (db/status/cTSInventory.jsonl).
namespace {

using A = cTSInventoryAdapters;
using T = cTSInventoryTokenAdapters;
#define ADAPTER(f) reinterpret_cast<void *>(&A::f)
#define TOKEN(f) reinterpret_cast<void *>(&T::f)

const HookSpec kHooks[] = {
    // cTSInventory
    {"cTSInventory_Create", 0x4e9b50, 32, 0xf494591b, reinterpret_cast<void *>(&cTSInventory::Create)},
    {"cTSInventory_Construct", 0x4e8940, 32, 0x04fe0e3a, ADAPTER(Construct)},
    {"cTSInventory_DeletingDestructor", 0x4e8a50, 32, 0xad5b0e30, ADAPTER(DeletingDestructor)},
    {"cTSInventory_QueryInterface", 0x4e9cd0, 32, 0x28331e14, ADAPTER(QueryInterface)},
    {"cTSInventory_Write", 0x4eae90, 32, 0xf7c89144, ADAPTER(Write)},
    {"cTSInventory_Read", 0x4e9d00, 32, 0xc9096ce3, ADAPTER(Read)},
    {"cTSInventory_GetGZCLSID", 0x4e9bb0, 6, 0xfced37c8, ADAPTER(GetGZCLSID)},
    {"cTSInventory_SetOwner", 0x4ea480, 21, 0x14b1874e, ADAPTER(SetOwner)},
    {"cTSInventory_ClearTokens", 0x4e8f50, 32, 0x0acc07a4, ADAPTER(ClearTokens)},
    {"cTSInventory_ClearEntries", 0x4e8f30, 22, 0x2329e7d9, ADAPTER(ClearEntries)},
    {"cTSInventory_AddToken", 0x4e8e90, 32, 0xad2ccd30, ADAPTER(AddToken)},
    {"cTSInventory_CreateToken", 0x4e8d80, 32, 0x975b5a17, ADAPTER(CreateToken)},
    {"cTSInventory_RemoveTokens", 0x4ea040, 32, 0xa8997375, ADAPTER(RemoveTokens)},
    {"cTSInventory_PurgeMarkedTokens", 0x4ea020, 11, 0x6bc0ade1, ADAPTER(PurgeMarkedTokens)},
    {"cTSInventory_RemoveTokenAt", 0x4ea130, 32, 0x43aa3144, ADAPTER(RemoveTokenAt)},
    {"cTSInventory_TokenAt", 0x4e9b10, 32, 0xb504a27a, ADAPTER(TokenAt)},
    {"cTSInventory_MoveTokenUp", 0x4ea950, 32, 0xb85dae49, ADAPTER(MoveTokenUp)},
    {"cTSInventory_MoveTokenDown", 0x4ea6f0, 32, 0x37f3016d, ADAPTER(MoveTokenDown)},
    {"cTSInventory_FindTokenByFlags", 0x4e9830, 32, 0x7e67e082, ADAPTER(FindTokenByFlags)},
    {"cTSInventory_FindToken", 0x4e9960, 32, 0xec3ec630, ADAPTER(FindToken)},
    {"cTSInventory_FindTokenIf", 0x4e9ad0, 32, 0xc09f1408, ADAPTER(FindTokenIf)},
    {"cTSInventory_GetTokenAt", 0x4e9bc0, 32, 0x23b942c9, ADAPTER(GetTokenAt)},
    {"cTSInventory_TokensEnd", 0x4ea510, 12, 0xa809c1bc, ADAPTER(TokensEnd)},
    {"cTSInventory_CountTokens", 0x4ea4b0, 32, 0x4fceb074, ADAPTER(CountTokens)},
    {"cTSInventory_AddEntry", 0x4e8c40, 32, 0x56c1ff33, ADAPTER(AddEntry)},
    {"cTSInventory_AddEntryCount", 0x4e8af0, 32, 0x3e40dbec, ADAPTER(AddEntryCount)},
    {"cTSInventory_RemoveEntryCount", 0x4ea520, 32, 0x11385de2, ADAPTER(RemoveEntryCount)},
    {"cTSInventory_RemoveEntry", 0x4ea090, 32, 0x82fbaa8e, ADAPTER(RemoveEntry)},
    {"cTSInventory_RemoveEntryAt", 0x4ea0e0, 32, 0x030f280b, ADAPTER(RemoveEntryAt)},
    {"cTSInventory_FindEntry", 0x4e9730, 32, 0x610b3a28, ADAPTER(FindEntry)},
    {"cTSInventory_FindEntryByKey", 0x4e97d0, 32, 0x26102eb8, ADAPTER(FindEntryByKey)},
    {"cTSInventory_EntryAt", 0x4e9790, 32, 0xf469b652, ADAPTER(EntryAt)},
    {"cTSInventory_MoveEntryUp", 0x4ea820, 32, 0xb85dae49, ADAPTER(MoveEntryUp)},
    {"cTSInventory_MoveEntryDown", 0x4ea5c0, 32, 0x37f3016d, ADAPTER(MoveEntryDown)},
    {"cTSInventory_EntriesBegin", 0x4e9700, 12, 0x4020447c, ADAPTER(EntriesBegin)},
    {"cTSInventory_EntriesEnd", 0x4e9720, 12, 0xdbb1066a, ADAPTER(EntriesEnd)},
    {"cTSInventory_ValidateTokens", 0x4ea1a0, 32, 0xa3a9dfe7, ADAPTER(ValidateTokens)},
    {"cTSInventory_TransferToken", 0x4e91f0, 32, 0xd621923b, ADAPTER(TransferToken)},
    {"cTSInventory_MergeEntryFrom", 0x4e8fe0, 32, 0x9672a17b, ADAPTER(MergeEntryFrom)},
    {"cTSInventory_RemoveMarkedTokensIf", 0x4e83c0, 32, 0xa299f82b, ADAPTER(RemoveMarkedTokensIf)},
    {"cTSInventory_RemoveTokensWithGuidIf", 0x4e8510, 32, 0xa299f82b, ADAPTER(RemoveTokensWithGuidIf)},
    {"cTSInventory_RemoveMatchingTokensIf", 0x4e8650, 32, 0x1a0c610a, ADAPTER(RemoveMatchingTokensIf)},
    {"cTSInventory_DeleteObjectRecords", 0x4e9c80, 32, 0x0bd9bd4b, ADAPTER(DeleteObjectRecords)},
    {"cTSInventory_ReserveObjectIds", 0x4eabf0, 32, 0xf188d6d1,
     reinterpret_cast<void *>(&cTSInventory::ReserveObjectIds)},

    // cTSInventoryToken
    {"cTSInventoryToken_Create", 0x4eb300, 32, 0xf21c1f54, reinterpret_cast<void *>(&cTSInventoryToken::Create)},
    {"cTSInventoryToken_DeletingDestructor", 0x4eb220, 32, 0x19472430, TOKEN(DeletingDestructor)},
    {"cTSInventoryToken_QueryInterface", 0x4eb460, 32, 0x64e45725, TOKEN(QueryInterface)},
    {"cTSInventoryToken_Release", 0x4eb570, 23, 0x459f37b7, TOKEN(Release)},
    {"cTSInventoryToken_Write", 0x4eb6f0, 32, 0x9a2a740d, TOKEN(Write)},
    {"cTSInventoryToken_Read", 0x4eb490, 32, 0xc9a8fb8c, TOKEN(Read)},
    {"cTSInventoryToken_GetGZCLSID", 0x4eb350, 6, 0x40cfbc92, TOKEN(GetGZCLSID)},
    {"cTSInventoryToken_TestFlags", 0x4eb6e0, 15, 0x1790c468, TOKEN(TestFlags)},
    {"cTSInventoryToken_AddFlags", 0x4eb590, 12, 0x3217a6af, TOKEN(AddFlags)},
    {"cTSInventoryToken_ClearFlags", 0x4eb2a0, 13, 0x4d0232fe, TOKEN(ClearFlags)},
    {"cTSInventoryToken_GetValue", 0x4eb3f0, 5, 0xecd56773, TOKEN(GetValue)},
    {"cTSInventoryToken_SetValue", 0x4eb6d0, 12, 0x86ae7afc, TOKEN(SetValue)},
    {"cTSInventoryToken_GetPropertyCount", 0x4eb2b0, 9, 0x7e0d84b9, TOKEN(GetPropertyCount)},
    {"cTSInventoryToken_PopProperty", 0x4eb400, 32, 0xafb0f36e, TOKEN(PopProperty)},
    {"cTSInventoryToken_AddProperty", 0x4eb430, 32, 0x2d618311, TOKEN(AddProperty)},
    {"cTSInventoryToken_GetProperty", 0x4eb3a0, 32, 0x7fa17d7b, TOKEN(GetProperty)},
    {"cTSInventoryToken_SetProperty", 0x4eb5a0, 32, 0x8cf444fc, TOKEN(SetProperty)},
    {"cTSInventoryToken_RemoveProperty", 0x4eb2c0, 32, 0xe0117994, TOKEN(RemoveProperty)},
    {"cTSInventoryToken_PropertyAt", 0x4eb360, 32, 0x52d0aa31, TOKEN(PropertyAt)},
    {"cTSInventoryToken_PropertiesBegin", 0x4eb3e0, 12, 0x445a43d1, TOKEN(PropertiesBegin)},
    {"cTSInventoryToken_CopyFrom", 0x4eb180, 32, 0xdc3132d3, TOKEN(CopyFrom)},
};

#undef ADAPTER
#undef TOKEN

} // namespace

REGISTER_HOOKS(kHooks);
