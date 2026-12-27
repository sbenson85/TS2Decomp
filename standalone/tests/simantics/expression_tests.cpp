// Expression (opcode 0x02): what each operator stores and answers at the edges of 16-bit values, on every kind of data
// the trees keep.
#include "areas.h"
#include "sim_world.h"

namespace golden {
namespace {

// One operator between two temps: which exit it takes, and what the left one holds afterwards.
struct TempCase {
    const char *what;
    int left;
    ExpressionOperator op;
    int right;
    const char *expected; // the exit, then the left temp
};

void CheckTemps(Test &t, std::initializer_list<TempCase> cases)
{
    SimWorld world;
    SimObject &self = world.AddObject();
    for (const TempCase &c : cases) {
        self.mTemps[0] = static_cast<int16_t>(c.left);
        self.mTemps[1] = static_cast<int16_t>(c.right);
        const std::string exit = world.Run(self, Expression(Temp(0), c.op, Temp(1), kTrue));
        t.Equal(c.what, exit + " " + std::to_string(self.mTemps[0]), c.expected);
        t.Equal(std::string(c.what) + ": the right side stays", self.mTemps[1], static_cast<int16_t>(c.right));
    }
}

void Comparisons(Test &t)
{
    CheckTemps(t, {
        {"-32768 > 32767", -32768, kExprGreater, 32767, "false -32768"},
        {"32767 > -32768", 32767, kExprGreater, -32768, "true 32767"},
        {"5 > 5", 5, kExprGreater, 5, "false 5"},
        {"-1 < 0", -1, kExprLess, 0, "true -1"},
        {"0 < 0", 0, kExprLess, 0, "false 0"},
        {"-7 == -7", -7, kExprEqual, -7, "true -7"},
        {"-7 == 7", -7, kExprEqual, 7, "false -7"},
        {"4 >= 4", 4, kExprGreaterEqual, 4, "true 4"},
        {"3 >= 4", 3, kExprGreaterEqual, 4, "false 3"},
        {"4 <= 4", 4, kExprLessEqual, 4, "true 4"},
        {"5 <= 4", 5, kExprLessEqual, 4, "false 5"},
        {"1 != 2", 1, kExprNotEqual, 2, "true 1"},
        {"2 != 2", 2, kExprNotEqual, 2, "false 2"},
    });
}

void Arithmetic(Test &t)
{
    CheckTemps(t, {
        {"add", 1200, kExprAdd, -300, "true 900"},
        {"add wraps past 32767", 32767, kExprAdd, 1, "true -32768"},
        {"subtract", -5, kExprSubtract, 6, "true -11"},
        {"subtract wraps past -32768", -32768, kExprSubtract, 1, "true 32767"},
        {"assign", 9, kExprAssign, -1234, "true -1234"},
        {"multiply", -12, kExprMultiply, 11, "true -132"},
        {"multiply keeps the low word", 300, kExprMultiply, 300, "true 24464"},
        {"divide towards zero", 7, kExprDivide, 2, "true 3"},
        {"divide a negative towards zero", -7, kExprDivide, 2, "true -3"},
        {"divide -32768 by -1 wraps", -32768, kExprDivide, -1, "true -32768"},
        {"remainder", 17, kExprModulo, 5, "true 2"},
        {"remainder of the magnitudes", -17, kExprModulo, -5, "true 2"},
        {"magnitude of a negative", 0, kExprAssignAbs, -321, "true 321"},
        {"magnitude of -32768 does not fit", 0, kExprAssignAbs, -32768, "true -32768"},
    });
}

void BitsAndFlags(Test &t)
{
    CheckTemps(t, {
        {"and", 0x0ff0, kExprAnd, 0x3c3c, "true 3120"}, // 0x0c30
        {"or", 0x0f00, kExprOr, 0x00f1, "true 4081"},   // 0x0ff1
        {"xor", 0x0ff0, kExprXor, 0x0f0f, "true 255"},
        {"xor with -1 inverts", 0x1234, kExprXor, -1, "true -4661"},
        {"flag 1 is the lowest bit", 1, kExprTestBit, 1, "true 1"},
        {"flag 2 is not set in 1", 1, kExprTestBit, 2, "false 1"},
        {"flag 16 is the sign", -32768, kExprTestBit, 16, "true -32768"},
        {"set flag 1", 0, kExprSetBit, 1, "true 1"},
        {"set flag 5 again", 16, kExprSetBit, 5, "true 16"},
        {"set flag 16", 0, kExprSetBit, 16, "true -32768"},
        {"clear flag 3", 7, kExprClearBit, 3, "true 3"},
        {"clear flag 16", -1, kExprClearBit, 16, "true 32767"},
        // There is no flag 0: the shift by 31 reaches only the sign of the widened value.
        {"flag 0 of a positive value", 0x7fff, kExprTestBit, 0, "false 32767"},
        {"flag 0 of a negative value", -1, kExprTestBit, 0, "true -1"},
        {"set flag 0", 5, kExprSetBit, 0, "true 5"},
        {"clear flag 0", -1, kExprClearBit, 0, "true -1"},
    });
}

void Counters(Test &t)
{
    CheckTemps(t, {
        {"count up, not there yet", 3, kExprIncrementLess, 5, "true 4"},
        {"count up, arrived", 4, kExprIncrementLess, 5, "false 5"},
        {"count up past 32767", 32767, kExprIncrementLess, 0, "true -32768"},
        {"count down, not there yet", 2, kExprDecrementGreater, 0, "true 1"},
        {"count down, arrived", 1, kExprDecrementGreater, 0, "false 0"},
        {"count down past -32768", -32768, kExprDecrementGreater, 0, "true 32767"},
    });
}

void Errors(Test &t)
{
    SimWorld world;
    SimObject &self = world.AddObject();
    self.mTemps[0] = 6;
    const auto run = [&](Operand left, int op, Operand right) {
        return world.Run(self, Expression(left, static_cast<ExpressionOperator>(op), right, kTrue));
    };
    t.Equal("divide by zero", run(Temp(0), kExprDivide, Literal(0)), "error 0x26");
    t.Equal("remainder by zero", run(Temp(0), kExprModulo, Literal(0)), "error 0x26");
    t.Equal("flag 17", run(Temp(0), kExprSetBit, Literal(17)), "error 0xd");
    t.Equal("flag -1", run(Temp(0), kExprTestBit, Literal(-1)), "error 0xd");
    t.Equal("the value after the errors", self.mTemps[0], 6);
    for (const int op : {kExprAdd, kExprSubtract, kExprAssign, kExprMultiply, kExprDivide, kExprSetBit, kExprClearBit,
                         kExprIncrementLess, kExprModulo, kExprAnd, kExprDecrementGreater, kExprOr, kExprXor,
                         kExprAssignAbs, kExprCopyTwo})
        t.Equal("a literal cannot be written, operator " + std::to_string(op), run(Literal(4), op, Literal(2)),
                "error 0x13");
    t.Equal("a literal can be compared", run(Literal(4), kExprGreater, Literal(2)), "true");
    t.Equal("no such operator", run(Temp(0), kExprCount, Literal(2)), "error 0x1");
    t.Equal("no such temp", run(Temp(8), kExprEqual, Literal(2)), "error 0x2");
    t.Equal("no such parameter", run(Param(4), kExprEqual, Literal(2)), "error 0x8");
    t.Equal("no such attribute", run(MyAttribute(0x72), kExprEqual, Literal(2)), "error 0x7");
    t.Equal("no stack object", run(StackObjectAttribute(1), kExprEqual, Literal(2)), "error 0xa");
}

// The same sum on each kind of data: what one node writes, the next reads.
void DataOwners(Test &t)
{
    SimWorld world;
    SimObject &self = world.AddObject();
    SimObject &other = world.AddObject();
    self.mAttributes[7] = 100;
    other.mAttributes[7] = 200;
    const std::array<int, 4> params = {10, 20, 30, 40};
    // Each value plus one, gathered in the temps.
    const auto exit = world.Run(self,
                                {
                                    Expression(Local(3), kExprAssign, Param(2), 1),
                                    Expression(Local(3), kExprAdd, Literal(1), 2),
                                    Expression(Temp(0), kExprAssign, Local(3), 3),
                                    Expression(Param(1), kExprAdd, Literal(1), 4),
                                    Expression(Temp(1), kExprAssign, Param(1), 5),
                                    Expression(MyAttribute(7), kExprAdd, Literal(1), 6),
                                    Expression(StackObjectAttribute(7), kExprAdd, Literal(1), 7),
                                    Expression(Temp(2), kExprAssign, StackObjectId(), 8),
                                    Expression(StackObjectId(), kExprAssign, Literal(1), 9),
                                    Expression(Temp(3), kExprAssign, StackObjectAttribute(7), kTrue),
                                },
                                other.mId, params);
    t.Equal("the tree", exit, "true");
    t.Equal("a local", self.mTemps[0], 31);
    t.Equal("a parameter", self.mTemps[1], 21);
    t.Equal("my attribute", self.mAttributes[7], 101);
    t.Equal("the stack object's attribute", other.mAttributes[7], 201);
    t.Equal("the stack object's id", self.mTemps[2], 2);
    t.Equal("the attribute after the stack object became me", self.mTemps[3], 101);
}

void CopyTwo(Test &t)
{
    SimWorld world;
    SimObject &self = world.AddObject();
    const std::initializer_list<int16_t> attributes = {111, 222, 333};
    std::copy(attributes.begin(), attributes.end(), &self.mAttributes[20]);
    const auto run = [&](Operand left, Operand right) {
        return world.Run(self, Expression(left, kExprCopyTwo, right, kTrue));
    };
    t.Equal("two attributes into two temps", run(Temp(4), MyAttribute(21)), "true");
    t.Equal("the first", self.mTemps[4], 222);
    t.Equal("the second", self.mTemps[5], 333);
    t.Equal("no third", self.mTemps[6], 0);
    t.Equal("into the last temp", run(Temp(7), MyAttribute(21)), "error 0x13");
    t.Equal("from the last temp", run(Temp(0), Temp(7)), "error 0x78");
    t.Equal("from a literal", run(Temp(0), Literal(3)), "error 0x78");
}

// Motives are floats: the operators work on the fraction, a read rounds, and a store keeps them within 100 either way.
void Motives(Test &t)
{
    SimWorld world;
    SimObject &person = world.AddPerson();
    const Operand motive = {static_cast<Owner>(14), 3};
    float &value = person.mPerson.mMotives[3];
    const auto run = [&](ExpressionOperator op, int right) {
        return world.Run(person, Expression(motive, op, Literal(right), kTrue));
    };
    value = 10.5f;
    t.Equal("add", run(kExprAdd, 4), "true");
    t.Equal("the sum keeps the fraction", value, 14.5f);
    t.Equal("it reads as 15", run(kExprEqual, 15), "true");
    t.Equal("divide", run(kExprDivide, 4), "true");
    t.Equal("the quotient", value, 3.625f);
    t.Equal("multiply", run(kExprMultiply, -40), "true");
    t.Equal("no lower than -100", value, -100.0f);
    t.Equal("subtract", run(kExprSubtract, -300), "true");
    t.Equal("no higher than 100", value, 100.0f);
    value = -2.5f;
    t.Equal("-2.5 reads as -3", run(kExprEqual, -3), "true");
    t.Equal("count up", run(kExprIncrementLess, -1), "false");
    t.Equal("counted", value, -1.5f);
    t.Equal("bits cannot be set", run(kExprOr, 1), "error 0x13");
    t.Equal("no such motive",
            world.Run(person, Expression({static_cast<Owner>(14), 16}, kExprEqual, Literal(0), kTrue)),
            "error 0x1a");
    t.Equal("an object has none", world.Run(world.AddObject(), Expression(motive, kExprEqual, Literal(0), kTrue)),
            "error 0x1c");
}

// Attribute 0x56 decides how the object looks: it is told when a store changes it.
void AttributeNotification(Test &t)
{
    SimWorld world;
    SimObject &self = world.AddObject();
    SimObject &other = world.AddObject();
    const auto run = [&](Operand left, ExpressionOperator op) {
        return world.Run(self, Expression(left, op, Literal(1), kTrue), other.mId);
    };
    t.Equal("store mine", run(MyAttribute(0x56), kExprAssign), "true");
    t.Equal("I am told", self.mStateChanges, 1);
    t.Equal("compare mine", run(MyAttribute(0x56), kExprEqual), "true");
    t.Equal("a comparison tells nobody", self.mStateChanges, 1);
    t.Equal("store another attribute", run(MyAttribute(0x55), kExprAssign), "true");
    t.Equal("it does not matter", self.mStateChanges, 1);
    t.Equal("store the stack object's", run(StackObjectAttribute(0x56), kExprSetBit), "true");
    t.Equal("the stack object is told", other.mStateChanges, 1);
    t.Equal("I am not", self.mStateChanges, 1);
}

// "Less than" with 137 on the left also fails while messages wait.
void PendingMessages(Test &t)
{
    SimWorld world;
    SimObject &self = world.AddObject();
    const auto less = [&](int left) {
        return world.Run(self, Expression(Literal(left), kExprLess, Literal(500), kTrue));
    };
    t.Equal("137, no message", less(0x89), "true");
    world.mDefinitions.mMessages = 2;
    t.Equal("137, messages wait", less(0x89), "false");
    t.Equal("136, messages wait", less(0x88), "true");
}

} // namespace

Area ExpressionTests()
{
    return {"Expression", {
        {"comparisons are signed", &Comparisons},
        {"arithmetic keeps 16 bits", &Arithmetic},
        {"bits and flags", &BitsAndFlags},
        {"counting up and down", &Counters},
        {"errors", &Errors},
        {"every kind of data", &DataOwners},
        {"copying two values", &CopyTwo},
        {"motives are fractions within 100", &Motives},
        {"the object is told of its new look", &AttributeNotification},
        {"waiting messages fail one comparison", &PendingMessages},
    }};
}

} // namespace golden
