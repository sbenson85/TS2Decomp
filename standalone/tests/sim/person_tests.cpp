// What the game keeps about one Sim: motives and mood, relationships with others, and tables of learned values.
#include "areas.h"
#include "model_world.h"
#include "stream_bytes.h"

#include "rz/cRZString.h"
#include "ts/cTSDataTables.h"
#include "ts/cTSMotiveCurveSet.h"
#include "ts/cTSMotives.h"
#include "ts/cTSPiecewiseFunction.h"
#include "ts/cTSRelationshipTable.h"

#include <iterator>
#include <new>
#include <set>
#include <string>

namespace golden {
namespace {

void Curves(Test &t)
{
    cTSPiecewiseFunction curve;
    t.Equal("no points", curve.Evaluate(3.0f), 0.0f);
    t.Equal("no points: the shape", curve.GetMonotonicity(), cTSPiecewiseFunction::kEmpty);

    // Points come in any order; a second one at the same x does not count.
    curve.ParsePoints("(10;4) (-10;0) (20;-6) (10;99)");
    t.Equal("the points", curve.GetPointCount(), 3);
    struct Case {
        float x, y;
    };
    for (const Case &c : {Case{-50, 0}, Case{-10, 0}, Case{0, 2}, Case{10, 4}, Case{15, -1}, Case{20, -6}, Case{500, -6}})
        t.Equal("the curve at " + std::to_string(static_cast<int>(c.x)), curve.Evaluate(c.x), c.y);
    t.Equal("up and down", curve.GetMonotonicity(), cTSPiecewiseFunction::kNonMonotonic);
    float range[2] = {};
    curve.GetXRange(range);
    t.Equal("from x", range[0], -10.0f);
    t.Equal("to x", range[1], 20.0f);
    curve.GetYRange(range);
    t.Equal("the lowest y", range[0], -6.0f);
    t.Equal("the highest y", range[1], 4.0f);
    const float interval[2] = {0, 15};
    curve.GetYRangeInXInterval(range, interval);
    t.Equal("the lowest y from 0 to 15", range[0], -1.0f);
    t.Equal("the highest y from 0 to 15", range[1], 4.0f);

    // Points that change nothing go.
    cTSPiecewiseFunction flat;
    flat.ParsePoints("(0;1)(1;1)(2;1)(5;7)(6;7)(9;7)");
    t.Equal("the points that count", flat.GetPointCount(), 2);
    t.Equal("the slope between them", flat.Evaluate(3.5f), 4.0f);
    t.Equal("never down", flat.GetMonotonicity(), cTSPiecewiseFunction::kNonDecreasing);
}

// The weights of the motives in the mood, which the game reads from its files: here the test's own.
class MoodWeights {
public:
    MoodWeights()
        : mAdult(*::new (cTSMotives::MoodWeightCurveSetAt(0)) cTSMotiveCurveSet(cTSMotives::kMotiveCount))
    {
        cTSMotives::CurveSetsInitialized() = 1;
    }
    ~MoodWeights()
    {
        cTSMotives::CurveSetsInitialized() = 0;
        mAdult.~cTSMotiveCurveSet();
    }
    MoodWeights(const MoodWeights &) = delete;
    MoodWeights &operator=(const MoodWeights &) = delete;

    void Set(int32_t motive, const char *points)
    {
        mAdult.GetCurve(motive)->GetFunction()->Reset(32);
        mAdult.GetCurve(motive)->GetFunction()->ParsePoints(points);
    }

private:
    cTSMotiveCurveSet &mAdult;
};

void Motives(Test &t)
{
    constexpr uint32_t kMood = 3, kShownMood = 4, kEnergy = 5, kHunger = 7;
    ModelWorld world;
    MoodWeights weights;
    weights.Set(kHunger, "(-100;9) (0;1)"); // the hungrier, the more it counts
    weights.Set(kEnergy, "(0;3)");
    const Counted<cTSMotives> motives = Hold(cTSMotives::Create());
    t.Equal("a new Sim's energy", motives->GetMotive(kEnergy), 70.0f);
    t.Equal("a new Sim's hunger", motives->GetMotive(kHunger), -40.0f);
    t.Equal("the motives", motives->GetMotiveCount(), 16);
    t.Equal("hunger is one", motives->IsMotiveValid(kHunger), true);
    t.Equal("number 2 is unused", motives->IsMotiveValid(2), false);

    struct Case {
        float hunger, energy, mood;
    };
    const Case cases[] = {
        {-50, 70, -5},      // (5 * -50 + 3 * 70) / 8
        {-100, 80, -55},    // (9 * -100 + 3 * 80) / 12
        {60, -20, 0},       // (1 * 60 + 3 * -20) / 4
        {1000, 1000, 100},  // each at most 100
        {-1000, -1000, -100},
    };
    for (const Case &c : cases) {
        const std::string name = "hunger " + std::to_string(static_cast<int>(c.hunger)) + ", energy " +
                                 std::to_string(static_cast<int>(c.energy)) + ": ";
        motives->SetMotive(kHunger, c.hunger);
        motives->SetMotive(kEnergy, c.energy);
        motives->ComputeMood();
        t.Equal(name + "the mood", motives->GetMotive(kMood), c.mood);
        motives->UpdateDisplayedMood();
        t.Equal(name + "the mood shown", motives->GetMotive(kShownMood), c.mood);
    }
    motives->Reset();
    t.Equal("energy after a reset", motives->GetMotive(kEnergy), 70.0f);
    t.Equal("the mood after a reset", motives->GetMotive(kMood), 0.0f);
    t.Equal("a motive that does not exist", motives->GetMotive(16), 0.0f);
}

std::set<uint32_t> PeopleIn(cTSRelationshipTable &table)
{
    std::set<uint32_t> people;
    for (uint32_t person = table.GetFirstPerson(); person != UINT32_MAX; person = table.GetNextPerson(person))
        people.insert(person);
    return people;
}

void Relationships(Test &t)
{
    ModelWorld world;
    const Counted<cTSRelationshipTable> table = Hold(new cTSRelationshipTable);
    t.Equal("nobody yet", table->GetFirstPerson(), UINT32_MAX);
    table->SetModified(false);
    // Person 5 of Sim 1: two scores.
    t.Equal("a value for a stranger", table->SetValue(5, 0, 10), false);
    t.Equal("nothing changed", table->IsModified(), false);
    t.Equal("meet person 5", table->SetValueCount(1, 5, 2), true);
    t.Equal("meet person 6", table->SetValueCount(1, 6, 3), true);
    t.Equal("something changed", table->IsModified(), true);
    t.Equal("a score", table->SetValue(5, 0, static_cast<uint32_t>(-45)), true);
    t.Equal("the other score", table->SetValue(5, 1, 80), true);
    t.Equal("a score too many", table->SetValue(5, 2, 1), false);
    t.Equal("the score is", static_cast<int32_t>(table->GetValue(5, 0)), -45);
    t.Equal("the other score is", table->GetValue(5, 1), 80);
    t.Equal("a score nobody set", table->GetValue(6, 2), 0);
    t.Equal("a stranger's score", table->GetValue(7, 0), 0);
    t.Equal("the scores of person 6", table->GetValueCount(6), 3);
    t.True("the people", PeopleIn(*table) == std::set<uint32_t>{5, 6});

    // The table's record names the people; their scores are in records of their own.
    const Counted<cTSRelationshipTable> loaded = Hold(new cTSRelationshipTable);
    const Bytes bytes = Saved(*table);
    t.Equal("the record's size", bytes.size(), 4 * (2 + 2));
    if (!t.True("Read", Load(*loaded, bytes))) return;
    t.Equal("how many are read", loaded->GetPersonCount(), 2);
    t.True("who is read", PeopleIn(*loaded) == std::set<uint32_t>{5, 6});

    table->RemovePerson(5);
    t.Equal("who is left", table->GetPersonCount(), 1);
    t.Equal("the scores went too", table->GetValue(5, 1), 0);
}

// The old record holds the scores themselves: a negative version, the places, then for each whether it is taken, who it is
// and the scores.
void OldRelationships(Test &t)
{
    ModelWorld world;
    const Counted<cTSRelationshipTable> table = Hold(new cTSRelationshipTable);
    const Bytes record = Words({0xffffffff, 2, 1, 40, 2, 25, 0xffffffce, 1, 41, 1, 90});
    if (!t.True("Read", Load(*table, record))) return;
    t.Equal("the people", table->GetPersonCount(), 2);
    t.Equal("person 40's scores", table->GetValueCount(40), 2);
    t.Equal("person 40's first", table->GetValue(40, 0), 25);
    t.Equal("person 40's second", static_cast<int32_t>(table->GetValue(40, 1)), -50);
    t.Equal("person 41's only", table->GetValue(41, 0), 90);
    t.Equal("a version that never was", Load(*table, Words({1, 0})), false);
}

DataTableValue Float(float number)
{
    DataTableValue value;
    value.SetFloat(number);
    return value;
}
DataTableValue Bool(bool flag)
{
    DataTableValue value;
    value.SetBool(flag);
    return value;
}

void Tables(Test &t)
{
    ModelWorld world;
    const Counted<cTSDataTables> tables = Hold(cTSDataTables::Create());
    cRZString skills("Skills"), other("Other");
    t.Equal("no tables yet", tables->IsEmpty() != 0, true);
    t.Equal("a value without a table", tables->SetValue(3, DataTableValue(1), DataTableValue(1)), false);
    t.Equal("add a table", tables->AddTable(3, skills.AsInterface()), true);
    t.Equal("add it again", tables->AddTable(3, other.AsInterface()), false);
    tables->AddTable(-8, other.AsInterface());

    DataTableMap nested;
    nested[DataTableValue(100)] = Float(2.5f);
    DataTableValue table;
    table.SetTable(&nested);
    nested[DataTableValue(100)] = Float(9.0f); // the value has its own copy
    tables->SetValue(3, DataTableValue(1), DataTableValue(-12));
    tables->SetValue(3, DataTableValue(2), Float(0.75f));
    tables->SetValue(3, DataTableValue(3), Bool(true));
    tables->SetValue(3, DataTableValue(4), table);
    tables->SetValue(-8, DataTableValue(1), DataTableValue(6));

    // Only a change marks the tables.
    tables->SetDirty(0);
    tables->SetValue(3, DataTableValue(1), DataTableValue(-12));
    t.Equal("the same value again", tables->IsDirty() != 0, false);
    tables->SetValue(3, DataTableValue(1), DataTableValue(-13));
    t.Equal("another value", tables->IsDirty() != 0, true);

    const Bytes bytes = Saved(*tables);
    const Counted<cTSDataTables> loaded = Hold(cTSDataTables::Create());
    if (!t.True("Read", Load(*loaded, bytes))) return;
    for (cTSDataTables *each : {tables.get(), loaded.get()}) {
        const std::string name = each == loaded.get() ? "loaded: " : "made: ";
        cRZString text;
        t.Equal(name + "a table's name", each->GetName(3, text.AsInterface()) ? text.ToChar() : "none", "Skills");
        DataTableValue value;
        t.Equal(name + "find a number", each->GetValue(3, DataTableValue(1), &value), true);
        t.Equal(name + "the number", value.AsInt(), -13);
        each->GetValue(3, DataTableValue(2), &value);
        t.Equal(name + "the fraction", value.AsFloat(), 0.75f);
        t.Equal(name + "the fraction as a whole number", value.AsInt(), 1);
        each->GetValue(3, DataTableValue(3), &value);
        t.Equal(name + "the flag's kind", value.GetKind(), DataTableValue::kBool);
        t.Equal(name + "the flag", value.AsFlagByte(), 1);
        each->GetValue(3, DataTableValue(4), &value);
        if (t.Equal(name + "the table's kind", value.GetKind(), DataTableValue::kTable)) {
            const auto found = value.GetTable()->find(DataTableValue(100));
            t.Equal(name + "the table in a table", found != value.GetTable()->end() ? found->second.AsFloat() : 0.0f, 2.5f);
        }
        t.Equal(name + "a value that is not there", each->HasEntry(3, DataTableValue(5)), false);
        t.Equal(name + "the other table's number", each->GetValue(-8, DataTableValue(1), &value) ? value.AsInt() : 0, 6);
    }

    t.Equal("remove an entry", loaded->RemoveEntry(3, DataTableValue(1)), true);
    t.Equal("it is gone", loaded->HasEntry(3, DataTableValue(1)), false);
    t.Equal("remove a table", loaded->RemoveTable(3), true);
    t.Equal("the table is gone", loaded->HasTable(3), false);
    t.Equal("the other table stays", loaded->HasTable(-8), true);
}

} // namespace

Area PersonTests()
{
    return {"a Sim",
            {{"curves", &Curves},
             {"motives and mood", &Motives},
             {"relationships", &Relationships},
             {"relationships of an old record", &OldRelationships},
             {"data tables", &Tables}}};
}

} // namespace golden
