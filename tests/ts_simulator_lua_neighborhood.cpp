// Differential tests for the neighbourhood, its lots and what is around them as a simulator script can hold them
// (src/ts/SimulatorLuaNeighborhood.cpp). How the two sides run and what the fakes answer: ts_simulator_lua_town.h. A function is called as
// a script calls it, by the name the library gives it.
//
// Narrowings: what is not compared, or not run (each is also in the rows' notes, db/status/cTSSimulatorLuaCommands.jsonl):
// - 0x56b210 (isApartmentResident), 0x574c50 (is it an apartment's door): not run without a current lot (0x56b264, 0x574c78 read through
//   null; DEVIATION(ub-fix)): only ours is, by NoCurrentLot;
// - 0x569ba0 (getWitchLotType): which of the two texts are looked up is not compared: ours stops at the first that fits (0x569d48 looks
//   the second up before the first is compared at 0x569d85).
//
// Functions under test (0x56e280 gives the methods their names in Lua):
// - cTSLuaLightingManager: the deleting destructor 0x55e440, new 0x55fdd0, Init 0x56a700, SetPlacementRoomLightPercent 0x571a30
// - cTSLuaNeighborhood: the deleting destructor 0x55e5f0, new 0x55ff80, GetApartmentBaseLot 0x561400,
//   GetApartmentLinkedControlRooms 0x5632e0, GetApartmentLinkedFamilies 0x5633c0, GetApartmentLinkedLots 0x5634a0, GetLotIds 0x5638e0,
//   GetLotIdsInAllNeighborhoods 0x563ae0, GetLotName 0x563c60, GetLotOwner 0x563cd0, GetLotType 0x563ed0, GetLotValue 0x563f50,
//   GetNeighborsApartment 0x564820, GetNeighborhoodIdFromLotId 0x564dd0, GetRoommateId 0x567640, GetWitchLotType 0x569ba0, Init 0x56a8f0,
//   IsApartmentDoor 0x56b1d0, IsApartmentResident 0x56b210, IsHobbyFlagSet 0x56b4f0, IsNeighborsApartment 0x56b7d0, IsRoommate 0x56bbb0,
//   IsValidLot 0x56bca0, SmoothedLotClass 0x56c250, SetMaxApartments 0x5703c0, SetApartmentMaxRent 0x570430, SetApartmentMinRent 0x5704a0,
//   SetApartmentControlRoom 0x570510, MarkLotClass 0x5709b0, SetLotOwner 0x570bf0, SetRoommateId 0x571b10, Shutdown 0x572970,
//   UpdateLotClass 0x573720, IsDoorOfApartment 0x574c50, IsApartmentOf 0x574cf0
// - cTSLuaNeighborhoodManager: the deleting destructor 0x55e670, new 0x560000, GetCurrentNeighborhoodType 0x561ee0,
//   GetLotIdsByNeighborhood 0x5639a0, GetLotIdsInAllNeighborhoods 0x563ba0, GetNeighborhoodIdFromLotId 0x564e50,
//   GetNeighborhoodIds 0x564ee0, GetNeighborhoodType 0x565070, CountNeighborhoodsOfType 0x565650, GetSeasonOfQuadrant 0x567890,
//   Init 0x56a960, IsValidNeighborhood 0x56bce0, Shutdown 0x5729d0
// - cTSLuaObjectDefinition: the deleting destructor 0x55e7b0, new 0x5601a0, GetField 0x562920, Init 0x56af10, PushDescription 0x573510
// - what they share: LookupObjectBconValue (copy) 0x561880
#include "ts_simulator_lua_town.h"

#include "game_allocator.h"

#include "ts/cTSString.h"

namespace {

using namespace luatown;

DIFF_TEST(SimulatorLua_ObjectDefinition, 0x56af10)
{
    World world(ctx);
    Compare(world, "object definition", [&](World &) {
        Town town(ctx);
        Selector &selector = town.AddDefinition(0x80000123); // (-2147483357 to a script)
        selector.definition.fields = {{0, 5}, {1, -7}, {3, 0x7fffffff}, {0x29, 9}, {0x6b, 1234}, {0x6c, 99}};
        ScriptRunner scripts(town);
        scripts.Run("d = ObjectDefinition.new(-2147483357) log(d:getField(0), d:getField(1), d:get32BitField(3), d:getField(108))");
        scripts.Run("d:getField(2)");
        scripts.Run("d:get32BitField(-1)");
        scripts.Run("show(describe(d)) shutdown(d)");
        scripts.Run("ObjectDefinition.new(1)"); // there is none
    });
}

DIFF_TEST(SimulatorLua_LightingManager, 0x56a700)
{
    World world(ctx);
    Compare(world, "lighting", [&](World &) {
        Town town(ctx);
        ScriptRunner scripts(town);
        scripts.Run("l = LightingManager.new() log(l:setPlacementRoomLightPercent(50, 75), l:setPlacementRoomLightPercent(65534, 65636))");
        scripts.Run("l:setPlacementRoomLightPercent(3, -1)");
        scripts.Run("log(describe(l)) shutdown(l)");
    });
}

DIFF_TEST(SimulatorLua_NeighborhoodManager, 0x56a960)
{
    World world(ctx);
    const difftest_alloc::GameAllocatorFixture lists; // where a list of neighbourhoods is
    Compare(world, "neighborhoods", [&](World &) {
        Town town(ctx);
        Info &main = town.AddInfo(1, 1, 0xa1);
        town.AddInfo(-2, 2, 0xa2);
        town.AddInfo(40, 7, 0xa3);
        town.AddInfo(41, 8, 0xa4, "N002"); // of a type without a name
        for (uint32_t kind = 3; kind < 7; ++kind) town.AddInfo(int32_t(50 + kind), kind, 0xb0 + kind, "N003");
        Hood &mainHood = town.AddHood(&main);
        Hood &other = town.AddHood(&town.AddInfo(60, 1, 0xa5, "N004"));
        Hood &nameless = town.AddHood(nullptr);
        town.AddHood(&town.AddInfo(61, 1, 0xa6, "N004")); // without lots
        for (const int32_t lot : {10, -11, 12}) town.AddLot(mainHood, lot);
        town.AddLot(other, 20);
        town.AddLot(nameless, 30);
        ScriptRunner scripts(town);
        scripts.Run("m = NeighborhoodManager.new() log(m:getCurrentNeighborhoodType(), m:getNumNeighborhoodsOfType('downtown'))");
        scripts.Run("show(m:getNeighborhoodIds())");
        for (Info *const info : {&main, &town.AddInfo(70, 9, 0xa7, "N005")}) {
            town.currentInfo = info;
            scripts.Run("log(m:getCurrentNeighborhoodType())");
            scripts.Run("show(m:getNeighborhoodIds())");
            scripts.Run("log(m:getNumNeighborhoodsOfType('primary'), m:getNumNeighborhoodsOfType('tropics', 12.9), m:getNumNeighborhoodsOfType('elsewhere', 3))");
            scripts.Run("log(m:getNumNeighborhoodsOfType('university', '4'), m:getNumNeighborhoodsOfType('', -2), m:getNumNeighborhoodsOfType('asia', nil))");
        }
        scripts.Run("for i, number in {1, -2, 53, 54, 55, 56, 40, 41, 99} do log(m:getNeighborhoodType(number)) end");
        scripts.Run("log(m:isValidNeighborhood(1), m:isValidNeighborhood(-2), m:isValidNeighborhood(60), m:isValidNeighborhood(99))");
        scripts.Run("show(m:getLotIdsByNeighborhood(1)) show(m:getLotIdsByNeighborhood(60)) show(m:getLotIdsByNeighborhood(61))");
        scripts.Run("m:getLotIdsByNeighborhood(99)");
        scripts.Run("m:getLotIdsByNeighborhood(-2)");
        scripts.Run("show(m:getLotIdsInAllNeighborhoods())");
        scripts.Run("log(m:getNeighborhoodIdFromLotId(10), m:getNeighborhoodIdFromLotId(-11), m:getNeighborhoodIdFromLotId(20))");
        scripts.Run("m:getNeighborhoodIdFromLotId(99)");
        scripts.Run("m:getNeighborhoodIdFromLotId(30)");
        scripts.Run("log(m:getSeasonOfQuadrant(1, 0), m:getSeasonOfQuadrant(-2, 3), m:getSeasonOfQuadrant(99, 1))");
        scripts.Run("log(describe(m)) shutdown(m)");
    });
}

DIFF_TEST(SimulatorLua_Neighborhood, 0x56a8f0)
{
    World world(ctx);
    Compare(world, "lots", [&](World &) {
        Town town(ctx);
        Hood &hood = town.AddHood(&town.AddInfo(-1, 1, 0xa1));
        Hood &other = town.AddHood(&town.AddInfo(60, 1, 0xa2));
        Hood &nameless = town.AddHood(nullptr);
        Lot &lot = town.AddLot(hood, 10, 0x80000002);
        Lot &second = town.AddLot(hood, -11, 5);
        town.AddLot(other, 20);
        town.AddLot(nameless, 30);
        lot.owner = -4;
        lot.base.name.mString = "a lot with a name longer than a small string";
        lot.base.extraFlags = 0x80000005;
        lot.base.type = 3;
        second.owner = -1; // which has no value
        lot.connections = {{101, 0x7001, 3, -5}, {102, -0x7002, 4, 6}, {103, 0x7003, -5, 7}};
        ScriptRunner scripts(town);
        scripts.Run("h = Neighborhood.new() log(h:getLotType(10), h:getLotOwner(10), h:getLotName(10), h:getAptBaseLot(-11))");
        scripts.Run("log(h:isValidLot(10), h:isValidLot(20), h:isValidLot(99))");
        scripts.Run("log(h:setLotOwner(10, -3))");
        for (const int16_t current : {int16_t(10), int16_t(-11), int16_t(1)}) {
            town.simulatedLot = current;
            scripts.Run("log(h:getLotValue(10), h:getLotValue(20))");
            scripts.Run("log(h:getLotValue(-11))");
        }
        scripts.Run("h:getLotValue(99)");
        scripts.Run("show(h:getLotIds()) show(h:getLotIdsInAllNeighborhoods())");
        scripts.Run("log(h:getNeighborhoodIdFromLotId(-11), h:getNeighborhoodIdFromLotId(20))");
        scripts.Run("h:getNeighborhoodIdFromLotId(99)");
        scripts.Run("h:getNeighborhoodIdFromLotId(30)");
        scripts.Run("for i, hobby in {1, 2, 3, 4, 31, 32, 33, 0} do log(h:isHobbyFlagSet(10, hobby)) end log(h:isHobbyFlagSet(-11, 1))");
        scripts.Run("show(h:getApartmentLinkedFamilies(10)) show(h:getApartmentLinkedLots(10)) show(h:getApartmentLinkedControlRooms(10)) show(h:getRoommateId(10))");
        scripts.Run("show(h:getApartmentLinkedFamilies(20))");
        scripts.Run("log(h:setAptControlRoom(10, 1, 70000), h:setAptControlRoom(10, 65535, -2), h:setRoommateId(10, 1, 70000), h:setRoommateId(10, 65535, -2))");
        scripts.Run("log(h:setAptMaxRent(10, 5000), h:setAptMinRent(10, 200), h:setMaxApartments(10, 258))");
        for (const char *call : {"getLotType(99)", "getLotOwner(99)", "setLotOwner(99, 1)", "getLotName(99)", "isHobbyFlagSet(99, 1)", "getApartmentLinkedFamilies(99)",
                                 "getApartmentLinkedLots(99)", "getApartmentLinkedControlRooms(99)", "getRoommateId(99)", "setAptControlRoom(99, 1, 1)",
                                 "setRoommateId(99, 1, 1)", "getAptBaseLot(99)", "setAptMaxRent(99, 1)", "setAptMinRent(99, 1)", "setMaxApartments(99, 1)",
                                 "updateLotClass(99)"})
            scripts.Run((std::string("h:") + call).c_str());
        scripts.Run("log(describe(h)) shutdown(h)");
    });
}

DIFF_TEST(SimulatorLua_WitchLot, 0x569ba0)
{
    World world(ctx);
    tsfake::ManagerFixture texts(ctx);
    texts.Reset(tsfake::Mode::Present);
    tsfake::gRecording = false;
    tsfake::gAnswerer = [](const tsfake::Ask &ask, std::string &text) {
        if (ask.group != 0x7f3a262a || ask.type != 0x2026960b) return false;
        text = ask.instance == 0xdf0010 ? "The Good, 100%%" : ask.instance == 0xdf0011 ? "The Bad" : "another text";
        return true;
    };
    cTSString().Construct(1, 2, 0x7f3a262a, 0x2026960b); // makes our loader's texts, which live on
    Compare(world, "witches", [&](World &) {
        Town town(ctx);
        Hood &hood = town.AddHood(nullptr);
        Lot &lot = town.AddLot(hood, 10, 10);
        Lot elsewhere;
        elsewhere.number = 99;
        town.currentLot = &lot;
        ScriptRunner scripts(town);
        scripts.Run("h = Neighborhood.new()");
        for (const uint32_t type : {10u, 9u, 11u}) {
            lot.type = type;
            for (const char *name : {"The Good, 100%", "The Good, 100%%", "the good, 100%", "The Bad", "The Bads", "THE BAD", ""}) {
                {
                    const difftest::NotCounted quiet;
                    lot.base.name.mString = name;
                }
                scripts.Run("log(h:getWitchLotType())");
            }
        }
        town.currentLot = &elsewhere;
        scripts.Run("h:getWitchLotType()");
        const difftest::NotCounted quiet;
        lot.base.name.mString.clear();
    });
}

DIFF_TEST(SimulatorLua_LotClass, 0x573720)
{
    World world(ctx);
    // Of the constants: 0 * 3 is where the middle class begins, 1 * 4 the high one; 6 is a percentage, 0xc how near another lot counts.
    const std::vector<int16_t> kTunings[] = {{},
                                             {10, 20, 0, 2, 3, 0, 100, 0, 0, 0, 0, 0, 50},
                                             {10, 20, 0, 2, 3, 0, 99, 0, 0, 0, 0, 0, 50},
                                             {-1, 20, 0, 1, 3, 0, 350, 0, 0, 0, 0, 0, 25},
                                             {10, -20, 0, 2, 3, 0, -200, 0, 0, 0, 0, 0, 30000},
                                             {10, 20, 0, 2},
                                             {30, 50, 0}};
    Compare(world, "class of a lot", [&](World &) {
        for (const std::vector<int16_t> &tuning : kTunings) {
            for (const uint32_t lotClass : {0u, 19u, 20u, 40u, 59u, 60u, 400u, 0x80000000u}) {
                Town town(ctx);
                Hood &hood = town.AddHood(nullptr);
                Lot &lot = town.AddLot(hood, 10);
                lot.x = 7;
                lot.y = -3;
                lot.base.lotClass = lotClass;
                const int32_t places[][2] = {{12, 2}, {11, 0}, {7, 2}, {-90, 50}, {7, 4}};
                for (int i = 0; i < 5; ++i) {
                    Lot &other = town.AddLot(hood, 11 + i);
                    other.x = places[i][0];
                    other.y = places[i][1];
                    other.base.lotClass = 100 + 7 * i;
                }
                for (const Lot *each : hood.lots) town.neighborhoodLots.push_back(uint32_t(each->number));
                if (lotClass == 59) town.neighborhoodLots.clear();
                if (!tuning.empty()) {
                    Selector &selector = town.AddDefinition(0xcca243b);
                    selector.behavior.resource = 0x101b;
                    selector.behavior.constants.values = tuning;
                }
                ScriptRunner scripts(town);
                scripts.Run("h = Neighborhood.new() log(h:updateLotClass(10))");
            }
        }
    });
}

DIFF_TEST(SimulatorLua_Apartments, 0x56b7d0)
{
    World world(ctx);
    Compare(world, "apartments", [&](World &) {
        Town town(ctx);
        Hood &hood = town.AddHood(nullptr);
        Lot &lot = town.AddLot(hood, 10);
        town.currentLot = &lot;

        // Doors, by who lives behind them.
        const auto addDoor = [&](int16_t id, int16_t family, int16_t neighbor, unsigned words = 0x11) -> Object & {
            Object &door = town.AddObject(id, 0x1a);
            door.selector.definition.fields[0x4b] = 0xcc;
            door.ownerWords.assign(words, 77);
            if (words > 0xd) door.ownerWords[0xd] = family;
            if (words > 0xf) door.ownerWords[0xf] = neighbor;
            return door;
        };
        addDoor(40, 200, 0).flags = 0x10000; // passed over
        addDoor(41, 200, 0).flags = 0x20000;
        addDoor(42, 200, 0).selector.definition.fields[0x4b] = 0xcd; // another door
        addDoor(43, 200, 0).selector.hasDefinition = false;
        town.AddObject(44, 0x1b).selector.definition.fields[0x4b] = 0xcc; // of another type
        addDoor(39, 200, 0);
        addDoor(45, 201, 0);
        addDoor(46, 32000, 5);       // townies'
        addDoor(47, 32000, 6);
        addDoor(48, 202, 8);         // with a roommate
        addDoor(49, 203, 0, 0x10);   // no word past the neighbour's
        addDoor(50, 204, 0, 0xf);
        addDoor(-51, 205, 0);
        addDoor(52, 31999, 0);
        addDoor(53, 32000, 15);      // no roommate lives with a townie
        addDoor(54, 201, 0);         // another of theirs: the first counts

        struct Tenant {
            int16_t id, family;
            bool isHere;     // on the lot, where the family the neighbourhood knows does not count
            int16_t flags;
            int16_t type;
        };
        const Tenant tenants[] = {{1, 200, false, 0, 0},      {2, 201, true, 0, 0},   {5, 32000, false, 0, 0},     {6, 32000, true, 0x800, 8},
                                  {7, 32000, false, 0, 0},    {8, 299, true, 0x800, 0}, {9, 299, true, 0x7ff, 0},  {10, 299, false, 0x800, 0},
                                  {11, 203, false, 0, 0},     {12, 204, false, 0, 0}, {13, 205, false, 0, 0},      {14, 31999, true, 0, 8},
                                  {5 + 100, 32000, true, 0, 1}, {15, 299, true, 0x800, 0}, {4, 299, true, 0x800, 1}};
        for (const Tenant &tenant : tenants) {
            Neighbor &neighbor = town.AddNeighbor(tenant.id, 0x1000u + uint32_t(tenant.id));
            neighbor.attributes[0x3d] = tenant.isHere ? int16_t(201) : tenant.family;
            neighbor.attributes[0x54] = 0x800;
            if (!tenant.isHere) continue;
            Person &person = town.AddPerson(int16_t(60 + tenant.id), neighbor.guid);
            person.row = tenant.id == 105 ? 5 : tenant.id;
            person.data = {{0x20, tenant.type}, {0x3d, tenant.family}, {0x54, tenant.flags}};
        }
        ScriptRunner scripts(town);
        scripts.Run("h = Neighborhood.new()");
        for (const uint32_t type : {8u, 9u, 0u, 10u}) {
            lot.base.type = type;
            scripts.Run("for id = 38, 54 do log(id, h:isApartmentDoor(id)) end log(h:isApartmentDoor(-51))");
            scripts.Run("for id = 60, 75 do log(id, h:isApartmentResident(id), h:isRoommate(id)) end log(h:isApartmentResident(165))");
            scripts.Run("log(h:isRoommate(39), h:isApartmentResident(39))");
            scripts.Run("for id = 1, 15 do log(id, h:getNIDsApartment(id)) end log(h:getNIDsApartment(105))");
            for (const int door : {39, 40, 44, 45, 46, 47, 48, -51, 52, 53})
                scripts.Run(("for id = 1, 15 do log(id, h:isNeighborsApartment(id, " + std::to_string(door) + ")) end log(h:isNeighborsApartment(105, " + std::to_string(door) + "))").c_str());
        }
        lot.base.type = 8;
        scripts.Run("h:isNeighborsApartment(11, 49)"); // too few words
        scripts.Run("h:isNeighborsApartment(12, 50)");
        scripts.Run("log(h:isNeighborsApartment(99, 49))"); // but no such neighbour
    });
}

// Ours alone: without a current lot nothing is an apartment (the original reads through null).
DIFF_TEST(SimulatorLua_NoCurrentLot, 0x56b210)
{
    World world(ctx);
    world.Begin(Side::Ours);
    {
        Town town(ctx);
        town.AddHood(nullptr);
        town.AddPerson(21, 0x1021).data[0x20] = 8;
        ScriptRunner scripts(town);
        scripts.Run("h = Neighborhood.new() log(h:isApartmentResident(21), h:isApartmentDoor(21))");
    }
    ++ctx.cases;
    if (std::find(gLog.begin(), gLog.end(), "log [false, false]") == gLog.end()) ctx.Fail("an apartment without a lot");
}

} // namespace
