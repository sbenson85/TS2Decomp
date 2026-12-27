// Inventories (cTSInventory): the single things in them (tokens) and the stacks of equal things (entries).
#include "areas.h"
#include "model_world.h"
#include "stream_bytes.h"

#include "ifaces/GscObjectDefTableStub.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"

#include <set>
#include <string>

namespace golden {
namespace {

constexpr uint32_t kLamp = 0x10000001, kChair = 0x10000002, kApple = 0x10000003, kUninstalled = 0x10000009;
constexpr uint32_t kSaveVersion = 0xcb; // of a save whose things have every field

// The object definitions of the installed game: an inventory drops things it does not know when it is loaded.
class Definitions final : public ifaces::GscObjectDefTableStub<Definitions> {
public:
    [[noreturn]] void Unasked(const char *, const char *slot) const { Unexpected(slot); }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    void *FindRecord(uint32_t guid) override
    {
        return guid == kLamp || guid == kChair || guid == kApple ? &mDefinition : nullptr;
    }

private:
    class Definition final : public cIGZUnknown {
    public:
        bool QueryInterface(uint32_t, void **) override { return false; }
        uint32_t AddRef() override { return 1; }
        uint32_t Release() override { return 1; }
    };
    Definition mDefinition;
};

class InventoryWorld {
public:
    InventoryWorld()
    {
        mWorld.AddClass(cTSInventoryToken::kClassId, &cTSInventoryToken::Create);
        mWorld.Globals().SetObjectDefTable(&mDefinitions);
    }

private:
    Definitions mDefinitions;
    ModelWorld mWorld;
};

using Inventory = Counted<cITSInventory>;
Inventory NewInventory() { return Hold(cTSInventory::Create()); }

// The guids' last digits, in order.
std::string Things(cITSInventory &inventory)
{
    std::string text;
    for (auto it = inventory.TokensBegin(); it != inventory.TokensEnd(); ++it)
        text += std::to_string((*it)->GetGuid() & 0xf) + " ";
    return text;
}

// How many there are of a stack.
int CountOf(cITSInventory &inventory, uint32_t guid, uint16_t key)
{
    const auto entry = inventory.FindEntry(guid, key);
    return entry == inventory.EntriesEnd() ? 0 : (*entry)->GetProperty(0);
}

void Properties(Test &t)
{
    const Counted<cITSInventoryToken> token = Hold(cTSInventoryToken::Create());
    token->SetFlags(0x11);
    token->AddFlags(0x102);
    token->ClearFlags(0x10);
    t.Equal("the flags", token->GetFlags(), 0x103);
    t.Equal("any flag of a mask", token->TestFlags(0x300), true);
    t.Equal("no flag of a mask", token->TestFlags(0x210), false);

    token->AddProperty(5);
    t.Equal("set a property past the end", token->SetProperty(3, -8), true);
    t.Equal("the list grew", token->GetPropertyCount(), 4);
    t.Equal("a property in between", token->GetProperty(2), 0);
    t.Equal("the property set", static_cast<int16_t>(token->GetProperty(3)), -8);
    token->RemoveProperty(0);
    t.Equal("the others move up", static_cast<int16_t>(token->GetProperty(2)), -8);
    int16_t last = 0;
    t.Equal("take the last", token->PopProperty(&last), true);
    t.Equal("the last", last, -8);
    t.Equal("how many are left", token->GetPropertyCount(), 2);

    token->SetGuid(kChair);
    token->SetValue(-300);
    token->SetCategory(6);
    token->SetObjectId(1234);
    const Counted<cITSInventoryToken> copy = Hold(cTSInventoryToken::Create());
    copy->CopyFrom(token.get());
    token->SetProperty(0, 77);
    t.Equal("the copy's guid", copy->GetGuid(), kChair);
    t.Equal("the value is not copied", copy->GetValue(), 0);
    t.Equal("the copy's category", copy->GetCategory(), 6);
    t.Equal("the copy's object", copy->GetObjectId(), 1234);
    t.Equal("the copy's properties are its own", copy->GetProperty(0), 0);
}

void Tokens(Test &t)
{
    InventoryWorld world;
    const Inventory inventory = NewInventory();
    t.Equal("the first index", inventory->CreateToken(kLamp, 1, 0), 0);
    inventory->CreateToken(kChair, 0, 0);
    inventory->CreateToken(kLamp, 0, 2);
    t.Equal("the last index", inventory->CreateToken(kLamp, 1, 0), 3);
    t.Equal("the things", Things(*inventory), "1 2 1 1 ");
    t.Equal("the things changed", inventory->AreTokensDirty(), true);
    t.Equal("things of category 0 with flag 1", inventory->CountTokens(1, 1, 0), 2);
    t.Equal("things of category 0 without", inventory->CountTokens(0, 1, 0), 1);

    const auto indexOf = [&](cITSInventory::Iterator found) { return found - inventory->TokensBegin(); };
    t.Equal("find the first lamp", indexOf(inventory->FindToken(kLamp, 0, 0, 0, false, 0)), 0);
    t.Equal("find the next lamp", indexOf(inventory->FindToken(kLamp, 1, 0, 0, false, 0)), 3);
    t.Equal("find the lamp before", indexOf(inventory->FindToken(kLamp, 3, 0, 0, true, 0)), 0);
    t.Equal("find a lamp of category 2", indexOf(inventory->FindToken(kLamp, 0, 0, 0, false, 2)), 2);
    t.Equal("find an apple", inventory->FindToken(kApple, 0, 0, 0, false, 0) == inventory->TokensEnd(), true);

    t.Equal("move the chair up", inventory->MoveTokenUp(1), true);
    t.Equal("the first cannot go up", inventory->MoveTokenUp(0), false);
    t.Equal("the last cannot go down", inventory->MoveTokenDown(3), false);
    t.Equal("the things moved", Things(*inventory), "2 1 1 1 ");
    t.Equal("move the chair down", inventory->MoveTokenDown(0), true);
    t.Equal("the things moved back", Things(*inventory), "1 2 1 1 ");

    // Things marked for removal are not found any more, and go together.
    inventory->GetTokenAt(0)->AddFlags(4);
    inventory->GetTokenAt(2)->AddFlags(4);
    t.Equal("a marked lamp is passed over", indexOf(inventory->FindToken(kLamp, 0, 0, 0, false, 0)), 3);
    t.Equal("purge", inventory->PurgeMarkedTokens(), true);
    t.Equal("what is left", Things(*inventory), "2 1 ");
    t.Equal("purge again", inventory->PurgeMarkedTokens(), false);
    t.Equal("remove the lamps", inventory->RemoveTokensWithGuid(kLamp), true);
    t.Equal("the chair is left", Things(*inventory), "2 ");
}

void Stacks(Test &t)
{
    InventoryWorld world;
    const Inventory inventory = NewInventory();
    t.Equal("ten apples", inventory->AddEntryCount(kApple, 1, 0, 10), true);
    t.Equal("five more", inventory->AddEntryCount(kApple, 1, 0, 5), true);
    t.Equal("three of another kind", inventory->AddEntryCount(kApple, 2, 0, 3), true);
    t.Equal("none", inventory->AddEntryCount(kLamp, 0, 0, 0), false);
    t.Equal("the stacks", inventory->EntryCount(), 2);
    t.Equal("the first stack", CountOf(*inventory, kApple, 1), 15);
    t.Equal("the second stack", CountOf(*inventory, kApple, 2), 3);

    t.Equal("take four", inventory->RemoveEntryCount(kApple, 1, 4), true);
    t.Equal("eleven left", CountOf(*inventory, kApple, 1), 11);
    t.Equal("take more than there are", inventory->RemoveEntryCount(kApple, 2, 100), true);
    t.Equal("an empty stack goes", inventory->EntryCount(), 1);
    t.Equal("take from no stack", inventory->RemoveEntryCount(kApple, 2, 1), false);

    inventory->AddEntryCount(kApple, 1, 0, 32760);
    t.Equal("a stack is full at", CountOf(*inventory, kApple, 1), 32767);

    // Another inventory takes over a stack and a thing; the first keeps its own.
    inventory->CreateToken(kLamp, 3, 1);
    inventory->GetTokenAt(0)->AddProperty(42);
    const Inventory other = NewInventory();
    other->AddEntryCount(kApple, 1, 0, 6);
    inventory->RemoveEntryCount(kApple, 1, 32757);
    t.Equal("merge a stack", other->MergeEntryFrom(inventory.get(), 0), true);
    t.Equal("the merged stack", CountOf(*other, kApple, 1), 16);
    t.Equal("no such stack to merge", other->MergeEntryFrom(inventory.get(), 1), false);
    t.Equal("take a thing", other->TransferToken(inventory.get(), 0, true, false), true);
    t.Equal("the thing's flags", other->GetTokenAt(0)->GetFlags(), 3);
    t.Equal("the thing's property", other->GetTokenAt(0)->GetProperty(0), 42);
    t.Equal("no such thing to take", other->TransferToken(inventory.get(), 1, true, false), false);
}

void InventorySaved(Test &t)
{
    InventoryWorld world;
    const Inventory inventory = NewInventory();
    inventory->AddEntryCount(kApple, 7, 2, 12);
    inventory->CreateToken(kLamp, 1, 3);
    inventory->CreateToken(kUninstalled, 0, 0);
    inventory->CreateToken(kChair, 0, 0);
    cITSInventoryToken &lamp = *inventory->GetTokenAt(0);
    lamp.SetValue(-45);
    lamp.SetObjectId(1001);
    lamp.AddProperty(9);
    lamp.AddProperty(-10);
    const Bytes bytes = Saved(*inventory);
    // Version and two counts; 18 bytes for each of the four things, and 2 for each of their four properties.
    t.Equal("the record's size", bytes.size(), 12 + 4 * 18 + 4 * 2);

    const Inventory loaded = NewInventory();
    loaded->CreateToken(kChair, 0, 0); // the record takes the place of what was there
    if (!t.True("Read", Load(*loaded, bytes, kSaveVersion))) return;
    t.Equal("the things, without the unknown one", Things(*loaded), "1 2 ");
    t.Equal("the stack", CountOf(*loaded, kApple, 7), 12);
    if (loaded->TokenCount() != 2) return;
    cITSInventoryToken &same = *loaded->GetTokenAt(0);
    t.Equal("the lamp's flags", same.GetFlags(), 1);
    t.Equal("the lamp's category", same.GetCategory(), 3);
    t.Equal("the lamp's value", same.GetValue(), -45);
    t.Equal("the lamp's object", same.GetObjectId(), 1001);
    t.Equal("the lamp's properties", same.GetPropertyCount(), 2);
    t.Equal("the lamp's last property", static_cast<int16_t>(same.GetProperty(1)), -10);
}

// Things in saves of old versions: some fields came later.
void OldTokens(Test &t)
{
    struct Case {
        const char *name;
        uint32_t version;
        Bytes record;
        uint32_t object;
        int value, category;
    };
    // Guid, flags; (value), (object), (category); one property.
    const Case cases[] = {
        {"0xb3", 0xb3, {1, 0, 0, 0x10, 3, 0, /**/ 1, 0, 0, 0, 0x2a, 0}, 0, 0, 0},
        {"0xb4", 0xb4, {1, 0, 0, 0x10, 3, 0, /**/ 0x39, 5, 0, 0, /**/ 1, 0, 0, 0, 0x2a, 0}, 0x539, 0, 0},
        {"0xc2", 0xc2, {1, 0, 0, 0x10, 3, 0, /**/ 0xfe, 0xff, 0x39, 5, 0, 0, /**/ 1, 0, 0, 0, 0x2a, 0}, 0x539, -2, 0},
        {"0xcb", 0xcb, {1, 0, 0, 0x10, 3, 0, /**/ 0xfe, 0xff, 0x39, 5, 0, 0, 8, 0, /**/ 1, 0, 0, 0, 0x2a, 0}, 0x539, -2, 8},
    };
    for (const Case &c : cases) {
        const std::string name = std::string("version ") + c.name + ": ";
        const Counted<cITSInventoryToken> token = Hold(cTSInventoryToken::Create());
        if (!t.True(name + "Read", Load(*token, c.record, c.version))) continue;
        t.Equal(name + "the guid", token->GetGuid(), kLamp);
        t.Equal(name + "the flags", token->GetFlags(), 3);
        t.Equal(name + "the object", token->GetObjectId(), c.object);
        t.Equal(name + "the value", token->GetValue(), c.value);
        t.Equal(name + "the category", token->GetCategory(), c.category);
        t.Equal(name + "the property", token->GetProperty(0), 42);
    }
}

} // namespace

Area InventoryTests()
{
    return {"inventories",
            {{"a thing's flags and properties", &Properties},
             {"single things", &Tokens},
             {"stacks, and moves between inventories", &Stacks},
             {"an inventory through its record", &InventorySaved},
             {"things of old saves", &OldTokens}}};
}

} // namespace golden
