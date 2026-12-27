// The want simulator's cheat commands: aspiration, aspirationLevel, aspirationPoints and dumpWants.
#include "ts/cTSWantCheats.h"

#include "game/vtable.h"
#include "gz/cArguments.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/NbrPersonData.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSPerson.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSWantSimulator.h"

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <vector>

namespace {

using nGZCommandParser::cIArguments;

constexpr uint32_t kMessageRewardPoints = 0x2d2fa4e9;
constexpr int32_t kLowestMeter = -100, kHighestMeter = 100;

ifaces::cITSPerson *SelectedPerson() { return TSGlobals()->GetObjectTable()->GetSelectedPerson(); }

int32_t ToNumber(const char *text) { return std::strtol(text, nullptr, 0); }

} // namespace

// ---- aspiration ----

const char *cAspirationCheat::GetName() { return "aspiration"; }
// DEVIATION(prose): 0x487d90 our wording
const char *cAspirationCheat::GetDescription() { return "Adjusts aspiration score and reward points."; }

void cAspirationCheat::Execute(cIArguments *args)
{
    cITSWantSimulator *const wants = TSGlobals()->GetWantFearService();
    ifaces::cITSPerson *const person = SelectedPerson();
    if (!person) return;
    uint32_t count = 0;
    const char *const *const words = args->Positional(&count, 0, 2);
    // A word that is none of these, or that has no number after it, is passed over.
    for (uint32_t i = 0; i + 1 < count; ++i) {
        const cRZString word(words[i]);
        const char *const number = words[i + 1];
        if (word.IsEqual("meter", true)) {
            wants->SetAspirationScore(person, std::clamp(ToNumber(number), kLowestMeter, kHighestMeter), true);
        } else if (word.IsEqual("score", true)) {
            wants->SetAspirationScore(person, ToNumber(number), false);
        } else if (word.IsEqual("reward", true)) {
            const int32_t points = ToNumber(number);
            wants->SpendRewardPoints(person, wants->PositiveAttributeA1(person) - points);
        } else {
            continue;
        }
        ++i;
    }
}

// ---- aspirationLevel ----

const char *cAspirationLevelCheat::GetName() { return "aspirationLevel"; }
// DEVIATION(prose): 0x487da0 our wording
const char *cAspirationLevelCheat::GetDescription() { return "Puts the selected Sim at an aspiration level [0-5]."; }

namespace {
int32_t ToAspirationLevel(const cRZString &text)
{
    // ORIGINAL-BUG: the last name is "Platinum" compared as four letters long, so only "Plat" is that level; the whole
    // word is read as a number and gives level 0.
    constexpr const char *kLevelNames[] = {"Failure", "Bad", "Neutral", "Green", "Gold", "Plat"};
    for (int32_t level = 0; level < static_cast<int32_t>(std::size(kLevelNames)); ++level) {
        if (text.IsEqual(kLevelNames[level], false)) return level;
    }
    return ToNumber(text.ToChar());
}
} // namespace

void cAspirationLevelCheat::Execute(cIArguments *args)
{
    cITSWantSimulator *const wants = TSGlobals()->GetWantFearService();
    ifaces::cITSPerson *const person = SelectedPerson();
    if (!person) return;
    uint32_t count = 0;
    const char *const *const words = args->Positional(&count, 1, 1);
    if (count > 0) wants->MidpointScoreForPerson(person, ToAspirationLevel(cRZString(words[0])));
}

// ---- aspirationPoints ----

const char *cAspirationPointsCheat::GetName() { return "aspirationPoints"; }
// DEVIATION(prose): 0x487db0 our wording
const char *cAspirationPointsCheat::GetDescription()
{
    return "[num] adds reward points to the selected Sim.";
}

void cAspirationPointsCheat::Execute(cIArguments *args)
{
    using namespace wantsim;
    ifaces::cITSPerson *const person = SelectedPerson();
    uint32_t count = 0;
    const char *const *const words = args->Positional(&count, 1, 1);
    if (count == 0 || !person) return;
    const int32_t extra = ToNumber(words[0]);
    const int32_t points = static_cast<int16_t>(person->GetPersonData(kPersonRewardPoints, 1)) * kStoredUnit + extra;
    person->SetPersonData(kPersonRewardPoints, static_cast<uint32_t>(points / kStoredUnit), 1);
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(kMessageRewardPoints);
    message->SetIGZUnknown(As<cIGZUnknown>(person));
    As<ifaces::cIGZMessageServer2>(GetCachedMessageServer())->MessagePost(message.Get(), false);
}

// ---- dumpWants ----

const char *cDumpWants::GetName() { return "dumpWants"; }
// DEVIATION(prose): 0x487dc0 our wording
const char *cDumpWants::GetDescription() { return "Prints how the active Sim's wants score."; }

uint16_t __cdecl cDumpWants::FindNeighborId(const cRZString &idOrName)
{
    ifaces::cITSNeighborManager *const neighbors = TSGlobals()->GetNeighborManager();
    if (const auto id = static_cast<int16_t>(ToNumber(idOrName.ToChar())))
        return neighbors->GetNeighbor(id, true) ? static_cast<uint16_t>(id) : 0;
    for (int16_t id = neighbors->NextNeighborId(0, false); id != 0; id = neighbors->NextNeighborId(id, false)) {
        cRZString name;
        neighbors->GetNeighbor(id, true)->GetPersonData()->GetFirstName(&name);
        if (name.CompareTo(idOrName, false) == 0) return static_cast<uint16_t>(id);
    }
    return 0;
}

namespace {

enum class Job { kDump, kHistory, kClear, kRecheck, kUnpurge, kDebugXml, kVerify, kSkipCheckTree, kMakeTest, kRunTest, kImport, kExport };

constexpr struct {
    const char *word;
    Job job;
} kJobs[] = {
    {"history", Job::kHistory},
    {"clear", Job::kClear},
    {"recheck", Job::kRecheck},
    {"unpurge", Job::kUnpurge},
    {"ids", Job::kDebugXml},
    {"verify", Job::kVerify},
    {"skipCheckTree", Job::kSkipCheckTree},
    {"makeTest", Job::kMakeTest},
    {"runTest", Job::kRunTest},
    {"import", Job::kImport},
    {"export", Job::kExport},
};

Job JobNamed(const cRZString &word)
{
    for (const auto &entry : kJobs)
        if (word.IsEqual(entry.word, false)) return entry.job;
    return Job::kDump;
}

} // namespace

// The switches: -a keeps the options of the last dump, -d prints plain names, -v verifies every string. (The original
// also asks for -f, and does nothing with the answer.)
void cDumpWants::Execute(cIArguments *args)
{
    const bool keepOptions = args->HasSwitch("a");
    const bool plainNames = args->HasSwitch("d");
    const bool allStrings = args->HasSwitch("v");
    uint32_t count = 0;
    const char *const *const words = args->Positional(&count, 0, 2);
    cITSWantSimulator *const wants = TSGlobals()->GetWantFearService();

    Job job = Job::kDump;
    uint16_t sim = 0;
    if (count > 0) {
        job = JobNamed(cRZString(words[0]));
        if (job == Job::kMakeTest) {
            wants->SaveTreeTestCase();
            return;
        }
        if (job == Job::kRunTest) {
            wants->RunTreeTests();
            return;
        }
        if (job == Job::kSkipCheckTree) wants->TogglePaused();
        if (job == Job::kDump) sim = FindNeighborId(cRZString(words[0]));
        else if (count > 1) sim = FindNeighborId(cRZString(words[1]));
        if (job == Job::kUnpurge) {
            const auto &persons =
                *static_cast<const std::vector<ifaces::cITSPerson *> *>(TSGlobals()->GetObjectTable()->GetPersonsVector());
            for (ifaces::cITSPerson *const person : persons) wants->ClearMemoryFlags(static_cast<int16_t>(person->GetSimRow()));
        }
    }
    if (sim == 0) {
        ifaces::cITSPerson *const person = SelectedPerson();
        if (!person) return;
        sim = person->GetSimRow();
        if (sim == 0) return;
    }

    const auto id = static_cast<int16_t>(sim);
    switch (job) {
    case Job::kDebugXml: wants->WriteDebugXml(); break;
    case Job::kVerify: wants->ValidateDefinitions(allStrings); break;
    case Job::kClear: wants->ResetMemories(id); break;
    case Job::kRecheck: wants->RecheckWants(id); break;
    case Job::kImport: wants->LoadMemoryHistory(id); break;
    case Job::kExport: wants->SaveMemoryHistory(id); break;
    default: wants->DumpScoredWants(id, job == Job::kHistory, plainNames, keepOptions); break;
    }
}
