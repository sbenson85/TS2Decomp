// The primitives that steer a run: Idle (0x00), Notify Stack Object (0x31), calling a function table's tree (0x14), Budget
// (0x19), Tree Break (0x0f) and Update (0x07); and calls between trees.
#include "areas.h"
#include "sim_world.h"

namespace golden {
namespace {

void Idling(Test &t)
{
    SimWorld world;
    SimObject &self = world.AddObject();
    world.AddTree(0x1000, 1, 0, {golden::Idle(0, 1), Expression(Temp(0), kExprAdd, Literal(1), kTrue)});
    const auto ticks = [&](int wait) {
        world.Begin(self, 0x1000, wait);
        std::string outcome;
        for (int tick = 0; tick < 10; ++tick) {
            outcome += SimWorld::Tick(self) + " ";
            if (outcome.ends_with("ends ")) break;
        }
        self.mTreeSim.GetStack()->Pop(0, nullptr);
        return outcome;
    };
    t.Equal("no wait", ticks(0), "ends ");
    t.Equal("three ticks", ticks(3), "waits waits waits ends ");
    t.Equal("less than none", ticks(-4), "ends ");
    t.Equal("each run went on", self.mTemps[0], 3);

    // The object module may count for the object: it is told how much is left.
    self.mIdleTogether = true;
    world.Begin(self, 0x1000, 5);
    t.Equal("handed over", SimWorld::Tick(self), "waits");
    t.Equal("what is left", world.mObjectTable.mResets, "object 1 to 4; ");
    world.mObjectTable.mIdleState = 0;
    t.Equal("the module is done", SimWorld::Tick(self), "ends");
    self.mTreeSim.GetStack()->Pop(0, nullptr);
    world.mObjectTable.mIdleState = 1;
    self.mIdleTogether = false;

    // On a lot that stands still nothing counts.
    world.mSimulator.mTickFlags = 0;
    world.Begin(self, 0x1000, 1);
    t.Equal("a lot that stands still", SimWorld::Tick(self) + SimWorld::Tick(self) + SimWorld::Tick(self),
            "waitswaitswaits");
    world.mSimulator.mTickFlags = 4;
    t.Equal("it moves again", SimWorld::Tick(self), "waits");
    t.Equal("and ends", SimWorld::Tick(self), "ends");
}

void IdleErrors(Test &t)
{
    SimWorld world;
    SimObject &self = world.AddObject();
    t.Equal("a fifth parameter of four", world.Run(self, golden::Idle(4, kTrue)), "error 0x8");
    t.Equal("a parameter before the first", world.Run(self, golden::Idle(-1, kTrue)), "error 0x8");
    // A tree that must end at once may not wait.
    t.Equal("waiting in a check", world.Run(self, golden::Idle(0, kTrue), 0, {1}), "error 0x451");
    t.Equal("not waiting in a check", world.Run(self, golden::Idle(0, kTrue), 0, {0}), "true");
}

void Notifying(Test &t)
{
    SimWorld world;
    SimObject &self = world.AddObject(), &sleeper = world.AddObject();
    world.AddTree(0x1000, 2, 0,
                  {golden::Idle(0, 1), Expression(Temp(0), kExprAdd, Literal(1), 2), golden::Idle(1, kTrue)});
    world.BeginMain(sleeper, 0x1000, {500, 500});
    t.Equal("the sleeper waits", SimWorld::Tick(sleeper), "waits");
    t.Equal("wake it", world.Run(self, Operands(0x31), sleeper.mId), "true");
    t.Equal("the module is told", world.mObjectTable.mResets, "object 2 to 0; ");
    t.Equal("it goes on to its next wait", SimWorld::Tick(sleeper), "waits");
    t.Equal("the first is over", sleeper.mTemps[0], 1);
    // The wake-up ends the first parameter's wait, whichever the node waits for.
    world.Run(self, Operands(0x31), sleeper.mId);
    t.Equal("the second goes on", SimWorld::Tick(sleeper) + std::to_string(sleeper.mTemps[0]), "waits1");
    t.Equal("one that runs nothing", world.Run(self, Operands(0x31), self.mId), "true");
    t.Equal("nothing", world.Run(self, Operands(0x31)), "error 0x15");
    // Only what lies below the first frame without a tree is woken.
    SimObject &visitor = world.AddObject();
    world.Begin(visitor, 0x1000, 500);
    SimWorld::Tick(visitor);
    world.mObjectTable.mResets.clear();
    t.Equal("a run above a frame without a tree", world.Run(self, Operands(0x31), visitor.mId), "true");
    t.Equal("is left alone", world.mObjectTable.mResets, "");
}

void FunctionTableTrees(Test &t)
{
    SimWorld world;
    SimObject &self = world.AddObject(), &stove = world.AddObject();
    self.mCanQueue = false; // the call itself is the object's business; a refused one takes the false exit
    stove.mEntryTrees = {{0x12, {0x1100, 0x1200}}, {0x0e, {0x1101, 0}}, {0x35, {0x1102, 0}}};
    const auto call = [&](int function, int flags) {
        self.mQueued.clear();
        const std::string exit = world.Run(self, Operands(0x14).Word(0, function).Word(2, flags), stove.mId, {42});
        return exit + ": " + self.mQueued;
    };
    t.Equal("the first function", call(0, 0), "false: tree 4352 with object 2; ");
    t.Equal("with the parameters", call(0, 2), "false: tree 4352 with object 2 and 42; ");
    t.Equal("its other tree", call(0, 4), "false: tree 4608 with object 2; ");
    t.Equal("function 10", call(10, 1), "false: tree 4353 with object 2 flagged; ");
    t.Equal("the last function", call(27, 0), "false: tree 4354 with object 2; ");
    t.Equal("one without a tree", call(1, 0), "false: ");
    t.Equal("function 24 does not exist", call(24, 0), "false: ");
    t.Equal("nor does 28", call(28, 0), "false: ");
    t.Equal("no stack object", world.Run(self, Operands(0x14)), "error 0x15");
}

Node Budget(int kind, Operand amount, int flags, int account, int multiplier = 0)
{
    return Operands(0x19)
        .Byte(0, kind)
        .Byte(1, amount.owner)
        .Word(2, amount.id)
        .Word(4, flags)
        .Byte(6, account)
        .Word(7, multiplier);
}

void HouseholdMoney(Test &t)
{
    enum { kLiteralAmount, kParamAmount, kLocalAmount, kAnyAmount };
    enum { kTestOnly = 1, kEarn = 2, kTimesTemp2 = 4, kFromTemps = 8 };
    SimWorld world;
    SimObject &self = world.AddObject();
    int32_t &funds = world.mSimulator.mFunds;
    funds = 1000;
    const auto run = [&](const Node &node) {
        const std::string exit = world.Run(self, node, 0, {250, 20});
        return exit + " " + std::to_string(funds);
    };
    t.Equal("spend 100", run(Budget(kLiteralAmount, Literal(100), 0, 3)), "true 900");
    t.Equal("on account 3", world.mSimulator.mAccounts[3], 100);
    t.Equal("spend a parameter", run(Budget(kParamAmount, Literal(0), 0, 0)), "true 650");
    t.Equal("a local is zero", run(Budget(kLocalAmount, Literal(0), 0, 0)), "true 650");
    self.mTemps[4] = 7;
    t.Equal("spend temp 4 ten times", run(Budget(kAnyAmount, Temp(4), 0, 0, 10)), "true 580");
    t.Equal("could we spend 580", run(Budget(kLiteralAmount, Literal(580), kTestOnly, 0)), "true 580");
    t.Equal("could we spend 581", run(Budget(kLiteralAmount, Literal(581), kTestOnly, 0)), "false 580");
    t.Equal("too much", run(Budget(kLiteralAmount, Literal(581), 0, 0)), "false 580");
    t.Equal("earn 20", run(Budget(kLiteralAmount, Literal(20), kEarn, 1)), "true 600");
    t.Equal("on account 1", world.mSimulator.mAccounts[1], -20);
    self.mTemps[2] = 3;
    t.Equal("earn 20 three times", run(Budget(kLiteralAmount, Literal(20), kEarn | kTimesTemp2, 1)), "true 660");
    // More than a word holds: ten thousands in temp 2, the rest in temp 3.
    self.mTemps[2] = 12;
    self.mTemps[3] = 345;
    t.Equal("earn 120345", run(Budget(kLiteralAmount, Literal(0), kEarn | kFromTemps, 10)), "true 121005");
    t.Equal("spend 120345", run(Budget(kLiteralAmount, Literal(0), kFromTemps, 10)), "true 660");
    t.Equal("no account 11", run(Budget(kLiteralAmount, Literal(1), 0, 11)), "error 0x38 660");
}

void BreaksAndUpdates(Test &t)
{
    SimWorld world;
    SimObject &self = world.AddObject();
    const auto breakIf = [&](int value, int ignored) {
        self.mTemps[0] = static_cast<int16_t>(value);
        return world.Run(self, Operands(0x0f).Word(2, kTemp).Byte(4, ignored));
    };
    t.Equal("no break", breakIf(0, 0), "true");
    t.Equal("a break", breakIf(1, 0), "error 0x3e");
    t.Equal("an ignored break", breakIf(1, 1), "true");
    const auto update = [&](int target, int kind, int stackObject) {
        return world.Run(self, Operands(0x07).Word(0, target).Word(2, kind), stackObject);
    };
    t.Equal("update me", update(0, 0, 0), "true");
    t.Equal("update the stack object", update(1, 2, self.mId), "true");
    t.Equal("no stack object to update", update(1, 0, 0), "error 0x15");
    t.Equal("nobody else", update(2, 0, self.mId), "error 0x3");
    t.Equal("no such update", update(0, 3, 0), "error 0x3");
}

// A called tree has its own parameters, locals and stack object, but the caller's temps.
void Calls(Test &t)
{
    SimWorld world;
    SimObject &self = world.AddObject(), &other = world.AddObject();
    world.AddTree(0x1001, 2, 1,
                  {
                      Expression(Param(0), kExprMultiply, Param(1), 1),
                      Expression(Local(0), kExprAssign, Param(0), 2),
                      Expression(StackObjectId(), kExprAssign, Literal(self.mId), 3),
                      Expression(Temp(0), kExprAssign, Local(0), 4),
                      Expression(Temp(0), kExprGreater, Literal(100), kTrue, kFalse),
                  });
    const auto run = [&](int factor) {
        return world.Run(self,
                         {
                             Expression(Local(0), kExprAssign, Literal(factor), 1),
                             golden::Call(0x1001, {Local(0), Param(3)}, 2, 3),
                             Expression(Temp(1), kExprAssign, Literal(1), 4),
                             Expression(Temp(1), kExprAssign, Literal(2), 4),
                             Expression(Temp(2), kExprAssign, Local(0), 5),
                             Expression(Temp(3), kExprAssign, Param(3), 6),
                             Expression(Temp(4), kExprAssign, StackObjectId(), kTrue),
                         },
                         other.mId, {0, 0, 0, 25});
    };
    t.Equal("a call that answers true", run(5), "true");
    t.Equal("5 times 25", self.mTemps[0], 125);
    t.Equal("the true exit", self.mTemps[1], 1);
    t.Equal("the caller's local", self.mTemps[2], 5);
    t.Equal("the caller's parameter", self.mTemps[3], 25);
    t.Equal("the caller's stack object", self.mTemps[4], static_cast<int16_t>(other.mId));
    t.Equal("a call that answers false", run(4), "true");
    t.Equal("the false exit", self.mTemps[1], 2);
    t.Equal("a tree that does not exist", world.Run(self, golden::Call(0x1002, {}, kTrue, kFalse)), "error 0x11");
    t.Equal("the stack is empty again", self.mTreeSim.GetFrameCount(), 0);
}

} // namespace

Area ControlTests()
{
    return {"Waiting, calling and paying", {
        {"idling counts ticks down", &Idling},
        {"idling that is not allowed", &IdleErrors},
        {"waking an object that idles", &Notifying},
        {"the trees of a function table", &FunctionTableTrees},
        {"the household's money", &HouseholdMoney},
        {"breaks and updates", &BreaksAndUpdates},
        {"calling another tree", &Calls},
    }};
}

} // namespace golden
