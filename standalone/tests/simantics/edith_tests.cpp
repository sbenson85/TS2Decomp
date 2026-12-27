// cEdithLanguage: what it knows of nodes without reading their operands, how it names variables and constants, and the
// descriptions of whole nodes and of calls between trees. The names in the expected texts are the made-up ones of
// edith_world.h.
#include "areas.h"
#include "edith_world.h"

namespace golden {
namespace {

std::string Number(int value)
{
    char text[16];
    std::snprintf(text, sizeof text, "%x ", value);
    return text;
}

// ---- questions about nodes ----

// The opcodes of the primitives for which `asks` answers true, with operands that are all zero.
template <class Asks> std::string Primitives(EdithWorld &world, Asks asks)
{
    std::string found;
    for (int opcode = 0; opcode < 0x80; ++opcode)
        if (asks(world.Put(Operands(static_cast<uint16_t>(opcode))))) found += Number(opcode);
    return found;
}

void SureNodes(Test &t)
{
    EdithWorld world;
    const auto isSure = [&](cITSBehaviorNode *node) { return world.mLanguage->CheckNode(node); };
    t.Equal("the primitives that cannot fail", Primitives(world, isSure),
            "0 1 7 8 b c f 11 16 17 1a 1d 21 22 23 24 30 31 32 69 6b 6c 6d 6f 70 72 73 75 76 79 7a ");
    t.Equal("a call of a tree can", isSure(world.Put(Operands(EdithWorld::kHelperTree))), false);

    // Those that may fail, by the operand that decides.
    const auto unsure = [&](uint16_t opcode, size_t offset, int last) {
        std::string found;
        for (int value = 0; value <= last; ++value)
            if (!isSure(world.Put(Operands(opcode).Byte(offset, value)))) found += Number(value);
        return found;
    };
    t.Equal("the engine's calls", unsure(0x01, 0, 0x4d), "4 5 6 7 29 2b 2e 2f 31 34 35 3b 3c 3d 43 44 45 46 47 4c 4d ");
    t.Equal("the comparisons", unsure(0x02, 5, 21), "0 1 2 8 b e f 10 11 ");
    t.Equal("turning", unsure(0x16, 0, 6), "1 2 3 ");
    t.Equal("input of the sub queue", unsure(0x11, 4, 3), "1 3 ");
    t.Equal("relationships", unsure(0x1a, 1, 4), "1 3 ");
    t.Equal("dialogs", unsure(0x24, 5, 10), "1 2 5 6 7 9 a ");
    t.Equal("a dialog that waits for nobody", isSure(world.Put(Operands(0x24).Byte(5, 1).Byte(7, 1))), true);
    t.Equal("searching an array", unsure(0x76, 1, 13), "a ");
}

void SlowNodes(Test &t)
{
    EdithWorld world;
    const auto isSlow = [&](cITSBehaviorNode *node) { return world.mLanguage->CanNodeTakeTime(node); };
    t.Equal("the primitives that take time", Primitives(world, isSlow), "0 11 14 16 1b 1c 1e 23 24 2d 6a 74 7d ");
    t.Equal("a call of a tree", isSlow(world.Put(Operands(EdithWorld::kHelperTree))), false);
}

// ---- constants in 16 bits ----

void PackedConstants(Test &t)
{
    EdithWorld world;
    cEdithLanguage &language = *world.mLanguage;
    const auto pack = [&](uint32_t table, int32_t index) {
        uint16_t id = 0;
        return language.EncodeBconConst(table, index, &id) ? Hex(id) : "none";
    };
    const auto unpack = [&](uint32_t id) {
        uint16_t table = 0;
        int32_t index = 0;
        return language.DecodeBconConst(id, &table, &index) ? Hex(table) + " " + std::to_string(index) : "none";
    };
    t.Equal("an own table", pack(0x1003, 5), "0x00000185");
    t.Equal("a shared table past 63", pack(0x2041, 2), "0x0000a082");
    t.Equal("the last of the last global table", pack(0x17f, 127), "0x0000dfff");
    t.Equal("a table too far", pack(0x180, 0), "none");
    t.Equal("an index too far", pack(0x1003, 128), "none");
    t.Equal("a table of no scope", pack(0x50, 0), "none");
    t.Equal("an own table back", unpack(0x0185), "0x00001003 5");
    t.Equal("the shared one back", unpack(0xa082), "0x00002041 2");
    t.Equal("the global one back", unpack(0xdfff), "0x0000017f 127");
    t.Equal("a scope that does not exist", unpack(0x6000), "none");

    const auto packTemp = [&](uint32_t table, uint32_t temp) {
        uint16_t id = 0;
        return language.EncodeBconTemp(table, temp, &id) ? Hex(id) : "none";
    };
    const auto unpackTemp = [&](uint32_t id) {
        uint16_t table = 0, temp = 0;
        return language.DecodeBconTemp(id, &table, &temp) ? Hex(table) + " " + std::to_string(temp) : "none";
    };
    t.Equal("an index in a temp", packTemp(0x1003, 6), "0x0000001e");
    t.Equal("of the last global table", packTemp(0x4ff, 7), "0x00005fff");
    t.Equal("of a table too far", packTemp(0x500, 0), "none");
    t.Equal("back", unpackTemp(0x001e), "0x00001003 6");
    t.Equal("the global one back, by temp", unpackTemp(0x5fff), "0x000004ff 7");
    t.Equal("a scope that does not exist, by temp", unpackTemp(0x8000), "none");
}

// ---- names ----

void ValueNames(Test &t)
{
    EdithWorld world;
    const auto sets = [&](uint32_t owner) {
        std::string found;
        for (int index = 0; index < 0x100; ++index)
            if (const uint32_t set = world.mLanguage->GetValueStringSet(owner, index, 0, 0))
                found += Number(index) + Number(static_cast<int>(set));
        return found;
    };
    const char *const object = "5 d0 8 8e d e5 22 200 28 d6 2a ca 2b cb 3f fb 45 fd 52 10e 62 205 67 e5 ";
    const char *const person = "1e b2 44 201 51 8f 54 206 9e 202 9f 204 ae ff e2 2bd e3 2be ";
    const char *const definition = "27 cd 28 ce d2 89 ";
    for (const uint32_t owner : {3u, 4u}) t.Equal("an object's data " + std::to_string(owner), sets(owner), object);
    for (const uint32_t owner : {0x12u, 0x13u, 0x1eu, 0x20u})
        t.Equal("a Sim's data " + std::to_string(owner), sets(owner), person);
    for (const uint32_t owner : {0x15u, 0x26u, 0x33u})
        t.Equal("a definition's data " + std::to_string(owner), sets(owner), definition);
    t.Equal("global data", sets(6), "14 89 ");
    t.Equal("temps", sets(8), "");
}

void PrimitiveNames(Test &t)
{
    EdithWorld world;
    world.NameOwnersAndPrimitives();
    world.Name(0x9d, 2, "a check");
    cRZString text;
    world.mLanguage->GetPrimitiveName(0x1f, &text);
    t.Equal("a primitive", std::string(text.ToChar()), "Step");
    world.mLanguage->GetPrimitiveName(0x40, &text);
    t.Equal("one without a name", std::string(text.ToChar()), "unknown");
    world.mLanguage->GetTreeTypeName(2, &text);
    t.Equal("a type of tree", std::string(text.ToChar()), "a check");
    world.mLanguage->GetTreeTypeName(3, &text);
    t.Equal("a type without a name", std::string(text.ToChar()), "unknown");
}

void WhatANodeRuns(Test &t)
{
    EdithWorld world;
    world.NameOwnersAndPrimitives();
    const auto runs = [&](const Node &node) {
        cRZString text("before");
        world.mLanguage->DescribePrimitive(world.mToyBehavior.get(), EdithWorld::kTree, world.Put(node), &text);
        return std::string(text.ToChar());
    };
    t.Equal("without names for the scopes", runs(Operands(EdithWorld::kHelperTree)), "\"0\"");
    world.Name(0x80, 0, "own ");
    world.Name(0x80, 1, "everybody's ");
    world.Name(0x80, 2, "shared ");
    t.Equal("an own tree", runs(Operands(EdithWorld::kHelperTree)), "own ");
    t.Equal("a global tree", runs(Operands(0x100)), "everybody's ");
    t.Equal("a shared tree", runs(Operands(0x2000)), "shared ");
    t.Equal("a primitive", runs(Operands(0x08)), "Roll");
    t.Equal("an expression", runs(Operands(0x02)), "before");
    t.Equal("a script", runs(Operands(0x7e)), "Global Script:");
    t.Equal("an own script", runs(Operands(0x7e).Byte(4, 2)), "Private Script:");
    t.Equal("a shared script", runs(Operands(0x7e).Byte(4, 4)), "Semi-Global Script:");
}

void Variables(Test &t)
{
    EdithWorld world;
    t.Equal("nothing has a name", world.DescribeVariable(8, 3), "a owner 8 3");
    t.Equal("a number", world.DescribeVariable(7, -5), "a -5");
    world.NameOwnersAndPrimitives();
    t.Equal("a temp", world.DescribeVariable(8, 3), "a temp 3");
    t.Equal("only its number", world.DescribeVariable(8, 3, true), "a 3");
    t.Equal("data with a name", world.DescribeVariable(3, 8), "a my looks");
    t.Equal("only its name", world.DescribeVariable(4, 8, true), "a looks");
    t.Equal("data without one", world.DescribeVariable(4, 9), "a its 9");

    // Which set names the variables of which owner.
    constexpr uint32_t kSets = EdithWorld::kSetsGroup, kOwn = SimWorld::kOwnGroup, kShared = SimWorld::kSharedGroup;
    const struct {
        uint32_t set, group;
        std::vector<uint32_t> owners;
    } names[] = {
        {0x81, kSets, {0x06}},
        {0x86, kSets, {0x0c, 0x0e, 0x0f, 0x1c, 0x1d}},
        {0x8d, kSets, {0x03, 0x04}},
        {0xc8, kSets, {0x12, 0x13, 0x20}},
        {0xcc, kSets, {0x15, 0x26, 0x33}},
        {0xdb, kSets, {0x17}},
        {0xdd, kSets, {0x18}},
        {0xf3, kSets, {0x21}},
        {0xf5, kSets, {0x23}},
        {0xf9, kSets, {0x22}},
        {0xfc, kSets, {0x27, 0x28}},
        {0x100, kOwn, {0x00, 0x01}},
        {0x100, kShared, {0x02, 0x05}},
        {0x103, kOwn, {0x24, 0x25}},
        {0x118, kOwn, {0x29, 0x2a, 0x2b, 0x2c, 0x2d, 0x2e}},
    };
    for (const auto &source : names)
        world.Name(source.set, 40, (Hex(source.set) + Hex(source.group)).c_str(), source.group);
    for (const auto &source : names)
        for (const uint32_t owner : source.owners)
            t.Equal("of owner " + std::to_string(owner), world.DescribeVariable(owner, 40, true),
                    "a " + Hex(source.set) + Hex(source.group));
}

// "My" data can be that of another object than the one whose trees are read, and so can the stack object's.
void DescribedObjects(Test &t)
{
    EdithWorld world;
    constexpr uint32_t kLampGroup = 0x7f0d0010, kSofaGroup = 0x7f0d0011;
    const auto lamp = SimWorld::MakeBehavior(*world.mLanguage, kLampGroup);
    const auto sofa = SimWorld::MakeBehavior(*world.mLanguage, kSofaGroup, SimWorld::kSharedGroup);
    world.AddDefinition(0x501, "lamp").mBehavior = lamp.get();
    world.AddDefinition(0x502, "sofa").mBehavior = sofa.get();
    world.Name(0x100, 0, "price", SimWorld::kOwnGroup);
    world.Name(0x100, 0, "brightness", kLampGroup);
    world.Name(0x100, 0, "softness", kSofaGroup);
    world.Name(0x100, 0, "age", SimWorld::kSharedGroup);
    const auto attributes = [&] {
        std::string text;
        for (const uint32_t owner : {0, 1, 2, 5}) text += world.DescribeVariable(owner, 0, true).substr(2) + " ";
        return text;
    };
    t.Equal("of the trees' own object", attributes(), "price price age age ");
    world.mLanguage->SetDescribedObject(0x501);
    t.Equal("mine are the lamp's", attributes(), "brightness price 0 age ");
    world.mLanguage->SetDescribedStackObject(0x502);
    t.Equal("the others are the sofa's", attributes(), "brightness softness 0 age ");
    world.mLanguage->SetDescribedObject(0x502);
    t.Equal("both the sofa's", attributes(), "softness softness age age ");
    world.mLanguage->SetDescribedObject(0x999);
    world.mLanguage->SetDescribedStackObject(0);
    t.Equal("none again", attributes(), "price price age age ");
}

void ParametersAndConstants(Test &t)
{
    EdithWorld world;
    world.NameOwnersAndPrimitives();
    t.Equal("a parameter without names", world.DescribeVariable(9, 1), "a argument 1");
    world.NameVariables(EdithWorld::kTree, {"count", "who"}, {"sum"});
    t.Equal("a parameter", world.DescribeVariable(9, 1), "a who");
    t.Equal("a local", world.DescribeVariable(25, 0), "a sum");
    t.Equal("a parameter past the names", world.DescribeVariable(9, 2), "a argument 2");
    t.Equal("a local past the names", world.DescribeVariable(25, 1, true), "a 1");

    world.AddConstants(0x1003, "speeds", {{"slow", 5}, {"back", -20}});
    t.Equal("a constant", world.DescribeVariable(26, 0x180), "a #speeds slow (5)");
    t.Equal("the next", world.DescribeVariable(26, 0x181), "a #speeds back (-20)");
    t.Equal("one the table does not have", world.DescribeVariable(26, 0x182), "a #speeds 2");
    t.Equal("of a table there is not", world.DescribeVariable(26, 0x200), "a constant 512");
    t.Equal("the index in a temp", world.DescribeVariable(0x2f, 0x1e), "a #speeds of Temp 6");
    t.Equal("of a table there is not, by temp", world.DescribeVariable(0x2f, 0x22), "a owner 47 34");
}

// ---- whole nodes ----

void WholeNodes(Test &t)
{
    EdithWorld world;
    world.NameOwnersAndPrimitives();
    world.Name(0x80, 0, "own ");
    world.Name(0x88, kExprAssign, "becomes");
    const Node roll = Operands(0x08).Word(0, 1).Word(2, 8).Word(4, 6).Word(6, 7);
    t.Equal("a primitive", world.Describe(roll), "Roll (temp 1:=random from 0 to <6)");
    t.Equal("an expression", world.Describe(Expression(Temp(0), kExprAssign, Literal(5), kTrue)), "temp 0 becomes 5");
    const Node unset = Operands(0x08).Dword(0, 0xffffffff).Dword(4, 0xffffffff);
    t.Equal("operands never set", world.Describe(unset), "Roll ");
    t.Equal("a tree nobody named the parameters of", world.Describe(Operands(EdithWorld::kHelperTree)), "own helper ");

    cTSBehaviorTree &helper = *world.mSystem.mTrees[EdithWorld::kHelperTree];
    helper.SetFlags(8);
    t.Equal("a tree whose results are kept", world.Describe(Operands(EdithWorld::kHelperTree)),
            "own helper  [Cacheable]");
    helper.SetFlags(0x18);
    helper.SetCacheFlags(0x85);
    t.Equal("by some temps", world.Describe(Operands(EdithWorld::kHelperTree)),
            "own helper  [Cacheable. Ignore stack object in cache key. Temps: 0 2 7]");
    helper.SetFlags(0x10);
    t.Equal("not kept", world.Describe(Operands(EdithWorld::kHelperTree)), "own helper ");

    world.mLanguage->SetObject(nullptr);
    t.Equal("without an object", world.Describe(roll), "Roll ");
    t.True("no object is bound", world.mLanguage->GetObjectSelector() == nullptr);
}

void TreeCalls(Test &t)
{
    EdithWorld world;
    world.NameOwnersAndPrimitives();
    world.Name(0x80, 3, "the temps");
    const auto numbers = [](int from) {
        Operands call(EdithWorld::kHelperTree);
        for (int i = 0; i < 4; ++i) call.Word(2 * i, from + 10 * i);
        return call;
    };
    const Node temps = Operands(EdithWorld::kHelperTree).Dword(0, 0xffffffff).Dword(4, 0xffffffff).Byte(12, 0xff);
    cTSTreeProperties &names = world.NameVariables(EdithWorld::kHelperTree, {"count", "who", "where"});
    t.Equal("numbers", world.DescribeOperands(numbers(10)), "(with count=10, who=20, where=30)");
    names.SetParameterFlag(1, 0);
    t.Equal("a hidden parameter", world.DescribeOperands(numbers(10)), "(with count=10, where=30)");
    const Node variables = Call(EdithWorld::kHelperTree, {Temp(2), Literal(0), Literal(7)}, kTrue, kFalse);
    t.Equal("variables", world.DescribeOperands(variables), "(with count=temp 2, where=7)");
    t.Equal("variables in an old tree are numbers", world.DescribeOperands(variables, static_cast<int16_t>(0x8002)),
            "(with count=520, where=0)");
    t.Equal("the caller's own", world.DescribeOperands(numbers(10).Byte(12, 2)),
            "(with count=original param 0, where=original param 2)");
    // ORIGINAL-BUG: the parameter's name stands there twice.
    t.Equal("the temps", world.DescribeOperands(temps), "(with count=counttemp 0, where=wheretemp 2)");
    names.SetParameterFlag(0, 0);
    names.SetParameterFlag(2, 0);
    t.Equal("all are hidden", world.DescribeOperands(numbers(10)), "");

    // Only four numbers are in the node; after the eighth parameter it ends.
    world.NameVariables(EdithWorld::kHelperTree, {"a", "b", "c", "d", "e", "f", "g", "h", "i"});
    t.Equal("nine parameters", world.DescribeOperands(numbers(1)), "(with a=1, b=11, c=21, d=31, e=, f=, g=, h=)");

    world.NameVariables(EdithWorld::kHelperTree, {}).InitializeParameters();
    t.Equal("parameters nobody named", world.DescribeOperands(numbers(-1)), "(stack -1, 9, 19, 29)");
    t.Equal("the temps, nobody named them", world.DescribeOperands(temps), "(the temps)");
    t.Equal("a primitive it does not know", world.DescribeOperands(Operands(0x34).Word(0, 1).Word(6, -4)),
            "(params 1, 0, 0, -4)");
}

} // namespace

Area EdithTests()
{
    return {"The language of nodes", {
        {"nodes that cannot fail", &SureNodes},
        {"nodes that take time", &SlowNodes},
        {"constants packed into an operand", &PackedConstants},
        {"which variables have named values", &ValueNames},
        {"names of primitives and tree types", &PrimitiveNames},
        {"what a node runs", &WhatANodeRuns},
        {"names of variables", &Variables},
        {"variables of described objects", &DescribedObjects},
        {"parameters, locals and constants", &ParametersAndConstants},
        {"whole nodes", &WholeNodes},
        {"calls of trees", &TreeCalls},
    }};
}

} // namespace golden
