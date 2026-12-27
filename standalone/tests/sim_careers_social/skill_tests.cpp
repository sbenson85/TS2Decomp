// The skills the want system scores, their names' string numbers, and what a pet has learned: scores, the threshold at
// which a behaviour is learned, and the queries over them.
#include "areas.h"
#include "fakes.h"

#include "rz/cRZString.h"
#include "simantics/ServiceRefVector.h"
#include "ts/DataTableValue.h"
#include "ts/cTSDataTables.h"
#include "ts/cTSLearnedBehavior.h"
#include "ts/cTSSimSystem.h"
#include "ts/cTSWantSimulatorTuningLoader.h"

#include <set>
#include <string>

namespace golden {
namespace {

void ScoredSkills(Test &t)
{
    std::set<int16_t> skills;
    cTSWantSimulatorTuningLoader::CollectSkillIds(&skills);
    std::string all;
    for (const int16_t skill : skills) all += std::to_string(skill) + ";";
    t.Equal("the ids", all, "9;10;11;12;15;17;18;");
    cTSWantSimulatorTuningLoader::CollectSkillIds(&skills);
    t.Equal("once each", skills.size(), size_t{7});
}

void SkillsTheTuningNames(Test &t)
{
    World w;
    const Counted<cTSWantSimulator> simulator = Hold(cTSWantSimulator::Create());
    const Counted<cTSWantSimulatorTuningLoader> loader = Hold(new cTSWantSimulatorTuningLoader);
    loader->mOwner = simulator.get();
    loader->StartElement("wantSimulator", nullptr, 0, 0);
    const char *first[] = {"id", "9", "name", "x"}, *second[] = {"id", "0x12"}, *unknown[] = {"id", "99"};
    loader->StartElement("skill", first, 4, 0);
    loader->StartElement("skill", second, 2, 0);
    loader->StartElement("skill", unknown, 2, 0);
    std::string left;
    for (const int16_t skill : loader->mSkills) left += std::to_string(skill) + ";";
    t.Equal("unnamed skills", left, "10;11;12;15;17;");
}

void SkillStringNumbers(Test &t)
{
    struct Case {
        uint32_t kind;
        int32_t index;
    };
    for (const Case &c : {Case{1, 0x4a}, Case{2, 1}, Case{3, 2}, Case{6, 5}, Case{0xa, 9}, Case{0xb, 0xa},
                          Case{0xf, 0xe}, Case{0x12, 0x11}, Case{0x13, 0x20}, Case{0xa7, 1}})
        t.Equal("kind " + std::to_string(c.kind), cTSSimSystem::SkillStringIndex(c.kind), c.index);
}

// A pet with data tables that hold its scores, by behaviour id.
struct Pet {
    Pet() : sim(NewNeighbor(7, data)), tables(Hold(cTSDataTables::Create()))
    {
        cRZString name("learned");
        tables->AddTable(3, name.AsInterface());
        sim->SetRecord(tables.get());
    }
    void Score(int32_t behavior, int32_t score) { tables->SetValue(3, DataTableValue(behavior), DataTableValue(score)); }
    std::string Collect(uint32_t kinds, int32_t minimum)
    {
        ServiceRefVector found{};
        sim->RunRelationshipQuery(&found, kinds, minimum);
        std::string text;
        for (void **each = found.mFirst; each != found.mLast; ++each) {
            auto *const behavior = static_cast<cITSLearnedBehavior *>(*each);
            text += std::to_string(behavior->GetBehaviorId()) + "=" + std::to_string(behavior->GetScore()) +
                    (behavior->IsLearned() ? "*;" : ";");
        }
        found.Clear();
        return text;
    }
    PersonData data;
    Counted<cTSNeighbor> sim;
    Counted<cTSDataTables> tables;
};

void LearnedAtAThousand(Test &t)
{
    World w;
    Pet pet;
    pet.Score(11, 999);
    pet.Score(12, 1000);
    pet.Score(13, 1001);
    pet.Score(14, -5);
    t.Equal("every score", pet.Collect(1, -100), "11=999;12=1000*;13=1001*;14=-5;");
    t.Equal("from a minimum", pet.Collect(1, 1000), "12=1000*;13=1001*;");
    t.Equal("none high enough", pet.Collect(1, 2000), "");
}

void KindsAsked(Test &t)
{
    World w;
    Pet pet;
    pet.Score(11, 500);
    // A behaviour with no definition is of kind 0.
    t.Equal("kind 0 asked", pet.Collect(1, 0), "11=500;");
    t.Equal("other kinds", pet.Collect(0x3e, 0), "");
    cTSLearnedBehaviors behaviors;
    behaviors.SetTarget(static_cast<cITSNeighbor *>(pet.sim.get()));
    t.Equal("has kind 0", behaviors.HasKind(1), true);
    t.Equal("has no other", behaviors.HasKind(0x3e), false);
}

void TrainingProgress(Test &t)
{
    World w;
    Pet pet;
    for (int32_t score = 0; score <= 1000; score += 250) pet.Score(20, score);
    t.Equal("the last score counts", pet.Collect(1, 0), "20=1000*;");
    pet.Score(20, 750);
    t.Equal("forgotten again", pet.Collect(1, 0), "20=750;");
}

void NothingLearned(Test &t)
{
    World w;
    Pet pet;
    t.Equal("an empty table", pet.Collect(0x3f, 0), "");
    cTSLearnedBehaviors behaviors;
    t.Equal("no target", behaviors.HasKind(1), false);
    behaviors.SetTarget(static_cast<cITSNeighbor *>(pet.sim.get()));
    t.Equal("nothing of any kind", behaviors.HasKind(0x3f), false);
}

} // namespace

Area SkillTests()
{
    return {"skills and learned behaviours",
            {{"the skills the want system scores", &ScoredSkills},
             {"skills the tuning names", &SkillsTheTuningNames},
             {"skill string numbers", &SkillStringNumbers},
             {"a behaviour is learned at a thousand", &LearnedAtAThousand},
             {"behaviours by kind", &KindsAsked},
             {"training that goes up and down", &TrainingProgress},
             {"nothing learned", &NothingLearned}}};
}

} // namespace golden
