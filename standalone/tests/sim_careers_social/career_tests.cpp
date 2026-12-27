// What decides whether a Sim goes to school or work, which career objects the want system scores, and the influence and
// reward points a career earns and spends.
#include "areas.h"
#include "fakes.h"

#include "ifaces/cITSPiecewiseFunction.h"
#include "ifaces/cTSObjectStub.h"
#include "ts/cTSWantSimulatorTuningLoader.h"

#include <set>
#include <string>

namespace golden {
namespace {

struct Ages {
    int age;
    uint32_t stage, mask;
};

void HumanAges(Test &t)
{
    World w;
    PersonData data;
    const Counted<cTSNeighbor> sim = NewNeighbor(1, data);
    for (const Ages &a : {Ages{0, 0xd, 0x20}, Ages{1, 0xd, 0x20}, Ages{2, 2, 1}, Ages{3, 1, 2}, Ages{15, 1, 2},
                          Ages{16, 3, 4}, Ages{18, 3, 4}, Ages{19, 0, 8}, Ages{50, 0, 8}, Ages{51, 4, 0x10}}) {
        sim->SetAttribute(cTSNeighbor::kAgeAttribute, static_cast<uint16_t>(a.age));
        t.Equal("life stage at " + std::to_string(a.age), sim->GetLifeStage(), a.stage);
        t.Equal("age mask at " + std::to_string(a.age), sim->GetAgeMask(), a.mask);
    }
}

void SchoolAndWorkAges(Test &t)
{
    World w;
    PersonData data;
    const Counted<cTSNeighbor> sim = NewNeighbor(1, data);
    const auto who = [&] {
        std::string s;
        if (sim->IsBaby()) s += "baby;";
        if (sim->IsToddler()) s += "toddler;";
        if (sim->IsChild()) s += "child;";
        if (sim->IsTeen()) s += "teen;";
        if (sim->IsAdult()) s += "adult;";
        if (sim->IsElder()) s += "elder;";
        return s;
    };
    struct Case {
        int age;
        const char *who;
    };
    for (const Case &c : {Case{1, "baby;"}, Case{2, "toddler;"}, Case{3, "child;"}, Case{15, "child;"},
                          Case{16, "teen;"}, Case{18, "teen;"}, Case{19, "adult;"}, Case{50, "adult;"},
                          Case{51, "elder;"}}) {
        sim->SetAttribute(cTSNeighbor::kAgeAttribute, static_cast<uint16_t>(c.age));
        t.Equal("at " + std::to_string(c.age), who(), c.who);
    }
}

void YoungAdults(Test &t)
{
    World w;
    PersonData data;
    const Counted<cTSNeighbor> sim = NewNeighbor(1, data);
    sim->SetAttribute(cTSNeighbor::kAgeAttribute, 30);
    t.Equal("an adult is not marked", sim->IsAdultWithFlag(), 0);
    sim->SetAttribute(cTSNeighbor::kFlagAttribute, 1);
    t.Equal("a young adult's life stage", sim->GetLifeStage(), 0xeu);
    t.Equal("a young adult's mask", sim->GetAgeMask(), 0x40u);
    t.Equal("marked", sim->IsAdultWithFlag(), 1);
    t.Equal("still an adult", sim->IsAdult(), 1);
    sim->SetAttribute(cTSNeighbor::kAgeAttribute, 60);
    t.Equal("no young elders", sim->GetLifeStage(), 4u);
}

void PetsAreNotEmployable(Test &t)
{
    World w;
    PersonData data;
    const Counted<cTSNeighbor> pet = NewNeighbor(2, data);
    struct Case {
        int species, age;
        uint32_t stage, mask;
    };
    for (const Case &c : {Case{1, 5, 0xb, 2}, Case{1, 30, 5, 2}, Case{1, 60, 6, 2}, Case{2, 30, 7, 4},
                          Case{2, 60, 8, 4}, Case{3, 30, 9, 8}, Case{3, 5, 0xc, 8}, Case{3, 60, 0xa, 8}}) {
        pet->SetAttribute(cTSNeighbor::kSpeciesAttribute, static_cast<uint16_t>(c.species));
        pet->SetAttribute(cTSNeighbor::kAgeAttribute, static_cast<uint16_t>(c.age));
        const std::string name = "species " + std::to_string(c.species) + " at " + std::to_string(c.age);
        t.Equal(name + ": stage", pet->GetLifeStage(), c.stage);
        t.Equal(name + ": species mask", pet->GetSpeciesMask(), c.mask);
        t.Equal(name + ": a pet", pet->IsPet(), 1);
        t.Equal(name + ": no person", pet->IsAdult() + pet->IsChild() + pet->IsTeen() + pet->IsElder(), 0);
    }
}

// A career object, of a kind.
class CareerObject final : public Refusing<ifaces::cTSObjectStub, CareerObject> {
public:
    explicit CareerObject(uint16_t kind) : mKind(kind) {}
    uint16_t GetAttribute(uint32_t index) override { return index == 0x3b ? mKind : 0; }
    ifaces::cTSObject *Face() { return this; }
    uint16_t mKind;
};

void CareersByKind(Test &t)
{
    World w;
    CareerObject job(0x20), teenJob(0x2e), major(0x61), chair(0x10), job2(0x20);
    for (CareerObject *each : {&job, &teenJob, &major, &chair, &job2}) w.objects.Add(each->Face());
    std::set<void *> adult, teen, majors;
    cTSWantSimulatorTuningLoader::CollectCareerObjects(&adult, &teen, &majors);
    t.Equal("adult careers", adult.size(), size_t{2});
    t.Equal("teen and elder careers", teen.size(), size_t{1});
    t.Equal("majors", majors.size(), size_t{1});
    t.True("the right objects", adult.count(job.Face()) && adult.count(job2.Face()) && teen.count(teenJob.Face()) &&
                                    majors.count(major.Face()));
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

void TuningNamesCareers(Test &t)
{
    World w;
    CareerObject job(0x20), teenJob(0x2e), major(0x61), other(0x20);
    uint32_t guid = 0x100;
    for (CareerObject *each : {&job, &teenJob, &major, &other}) {
        w.objects.Add(each->Face());
        w.objects.mByGuid[guid++] = each->Face();
    }
    Loading s;
    s.Start("wantSimulator");
    t.Equal("careers found", s.loader->mHasCareers, true);
    s.Start("career", {"id", "0x100", "type", "Adult"});
    s.Start("career", {"id", "0x102", "type", "Major"});
    t.Equal("one adult career unnamed", s.loader->mAdultCareers.size(), size_t{1});
    t.Equal("the teen one stays", s.loader->mTeenElderCareers.size(), size_t{1});
    t.Equal("the major is named", s.loader->mMajorCareers.size(), size_t{0});
    s.Start("career", {"id", "0x101", "type", "Teen"});
    t.Equal("another type is a teen or elder one", s.loader->mTeenElderCareers.size(), size_t{0});
    s.Start("career", {"id", "0x103"});
    t.Equal("no type means adult", s.loader->mAdultCareers.size(), size_t{0});
}

void NoAdultCareers(Test &t)
{
    World w;
    CareerObject teenJob(0x2e);
    w.objects.Add(teenJob.Face());
    w.objects.mByGuid[0x100] = teenJob.Face();
    Loading s;
    s.Start("wantSimulator");
    t.Equal("no careers", s.loader->mHasCareers, false);
    s.Start("career", {"id", "0x100", "type", "Teen"});
    t.Equal("the element is ignored", s.loader->mTeenElderCareers.size(), size_t{1});
}

void RewardPointsSpent(Test &t)
{
    World w;
    const Counted<cTSWantSimulator> simulator = Hold(cTSWantSimulator::Create());
    Person sim;
    sim.Set(0xa1, 500);
    simulator->SpendRewardPoints(&sim, 100);
    t.Equal("stored in tens", sim.Get(0xa1), 490);
    simulator->SpendRewardPoints(&sim, 109);
    t.Equal("parts of ten are free", sim.Get(0xa1), 480);
    if (t.Equal("messages", w.messages.mTypes.size(), size_t{2}))
        t.Equal("their type", w.messages.mTypes.back(), 0x2d2fa4e9u);
}

void RewardPointsNotOverdrawn(Test &t)
{
    World w;
    const Counted<cTSWantSimulator> simulator = Hold(cTSWantSimulator::Create());
    Person sim;
    sim.Set(0xa1, 3);
    simulator->SpendRewardPoints(&sim, 9999);
    t.Equal("nothing left", sim.Get(0xa1), 0);
}

struct Influence {
    int level, lowest, influence, wantLevel, want;
};

void CheckInfluence(Test &t, cTSWantSimulator &simulator, const std::vector<Influence> &cases)
{
    for (const Influence &c : cases) {
        Person sim;
        sim.Set(0xb0, c.level);
        sim.Set(0xb1, c.lowest);
        sim.Set(0xb2, c.influence);
        simulator.UpdateInfluence(&sim);
        const std::string name = "level " + std::to_string(c.level) + ", influence " + std::to_string(c.influence);
        t.Equal(name + ": level", sim.Get(0xb0), c.wantLevel);
        t.Equal(name + ": influence", sim.Get(0xb2), c.want);
    }
}

void InfluenceByLevel(Test &t)
{
    World w;
    const Counted<cTSWantSimulator> simulator = Hold(cTSWantSimulator::Create());
    CheckInfluence(t, *simulator, {{0, 0, 100, 0, 15}, {1, 0, 100, 1, 30}, {4, 0, 100, 4, 75}, {2, 0, 20, 2, 20}});
    if (t.Equal("a message each", w.messages.mTypes.size(), size_t{4}))
        t.Equal("of influence", w.messages.mTypes.front(), 0x2d2fa4e8u);
    simulator->UpdateInfluence(nullptr);
    t.Equal("nobody: none", w.messages.mTypes.size(), size_t{4});
}

void InfluenceLimits(Test &t)
{
    World w;
    const Counted<cTSWantSimulator> simulator = Hold(cTSWantSimulator::Create());
    CheckInfluence(t, *simulator, {{9, 0, 200, 4, 75}, {-2, 0, 200, 0, 15}, {1, 10, 2, 1, 10}, {1, -30, -20, 1, 0},
                                   {0, 40, 5, 0, 15}});
}

void InfluenceCurves(Test &t)
{
    World w;
    Loading s;
    s.Start("influenceTuning", {"curve", "(1;10)(5;90)"});
    CheckInfluence(t, *s.simulator, {{0, 0, 100, 0, 10}, {1, 0, 100, 1, 30}, {4, 0, 100, 4, 90}});
    if (!t.True("an inverse", s.simulator->mInverseInfluenceCurve.object != nullptr)) return;
    auto *const inverse = As<ifaces::cITSPiecewiseFunction>(s.simulator->mInverseInfluenceCurve.object);
    t.Equal("the inverse at the lowest", inverse->Evaluate(10.0f), 1.0f);
    t.Equal("the inverse between", inverse->Evaluate(50.0f), 3.0f);
    t.Equal("the inverse at the highest", inverse->Evaluate(90.0f), 5.0f);
}

} // namespace

Area CareerTests()
{
    return {"careers, school and influence",
            {{"ages and their masks", &HumanAges},
             {"who goes to school or work", &SchoolAndWorkAges},
             {"young adults", &YoungAdults},
             {"pets' life stages", &PetsAreNotEmployable},
             {"career objects by kind", &CareersByKind},
             {"careers the tuning names", &TuningNamesCareers},
             {"a lot without adult careers", &NoAdultCareers},
             {"reward points spent", &RewardPointsSpent},
             {"reward points not overdrawn", &RewardPointsNotOverdrawn},
             {"influence by level", &InfluenceByLevel},
             {"influence within its limits", &InfluenceLimits},
             {"influence curves from the tuning", &InfluenceCurves}}};
}

} // namespace golden
