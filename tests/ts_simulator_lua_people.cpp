// Differential tests for the people a simulator script can hold (src/ts/SimulatorLuaPeople.cpp), what they share with the other classes
// (src/ts/SimulatorLuaHelpers.cpp), and how an instance is made (nTSLua::PushNewObject). How the two sides run and what the fakes answer:
// ts_simulator_lua_town.h. A function is called as a script calls it, by the name the library gives it.
//
// Narrowings: what is not compared, or not run (each is also in the rows' notes, db/status/cTSSimulatorLuaCommands.jsonl):
// - 0x5647a0 (getMotive): the original asks for the motive before it checks its number (0x5647c3): that one reading past the motives is
//   not compared (DEVIATION(ub-fix));
// - 0x563020, 0x568000 (the object of an interaction): not run for an object that is gone (0x56306d, 0x56805a read through null;
//   DEVIATION(ub-fix)): only ours is, by ObjectOfInteractionGone;
// - 0x567f80, 0x568000, 0x5736c0: not run without a person (0x567fa3, 0x568022, 0x5736dc): an instance without one is an error of `new`.
// - 0x56c1d0 (LuaAssert): not run with a message of 0x800 characters or more: 0x56c217 asks for the old formatting that leaves such a
//   message without its end, and what follows it on the stack is read on (DEVIATION(ub-fix)).
//
// Functions under test (0x56e280 gives the methods their names in Lua):
// - cTSLuaFamily: the deleting destructor 0x55e2e0, AddMemberClothing 0x55ec20, new 0x55fcb0, GetCurrentLotId 0x561ea0, GetId 0x5628b0,
//   GetName 0x5628f0, GetFunds 0x562af0, GetLastSavedFunds 0x5632a0, GetLotId 0x5638a0, GetMembers 0x564410, CountMembers 0x565610,
//   GetVacationLotId 0x569480, Init 0x56a4b0, FindFamilyInLot 0x56b160, IsNeighborInFamily 0x56b760, SetVacationLotId 0x572420,
//   Shutdown 0x572920
// - cTSLuaNeighbor: the deleting destructor 0x55e4b0, new 0x55fe50, GetBio 0x561470, GetFullName 0x562a20, GetGuid 0x562b70,
//   GetName 0x564970, GetOutfitProperty 0x566b20, GetPersonData 0x566b80, GetSurname 0x568090, Init 0x56a780, SetBio 0x5705a0,
//   SetName 0x570da0, SetPersonData 0x5712e0, SetSurname 0x571d30, PushDescription 0x573340
// - cTSLuaPerson: the deleting destructor 0x55e850, CancelQueuedInteraction 0x55f390, new 0x560290,
//   GetFriendsRequiredForPromotion 0x5629e0, GetGuid 0x562bb0, GetQueuedInteractionId 0x562fb0, GetQueuedInteractionObjectId 0x563020,
//   IsAccessibleRoom 0x563120, GetMotive 0x5647a0, CountQueuedInteractions 0x565550, CountSubQueuedInteractions 0x565830,
//   GetPersonData 0x566bd0, GetQueuedSubInteractionId 0x567f80, GetQueuedSubInteractionObjectId 0x568000, Init 0x56afa0,
//   IsQueuedObjectAdvertising 0x56baf0, SetMotive 0x570d30, SetPersonData 0x571320, PushDescription 0x5735b0,
//   UnlockVacationCollectible 0x5736c0
// - what they share: LuaAssert 0x56c1d0, cTSLuaWrapper::cTSLuaWrapper 0xb65840, PushNewObject 0xb658b0,
//   cTSLuaObject::PushDescription 0xb65da0
#include "ts_simulator_lua_town.h"

#include "ts/SimulatorLuaHelpers.h"

#include <cstring>

namespace {

using namespace luatown;

DIFF_TEST(SimulatorLua_Family, 0x56a4b0)
{
    World world(ctx);
    Compare(world, "family", [&](World &) {
        Town town(ctx);
        Family &family = town.AddFamily(7);
        family.home = 0x80000010; // (ids and lots go to the script as signed numbers)
        family.current = 12;
        family.vacation = 13;
        family.saved = 0xfffffff0;
        family.funds = -2500;
        family.name.mString = "a family with a name longer than a small string";
        town.AddFamily(0x90000001).current = 40; // (-1879048191 to a script)
        town.AddNeighbor(3, 0x1003);
        town.AddNeighbor(4, 0x1004);
        town.AddNeighbor(-5, 0x1005);
        town.AddNeighbor(6, 0x1006).isUnborn = true;
        family.members = {0x1003, 0x9999, 0x1006, 0x1005};
        ScriptRunner scripts(town);
        scripts.Run("f = CachedFamily.new(7) log(f:getId(), f:getLotId(), f:getCurrentLotId(), f:getVacationLotId())");
        scripts.Run("log(f:getName(), f:getNumMembers(), f:getFunds(), f:getLastSavedFunds())");
        scripts.Run("show(f:getMembers())");
        scripts.Run("log(f:isNeighborInFamily(3), f:isNeighborInFamily(4), f:isNeighborInFamily(99))");
        scripts.Run("log(f:addMemberClothing(3), f:addMemberClothing(99))");
        scripts.Run("log(f:IsAFamilyInThisLot(12), f:IsAFamilyInThisLot(40), f:IsAFamilyInThisLot(41))");
        town.hasFamilies = false;
        scripts.Run("log(f:IsAFamilyInThisLot(12))");
        town.hasFamilies = true;
        scripts.Run("log(describe(f)) shutdown(f)");
        scripts.Run("CachedFamily.new(8)"); // there is none
        scripts.Run("log(CachedFamily.new(-1879048191):getId())");
        scripts.Run("CachedFamily.new(7) CachedFamily.new(7)");
    });
    Compare(world, "vacations", [&](World &) {
        Town town(ctx);
        Family &family = town.AddFamily(7);
        family.home = 10;
        Hood &hood = town.AddHood(nullptr);
        Lot &here = town.AddLot(hood, 13);
        town.AddLot(hood, 14);
        ScriptRunner scripts(town);
        scripts.Run("f = CachedFamily.new(7)");
        for (Lot *const lot : {static_cast<Lot *>(nullptr), &here}) {
            town.currentLot = lot;
            for (const uint32_t old : {13u, 14u, 15u}) { // here, elsewhere, nowhere
                family.vacation = old;
                scripts.Run("log(f:setVacationLotId(0))");
                scripts.Run("log(f:setVacationLotId(21))");
            }
        }
        town.hasController = false;
        family.vacation = 14;
        scripts.Run("f:setVacationLotId(0) f:setVacationLotId(22)");
    });
}

DIFF_TEST(SimulatorLua_Person, 0x56afa0)
{
    World world(ctx);
    Compare(world, "person", [&](World &) {
        Town town(ctx);
        town.AddObject(20);
        Person &person = town.AddPerson(21, 0x80001021);
        person.object->selector.name = "a person";
        person.object->room = -3;
        person.friends = -12;
        person.data = {{0, 11}, {5, -6}, {0xfffffffe, 23}};
        person.motives = {{0, 0.1f}, {15, -99.5f}};
        person.rooms = {4, -2, 7};
        ScriptRunner scripts(town);
        scripts.Run("p = CachedPerson.new(21) log(p:getGUID(), p:getFriendsRequiredForPromtion())");
        scripts.Run("log(p:getPersonData(0), p:getPersonData(5), p:getPersonData(65534), p:getPersonData(65541))");
        scripts.Run("log(p:setPersonData(5, 70000)) p:setPersonData(65534, -1)");
        scripts.Run("log(p:getMotive(0), p:getMotive(15)) log(p:setMotive(0, 0.1)) p:setMotive(15, -12.5)");
        for (const char *script : {"p:setMotive(16, 1)", "p:setMotive(-1, 1)"}) scripts.Run(script);
        scripts.Run("log(p:unlockVacationCollectible(1), p:unlockVacationCollectible(0), p:unlockVacationCollectible(33))");
        scripts.Run("log(p:isAccessibleRoom(4), p:isAccessibleRoom(-2), p:isAccessibleRoom(7.9), p:isAccessibleRoom(5))");
        person.walks = false;
        scripts.Run("log(p:isAccessibleRoom(4))");
        scripts.Run("show(describe(p)) shutdown(p)");
        scripts.Run("CachedPerson.new(22)"); // there is none
        scripts.Run("CachedPerson.new(20)"); // an object that is not a person
    });
    Compare(world, "no motive", [&](World &) {
        Town town(ctx);
        town.AddPerson(21, 0x1021);
        ScriptRunner scripts(town);
        scripts.Run("p = CachedPerson.new(21) p:getMotive(16)");
        scripts.Run("p:getMotive(-1)");
    });
}

DIFF_TEST(SimulatorLua_PersonInteractions, 0x55f390)
{
    World world(ctx);
    Compare(world, "interactions", [&](World &) {
        Town town(ctx);
        Object &chair = town.AddObject(30);
        Object &ghost = town.AddObject(-31);
        Person &person = town.AddPerson(21, 0x1021);
        Interaction sit, haunt, stand;
        sit.index = 4;
        sit.serial = 0x501;
        sit.object = &chair;
        sit.entry.motive = 9;
        sit.entry.stage = 0x12;
        haunt.index = -1;
        haunt.serial = 0x502;
        haunt.object = &ghost;
        haunt.entry.motive = 3;
        haunt.entry.stage = 0x13;
        stand.index = 6;
        stand.serial = 0x503;
        stand.object = &chair;
        stand.entry.motive = 5;
        stand.entry.stage = 0x13;
        person.cancellable = 0x502;
        ScriptRunner scripts(town);
        scripts.Run("p = CachedPerson.new(21) log(p:getNumQueuedInteractions(), p:getNumSubQueuedInteractions(), p:isQueuedObjAdvertisingForX(3))");
        person.pending = {&sit, nullptr, &haunt, &stand};
        person.actions = {&haunt, &stand};
        scripts.Run("log(p:getNumQueuedInteractions(), p:getNumSubQueuedInteractions())");
        scripts.Run("log(p:getQueuedInteractionId(0), p:getQueuedInteractionId(2), p:getQueuedInteractionId(65539))");
        scripts.Run("log(p:getQueuedInteractionObjectId(0), p:getQueuedInteractionObjectId(2))");
        scripts.Run("log(p:cancelQueuedInteraction(0), p:cancelQueuedInteraction(2))");
        scripts.Run("log(p:getQueuedSubInteractionId(0), p:getQueuedSubInteractionId(1))");
        scripts.Run("log(p:getQueuedSubInteractionObjectId(0), p:getQueuedSubInteractionObjectId(1))");
        for (const char *script : {"p:getQueuedInteractionId(1)", "p:getQueuedInteractionObjectId(7)", "p:cancelQueuedInteraction(65535)",
                                   "p:getQueuedSubInteractionId(2)", "p:getQueuedSubInteractionObjectId(65535)"})
            scripts.Run(script);
        scripts.Run("log(p:isQueuedObjAdvertisingForX(3), p:isQueuedObjAdvertisingForX(5.9), p:isQueuedObjAdvertisingForX(9), p:isQueuedObjAdvertisingForX(4))");
    });
}

// Ours alone: an interaction whose object is gone has no object's id (the original reads through null).
DIFF_TEST(SimulatorLua_ObjectOfInteractionGone, 0x563020)
{
    World world(ctx);
    world.Begin(Side::Ours);
    {
        Town town(ctx);
        Interaction left;
        Person &person = town.AddPerson(21, 0x1021);
        person.pending = person.actions = {&left};
        ScriptRunner scripts(town);
        scripts.Run("p = CachedPerson.new(21) log(p:getQueuedInteractionObjectId(0), p:getQueuedSubInteractionObjectId(0))");
    }
    ++ctx.cases;
    if (std::find(gLog.begin(), gLog.end(), "log [0, 0]") == gLog.end()) ctx.Fail("the id of an object that is gone is not 0");
}

DIFF_TEST(SimulatorLua_Neighbor, 0x56a780)
{
    World world(ctx);
    Compare(world, "neighbor", [&](World &) {
        Town town(ctx);
        Neighbor &neighbor = town.AddNeighbor(-9, 0x80001009);
        neighbor.attributes = {{0, 11}, {5, -6}, {uint32_t(-2), 23}};
        neighbor.character.name = "a character with a name longer than a small string";
        Catalog &catalog = neighbor.character.catalog;
        catalog.texts[0].mString = "Name";
        catalog.texts[1].mString = "Surname";
        catalog.texts[2].mString = "A biography longer than a small string.";
        ScriptRunner scripts(town);
        scripts.Run("n = CachedNeighbor.new(-9) log(n:getGUID(), n:getFullName())");
        scripts.Run("log(n:getPersonData(0), n:getPersonData(5), n:getPersonData(65534), n:getPersonData(65541))");
        scripts.Run("log(n:setPersonData(5, 70000)) n:setPersonData(65534, -1)");
        scripts.Run("log(n:getOutfitProperty(1, 2), n:getOutfitProperty(65537, 7), n:getOutfitProperty(2, 65537))");
        scripts.Run("log(n:getName()) log(n:getSurname()) log(n:getBio())");
        catalog.has[0] = catalog.has[1] = catalog.has[2] = false;
        scripts.Run("log(n:getName()) log(n:getSurname()) log(n:getBio())");
        scripts.Run("show(describe(n)) shutdown(n)");
        scripts.Run("CachedNeighbor.new(10)"); // there is none
    });
    Compare(world, "changing texts", [&](World &) {
        Town town(ctx);
        Neighbor &neighbor = town.AddNeighbor(9, 0x1009);
        neighbor.character.definition.fields = {{0x28, 1}, {0x29, 0x4321}, {0x2a, 2}};
        ScriptRunner scripts(town);
        scripts.Run("n = CachedNeighbor.new(9)");
        for (const bool isUsers : {true, false}) {
            for (int refused = 3; refused >= 0; --refused) { // 3: none of the texts
                neighbor.character.isUsers = isUsers;
                for (int i = 0; i < 3; ++i) neighbor.character.catalog.takes[i] = i != refused;
                scripts.Run("log(n:setName('a new name, longer than a small string'))");
                scripts.Run("log(n:setSurname('new surname'))");
                scripts.Run("log(n:setBio(''))");
            }
        }
    });
}

DIFF_TEST(SimulatorLua_Assert, 0x56c1d0)
{
    using AssertFn = void(__cdecl *)(cIGZLua5Thread *, bool, const char *, ...);
    World world(ctx);
    Compare(world, "assertions", [&](World &) {
        static nTSSimulatorLua::ScriptContext context;
        static AssertFn check;
        static std::string text;
        check = OfSide<AssertFn>(0x56c1d0, &nTSSimulatorLua::LuaAssert);
        context.errorCode = 0;
        const auto setText = [](const char *start, unsigned length = 0) { // `length` characters in front of it
            const difftest::NotCounted quiet;
            text = std::string(length, 'x') + start;
        };
        Interpreter lua;
        lua.main->SetUserData(&context);
        lua.main->Register([](lua_State *state) -> int {
            cIGZLua5Thread *const thread = nGZLua5::ThreadOf(state);
            check(thread, thread->ToBoolean(1), text.c_str(), thread->ToInteger(2), "a text");
            Log("goes on");
            return 0;
        }, "check");
        for (const char *format : {"nothing in it", "number %d, %s"}) {
            setText(format);
            lua.Run("check(true, 5)");
            Log("code %x", context.errorCode);
            lua.Run("check(false, -5)");
            Log("code %x", context.errorCode);
            context.errorCode = 0;
        }
        // Up to the longest message that fits (narrowed: the top of the file).
        lua.lua5->SetErrorHandler([](cIGZLua5Thread *, int32_t, const char *message) {
            const size_t length = std::strlen(message);
            Log("error of %u characters, the last: %s", unsigned(length), message + length - 4);
        }, false);
        for (const unsigned length : {0x100u, 0x7fdu, 0x7feu}) {
            setText("%d", length);
            lua.main->SetTop(0);
            Log("%d", lua.main->DoString("check(false, 5)"));
        }
        setText("");
    });
}

// The base class's constructor, as the original's constructor functions of the other classes call it.
DIFF_TEST(TSLuaWrapper_Construct, 0xb65840)
{
    using ConstructFn = nTSLua::cTSLuaWrapper *(__fastcall *)(void *, void *);
    World world(ctx);
    Compare(world, "wrapper", [&](World &) {
        uint32_t words[4] = {0x11111111, 0x22222222, 0x33333333, 0x44444444};
        void *const answer = OfSide<ConstructFn>(0xb65840, &cTSLuaObjectSlotAdapters::Construct)(words, nullptr);
        Log("answers it %d", answer == words);
        LogWords(words, 8, {0xe88584});
        Log("then %x %x", words[2], words[3]);
    });
}

} // namespace
