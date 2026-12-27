// Differential tests for the data access functions of the simulator scripts (src/ts/SimulatorLuaDataAccess.cpp). How the two sides run and
// what the fakes answer: ts_simulator_lua_objects.h.
//
// Narrowings: what is not compared, or not run (each is also in the rows' notes, db/status/cTSSimulatorLuaCommands.jsonl):
// - 0x571170 (SetObjectArray): how often it sets the interpreter's precision: 0x5711a4 asks how many arguments there are, and the loop
//   for the number of each key, and neither answer is used;
// - 0x561750, 0x565330 (GetConstant, GetNumConstants): not run for a script no tree runs (0x56179d, 0x56536d read through null): ours finds
//   no constants (DEVIATION(ub-fix)), which DataAccess_OursOnly checks;
// - 0x56cc80 (OverrideTreeTable): not run by force on an animated object for a script no object runs (0x56cd39 reads through null; the
//   same);
// - 0x572af0 (StartSound): not run without an event or for an object that is gone (0x572c11, 0x572c23 read through null; the same). For
//   a person the position sent is not compared: the original multiplies it by words of the stack it never set (0x572dd7,
//   ORIGINAL-BUG); nor is the direction for one without a model, which is never set at all. DataAccess_OursOnly checks what ours sends.
//
// Functions under test (0x56e280 gives them their names in Lua): SetPersonData 0x574700, GetPersonData 0x573f20, SetPersonMotive 0x574810,
// GetPersonMotive 0x574040, SetNeighborPersonData 0x5743d0, GetNeighborPersonData 0x573ac0, SetObjectData 0x574520, GetObjectData 0x573c20,
// GetObjectIdInSlot 0x573d90, SetObjectAttribute 0x574460, GetObjectAttribute 0x573b60, SetObjectSemiAttribute 0x574640,
// GetObjectSemiAttribute 0x573e60, SetObjectDefinitionField 0x5745b0, GetObjectDefinitionField 0x573cc0, GetCatalogName 0x561640,
// GetCatalogDescription 0x561570, GetNeighborData 0x564a20, GetNeighborRelationship 0x564bf0, SetNeighborRelationship 0x570fe0,
// GetMasterSelector 0x564110, GetConstant 0x561750, GetNumConstants 0x565330, GetConstantWithGuid 0x561980, GetNumConstantsWithGuid
// 0x565420, GetConstantsTableByGuid 0x561ae0, GetSimulatorGlobal 0x567940, SetSimulatorGlobal 0x571c90, GetObjectName 0x566100,
// GetNumObjectArrays 0x565a00, GetObjectArrayCopy 0x565a80, SetObjectArray 0x571170, OverrideTreeTable 0x56cc80, GetObjectGroupID 0x565d40,
// GetCustomStationNames 0x562100, StartSound 0x572af0; and the growth of an object's array for the original's callers: 0x256300.
#include "ts_simulator_lua_objects.h"

#include "ts/SimulatorLuaDataAccess.h"

namespace {

using namespace lualot;

DIFF_TEST(SimulatorLua_DataAccess_People, 0x574700)
{
    World world(ctx);
    Compare(world, "people", [&](World &w) {
        Lot lot(w);
        lot.AddObject(20);
        Person &person = lot.AddPerson(-21);
        person.data = {{0, 11}, {5, -6}, {0xfffffffe, 23}};
        person.motives = {{0, 12.9f}, {15, -99.5f}};
        ScriptRunner scripts(lot);
        scripts.Run("log(GetPersonData(-21, 0), GetPersonData(65515, 5), GetPersonData(-21, 65541), GetPersonData(-21, 65534), GetPersonData(-21, 7))");
        scripts.Run("log(SetPersonData(-21, 5, 70000)) SetPersonData(-21, 65534, -1) SetPersonData(65515, 65537, 3)");
        scripts.Run("log(GetPersonMotive(-21, 0), GetPersonMotive(65515, 15), GetPersonMotive(-21, 14))");
        scripts.Run("log(SetPersonMotive(-21, 0, 7.9)) SetPersonMotive(65515, 15, -12) SetPersonMotive(-21, 3, 4294967295)");
        for (const char *script : {"GetPersonMotive(-21, 16)", "GetPersonMotive(-21, -1)", "SetPersonMotive(-21, 16, 1)", "SetPersonMotive(-21, -1, 1)",
                                   "GetPersonData(20, 0)", "GetPersonData(22, 0)", "SetPersonData(20, 0, 0)", "SetPersonData(22, 0, 0)", "GetPersonMotive(20, 99)",
                                   "SetPersonMotive(22, 99, 0)"})
            scripts.Run(script);
    });
    Compare(world, "neighbors", [&](World &w) {
        Lot lot(w);
        lot.AddNeighbor(-3).data = {{4, -100}, {0xffffffff, 9}};
        ScriptRunner scripts(lot);
        scripts.Run("log(GetNeighborPersonData(-3, 4), GetNeighborPersonData(65533, 65540), GetNeighborPersonData(-3, 65535), GetNeighborPersonData(-3, 5))");
        scripts.Run("log(SetNeighborPersonData(-3, 4, 70000)) SetNeighborPersonData(65533, 65535, -2)");
        scripts.Run("GetNeighborPersonData(4, 4)");
        scripts.Run("SetNeighborPersonData(4, 4, 4)");
        scripts.Run("log(GetNeighborData(-3, 10), GetNeighborData(65533, 0), GetNeighborData(5, 65535), GetNeighborData(700, 1))");
        scripts.Run("GetNeighborData(-3, 11)");
    });
}

DIFF_TEST(SimulatorLua_DataAccess_Relationships, 0x564bf0)
{
    World world(ctx);
    Compare(world, "relationships", [&](World &w) {
        Lot lot(w);
        Relationships &likes = *lot.AddNeighbor(-3).relationships;
        lot.AddNeighbor(4);
        lot.AddNeighbor(-5).relationships.reset();
        likes.rows[4] = {10, -20, 70000};
        likes.rows[uint32_t(-3)] = {1};
        ScriptRunner scripts(lot);
        scripts.Run("log(GetNeighborRelationship(-3, 4, 0), GetNeighborRelationship(65533, 65540, 1), GetNeighborRelationship(-3, 4, 65538))");
        scripts.Run("log(GetNeighborRelationship(-3, 4, 3), GetNeighborRelationship(-3, 4, -1), GetNeighborRelationship(-3, -5, 0, false))");
        scripts.Run("log(GetNeighborRelationship(-3, 4, 2, true), GetNeighborRelationship(-3, 4, 3, true), GetNeighborRelationship(-3, 4, 6, 1))");
        scripts.Run("log(GetNeighborRelationship(-3, -5, 2, true)) log(GetNeighborRelationship(-3, -3, 0))");
        scripts.Run("log(SetNeighborRelationship(-3, 4, 0, -7)) SetNeighborRelationship(65533, 65540, 1, 65535) SetNeighborRelationship(-3, 4, 6, 70000)");
        scripts.Run("SetNeighborRelationship(-3, 4, 7, 1) SetNeighborRelationship(-3, 4, 12, 3) SetNeighborRelationship(-3, -5, 4, 2)");
        likes.refused = 1;
        scripts.Run("SetNeighborRelationship(-3, 4, 1, 1)");
        likes.rows[4] = {0};
        scripts.Run("GetNeighborRelationship(-3, 4, 1, true)");
        likes.refused = 1000;
        // A table that does not let the row grow: one value too short is set all the same.
        for (const uint32_t limit : {4u, 5u, 6u}) {
            likes.limit = limit;
            likes.rows[4] = {0};
            scripts.Run("log(SetNeighborRelationship(-3, 4, 5, 9))");
            likes.rows[4] = {0};
            scripts.Run("log(GetNeighborRelationship(-3, 4, 5, true))");
        }
        for (const char *script : {"GetNeighborRelationship(9, 4, 0)", "GetNeighborRelationship(4, 9, 0)", "GetNeighborRelationship(-5, 4, 0)",
                                   "SetNeighborRelationship(9, 4, 0, 0)", "SetNeighborRelationship(4, 9, 0, 0)", "SetNeighborRelationship(-5, 4, 0, 0)"})
            scripts.Run(script);
    });
}

DIFF_TEST(SimulatorLua_DataAccess_Objects, 0x574520)
{
    World world(ctx);
    Compare(world, "data and attributes", [&](World &w) {
        Lot lot(w);
        Object &object = lot.AddObject(-20);
        lot.AddObject(21).flags = 0x10000; // not one for a script
        object.data = {{3, -5}, {0x10003, 6}};
        object.attributes = {7, -8, 9};
        object.semiAttributes = {-17, 18};
        object.slots[2].occupant = -30;
        object.slots[-1].occupant = 31;
        object.name = "a chair";
        object.group = 0x90000001;
        ScriptRunner scripts(lot);
        scripts.Run("log(GetObjectData(-20, 3), GetObjectData(65516, 65539), GetObjectData(-20, 4)) log(SetObjectData(-20, 3, -1)) SetObjectData(65516, 65539, 70000)");
        scripts.Run("log(GetObjectAttribute(-20, 0), GetObjectAttribute(65516, 65538), GetObjectAttribute(-20, -1))");
        scripts.Run("log(SetObjectAttribute(-20, 2, -1)) SetObjectAttribute(65516, 65537, 70000) SetObjectAttribute(-20, -3, 1)");
        scripts.Run("log(GetObjectSemiAttribute(-20, 0), GetObjectSemiAttribute(65516, 65537), GetObjectSemiAttribute(-20, -1))");
        scripts.Run("log(SetObjectSemiAttribute(-20, 1, -1)) SetObjectSemiAttribute(65516, 65536, 70000) SetObjectSemiAttribute(-20, -3, 1)");
        scripts.Run("log(GetObjectIdInSlot(-20, 2), GetObjectIdInSlot(65516, 65535)) GetObjectIdInSlot(-20, 0)");
        scripts.Run("log(GetObjectName(-20), GetObjectGroupID(-20), GetNumObjectArrays(-20))");
        for (const char *script : {"GetObjectAttribute(-20, 3)", "SetObjectAttribute(-20, 3, 0)", "GetObjectSemiAttribute(-20, 2)", "SetObjectSemiAttribute(-20, 2, 0)"})
            scripts.Run(script);
        for (const char *id : {"21", "22"})
            for (const char *call : {"GetObjectData(%s, 0)", "SetObjectData(%s, 0, 0)", "GetObjectAttribute(%s, 0)", "SetObjectAttribute(%s, 0, 0)",
                                     "GetObjectSemiAttribute(%s, 0)", "SetObjectSemiAttribute(%s, 0, 0)", "GetObjectIdInSlot(%s, 2)", "GetObjectName(%s)",
                                     "GetObjectGroupID(%s)", "GetNumObjectArrays(%s)", "GetObjectArrayCopy(%s, 0)", "SetObjectArray(%s, 0, {})",
                                     "OverrideTreeTable(%s, 1, 2, true)"}) {
                char script[100];
                std::snprintf(script, sizeof script, call, id);
                scripts.RunAnyPrecision(script);
            }
    });
    Compare(world, "arrays", [&](World &w) {
        Lot lot(w);
        Object &object = lot.AddObject(-20);
        object.arrays.resize(3);
        object.arrays[0].emplace({int16_t(5), int16_t(-6), int16_t(0)});
        object.arrays[1].emplace();
        ScriptRunner scripts(lot);
        scripts.Run("log(GetNumObjectArrays(-20)) show(GetObjectArrayCopy(-20, 0)) show(GetObjectArrayCopy(-20, 1))");
        for (const char *script : {"GetObjectArrayCopy(-20, 2)", "GetObjectArrayCopy(-20, 3)", "GetObjectArrayCopy(-20, -1)"}) scripts.Run(script);
        scripts.RunAnyPrecision("log(SetObjectArray(-20, 0, {70000, -1, 2.9, '4', x = 11, [40] = 12}))");
        scripts.Run("show(GetObjectArrayCopy(-20, 0))");
        scripts.RunAnyPrecision("SetObjectArray(-20, 1, {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13}) SetObjectArray(-20, 0, {})");
        scripts.Run("show(GetObjectArrayCopy(-20, 0)) show(GetObjectArrayCopy(-20, 1))");
        for (const char *script : {"SetObjectArray(-20, 2, {1})", "SetObjectArray(-20, 3, {1})", "SetObjectArray(-20, -1, {1})"}) scripts.RunAnyPrecision(script);
        Log("capacity %u", unsigned(object.arrays[1]->capacity()));
    });
}

DIFF_TEST(SimulatorLua_DataAccess_TreeTable, 0x56cc80)
{
    World world(ctx);
    Compare(world, "tree tables", [&](World &w) {
        for (const bool byPerson : {false, true}) {
            Lot lot(w);
            Object &object = lot.AddObject(-20);
            lot.running = byPerson ? lot.AddPerson(9).object : &lot.AddObject(9);
            ScriptRunner scripts(lot);
            for (const bool isAnimated : {false, true}) {
                object.isAnimated = isAnimated;
                for (const bool answer : {false, true}) {
                    object.treeAnswer = answer;
                    scripts.Run("log(OverrideTreeTable(-20, 1, 2, false), OverrideTreeTable(-20, 259, 260, true), OverrideTreeTable(-20, 5, 6))");
                }
            }
            if (byPerson) lot.running->person->interactsWith = uint32_t(-20);
            scripts.Run("log(OverrideTreeTable(-20, 1, 2, false))");
            scripts.Run("log(OverrideTreeTable(-20, 1, 2, true))");
            object.isAnimated = false;
            scripts.Run("log(OverrideTreeTable(-20, 1, 2, true))");
        }
    });
}

DIFF_TEST(SimulatorLua_DataAccess_Definitions, 0x5745b0)
{
    World world(ctx);
    Compare(world, "definitions", [&](World &w) {
        Lot lot(w);
        Selector &chair = lot.AddSelector(0x101), &tile = lot.AddSelector(0x80000102);
        chair.definition.fields = {{4, -70000}, {0xffffffff, 8}};
        chair.name.mString = "a chair with a name longer than a small string";
        tile.description.mString = "a tile";
        chair.master = &tile;
        chair.behavior.resource = 0x90000010;
        chair.behavior.constants.values = {5, -6, 32767};
        ScriptRunner scripts(lot);
        scripts.Run("log(GetObjectDefinitionField(257, 4), GetObjectDefinitionField(257, -1)) log(SetObjectDefinitionField(257, 4, -70000)) SetObjectDefinitionField(257, -1, 3000000000)");
        scripts.Run("GetObjectDefinitionField(257, 5)");
        scripts.Run("SetObjectDefinitionField(257, 5, 1)");
        scripts.Run("log(GetCatalogName(257), GetCatalogDescription(257), GetCatalogName(-2147483390), GetCatalogDescription(-2147483390))");
        scripts.Run("log(GetMasterSelector(257), GetMasterSelector(-2147483390))");
        scripts.Run("log(GetConstantWithGuid(257, -1879048176, 0), GetConstantWithGuid(257, -1879048176, 2), GetNumConstantsWithGuid(257, -1879048176))");
        scripts.Run("show(GetConstantsTableByGuid(257, -1879048176))");
        for (const char *script : {"GetConstantWithGuid(257, -1879048176, 3)", "GetConstantWithGuid(257, -1879048176, -1)", "GetConstantWithGuid(257, 1, 0)",
                                   "GetNumConstantsWithGuid(257, 1)", "GetConstantsTableByGuid(257, 1)", "GetConstantWithGuid(1, 1, 0)", "GetNumConstantsWithGuid(1, 1)",
                                   "GetConstantsTableByGuid(1, 1)", "GetObjectDefinitionField(1, 4)", "SetObjectDefinitionField(1, 4, 0)", "GetCatalogName(1)",
                                   "GetCatalogDescription(1)", "GetMasterSelector(1)"})
            scripts.Run(script);
        chair.behavior.constants.values.clear();
        scripts.Run("log(GetNumConstantsWithGuid(257, -1879048176)) show(GetConstantsTableByGuid(257, -1879048176))");
    });
    Compare(world, "the running tree and the simulator", [&](World &w) {
        Lot lot(w);
        lot.frame.behavior.resource = 0x90000010;
        lot.frame.behavior.constants.values = {-5, 6};
        lot.simulatorGlobals = {{0, 77}, {59, -78}};
        ScriptRunner scripts(lot);
        scripts.Run("log(GetConstant(-1879048176, 0), GetConstant(-1879048176, 1), GetNumConstants(-1879048176))");
        for (const char *script : {"GetConstant(-1879048176, 2)", "GetConstant(-1879048176, -1)", "GetConstant(1, 0)", "GetNumConstants(1)"}) scripts.Run(script);
        scripts.Run("log(GetSimulatorGlobal(0), GetSimulatorGlobal(59)) log(SetSimulatorGlobal(0, 70000)) SetSimulatorGlobal(59, -1)");
        for (const char *script : {"GetSimulatorGlobal(60)", "GetSimulatorGlobal(-1)", "SetSimulatorGlobal(60, 0)", "SetSimulatorGlobal(-1, 0)"}) scripts.Run(script);
    });
}

DIFF_TEST(SimulatorLua_DataAccess_Stations, 0x562100)
{
    World world(ctx);
    Compare(world, "stations", [&](World &w) {
        Lot lot(w);
        lot.stations = {"mine", "", "a station with a name longer than a small string"};
        ScriptRunner scripts(lot);
        scripts.Run("show(GetCustomStationNames())");
        lot.stations.clear();
        scripts.Run("show(GetCustomStationNames())");
        lot.hasStations = false;
        scripts.Run("show(GetCustomStationNames())");
        lot.hasMusic = false;
        scripts.Run("show(GetCustomStationNames())");
    });
}

// Whether the vectors of a sound event are compared.
struct Compared {
    Compared(bool position, bool direction) { gComparesPosition = position, gComparesDirection = direction; }
    ~Compared() { gComparesPosition = gComparesDirection = true; }
};

DIFF_TEST(SimulatorLua_DataAccess_StartSound, 0x572af0)
{
    World world(ctx);
    Compare(world, "objects", [&](World &w) {
        Lot lot(w);
        Object &object = lot.AddObject(-20);
        object.room = -4;
        object.position[0] = 5 * 65536 + 1000;
        object.position[1] = 7 * 65536;
        ScriptRunner scripts(lot);
        for (const int notch : {0, 1, 2, 7}) {
            object.notch = notch;
            object.level = int16_t(notch - 1);
            scripts.Run("log(StartSound(-20, 'Vox_HELLO'))");
        }
        scripts.Run("StartSound(65516, 'a Sound with a NAME longer than a small string')");
    });
    Compare(world, "people", [&](World &w) {
        Node model;
        Lot lot(w);
        Person &person = lot.AddPerson(21);
        person.data = {{0x3a, -3}, {0x41, 4}, {0x58, 5}, {0x40, 0}};
        person.object->model = &model;
        model.placement = {{4.0f, 5.0f, 6.0f, 0.0f, 0.0f, 0.70710678f, 0.70710678f}};
        ScriptRunner scripts(lot);
        for (const bool hasRootJoint : {true, false}) {
            const Compared narrowed(false, true);
            lot.hasRootJoint = hasRootJoint;
            scripts.Run("log(StartSound(21, 'Hello'))");
        }
        {
            const Compared narrowed(false, false);
            person.object->model = nullptr;
            scripts.Run("log(StartSound(21, 'Hello'))");
        }
        person.object->isThere = false;
        scripts.Run("log(StartSound(21, 'Hello'))");
        scripts.Run("log(StartSound(21, 'Hello', 'more'))");
    });
    Compare(world, "no sound", [&](World &w) {
        Lot lot(w);
        lot.AddObject(20);
        *w.ctx.image.At<void *>(0x10f51b4) = nullptr; // (put back with the lot's cells)
        ScriptRunner scripts(lot);
        scripts.Run("log(StartSound(20, 'Hello')) log(StartSound(99, 'Hello'))");
    });
}

DIFF_TEST(SimulatorLua_DataAccess_OursOnly, 0x572af0)
{
    World world(ctx);
    ExpectOfOurs(world, "a script no tree runs", {"code 2e", "code 2e"}, [&](World &w) {
        Lot lot(w);
        lot.hasFrame = false;
        ScriptRunner scripts(lot);
        scripts.Run("GetConstant(1, 0)");
        scripts.Run("GetNumConstants(1)");
    });
    ExpectOfOurs(world, "a tree table by no object", {"object -20: tree table 1 2 1", "log [true]"}, [&](World &w) {
        Lot lot(w);
        lot.AddObject(-20).isAnimated = true;
        ScriptRunner scripts(lot);
        scripts.Run("log(OverrideTreeTable(-20, 1, 2, true))");
    });
    ExpectOfOurs(world, "no object, no event", {"log [true]", "log [true]"}, [&](World &w) {
        Lot lot(w);
        lot.AddObject(20);
        ScriptRunner scripts(lot);
        scripts.Run("log(StartSound(99, 'Hello'))");
        lot.com.event = nullptr;
        scripts.Run("log(StartSound(20, 'Hello'))");
    });
    ExpectOfOurs(world, "the place of a person",
                 {"event abcb73f3 = 1.5 2.5 -3.5", "event abcb73f3 = 4 5 0", "event abcb73f3 = 4 5 6", "event abcb73f3 = 0 0 0", "event cbcb73f8 = 0 0 0"},
                 [&](World &w) {
                     Node model;
                     Lot lot(w);
                     Person &person = lot.AddPerson(21);
                     person.data = {{0x3a, 3}, {0x41, 4}, {0x58, 5}, {0x40, 0}};
                     person.object->model = &model;
                     ScriptRunner scripts(lot);
                     scripts.Run("StartSound(21, 'Hello')"); // the joint
                     lot.hasRootJoint = false;
                     model.placement.mValues[0] = 4.0f;
                     model.placement.mValues[1] = 5.0f;
                     model.placement.mValues[2] = -6.0f;
                     person.data[0x40] = 1; // not from below the ground
                     scripts.Run("StartSound(21, 'Hello')");
                     model.placement.mValues[2] = 6.0f;
                     scripts.Run("StartSound(21, 'Hello')");
                     person.object->model = nullptr;
                     scripts.Run("StartSound(21, 'Hello')");
                 });
}

DIFF_TEST(ObjectWordArray_EmplaceReallocate, 0x256300)
{
    World world(ctx);
    using EmplaceFn = int16_t *(__fastcall *)(TSObjectWordArray *, void *, int16_t *, const int16_t *);
    Compare(world, "growth", [&](World &) {
        for (const int size : {0, 1, 2, 3, 6, 100}) {
            for (const int at : {0, size / 2, size}) {
                TSObjectWordArray words;
                words.reserve(size_t(size));
                for (int i = 0; i < size; ++i) words.push_back(int16_t(i * 7 - 3));
                const int16_t value = -12345;
                int16_t *const made = OfSide<EmplaceFn>(0x256300, &ObjectWordArrayAdapters::EmplaceReallocate)(&words, nullptr, words.data() + at, &value);
                Log("%d at %d: element %d of %u, room for %u", size, at, int(made - words.data()), unsigned(words.size()), unsigned(words.capacity()));
                std::string all;
                for (const int16_t word : words) all += " " + std::to_string(word);
                Log("%s", all.c_str());
            }
        }
    });
}

} // namespace
