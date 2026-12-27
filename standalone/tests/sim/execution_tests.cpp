// The SimAntics interpreter on whole programs: loops, flags, calls whose frames must not disturb each other, failures and
// what follows them, waits across many ticks, a call stack saved in the middle of a run, and a search among objects.
#include "tree_world.h"

#include "ifaces/TreeOwnerReader.h"
#include "ifaces/TreeOwnerWriter.h"
#include "rz/cRZSerializableStream.h"
#include "rz/cRZVariant.h"

#include <iterator>
#include <utility>

TS2_OWNED_STATIC(void *, 10cc290){};
TS2_OWNED_STATIC(void *, 10f51b4){};

namespace golden {
namespace {

using bhavrun::BhavObject;
using Outcome = TreeWorld::Outcome;

void Programs(Test &t)
{
    TreeWorld world;
    // Temp 0 = the greatest common divisor of the two parameters (Euclid).
    world.AddTree(0x100, "Common divisor", 2, 3,
                  {Expression(Local(0), kExprAssign, Param(0), 1), Expression(Local(1), kExprAssign, Param(1), 2),
                   Expression(Local(1), kExprEqual, Literal(0), 6, 3),
                   Expression(Local(2), kExprAssign, Local(0), 4), Expression(Local(2), kExprModulo, Local(1), 5),
                   Expression(Local(0), kExprAssign, Local(1), 7), Expression(Temp(0), kExprAssign, Local(0), kTrue),
                   Expression(Local(1), kExprAssign, Local(2), 2)});
    // Temp 0 = the steps from Param 0 to 1: odd numbers are tripled and grow by one, even ones are halved (Collatz).
    world.AddTree(0x101, "Steps to one", 1, 2,
                  {Expression(Local(0), kExprAssign, Param(0), 1), Expression(Local(1), kExprAssign, Literal(0), 2),
                   Expression(Local(0), kExprEqual, Literal(1), 7, 3),
                   Expression(Local(0), kExprTestBit, Literal(1), 4, 6),
                   Expression(Local(0), kExprMultiply, Literal(3), 5), Expression(Local(0), kExprAdd, Literal(1), 8),
                   Expression(Local(0), kExprDivide, Literal(2), 8), Expression(Temp(0), kExprAssign, Local(1), kTrue),
                   Expression(Local(1), kExprAdd, Literal(1), 2)});
    if (!world.Start(t)) return;
    BhavObject &self = world.AddObject();

    struct Case {
        uint16_t tree;
        int a, b, result, primitives;
    };
    const Case cases[] = {
        {0x100, 1071, 462, 21, 4 + 5 * 3},
        {0x100, 17, 5, 1, 4 + 5 * 3},
        {0x100, 0, 9, 9, 4 + 5},
        {0x100, 12, 0, 12, 4},
        {0x101, 1, 0, 0, 4},
        {0x101, 6, 0, 8, 4 + 2 * 5 + 6 * 4},
        {0x101, 27, 0, 111, 4 + 41 * 5 + 70 * 4}, // 41 odd numbers and 70 even ones on the way
    };
    for (const Case &c : cases) {
        const std::string name = Hex(c.tree) + " of " + std::to_string(c.a) + " and " + std::to_string(c.b) + ": ";
        t.Equal(name + "returns", world.Call(self, c.tree, {c.a, c.b}), true);
        t.Equal(name + "the error", self.mTreeSim.GetErrorCode(), 0);
        t.Equal(name + "Temp 0", self.mTemps[0], c.result);
        t.Equal(name + "primitives run", self.mTreeSim.mPrimitivesRun, c.primitives);
    }
}

void Flags(Test &t)
{
    // A door: attribute 7 holds bit 1 "open" and bit 2 "locked". Param 0 asks: 1 open, 2 close, 3 lock, 4 unlock.
    constexpr int kDoor = 7;
    TreeWorld world;
    world.AddTree(0x1000, "Door", 1, 0,
                  {Expression(Param(0), kExprEqual, Literal(1), 4, 1),
                   Expression(Param(0), kExprEqual, Literal(2), 6, 2),
                   Expression(Param(0), kExprEqual, Literal(3), 7, 3),
                   Expression(Param(0), kExprEqual, Literal(4), 8, kFalse),
                   Expression(MyAttribute(kDoor), kExprTestBit, Literal(2), kFalse, 5), // locked: it stays shut
                   Expression(MyAttribute(kDoor), kExprSetBit, Literal(1), kTrue),
                   Expression(MyAttribute(kDoor), kExprClearBit, Literal(1), kTrue),
                   Expression(MyAttribute(kDoor), kExprSetBit, Literal(2), kTrue),
                   Expression(MyAttribute(kDoor), kExprClearBit, Literal(2), kTrue)});
    // Temp 0 = Param 0 through a chain of masks.
    world.AddTree(0x1001, "Masks", 1, 0,
                  {Expression(Temp(0), kExprAssign, Param(0), 1), Expression(Temp(0), kExprAnd, Literal(0x0ff0), 2),
                   Expression(Temp(0), kExprOr, Literal(0x000f), 3), Expression(Temp(0), kExprXor, Literal(0x0500), 4),
                   Expression(Temp(0), kExprSetBit, Literal(16), 5),
                   Expression(Temp(0), kExprClearBit, Literal(1), kTrue)});
    if (!world.Start(t)) return;
    BhavObject &self = world.AddObject();

    struct Request {
        const char *name;
        int request;
        bool returns;
        int door;
    };
    const Request requests[] = {
        {"open", 1, true, 1},
        {"lock it open", 3, true, 3},
        {"close", 2, true, 2},
        {"open while locked", 1, false, 2},
        {"unlock", 4, true, 0},
        {"open again", 1, true, 1},
        {"an unknown request", 9, false, 1},
    };
    for (const Request &r : requests) {
        t.Equal(std::string(r.name) + ": returns", world.Call(self, 0x1000, {r.request}), r.returns);
        t.Equal(std::string(r.name) + ": the door", self.mAttributes[kDoor], r.door);
    }
    t.Equal("Masks returns", world.Call(self, 0x1001, {0x1234}), true);
    t.Equal("Masks", Hex(static_cast<uint16_t>(self.mTemps[0])), "0x0000873e");
}

void Frames(Test &t)
{
    TreeWorld world;
    // Temp 0 = the Fibonacci number: each call keeps its own Param and Locals while two others run above it.
    world.AddTree(0x100, "Fibonacci", 1, 2,
                  {Expression(Param(0), kExprLess, Literal(2), 1, 2), Expression(Temp(0), kExprAssign, Param(0), kTrue),
                   Expression(Local(0), kExprAssign, Param(0), 3), Expression(Local(0), kExprSubtract, Literal(1), 4),
                   Call(0x100, {Local(0)}, 5, kFalse), Expression(Local(1), kExprAssign, Temp(0), 6),
                   Expression(Local(0), kExprSubtract, Literal(1), 7), Call(0x100, {Local(0)}, 8, kFalse),
                   Expression(Temp(0), kExprAdd, Local(1), kTrue)});
    // Two trees that call each other; what they return is the answer.
    world.AddTree(0x101, "Is even", 1, 1,
                  {Expression(Param(0), kExprEqual, Literal(0), kTrue, 1),
                   Expression(Local(0), kExprAssign, Param(0), 2),
                   Expression(Local(0), kExprSubtract, Literal(1), 3), Call(0x102, {Local(0)}, kTrue, kFalse)});
    world.AddTree(0x102, "Is odd", 1, 1,
                  {Expression(Param(0), kExprEqual, Literal(0), kFalse, 1),
                   Expression(Local(0), kExprAssign, Param(0), 2),
                   Expression(Local(0), kExprSubtract, Literal(1), 3), Call(0x101, {Local(0)}, kTrue, kFalse)});
    // A called tree that writes over its Params, Locals and stack object: they are its own.
    world.AddTree(0x110, "Scribbler", 2, 2,
                  {Expression(Param(0), kExprAssign, Literal(99), 1), Expression(Local(0), kExprAssign, Literal(77), 2),
                   Expression(Local(1), kExprAssign, Literal(78), 3),
                   Expression(StackObjectId(), kExprAssign, Literal(1), 4),
                   Expression(Temp(0), kExprAssign, Param(0), 5), Expression(Temp(0), kExprAdd, Param(1), kTrue)});
    world.AddTree(0x111, "Its caller", 1, 1,
                  {Expression(Local(0), kExprAssign, Literal(6), 1), Call(0x110, {Param(0), Local(0)}, 2, kFalse),
                   Expression(Temp(1), kExprAssign, Param(0), 3), Expression(Temp(2), kExprAssign, Local(0), 4),
                   Expression(Temp(3), kExprAssign, StackObjectId(), kTrue)});
    if (!world.Start(t)) return;
    BhavObject &self = world.AddObject();
    const BhavObject &other = world.AddObject();

    t.Equal("Fibonacci returns", world.Call(self, 0x100, {10}), true);
    t.Equal("the tenth Fibonacci number", self.mTemps[0], 55);
    t.Equal("its primitives: 88 inner calls and 89 last ones", self.mTreeSim.mPrimitivesRun, 88 * 6 + 89 * 2);
    t.Equal("its frames, with the bottom one", self.mTreeSim.mMaxDepthSeen, 11);

    for (const int number : {0, 1, 7, 10}) {
        const bool even = number % 2 == 0;
        t.Equal(std::to_string(number) + " is even", world.Call(self, 0x101, {number}), even);
        t.Equal(std::to_string(number) + " is odd", world.Call(self, 0x102, {number}), !even);
    }

    t.Equal("the caller returns", world.Call(self, 0x111, {5}, other.mObjectId), true);
    t.Equal("the scribbler's own Params", self.mTemps[0], 99 + 6);
    t.Equal("the caller's Param", self.mTemps[1], 5);
    t.Equal("the caller's Local", self.mTemps[2], 6);
    t.Equal("the caller's stack object", self.mTemps[3], 2);
}

void Failures(Test &t)
{
    constexpr uint16_t kMissingTemp = 2, kDivisionByZero = 0x26;
    TreeWorld world;
    // Temp 0 = 100 / Param 0, asked for through two more trees; the outer one answers a refusal below with -1.
    world.AddTree(0x100, "Divide", 1, 0,
                  {Expression(Temp(0), kExprAssign, Literal(100), 1), Expression(Temp(0), kExprDivide, Param(0), kTrue)});
    world.AddTree(0x101, "Checked", 1, 0,
                  {Expression(Param(0), kExprGreater, Literal(0), 1, kFalse), Call(0x100, {Param(0)}, kTrue, kFalse)});
    world.AddTree(0x102, "Outer", 1, 0,
                  {Call(0x101, {Param(0)}, kTrue, 1), Expression(Temp(0), kExprAssign, Literal(-1), kTrue)});
    world.AddTree(0x103, "Unchecked", 1, 0,
                  {Expression(Temp(1), kExprAdd, Literal(1), 1), Call(0x100, {Param(0)}, 2, 2),
                   Expression(Temp(1), kExprAdd, Literal(10), kTrue)});
    world.AddTree(0x104, "Broken", 0, 0, {Expression(Temp(20), kExprAssign, Literal(1), kTrue)});
    if (!world.Start(t)) return;
    BhavObject &self = world.AddObject();

    t.Equal("a good number returns", world.Call(self, 0x102, {8}), true);
    t.Equal("a good number", self.mTemps[0], 12);
    t.Equal("a refused number returns", world.Call(self, 0x102, {-8}), true);
    t.Equal("a refused number, on the false path", self.mTemps[0], -1);
    t.Equal("the false path is no error", self.mTreeSim.GetErrorCode(), 0);
    t.Equal("the refusal itself", world.Call(self, 0x101, {0}), false);

    // An error ends the whole run, not only the tree it is in: the caller's false path does not run.
    t.Equal("an error below returns", world.Call(self, 0x103, {0}), false);
    t.Equal("an error below", Hex(self.mTreeSim.GetErrorCode()), Hex(kDivisionByZero));
    t.Equal("the caller stopped where it was", self.mTemps[1], 1);
    // The frames are left for the object to look at, and to clear away.
    cITSTreeStack &stack = *self.mTreeSim.GetStack();
    if (!t.Equal("the frames after an error: the bottom one, Unchecked and Divide", stack.Count(), 3)) return;
    t.Equal("the tree of the error", Hex(stack.GetAt(2)->GetTreeId()), "0x00000100");
    t.Equal("the node of the error", stack.GetAt(2)->GetNodeIndex(), 1);
    stack.Clear();
    t.Equal("another error returns", world.Call(self, 0x104), false);
    t.Equal("another error", Hex(self.mTreeSim.GetErrorCode()), Hex(kMissingTemp));
    stack.Clear();

    t.Equal("the next run returns", world.Call(self, 0x103, {5}), true);
    t.Equal("the next run's error", self.mTreeSim.GetErrorCode(), 0);
    t.Equal("the next run's quotient", self.mTemps[0], 20);
    t.Equal("the next run reached its end", self.mTemps[1], 12);
}

// Three rounds; in each a called tree waits (Param 0 ticks, one more each round) and then counts Temp 0 up by the round.
void AddRounds(TreeWorld &world)
{
    world.AddTree(0x100, "Rounds", 1, 2,
                  {Expression(Local(0), kExprAssign, Literal(1), 1), Expression(Local(1), kExprAssign, Param(0), 2),
                   Call(0x101, {Local(1), Local(0)}, 3, kFalse), Expression(Local(1), kExprAdd, Literal(1), 4),
                   Expression(Local(0), kExprAdd, Literal(1), 5),
                   Expression(Local(0), kExprGreater, Literal(3), kTrue, 2)});
    world.AddTree(0x101, "Round", 2, 0, {Idle(0, 1), Expression(Temp(0), kExprAdd, Param(1), kTrue)});
}

void Ticks(Test &t)
{
    TreeWorld world;
    AddRounds(world);
    if (!world.Start(t)) return;
    BhavObject &quick = world.AddObject();
    BhavObject &slow = world.AddObject();
    world.Begin(quick, 0x100, 1); // waits 1, 2 and 3 ticks
    world.Begin(slow, 0x100, 2);  // waits 2, 3 and 4 ticks

    // Temp 0 of both objects after each tick, both run in turn. Wait and work end in the tick the next wait begins.
    constexpr int kQuick[] = {0, 1, 1, 3, 3, 3, 6}, kSlow[] = {0, 0, 1, 1, 1, 3, 3, 3, 3, 6};
    for (size_t tick = 0; tick < std::size(kSlow); ++tick) {
        const std::string name = "tick " + std::to_string(tick + 1) + ": ";
        if (tick < std::size(kQuick)) {
            const bool last = tick + 1 == std::size(kQuick);
            t.Equal(name + "the quick one ends", TreeWorld::Tick(quick) == Outcome::kEnds, last);
            t.Equal(name + "the quick one's Temp 0", quick.mTemps[0], kQuick[tick]);
        }
        const bool last = tick + 1 == std::size(kSlow);
        t.Equal(name + "the slow one ends", TreeWorld::Tick(slow) == Outcome::kEnds, last);
        t.Equal(name + "the slow one's Temp 0", slow.mTemps[0], kSlow[tick]);
    }
    t.Equal("the quick one returned", quick.mTreeSim.GetLastBranch() != 0, true);
    t.Equal("the slow one returned", slow.mTreeSim.GetLastBranch() != 0, true);
}

// A saved stack names each frame's behavior. Here there is only one: saved as whether the frame has it.
class SavedBehavior final : public ifaces::TreeOwnerWriter, public ifaces::TreeOwnerReader {
public:
    explicit SavedBehavior(ifaces::TreeOwner *behavior) : mBehavior(behavior) {}

    void vf0_TreeOwnerWriter() override {}
    void vf1_TreeOwnerWriter() override {}
    void vf2_TreeOwnerWriter() override {}
    void WriteOwner(void *stream, void **owner) override
    {
        As<ifaces::cIGZOStream>(stream)->SetUint8(*owner == mBehavior);
    }

    void vf0_TreeOwnerReader() override {}
    void vf1_TreeOwnerReader() override {}
    void vf2_TreeOwnerReader() override {}
    void vf3_TreeOwnerReader() override {}
    void ReadOwner(void *stream, void **owner) override
    {
        uint8_t present = 0;
        As<ifaces::cIGZIStream>(stream)->GetUint8(&present);
        *owner = present ? mBehavior : nullptr;
    }

private:
    ifaces::TreeOwner *mBehavior;
};

void SavedStack(Test &t)
{
    constexpr uint32_t kSaveVersion = 0xbe;
    TreeWorld world;
    AddRounds(world);
    if (!world.Start(t)) return;
    BhavObject &before = world.AddObject();
    BhavObject &after = world.AddObject();
    world.Begin(before, 0x100, 1);
    for (int tick = 0; tick < 2; ++tick) TreeWorld::Tick(before); // to the start of the second round's wait of 2 ticks

    SavedBehavior behavior(world.Behavior());
    cRZSerializableStream stream(1);
    stream.GetIStream()->SetOwner(new cRZVariant(kSaveVersion));
    cITSTreeStack &saved = *before.mTreeSim.GetStack();
    cITSTreeStack &loaded = *after.mTreeSim.GetStack();
    t.True("Write", saved.Write(stream.GetOStream(), static_cast<ifaces::TreeOwnerWriter *>(&behavior)) != 0);
    t.True("Read", loaded.Read(stream.GetIStream(), static_cast<ifaces::TreeOwnerReader *>(&behavior), 0) != 0);
    t.Equal("bytes left", stream.Remaining(), 0);

    if (!t.Equal("the frames: the bottom one, Rounds and Round", loaded.Count(), 3)) return;
    cTSTreeStackElem &rounds = *loaded.GetAt(1), &round = *loaded.GetAt(2);
    t.Equal("Rounds: the tree", rounds.GetTreeId(), 0x100);
    t.Equal("Rounds: the node", rounds.GetNodeIndex(), 2);
    t.Equal("Rounds: Param 0", rounds.GetArg(0), 1);
    t.Equal("Rounds: the round", rounds.GetLocal(0), 2);
    t.Equal("Rounds: the wait", rounds.GetLocal(1), 2);
    t.Equal("Round: the tree", round.GetTreeId(), 0x101);
    t.Equal("Round: the node", round.GetNodeIndex(), 0);
    t.Equal("Round: the rest of the wait", round.GetArg(0), 1);
    t.Equal("Round: the round", round.GetArg(1), 2);

    // The loaded stack goes on exactly as the saved one does.
    after.mTemps[0] = before.mTemps[0];
    constexpr int kTemp[] = {1, 3, 3, 3, 6};
    for (size_t tick = 0; tick < std::size(kTemp); ++tick) {
        const std::string name = "tick " + std::to_string(tick + 3) + ": ";
        const bool last = tick + 1 == std::size(kTemp);
        t.Equal(name + "the saved one ends", TreeWorld::Tick(before) == Outcome::kEnds, last);
        t.Equal(name + "the loaded one ends", TreeWorld::Tick(after) == Outcome::kEnds, last);
        t.Equal(name + "the saved one's Temp 0", before.mTemps[0], kTemp[tick]);
        t.Equal(name + "the loaded one's Temp 0", after.mTemps[0], kTemp[tick]);
    }
}

void ObjectSearch(Test &t)
{
    constexpr int kKind = 20, kPrice = 21;
    TreeWorld world;
    // Temp 0 = the prices of all objects of kind 5, Temp 1 = how many; false when there is none.
    world.AddTree(0x100, "Total price", 0, 0,
                  {Expression(StackObjectId(), kExprAssign, Literal(0), 1), SetToNextWithAttribute(kKind, 5, 2, 4),
                   Expression(Temp(0), kExprAdd, StackObjectAttribute(kPrice), 3),
                   Expression(Temp(1), kExprAdd, Literal(1), 1),
                   Expression(Temp(1), kExprGreater, Literal(0), kTrue, kFalse)});
    // Marks them down by a quarter.
    world.AddTree(0x101, "Sale", 0, 0,
                  {Expression(StackObjectId(), kExprAssign, Literal(0), 1), SetToNextWithAttribute(kKind, 5, 2, kTrue),
                   Expression(StackObjectAttribute(kPrice), kExprMultiply, Literal(3), 3),
                   Expression(StackObjectAttribute(kPrice), kExprDivide, Literal(4), 1)});
    if (!world.Start(t)) return;
    BhavObject &self = world.AddObject();
    t.Equal("no such object: returns", world.Call(self, 0x100), false);
    t.Equal("no such object: how many", self.mTemps[1], 0);

    struct Thing {
        int kind, price, onSale;
    };
    const Thing things[] = {{5, 100, 75}, {4, 1000, 1000}, {5, 20, 15}, {6, 7, 7}, {5, 3, 2}};
    std::vector<BhavObject *> objects;
    for (const Thing &thing : things) {
        BhavObject &object = world.AddObject();
        object.mAttributes[kKind] = static_cast<int16_t>(thing.kind);
        object.mAttributes[kPrice] = static_cast<int16_t>(thing.price);
        objects.push_back(&object);
    }
    t.Equal("Total price returns", world.Call(self, 0x100), true);
    t.Equal("the total price", self.mTemps[0], 123);
    t.Equal("how many", self.mTemps[1], 3);
    t.Equal("Sale returns", world.Call(self, 0x101), true);
    for (size_t i = 0; i < objects.size(); ++i)
        t.Equal("price " + std::to_string(i) + " on sale", objects[i]->mAttributes[kPrice], things[i].onSale);
}

} // namespace

Area ExecutionTests()
{
    return {"SimAntics programs",
            {{"loops and arithmetic", &Programs},
             {"flags as a state machine", &Flags},
             {"frames of nested calls", &Frames},
             {"false paths, errors and the next run", &Failures},
             {"two objects waiting over many ticks", &Ticks},
             {"a call stack saved in the middle of a run", &SavedStack},
             {"a search among the objects", &ObjectSearch}}};
}

} // namespace golden
