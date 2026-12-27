// How a Sim's motives make its mood, and how it scores what objects advertise: the mood curves of its age and species,
// the motive curves and advertisements, and a simulation of many ticks in which the Sim keeps choosing.
#include "areas.h"
#include "fakes.h"

#include "ifaces/cITSMotives.h"
#include "ts/cTSMotiveCurveSet.h"
#include "ts/cTSMotiveEffects.h"
#include "ts/cTSMotives.h"
#include "ts/cTSPiecewiseFunction.h"
#include "simantics/cTSTreeTableEntry.h"
#include "game/vtable.h"

#include <array>
#include <cmath>
#include <new>
#include <string>
#include <vector>

namespace golden {
namespace {

constexpr uint32_t kMood = 3, kShownMood = 4, kEnergy = 5, kComfort = 6, kHunger = 7, kHygiene = 8, kBladder = 9;
constexpr uint32_t kSpecies = 0xba, kAge = 0x3a, kMoodBonus = 0xa3, kDisabled = 0x76;

// The mood's weight curves, one set for each age and species: the game reads them from its files, here they are the
// test's. Every set counts nothing until told.
class MoodSets {
public:
    MoodSets()
    {
        for (size_t i = 0; i < 14; ++i)
            mSets[i] = ::new (cTSMotives::MoodWeightCurveSetAt(i)) cTSMotiveCurveSet(cTSMotives::kMotiveCount);
        cTSMotives::CurveSetsInitialized() = 1;
    }
    ~MoodSets()
    {
        cTSMotives::CurveSetsInitialized() = 0;
        for (cTSMotiveCurveSet *set : mSets) set->~cTSMotiveCurveSet();
    }
    MoodSets(const MoodSets &) = delete;
    MoodSets &operator=(const MoodSets &) = delete;

    void Set(size_t set, uint32_t motive, const char *points)
    {
        mSets[set]->GetCurve(motive)->GetFunction()->Reset(32);
        mSets[set]->GetCurve(motive)->GetFunction()->ParsePoints(points);
    }
    // One motive counts in one set, so that set's mood is that motive's value.
    void CountOnly(size_t set, uint32_t motive) { Set(set, motive, "(0;1)"); }

private:
    std::array<cTSMotiveCurveSet *, 14> mSets{};
};

// Motives of a Sim: each set of the mood counts a different motive.
struct Sim {
    Sim() : motives(Hold(cTSMotives::Create()))
    {
        motives->mPerson = reinterpret_cast<ifaces::cITSPerson *>(&person);
    }
    ~Sim() { motives->mPerson = nullptr; }
    float Mood()
    {
        motives->ComputeMood();
        return motives->GetMotive(kMood);
    }
    Person person;
    ModelWorld world;
    MoodSets sets; // before the motives, which would otherwise read the game's
    Counted<cTSMotives> motives;
};

void CurveSetsByAge(Test &t)
{
    Sim sim;
    MoodSets &sets = sim.sets;
    const uint32_t counted[] = {kEnergy, kComfort, kHunger, kHygiene, kBladder};
    // Sets 0 adult, 1 child, 2 toddler, 3 teen, 4 elder, 13 baby.
    const size_t setOf[] = {0, 1, 2, 3, 4};
    for (int i = 0; i < 5; ++i) sets.CountOnly(setOf[i], counted[i]);
    sets.CountOnly(13, 1);
    const float values[] = {10, 20, 30, 40, 50};
    for (int i = 0; i < 5; ++i) sim.motives->SetMotive(counted[i], values[i]);
    sim.motives->SetMotive(1, 60);
    struct Case {
        int age;
        float mood;
    };
    for (const Case &c : {Case{51, 50}, Case{50, 10}, Case{19, 10}, Case{18, 40}, Case{16, 40}, Case{15, 20},
                          Case{3, 20}, Case{2, 30}, Case{1, 60}, Case{0, 60}}) {
        sim.person.Set(kAge, c.age);
        t.Equal("the mood at age " + std::to_string(c.age), sim.Mood(), c.mood);
    }
}

void CurveSetsBySpecies(Test &t)
{
    Sim sim;
    MoodSets &sets = sim.sets;
    // Large dogs: elder 6, puppy 11, adult 5. Small dogs: 8, 11, 7. Cats: 10, 12, 9.
    const size_t used[] = {6, 11, 5, 8, 7, 10, 12, 9};
    const uint32_t motives[] = {0, 1, 3, 5, 6, 7, 8, 9};
    for (int i = 0; i < 8; ++i)
        if (motives[i] != 3) sets.CountOnly(used[i], motives[i]);
    sets.CountOnly(5, 14);
    const float values[16] = {11, 22, 0, 0, 0, 55, 66, 77, 88, 99, 0, 0, 0, 0, 33, 0};
    for (uint32_t m = 0; m < 16; ++m)
        if (m != kMood) sim.motives->SetMotive(m, values[m]);
    struct Case {
        int species, age;
        float mood;
    };
    for (const Case &c : {Case{1, 60, 11}, Case{1, 10, 22}, Case{1, 30, 33}, Case{2, 60, 55}, Case{2, 10, 22},
                          Case{2, 30, 66}, Case{3, 60, 77}, Case{3, 10, 88}, Case{3, 30, 99}}) {
        sim.person.Set(kSpecies, c.species);
        sim.person.Set(kAge, c.age);
        t.Equal("species " + std::to_string(c.species) + " at " + std::to_string(c.age), sim.Mood(), c.mood);
    }
}

void MoodBonusAndSwitchedOffMotives(Test &t)
{
    Sim sim;
    MoodSets &sets = sim.sets;
    sim.person.Set(kAge, 30);
    sets.Set(0, kHunger, "(0;1)");
    sets.Set(0, kEnergy, "(0;3)");
    sim.motives->SetMotive(kHunger, 40);
    sim.motives->SetMotive(kEnergy, -40);
    t.Equal("weighted", sim.Mood(), -20.0f);
    sim.person.Set(kMoodBonus, 30);
    t.Equal("with a bonus", sim.Mood(), 10.0f);
    sim.person.Set(kMoodBonus, -90);
    t.Equal("a penalty stops at the floor", sim.Mood(), -100.0f);
    sim.person.Set(kMoodBonus, 200);
    t.Equal("a bonus stops at the ceiling", sim.Mood(), 100.0f);
    sim.person.Set(kMoodBonus, 0);
    sim.person.Set(kDisabled, 1 << kEnergy);
    t.Equal("energy switched off", sim.Mood(), 40.0f);
    sim.person.Set(kDisabled, (1 << kEnergy) | (1 << kHunger));
    t.Equal("nothing counts", sim.Mood(), 0.0f);
    t.Equal("a switched-off motive is not valid", sim.motives->IsMotiveValid(kEnergy), false);
}

void ValidMotivesByKind(Test &t)
{
    Sim sim;
    const auto valid = [&sim] {
        uint32_t mask = 0;
        for (uint32_t m = 0; m < 20; ++m) mask |= sim.motives->IsMotiveValid(m) ? 1u << m : 0;
        return mask;
    };
    // Numbers 2 and 10 to 12 are unused; a person has no motive 1, a pet none 13.
    t.Equal("a person's motives", valid(), 0xffffu & ~((1u << 1) | (1u << 2) | (7u << 10)));
    sim.person.mHuman = 0;
    t.Equal("a pet's motives", valid(), 0xffffu & ~((1u << 2) | (7u << 10) | (1u << 13)));
}

void DisplayedMoodFollows(Test &t)
{
    Sim sim;
    MoodSets &sets = sim.sets;
    sim.person.Set(kAge, 25);
    sets.CountOnly(0, kHunger);
    for (int tick = 0; tick < 100; ++tick) {
        const float hunger = 80.0f - static_cast<float>(tick * 2);
        sim.motives->SetMotive(kHunger, hunger);
        sim.motives->ComputeMood();
        sim.motives->Update();
        if (tick % 25 == 0 || tick == 99) {
            t.Equal("the mood at tick " + std::to_string(tick), sim.motives->GetMotive(kShownMood),
                    hunger < -100 ? -100.0f : hunger);
        }
    }
}

void OldMotivesAndPointers(Test &t)
{
    Sim sim;
    sim.motives->SetMotive(kEnergy, 25);
    sim.motives->SetOldMotive(kEnergy, 125);
    t.Equal("the old value is held to 100", sim.motives->GetOldMotive(kEnergy), 100.0f);
    *sim.motives->GetMotivePtr(kEnergy) += 5;
    t.Equal("written through", sim.motives->GetMotive(kEnergy), 30.0f);
    sim.motives->SetMotive(16, 9);
    sim.motives->SetMotive(12, 7);
    t.Equal("a bad index points at number 12", *sim.motives->GetMotivePtr(-1), 7.0f);
    t.Equal("a high index too", *sim.motives->GetMotivePtr(16), 7.0f);
    t.Equal("the old pointer too", sim.motives->GetOldMotivePtr(99) == sim.motives->GetOldMotivePtr(12), true);
}

// The motive-scoring curves of one Sim over its motives, and what interactions advertise to it.
struct Scorer {
    Scorer()
    {
        effects.mPerson = reinterpret_cast<ifaces::cITSPerson *>(&sim.person);
        effects.mMotives = As<ifaces::cITSMotives>(sim.motives.get());
        sim.motives->AddRef();
        Curves("(-100;-100) (100;100)");
    }
    ~Scorer() { effects.mPerson = nullptr; }
    void Curves(const char *points)
    {
        for (int32_t i = 0; i < effects.GetCurveCount(); ++i) {
            effects.GetCurve(i)->GetFunction()->Reset(32);
            effects.GetCurve(i)->GetFunction()->ParsePoints(points);
        }
    }
    void Motives(float value)
    {
        for (uint32_t m = 0; m < 16; ++m) sim.motives->SetMotive(m, value);
    }
    Sim sim;
    cTSMotiveEffects effects;
};

// A score in thousandths: the curves are interpolated in single precision.
long Milli(float value) { return std::lround(value * 1000.0f); }

struct Ad {
    uint32_t motive;
    int type;
    int16_t least, extra;
};

void Advertise(cTSTreeTableEntry &entry, std::initializer_list<Ad> ads)
{
    for (const Ad &a : ads) {
        cTSTreeTableAd ad{};
        ad.mFirst = static_cast<decltype(ad.mFirst)>(a.type);
        ad.mSecond = a.least;
        ad.mThird = a.extra;
        entry.SetMotiveAd(static_cast<int32_t>(a.motive), 0, &ad, false);
    }
}

void AverageHappiness(Test &t)
{
    Scorer s;
    s.Motives(20);
    // A person's mean is over ten motives: all but the mood's two and the unused four.
    t.Equal("all at 20", Milli(s.effects.GetAverageHappiness()), 20000);
    s.sim.motives->SetMotive(1, 100);
    t.Equal("motive 1 is a pet's", Milli(s.effects.GetAverageHappiness()), 20000);
    s.sim.person.mHuman = 0;
    t.Equal("a pet counts 1 and not 13", Milli(s.effects.GetAverageHappiness()), 28000);
    s.sim.person.mHuman = 1;
    s.Curves("(-100;0) (100;0)");
    t.Equal("curves of nothing", s.effects.GetAverageHappiness(), 0.0f);
}

void AdvertisementsScoreByCurve(Test &t)
{
    Scorer s;
    s.Motives(0);
    cTSTreeTableEntry food, bed, nothing;
    Advertise(food, {{kHunger, 0, 30000, 2000}});
    Advertise(bed, {{kEnergy, 0, 20000, 0}, {kComfort, 0, 10000, 0}});
    t.Equal("food's ad", Milli(food.GetAdValue(&s.sim.person, kHunger)), 32000);
    t.Equal("no ad for another motive", food.GetAdValue(&s.sim.person, kEnergy), 0.0f);
    t.Equal("the mood is never advertised", food.GetAdValue(&s.sim.person, kShownMood), 0.0f);
    t.Equal("food scores", Milli(s.effects.ScoreEntry(&food)), 3200);
    t.Equal("the bed scores", Milli(s.effects.ScoreEntry(&bed)), 3000);
    t.Equal("nothing scores", s.effects.ScoreEntry(&nothing), 0.0f);
    // A curve that rewards only an empty stomach makes the same ad worth less when full.
    s.Curves("(-100;100) (0;0) (100;0)");
    s.sim.motives->SetMotive(kHunger, -80);
    t.Equal("hungry", Milli(s.effects.ScoreEntry(&food)), 4800);
}

void PersonalityShapesAnAd(Test &t)
{
    Scorer s;
    s.Motives(0);
    cTSTreeTableEntry tidy;
    Advertise(tidy, {{kComfort, 1, 10000, 20000}});
    const float none = tidy.GetAdValue(&s.sim.person, kComfort);
    for (uint32_t i = 0; i <= 0x20; ++i) s.sim.person.Set(i, 500);
    const float half = tidy.GetAdValue(&s.sim.person, kComfort);
    for (uint32_t i = 0; i <= 0x20; ++i) s.sim.person.Set(i, 1000);
    const float full = tidy.GetAdValue(&s.sim.person, kComfort);
    t.Equal("half the trait", half, 20.0f);
    t.Equal("the two ends together", none + full, 40.0f);
    t.True("the trait changes it", none != full);
}

void AdsByLifeStage(Test &t)
{
    Scorer s;
    cTSTreeTableEntry entry;
    cTSTreeTableAd ad{};
    ad.mSecond = 5000;
    entry.SetMotiveAd(kHunger, 2, &ad, false);
    ad.mSecond = 7000;
    entry.SetMotiveAd(kHunger, 13, &ad, false); // stages 13 and 14 are kept as stage 0
    for (const std::pair<uint32_t, float> &c : {std::pair<uint32_t, float>{0, 7}, {1, 0}, {2, 5}, {3, 0}, {4, 0},
                                                {13, 7}, {14, 7}}) {
        s.sim.person.mStage = c.first;
        t.Equal("stage " + std::to_string(c.first), Milli(entry.GetAdValue(&s.sim.person, kHunger)),
                Milli(c.second));
    }
}

void WorstMotivesFirst(Test &t)
{
    Scorer s;
    s.Motives(50);
    s.sim.motives->SetMotive(kHunger, -90);
    s.sim.motives->SetMotive(kEnergy, -60);
    s.sim.motives->SetMotive(kBladder, -30);
    uint32_t enabled[16] = {};
    for (uint32_t &each : enabled) each = 1;
    const auto mask = [&](int32_t count, uint32_t excluded) {
        return s.effects.SelectWorstMotiveMask(count, enabled, excluded);
    };
    t.Equal("the worst", mask(1, 0), 1u << kHunger);
    t.Equal("the worst two", mask(2, 0), (1u << kHunger) | (1u << kEnergy));
    t.Equal("one excluded", mask(2, 1u << kHunger), (1u << kEnergy) | (1u << kBladder));
    enabled[kEnergy] = 0;
    t.Equal("one switched off", mask(2, 0), (1u << kHunger) | (1u << kBladder));
    t.Equal("none wanted", mask(0, 0), 0u);
}

void DerivativesFromCurves(Test &t)
{
    Scorer s;
    s.Curves("(-100;0) (0;100) (100;100)");
    s.Motives(-50);
    s.sim.motives->SetMotive(kEnergy, 50);
    const Counted<cTSMotives> out = Hold(cTSMotives::Create());
    out->SetMotive(kMood, 33);
    s.effects.ComputeMotiveDerivatives(As<ifaces::cITSMotives>(out.get()));
    t.Equal("on the slope", out->GetMotive(kHunger), 1.0f);
    t.Equal("on the flat", out->GetMotive(kEnergy), 0.0f);
    t.Equal("the mood is left alone", out->GetMotive(kMood), 33.0f);
}

// A day of a Sim with four things to do: motives sink every tick, and it takes whatever scores best until filled.
void ChoosingOverManyTicks(Test &t)
{
    Scorer s;
    s.Curves("(-100;-200) (0;0) (100;20)"); // a low motive weighs ten times a high one
    s.Motives(60);
    cTSTreeTableEntry fridge, bed, shower, toilet;
    cTSTreeTableEntry *const things[] = {&fridge, &bed, &shower, &toilet};
    const uint32_t filled[] = {kHunger, kEnergy, kHygiene, kBladder};
    const float drain[] = {3.0f, 2.0f, 1.0f, 4.0f};
    for (int i = 0; i < 4; ++i) Advertise(*things[i], {{filled[i], 0, 30000, 0}});
    int uses[4] = {};
    std::string order;
    float lowest = 100;
    for (int tick = 0; tick < 400; ++tick) {
        for (int i = 0; i < 4; ++i)
            s.sim.motives->SetMotive(filled[i], s.sim.motives->GetMotive(filled[i]) - drain[i]);
        if (tick % 5 != 0) continue;
        int best = 0;
        for (int i = 1; i < 4; ++i)
            if (s.effects.ScoreEntry(things[i]) > s.effects.ScoreEntry(things[best])) best = i;
        ++uses[best];
        if (order.size() < 16) order += "FBST"[best];
        s.sim.motives->SetMotive(filled[best], s.sim.motives->GetMotive(filled[best]) + 60);
        for (int i = 0; i < 4; ++i) lowest = std::min(lowest, s.sim.motives->GetMotive(filled[i]));
    }
    t.Equal("the first choices", order, "FBFTFBTFBTFBTSFT");
    t.Equal("uses of the fridge", uses[0], 28);
    t.Equal("uses of the bed", uses[1], 20);
    t.Equal("uses of the shower", uses[2], 6);
    t.Equal("uses of the toilet", uses[3], 26);
    t.Equal("the lowest a motive sank", lowest, -1.0f);
}

} // namespace

Area AutonomyTests()
{
    return {"motives and autonomy",
            {{"the mood curves by age", &CurveSetsByAge},
             {"the mood curves by species", &CurveSetsBySpecies},
             {"mood bonus and switched-off motives", &MoodBonusAndSwitchedOffMotives},
             {"valid motives of people and pets", &ValidMotivesByKind},
             {"the displayed mood over many ticks", &DisplayedMoodFollows},
             {"old motives and motive pointers", &OldMotivesAndPointers},
             {"average happiness", &AverageHappiness},
             {"advertisements scored by curve", &AdvertisementsScoreByCurve},
             {"an advertisement shaped by personality", &PersonalityShapesAnAd},
             {"advertisements by life stage", &AdsByLifeStage},
             {"the worst motives first", &WorstMotivesFirst},
             {"motive derivatives", &DerivativesFromCurves},
             {"choosing over many ticks", &ChoosingOverManyTicks}}};
}

} // namespace golden
