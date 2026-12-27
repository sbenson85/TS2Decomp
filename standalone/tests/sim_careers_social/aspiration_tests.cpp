// The aspiration meter: the value a Sim has earned, the score the meter shows for it, the level bands up to platinum
// for each age, who may be changed, and the tuning's thresholds, lifetime goals and category icons.
#include "areas.h"
#include "fakes.h"

#include "ts/cTSWantDefinition.h"
#include "ts/cTSWantInstance.h"
#include "ts/cTSWantSimulatorTuningLoader.h"
#include "ts/cTSWantTreeManager.h"

#include <limits>
#include <string>

namespace golden {
namespace {

constexpr uint32_t kScore = 0xa0, kValue = 0xa2, kAge = 0x3a, kFixed = 0xc1;
const std::vector<int32_t> kThresholds = {-1000, -500, 0, 4000, 8000, 12000, 16000};

// A simulator with the thresholds of the adult (0) and elder (4) ages.
struct Meter {
    Meter() : simulator(Hold(cTSWantSimulator::Create()))
    {
        simulator->mLevelTables[0] = kThresholds;
        simulator->mLevelTables[4] = {-100, -50, 0, 100, 200, 300, 400};
    }
    Counted<cTSWantSimulator> simulator;
};

void DefaultThresholds(Test &t)
{
    World w;
    const Counted<cTSWantSimulator> simulator = Hold(cTSWantSimulator::Create());
    cTSWantSimulatorTuningLoader::LoadTuning(simulator.get());
    t.Equal("ages with thresholds", simulator->mLevelTables.size(), size_t{6});
    for (const int32_t age : {0, 1, 2, 3, 4, 0xd})
        t.True("thresholds of age " + std::to_string(age), simulator->mLevelTables[age] == kThresholds);
}

void LevelBands(Test &t)
{
    World w;
    Meter m;
    struct Case {
        int stored;
        uint32_t level;
    };
    for (const Case &c : {Case{-100, 0}, Case{-51, 0}, Case{-50, 1}, Case{-1, 1}, Case{0, 2}, Case{399, 2},
                          Case{400, 3}, Case{799, 3}, Case{800, 4}, Case{1199, 4}, Case{1200, 5}, Case{1600, 5}}) {
        Person sim;
        sim.Set(kValue, c.stored);
        t.Equal("level of " + std::to_string(c.stored * 10), m.simulator->LevelForKey(&sim), c.level);
    }
}

void LevelsByAge(Test &t)
{
    World w;
    Meter m;
    Person sim;
    sim.Set(kValue, 20);
    t.Equal("an adult", m.simulator->LevelForKey(&sim), 2u);
    sim.mStage = 4;
    t.Equal("an elder", m.simulator->LevelForKey(&sim), 4u);
    sim.mStage = 1;
    t.Equal("an age without thresholds", m.simulator->LevelForKey(&sim), 2u);
    PersonData data;
    const Counted<cTSNeighbor> away = NewNeighbor(3, data);
    away->SetAttribute(kAge, 60);
    away->SetAttribute(kValue, 30);
    void *const face = As<ifaces::cITSNeighbor>(static_cast<cITSNeighbor *>(away.get()));
    t.Equal("an elder away from the lot", m.simulator->LevelForObject(face), 5u);
    t.Equal("the value behind it", m.simulator->ScoreMotiveA2(face, 0), 300u);
    t.Equal("and its score", m.simulator->ScoreMotiveA2(face, 1), 75u);
}

void ScoresFromValues(Test &t)
{
    World w;
    Meter m;
    struct Case {
        int32_t value, score;
    };
    for (const Case &c : {Case{-1000, -100}, Case{-750, -75}, Case{-500, -50}, Case{0, 0}, Case{2000, 12},
                          Case{4000, 25}, Case{6000, 38}, Case{8000, 50}, Case{12000, 75}, Case{14000, 88},
                          Case{16000, 100}})
        t.Equal("score of " + std::to_string(c.value), m.simulator->ScoreForValue(0, c.value), c.score);
}

void ScoresPastTheEnds(Test &t)
{
    World w;
    Meter m;
    t.Equal("far below", m.simulator->ScoreForValue(0, -5000), -100);
    t.Equal("far above", m.simulator->ScoreForValue(0, 20000), 100);
    t.Equal("the lowest there is", m.simulator->ScoreForValue(0, std::numeric_limits<int32_t>::min()), -100);
    t.Equal("the highest there is", m.simulator->ScoreForValue(0, std::numeric_limits<int32_t>::max()), 100);
    t.Equal("no thresholds", m.simulator->ScoreForValue(9, 5000), 0);
}

void EmptyBand(Test &t)
{
    World w;
    Meter m;
    m.simulator->mLevelTables[0] = {-1000, -500, 0, 0, 8000, 12000, 16000};
    t.Equal("on the empty band's start", m.simulator->ScoreForValue(0, 0), 25);
    m.simulator->mLevelTables[0] = {0, 0, 0, 0, 0, 100, 100};
    t.Equal("on a last band without width", m.simulator->ScoreForValue(0, 100), -100);
}

void ValuesFromScores(Test &t)
{
    World w;
    Meter m;
    struct Case {
        int32_t score, value;
    };
    for (const Case &c : {Case{-100, -1000}, Case{-75, -750}, Case{-50, -500}, Case{0, 0}, Case{12, 1920},
                          Case{25, 4000}, Case{50, 8000}, Case{75, 12000}, Case{87, 13920}, Case{100, 16000},
                          Case{-300, -1000}, Case{300, 16000}})
        t.Equal("value of " + std::to_string(c.score), m.simulator->ValueForScore(0, c.score), c.value);
    int32_t wrong = 0;
    for (int32_t score = -100; score <= 100; ++score)
        wrong += m.simulator->ScoreForValue(0, m.simulator->ValueForScore(0, score)) != score;
    t.Equal("there and back", wrong, 0);
}

void SetByScoreOrValue(Test &t)
{
    World w;
    Meter m;
    Person sim;
    m.simulator->SetAspirationScore(&sim, 100, 1);
    t.Equal("platinum: value", sim.Get(kValue), 1600);
    t.Equal("platinum: score", sim.Get(kScore), 100);
    t.Equal("platinum: level", m.simulator->LevelForKey(&sim), 5u);
    m.simulator->SetAspirationScore(&sim, -500, 1);
    t.Equal("clamped score", sim.Get(kScore), -100);
    t.Equal("the lowest value", sim.Get(kValue), -100);
    m.simulator->SetAspirationScore(&sim, 6000, 0);
    t.Equal("by value", sim.Get(kValue), 600);
    t.Equal("by value: score", sim.Get(kScore), 38);
    if (t.Equal("messages", w.messages.mTypes.size(), size_t{3}))
        t.Equal("of the score", w.messages.mTypes.back(), 0x2d2fa4e7u);
}

void FixedMeter(Test &t)
{
    World w;
    Meter m;
    Person sim;
    sim.Set(kFixed, 1);
    sim.Set(kScore, 42);
    sim.Set(kValue, 7);
    m.simulator->SetAspirationScore(&sim, 100, 1);
    m.simulator->SetAspirationScore(nullptr, 100, 1);
    t.Equal("score kept", sim.Get(kScore), 42);
    t.Equal("value kept", sim.Get(kValue), 7);
    t.Equal("no message", w.messages.mTypes.size(), size_t{0});
}

void LevelMidpoints(Test &t)
{
    World w;
    Meter m;
    struct Case {
        int32_t level, value, score;
    };
    for (const Case &c : {Case{-3, -750, -75}, Case{0, -750, -75}, Case{2, 2000, 12}, Case{4, 10000, 62},
                          Case{5, 14000, 88}, Case{99, 14000, 88}}) {
        Person sim;
        m.simulator->MidpointScoreForPerson(&sim, c.level);
        const std::string name = "level " + std::to_string(c.level);
        t.Equal(name + ": value", sim.Get(kValue), c.value / 10);
        t.Equal(name + ": score", sim.Get(kScore), c.score);
    }
}

ifaces::cITSNeighbor *Face(cTSNeighbor &sim)
{
    return As<ifaces::cITSNeighbor>(static_cast<cITSNeighbor *>(&sim));
}

void AwayFromTheLot(Test &t)
{
    World w;
    Meter m;
    PersonData data;
    const Counted<cTSNeighbor> sim = NewNeighbor(5, data);
    w.neighbors.mPeople[5] = sim.get();
    sim->SetAttribute(kAge, 30);
    m.simulator->SetNeighborAspirationScore(Face(*sim), 50, 1);
    t.Equal("by score: value", sim->GetAttribute(kValue), 800);
    t.Equal("by score: score", sim->GetAttribute(kScore), 50);
    m.simulator->SetNeighborAspirationScore(Face(*sim), -750, 0);
    t.Equal("by value: value", static_cast<int16_t>(sim->GetAttribute(kValue)), -75);
    t.Equal("by value: score", static_cast<int16_t>(sim->GetAttribute(kScore)), -75);
    m.simulator->SetNeighborAspirationScore(nullptr, 1, 1);
    t.Equal("nobody changes nothing", static_cast<int16_t>(sim->GetAttribute(kScore)), -75);
}

void LiveAndFixed(Test &t)
{
    World w;
    Meter m;
    PersonData data;
    data.mId = 0x55;
    const Counted<cTSNeighbor> sim = NewNeighbor(5, data);
    w.neighbors.mPeople[5] = sim.get();
    Person live;
    live.Set(kFixed, 1);
    w.objects.mLive[0x55] = static_cast<ifaces::cITSPerson *>(&live);
    sim->SetAttribute(kAge, 30);
    m.simulator->SetNeighborAspirationScore(Face(*sim), 50, 1);
    t.Equal("the live Sim's meter is fixed", sim->GetAttribute(kScore), 0);
    live.Set(kFixed, 0);
    m.simulator->SetNeighborAspirationScore(Face(*sim), 50, 1);
    t.Equal("and no longer", sim->GetAttribute(kScore), 50);
}

// The want system's tuning being read into a simulator.
struct Loading {
    Loading() : simulator(Hold(cTSWantSimulator::Create())), loader(Hold(new cTSWantSimulatorTuningLoader))
    {
        loader->mOwner = simulator.get();
    }
    void Start(const char *name, std::vector<const char *> attributes = {})
    {
        loader->StartElement(name, attributes.data(), static_cast<uint32_t>(attributes.size()), 0);
    }
    Counted<cTSWantSimulator> simulator;
    Counted<cTSWantSimulatorTuningLoader> loader;
};

void TunedThresholds(Test &t)
{
    World w;
    Loading s;
    s.Start("age", {"name", "Teen"});
    const char *const names[] = {"rock bottom", "severe failure", "neutral", "bronze", "silver", "gold", "perfect"};
    const char *const scores[] = {"-900", "-0x100", "0", "100", "200", "300", "400"};
    for (int i = 6; i >= 0; --i) s.Start("threshold", {"score", scores[i], "name", names[i]});
    s.loader->EndElement("age");
    t.True("the teen's thresholds",
           s.simulator->mLevelTables[3] == std::vector<int32_t>{-900, -256, 0, 100, 200, 300, 400});
    Person sim;
    sim.mStage = 3;
    sim.Set(kValue, 30);
    t.Equal("a teen in gold", s.simulator->LevelForKey(&sim), 5u);
}

void ThresholdsMadeToRise(Test &t)
{
    World w;
    Loading s;
    s.Start("age", {"name", "Child"});
    s.Start("threshold", {"name", "rock bottom", "score", "-99999999"});
    s.Start("threshold", {"name", "neutral", "score", "50"});
    s.Start("threshold", {"name", "perfect", "score", "99999999"});
    s.loader->EndElement("age");
    t.True("clamped and rising",
           s.simulator->mLevelTables[1] == std::vector<int32_t>{-327680, 0, 50, 51, 52, 53, 327670});
}

void CategoryIcons(Test &t)
{
    World w;
    Loading s;
    s.Start("category", {"id", "7", "primaryIcon", "0x11", "secondaryIcon", "0x22"});
    s.Start("category", {"id", "8", "stringSet", "0x30"});
    s.Start("category", {"id", "0", "primaryIcon", "0x99"});
    if (!t.Equal("categories", s.simulator->mMap7c.size(), size_t{2})) return;
    t.Equal("primary", s.simulator->mMap7c[7].first, 0x11u);
    t.Equal("secondary", s.simulator->mMap7c[7].second, 0x22u);
    t.Equal("the id is the string set", s.simulator->mMap7c[7].third & 0xffff, 7u);
    t.Equal("or the one given", s.simulator->mMap7c[8].third & 0xffff, 0x30u);
}

// The want definitions by GUID.
class Definitions final : public cITSWantTreeManager {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool Init() override { Unexpected("Init"); }
    bool Shutdown() override { Unexpected("Shutdown"); }
    cIGZUnknown *GetDefinition(uint32_t guid) override
    {
        return guid == 0xabc ? static_cast<cITSWantDefinition *>(mDefinition) : nullptr;
    }
    WantTreeRefMap *GetTrees() override { Unexpected("GetTrees"); }
    WantTreeRefMap *GetDefinitions() override { Unexpected("GetDefinitions"); }
    bool LoadTreesFromFile(uint32_t) override { Unexpected("LoadTreesFromFile"); }
    bool Reload() override { Unexpected("Reload"); }
    cTSWantDefinition *mDefinition = nullptr;
};

void LifetimeGoals(Test &t)
{
    World w;
    Definitions definitions;
    const Counted<cTSWantDefinition> definition = Hold(new cTSWantDefinition);
    definitions.mDefinition = definition.get();
    Loading s;
    s.simulator->mDefinitions.object = static_cast<cITSWantTreeManager *>(&definitions);
    s.Start("lifetimeGoals");
    s.Start("aspiration", {"name", "Knowledge"});
    s.Start("want", {"guid", "0xabc"});
    s.Start("want", {"guid", "0xdef"}); // no such want
    s.Start("aspiration", {"name", "Family"});
    s.Start("want", {"guid", "0xabc"});
    s.loader->EndElement("lifetimeGoals");
    t.Equal("outside the element", s.loader->mMode, 0u);
    t.Equal("family goals", s.simulator->GetCategoryWants(2)->Size(), 1u);
    t.Equal("romance goals", s.simulator->GetCategoryWants(1)->Size(), 0u);
    t.Equal("no such category", s.simulator->GetCategoryWants(8)->Size(), 0u);
    if (t.Equal("knowledge goals", s.simulator->GetCategoryWants(0x20)->Size(), 1u))
        t.Equal("the want", s.simulator->GetCategoryWants(0x20)->At(0)->GetGuid(), 0xabcu);
}

} // namespace

Area AspirationTests()
{
    return {"aspiration",
            {{"thresholds without a tuning record", &DefaultThresholds},
             {"level bands up to platinum", &LevelBands},
             {"levels by age", &LevelsByAge},
             {"scores from values", &ScoresFromValues},
             {"scores past the ends", &ScoresPastTheEnds},
             {"a band without width", &EmptyBand},
             {"values from scores", &ValuesFromScores},
             {"set by score or value", &SetByScoreOrValue},
             {"a fixed meter", &FixedMeter},
             {"the middle of a level", &LevelMidpoints},
             {"a Sim away from the lot", &AwayFromTheLot},
             {"a live Sim's meter fixed", &LiveAndFixed},
             {"thresholds from the tuning", &TunedThresholds},
             {"thresholds made to rise", &ThresholdsMadeToRise},
             {"category icons", &CategoryIcons},
             {"lifetime goals by aspiration", &LifetimeGoals}}};
}

} // namespace golden
