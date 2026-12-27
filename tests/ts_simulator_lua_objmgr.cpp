// Differential tests for the object manager of the simulator scripts (src/ts/SimulatorLuaObjectManager.cpp) and what it shares with the
// scripts' other functions (src/ts/SimulatorLuaObjects.cpp). How the two sides run and what the fakes answer: ts_simulator_lua_objects.h.
//
// Narrowings: what is not compared, or not run (each is also in the rows' notes, db/status/cTSSimulatorLuaCommands.jsonl):
// - 0x565ec0 (getObjectIds): not run with a query below 0: 0x565fbd looks it up before the start of the table of queries. Ours finds
//   all objects (DEVIATION(ub-fix)), which ObjectManager_OursOnly checks;
// - 0x560620 (its half for the parts of an object): not run with a part that has no object (0x56072e reads through null; the same): ours
//   leaves the part out;
// - 0x563580 (getLoadBearingRoom): not run for an object that is gone (0x5635bc reads through null): ours raises the error of the other
//   functions (DEVIATION(ub-fix)), by ObjectManager_OursOnly. Its 0x563590 asks how many arguments there are and does not look at the
//   answer: how often it sets the interpreter's precision is not compared;
// - 0x56fd50 (removeObjectInstance): how often it sets the interpreter's precision: its 0x56fd5d asks for that count too.
//
// Functions under test (0x56e280 gives the methods their names in Lua): the deleting destructor 0x55e820, new 0x560220,
// GetObjectIdFromGuid 0x565dc0, GetPersonIdFromGuid 0x566c20, GetGuidOfObject 0x565cc0, GetObjectIds 0x565ec0 with its two halves
// 0x560810 and 0x560620, GetNeighborIds 0x564ab0, GetPersonIds 0x566d30, IsObject 0x573a40, IsNeighbor 0x5739e0, GetDistance 0x5625a0,
// GetDirection 0x5623f0, IsWallBetween 0x569700, GetDefinitionGuids 0x565be0, IsDefinition 0x56bd60, Create 0x5603b0, Remove 0x56fd50,
// GetRelatedNeighborIds 0x5651c0, GetLoadBearingRoom 0x563580; and the set of rooms the original's callers use: 0x55dbc0, 0x55df20.
#include "ts_simulator_lua_objects.h"

namespace {

using namespace lualot;

DIFF_TEST(SimulatorLua_ObjectManager, 0x560220)
{
    World world(ctx);
    Compare(world, "instance", [&](World &w) {
        Lot lot(w);
        ScriptRunner scripts(lot);
        scripts.Run("log(describe(m))");
        scripts.Run("log(ObjectManager.kQuery_ByAccessibleRooms, ObjectManager.kSpeciesFlag_Cat) ObjectManager.new() ObjectManager.new(5)");
    });
}

DIFF_TEST(SimulatorLua_ObjectManager_Guids, 0x565dc0)
{
    World world(ctx);
    Compare(world, "guids", [&](World &w) {
        Lot lot(w);
        Object &plain = lot.AddObject(20);
        Object &going = lot.AddObject(21);
        Object &gone = lot.AddObject(22);
        Object &goingPerson = *lot.AddPerson(23).object;
        Object &person = *lot.AddPerson(-24).object;
        going.flags = 0x10000;
        gone.flags = 0x20000;
        goingPerson.flags = 0x20001;
        plain.flags = person.flags = 0xfffcffff;
        Selector &chair = lot.AddSelector(0x80000101), &character = lot.AddSelector(0x102), &nobody = lot.AddSelector(0x103);
        chair.master = &character;
        lot.AddSelectorGap();
        plain.selector = &chair;
        person.selector = &character;
        chair.objects = {nullptr, &going, &gone, &plain, &person};
        character.objects = {&plain, nullptr, &goingPerson, &person, &plain};
        nobody.objects = {&gone};
        ScriptRunner scripts(lot);
        scripts.Run("log(m:getObjectIdFromGUID(-2147483391), m:getObjectIdFromGUID(258), m:getObjectIdFromGUID(259))");
        scripts.Run("log(m:getPersonIdFromGUID(-2147483391), m:getPersonIdFromGUID(258), m:getPersonIdFromGUID(259))");
        scripts.Run("m:getObjectIdFromGUID(1)"); // no definition
        scripts.Run("m:getPersonIdFromGUID(1)");
        scripts.Run("log(m:getObjectGUIDFromObjectId(20), m:getObjectGUIDFromObjectId(-24))");
        scripts.Run("m:getObjectGUIDFromObjectId(24)");
        scripts.Run("log(m:verifyObjectId(20), m:verifyObjectId(21), m:verifyObjectId(22), m:verifyObjectId(-24), m:verifyObjectId(99))");
        scripts.Run("log(m:isValidObjectGUID(258), m:isValidObjectGUID(260))");
        scripts.Run("show(m:getObjectDefinitionGUIDs())");
        scripts.Run("log(m:createNewObject(258), m:createNewObject(-2147483391), m:createNewObject(5))");
        scripts.RunAnyPrecision("log(m:removeObjectInstance(20)) m:removeObjectInstance(-1)");
    });
    Compare(world, "a long id", [&](World &w) {
        Lot lot(w);
        Object &object = lot.AddObject(-1);
        Selector &selector = lot.AddSelector(0x1fff0);
        selector.objects = {&object};
        ScriptRunner scripts(lot);
        scripts.Run("log(m:getObjectIdFromGUID(131056), m:createNewObject(131056))");
    });
}

// The objects the queries choose from.
struct Room {
    explicit Room(Lot &lot)
    {
        plain = &lot.AddObject(20);
        away = &lot.AddObject(21);
        hidden = &lot.AddObject(22);
        going = &lot.AddObject(23);
        gone = &lot.AddObject(24);
        door = &lot.AddObject(-25);
        person = lot.AddPerson(26).object;
        away->data[0x38] = 1;
        hidden->data[0x38] = 4;
        plain->data[0x38] = 0x7a;
        going->flags = 0x10000;
        gone->flags = 0x20000;
        plain->room = plain->data[0x1d] = 3;
        away->room = away->data[0x1d] = 3;
        person->room = person->data[0x1d] = 7;
        door->room = door->data[0x1d] = -2;
        door->rooms = {{3, 0xfffa}};
        plain->data[5] = -9;
        door->data[5] = -9;
    }
    Object *plain, *away, *hidden, *going, *gone, *door, *person;
};

DIFF_TEST(SimulatorLua_ObjectManager_Queries, 0x565ec0)
{
    World world(ctx);
    Compare(world, "all", [&](World &w) {
        Lot lot(w);
        Room room(lot);
        ScriptRunner scripts(lot);
        scripts.Run("show(m:getObjectIds())");
        scripts.Run("show(m:getObjectIds(0)) show(m:getObjectIds(0, true)) show(m:getObjectIds(true)) show(m:getObjectIds(0, false))");
        scripts.Run("show(m:getObjectIds('0')) show(m:getObjectIds(nil, true)) show(m:getObjectIds(0, 'x', true)) show(m:getObjectIds(0, true, 5))");
        scripts.Run("m:getObjectIds(5)");
        scripts.Run("m:getObjectIds(5.9, true)");
        scripts.Run("show(m:getObjectIds(0.9, 1, 2, 3, 4, 5, true))");
    });
    Compare(world, "by guid", [&](World &w) {
        Lot lot(w);
        Room room(lot);
        lot.AddSelector(0x101).objects = {nullptr, room.person, room.away, room.going, room.gone, room.plain};
        ScriptRunner scripts(lot);
        scripts.Run("show(m:getObjectIds(1, 257)) show(m:getObjectIds(1, 257, true)) show(m:getObjectIds(1, 257, 5, true))");
        scripts.Run("show(m:getObjectIds(1, 999))");
        scripts.Run("m:getObjectIds(1)");
        scripts.Run("m:getObjectIds(1, true)");
    });
    Compare(world, "by data", [&](World &w) {
        Lot lot(w);
        Room room(lot);
        ScriptRunner scripts(lot);
        scripts.Run("show(m:getObjectIds(3, 5, -9)) show(m:getObjectIds(3, 5, 65527)) show(m:getObjectIds(3, 65541, -9))");
        // A door is in the rooms on both its sides too.
        scripts.Run("show(m:getObjectIds(3, 29, 3)) show(m:getObjectIds(3, 29, 3, true)) show(m:getObjectIds(3, 29, -6)) show(m:getObjectIds(3, 29, -2))");
        scripts.Run("show(m:getObjectIds(3, 29, 65539)) show(m:getObjectIds(3, 5, 3)) show(m:getObjectIds(3, 29, 65530))");
        scripts.Run("show(m:getObjectIds(3, 113, -79)) show(m:getObjectIds(3, -1, -79))");
        scripts.Run("m:getObjectIds(3, 114, 0)");
        scripts.Run("m:getObjectIds(3, 5)");
        scripts.Run("m:getObjectIds(3, true)");
    });
    Compare(world, "by rooms", [&](World &w) {
        Lot lot(w);
        Room room(lot);
        lot.AddNeighbor(5, 26);
        lot.AddNeighbor(-6, 99); // not on the lot
        room.person->person->rooms = {3, -2, 9};
        ScriptRunner scripts(lot);
        scripts.Run("show(m:getObjectIds(4, 5)) show(m:getObjectIds(4, 5, true)) show(m:getObjectIds(4, -6))");
        scripts.Run("m:getObjectIds(4, 7)"); // no such neighbour
        scripts.Run("m:getObjectIds(4)");
        room.person->isThere = false;
        scripts.Run("show(m:getObjectIds(4, 5))");
        room.person->isThere = true;
        room.person->room = -8;
        room.person->person->rooms = {};
        scripts.Run("show(m:getObjectIds(4, 5))");
    });
    Compare(world, "nothing there", [&](World &w) {
        Lot lot(w);
        ScriptRunner scripts(lot);
        scripts.Run("show(m:getObjectIds()) show(m:getPersonIds()) show(m:getNeighborIds()) show(m:getObjectDefinitionGUIDs())");
    });
}

DIFF_TEST(SimulatorLua_ObjectManager_Parts, 0x560620)
{
    World world(ctx);
    Compare(world, "parts", [&](World &w) {
        Part parts[5];
        Lot lot(w);
        Room room(lot);
        Object *const objects[] = {room.plain, room.away, room.going, room.hidden, room.door};
        for (int i = 0; i < 5; ++i) {
            parts[i].lead = &parts[0];
            parts[i].next = i < 4 ? &parts[i + 1] : nullptr;
            parts[i].object = objects[i];
            objects[i]->part = &parts[i];
        }
        {
            ScriptRunner scripts(lot);
            scripts.Run("show(m:getObjectIds(2, 20)) show(m:getObjectIds(2, 20, true)) show(m:getObjectIds(2, -25)) show(m:getObjectIds(2, 23, 6, true))");
            scripts.Run("m:getObjectIds(2, 26)"); // an object of one tile
            scripts.Run("m:getObjectIds(2, 99)");
            scripts.Run("m:getObjectIds(2)");
            parts[0].lead = nullptr;
            scripts.Run("show(m:getObjectIds(2, 20))");
        }
        for (const Part &part : parts) part.LogCount("part");
    });
}

DIFF_TEST(SimulatorLua_ObjectManager_People, 0x566d30)
{
    World world(ctx);
    Compare(world, "people", [&](World &w) {
        Lot lot(w);
        const int16_t species[] = {0, 1, 2, 3, 32, -1};
        int16_t id = 30;
        for (const int16_t kind : species) lot.AddPerson(id++).data[0xba] = kind;
        lot.AddPerson(40).object->data[0x38] = 5;
        lot.AddPerson(41).object->flags = 0x20000;
        lot.AddPerson(-42).data[0xba] = 1;
        ScriptRunner scripts(lot);
        scripts.Run("show(m:getPersonIds()) show(m:getPersonIds(true)) show(m:getPersonIds(false, 0))");
        scripts.Run("show(m:getPersonIds(false, 1)) show(m:getPersonIds(false, 6)) show(m:getPersonIds(false, 8)) show(m:getPersonIds(true, 2147483648))");
        scripts.Run("show(m:getPersonIds(1)) show(m:getPersonIds(1, 2)) show(m:getPersonIds(false, '2')) show(m:getPersonIds(true, 4294967298))");
    });
    Compare(world, "neighbors", [&](World &w) {
        Lot lot(w);
        lot.neighborIds = {5, 0xffff0001, 9, 7};
        lot.AddNeighbor(5);
        lot.AddNeighbor(9).relationships.reset();
        Neighbor &fond = lot.AddNeighbor(-7);
        fond.relationships->rows = {{0xffff0001, {1}}, {5, {}}, {7, {0, 0}}, {8, {4}}};
        ScriptRunner scripts(lot);
        scripts.Run("show(m:getNeighborIds()) show(m:getNeighborIds(3)) show(m:getNeighborIds('3')) show(m:getNeighborIds(4294967295)) show(m:getNeighborIds(true))");
        scripts.Run("log(m:verifyNeighborId(5), m:verifyNeighborId(6), m:verifyNeighborId(-7))");
        scripts.Run("show(m:getNeighborsWithRelationship(-7)) show(m:getNeighborsWithRelationship(5)) show(m:getNeighborsWithRelationship(6))");
        scripts.Run("m:getNeighborsWithRelationship(9)"); // without a table
        lot.hasNeighbors = false;
        scripts.Run("show(m:getNeighborIds()) show(m:getNeighborsWithRelationship(5)) log(m:verifyNeighborId(5))");
    });
}

DIFF_TEST(SimulatorLua_ObjectManager_Places, 0x5623f0)
{
    World world(ctx);
    Compare(world, "directions", [&](World &w) {
        Lot lot(w);
        lot.AddObject(1);
        Object &from = lot.AddObject(-2), &to = lot.AddObject(3);
        from.position[0] = 10 * 65536 + 123;
        from.position[1] = 20 * 65536 - 77;
        ScriptRunner scripts(lot);
        // Around, with steps either side of an eighth of a turn's edges (tan 22.5 degrees = 0.41421).
        const int32_t steps[] = {0, 41000, 41400, 41440, 42000, 99000, 100000};
        for (const int32_t x : steps)
            for (const int32_t y : steps)
                for (const int sign : {0, 1, 2, 3}) {
                    to.position[0] = from.position[0] + (sign & 1 ? -y : y);
                    to.position[1] = from.position[1] + (sign & 2 ? -x : x);
                    scripts.Run("log(m:getDirectionToObject(-2, 3))");
                }
        for (const char *script : {"m:getDirectionToObject(4, 3)", "m:getDirectionToObject(3, 4)", "m:getDistanceBetweenObjects(4, 1)",
                                   "m:getDistanceBetweenObjects(1, 4)", "m:isWallBetweenObjects(5, 1)", "m:isWallBetweenObjects(1, 6)"})
            scripts.Run(script);
    });
    Compare(world, "distances and walls", [&](World &w) {
        float *const level = w.ctx.image.At<float>(0x1014404); // tuning the game reads from a file
        const float saved = *level;
        Lot lot(w);
        Object &first = lot.AddObject(1), &second = lot.AddObject(-2);
        first.position[0] = 5 * 65536;
        first.position[1] = 6 * 65536;
        second.position[0] = -7 * 65536;
        second.level = 3;
        lot.wallBetween = [](const float *a, const float *) { return a[0] == 6.0f; };
        ScriptRunner scripts(lot);
        for (const float height : {10.0f, 2.5f}) {
            *level = height;
            scripts.Run("log(m:getDistanceBetweenObjects(1, -2), m:getDistanceBetweenObjects(-2, 1))");
        }
        *level = saved;
        scripts.Run("log(m:isWallBetweenObjects(1, -2), m:isWallBetweenObjects(-2, 1))");
        // Slot 29 (FindAnyObject) sees objects flagged to-be-deleted (0x10000), unlike slot 30 (GetObjectById).
        Object &doomed = lot.AddObject(9);
        doomed.flags = 0x10000;
        scripts.Run("log(m:getDistanceBetweenObjects(9, 1))");
        lot.hasWalls = false;
        scripts.Run("log(m:isWallBetweenObjects(1, -2))");
        scripts.RunAnyPrecision("log(m:getLoadBearingRoom(1), m:getLoadBearingRoom(-2))");
    });
}

DIFF_TEST(SimulatorLua_ObjectManager_OursOnly, 0x565ec0)
{
    World world(ctx);
    ExpectOfOurs(world, "a negative query", {"log [1, 20]", "log [2, -25]", "log [3, 26]"}, [&](World &w) {
        Lot lot(w);
        Room room(lot);
        ScriptRunner scripts(lot);
        scripts.Run("show(m:getObjectIds(-1))");
    });
    ExpectOfOurs(world, "a part without an object", {"log [1, 20]", "log [2, -25]"}, [&](World &w) {
        Part parts[3];
        Lot lot(w);
        Room room(lot);
        parts[0].object = room.plain;
        parts[2].object = room.door;
        parts[0].next = &parts[1];
        parts[1].next = &parts[2];
        room.plain->part = &parts[0];
        ScriptRunner scripts(lot);
        scripts.Run("show(m:getObjectIds(2, 20))");
    });
    ExpectOfOurs(world, "the room of an object that is gone", {"code 9b"}, [&](World &w) {
        Lot lot(w);
        ScriptRunner scripts(lot);
        scripts.Run("m:getLoadBearingRoom(5)");
    });
}

DIFF_TEST(SimulatorLua_ReachableRoomSet, 0x55dbc0)
{
    World world(ctx);
    using ConstructFn = ReachableRoomSet *(__fastcall *)(void *, void *, const float *, const void *);
    using DestructFn = void(__fastcall *)(ReachableRoomSet *, void *);
    Compare(world, "a set of rooms", [&](World &) {
        for (const int count : {0, 1, 7, 200}) {
            alignas(ReachableRoomSet) unsigned char block[sizeof(ReachableRoomSet)] = {};
            const float loadFactor = 3.0f;
            const char allocator = 0;
            ReachableRoomSet *const rooms = OfSide<ConstructFn>(0x55dbc0, &ReachableRoomSetAdapters::Construct)(block, nullptr, &loadFactor, &allocator);
            Log("answers the block %d", static_cast<void *>(rooms) == block);
            Log("%u rooms, %u buckets, at most %g in each", unsigned(rooms->size()), unsigned(rooms->bucket_count()), rooms->max_load_factor());
            for (int i = 0; i < count; ++i) rooms->insert(i * 37 - 50);
            Log("%u rooms, %u buckets, %d %d", unsigned(rooms->size()), unsigned(rooms->bucket_count()), rooms->contains(-50), rooms->contains(-49));
            difftest::FreeRecorder blocks;
            OfSide<DestructFn>(0x55df20, &ReachableRoomSetAdapters::Destruct)(rooms, nullptr);
            blocks.Stop();
            Log("%u blocks freed", unsigned(blocks.Count()));
        }
    });
}

} // namespace
