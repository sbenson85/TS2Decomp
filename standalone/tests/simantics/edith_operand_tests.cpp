// cEdithLanguage: what the operands of each primitive mean, in words. The sets of names are those of edith_world.h and the
// ones a test adds; a value without a name shows as its quoted number.
#include "areas.h"
#include "edith_world.h"

namespace golden {
namespace {

// A world with the names most descriptions use.
struct NamedWorld : EdithWorld {
    NamedWorld() { NameOwnersAndPrimitives(); }
};

void Expressions(Test &t)
{
    NamedWorld world;
    world.Name(0x88, kExprLess, "is below");
    world.Name(0x88, kExprTestBit, "has flag");
    world.Name(0x88, kExprSetBit, "gets flag");
    world.Name(0x88, kExprClearBit, "loses flag");
    world.Name(0x8e, 1, "glows"); // the flags of an object's data 8 are of set 0x8e
    const auto describe = [&](Operand left, ExpressionOperator op, Operand right) {
        return world.DescribeOperands(Expression(left, op, right, kTrue));
    };
    t.Equal("two variables", describe(Temp(1), kExprLess, MyAttribute(8)), "temp 1 is below my looks");
    t.Equal("an operator without a name", describe(Temp(1), kExprXor, Literal(-3)), "temp 1 \"19\" -3");
    t.Equal("a flag with a name", describe(MyAttribute(8), kExprTestBit, Literal(2)), "my looks has flag glows");
    t.Equal("set", describe(StackObjectAttribute(8), kExprSetBit, Literal(2)), "its looks gets flag glows");
    t.Equal("a flag without a name", describe(MyAttribute(8), kExprClearBit, Literal(3)), "my looks loses flag \"2\"");
    t.Equal("a flag of a temp", describe(Temp(0), kExprTestBit, Literal(1)), "temp 0 has flag \"0\"");
    t.Equal("a flag in a variable", describe(MyAttribute(8), kExprTestBit, Temp(4)), "my looks has flag temp 4");
}

void SimpleOnes(Test &t)
{
    NamedWorld world;
    const auto describe = [&](const Node &node) { return world.DescribeOperands(node); };
    t.Equal("Idle", describe(golden::Idle(1, kTrue)), "(for ticks in argument 1)");
    t.Equal("Random", describe(Operands(0x08).Word(0, 2).Word(2, 25).Word(4, 1).Word(6, 8)),
            "(register 2:=random from 0 to <temp 1)");
    t.Equal("Tree Break", describe(Operands(0x0f).Word(0, 2).Word(2, 8)), "(if temp 2!=0)");
    t.Equal("Tree Break of the makers", describe(Operands(0x0f).Byte(4, 1)), "(IGNORE IN RELEASE)");
    t.Equal("Idle For Input", describe(Operands(0x11).Word(0, 3)), "(for ticks in argument 3, do not allow push)");
    t.Equal("with pushing", describe(Operands(0x11).Word(2, 1)), "(for ticks in argument 0, allow push)");
    t.Equal("of the sub queue", describe(Operands(0x11).Byte(4, 1)), "(Handle Sub Queue Interactions)");
    t.Equal("Test Interacting With", describe(Operands(0x25)), "(me with stack obj.)");
    t.Equal("Kill Sounds", describe(Operands(0x30)), "(of me)");
    t.Equal("Kill Sounds of another", describe(Operands(0x30).Word(0, 1)), "(of stack object)");
    t.Equal("Notify Stack Object", describe(Operands(0x31)), "(...)");
    const std::pair<int, const char *> ages[] = {
        {0, "Adult"}, {1, "Child"}, {2, "Toddler"}, {3, "Teen"}, {4, "Elder"}, {13, "Baby"}, {14, "Young Adult"},
    };
    for (const auto &[age, name] : ages)
        t.Equal("Age " + std::to_string(age), describe(Operands(0x75).Byte(0, age)),
                " ((Set Age to " + std::string(name) + "))");
    t.Equal("Age in a temp", describe(Operands(0x75).Byte(1, 1)), " ((Expect Age in Temp 0))");
}

// Primitives that mostly say which of a set they are.
void NamedChoices(Test &t)
{
    NamedWorld world;
    const std::tuple<int, int, const char *> names[] = {
        {0xdc, 3, "measure the lot"}, {0xd3, 0, "my"},           {0xd4, 1, "picture"},  {0xc9, 2, "cook"},
        {0x9c, 1, "it"},              {0xd8, 2, "away from it"}, {0x82, 0, "in front"}, {0x83, 3, "facing it"},
        {0x1fe, 4, "the next"},       {0xee, 1, "start"},        {0x99, 0, "my"},       {0xa5, 1, "needs"},
    };
    for (const auto &[set, value, text] : names) world.Name(set, value, text);
    const auto describe = [&](const Node &node) { return world.DescribeOperands(node); };
    t.Equal("Generic Sim Call", describe(Operands(0x01).Word(0, 3)), "( GSC - measure the lot)");
    t.Equal("one without a name", describe(Operands(0x01).Word(0, 70)), "( GSC - \"70\")");
    t.Equal("Update", describe(Operands(0x07).Word(2, 1)), "(my picture)");
    t.Equal("Tutorial", describe(Operands(0x0a).Byte(0, 1)), "(start)");
    t.Equal("Kill Object", describe(Operands(0x12).Word(0, 1)), "(it, cleanup all)");
    t.Equal("Kill Object at once", describe(Operands(0x12).Word(0, 1).Byte(2, 3)), "(it, return immediately)");
    t.Equal("a function table's tree", describe(Operands(0x14).Word(0, 2)), "(cook)");
    t.Equal("with everything", describe(Operands(0x14).Word(0, 2).Word(2, 7)),
            "(cook, change icon, passing parameters from calling tree, running check tree only)");
    t.Equal("Turn Towards", describe(Operands(0x16).Word(0, 2)), "(away from it)");
    t.Equal("without a name", describe(Operands(0x16).Word(0, 9)), "(type 9 )");
    t.Equal("Go To Relative Position", describe(Operands(0x1b).Byte(2, -2).Byte(3, 1)), "(in front, facing it)");
    t.Equal("with options", describe(Operands(0x1b).Byte(2, -2).Byte(3, 0).Byte(6, 6)),
            "(in front, \"2\", no failure trees, allow different altitudes)");
    t.Equal("Gosub Found Action", describe(Operands(0x1e).Word(0, 4)), "(the next)");
    t.Equal("Find 5 Worst Motives", describe(Operands(0x21).Word(6, 1)), "(my lowest needs into temps 0-4)");
}

void SetToNext(Test &t)
{
    NamedWorld world;
    const std::pair<int, const char *> kinds[] = {
        {0, "object"}, {4, "object of type"}, {7, "neighbor of type"}, {9, "object in"},
    };
    for (const auto &[kind, text] : kinds) world.Name(0xa4, kind, text);
    const auto next = [](int kind) { return Operands(0x1f).Byte(4, kind); };
    const auto describe = [&](const Node &node) { return world.DescribeOperands(node); };
    t.Equal("the stack object", describe(next(0)), "(object)");
    t.Equal("the stack object, said so", describe(next(0x80).Byte(5, 10)), "(object)");
    t.Equal("a temp", describe(next(0x80).Byte(5, 8).Byte(7, 3)), "(temp 3 := next object)");
    t.Equal("a kind without a name", describe(next(0x20)), "(\"32\")");
    t.Equal("of a type", describe(next(4).Dword(0, EdithWorld::kToy)), "(object of type the toy)");
    t.Equal("of a type nobody knows", describe(next(7).Dword(0, 0xabc)), "(neighbor of type unknown[00000ABC])");
    t.Equal("held in a local", describe(next(9).Byte(6, 2)), "(object in register 2)");
    t.Equal("whose data has a value", describe(next(0).Byte(8, 2).Word(9, 8).Word(11, -2)),
            "(object where looks := -2)");
    t.Equal("disabled ones too", describe(next(0x80).Byte(5, 25).Byte(8, 3).Word(9, 1)),
            "(register 0 := next object where \"1\" := 0 [including disabled objects])");
}

void Distances(Test &t)
{
    NamedWorld world;
    const auto describe = [&](const Node &node) { return world.DescribeOperands(node); };
    t.Equal("from me", describe(Operands(0x0b).Word(0, 1)), "(temp 1 := distance from my number to stack obj)");
    t.Equal("from another", describe(Operands(0x0b).Word(0, 1).Byte(2, 1).OwnerThenId(3, Local(2)).Byte(6, 2)),
            "(temp 1 := distance from register 2 to stack obj in 1/100ths of a tile)");
    t.Equal("the direction", describe(Operands(0x0c).Word(0, 4).Word(2, 25)),
            "(register 4 := dir from my number to stack obj)");
    t.Equal("the direction from another",
            describe(Operands(0x0c).Word(2, 8).Byte(4, 1).OwnerThenId(5, Param(1)).Byte(8, 2)),
            "(temp 0 := dir from argument 1 to stack obj in degrees)");
    t.Equal("Snap Into", describe(Operands(0x71).OwnerThenId(0, Temp(0)).OwnerThenId(3, StackObjectId()).Byte(6, 2)),
            "(Snap Object in temp 0 into Object in its id 0,using slot number 2)");
    t.Equal("Snap Into, only a test",
            describe(Operands(0x71).OwnerThenId(0, Temp(0)).OwnerThenId(3, Temp(1)).Byte(11, 7)),
            "(Snap Object in temp 0 into Object in temp 1, using slot # in temp 0, TEST ONLY, Reset root bones)");
    const Operands ray = Operands(0x78).OwnerThenId(1, Temp(0)).Byte(4, 1).Byte(5, 2).OwnerThenId(8, Temp(1));
    t.Equal("Ray Trace", describe(Operands(ray).Byte(15, 1)),
            "(RayTrace From Object in temp 0 using  targeting slot, slot number 2. To Object in temp 1 using  point "
            "at 3/4 height of object. Windows Ignored.)");
    t.Equal("Ray Trace to nowhere", describe(Operands(ray).Byte(0, 1).Byte(4, 3)),
            "(RayTrace From Object in temp 0 using  containment slot, slot number 2. into the world. Object hit "
            "stored in Temp 0.)");
}

void RelationsAndTypes(Test &t)
{
    NamedWorld world;
    world.Name(0x102, 0, "trust", SimWorld::kOwnGroup);
    world.Name(0x102, 1, "fear", SimWorld::kSharedGroup);
    world.Name(0x102, 2, "fame", EdithWorld::kGlobalObjectsGroup);
    const auto relation = [&](int variable, int flags) {
        return world.DescribeOperands(Operands(0x1a)
                                          .Byte(0, variable)
                                          .Byte(1, flags)
                                          .OwnerThenId(2, MyAttribute(11))
                                          .OwnerThenId(5, StackObjectAttribute(11))
                                          .OwnerThenId(8, Temp(2)));
    };
    t.Equal("read a value", relation(0, 0), " (Access var trust of my number to its number. Put value into temp 2)");
    t.Equal("write one", relation(1, 4), " (Access var fear of my number to its number. Get value from temp 2)");
    // ORIGINAL-BUG: what follows runs on without a full stop.
    t.Equal("with options", relation(2, 3),
            " (Access var fame of my number to its number. Put value into temp 2Fail if too small, Use Neighbor IDs)");
    t.Equal("a value without a name", relation(3, 2),
            " (Access var variable 3 of my number to its number. Put value into temp 2Use Neighbor IDs)");

    const auto type = [&](uint32_t guid, int flags) {
        return world.DescribeOperands(Operands(0x20).Dword(0, guid).Word(4, 1).Byte(6, 8).Byte(7, flags));
    };
    t.Equal("a type", type(EdithWorld::kToy, 0), "(type of temp 1 == the toy)");
    t.Equal("a type nobody knows", type(77, 0), "(type of temp 1 == 77)");
    t.Equal("the original of a neighbour", type(EdithWorld::kToy, 3),
            "(type of temp 1 == the toy Checking against original, not current GUID, incoming ID is a neighbor ID)");
    t.Equal("the token's", type(0x4c7cab2b, 0), "(type of temp 1 == the GUID of the temporary inventory token)");
    t.Equal("asked for", type(EdithWorld::kToy, 4), "(Return GUID selected in Temp0/1 the toy)");
}

void MoneyAndNeeds(Test &t)
{
    NamedWorld world;
    world.Name(0xf0, 2, "bills");
    world.Name(0x86, 2, "fun");
    const auto budget = [&](int kind, int flags) {
        return world.DescribeOperands(
            Operands(0x19).Byte(0, kind).Byte(1, 8).Word(2, 50).Byte(4, flags).Byte(6, 2).Word(7, 3));
    };
    t.Equal("spend", budget(0, 0), "(subtract 50 Multiplied by 3 as bills)");
    t.Equal("earn a parameter", budget(1, 2), "(add argument 50 Multiplied by 3 as bills)");
    t.Equal("test a local", budget(2, 1), "(test if register 50 may be subtracted Multiplied by 3 as bills)");
    t.Equal("test earning any variable", budget(3, 7),
            "(test if temp 50 may be added Multiplied by value in Temp2 as bills)");
    t.Equal("a large amount", budget(0, 10), "(add amount in temp 2 and 3 as bills)");

    const Operands motive = Operands(0x1d).Byte(0, 7).Byte(1, 8).Byte(2, 2).Word(4, 3).Word(6, 1);
    t.Equal("a need that changes", world.DescribeOperands(motive), "(my need fun += 3 per hr, stop at temp 1)");
    t.Equal("stop them all", world.DescribeOperands(Operands(motive).Byte(3, 3)),
            "(clear all, Auto Clearing the Person Data Motive Decay value)");

    const auto best = [&](int motives, int flags) {
        return world.DescribeOperands(Operands(0x03).Word(0, motives).Byte(3, flags));
    };
    t.Equal("the best for the worst", best(0, 0), "( Find the best interaction for the N current worst motives.)");
    t.Equal("the best for two needs", best(0xa0, 1),
            "( Find the best interaction for Energy, and Hunger Food.Choose remaining motives from the worst.)");
    t.Equal("the best for one need", best(1, 0x20),
            "( Find the best interaction for and Shopping. Use location of object in Temp 1.)");
    t.Equal("in a room", best(0, 6),
            "( Find the best interaction for the N current worst motives. Only test objects in room held in temp 0, "
            "including Out Of World Objects.)");
    t.Equal("nested ones", best(0, 0x18),
            "( Find the best interaction for the N current worst motives. Find Nested Interactions Only and only on "
            "current Interaction object.)");
}

void Arrays(Test &t)
{
    NamedWorld world;
    world.Name(0x118, 1, "orders", SimWorld::kOwnGroup);
    const auto array = [&](int operation, int whose, int number) {
        return world.DescribeOperands(Operands(0x76)
                                          .Byte(1, operation)
                                          .Byte(2, whose)
                                          .Word(3, number)
                                          .OwnerThenId(5, Temp(0))
                                          .OwnerThenId(8, Local(1)));
    };
    t.Equal("another's without a name", array(0, 1, 6),
            "(Stack Object's Object Array: 6. Operation: Clear contents of array.)");
    const char *const operations[] = {
        "Clear contents of array.",
        "Return size of array into temp 0.",
        "Resize array to size from temp 0.",
        "Init all elements of the array with value from temp 0.",
        "Insert element to array from temp 0 to the front of the array.",
        "Insert element to array from temp 0 to the back of the array.",
        "Insert element to array from temp 0 to the position indicated by iterator in register 1.",
        "Remove front element from array.",
        "Remove back element from array.",
        "Remove element from array at position given by iterator in register 1.",
        "Advance iterator in register 1 to next occurance of element from temp 0.",
        "Swap elements of array at iterator temp 0 and iterator register 1.",
        "Sort array into highest to lowest order.",
        "Sort array into highest to lowest order.", // ORIGINAL-BUG: this one sorts the other way
    };
    int operation = 0;
    for (const char *const text : operations) {
        t.Equal("operation " + std::to_string(operation), array(operation, 0, 1),
                "(My Object Array: orders. Operation: " + std::string(text) + ")");
        ++operation;
    }
}

// Trees called by name or by a timer, and a push of an interaction.
void CallsAndTimers(Test &t)
{
    NamedWorld world;
    world.Name(0x12f, 6, "find a seat", SimWorld::kOwnGroup); // the node has the entry, one more than the value
    world.Name(0x12f, 0x106, "find a bed", SimWorld::kSharedGroup);
    world.Name(0xde, 1, "in a frame of its own");
    world.Name(0xe0, 1, "urgent");
    const auto describe = [&](const Node &node) { return world.DescribeOperands(node); };
    const auto named = [](int flags) {
        return Operands(0x1c)
            .Word(2, flags)
            .Byte(4, 7)
            .Byte(5, 1)
            .OwnerThenId(6, Temp(0))
            .OwnerThenId(9, Literal(5))
            .OwnerThenId(12, Param(2));
    };
    t.Equal("a tree by name", describe(named(0)), "(find a seat, falsefalse, in a frame of its own)");
    t.Equal("a shared one with a high number", describe(named(0x62)),
            "(find a bed, falsefalse, Passing in params from the current tree, in a frame of its own)");
    t.Equal("a global one there is not, with parameters", describe(named(0x1d)),
            "(???, truetrue, Passing in params where param 0 = temp 0, param 1 = 5, param 2 = argument 2, in a frame "
            "of its own)");

    const auto timer = [](int action, int flags, int tree) {
        return Operands(0x7a)
            .Word(0, 60)
            .Word(3, tree)
            .Byte(5, flags)
            .OwnerThenId(6, Temp(0))
            .OwnerThenId(9, Temp(1))
            .OwnerThenId(12, Literal(5))
            .Byte(15, action);
    };
    t.Equal("start a timer", describe(timer(0, 2, EdithWorld::kHelperTree)),
            "( Start Timer, Ticks till fire 60 Using Private Event Tree: helper, Looping, passing in params found in  "
            "temp 0, temp 1, 5)");
    t.Equal("change it", describe(timer(1, 13, 0).Byte(2, 1)),
            "( Modify Timer, Getting ticks till fire from temp 1 Using SemiGlobal Event Tree: No Event Tree, using "
            "current params as event tree params, Reset Timer Ticks)");
    t.Equal("end it", describe(timer(2, 0, 0)), "( Delete Timer)");

    const Operands push = Operands(0x0d).Byte(0, 3).Byte(1, 1).Byte(2, 1);
    t.Equal("push an interaction", describe(push),
            "#3 of argument 1 onto the stack object's queue, urgent, Icon Index is 0 )");
    t.Equal("push one from a variable",
            describe(Operands(push).Byte(3, 0x17).Byte(4, 2).OwnerThenId(5, Temp(4)).Byte(14, 9)),
            "getting interaction # from temp 4 of #3 of register 1 onto the stack object's queue, urgent, use icon "
            "from register 2, Getting Icon Index from Temp6, continue as current, Passing first 4 params in)");
}

void Places(Test &t)
{
    NamedWorld world;
    world.Name(0xef, 1, "near");
    world.Name(0xef, 7, "free slot");
    world.Name(0xc9, 5, "seat");
    world.Name(0xcf, 1, "in front");
    world.Name(0xcf, 3, "slot");
    const auto describe = [&](const Node &node) { return world.DescribeOperands(node); };
    t.Equal("a good location", describe(Operands(0x10).Byte(0, 1).Byte(1, 2).Byte(2, 1)),
            "(near, start at register 2, prefer empty)");
    const Operands forAnother = Operands(0x10)
                                    .Byte(0, 7)
                                    .Byte(2, 0xfe)
                                    .Byte(3, 0xfc)
                                    .OwnerThenId(4, Temp(1))
                                    .OwnerThenId(7, MyAttribute(11))
                                    .Word(10, 3);
    t.Equal("for another object", describe(forAnother),
            "(free slot, find location for object in temp 1relative to object in my number, literal routing slot 3, "
            "facing N NE, user editable, on level ground, with empty border, begin in front of refobj, with line of "
            "site to center)");
    const auto slot = [&](int kind, int flags) {
        return describe(Operands(0x2d).Word(0, 3).Word(2, kind).Byte(4, flags));
    };
    t.Equal("a slot from a parameter", slot(0, 0), "(in argument 3)");
    t.Equal("a slot", slot(1, 0), "(#3)");
    t.Equal("a slot from a temp", slot(1, 2), "(From Slot index in Temp 0)");
    t.Equal("a global slot", slot(2, 13),
            "(global: #3, no failure trees, ignoring dest obj footprint, allow different altitudes)");
    t.Equal("a slot from a local", slot(3, 0), "(in register 3)");
    t.Equal("no such kind", slot(4, 0), "(??? 3)");
    t.Equal("an object by function", describe(Operands(0x0e).Word(0, 5).Byte(2, 3)), "(seat, Outside Only)");
    t.Equal("near another, in sight", describe(Operands(0x0e).Word(0, 5).Byte(2, 0xd8).OwnerThenId(3, Temp(1))),
            "(seat, Using Room In Temp 0 Only, In Line Of Site, Ignoring Lockout, Relative to object in temp 1)");
    t.Equal("Snap in front", describe(Operands(0x2e).Word(0, 5).Word(2, 1)), "(in front)");
    t.Equal("Snap to a slot", describe(Operands(0x2e).Word(0, 5).Word(2, 3).Word(4, 0x12)),
            "(slot 5, ask person to move, TEST ONLY)");
    t.Equal("Snap between slots", describe(Operands(0x2e).Word(2, 3).Word(4, 8).Word(10, 1)),
            "(slot to slot in temp 0, from slot in temp 1)");
}

void NewObjects(Test &t)
{
    NamedWorld world;
    world.Name(0xa7, 1, "out of the world");
    world.Name(0xa7, 8, "beside");
    const auto create = [&](int place, int flags, int more = 0) {
        return world.DescribeOperands(Operands(0x2a)
                                          .Dword(0, EdithWorld::kToy)
                                          .Byte(4, place)
                                          .Byte(5, flags)
                                          .Byte(6, 3)
                                          .Byte(9, 2)
                                          .Byte(10, more));
    };
    t.Equal("an object", create(1, 0), "(the toy, place out of the world)");
    t.Equal("in a slot", create(4, 1), "(the toy, place in stack objs slot 2 , do not duplicate)");
    t.Equal("in a slot of a temp's", create(10, 2),
            "(the toy, place in obj in temp 0's slot 2 , pass object ids to main)");
    t.Equal("where a local says", create(8, 0x18),
            "(the toy, place beside register 3, pass temp 0 to main, fail if tile is non-empty)");
    t.Equal("a neighbour", create(1, 4, 1), "(neighbor in stack obj, place out of the world, Moving in a new Sim)");
    t.Equal("of a type in temps", create(1, 0x80, 2),
            "(from GUID in temp0/1, place out of the world, copying design mode materials from object in temp5)");
    t.Equal("of the token's type", create(1, 0x40), "(from GUID in temp Inventory Token, place out of the world)");

    const Operands person = Operands(0x13).Byte(0, 1).Byte(1, 2).Byte(2, 3);
    t.Equal("a Sim", world.DescribeOperands(person),
            "(age in register 2, gender in register 3, skin color inregister 1)");
    t.Equal("dressed like another", world.DescribeOperands(Operands(person).Byte(9, 0x48).Dword(10, EdithWorld::kToy)),
            "(age in register 2, gender in register 3, skin color inregister 1, Getting data from object with GUID in "
            "temp0/1, Using external guid for Thumbnail Outfit from the toy)");
    const Operands baby = Operands(0x13).OwnerThenId(3, Temp(2)).OwnerThenId(6, Temp(1));
    t.Equal("a baby", world.DescribeOperands(Operands(baby).Byte(9, 0x23)),
            "(Creating Baby using Neighbor ID in temp 1 as parent 1 and ID in temp 2 as parent 2, Getting character "
            "from Bin)");
}

void Dialogs(Test &t)
{
    NamedWorld world;
    constexpr uint32_t kOwn = SimWorld::kOwnGroup;
    world.Name(0x12d, 0, "Lorem ipsum", kOwn); // a dialog's texts go by their entry, one more than the value
    world.Name(0x12d, 1, "0123456789 0123456789 0123456789 0123456789", kOwn);
    world.Name(0x12d, 0, "Dolor", EdithWorld::kGlobalObjectsGroup);
    world.Name(0x12d, 4, "a bell", kOwn);
    world.Name(0xed, 1, "stops the game");
    world.Name(0xf4, 0, "the object");
    world.Name(0xd9, 0x30, "riddle");
    const auto dialog = [](int type, int options, int message) {
        return Operands(0x24).Byte(5, type).Byte(7, options).Word(13, message);
    };
    const auto describe = [&](const Node &node) { return world.DescribeOperands(node); };
    constexpr int kNoIcon = 2; // of the options: icon kind 1, from the second bit on
    t.Equal("a message", describe(dialog(0, kNoIcon, 1)), "(message: from Private :Lorem ipsum)");
    t.Equal("a long one", describe(dialog(1, kNoIcon, 2)),
            "(choice: from Private :0123456789 0123456789 0123456789 0...)");
    t.Equal("one there is not", describe(dialog(0, kNoIcon, 9)), "(message: string error)");
    t.Equal("an answer in a temp", describe(dialog(2, kNoIcon | 0x51, 1).Byte(8, 0x40)),
            "(temp 5 := tri choice: from Global :Dolor, stops the game)");
    t.Equal("texts from temps", describe(dialog(3, kNoIcon, 1).Byte(8, 0x3e)),
            "(text entry: , expecting message Index in temp 0, expecting Yes button Index in temp 0, expecting No "
            "button Index in temp 0, expecting Title Index in temp 0, expecting Cancel Index in temp 0)");
    t.Equal("an icon", describe(dialog(0, 0, 1)), "(message: from Private :Lorem ipsum, icon: the object)");
    t.Equal("an icon by number", describe(dialog(0, 6, 1).Byte(1, 4)),
            "(message: from Private :Lorem ipsum, icon: #5004)");
    t.Equal("an icon by name", describe(dialog(0, 8, 1).Byte(1, 5)),
            "(message: from Private :Lorem ipsum, icon: a bell)");
    t.Equal("a notification", describe(dialog(8, kNoIcon | 0x30, 1).Byte(9, 1).Byte(10, 20)),
            "(Text Notification from Private :Lorem ipsum, TNS Sim Type, priority 2, timeout 20, putting Text ID in "
            "temp 3)");
    t.Equal("the end of one", describe(dialog(9, 0x30, 1).Byte(12, 1)),
            "(Text Notification Stop , Getting Text Notification ID from temp 3, TNS System Type)");
    t.Equal("a kind only the set names", describe(dialog(0x30, kNoIcon, 1)), "(riddle from Private :Lorem ipsum)");
    t.Equal("Foods", describe(dialog(14, 0, 1).Byte(11, 4)),
            "(Food Selection passing through data starting with local var 4)");
}

void Inventories(Test &t)
{
    NamedWorld world;
    const auto singular = [](int operation, uint32_t guid = 0) {
        return Operands(0x33)
            .Byte(0, 3)
            .OwnerThenId(1, Temp(4))
            .Byte(4, operation)
            .Dword(5, guid)
            .OwnerThenId(10, Local(1))
            .OwnerThenId(13, Temp(2));
    };
    const auto counted = [&](int operation) {
        return singular(operation, EdithWorld::kToy).Byte(0, 8).Byte(9, 6);
    };
    const auto describe = [&](const Node &node) { return world.DescribeOperands(node); };
    const std::string everybodys = "(Access the Global Counted Inventory. ";
    const std::string neighbors = "(Access the Neighbor Singular Inventory from ID temp 4. ";
    t.Equal("add counted ones", describe(counted(0)),
            everybodys + "Add token of GUID: the toy with category 6. Pull count from temp 2.)");
    t.Equal("count them", describe(counted(6)),
            everybodys + "Find the token of GUID: the toy with category 6. Put count into temp 2.)");
    t.Equal("the next of a category", describe(counted(9)),
            everybodys + "Set To Next token  with category 6. Starting at index from register 1.)");
    t.Equal("add one", describe(singular(0)), neighbors + "Add token of GUID from Stack Object.)");
    t.Equal("add one of a type nobody knows", describe(singular(0, 5)),
            neighbors + "Add token of GUID: semi or global file.)");
    t.Equal("remove one", describe(singular(1)), neighbors + "Remove token at index from register 1.)");
    // ORIGINAL-BUG: the variable that holds the value is not the one shown.
    t.Equal("push a property", describe(singular(4)),
            neighbors + "Push property on token at index from register 1. Get property value from register 1.)");
    t.Equal("get a property", describe(singular(7)),
            neighbors + "Get property from token in My Temp Token at index from register 1. Put property value into "
                        "temp 2.)");
    t.Equal("remove the visible ones", describe(singular(2).Byte(0, 0x13).Byte(9, 0x2d)),
            neighbors + "Remove visible memory shopping tokens  of GUID from Stack Object.)");
    t.Equal("the next one backwards", describe(singular(12).Byte(0, 0x83)),
            neighbors + "Set To Next token. Starting at index from register 1, Reversed.)");
    t.Equal("copy from a family", describe(singular(18).Byte(6, 2)),
            neighbors + "\nCopy token at index register 1 from the Family inventory with id temp 2. )");

    const auto flags = [](const Node &node) {
        cRZString text("before");
        edith::DescribeTokenFlags(&node.param, &text);
        return std::string(text.ToChar());
    };
    t.Equal("any tokens", flags(Operands(0x33)), "");
    // ORIGINAL-BUG: whether memories are meant is read from the flag of the visible ones.
    t.Equal("hidden memories", flags(Operands(0x33).Byte(0, 0x20).Byte(9, 0x0c)), "hidden non-memory ");
}

void Animations(Test &t)
{
    NamedWorld world;
    world.Name(0x86, 4, "wobble", SimWorld::kOwnGroup);
    world.Name(0x86, 5, "tilt", SimWorld::kSharedGroup);
    world.Name(0x81, 4, "wave", SimWorld::kOwnGroup);
    const auto describe = [&](const Node &node) { return world.DescribeOperands(node); };
    const auto object = [](int animation) {
        return Operands(0x69).Word(0, animation).Word(4, EdithWorld::kHelperTree).OwnerThenId(6, MyAttribute(11));
    };
    t.Equal("an object's own", describe(object(4)),
            "(anim id 4, name: wobble affecting my number, Private Event Tree: helper)");
    t.Equal("a shared one with options", describe(object(5).Byte(2, 9).Byte(10, 0x81)),
            "(anim id 5, name: S: tilt affecting my number, Private Event Tree: helper, Interruptible, Flipped, Flip "
            "Flag in Temp 3, Not Hurryable)");
    t.Equal("one there is not", describe(object(6).Byte(2, 4).Word(4, 0)),
            "(anim id in s.v. 6, name: ??? affecting my number, Private Event Tree: No Event Tree)");
    t.Equal("a Sim's", describe(Operands(0x6a).Word(0, 4).Byte(6, 0x81).OwnerThenId(9, Temp(0)).Byte(12, 1)),
            "(anim id 4 from Adult list, name: wave, Private Event Tree: No Event Tree ,IK Object temp 0, medium "
            "priority)");
    t.Equal("a Sim's of no list", describe(Operands(0x6a).Word(0, 5).Byte(2, 0x20).OwnerThenId(9, Temp(0)).Byte(12, 9)),
            "(anim id 5 from Object list, name: S: tilt, Private Event Tree: No Event Tree, Trans to Idle ,IK Object "
            "temp 0)");
    t.Equal("over the others",
            describe(Operands(0x6b).Word(0, 4).Byte(9, 0x80).OwnerThenId(6, Temp(0)).Byte(11, 2)),
            "(anim id 4 from Global list, name: wave affecting temp 0, Private Event Tree: No Event Tree, high "
            "priority)");
    const auto stop = [](int what) { return Operands(0x6c).Byte(7, what).OwnerThenId(3, Temp(0)); };
    t.Equal("stop them all", describe(stop(3)), "(All Animations affecting temp 0, Priority Any)");
    t.Equal("stop one", describe(stop(0).Word(0, 4).Byte(2, 0x40).Byte(6, 0x81).Byte(8, 2)),
            "(anim id 4 from Adult list, name: wave affecting temp 0, Stopping normal AND flipped anims, Priority "
            "Medium)");
}

void LooksAndLights(Test &t)
{
    NamedWorld world;
    world.Name(0x88, 2, "red paint", SimWorld::kOwnGroup);
    world.Name(0x87, 1, "handle", SimWorld::kOwnGroup);
    world.Name(0x8e, 0, "bulb", SimWorld::kOwnGroup);
    world.Name(0x8f, 0, "sparks", EdithWorld::kGlobalObjectsGroup);
    const auto describe = [&](const Node &node) { return world.DescribeOperands(node); };
    const auto material = [](int mesh, int flags) {
        return Operands(0x6d)
            .Word(0, 2)
            .Byte(2, flags)
            .Word(3, mesh)
            .OwnerThenId(5, MyAttribute(11))
            .OwnerThenId(8, Temp(1));
    };
    t.Equal("a material", describe(material(1, 0)),
            "(change Material, found in me, to: red paint, On Mesh Group: handle, affecting ID in my number)");
    t.Equal("over everything", describe(material(-1, 0)),
            "(change Material, found in me, to: red paint, over all model, affecting ID in my number)");
    t.Equal("another object's", describe(material(1, 9)),
            "(change Material, found in obj in temp 1, using material index 2, mesh found in obj in temp 1, using "
            "mesh group index 1, affecting ID in my number)");
    const Operands light = Operands(0x6f).OwnerThenId(2, Temp(0)).Word(5, 30).Byte(7, 80);
    t.Equal("a light", describe(light),
            "( Changing Light on object in temp 0, Targeting light bulb, Fading over a duration of  30 ticks, "
            "Intensity of  80 percent)");
    t.Equal("all lights", describe(Operands(light).Byte(8, 0xff).Byte(1, 3)),
            "( Changing Light on object in temp 0, Targeting all lights on Object, Fade duration in Temp 1, Intensity "
            "in Temp 0)");
    const Operands effect = Operands(0x70).Byte(0, 1).OwnerThenId(1, Temp(0)).Word(10, 1);
    t.Equal("an effect", describe(effect),
            "( Hard start effect on object in temp 0, Affecting sparks, of Slot Type Target,using slot number 0)");
    t.Equal("all effects", describe(Operands(effect).Byte(0, 9)), "( Hard stop ALL effects on object in temp 0)");
    const Operands look = Operands(0x6e).OwnerThenId(1, Temp(3)).Byte(4, 45).Byte(5, 20);
    t.Equal("look at something", describe(look),
            "(Private Event Tree: No Event Tree Targeting ID in temp 3 using default 3/4 height, turn towards speed "
            "of 90 degrees per second, turn away speed of 40 degrees per second)");
    t.Equal("stop looking", describe(Operands(look).Byte(0, 9).Byte(15, 1)),
            "(STOP, using turnTowardsSpeed in temp 1, using turnAwaySpeed in temp 2)");
}

void SoundsAndEvents(Test &t)
{
    NamedWorld world;
    const auto describe = [&](const Node &node) { return world.DescribeOperands(node); };
    t.Equal("a sound", describe(Operands(0x17).Word(0, 12)), "(Play Sound 12)");
    t.Equal("a sound with options", describe(Operands(0x17).Word(0, 12).Word(2, 512).Byte(4, 0x12).Byte(5, -3)),
            "(Play Sound 12, with stack obj as source, auto vary, sampled at 2.000000, volume -3)");
    t.Equal("the end of a sound", describe(Operands(0x17).Word(0, 12).Word(2, 512).Byte(4, 0x40)), "(Stop Sound 12)");
    t.Equal("an event", describe(Operands(0x23).Word(0, 30).Byte(3, 2).Byte(4, 1)),
            "(show stack obj, mid zoom, slow down, using timeout of 30)");
    t.Equal("an event in the middle", describe(Operands(0x23).Byte(4, 0x69)),
            "(show stack obj zoom, center, using timeout in temp 0)");
    t.Equal("the end of an event", describe(Operands(0x23)), "(un-show stack obj)");
    t.Equal("no more ways to walk", describe(Operands(0x72)), "(Pop all entries from Stack.)");
    t.Equal("one way less", describe(Operands(0x72).Word(0, 1)), "(Pop last entry from Stack.)");
    t.Equal("another way to walk", describe(Operands(0x72).Word(0, 4).Byte(2, 2)),
            "(Push group #3 onto Stack ,getting group from SemiGlobal.)");
}

} // namespace

Area EdithOperandTests()
{
    return {"What operands mean", {
        {"expressions", &Expressions},
        {"the simple ones", &SimpleOnes},
        {"named choices", &NamedChoices},
        {"Set To Next", &SetToNext},
        {"distances, directions and rays", &Distances},
        {"relationships and types", &RelationsAndTypes},
        {"money and needs", &MoneyAndNeeds},
        {"arrays", &Arrays},
        {"named trees, timers and pushes", &CallsAndTimers},
        {"places and slots", &Places},
        {"new objects and Sims", &NewObjects},
        {"dialogs", &Dialogs},
        {"inventories", &Inventories},
        {"animations", &Animations},
        {"materials, lights, effects and looks", &LooksAndLights},
        {"sounds, events and walking", &SoundsAndEvents},
    }};
}

} // namespace golden
