// Differential tests for the inventories a simulator script can hold (src/ts/SimulatorLuaInventory.cpp). How the two sides run and what
// the fakes answer: ts_simulator_lua_town.h. A function is called as a script calls it, by the name the library gives it. The inventories
// and their tokens are real ones (cTSInventory, cTSInventoryToken, tested by ts_inventory.cpp) on both sides, but that copying from another
// is only logged; what a script leaves in them is logged after each script. The manager of an inventory's objects is the side's own.
//
// Narrowings: what is not compared, or not run (each is also in the rows' notes, db/status/SimulatorLuaBusinessInventory.jsonl):
// - 0x560e60, 0x569100 (findToken, getTokenAtIndex): not run on a place that holds no token: none of the game's code leaves one, and an
//   InventoryToken without a token is only good for a crash (0x562b3c reads through it).
//
// Functions under test (0x56d940 gives the methods their names in Lua):
// - cTSLuaInventory: the deleting destructor 0x55e350, AddToken 0x55ec90, AddTokenWithCategory 0x55ee10, CopyCountedToken 0x55f5c0,
//   CopyToken 0x55f6c0, CountAllTokens 0x55f810, CountTokensByFlags 0x55f890, CountTokensByGuid 0x55f900, new 0x55fd30,
//   CreateObjectFromToken 0x560560, CreateTokenFromObject 0x560bd0, FindToken 0x560e60, GetCountedTokens 0x561c70,
//   GetCountedTokensByFlags 0x561ca0, GetCountedTokensByGuid 0x561ce0, GetTokens 0x5679c0, GetTokensByCategory 0x5679f0,
//   GetTokensByFlags 0x567a40, GetTokensByGuid 0x567a80, GetTokenArchiveGuids 0x568f30, GetTokenAtIndex 0x569100, Init 0x56a530,
//   RemoveMarkedTokens 0x56fe90, RemoveTokensOfGuid 0x56fea0
// - what they share: CountTokens 0x55f990, PushCountedTokens 0x561d50, FindInventory 0x5630a0, PushTokens 0x567af0
// - cTSLuaInventoryToken: the deleting destructor 0x55e3d0, ClearFlag 0x55f480, ClearProperties 0x55f4b0, CountProperties 0x55f7d0,
//   RefuseNew 0x55fdb0, GetCategory 0x561710, GetFlags 0x5629a0, GetGuid 0x562b30, GetProperties 0x566fc0, GetProperty 0x567090,
//   PopProperty 0x56cdf0, PushProperty 0x56d190, SetCategory 0x570820, SetFlag 0x570910, SetProperties 0x571400, SetProperty 0x571500,
//   TestFlag 0x573180, PushDescription 0x573200
#include "ts_simulator_lua_town.h"

#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"

namespace {

using namespace luatown;

const vtpair::Entry kInventoryPairs[] = {
    {"cTSLuaInventory", nTSSimulatorLua::cTSLuaInventory::kOriginalVTable, &OwnTable<nTSSimulatorLua::cTSLuaInventory>},
    {"cTSLuaInventoryToken", nTSSimulatorLua::cTSLuaInventory::cTSLuaInventoryToken::kOriginalVTable,
     [] {
         static const nTSSimulatorLua::cTSLuaInventory::cTSLuaInventoryToken object(nullptr);
         return TableOf(&object);
     }},
};
const vtpair::Registrar kInventoryRegistrar{kInventoryPairs, std::size(kInventoryPairs)};

struct TokenCom : Com {
    uint32_t GetClassObject(uint32_t classId, uint32_t iid, void **out) override
    {
        if (classId != cTSInventoryToken::kClassId) return Com::GetClassObject(classId, iid, out);
        return cTSInventoryToken::Create()->QueryInterface(iid, out);
    }
};

struct Inventory final : cTSInventory {
    Inventory(const char *name, uint16_t kind, uint16_t owner) : name(name)
    {
        AddRef(); // the test's
        SetOwner(kind, owner);
        SetDirty(false);
        SetTokensDirty(false);
    }

    cITSInventoryToken &Put(InventoryTokenList::iterator (cITSInventory::*end)(), uint32_t guid, uint16_t flags, int16_t category, std::vector<int16_t> properties, uint32_t object)
    {
        cITSInventoryToken *const token = cTSInventoryToken::Create();
        token->SetGuid(guid);
        token->SetFlags(flags);
        token->SetCategory(category);
        token->SetObjectId(object);
        for (const int16_t value : properties) token->AddProperty(value);
        if (end == &cITSInventory::TokensEnd)
            cTSInventory::AddToken(token);
        else
            AddEntry(token);
        return *token;
    }
    cITSInventoryToken &Single(uint32_t guid, uint16_t flags = 0, int16_t category = 0, std::vector<int16_t> properties = {}, uint32_t object = 0)
    {
        return Put(&cITSInventory::TokensEnd, guid, flags, category, std::move(properties), object);
    }
    cITSInventoryToken &Counted(uint32_t guid, uint16_t flags, int16_t count, int16_t key) { return Put(&cITSInventory::EntriesEnd, guid, flags, 0, {count, key}, 0); }

    void LogTokens(const char *what, Iterator begin, Iterator end) const
    {
        for (Iterator at = begin; at != end; ++at) {
            cITSInventoryToken *const token = at->Get();
            if (!token) {
                Log("%s: %s %d: none", name, what, int(at - begin));
                continue;
            }
            std::string properties;
            for (auto value = token->PropertiesBegin(); value != token->PropertiesEnd(); ++value) properties += " " + std::to_string(*value);
            token->AddRef();
            Log("%s: %s %d: %x, flags %x, category %d, object %x,%s; held %u", name, what, int(at - begin), token->GetGuid(), token->GetFlags(), token->GetCategory(), token->GetObjectId(),
                properties.c_str(), token->Release());
        }
    }

    int16_t AddToken(cITSInventoryToken *token) override { return isFull ? int16_t(-1) : cTSInventory::AddToken(token); }
    bool RemoveTokens(uint32_t guid, int16_t value, int16_t mask, int16_t category) override
    {
        Log("%s: remove %x, %x of %x, category %d", name, guid, uint16_t(value), uint16_t(mask), category);
        return cTSInventory::RemoveTokens(guid, value, mask, category);
    }
    Iterator TokenAt(int16_t index) override { return Log("%s: token at %d", name, index), cTSInventory::TokenAt(index); }
    Iterator FindToken(uint32_t guid, int16_t start, uint16_t value, uint16_t mask, bool backwards, int16_t category) override
    {
        Log("%s: find %x from %d, %x of %x, %d, category %d", name, guid, start, value, mask, backwards, category);
        return cTSInventory::FindToken(guid, start, value, mask, backwards, category);
    }
    bool TransferToken(cITSInventory *from, int16_t index, bool copyProperties, bool moveObject) override
    {
        return Log("%s: copy %d of %s, %d %d", name, index, static_cast<Inventory *>(from)->name, copyProperties, moveObject), takes;
    }
    bool MergeEntryFrom(cITSInventory *from, int16_t index) override
    {
        return Log("%s: copy counted %d of %s", name, index, static_cast<Inventory *>(from)->name), takes;
    }

    const char *name;
    bool isFull = false;
    bool takes = true;
};

// A town with an inventory of each kind.
class Stores {
public:
    explicit Stores(difftest::Context &ctx) : town(ctx), mCom(std::make_unique<ComScope>())
    {
        for (Inventory *const *at = std::begin(all); at != std::end(all); ++at) (*at)->SetOwnerGroup(0xb0 + uint32_t(at - std::begin(all)));
        Hood &hood = town.AddHood(nullptr);
        hood.inventories = {{{0, 0}, &neighborhood}, {{1, 10}, &lot}, {{2, 0x80000007}, &family}, {{3, 4}, &neighbor}, {{3, 0xffff8005}, &distant}};
        town.globalInventory = &gameWide;
    }
    void Run(ScriptRunner &scripts, const char *script)
    {
        scripts.Run(script);
        LogAll();
    }
    void LogAll()
    {
        const difftest::NotCounted quiet;
        for (Inventory *const inventory : all) {
            inventory->LogTokens("token", inventory->TokensBegin(), inventory->TokensEnd());
            inventory->LogTokens("counted", inventory->EntriesBegin(), inventory->EntriesEnd());
            if (inventory->IsDirty() || inventory->AreTokensDirty()) Log("%s: changed %d %d", inventory->name, inventory->IsDirty(), inventory->AreTokensDirty());
            inventory->SetDirty(false);
            inventory->SetTokensDirty(false);
        }
    }
    void LogReferences()
    {
        for (Inventory *const inventory : all) {
            inventory->AddRef();
            Log("%s is held %u times", inventory->name, inventory->Release());
        }
    }

    Town town;

private:
    struct ComScope {
        ComScope() : saved(gCom) { gCom = &com; }
        ~ComScope() { gCom = saved; }
        TokenCom com;
        Com *saved;
    };
    std::unique_ptr<ComScope> mCom; // makes the inventories' tokens

public:
    Inventory neighborhood{"neighborhood's", 0, 0}, lot{"lot's", 1, 10}, family{"family's", 2, 7}, neighbor{"neighbor's", 3, 4}, distant{"distant neighbor's", 3, 0x8005},
        gameWide{"game's", 4, 0};
    Inventory *const all[6] = {&neighborhood, &lot, &family, &neighbor, &distant, &gameWide};
};

DIFF_TEST(SimulatorLua_InventoryNew, 0x56a530)
{
    World world(ctx);
    Compare(world, "inventories", [&](World &) {
        Stores stores(ctx);
        int32_t guid = 100;
        for (Inventory *const inventory : stores.all) inventory->Single(uint32_t(guid++));
        {
            ScriptRunner scripts(stores.town);
            const auto run = [&](const char *script) { stores.Run(scripts, script); };
            run("function first(i) return i:getTokenAtIndex(1):getGUID() end");
            run("log(first(Inventory.new(0)), first(Inventory.new(1, 10)), first(Inventory.new(2, -2147483641)), first(Inventory.new(3, 4)), first(Inventory.new(4)))");
            run("log(first(Inventory.new(0, 9)), first(Inventory.new(3, -32763)), first(Inventory.new(4, 9)))");
            for (const char *const call : {"Inventory.new(5)", "Inventory.new(-1, 10)", "Inventory.new(1)", "Inventory.new(1, 11)", "Inventory.new(2, 7)", "Inventory.new(3, 5)"}) run(call);
            run("log(Inventory.kTypeGlobal, Inventory.kTypeLot, Inventory.kTypeFamily, Inventory.kTypeNeighbor)");
            run("i = Inventory.new(1, 10) log(describe(i, 16))");
            stores.LogReferences();
            run("shutdown(i)");
            stores.LogReferences();
            stores.town.hood = nullptr;
            run("Inventory.new(1, 10)");
            run("Inventory.new(5)");
            run("Inventory.new(4)");
        }
        stores.LogReferences();
    });
}

DIFF_TEST(SimulatorLua_InventoryAdd, 0x55ec90)
{
    World world(ctx);
    Compare(world, "adding tokens", [&](World &) {
        Stores stores(ctx);
        {
            ScriptRunner scripts(stores.town);
            const auto run = [&](const char *script) { stores.Run(scripts, script); };
            run("i = Inventory.new(1, 10)");
            run("log(i:addToken(-5), i:addToken(6, 1, -2, 70000), i:addToken(7, {10, -20.5, 70001}), i:addToken(8, {}), i:addToken(9, {4}, 3), i:addToken(10, 3, {4}))");
            run("log(i:addTokenWithCategory(-11, 2), i:addTokenWithCategory(12, -3, 1, -2), i:addTokenWithCategory(13, 70000, {5, 6}))");
            run("log(i:addTokenWithCategory(14), i:addTokenWithCategory(15, 1, {4}, 3))");
            run("log(i:addToken(18, 5), i:addTokenWithCategory(19, 1, 5))"); // one, which is no table
            stores.lot.isFull = true;
            run("log(i:addToken(16), i:addTokenWithCategory(17, 1))");
        }
        stores.LogReferences();
    });
}

DIFF_TEST(SimulatorLua_InventoryLists, 0x567af0)
{
    World world(ctx);
    Compare(world, "lists of tokens", [&](World &) {
        Stores stores(ctx);
        Inventory &lot = stores.lot;
        lot.Single(0x50, 1);
        lot.Single(0x51, 0, 0, {1, 2});
        lot.Single(0x50, 0x8001);
        lot.Single(0x50, 1, 2);
        lot.Single(0x52, 0);
        *(lot.TokensBegin() + 4) = nullptr;
        lot.Single(0x50, 0);
        lot.Single(0xfffffffe, 3, -2);
        lot.Single(0x51, 0xffff);
        lot.Counted(0x50, 1, 5, 6);
        lot.Counted(0x51, 0, 6, 7);
        lot.Counted(0x50, 0, 7, 8);
        lot.Counted(0x53, 0, 7, 8);
        lot.Counted(0x50, 0x8001, 9, 10);
        *(lot.EntriesBegin() + 3) = nullptr;
        {
            ScriptRunner scripts(stores.town);
            const auto run = [&](const char *script) { stores.Run(scripts, script); };
            run("i = Inventory.new(1, 10) n = Inventory.new(3, 4)");
            run("function list(name, t) for k = 0, 12 do if t[k] then log(name, k, t[k]:getGUID(), t[k]:getFlags()) end end log(name, table.getn(t)) end");
            const char *const kArguments[] = {"", "1", "0", "-1", "2", "-2", "65534", "-32767", "32769", "80", "81", "80, 1", "80, 0", "80, -1", "80, -32767", "80, 32769", "-1, 1", "-1, -1", "99"};
            for (const char *const name : {"getTokens", "getSingularTokens", "getTokensByFlags", "getSingularTokensByFlags", "getTokensByGUID", "getSingularTokensByGUID", "getSingularTokensByCategory",
                                           "getCountedTokens", "getCountedTokensByFlags", "getCountedTokensByGUID"})
                for (const char *const arguments : kArguments)
                    scripts.Run((std::string("list('") + name + "', i:" + name + "(" + arguments + "))").c_str());
            for (const char *const name : {"countTokens", "countTokensByFlags", "countTokensByGUID"})
                for (const char *const arguments : kArguments) scripts.Run((std::string("log(i:") + name + "(" + arguments + "))").c_str());
            run("list('none', n:getTokens()) list('none', n:getCountedTokens()) log(n:countTokens())");
        }
        stores.LogReferences();
    });
}

DIFF_TEST(SimulatorLua_InventoryFind, 0x560e60)
{
    World world(ctx);
    Compare(world, "finding tokens", [&](World &) {
        Stores stores(ctx);
        stores.lot.Single(0x50, 1, 0, {1});
        stores.lot.Single(0x51, 2, 0, {2});
        stores.lot.Single(0x50, 3, 0, {3});
        stores.lot.Single(0x50, 1, 4, {4});
        stores.lot.Single(0x50, 8, 0, {5});
        {
            ScriptRunner scripts(stores.town);
            const auto run = [&](const char *script) { stores.Run(scripts, script); };
            run("i = Inventory.new(1, 10) function find(...) t = i:findToken(unpack(arg)) if t then log(t:getProperty(1)) else log(t) end end");
            run("find(80) find(81) find(82) find(80, 3) find(80, 2) find(80, 65539) find(80, 1, 1) find(80, 0, 1) find(80, 1, 65537)");
            run("find(80, 1, 1, true) find(80, 1, 1, false) find(80, 0, 0, true) find(80, 9, 1, nil)");
            run("for at = -1, 7 do t = i:getTokenAtIndex(at) if t then log(at, t:getProperty(1)) else log(at, t) end end");
        }
        stores.LogReferences();
    });
}

DIFF_TEST(SimulatorLua_InventoryRemove, 0x56fea0)
{
    World world(ctx);
    Compare(world, "removing tokens", [&](World &) {
        Stores stores(ctx);
        Inventory &lot = stores.lot;
        for (const uint16_t flags : {0, 1, 2, 3, 1, 0x8000}) lot.Single(0x50, flags, 0, {}, 0x90u + flags);
        lot.Single(0x50, 1, 2);
        lot.Single(0x50, 2, 2);
        lot.Single(0x51, 4);
        lot.Single(0x51, 0, 0);
        {
            ScriptRunner scripts(stores.town);
            const auto run = [&](const char *script) { stores.Run(scripts, script); };
            run("i = Inventory.new(1, 10) log(i:removeTokensOfGUID(82, 0))");
            run("log(i:removeTokensOfGUID(80, 1))");
            run("log(i:removeTokensOfGUID(80, 65538, 65538))");
            run("log(i:removeTokensOfGUID(80, 1, 1, 2))"); // of category 2 there is one, but it stays
            run("log(i:removeTokensOfGUID(80))");
            run("log(i:removeTokensOfGUID(80, 0, 0, 0, 0))"); // more arguments than it knows
            run("log(i:removeTokensMarkedForDeletion())");
            run("log(i:removeTokensMarkedForDeletion())");
            run("log(i:removeTokensOfGUID(81, 0, 0))");
        }
        stores.LogReferences();
    });
}

DIFF_TEST(SimulatorLua_InventoryCopy, 0x5630a0)
{
    World world(ctx);
    Compare(world, "copying tokens", [&](World &) {
        Stores stores(ctx);
        {
            ScriptRunner scripts(stores.town);
            const auto run = [&](const char *script) { stores.Run(scripts, script); };
            run("i = Inventory.new(1, 10) d = Inventory.new(3, -32763) g = Inventory.new(4)");
            for (const char *const name : {"copyToken", "copyCountedToken"}) {
                for (const char *const arguments : {"0", "70000", "1, 0", "1, 1", "2, 1, 10", "2, 1, 11", "2, 2, -2147483641", "3, 3, 4", "3, 3, 5", "4, 4", "4, 4, 9", "5, 5", "5, -1", "6, 65537, 10"})
                    for (const char *const inventory : {"i", "d", "g"})
                        run((std::string("log(") + inventory + ":" + name + "(" + arguments + "))").c_str());
                stores.lot.takes = false;
                run((std::string("log(i:") + name + "(1), d:" + name + "(1, 3, -32763), d:" + name + "(1, 3, 32773))").c_str());
                run((std::string("log(i:") + name + "(1))").c_str());
                stores.lot.takes = true;
                Hood *const hood = std::exchange(stores.town.hood, nullptr);
                run((std::string("log(i:") + name + "(1, 1, 10))").c_str()); // its own needs no neighbourhood
                run((std::string("log(i:") + name + "(1, 4))").c_str());
                stores.town.hood = hood;
            }
        }
        stores.LogReferences();
    });
}

DIFF_TEST(SimulatorLua_InventoryObjects, 0x560bd0)
{
    World world(ctx);
    Compare(world, "objects of tokens", [&](World &) {
        Stores stores(ctx);
        Town &town = stores.town;
        town.AddObject(21).selector.guid = 0x5021;
        town.AddObject(-22).selector.guid = 0x5022;
        town.AddObject(23).selector.guid = 0x5023;
        town.AddObject(24);
        town.AddDefinition(0x5024).definition.fields[9] = 4;
        town.AddDefinition(0x5025).definition.fields[9] = 2; // a person
        town.records[0x61] = uint32_t(-22);
        stores.lot.Single(0x5022, 1, 0, {}, 0x61);
        stores.lot.Single(0x5024, 1, 0, {}, 0x62);
        stores.lot.Single(0x5025, 1);
        stores.lot.Single(0x5026, 1);
        stores.lot.Single(0x5024, 5); // out in the world
        *(stores.lot.TokensBegin() + 3) = nullptr;
        // One with an object that is gone from the list, but not from the memory behind its end.
        const cRZAutoRefCount<cITSInventoryToken> removed(&stores.lot.Single(0x5027, 0, 0, {}, 0x99));
        stores.lot.RemoveTokenAt(5);
        {
            ScriptRunner scripts(town);
            const auto run = [&](const char *script) { stores.Run(scripts, script); };
            run("i = Inventory.new(1, 10) log(i:createObjectFromToken(0), i:createObjectFromToken(65536))"); // the same, the second time as before
            run("show(i:getTokenArchiveGUIDS(6))");
            town.newObject = 24;
            run("log(i:createObjectFromToken(1), i:createObjectFromToken(2), i:createObjectFromToken(3), i:createObjectFromToken(99), i:createObjectFromToken(-1))");
            run("log(i:createTokenFromObject(21))");
            run("log(i:createTokenFromObject(-22), i:createTokenFromObject(99))");
            town.nextRecord = 0;
            run("log(i:createTokenFromObject(23))");
            town.nextRecord = 0x81;
            stores.lot.isFull = true;
            run("log(i:createTokenFromObject(23))");
            for (const char *const arguments : {"1", "2", "3", "4", "5", "0", "99", "65537"}) run((std::string("show(i:getTokenArchiveGUIDS(") + arguments + "))").c_str());
            town.hasRecordIds = false;
            run("show(i:getTokenArchiveGUIDS(1))");
            run("shutdown(i)"); // what is marked goes
        }
        stores.LogReferences();
    });
}

DIFF_TEST(SimulatorLua_InventoryToken, 0x573200)
{
    World world(ctx);
    Compare(world, "a token", [&](World &) {
        Stores stores(ctx);
        stores.lot.Single(0x80000050, 0x8003, -2, {5, -6, 7});
        stores.lot.Single(0x51);
        stores.lot.Single(0x52, 0, 0, {8});
        {
            ScriptRunner scripts(stores.town);
            const auto run = [&](const char *script) { stores.Run(scripts, script); };
            run("i = Inventory.new(1, 10) t = i:getTokenAtIndex(1) e = i:getTokenAtIndex(2)");
            run("log(t:getGUID(), t:getFlags(), t:getCategory(), t:countProperties())");
            run("d = describe(t) show(d) log(d.GUID, d.Flags)");
            run("d = describe(e) show(d) log(d.GUID, d.Flags) show(describe(i:getTokenAtIndex(3)))");
            run("log(t:testFlag(1), t:testFlag(4), t:testFlag(6), t:testFlag(65536), t:testFlag(0))");
            run("log(t:setFlag(65540), t:getFlags())");
            run("log(t:clearFlag(98306), t:getFlags())");
            run("log(t:setCategory(70000), t:getCategory(), e:getCategory())");
            run("log(t:getProperty(1), t:getProperty(2), t:getProperty(3))");
            for (const char *const call : {"t:getProperty(0)", "t:getProperty(4)", "t:getProperty(-1)", "t:getProperty(65537)", "e:getProperty(1)", "t:setProperty(0, 1)", "t:setProperty(4, 1)",
                                           "e:setProperty(1, 1)"})
                run(call);
            run("log(t:setProperty(1, 70000), t:setProperty(3, -9))");
            run("log(t:pushProperty(-70000), t:countProperties())");
            run("show(t:getPropertiesCopy()) show(e:getPropertiesCopy())");
            run("log(t:popProperty()) log(e:popProperty())");
            run("log(t:setProperties(1, -2, 70000))");
            run("log(t:setProperties({4, -5.5, 70001}))");
            run("log(t:setProperties({6}, 7, 8))"); // the rest does not count
            run("log(t:setProperties(7, {8}))");
            run("log(t:setProperties({}))");
            run("log(e:setProperties(1), e:setProperties(), e:countProperties())");
            run("e:pushProperty(1) log(e:clearProperties(), e:countProperties())");
            run("InventoryToken.new(1)");
            run("shutdown(t)");
        }
        stores.LogReferences();
    });
}

} // namespace
