// The SimAntics interpreter: behavior trees made here are written to a package by our own classes, loaded again as the
// game loads its own, and run by the interpreter. bhav_run_env.h supplies the world around it (objects, services).
#include "harness.h"
#include "package.h"
#include "tree_bytes.h"

#include "bhav_run_env.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>

// Caches of services this environment stands in for (as standalone/bhav_run.cpp has them).
TS2_OWNED_STATIC(void *, 10cc288);   // standalone/owned_statics.cpp
TS2_OWNED_STATIC(void *, 10cc290){}; // GetCachedSingletonC
TS2_OWNED_STATIC(void *, 10f51b4){}; // GetCachedSoundProbe

namespace golden {
namespace {

using bhavrun::BhavObject;
using bhavrun::BhavRuntime;

// ---- making trees ----

constexpr uint16_t kTrue = 0xfffd, kFalse = 0xfffe, kNoTarget = 0xfffc; // the targets that end a tree

// The operand owners the tests use, with their numbers in the files.
enum Owner : uint8_t {
    kMyAttribute = 3,
    kStackObjectAttribute = 4,
    kLiteral = 7,
    kTemp = 8,
    kParam = 9,
    kStackObjectId = 10,
    kTempByTemp = 11, // the Temp that Temp[id] names
    kLocal = 25,
    kConstant = 26,
};

struct Operand {
    Owner owner;
    int16_t id;
};
Operand Literal(int value) { return {kLiteral, static_cast<int16_t>(value)}; }
Operand Temp(int index) { return {kTemp, static_cast<int16_t>(index)}; }
Operand Param(int index) { return {kParam, static_cast<int16_t>(index)}; }
Operand Local(int index) { return {kLocal, static_cast<int16_t>(index)}; }
// Entry `index` of a constant table: tables from 0x100 are global, from 0x1000 private.
Operand Constant(int table, int index)
{
    const int scope = table < 0x1000 ? 0x4000 : 0;
    return {kConstant, static_cast<int16_t>(scope | (table & 0x7f) << 7 | index)};
}

struct Node {
    uint16_t opcode;
    XPrimParam param;
    uint16_t onTrue, onFalse;
};

void PutWord(XPrimParam &param, size_t offset, int value)
{
    const auto word = static_cast<int16_t>(value);
    std::memcpy(&param.mData[offset], &word, sizeof word);
}

Node Expression(Operand lhs, ExpressionOperator op, Operand rhs, uint16_t onTrue, uint16_t onFalse = kFalse)
{
    Node node{2, {}, onTrue, onFalse};
    PutWord(node.param, 0, lhs.id);
    PutWord(node.param, 2, rhs.id);
    node.param.mData[5] = op;
    node.param.mData[6] = lhs.owner;
    node.param.mData[7] = rhs.owner;
    return node;
}

Node Random(Operand destination, Operand bound, uint16_t onTrue)
{
    Node node{8, {}, onTrue, kFalse};
    PutWord(node.param, 0, destination.id);
    PutWord(node.param, 2, destination.owner);
    PutWord(node.param, 4, bound.id);
    PutWord(node.param, 6, bound.owner);
    return node;
}

// Waits as many ticks as the parameter says.
Node Idle(int parameter, uint16_t onTrue)
{
    Node node{0, {}, onTrue, kFalse};
    PutWord(node.param, 0, parameter);
    return node;
}

// Calls of another tree, with its arguments written in the node, read from operands, or the caller's own.
Node CallWithNumbers(uint16_t tree, std::array<int, 4> numbers, uint16_t onTrue, uint16_t onFalse)
{
    Node node{tree, {}, onTrue, onFalse};
    for (size_t i = 0; i < numbers.size(); ++i) PutWord(node.param, i * 2, numbers[i]);
    return node;
}
Node CallWithOperands(uint16_t tree, std::vector<Operand> operands, uint16_t onTrue, uint16_t onFalse)
{
    Node node{tree, {}, onTrue, onFalse};
    operands.resize(4, Literal(0));
    for (size_t i = 0; i < operands.size(); ++i) {
        node.param.mData[i * 3] = operands[i].owner;
        PutWord(node.param, i * 3 + 1, operands[i].id);
    }
    node.param.mData[12] = 1;
    return node;
}
Node CallWithOwnParams(uint16_t tree, uint16_t onTrue, uint16_t onFalse)
{
    Node node{tree, {}, onTrue, onFalse};
    node.param.mData[12] = 2;
    return node;
}

TreePointer MakeTree(const char *name, uint8_t params, uint8_t locals, const std::vector<Node> &nodes)
{
    TreePointer tree = NewTree();
    const cRZString text(name);
    tree->SetName(text.AsInterface());
    tree->SetArgCount(params);
    tree->SetLocalCount(locals);
    for (const Node &node : nodes) tree->AddNode(node.opcode, node.onTrue, node.onFalse, &node.param);
    return tree;
}

// ---- running them ----

constexpr uint32_t kPrivateGroup = 0x7f0d0001;

// A package of trees and constants, and the interpreter's world on it.
class World {
public:
    World() : mFile(".package") {}
    ~World()
    {
        if (mBehavior) mBehavior->Release();
        mRuntime.Shutdown();
        ts2_rva_10cc288 = nullptr;
        ts2_rva_10cc290 = nullptr;
        ts2_rva_10f51b4 = nullptr;
    }
    World(const World &) = delete;
    World &operator=(const World &) = delete;

    // Trees and constants from 0x1000 are the object's own; the others are everybody's.
    void AddTree(uint16_t id, const char *name, uint8_t params, uint8_t locals, const std::vector<Node> &nodes)
    {
        mRecords.push_back({Key(bhavrun::kTypeBhav, id), TreeBytes(*MakeTree(name, params, locals, nodes))});
    }
    void AddConstants(uint16_t id, const std::vector<int16_t> &values)
    {
        std::vector<uint8_t> bytes(64); // the name, empty
        const auto append = [&bytes](int value) {
            bytes.push_back(static_cast<uint8_t>(value));
            bytes.push_back(static_cast<uint8_t>(value >> 8));
        };
        append(static_cast<int>(values.size()));
        for (const int16_t value : values) append(value);
        mRecords.push_back({Key(bhavrun::kTypeBcon, id), bytes});
    }

    bool Start(Test &t)
    {
        {
            const Package package(mFile.Path(), Package::Access::kWrite);
            for (const Record &record : mRecords)
                if (!t.True("write a record", package.Write(record.key, record.bytes))) return false;
        }
        if (!t.True("start on the package", mRuntime.Start(mFile.Path()))) return false;
        mBehavior = mRuntime.MakeBehavior(kPrivateGroup, "Test object");
        return true;
    }

    BhavRuntime &Runtime() { return mRuntime; }
    ifaces::TreeOwner *Behavior() { return As<ifaces::TreeOwner>(mBehavior); }

private:
    struct Record {
        cGZPersistResourceKey key;
        std::vector<uint8_t> bytes;
    };

    static cGZPersistResourceKey Key(uint32_t type, uint16_t id)
    {
        return {type, id < 0x1000 ? bhavrun::kGroupGlobal : kPrivateGroup, id, 0};
    }

    TemporaryFile mFile;
    std::vector<Record> mRecords;
    BhavRuntime mRuntime;
    cTSBehavior *mBehavior = nullptr;
};

// An object that runs trees (id 1) and the one its trees work on (id 2).
class Actor {
public:
    explicit Actor(World &world)
        : mWorld(world), mScope(world.Runtime().ObjectTable()), mSelf(1, &world.Runtime().ObjectTable()),
          mOther(2, &world.Runtime().ObjectTable())
    {
        world.Runtime().ObjectTable().Register(1, &mSelf);
        world.Runtime().ObjectTable().Register(2, &mOther);
    }

    // Runs a tree to its end; answers what it returned.
    bool Call(uint16_t tree, std::array<int, 4> params = {})
    {
        uint16_t words[8] = {};
        for (size_t i = 0; i < params.size(); ++i) words[i] = static_cast<uint16_t>(params[i]);
        mSelf.mTreeSim.ClearErrorCode();
        mSelf.mTreeSim.ResetStats();
        return mSelf.mTreeSim.CallTree(mWorld.Behavior(), mOther.mObjectId, tree, mSelf.mObjectId, 0, words, 0, 0) != 0;
    }
    uint16_t Error() { return mSelf.mTreeSim.GetErrorCode(); }
    uint32_t PrimitivesRun() const { return mSelf.mTreeSim.mPrimitivesRun; }
    int32_t DeepestStack() const { return mSelf.mTreeSim.mMaxDepthSeen; }

    BhavObject &Self() { return mSelf; }
    BhavObject &Other() { return mOther; }
    int16_t Temp(size_t index) const { return mSelf.mTemps[index]; }

private:
    World &mWorld;
    bhavrun::ObjectTableScope mScope;
    BhavObject mSelf, mOther;
};

void Loops(Test &t)
{
    World world;
    // Temp 0 = 1 + 2 + ... + Param 0.
    world.AddTree(0x100, "Sum", 1, 2,
                  {Expression(Local(0), kExprAssign, Literal(0), 1),
                   Expression(Local(1), kExprAssign, Param(0), 2),
                   Expression(Local(1), kExprGreater, Literal(0), 3, 5),
                   Expression(Local(0), kExprAdd, Local(1), 4),
                   Expression(Local(1), kExprSubtract, Literal(1), 2),
                   Expression(Temp(0), kExprAssign, Local(0), kTrue)});
    if (!world.Start(t)) return;
    Actor actor(world);
    struct Case {
        int count, sum;
    };
    for (const Case &c : {Case{10, 55}, Case{1, 1}, Case{0, 0}, Case{-5, 0}, Case{255, 32640}, Case{256, -32640}}) {
        const std::string name = "1 to " + std::to_string(c.count) + ": ";
        t.Equal(name + "returns", actor.Call(0x100, {c.count}), true);
        t.Equal(name + "the error", actor.Error(), 0);
        t.Equal(name + "Temp 0", actor.Temp(0), c.sum);
        t.Equal(name + "primitives run", actor.PrimitivesRun(), 4 + 3 * std::max(c.count, 0));
    }
}

void Operators(Test &t)
{
    constexpr uint16_t kFirstTree = 0x200; // one tree for each operator: Temp 0 = Param 0, then Temp 0 <op> Param 1
    World world;
    for (uint16_t op = 0; op <= kExprCount; ++op) {
        world.AddTree(static_cast<uint16_t>(kFirstTree + op), "Operator", 2, 0,
                      {Expression(Temp(0), kExprAssign, Param(0), 1),
                       Expression(Temp(0), static_cast<ExpressionOperator>(op), Param(1), kTrue, kFalse)});
    }
    // The operator on two pairs of words: Temps 4 and 5 = Temps 0 and 1.
    world.AddTree(0x300, "Copy two", 2, 0,
                  {Expression(Temp(0), kExprAssign, Param(0), 1), Expression(Temp(1), kExprAssign, Param(1), 2),
                   Expression(Temp(4), kExprCopyTwo, Temp(0), kTrue)});
    if (!world.Start(t)) return;

    struct Case {
        ExpressionOperator op;
        int lhs, rhs;
        bool returns;
        int result;
        uint16_t error;
    };
    constexpr uint16_t kBadOperator = 1, kBadBit = 0xd, kDivisionByZero = 0x26;
    const Case cases[] = {
        {kExprGreater, 5, 4, true, 5, 0},
        {kExprGreater, 5, 5, false, 5, 0},
        {kExprLess, -5, 4, true, -5, 0},
        {kExprLess, 4, 4, false, 4, 0},
        {kExprEqual, -1, 65535, true, -1, 0},
        {kExprEqual, 1, 2, false, 1, 0},
        {kExprGreaterEqual, 5, 5, true, 5, 0},
        {kExprGreaterEqual, 4, 5, false, 4, 0},
        {kExprLessEqual, 5, 5, true, 5, 0},
        {kExprLessEqual, 6, 5, false, 6, 0},
        {kExprNotEqual, 5, 4, true, 5, 0},
        {kExprNotEqual, 5, 5, false, 5, 0},
        {kExprAdd, 32767, 1, true, -32768, 0},
        {kExprSubtract, 3, 10, true, -7, 0},
        {kExprAssign, 3, -10, true, -10, 0},
        {kExprMultiply, 300, 300, true, 24464, 0},
        {kExprDivide, -7, 2, true, -3, 0},
        {kExprDivide, 7, 0, false, 7, kDivisionByZero},
        {kExprModulo, -7, 4, true, 3, 0},
        {kExprModulo, 7, -4, true, 3, 0},
        {kExprModulo, 7, 0, false, 7, kDivisionByZero},
        {kExprTestBit, 4, 3, true, 4, 0}, // bits count from 1
        {kExprTestBit, 4, 2, false, 4, 0},
        {kExprTestBit, 4, 17, false, 4, kBadBit},
        {kExprSetBit, 1, 16, true, -32767, 0},
        {kExprClearBit, 7, 2, true, 5, 0},
        {kExprAnd, 12, 10, true, 8, 0},
        {kExprOr, 12, 10, true, 14, 0},
        {kExprXor, 12, 10, true, 6, 0},
        {kExprIncrementLess, 3, 5, true, 4, 0},
        {kExprIncrementLess, 4, 5, false, 5, 0},
        {kExprDecrementGreater, 3, 1, true, 2, 0},
        {kExprDecrementGreater, 2, 1, false, 1, 0},
        {kExprAssignAbs, 0, -12, true, 12, 0},
        {kExprCount, 1, 1, false, 1, kBadOperator},
    };
    for (const Case &c : cases) {
        const std::string name = "operator " + std::to_string(c.op) + " on " + std::to_string(c.lhs) + " and " +
                                 std::to_string(c.rhs) + ": ";
        Actor actor(world);
        t.Equal(name + "returns", actor.Call(static_cast<uint16_t>(kFirstTree + c.op), {c.lhs, c.rhs}), c.returns);
        t.Equal(name + "the error", Hex(actor.Error()), Hex(c.error));
        t.Equal(name + "Temp 0", actor.Temp(0), c.result);
    }

    Actor actor(world);
    t.Equal("copy two: returns", actor.Call(0x300, {-3, 14}), true);
    t.Equal("copy two: the first", actor.Temp(4), -3);
    t.Equal("copy two: the second", actor.Temp(5), 14);
}

void Operands(Test &t)
{
    World world;
    world.AddConstants(0x101, {11, 22, 33});
    world.AddConstants(0x1000, {-7, 700});
    // Moves values between the owners.
    world.AddTree(0x100, "Attributes", 1, 1,
                  {Expression({kMyAttribute, 5}, kExprAssign, Param(0), 1),
                   Expression({kStackObjectAttribute, 6}, kExprAssign, {kMyAttribute, 5}, 2),
                   Expression({kStackObjectAttribute, 6}, kExprAdd, Literal(1000), 3),
                   Expression(Temp(1), kExprAssign, {kStackObjectAttribute, 6}, 4),
                   Expression(Temp(2), kExprAssign, {kStackObjectId, 0}, 5),
                   Expression(Temp(3), kExprAssign, Literal(5), 6),
                   Expression({kTempByTemp, 3}, kExprAssign, Literal(99), 7), // Temp 3 is 5: writes Temp 5
                   Expression({kStackObjectId, 0}, kExprAssign, Literal(1), 8),
                   Expression(Temp(4), kExprAssign, {kStackObjectAttribute, 5}, kTrue)}); // now its own attribute
    world.AddTree(0x1001, "Constants", 0, 0,
                  {Expression(Temp(0), kExprAssign, Constant(0x101, 2), 1),
                   Expression(Temp(1), kExprAssign, Constant(0x1000, 0), 2),
                   Expression(Temp(1), kExprAdd, Constant(0x1000, 1), kTrue)});
    if (!world.Start(t)) return;

    Actor actor(world);
    t.Equal("Attributes returns", actor.Call(0x100, {42}), true);
    t.Equal("Attributes, the error", actor.Error(), 0);
    t.Equal("my attribute 5", actor.Self().mAttributes[5], 42);
    t.Equal("the stack object's attribute 6", actor.Other().mAttributes[6], 1042);
    const int temps[] = {0, 1042, 2, 5, 42, 99, 0, 0};
    for (size_t i = 0; i < 8; ++i) t.Equal("Temp " + std::to_string(i), actor.Temp(i), temps[i]);

    t.Equal("Constants returns", actor.Call(0x1001), true);
    t.Equal("Constants, the error", actor.Error(), 0);
    t.Equal("a global constant", actor.Temp(0), 33);
    t.Equal("the private constants", actor.Temp(1), 693);
}

void Calls(Test &t)
{
    World world;
    // Temp 0 = Param 0 factorial.
    world.AddTree(0x101, "Factorial", 1, 1,
                  {Expression(Param(0), kExprGreater, Literal(1), 2, 1),
                   Expression(Temp(0), kExprAssign, Literal(1), kTrue),
                   Expression(Local(0), kExprAssign, Param(0), 3),
                   Expression(Local(0), kExprSubtract, Literal(1), 4),
                   CallWithOperands(0x101, {Local(0)}, 5, kNoTarget),
                   Expression(Temp(0), kExprMultiply, Param(0), kTrue)});
    // Temp 0 = its four parameters in one number; returns whether the first is above 4.
    world.AddTree(0x102, "Digits", 4, 0,
                  {Expression(Temp(0), kExprAssign, Param(0), 1),
                   Expression(Temp(0), kExprMultiply, Literal(10), 2), Expression(Temp(0), kExprAdd, Param(1), 3),
                   Expression(Temp(0), kExprMultiply, Literal(10), 4), Expression(Temp(0), kExprAdd, Param(2), 5),
                   Expression(Temp(0), kExprMultiply, Literal(10), 6), Expression(Temp(0), kExprAdd, Param(3), 7),
                   Expression(Param(0), kExprGreater, Literal(4), kTrue, kFalse)});
    // The three ways to pass arguments, into Temps 1 to 3, with both of the calls' targets.
    world.AddTree(0x1000, "Caller", 4, 1,
                  {CallWithNumbers(0x102, {1, 2, 3, 4}, kNoTarget, 1),
                   Expression(Temp(1), kExprAssign, Temp(0), 2),
                   Expression(Local(0), kExprAssign, Literal(9), 3),
                   CallWithOperands(0x102, {Local(0), Param(3), Literal(5), Param(0)}, 4, kNoTarget),
                   Expression(Temp(2), kExprAssign, Temp(0), 5),
                   CallWithOwnParams(0x102, 6, kNoTarget),
                   Expression(Temp(3), kExprAssign, Temp(0), 7),
                   Expression(Temp(3), kExprEqual, Literal(0), kTrue, kFalse)});
    if (!world.Start(t)) return;

    Actor actor(world);
    struct Case {
        int number, factorial;
        uint32_t primitives;
        int32_t frames; // with the bottom frame, which has no tree
    };
    for (const Case &c : {Case{1, 1, 2, 2}, Case{5, 120, 18, 6}, Case{7, 5040, 26, 8}, Case{8, -25216, 30, 9}}) {
        const std::string name = "factorial of " + std::to_string(c.number) + ": ";
        t.Equal(name + "returns", actor.Call(0x101, {c.number}), true);
        t.Equal(name + "the error", actor.Error(), 0);
        t.Equal(name + "Temp 0", actor.Temp(0), c.factorial);
        t.Equal(name + "primitives run", actor.PrimitivesRun(), c.primitives);
        t.Equal(name + "frames on the stack", actor.DeepestStack(), c.frames);
    }

    t.Equal("Caller returns", actor.Call(0x1000, {6, 7, 8, 3}), false);
    t.Equal("Caller, the error", actor.Error(), 0);
    t.Equal("arguments in the node", actor.Temp(1), 1234);
    t.Equal("arguments from operands", actor.Temp(2), 9356);
    t.Equal("the caller's own arguments", actor.Temp(3), 6783);
}

void Randomness(Test &t)
{
    World world;
    world.AddTree(0x100, "Die", 1, 0, {Random(Temp(0), Param(0), kTrue)});
    if (!world.Start(t)) return;
    Actor actor(world);
    world.Runtime().ServiceC().SeedRandom(77);
    // cRZRandom's numbers for this seed, computed by a separate program.
    for (const int value : {0, 3, 1, 5, 0, 1, 2, 4, 3, 0, 4, 1}) {
        t.Equal("Random returns", actor.Call(0x100, {6}), true);
        t.Equal("Random below 6", actor.Temp(0), value);
    }
}

void Errors(Test &t)
{
    constexpr uint16_t kNoSuchTree = 0x7ff, kEndlessLoop = 0x102;
    World world;
    world.AddTree(0x100, "Missing tree", 0, 0, {CallWithNumbers(kNoSuchTree, {}, kTrue, kFalse)});
    world.AddTree(0x101, "No target", 0, 0, {Expression(Temp(0), kExprAssign, Literal(1), kNoTarget)});
    world.AddTree(kEndlessLoop, "Endless loop", 0, 0, {Expression(Temp(0), kExprAdd, Literal(1), 0)});
    world.AddTree(0x103, "Endless recursion", 0, 0, {CallWithNumbers(0x103, {}, kTrue, kFalse)});
    world.AddTree(0x104, "Bad Temp", 0, 0, {Expression(Temp(8), kExprAssign, Literal(1), kTrue)});
    world.AddTree(0x105, "Bad Local", 0, 2, {Expression(Local(2), kExprAssign, Literal(1), kTrue)});
    world.AddTree(0x106, "Bad Param", 1, 0, {Expression(Temp(0), kExprAssign, Param(1), kTrue)});
    world.AddTree(0x107, "Write to a number", 0, 0, {Expression(Literal(3), kExprAssign, Literal(1), kTrue)});
    world.AddTree(0x108, "Bad owner", 0, 0, {Expression({static_cast<Owner>(200), 0}, kExprAssign, Literal(1), kTrue)});
    world.AddTree(0x109, "Error in a called tree", 0, 0, {CallWithNumbers(0x104, {}, kTrue, kFalse)});
    world.AddTree(0x10a, "Waits", 1, 0, {Idle(0, kTrue)});
    if (!world.Start(t)) return;

    struct Case {
        uint16_t tree;
        const char *name;
        uint16_t error;
    };
    const Case cases[] = {
        {0x100, "a call of a missing tree", 0x11},
        {0x101, "a node without a target", 0x44c},
        {kEndlessLoop, "an endless loop", 0x44d},
        {0x103, "an endless recursion", 0x3e8},
        {0x104, "a Temp that does not exist", 2},
        {0x105, "a Local that does not exist", 8},
        {0x106, "a Param that does not exist", 8},
        {0x107, "a write to a number", 0x13},
        {0x108, "an owner that does not exist", 9},
        {0x109, "an error in a called tree", 2},
        {0x10a, "a wait in a tree that must finish", 0x451},
    };
    for (const Case &c : cases) {
        Actor actor(world);
        t.Equal(std::string(c.name) + ": returns", actor.Call(c.tree, {3}), false);
        t.Equal(std::string(c.name) + ": the error", Hex(actor.Error()), Hex(c.error));
        if (c.tree == kEndlessLoop) t.Equal("the endless loop's steps", actor.PrimitivesRun(), 99999);
    }
}

// Steps a tree as the game does each tick: until it waits or ends.
class Ticker {
public:
    Ticker(World &world, Actor &actor, uint16_t tree, int param) : mSim(actor.Self().mTreeSim)
    {
        // The bottom frame has no tree: the run is over when it is on top again.
        void *made = nullptr;
        mSim.NewFrame(cTSTreeStackElem::kIidFrame, &made);
        auto *const bottom = static_cast<cTSTreeStackElem *>(made);
        bottom->SetResumeState(1);
        bottom->SetTreeId(0xffffffffu);
        mSim.GetStack()->Push(bottom, 0, nullptr);
        bottom->Release();
        uint16_t params[8] = {static_cast<uint16_t>(param)};
        mSim.PushTree(world.Behavior(), params, tree, 0, actor.Self().mObjectId, actor.Other().mObjectId, 0);
    }
    ~Ticker() { mSim.GetStack()->Clear(); }
    Ticker(const Ticker &) = delete;
    Ticker &operator=(const Ticker &) = delete;

    // Answers each step as "tree:node", and "end" when the tree has ended.
    std::string Tick()
    {
        std::string trace;
        for (int step = 0; step < 1000; ++step) {
            cTSTreeStackElem *const top = mSim.GetTopFrame();
            if (top->GetTreeId() == -1) return trace + "end";
            char place[16];
            std::snprintf(place, sizeof place, "%x:%x ", static_cast<unsigned>(top->GetTreeId()),
                          static_cast<unsigned>(top->GetNodeIndex()));
            trace += place;
            const uint32_t result = mSim.DoNodeAction(top, 0);
            if (result == cTSTreeSim::kStepYield || result == cTSTreeSim::kStepStackEmpty) return trace + "waits";
        }
        return trace + "goes on";
    }
    bool ReturnedTrue() { return mSim.GetLastBranch() != 0; }

private:
    bhavrun::BhavTreeSim &mSim;
};

void Ticks(Test &t)
{
    World world;
    world.AddTree(0x100, "Main", 1, 0,
                  {Expression(Temp(0), kExprAssign, Literal(0), 1),
                   CallWithOperands(0x101, {Param(0)}, 2, kFalse),
                   Expression(Temp(0), kExprAdd, Literal(10), kTrue)});
    world.AddTree(0x101, "Wait", 1, 0, {Idle(0, 1), Expression(Temp(0), kExprAdd, Literal(1), kTrue)});
    if (!world.Start(t)) return;

    Actor actor(world);
    Ticker ticker(world, actor, 0x100, 2);
    t.Equal("the first tick", ticker.Tick(), "100:0 100:1 101:0 waits");
    t.Equal("the second tick", ticker.Tick(), "101:0 waits");
    t.Equal("Temp 0 before the wait is over", actor.Temp(0), 0);
    t.Equal("the third tick", ticker.Tick(), "101:0 101:1 101:fffd 100:2 100:fffd end");
    t.Equal("Temp 0 at the end", actor.Temp(0), 11);
    t.Equal("the tree returned", ticker.ReturnedTrue(), true);
}

// ---- the trees' file format ----

void TreeFormat(Test &t)
{
    const TreePointer tree =
        MakeTree("Test - Format", 3, 2,
                 {Expression(Temp(1), kExprAdd, Literal(-2), 1), CallWithNumbers(0x1234, {1, 2, 3, 4}, kTrue, kFalse)});
    const std::vector<uint8_t> bytes = TreeBytes(*tree);
    t.Equal("the size: name, header and two nodes", bytes.size(), 64 + 13 + 2 * 23);
    t.Equal("the name", reinterpret_cast<const char *>(bytes.data()), "Test - Format");
    t.Equal("the format", bytes[64] | bytes[65] << 8, 0x8009);
    t.Equal("the CRC", Hex(Crc32(bytes)), "0x0bf6d456");

    const TreePointer copy = NewTree();
    if (!t.True("Read", ReadTree(*copy, bytes))) return;
    t.Equal("the name read", copy->GetName()->ToChar(), "Test - Format");
    t.Equal("the parameters read", copy->GetArgCount(), 3);
    t.Equal("the locals read", copy->GetLocalCount(), 2);
    t.Equal("the nodes read", copy->GetNodeCount(), 2);
    t.Equal("a node's opcode", copy->GetNode(1)->GetOpcode(), 0x1234);
    t.Equal("a node's true target", copy->GetNode(0)->GetTrueTarget(), 1);
    t.Equal("a node's false target", copy->GetNode(0)->GetFalseTarget(), kFalse);
    t.True("written again, the same bytes", TreeBytes(*copy) == bytes);
}

// Files older than the format the game writes; their one-byte targets become today's.
void OldTreeFormats(Test &t)
{
    struct Case {
        const char *name;
        std::vector<uint8_t> contents; // what follows the name
        int params, locals;
        const char *nodes; // "opcode>true target/false target"
    };
    const Case cases[] = {
        // The first format has no header: the number of nodes, then nodes with eight bytes of operands.
        // The number is also taken for the format's, so only a tree of one node is read this way.
        {"no header", {1, 0, /**/ 0x02, 0x01, 0xfe, 0xfd, 1, 0, 2, 0, 3, 0, 4, 0}, 4, 4, "102>fffd/fffc "},
        {"format 0x8002",
         {0x02, 0x80, 2, 0, 0, 3, 1, 0, 0, 0, 0, 0,              //
          0x02, 0x01, 1, 0xfd, 1, 0, 2, 0, 3, 0, 4, 0,           //
          0x34, 0x12, 0xfe, 0xff, 0, 0, 0, 0, 0, 0, 0, 0},
         3, 1, "102>1/fffc 1234>fffd/fffe "},
        // Sixteen bytes of operands.
        {"format 0x8003",
         {0x03, 0x80, 2, 0, 0, 3, 1, 0, 0, 0, 0, 0,                              //
          0x02, 0x01, 1, 0xfd, 1, 0, 2, 0, 3, 0, 4, 0, 5, 0, 6, 0, 7, 0, 8, 0,   //
          0x34, 0x12, 0xfe, 0xff, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
         3, 1, "102>1/fffc 1234>fffd/fffe "},
    };
    for (const Case &c : cases) {
        const std::string name = std::string(c.name) + ": ";
        std::vector<uint8_t> bytes(64); // the name, empty
        bytes.insert(bytes.end(), c.contents.begin(), c.contents.end());
        const TreePointer tree = NewTree();
        if (!t.True(name + "Read", ReadTree(*tree, bytes))) continue;
        t.Equal(name + "parameters", tree->GetArgCount(), c.params);
        t.Equal(name + "locals", tree->GetLocalCount(), c.locals);
        std::string nodes;
        for (uint32_t i = 0; i < tree->GetNodeCount(); ++i) {
            cITSBehaviorNode &node = *tree->GetNode(i);
            char text[24];
            std::snprintf(text, sizeof text, "%x>%x/%x ", static_cast<unsigned>(node.GetOpcode()),
                          static_cast<unsigned>(node.GetTrueTarget()), static_cast<unsigned>(node.GetFalseTarget()));
            nodes += text;
        }
        t.Equal(name + "nodes", nodes, c.nodes);
    }
}

} // namespace

Area SimAnticsTests()
{
    return {"SimAntics",
            {{"loops and Locals", &Loops},
             {"every operator of Expression", &Operators},
             {"operand owners and constants", &Operands},
             {"calls, recursion and arguments", &Calls},
             {"Random", &Randomness},
             {"errors", &Errors},
             {"waiting, step by step", &Ticks},
             {"the trees' file format", &TreeFormat},
             {"the trees' old file formats", &OldTreeFormats}}};
}

} // namespace golden
