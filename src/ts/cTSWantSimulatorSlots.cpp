// cTSWantSimulator: what an event does to a sim's wants and fears, and the numbers that hang on it: the aspiration score,
// the reward points and the influence (the slots only the game's vtable reaches have no hook).
//   0x48d210 Create                       the class factory
//   0x491960 ForEachWantOf (slot 34)      an event happened to a sim, or to each sim its want's tree names
//   0x491140 RecordEvent                  ... to one sim: remembered, and the wants it fulfils paid out
//   0x487250 ApplyScore, 0x491bb0 RunFeedbackTree, 0x48dcc0 CollectSimArray, 0x4963e0 SnapshotWants
//   0x487790 ChooseLifetimeWant, 0x4944c0 RollLifetimeWant (slot 37), 0x494540 RecheckWants (slot 36)
//   0x495d00 / 0x495e30 (slots 39, 40)    the aspiration score set; 0x492840 ValueForScore (slot 43)
//   0x496a20 WantClampInfluence, 0x48ec20 UpdateInfluence (slot 44), 0x496930 SpendRewardPoints (slot 31)
//   0x496010 / 0x4962c0 (slots 50, 51), 0x497480 (slot 46), 0x48d840 (slot 25), 0x48dad0 (slot 27)
//   0x497590 ValidateDefinitions (slot 54), 0x495360 CollectVisibleWants
// 0x486050 and 0x486110, which the original calls all over, are std::map::operator[].
#include "ts/cTSWantSimulator.h"

#include "game/vtable.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/BconTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/SimServiceC.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cIGZPersistResourceManager.h"
#include "ifaces/cITSBehavior.h"
#include "ifaces/cITSBehaviorConstants.h"
#include "ifaces/cITSDataTables.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSPersistSystem.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSPiecewiseFunction.h"
#include "ifaces/cTSBehavior.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeSim.h"
#include "rz/CountedRefVector.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZRandom.h"
#include "rz/cRZString.h"
#include "simantics/BconTable.h"
#include "ts/DataTableValue.h"
#include "ts/cTSString.h"
#include "ts/cTSWantDefinition.h"
#include "ts/cTSWantInstance.h"
#include "ts/cTSWantNode.h"
#include "ts/cTSWantTreeManager.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <set>
#include <vector>

namespace {

using namespace wantsim;
using WantInstanceRef = cRZAutoRefCount<cITSWantInstance>;

constexpr int32_t kHighestWord = 0x7fff;

// ---- messages ----

constexpr uint32_t kMessageAspirationScore = 0x2d2fa4e7;
constexpr uint32_t kMessageInfluence = 0x2d2fa4e8;
constexpr uint32_t kMessageRewardPoints = 0x2d2fa4e9;
constexpr uint32_t kMessageSlotCount = 0x0ea990bf;
constexpr uint32_t kMessageValue48 = 0x0ea990d1;

using MessageRef = cRZAutoRefCount<cRZMessage2Standard>;

MessageRef NewPersonMessage(uint32_t type, void *person)
{
    MessageRef message(new cRZMessage2Standard);
    message->SetType(type);
    message->SetIGZUnknown(As<cIGZUnknown>(person));
    return message;
}

void Post(const MessageRef &message)
{
    As<ifaces::cIGZMessageServer2>(GetCachedMessageServer())->MessagePost(message.Get(), false);
}

// ---- small helpers ----

// A text of a string table.
class ScopedTSString {
public:
    ScopedTSString(uint16_t table, uint16_t entry, uint32_t group)
    {
        mString.Construct(table, entry, group, cTSString::kStringTableType);
    }
    ~ScopedTSString() { mString.Destruct(); }
    ScopedTSString(const ScopedTSString &) = delete;
    ScopedTSString &operator=(const ScopedTSString &) = delete;
    const cIGZString &Text() const { return *mString.AsInterface(); }

private:
    cTSString mString;
};

ifaces::cITSPerson *PersonOf(const WantSimContext &context) { return As<ifaces::cITSPerson>(context.person); }

int16_t PersonData(ifaces::cITSPerson *person, PersonDataField field)
{
    return static_cast<int16_t>(person->GetPersonData(field, 1));
}
int16_t PersonData(ifaces::cITSNeighbor *neighbor, PersonDataField field)
{
    return static_cast<int16_t>(neighbor->GetAttribute(field));
}

bool IsEmptyName(cRZString *name) { return name->IsEqual("", 0xffffffffu, true); }

uint32_t AgeStage(int16_t age) { return As<ifaces::SimServiceC>(GetCachedSingletonC())->MapAgeStage(age); }

void SetWant(WantRef &ref, cITSWantInstance *want)
{
    if (ref.object == want) return;
    if (want) want->AddRef();
    void *const old = ref.object;
    ref.object = want;
    if (old) As<cITSWantInstance>(old)->Release();
}

// ---- the aspiration score ----

constexpr int32_t kLowestScore = -100, kHighestScore = 100;
constexpr int32_t kLowestValue = -0x50000, kHighestValue = 0x4fff6;

constexpr uint32_t kBandEnds = 7;

// The aspiration values an age's thresholds allow.
struct ValueRange {
    int32_t lowest;
    int32_t highest;
    int32_t Clamp(int32_t value) const { return std::min(highest, std::max(lowest, value)); }
};
ValueRange RangeOf(const std::vector<int32_t> &thresholds)
{
    return {thresholds.empty() ? -1000 : thresholds.front(), thresholds.size() < kBandEnds ? 16000 : thresholds[kBandEnds - 1]};
}

// ---- influence ----

constexpr int32_t kHighestInfluenceLevel = 4;
constexpr int32_t kInfluencePerLevel = 15; // without a curve
constexpr uint32_t kInfluenceTuning = 0x156;
constexpr uint32_t kBoundlessInfluenceFactor = 0xf;

int32_t ClampInfluenceLevel(int16_t level) { return std::clamp<int32_t>(level, 0, kHighestInfluenceLevel); }

// `influence` between what the sim keeps in any case and what a sim of this level can have.
int32_t LimitInfluence(int16_t influence, int16_t lowest, int32_t level, void *curve)
{
    const int32_t next = level + 1;
    const float most = curve ? As<ifaces::cITSPiecewiseFunction>(curve)->Evaluate(static_cast<float>(next))
                             : static_cast<float>(next * kInfluencePerLevel);
    return std::clamp<int32_t>(std::min<int32_t>(std::max(influence, lowest), static_cast<int32_t>(most)), 0, kHighestWord);
}

bool HasBoundlessInfluence(ifaces::cITSNeighbor *neighbor)
{
    static constexpr char kEntry[] = "Boundless Influence";
    ifaces::cITSDataTables *const tables = neighbor->GetDataTables(1);
    const DataTableValue key(kEntry);
    return tables->HasEntry(1, &key) && tables->GetBoolEntry(1, kEntry);
}

// How often a gain counts for a sim with boundless influence. The live sim's own behaviour may bring its own tuning.
int16_t BoundlessFactor(ifaces::cITSPerson *person)
{
    auto *const selector = As<ifaces::cITSObjectSelector>(person->GetSimObject()->GetObjectInfo());
    cRZAutoRefCount<ifaces::cITSBehaviorConstants> constants;
    As<ifaces::cITSBehavior>(selector->GetBehavior())
        ->GetConstants(kInfluenceTuning, kBconTableInterfaceId, constants.AsPPVoid());
    return constants->GetConstant(kBoundlessInfluenceFactor);
}
int16_t BoundlessFactor()
{
    cRZAutoRefCount<cIGZUnknown> tuning;
    GetBconTable(kInfluenceTuning, kBconTableInterfaceId, tuning.AsPPVoid());
    return As<ifaces::BconTable>(tuning.Get())->GetValue(kBoundlessInfluenceFactor);
}

} // namespace

// 0x48d210: what the class factory of the want simulator's class id makes.
cTSWantSimulator *cTSWantSimulator::Create() { return new cTSWantSimulator; }

// 0x54e620: whether two parameters are about the same thing.
bool WantInstanceParam::Matches(const WantInstanceParam *other) const
{
    if (kind != other->kind) return false;
    switch (kind) {
    case 0: return extra == other->extra;
    case 1:
    case 4: return static_cast<int16_t>(value) == static_cast<int16_t>(other->value) && extra == other->extra;
    case 2:
    case 3:
    case 5:
    case 6: return value == other->value && extra == other->extra;
    default: return false;
    }
}

// ======================================================================================================================
// Lookups
// ======================================================================================================================

// Slot 25: the wants of one category flag; an empty list for a flag that is none (8 is not one either).
WantRefList *cTSWantSimulator::GetCategoryWants(uint32_t category)
{
    static WantRefList none;
    switch (category) {
    case 0x1:
    case 0x2:
    case 0x4:
    case 0x10:
    case 0x20:
    case 0x40:
    case 0x80:
    case 0x100: {
        const auto found = mCategoryWants.find(static_cast<int32_t>(category));
        return found == mCategoryWants.end() ? &none : &found->second;
    }
    default: return &none;
    }
}

// Slot 27: a text of the string table of wantable object category `key`.
void cTSWantSimulator::GetWantText(uint32_t key, uint32_t index, cIGZString *out)
{
    const auto category = static_cast<int16_t>(key);
    const auto found = mMap7c.find(category);
    if (found == mMap7c.end()) {
        cRZString text;
        text.Sprintf("<unnammed wantable object category %d>", static_cast<int>(category));
        out->Copy(text);
        return;
    }
    auto *const persist =
        static_cast<ifaces::cITSPersistSystem *>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
    const uint32_t group = persist->GetGroupIdForPathChars("Wants");
    const ScopedTSString text(static_cast<uint16_t>(found->second.third), static_cast<uint16_t>(index), group);
    out->Copy(text.Text());
}

// ======================================================================================================================
// The aspiration score, the reward points and the influence
// ======================================================================================================================

// Slot 31.
void cTSWantSimulator::SpendRewardPoints(ifaces::cITSPerson *person, int32_t amount)
{
    const auto left = static_cast<int16_t>(PersonData(person, kPersonRewardPoints) - amount / kStoredUnit);
    person->SetPersonData(kPersonRewardPoints, static_cast<uint16_t>(std::max<int16_t>(left, 0)), 1);
    Post(NewPersonMessage(kMessageRewardPoints, person));
}

// Slot 43: the aspiration value that shows as `score` at an age: ScoreForValue the other way round.
int32_t cTSWantSimulator::ValueForScore(int32_t key, int32_t score)
{
    score = std::clamp(score, kLowestScore, kHighestScore);
    uint32_t band = kBandEnds - 2;
    while (band > 0 && score < kBandScores[band]) --band;
    const float from = static_cast<float>(kBandScores[band]);
    const float width = static_cast<float>(kBandScores[band + 1] - kBandScores[band]);
    const float fraction = std::clamp((static_cast<float>(score) - from) / width, 0.0f, 1.0f);

    const std::vector<int32_t> &thresholds = mLevelTables[key];
    int32_t value = 0;
    if (thresholds.size() >= kBandEnds) {
        const int32_t start = thresholds[band];
        value = static_cast<int32_t>(
            std::lrintf(static_cast<float>(thresholds[band + 1] - start) * fraction + static_cast<float>(start)));
    }
    return std::clamp(RangeOf(thresholds).Clamp(value), kLowestValue, kHighestValue);
}

// Slot 39: the score of a sim that need not be there, given as the score or as the value behind it.
void cTSWantSimulator::SetNeighborAspirationScore(ifaces::cITSNeighbor *neighbor, int32_t value, uint8_t isScore)
{
    if (!neighbor) return;
    if (ifaces::cITSNeighbor *const known =
            TSGlobals()->GetNeighborManager()->GetNeighbor(static_cast<int16_t>(neighbor->GetId()), 1)) {
        void *const live = TSGlobals()->GetObjectTable()->FindObjectByHandle(known->GetPersonDataId());
        if (live && PersonData(As<ifaces::cITSPerson>(live), kPersonAspirationFixed) != 0) return;
    }
    const auto stage = static_cast<int32_t>(AgeStage(PersonData(neighbor, kPersonAge)));
    int32_t score;
    if (isScore) {
        score = std::clamp(value, kLowestScore, kHighestScore);
        value = ValueForScore(stage, score);
    } else {
        value = std::clamp(value, kLowestValue, kHighestValue);
        score = ScoreForValue(stage, value);
    }
    neighbor->SetAttribute(kPersonAspirationValue, static_cast<uint16_t>(value / kStoredUnit));
    neighbor->SetAttribute(kPersonAspirationScore, static_cast<uint16_t>(score));
}

// Slot 40: the same for a sim on the lot. No caller reads a result.
uint32_t cTSWantSimulator::SetAspirationScore(void *person, int32_t value, uint32_t isScore)
{
    auto *const sim = As<ifaces::cITSPerson>(person);
    if (!sim || PersonData(sim, kPersonAspirationFixed) != 0) return 0;
    const auto stage = static_cast<int32_t>(sim->GetMappedAgeStage());
    int32_t score;
    if (static_cast<uint8_t>(isScore)) {
        score = std::clamp(value, kLowestScore, kHighestScore);
        value = ValueForScore(stage, score);
    } else {
        value = std::clamp(value, kLowestValue, kHighestValue);
        score = ScoreForValue(stage, value);
    }
    sim->SetPersonData(kPersonAspirationValue, static_cast<uint16_t>(value / kStoredUnit), 1);
    sim->SetPersonData(kPersonAspirationScore, static_cast<uint16_t>(score), 1);
    Post(NewPersonMessage(kMessageAspirationScore, sim));
    return 0;
}

// 0x496a20: the influence of a sim brought back within its level's limits.
void __cdecl WantClampInfluence(ifaces::cITSPerson *person, void *curve)
{
    const int16_t influence = PersonData(person, kPersonInfluence);
    const int32_t level = ClampInfluenceLevel(PersonData(person, kPersonInfluenceLevel));
    const int16_t lowest = PersonData(person, kPersonLowestInfluence);
    const int32_t limited = LimitInfluence(influence, lowest, level, curve);
    person->SetMirroredDataB0(static_cast<uint32_t>(level));
    person->SetMirroredDataB2(static_cast<uint32_t>(limited));
}

// Slot 44.
void cTSWantSimulator::UpdateInfluence(ifaces::cITSPerson *person)
{
    if (!person) return;
    WantClampInfluence(person, mInfluenceCurve.object);
    Post(NewPersonMessage(kMessageInfluence, person));
}

// 0x487250: what fulfilled wants and fears are worth, given to the live sim, or to the neighbour when it is not there.
void cTSWantSimulator::ApplyScore(WantSimContext *context, int32_t score, int32_t influence)
{
    ifaces::cITSNeighbor *const neighbor = context->neighbor;
    if (ifaces::cITSPerson *const person = PersonOf(*context)) {
        const ValueRange range = RangeOf(mLevelTables[static_cast<int32_t>(person->GetMappedAgeStage())]);
        if (PersonData(person, kPersonAspirationFixed) == 0) {
            const int32_t value = range.Clamp(PersonData(person, kPersonAspirationValue) * kStoredUnit + score);
            person->SetPersonData(kPersonAspirationValue, static_cast<uint16_t>(value / kStoredUnit), 1);
            person->SetPersonData(kPersonAspirationScore, static_cast<uint16_t>(ScoreAttributeA2(person, 1)), 1);
        }
        const int32_t rewards = PersonData(person, kPersonRewardPoints) + score / kStoredUnit;
        person->SetPersonData(kPersonRewardPoints, static_cast<uint32_t>(std::clamp(rewards, 0, kHighestWord)), 1);

        int32_t total = PersonData(person, kPersonInfluence);
        if (influence >= 0 && HasBoundlessInfluence(neighbor)) total += BoundlessFactor(person) * influence;
        else total += influence;
        person->SetPersonData(kPersonInfluence, static_cast<uint16_t>(total), 1);
        WantClampInfluence(person, mInfluenceCurve.object);
        return;
    }
    if (!neighbor) return;

    const ValueRange range = RangeOf(mLevelTables[static_cast<int32_t>(AgeStage(PersonData(neighbor, kPersonAge)))]);
    const int32_t value = range.Clamp(PersonData(neighbor, kPersonAspirationValue) * kStoredUnit + score);
    neighbor->SetAttribute(kPersonAspirationValue, static_cast<uint16_t>(value / kStoredUnit));
    neighbor->SetAttribute(kPersonAspirationScore, static_cast<uint16_t>(ScoreMotiveA2(neighbor, 1)));
    const int32_t rewards = PersonData(neighbor, kPersonRewardPoints) + score / kStoredUnit;
    neighbor->SetAttribute(kPersonRewardPoints, static_cast<uint16_t>(std::clamp(rewards, 0, kHighestWord)));

    // ORIGINAL-BUG: the influence counts once here and again below, so a sim away from the lot gains or loses it twice.
    int32_t total = PersonData(neighbor, kPersonInfluence) + influence;
    if (influence >= 0 && HasBoundlessInfluence(neighbor)) total += BoundlessFactor() * influence;
    else total += influence;
    neighbor->SetAttribute(kPersonInfluence, static_cast<uint16_t>(total));

    const int16_t stored = PersonData(neighbor, kPersonInfluence);
    const int32_t level = ClampInfluenceLevel(PersonData(neighbor, kPersonInfluenceLevel));
    neighbor->SetAttribute(kPersonInfluenceLevel, static_cast<uint16_t>(level));
    const int32_t limited =
        LimitInfluence(stored, PersonData(neighbor, kPersonLowestInfluence), level, mInfluenceCurve.object);
    neighbor->SetAttribute(kPersonInfluence, static_cast<uint16_t>(limited));
}

// ======================================================================================================================
// Events
// ======================================================================================================================

// 0x48dcc0: the sims `treeName` names. The tree, run on the want object, leaves the id of an object whose first array is the
// list; `out` stays as it was when anything is missing.
void cTSWantSimulator::CollectSimArray(cRZString *treeName, int16_t simId, WantSimIdList *out)
{
    const cRZAutoRefCount<ifaces::cTSObject> object(As<ifaces::cTSObject>(FindWantObject()));
    void *const behavior = mWantDefRecordObject.object;
    if (!behavior || !object || IsEmptyName(treeName)) return;
    const auto treeId = static_cast<uint16_t>(As<ifaces::cTSBehavior>(behavior)->FindTree(treeName, 0, 0));
    if (treeId == 0) return;

    uint16_t arguments[] = {static_cast<uint16_t>(simId), 0, 0, 0};
    const uint16_t objectId = object->GetObjectId();
    if (!object->GetTreeSim()->CallTree(As<ifaces::TreeOwner>(behavior), objectId, treeId, objectId, 2, arguments, 0, 0)) return;

    auto *const holder = As<ifaces::cTSObject>(TSGlobals()->GetObjectTable()->FindObject(object->GetArgument(0)));
    if (!holder || holder->GetCinematicTargetCount() <= 0) return;
    if (const auto *const sims = static_cast<const WantSimIdList *>(holder->GetCinematicTarget(0))) *out = *sims;
}

// Slot 34: the event of want `guid` happened. A want whose definition has a sim array tree is about the sims the tree names;
// only a want without one has a result, whether the event fulfilled anything.
uint32_t cTSWantSimulator::ForEachWantOf(uint32_t simId, uint32_t guid, const WantInstanceParam *param, uint32_t extra)
{
    cITSWantDefinition *const definition = GetWantDefinition(guid);
    if (!definition) return 0;
    const auto sim = static_cast<int16_t>(simId);
    cRZString *const treeName = definition->GetSimArrayTree();
    if (IsEmptyName(treeName)) return RecordEvent(sim, guid, param, extra);

    WantSimIdList sims;
    CollectSimArray(treeName, sim, &sims);
    for (const uint16_t each : sims) RecordEvent(static_cast<int16_t>(each), guid, param, extra);
    return 0;
}

// The wants and fears a sim has now, kept in +0x50 and +0x58 until its update is done.
void cTSWantSimulator::KeepCurrentWants(int16_t simId)
{
    mMap50[simId] = mWants[simId];
    mMap58[simId] = mFears[simId];
}

// 0x4963e0 (it takes the sim's context by value; the hook's adapter does): KeepCurrentWants, and none of them has happened.
void cTSWantSimulator::SnapshotWants(int16_t simId)
{
    KeepCurrentWants(simId);
    for (const WantRefList *list : {&mWants[simId], &mFears[simId]})
        for (uint32_t i = 0; i < list->Size(); ++i)
            if (cITSWantInstance *const want = list->At(i)) want->SetId(0);
}

// 0x491140: the event of want `guid` happened to a sim. It becomes a memory; every want (or fear) it matches is fulfilled
// and leaves its slot, and the sim gets what they are worth. A match with the lifetime want keeps that want. Returns whether
// anything was fulfilled.
bool cTSWantSimulator::RecordEvent(int16_t simId, uint32_t guid, const WantInstanceParam *param, uint32_t extra)
{
    WantSimContext context(simId);
    if (!context.neighbor || PersonData(context.neighbor, kPersonWantsNotLoadable) != 0) return false;
    if (!context.person && !mMemoryStores.contains(simId)) RestoreSimWants(static_cast<uint32_t>(simId));

    const WantInstanceRef memory(new cTSWantInstance(simId, guid, param, nullptr, nullptr));
    WantMemoryStore *const store = GetMemoryStore(simId);
    store->AddMemory(As<ifaces::cITSWantInstance>(memory.Get()));

    int32_t score = 0, influence = 0;
    bool fulfilled = false;
    auto takeWorth = [&](cITSWantInstance *want) { // the memory shows the worth of the last one
        score += want->GetScore();
        memory->SetScore(want->GetScore());
        influence += want->GetInfluence();
        memory->SetInfluence(want->GetInfluence());
        memory->SetWantNode(want->GetWantNode());
        want->SetId(static_cast<uint32_t>(store->AdvanceToTick()));
    };

    cITSWantInstance *const lifetime = As<cITSWantInstance>(mLifetimeWants[simId].object);
    if (lifetime && !lifetime->HasId() && lifetime->MatchesEvent(static_cast<const cTSWantInstance *>(memory.Get()))) {
        takeWorth(lifetime);
        fulfilled = true;
    }
    WantRefList &list = memory->GetDefinition()->IsFear() ? mFears[simId] : mWants[simId];
    void *match = nullptr;
    for (int32_t index; (index = IndexOfMatchingEvent(memory.Get(), &list, &match)) >= 0;) {
        if (!fulfilled && !mPendingSims.contains(simId)) SnapshotWants(simId);
        fulfilled = true;
        cITSWantInstance *const want = As<cITSWantInstance>(match);
        takeWorth(want);
        want->SetLocked(false);
        list.SetAt(static_cast<uint32_t>(index), nullptr);
    }

    if (fulfilled) {
        ApplyScore(&context, score, influence);
        QueueSimUpdate(simId, kUpdateAfterChange);
        if (context.person) Post(NewPersonMessage(kMessageAspirationScore, context.person));
    } else {
        score = memory->GetScore();
        memory->SetScore(0);
        influence = memory->GetInfluence();
        memory->SetInfluence(0);
    }
    RunFeedbackTree(&context, memory.Get(), fulfilled, score, influence, extra);
    return fulfilled;
}

// 0x491bb0: the feedback tree of the want's definition, which shows the player what the event was worth.
void cTSWantSimulator::RunFeedbackTree(WantSimContext *context, cITSWantInstance *want, bool fulfilled, int32_t score,
                                       int32_t influence, uint32_t extra)
{
    const int16_t *const personData = context->attributes;
    if (!personData) return;
    const cRZAutoRefCount<ifaces::cTSObject> object(As<ifaces::cTSObject>(FindWantObject()));
    void *const behavior = mWantDefRecordObject.object;
    if (!behavior || !object) return;
    cRZString *const treeName = want->GetDefinition()->GetFeedbackTree();
    if (IsEmptyName(treeName)) return;
    const auto treeId = static_cast<uint16_t>(As<ifaces::cTSBehavior>(behavior)->FindTree(treeName, 0, 0));
    if (treeId == 0) return;

    // The aspiration before the event.
    const int32_t valueBefore = personData[kPersonAspirationValue] * kStoredUnit - (fulfilled ? score : 0);
    const int32_t scoreBefore = ScoreForValue(static_cast<int32_t>(AgeStage(personData[kPersonAge])), valueBefore);
    const uint32_t guid = want->GetGuid();
    const uint32_t subject = want->GetParamGuid();
    uint16_t arguments[] = {
        static_cast<uint16_t>(context->simId),
        static_cast<uint16_t>(guid),
        static_cast<uint16_t>(guid >> 16),
        static_cast<uint16_t>(want->GetParamSimId()),
        static_cast<uint16_t>(subject),
        static_cast<uint16_t>(subject >> 16),
        static_cast<uint16_t>(want->GetParam()->value),
        static_cast<uint16_t>(want->GetParam()->extra),
        static_cast<uint16_t>(fulfilled),
        static_cast<uint16_t>(score),
        static_cast<uint16_t>(want->GetDefinition()->GetLevel()),
        static_cast<uint16_t>(valueBefore / kStoredUnit),
        static_cast<uint16_t>(scoreBefore),
        static_cast<uint16_t>(extra),
        static_cast<uint16_t>(influence),
    };
    const uint16_t objectId = object->GetObjectId();
    object->GetTreeSim()->CallTree(As<ifaces::TreeOwner>(behavior), objectId, treeId, objectId, 2, arguments, 0, 0);
}

// ======================================================================================================================
// The slots of a sim
// ======================================================================================================================

// Empties the slots whose want is neither locked nor allowed any more. Returns whether there were any.
bool cTSWantSimulator::DropDisallowedWants(WantSimContext *context, WantRefList *list)
{
    bool dropped = false;
    for (uint32_t i = 0; i < list->Size(); ++i) {
        cITSWantInstance *const want = list->At(i);
        if (!want || want->IsLocked()) continue;
        if (IsWantAllowed(As<ifaces::cITSWantInstance>(want)) && PassesCheckTree(context, want)) continue;
        list->SetAt(i, nullptr);
        dropped = true;
    }
    return dropped;
}

// Slot 36.
void cTSWantSimulator::RecheckWants(int16_t simId)
{
    WantSimContext context(simId);
    if (!mPendingSims.contains(context.simId)) SnapshotWants(context.simId);
    const bool droppedWants = DropDisallowedWants(&context, &mWants[context.simId]);
    const bool droppedFears = DropDisallowedWants(&context, &mFears[context.simId]);
    CheckResults().clear();
    if (droppedWants || droppedFears) QueueSimUpdate(context.simId, kUpdateAfterChange);
}

// 0x487790: the sim's lifetime want: one of the default wants it could have, any of them or the one after its present one.
void cTSWantSimulator::ChooseLifetimeWant(WantSimContext *context, uint8_t checkTrees, uint8_t random)
{
    if (!context->neighbor) return;
    WantRefList candidates;
    for (uint32_t i = 0; i < mDefaultWants.Size(); ++i) {
        cITSWantInstance *const want = mDefaultWants.At(i);
        if (IsWantAllowed(As<ifaces::cITSWantInstance>(want)) && (!checkTrees || PassesCheckTree(context, want)))
            candidates.PushBack(want);
    }
    CheckResults().clear();

    WantInstanceRef chosen;
    if (candidates.Size() != 0) {
        uint32_t index = 0;
        if (random) {
            cRZRandomSuper generator;
            generator.Construct(0xffffffffu);
            index = generator.RandomUint32Uniform(candidates.Size());
        } else if (cITSWantInstance *const current = As<cITSWantInstance>(mLifetimeWants[context->simId].object)) {
            while (index < candidates.Size() && !(candidates.At(index)->GetGuid() == current->GetGuid() &&
                                                  candidates.At(index)->GetParam()->Matches(current->GetParam())))
                ++index;
            if (++index >= candidates.Size()) index = 0;
        }
        cITSWantInstance *const model = candidates.At(index);
        chosen = new cTSWantInstance(context->simId, model->GetGuid(), model->GetParam(), nullptr, nullptr);
    }
    SetWant(mLifetimeWants[context->simId], chosen.Get());
}

// Slot 37.
void cTSWantSimulator::RollLifetimeWant(int16_t simId, uint8_t checkTrees, uint8_t random)
{
    WantSimContext context(simId);
    ChooseLifetimeWant(&context, checkTrees, random);
}

// Slot 46: also turns the ageing of memories on or off.
void cTSWantSimulator::ClearMemoryFlags(int16_t simId)
{
    MemoryList memories;
    GetMemoryStore(simId)->CollectMemories(&memories, true);
    for (MemoryNode *it = memories.head->next; it != memories.head; it = it->next) {
        cITSWantInstance *const memory = As<cITSWantInstance>(it->memory);
        memory->SetFulfilled(false);
        memory->SetTransient(false);
    }
    mDebugOptions.agesMemories = !mDebugOptions.agesMemories;
}

// Slot 50: how many want and fear slots a sim has. New ones get filled by an update. No caller reads a result.
uint32_t cTSWantSimulator::SetSlotCounts(uint32_t sim, uint32_t wantSlots, uint32_t fearSlots)
{
    const auto simId = static_cast<int16_t>(sim);
    if (!mMemoryStores.contains(simId)) RestoreSimWants(sim);
    WantRefList &wants = mWants[simId];
    WantRefList &fears = mFears[simId];
    const uint32_t oldWants = wants.Size(), oldFears = fears.Size();
    ResizeCounted(&wants, wantSlots);
    ResizeCounted(&fears, fearSlots);

    if (static_cast<int32_t>(wantSlots) > static_cast<int32_t>(oldWants) ||
        static_cast<int32_t>(fearSlots) > static_cast<int32_t>(oldFears)) {
        if (!mPendingSims.contains(simId)) KeepCurrentWants(simId);
        QueueSimUpdate(simId, kUpdateAfterChange);
    }
    if (wantSlots != oldWants || fearSlots != oldFears) {
        const WantSimContext context(simId);
        const MessageRef message = NewPersonMessage(kMessageSlotCount, context.person);
        message->SetData1(oldWants);
        message->SetData2(oldFears);
        Post(message);
    }
    return 0;
}

// Slot 51: what Value48 (slot 19) answers, stored one lower. The message carries the value before.
void cTSWantSimulator::SetValue48(int16_t simId, int32_t value)
{
    int16_t &stored = mMap48[simId];
    const int16_t old = stored;
    const auto changed = static_cast<int16_t>(value - 1);
    if (changed == old) return;
    stored = changed;
    const WantSimContext context(simId);
    const MessageRef message = NewPersonMessage(kMessageValue48, context.person);
    message->SetData1(static_cast<uint32_t>(old + 1));
    Post(message);
}

// ======================================================================================================================
// Checking the definitions
// ======================================================================================================================

// 0x495360: the ids of the wants that some visible node of a want tree is about.
void cTSWantSimulator::CollectVisibleWants(std::set<uint32_t> *out)
{
    out->clear();
    for (const auto &[id, root] : *As<cITSWantTreeManager>(mDefinitions.object)->GetTrees()) {
        std::vector<cITSWantNode *> nodes{As<cITSWantNode>(root.Get())};
        for (size_t i = 0; i < nodes.size(); ++i) {
            cITSWantNode *const node = nodes[i];
            if (node->IsVisible()) out->insert(node->GetDefinition()->GetId());
            for (const WantNodeRef &child : *node->GetChildren()) nodes.push_back(child.Get());
        }
    }
}

// Slot 54: loads the icons, texts and trees of every want definition. The release build no longer reports what is missing
// (an icon only for a want in CollectVisibleWants), so all that is left is that they get loaded.
void cTSWantSimulator::ValidateDefinitions(uint8_t allStrings)
{
    constexpr uint32_t kIconInterface = 0x06f1568e;
    void *const behavior = mWantDefRecordObject.object;
    if (!behavior) return;
    auto *const resources = As<ifaces::cIGZPersistResourceManager>(GetCachedPersistResourceManager());
    std::set<uint32_t> visible;
    CollectVisibleWants(&visible);

    const uint32_t stringEnd = allStrings ? 5 : 2;
    for (const auto &[id, resource] : *As<cITSWantTreeManager>(mDefinitions.object)->GetDefinitions()) {
        cITSWantDefinition *const definition = As<cITSWantDefinition>(resource.Get());
        cRZAutoRefCount<cIGZUnknown> icon;
        for (const cGZPersistResourceKey *key : {definition->GetPrimaryIcon(), definition->GetSecondaryIcon()})
            if (key->instance != 0) resources->GetResource(key, kIconInterface, icon.AsPPVoid(), 0, 0);
        for (uint32_t i = 1; i < stringEnd; ++i) {
            cRZString text;
            definition->GetString(i, &text);
            if (text.ToChar()[0] == '#') break;
        }
        for (cRZString *name : {definition->GetCheckTree(), definition->GetFeedbackTree(), definition->GetSimArrayTree()})
            if (!IsEmptyName(name)) As<ifaces::cTSBehavior>(behavior)->FindTree(name, 0, 0);
    }
}

// ======================================================================================================================
// Hook adapters
// ======================================================================================================================

// 0x4963e0 owns the context it gets (released with the parameter).
void __fastcall cTSWantSimulatorAdapters::SnapshotWants(cTSWantSimulator *self, void *, WantSimContext context)
{
    self->SnapshotWants(context.simId);
}
