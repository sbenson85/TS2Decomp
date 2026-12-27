// How two Sims stand to each other: the level made of their two scores, the friendship bands, family, and who can be
// attracted to whom by age, species and gender preference.
#include "areas.h"
#include "fakes.h"

#include <string>
#include <tuple>

namespace golden {
namespace {

constexpr uint32_t kFlags = 1, kOtherKind = 3, kValue = 8, kKnown = 0x8000, kFamilyBit = 8;
constexpr uint32_t kAge = 0x3a, kGender = 0x41, kLikesMen = 0x16, kLikesWomen = 0x17, kSpecies = 0xba;

// Two adults, a man (1) and a woman (2), who like each other's gender and know each other.
struct Couple {
    Couple()
    {
        // The bands' thresholds (0..5), and what a one-sided friendship loses.
        tuning.mValues = {{0, 40}, {1, 70}, {2, 90}, {3, 10}, {4, -20}, {5, -60}, {0x2d, 5}};
        definition.mTuning = &tuning;
        aData.mDefinition = bData.mDefinition = &definition;
        a = NewNeighbor(1, aData);
        b = NewNeighbor(2, bData);
        for (cTSNeighbor *each : {a.get(), b.get()}) each->SetAttribute(kAge, 30);
        b->SetAttribute(kGender, 1);
        a->SetAttribute(kLikesWomen, 100);
        b->SetAttribute(kLikesMen, 100);
        Table(*a)->SetValueCount(1, 2, 9);
        Table(*b)->SetValueCount(2, 1, 9);
        Set(*a, 2, kFlags, kKnown);
        Set(*b, 1, kFlags, kKnown);
        Scores(50, 50);
    }
    static cITSRelationshipTable *Table(cTSNeighbor &sim)
    {
        return static_cast<cITSRelationshipTable *>(sim.GetRelationshipTable());
    }
    static void Set(cTSNeighbor &sim, uint32_t other, uint32_t index, int32_t value)
    {
        Table(sim)->SetValue(other, index, static_cast<uint32_t>(value));
    }
    void Scores(int aToB, int bToA)
    {
        Set(*a, 2, kValue, aToB);
        Set(*b, 1, kValue, bToA);
    }
    int32_t Level(int32_t kind) { return a->GetRelationshipLevel(static_cast<cITSNeighbor *>(b.get()), kind); }

    World world;
    Tuning tuning;
    SimDefinition definition;
    PersonData aData, bData;
    Counted<cTSNeighbor> a, b;
};

void Strangers(Test &t)
{
    Couple c;
    Couple::Set(*c.a, 2, kFlags, 0);
    t.Equal("never met", c.Level(0), 0);
    t.Equal("never met, in bands", c.Level(1), 0);
    Couple::Set(*c.a, 2, kFlags, kKnown);
    t.Equal("met", c.Level(0), 50);
    t.Equal("nobody", c.a->GetRelationshipLevel(nullptr, 0), 0);
    t.Equal("a kind there is not", c.Level(2), 0);
}

void AverageOfBoth(Test &t)
{
    Couple c;
    for (const auto &[x, y, level] : {std::tuple{80, 40, 60}, std::tuple{20, 21, 20}, std::tuple{-31, -30, -35},
                                      std::tuple{100, -100, -5}}) {
        c.Scores(x, y);
        t.Equal(std::to_string(x) + " and " + std::to_string(y), c.Level(0), level);
    }
}

void OneSidedFriendship(Test &t)
{
    Couple c;
    c.Scores(9, 61);
    t.Equal("one below the threshold", c.Level(0), 30);
    c.Scores(10, 60);
    t.Equal("both at it", c.Level(0), 35);
    c.Scores(60, 9);
    t.Equal("the other below", c.Level(0), 29);
    c.tuning.mValues[0x2d] = 20;
    t.Equal("by the tuning's amount", c.Level(0), 14);
}

void WithoutTuning(Test &t)
{
    Couple c;
    c.definition.mTuning = nullptr;
    c.Scores(5, 61);
    t.Equal("the average", c.Level(0), 33);
    t.Equal("no bands", c.Level(1), 0);
    c.aData.mDefinition = nullptr;
    t.Equal("without a definition", c.Level(0), 0);
}

// Between two who can be attracted, kind 1 answers the friendship band.
void FriendshipBands(Test &t)
{
    Couple c;
    c.tuning.mValues[0x2d] = 0;
    for (const auto &[score, band] :
         {std::pair{-100, 1}, std::pair{-60, 1}, std::pair{-59, 2}, std::pair{-20, 2}, std::pair{-19, 3},
          std::pair{10, 3}, std::pair{11, 4}, std::pair{39, 4}, std::pair{40, 5}, std::pair{69, 5},
          std::pair{70, 6}, std::pair{89, 6}, std::pair{90, 7}}) {
        c.Scores(score, score);
        t.Equal("band of " + std::to_string(score), c.Level(1), band);
    }
    t.Equal("asked for tuning 0x115", c.definition.mAsked.first, 0x115u);
    t.Equal("of its group", c.definition.mAsked.second, 0x5b267c89u);
}

void FamilyMembers(Test &t)
{
    Couple c;
    Couple::Set(*c.a, 2, kOtherKind, 1);
    t.Equal("related", c.Level(1), 4);
    t.Equal("the score is not changed", c.Level(0), 50);
    Couple::Set(*c.a, 2, kFlags, kKnown | kFamilyBit);
    t.Equal("related but flagged apart", c.Level(1), 5);
}

void Species(Test &t)
{
    Couple c;
    t.Equal("two people", c.Level(1), 5);
    c.b->SetAttribute(kSpecies, 3);
    t.Equal("a person and a cat", c.Level(1), 0);
    t.Equal("their score stays", c.Level(0), 50);
}

void AgesCompatible(Test &t)
{
    Couple c;
    const auto at = [&](int x, int y) {
        c.a->SetAttribute(kAge, static_cast<uint16_t>(x));
        c.b->SetAttribute(kAge, static_cast<uint16_t>(y));
        return c.Level(1);
    };
    t.Equal("two children", at(10, 10), 0);
    t.Equal("a child and an adult", at(10, 30), 0);
    t.Equal("two teens", at(16, 18), 5);
    t.Equal("a teen and an adult", at(17, 19), 0);
    t.Equal("an adult and a teen", at(19, 17), 0);
    t.Equal("an adult and an elder", at(19, 70), 5);
}

void Preferences(Test &t)
{
    Couple c;
    t.Equal("each likes the other", c.Level(1), 5);
    c.a->SetAttribute(kLikesWomen, 0);
    t.Equal("he does not like women", c.Level(1), 0);
    c.a->SetAttribute(kLikesWomen, 1);
    c.b->SetAttribute(kLikesMen, static_cast<uint16_t>(-5));
    t.Equal("she does not like men", c.Level(1), 0);
    c.b->SetAttribute(kLikesMen, 1);
    c.b->SetAttribute(kGender, 0);
    t.Equal("two men, he likes women only", c.Level(1), 0);
    c.a->SetAttribute(kLikesMen, 1);
    t.Equal("two men who like men", c.Level(1), 5);
}

} // namespace

Area RelationshipTests()
{
    return {"relationships and attraction",
            {{"strangers", &Strangers},
             {"the average of both sides", &AverageOfBoth},
             {"a one-sided friendship", &OneSidedFriendship},
             {"without tuning", &WithoutTuning},
             {"friendship bands", &FriendshipBands},
             {"family", &FamilyMembers},
             {"species apart", &Species},
             {"ages that can be attracted", &AgesCompatible},
             {"gender preferences", &Preferences}}};
}

} // namespace golden
