// The primitives that compute a value: Random (0x08), the object arrays (0x76), DistanceTo (0x0b) and DirectionTo (0x0c).
#include "areas.h"
#include "sim_world.h"

#include <set>

namespace golden {
namespace {

// ---- random numbers ----

Node Random(Operand to, Operand bound)
{
    return Operands(0x08).Word(0, to.id).Word(2, to.owner).Word(4, bound.id).Word(6, bound.owner);
}

void RandomSequence(Test &t)
{
    SimWorld world;
    SimObject &self = world.AddObject();
    world.mSystem.mRandom.Seed(0x1234);
    std::string drawn;
    for (const int bound : {6, 6, 6, 6, 6, 6, 6, 6, 1000, 1000, 1000, 1000, 1}) {
        self.mTemps[1] = static_cast<int16_t>(bound);
        t.Equal("a draw", world.Run(self, Random(Temp(0), Temp(1))), "true");
        drawn += std::to_string(self.mTemps[0]) + " ";
    }
    // Worked out from the generator's recurrence (seed * 1103515245 + 12345, the middle 32 bits scaled).
    t.Equal("the draws of seed 0x1234", drawn, "0 0 1 1 4 3 4 4 578 4 402 161 0 ");
}

void RandomEdges(Test &t)
{
    SimWorld world;
    SimObject &self = world.AddPerson();
    self.mTemps[0] = 55;
    t.Equal("below zero", world.Run(self, Random(Temp(0), Literal(0))), "true");
    t.Equal("nothing is below zero", self.mTemps[0], 0);
    std::set<int16_t> faces;
    for (int i = 0; i < 200; ++i) {
        world.Run(self, Random(MyAttribute(3), Literal(6)));
        faces.insert(self.mAttributes[3]);
    }
    t.Equal("all six values come", faces.size(), 6);
    t.Equal("the lowest", *faces.begin(), 0);
    t.Equal("the highest", *faces.rbegin(), 5);
    t.Equal("into a literal", world.Run(self, Random(Literal(0), Literal(6))), "error 0x13");
    t.Equal("zero into a literal", world.Run(self, Random(Literal(0), Literal(0))), "true");
    // A motive is a float.
    self.mPerson.mMotives[2] = -50.0f;
    t.Equal("into a motive", world.Run(self, Random({static_cast<Owner>(14), 2}, Literal(1))), "true");
    t.Equal("the motive", self.mPerson.mMotives[2], 0.0f);
}

// ---- arrays ----

enum ArrayOp {
    kClear, kSize, kResize, kFill, kPushFront, kPushBack, kInsert, kPopFront, kPopBack, kErase, kFind, kSwap,
    kSortDescending, kSortAscending,
};

Node Array(int op, Operand value = Literal(0), Operand argument = Literal(0), int array = 0, bool ofStackObject = false)
{
    return Operands(0x76).Byte(1, op).Byte(2, ofStackObject).Word(3, array).OwnerThenId(5, value).OwnerThenId(8, argument);
}

void ArrayEditing(Test &t)
{
    SimWorld world;
    SimObject &self = world.AddObject();
    self.mArrays.emplace_back();
    SimArray &array = self.mArrays[0];
    const auto step = [&](const char *what, const Node &node, const char *expected) {
        const std::string exit = world.Run(self, node);
        t.Equal(what, exit + ": " + array.Text(), expected);
    };
    step("append", Array(kPushBack, Literal(5)), "true: 5");
    step("append again", Array(kPushBack, Literal(-7)), "true: 5 -7");
    step("at the front", Array(kPushFront, Literal(9)), "true: 9 5 -7");
    step("before the third", Array(kInsert, Literal(1), Literal(2)), "true: 9 5 1 -7");
    step("before an element that is not there", Array(kInsert, Literal(1), Literal(4)), "error 0x6d: 9 5 1 -7");
    step("longer, with zeros", Array(kResize, Literal(6)), "true: 9 5 1 -7 0 0");
    step("shorter", Array(kResize, Literal(5)), "true: 9 5 1 -7 0");
    step("ascending", Array(kSortAscending), "true: -7 0 1 5 9");
    step("descending", Array(kSortDescending), "true: 9 5 1 0 -7");
    step("swap the first and last", Array(kSwap, Literal(0), Literal(4)), "true: -7 5 1 0 9");
    step("swap with one that is not there", Array(kSwap, Literal(0), Literal(5)), "error 0x6d: -7 5 1 0 9");
    step("without the second", Array(kErase, Literal(0), Literal(1)), "true: -7 1 0 9");
    step("without one that is not there", Array(kErase, Literal(0), Literal(-1)), "error 0x6d: -7 1 0 9");
    step("without the first", Array(kPopFront), "true: 1 0 9");
    step("without the last", Array(kPopBack), "true: 1 0");
    step("all the same", Array(kFill, Literal(3)), "true: 3 3");
    step("empty", Array(kClear), "true: ");
    step("no first to remove", Array(kPopFront), "error 0x6d: ");
    step("no last to remove", Array(kPopBack), "error 0x6d: ");
    step("no such operation", Array(14), "error 0x1: ");
}

void ArrayLookup(Test &t)
{
    SimWorld world;
    SimObject &self = world.AddObject(), &other = world.AddObject();
    self.mArrays.emplace_back();
    self.mArrays.emplace_back().Set({4, 8, 4, 2});
    other.mArrays.emplace_back().Set({70, 71, 72});

    t.Equal("the size", world.Run(self, Array(kSize, Temp(0), Literal(0), 1)), "true");
    t.Equal("four elements", self.mTemps[0], 4);
    t.Equal("the size of the empty one", world.Run(self, Array(kSize, Temp(0), Literal(0), 0)), "true");
    t.Equal("none", self.mTemps[0], 0);
    t.Equal("the stack object's", world.Run(self, Array(kSize, Temp(0), Literal(0), 0, true), other.mId), "true");
    t.Equal("three", self.mTemps[0], 3);
    t.Equal("the size into a literal", world.Run(self, Array(kSize, Literal(0), Literal(0), 1)), "error 0x13");

    // Finding starts at the iterator and moves it.
    self.mTemps[1] = 0;
    const Node find = Array(kFind, Literal(4), Temp(1), 1);
    t.Equal("a four", world.Run(self, find), "true");
    t.Equal("at the front", self.mTemps[1], 0);
    self.mTemps[1] = 1;
    t.Equal("another four", world.Run(self, find), "true");
    t.Equal("two further", self.mTemps[1], 2);
    self.mTemps[1] = 3;
    t.Equal("no more fours", world.Run(self, find), "false");
    t.Equal("the iterator stays", self.mTemps[1], 3);
    self.mTemps[1] = 4;
    t.Equal("past the end", world.Run(self, find), "false");
    t.Equal("the iterator must be writable", world.Run(self, Array(kFind, Literal(8), Literal(0), 1)), "error 0x13");

    t.Equal("no third array", world.Run(self, Array(kClear, Literal(0), Literal(0), 2)), "error 0x6c");
    t.Equal("no array before the first", world.Run(self, Array(kClear, Literal(0), Literal(0), -1)), "error 0x6c");
    t.Equal("no stack object", world.Run(self, Array(kClear, Literal(0), Literal(0), 0, true)), "error 0x8");
    t.Equal("nothing was lost", self.mArrays[1].Text(), "4 8 4 2");
}

// ---- distances and directions ----

Node DistanceTo(int temp, bool hundredths = false)
{
    return Operands(0x0b).Word(0, temp).Byte(6, hundredths ? 2 : 0);
}
Node DistanceFrom(Operand from, int temp)
{
    return Operands(0x0b).Word(0, temp).Byte(2, 1).Byte(3, from.owner).Word(4, from.id);
}

void Distance(Test &t)
{
    SimWorld world;
    SimObject &self = world.AddObject(), &chair = world.AddObject(), &lamp = world.AddObject();
    self.mAttributes[0xb] = static_cast<int16_t>(self.mId); // my own id
    self.mDistances = {{chair.mId, 6.78f}};
    lamp.mDistances = {{chair.mId, 2.25f}};

    t.Equal("from me to the chair", world.Run(self, DistanceTo(3), chair.mId), "true");
    t.Equal("whole tiles", self.mTemps[3], 6);
    t.Equal("in hundredths", world.Run(self, DistanceTo(4, true), chair.mId), "true");
    t.Equal("hundredths of a tile", self.mTemps[4], 678);
    self.mTemps[7] = static_cast<int16_t>(lamp.mId);
    t.Equal("from the lamp", world.Run(self, DistanceFrom(Temp(7), 0), chair.mId), "true");
    t.Equal("the lamp is nearer", self.mTemps[0], 2);
    t.Equal("no temp 8", world.Run(self, DistanceTo(8), chair.mId), "error 0x2");
    t.Equal("no temp -1", world.Run(self, DistanceTo(-1), chair.mId), "error 0x2");
    t.Equal("no stack object", world.Run(self, DistanceTo(0)), "error 0x17");
    t.Equal("from nothing", world.Run(self, DistanceFrom(Literal(9), 0), chair.mId), "error 0x17");
}

Node DirectionTo(Operand to, bool degrees = false)
{
    return Operands(0x0c).Word(0, to.id).Word(2, to.owner).Byte(8, degrees ? 2 : 0);
}

void Direction(Test &t)
{
    SimWorld world;
    SimObject &self = world.AddObject(), &other = world.AddObject();
    self.mAttributes[0xb] = static_cast<int16_t>(self.mId);
    self.MoveTo(10.0f, 10.0f);
    struct Place {
        float dx, dy;
        int octant, degrees;
    };
    // The eight directions, then both sides of a border between two of them (22.5 degrees off an axis).
    constexpr Place kPlaces[] = {
        {-4, 0, 0, 0},   {-4, 4, 1, 45},  {0, 4, 2, 90},    {4, 4, 3, 135},  {4, 0, 4, 180},
        {4, -4, 5, 225}, {0, -4, 6, 270}, {-4, -4, 7, 315}, {8, 3, 4, 159},  {8, 3.5f, 3, 156},
        {3, 8, 2, 110},  {3.5f, 8, 3, 113}, {-8, -3, 0, 340}, {-3, -8, 6, 291},
    };
    for (const Place &place : kPlaces) {
        const std::string where = std::to_string(place.octant) + ", " + std::to_string(place.degrees) + " degrees";
        other.MoveTo(10.0f + place.dx, 10.0f + place.dy);
        t.Equal("towards " + where, world.Run(self, DirectionTo(Temp(0)), other.mId), "true");
        t.Equal("the direction " + where, self.mTemps[0], place.octant);
        t.Equal("the angle towards " + where, world.Run(self, DirectionTo(Temp(1), true), other.mId), "true");
        t.Equal("the degrees " + where, self.mTemps[1], place.degrees);
    }
    t.Equal("no stack object", world.Run(self, DirectionTo(Temp(0))), "error 0x15");
    t.Equal("into a literal", world.Run(self, DirectionTo(Literal(0)), other.mId), "error 0x14");
    const Node fromNothing = Operands(0x0c).Word(2, kTemp).Byte(4, 1).Byte(5, kLiteral).Word(6, 9);
    t.Equal("from nothing", world.Run(self, fromNothing, other.mId), "error 0x17");
}

} // namespace

Area ValueTests()
{
    return {"Random numbers, arrays, distances", {
        {"the random sequence of a seed", &RandomSequence},
        {"random numbers stay below their bound", &RandomEdges},
        {"editing an array", &ArrayEditing},
        {"looking into arrays", &ArrayLookup},
        {"the distance to an object", &Distance},
        {"the direction of an object", &Direction},
    }};
}

} // namespace golden
