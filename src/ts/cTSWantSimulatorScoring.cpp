// cTSWantSimulator: how a sim's new wants and fears are found, scored and put in the panel (lane 261221af).
//   0x4978e0 GatherCandidates   walks the want trees against the sim's memories, a time slice at a time
//   0x5510f0 WantMemoryStore::CollectMemoriesForNode
//   0x492160 ScoreCandidates    weighs every candidate and sorts them, best first
//   0x4865b0 ScoreWant          the weight of one want: seven factors, a base range and its remaining lifetime
//   0x495650 ChooseWants        drops what is no longer allowed and gives the free slots to the best candidates
//   0x495990 PlaceWant          the slot one candidate gets
//   0x48dfe0 PassesCheckTree    the want's SimAntics check tree, its answer cached for the pass
//   0x48cdf0 IndexOfMatchingEvent
// The update's state machine (RunUpdate 0x4880b0) and the scored-wants dump run them in that order.
#include "ts/cTSWantSimulator.h"

#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/BconTable.h"
#include "ifaces/SimServiceC.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSRelationshipTable.h"
#include "ifaces/cTSBehavior.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeSim.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"
#include "simantics/BconTable.h"
#include "ts/cTSWantDefinition.h"
#include "ts/cTSWantInstance.h"
#include "ts/cTSWantNode.h"
#include "ts/cTSWantTreeManager.h"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <vector>

namespace {

using WantInstanceRef = cRZAutoRefCount<cITSWantInstance>;

// ---- gathering ----

constexpr int32_t kStopwatchMilliseconds = 4;
constexpr int32_t kStepsPerTimeCheck = 10;
constexpr uint32_t kTreeBudgetMs = 500; // one tree alone may run this long, whatever the caller's budget

// The time one GatherCandidates call has used. The clock is only read after every eleventh memory lookup.
class TimeSlice {
public:
    TimeSlice()
    {
        mWatch.Construct(kStopwatchMilliseconds);
        mWatch.Start();
    }
    void CountStep() { ++mSteps; }
    bool IsOver(uint32_t budgetMs)
    {
        if (mSteps <= kStepsPerTimeCheck) return false;
        if (mWatch.Elapsed() >= budgetMs) return true;
        mSteps = 0;
        return false;
    }

private:
    cRZStopwatch mWatch;
    int32_t mSteps = 0;
};

// A lifetime of 0 or less never runs out.
bool IsWithinLifetime(int32_t elapsed, int32_t lifetime) { return lifetime < 1 || elapsed < lifetime; }

int32_t TicksBetween(uint32_t earlier, uint32_t later) { return static_cast<int32_t>(later - earlier); }

// ---- scoring ----

// The factors of a want's score, as the tree data numbers them (cITSWantNode::HasFactor, GetWeight, IsSuperZero).
enum WantFactor : int32_t {
    kFactorAge,
    kFactorAspiration,
    kFactorMood,
    kFactorPersonality,
    kFactorRelationship,
    kFactorAspirationScore,
    kFactorPersonData,
    kFactorCount
};
static_assert(kFactorCount == cTSWantNode::kFactors);

// Words of the sim's Person Data array (WantSimContext::attributes).
enum PersonDataField : int32_t {
    kPersonNice = 2,
    kPersonActive = 3,
    kPersonPlayful = 5,
    kPersonOutgoing = 6,
    kPersonNeat = 7,
    kPersonAspiration = 46,
    kPersonAge = 58,
};
constexpr uint32_t kPersonDataFields = 0xe7;

constexpr int32_t kNoAspirationData = 4; // the aspiration scored for a sim without Person Data (Fortune)
constexpr uint32_t kMoodMotive = 3;
constexpr uint32_t kRelationshipValueKind = 2; // the relationship value the ranges are about

// The tuning of a match on the secondary aspiration only, in percent.
constexpr uint32_t kWantTuningInstance = 0x13e;
constexpr uint32_t kSecondaryAspirationPercent = 0x2d;
constexpr uint32_t kSecondaryGrilledCheesePercent = 0x2e;
constexpr int32_t kAspirationGrilledCheese = 0x100;

constexpr int32_t kTraitMidpoint = 500; // Person Data personality words run from 0 to 1000

// The personality flags come in pairs: the high end of a trait and its low end (nice and mean, active and lazy, ...).
struct TraitPair {
    int32_t lowFlag;
    int32_t highFlag;
    PersonDataField field;
};
constexpr TraitPair kTraits[] = {
    {2, 1, kPersonNice}, {4, 3, kPersonActive}, {8, 7, kPersonPlayful}, {10, 9, kPersonOutgoing}, {12, 11, kPersonNeat}};

// Where `value` is between `from` (0) and `to` (1); the range may run downwards.
float RangeFactor(int32_t from, int32_t to, int32_t value)
{
    return to < from ? 1.0f - WantLerpFactor(to, from, value) : WantLerpFactor(from, to, value);
}

float SecondaryAspirationFactor(int32_t secondary)
{
    cRZAutoRefCount<cIGZUnknown> resource;
    GetBconTable(kWantTuningInstance, kBconTableInterfaceId, resource.AsPPVoid());
    auto *const tuning = As<ifaces::BconTable>(resource.Get());
    int16_t percent = tuning->GetValue(kSecondaryAspirationPercent);
    if (secondary & kAspirationGrilledCheese) percent = tuning->GetValue(kSecondaryGrilledCheesePercent);
    return static_cast<float>(percent) / 100.0f;
}

// Whether the node is meant for the sim's aspiration: 1, 0, or the tuned share when only the secondary one fits.
float AspirationFactor(cITSWantNode *node, const int16_t *personData, int32_t secondary)
{
    const int32_t primary = personData ? personData[kPersonAspiration] : kNoAspirationData;
    const bool isPenalty = node->GetScore() < 0;
    if (primary == 0) {
        // The original also builds the sim's name here for a message its release build no longer writes.
        if (cITSGlobals *const globals = TSGlobals())
            if (ifaces::cITSGameStateController *const state = globals->GetGameStateController()) state->IsBuildModeOnly();
        return 0.0f;
    }
    if (node->GetAspirationFlag(secondary > 0 ? primary ^ secondary : primary)) return 1.0f;
    if (secondary <= 0 || isPenalty || !node->GetAspirationFlag(secondary)) return 0.0f;
    return SecondaryAspirationFactor(secondary);
}

float RelationshipFactor(cITSWantNode *node, ifaces::cITSNeighbor *neighbor, int16_t otherSim)
{
    if (!node->HasFactor(kFactorRelationship) || otherSim == 0 || !neighbor) return 0.0f;
    int32_t value = 0;
    if (auto *const table = As<ifaces::cITSRelationshipTable>(neighbor->GetRelationshipTable()))
        if (table->GetValueCount(otherSim) > kRelationshipValueKind)
            value = static_cast<int32_t>(table->GetValue(otherSim, kRelationshipValueKind));
    int32_t from, to;
    return node->GetRelationshipRange(&from, &to) ? RangeFactor(from, to, value) : 0.0f;
}

float MoodFactor(cITSWantNode *node, ifaces::cITSPerson *person)
{
    if (!node->HasFactor(kFactorMood)) return 0.0f;
    const int32_t mood = person ? static_cast<int32_t>(person->GetMotive(kMoodMotive)) : 0;
    int32_t from, to;
    return node->GetMoodRange(&from, &to) ? RangeFactor(from, to, mood) : 0.0f;
}

float PersonDataFactor(cITSWantNode *node, ifaces::cITSPerson *person, ifaces::cITSNeighbor *neighbor)
{
    if (!node->HasFactor(kFactorPersonData)) return 0.0f;
    const uint32_t field = static_cast<uint32_t>(node->GetPersonDataIndex()) - 1; // 0: none
    if (field >= kPersonDataFields || (!person && !neighbor)) return 0.0f;
    const auto value = static_cast<int16_t>(person ? person->GetPersonData(field, 1) : neighbor->GetAttribute(field));
    int32_t from, to;
    return node->GetPersonDataRange(&from, &to) ? RangeFactor(from, to, value) : 0.0f;
}

// The mean of how far the sim is towards each personality end the node asks for.
float PersonalityFactor(cITSWantNode *node, const int16_t *personData)
{
    if (!node->HasFactor(kFactorPersonality) || !personData) return 0.0f;
    float sum = 0.0f;
    int32_t count = 0;
    auto add = [&](int32_t distance) {
        sum = std::clamp(static_cast<float>(distance) / static_cast<float>(kTraitMidpoint), 0.0f, 1.0f) + sum;
        ++count;
    };
    for (const TraitPair &trait : kTraits) {
        if (node->GetPersonalityFlag(trait.lowFlag)) add(kTraitMidpoint - personData[trait.field]);
        if (node->GetPersonalityFlag(trait.highFlag)) add(personData[trait.field] - kTraitMidpoint);
    }
    return count == 0 ? 0.0f : sum / static_cast<float>(count);
}

} // namespace

// ======================================================================================================================
// The slot lists
// ======================================================================================================================

cITSWantInstance *WantRefList::At(uint32_t index) const { return As<cITSWantInstance>(mFirst[index]); }

void WantRefList::SetAt(uint32_t index, cITSWantInstance *want)
{
    cITSWantInstance *const old = At(index);
    if (want == old) return;
    if (want) want->AddRef();
    mFirst[index] = want;
    if (old) old->Release();
}

// The original's std::sort (0x484e00) moves counted pointers; sorting the plain pointers gives the same order.
void WantRefList::Sort(bool(__cdecl *isBefore)(cITSWantInstance *a, cITSWantInstance *b))
{
    std::sort(mFirst, mLast,
              [isBefore](void *a, void *b) { return isBefore(As<cITSWantInstance>(a), As<cITSWantInstance>(b)); });
}

// ======================================================================================================================
// Gathering
// ======================================================================================================================

// 0x5510f0.
void WantMemoryStore::CollectMemoriesForNode(cITSWantNode *node, MemoryList *out)
{
    const MemoryList &memories = byGuid[node->GetDefinition()->GetId()];
    for (MemoryNode *it = memories.head->next; it != memories.head; it = it->next) {
        cITSWantInstance *const memory = As<cITSWantInstance>(it->memory);
        if (!memory->IsTransient() && node->Matches(memory)) out->Append(it->memory);
    }
}

// A want of `node` the sim could have now.
void cTSWantSimulator::AddCandidate(const WantInstanceParam &param, cITSWantNode *node, cITSWantInstance *parent)
{
    const WantInstanceRef candidate(
        new cTSWantInstance(mUpdateContext.simId, node->GetDefinition()->GetId(), &param, node, parent));
    mCandidates.PushBack(candidate.Get());
}

// A copy of `memory` standing for `node` in the chain below `parent`, appended to `chain`.
void cTSWantSimulator::AppendChainLink(MemoryList &chain, cITSWantInstance *memory, cITSWantNode *node,
                                       cITSWantInstance *parent)
{
    const WantInstanceRef link(new cTSWantInstance(memory, node, parent));
    chain.Append(As<ifaces::cITSWantInstance>(link.Get()));
    // The map counts both. Its keys stay alive in it, so a new link is never in it yet.
    link->AddRef();
    memory->AddRef();
    mRefMap98.emplace(static_cast<void *>(link.Get()), static_cast<void *>(memory));
}

// 0x4978e0: one want tree after another (NextTree). A tree's root is matched against the sim's memories, and
// every match is followed down the tree through the memories that came after it: where the chain ends, the children it
// could go on with are the candidates. True when the trees are done, false when the time was up first.
bool cTSWantSimulator::GatherCandidates(uint32_t budgetMs)
{
    TimeSlice slice;
    WantTreeRefMap &trees = *As<cITSWantTreeManager>(mDefinitions.object)->GetTrees();
    auto tree = mNextTree;
    auto finishTree = [&] {
        ++tree;
        mNextTree = tree;
        return tree == trees.end();
    };

    while (tree != trees.end()) {
        cITSWantNode *const root = As<cITSWantNode>(tree->second.Get());
        MemoryList memories;
        mCurrentStore->CollectMemoriesForNode(root, &memories);
        slice.CountStep();
        if ((memories.size == 0 || root->Regenerates()) && root->IsVisible()) {
            WantInstanceParam param;
            WantBuildInstanceParam(&param, nullptr, root);
            AddCandidate(param, root, nullptr);
        }

        MemoryList starts;
        for (MemoryNode *it = memories.head->next; it != memories.head; it = it->next)
            AppendChainLink(starts, As<cITSWantInstance>(it->memory), root, nullptr);
        for (MemoryNode *start = starts.head->next; start != starts.head; start = start->next) {
            MemoryList chain; // grows while it is walked
            chain.Append(start->memory);
            for (MemoryNode *it = chain.head->next; it != chain.head; it = it->next) {
                cITSWantInstance *const link = As<cITSWantInstance>(it->memory);
                cITSWantNode *const node = link->GetWantNode();
                WantNodeList &children = *node->GetChildren();
                bool isOpen = !node->Regenerates() && children.empty() &&
                              IsWithinLifetime(TicksBetween(link->GetId(), mUpdateClock), node->GetLifetime());
                for (const WantNodeRef &childRef : children) {
                    cITSWantNode *const child = childRef.Get();
                    WantInstanceParam param;
                    WantBuildInstanceParam(&param, link, child);
                    MemoryList matches;
                    mCurrentStore->CollectMatchingMemories(child, &param, &matches);
                    slice.CountStep();
                    if (slice.IsOver(kTreeBudgetMs)) return finishTree();

                    bool goesOn = false;
                    for (MemoryNode *match = matches.head->next; match != matches.head; match = match->next) {
                        cITSWantInstance *const memory = As<cITSWantInstance>(match->memory);
                        const int32_t elapsed = TicksBetween(link->GetId(), memory->GetId());
                        if (elapsed <= 0 || !IsWithinLifetime(elapsed, child->GetLifetime())) continue;
                        AppendChainLink(chain, memory, child, link);
                        goesOn = true;
                    }
                    if (goesOn && !child->Regenerates()) continue;
                    const int32_t elapsed = TicksBetween(link->GetId(), mUpdateClock);
                    if (elapsed < 0 || !IsWithinLifetime(elapsed, child->GetLifetime())) continue;
                    if (child->IsVisible()) AddCandidate(param, child, link);
                    isOpen = true;
                }
                if (isOpen) mOpenChainLinks[node].PushBack(link);
            }
        }
        if (slice.IsOver(budgetMs)) return finishTree();
        finishTree();
    }
    return true;
}

// ======================================================================================================================
// Scoring
// ======================================================================================================================

// 0x492160.
void cTSWantSimulator::ScoreCandidates(WantSimContext *context, WantRefList *candidates)
{
    for (uint32_t i = 0; i < candidates->Size(); ++i) {
        cITSWantInstance *const want = candidates->At(i);
        want->SetWeight(ScoreWant(context, want, nullptr));
    }
    candidates->Sort(&WantCompareByWeightDesc);
}

// How much of its lifetime a want that follows from a memory has left (1 for any other), or of the current round when the
// node advertises itself again and again.
float cTSWantSimulator::LifetimeFactor(cITSWantInstance *want, cITSWantNode *node)
{
    cITSWantInstance *const cause = want->GetParentInstance();
    if (!cause || !cause->HasId()) return 1.0f;
    const int32_t elapsed = TicksBetween(cause->GetId(), static_cast<uint32_t>(mCurrentStore->AdvanceToTick()));
    const int32_t lifetime = node->GetLifetime();
    const int32_t frequency = node->GetAdFrequency();
    if (lifetime > 0 && elapsed > lifetime) return 0.0f;
    if (frequency > 0) return static_cast<float>(std::max(0, frequency - elapsed % frequency)) / static_cast<float>(frequency);
    if (lifetime > 0) return static_cast<float>(std::max(0, lifetime - elapsed)) / static_cast<float>(lifetime);
    return 1.0f;
}

float cTSWantSimulator::AspirationScoreFactor(cITSWantNode *node, const WantSimContext &context)
{
    if (!node->HasFactor(kFactorAspirationScore)) return 0.0f;
    uint32_t score = 0;
    if (context.person) score = ScoreAttributeA2(context.person, 1);
    else if (context.neighbor) score = ScoreMotiveA2(context.neighbor, 1);
    int32_t from, to;
    return node->GetAspirationScoreRange(&from, &to) ? RangeFactor(from, to, static_cast<int32_t>(score)) : 0.0f;
}

// 0x4865b0: the node's score range at the weighted mean of its factors, times the lifetime left. A "super zero" factor that
// comes out 0 excludes the want (0). `details`, when given, gets the dump's columns: the seven factors, the Person Data
// index, excluded, the weighted mean, the score before the lifetime, the lifetime factor.
float cTSWantSimulator::ScoreWant(WantSimContext *context, cITSWantInstance *want, std::vector<float> *details)
{
    cITSWantNode *const node = want->GetWantNode();
    if (!node) return 0.0f;
    int32_t lowest, highest;
    if (ScoresByRangeOnly()) {
        node->GetScoreRange(&lowest, &highest);
        return static_cast<float>(lowest + highest) * 0.5f;
    }

    ifaces::cITSPerson *const person = As<ifaces::cITSPerson>(context->person);
    const auto *const personData = context->attributes;
    const int16_t otherSim = want->GetParamSimId();
    const float lifetime = LifetimeFactor(want, node);

    float factors[kFactorCount];
    bool excluded = false;
    auto setFactor = [&](WantFactor factor, float value) {
        factors[factor] = value;
        if (value <= 0.0f && node->IsSuperZero(factor)) excluded = true;
    };
    const uint32_t ageStage =
        personData ? As<ifaces::SimServiceC>(GetCachedSingletonC())->MapAgeStage(personData[kPersonAge]) : 0;
    setFactor(kFactorAge, node->GetAgeFlag(static_cast<int32_t>(ageStage)) ? 1.0f : 0.0f);
    setFactor(kFactorAspiration, AspirationFactor(node, personData, person ? WantGetSecondaryAspiration(person) : -1));
    setFactor(kFactorRelationship, RelationshipFactor(node, context->neighbor, otherSim));
    setFactor(kFactorMood, MoodFactor(node, person));
    setFactor(kFactorAspirationScore, AspirationScoreFactor(node, *context));
    setFactor(kFactorPersonData, PersonDataFactor(node, person, context->neighbor));
    setFactor(kFactorPersonality, PersonalityFactor(node, personData));

    node->GetScoreRange(&lowest, &highest);
    int32_t total = 0; // cut to a whole number after every factor
    int32_t totalWeight = 0;
    for (int32_t factor = 0; factor < kFactorCount; ++factor) {
        const int32_t weight = node->GetWeight(factor);
        totalWeight += weight;
        total = static_cast<int32_t>(static_cast<float>(weight) * factors[factor] + static_cast<float>(total));
    }
    const float mean = totalWeight < 1 ? 1.0f : static_cast<float>(total) / static_cast<float>(totalWeight);
    const float base = static_cast<float>(highest - lowest) * mean + static_cast<float>(lowest);
    if (details) {
        details->insert(details->end(), factors, factors + kFactorCount);
        details->push_back(static_cast<float>(static_cast<uint32_t>(node->GetPersonDataIndex())));
        details->push_back(excluded ? 1.0f : 0.0f);
        details->push_back(mean);
        details->push_back(base);
        details->push_back(lifetime);
    }
    return excluded ? 0.0f : base * lifetime;
}

// ======================================================================================================================
// Choosing
// ======================================================================================================================

// 0x48cdf0: IndexOfMatch, by event.
int32_t cTSWantSimulator::IndexOfMatchingEvent(cITSWantInstance *want, WantRefList *list, void **out)
{
    for (uint32_t i = 0; i < list->Size(); ++i) {
        cITSWantInstance *const entry = list->At(i);
        *out = entry;
        if (entry && entry->MatchesEvent(static_cast<const cTSWantInstance *>(want))) return static_cast<int32_t>(i);
    }
    *out = nullptr;
    return -1;
}

// 0x486280: by definition, then the parameter's value and number.
bool WantCheckOrder::operator()(cITSWantInstance *a, cITSWantInstance *b) const
{
    const uint32_t guidA = a->GetGuid(), guidB = b->GetGuid();
    if (guidA != guidB) return guidA < guidB;
    const auto valueA = static_cast<int32_t>(a->GetParam()->value), valueB = static_cast<int32_t>(b->GetParam()->value);
    if (valueA != valueB) return valueA < valueB;
    return a->GetParam()->extra < b->GetParam()->extra;
}

// 0x48dfe0: whether the check tree of the want's definition (run on the want object, with the sim and the want's parameter
// as arguments) allows the want. Wants without one pass, as everything does while the simulator is paused or before the lot
// has the want object. The answer is kept until the pass ends and shows in the want's check state.
bool cTSWantSimulator::PassesCheckTree(WantSimContext *context, cITSWantInstance *want)
{
    if (mPaused) return true;
    const cRZAutoRefCount<ifaces::cTSObject> object(As<ifaces::cTSObject>(FindWantObject()));
    void *const behavior = mWantDefRecordObject.object;
    if (!behavior || !object) return true;
    cRZString *const treeName = want->GetDefinition()->GetCheckTree();
    if (treeName->IsEqual("", 0xffffffffu, true)) return true;

    WantCheckResults &results = CheckResults();
    if (const auto known = results.find(want); known != results.end()) return known->second;
    const auto treeId = static_cast<uint16_t>(As<ifaces::cTSBehavior>(behavior)->FindTree(treeName, 0, 0));
    if (treeId == 0) return true;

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
    };
    const uint16_t objectId = object->GetObjectId();
    const bool passes =
        object->GetTreeSim()->CallTree(As<ifaces::TreeOwner>(behavior), objectId, treeId, objectId, 2, arguments, 0, 0) != 0;
    want->SetCheckState(passes ? 1 : 2);
    want->AddRef(); // counted by the map
    results.emplace(static_cast<void *>(want), passes).first->second = passes;
    return passes;
}

// 0x495990: the slot of `list` that `want` gets, or -1: that of a want for the same event it is a better version of, the
// one it had before (`previous`), or the first free one. `filled` counts the slots taken; one more than there are slots says
// that a want was turned away.
int32_t cTSWantSimulator::PlaceWant(WantSimContext *context, cITSWantInstance *want, WantRefList *list, int32_t *filled,
                                    const WantRefList *previous)
{
    WantInstanceRef placed(want);
    const auto slots = static_cast<int32_t>(list->Size());
    if (*filled > slots) return -1;
    for (uint32_t i = 0; i < list->Size(); ++i)
        if (cITSWantInstance *const entry = list->At(i); entry && want->IsMoreGeneralThan(entry)) return -1;

    void *match = nullptr;
    const bool isPresent = IndexOfMatch(want, list, &match) >= 0;
    if (!IsWantAllowed(As<ifaces::cITSWantInstance>(want)) || !PassesCheckTree(context, want)) return -1;

    if (isPresent || IndexOfMatchingEvent(want, list, &match) >= 0) {
        cITSWantInstance *const rival = As<cITSWantInstance>(match);
        bool isBetter = rival->IsMoreGeneralThan(want);
        if (!isBetter) {
            cITSWantNode *const rivalNode = rival->GetWantNode();
            cITSWantNode *const node = want->GetWantNode();
            isBetter = rivalNode && node && rivalNode->GetId() == node->GetId() && rivalNode->GetDepth() < node->GetDepth();
        }
        if (isBetter) {
            if (rival->IsLocked()) return -1;
            for (int32_t i = 0; i < slots; ++i) {
                if (list->At(i) != rival) continue;
                list->SetAt(i, want);
                return i;
            }
        }
    }
    if (isPresent) return -1;
    if (*filled == slots) {
        ++*filled;
        return -1;
    }

    const int32_t kept = std::min(slots, static_cast<int32_t>(previous->Size()));
    for (int32_t i = 0; i < kept; ++i) {
        cITSWantInstance *const before = previous->At(i);
        if (!before || !before->Equals(want) || before->GetScore() != want->GetScore() ||
            before->GetInfluence() != want->GetInfluence())
            continue;
        // Back in its old slot; whatever is there moves to a free one.
        placed = list->At(i);
        list->SetAt(i, before);
        if (!placed) {
            ++*filled;
            return i;
        }
        break;
    }
    for (int32_t i = 0; i < slots; ++i) {
        if (list->At(i)) continue;
        list->SetAt(i, placed.Get());
        ++*filled;
        return i;
    }
    return -1;
}

// Empties the slots whose want goes: every one that is not locked with `replaceAll`, else those no longer allowed. Returns
// how many are left.
int32_t cTSWantSimulator::KeepWants(WantSimContext *context, WantRefList *list, bool replaceAll)
{
    int32_t kept = 0;
    for (uint32_t i = 0; i < list->Size(); ++i) {
        cITSWantInstance *const want = list->At(i);
        if (!want) continue;
        if (want->IsLocked() ||
            (!replaceAll && IsWantAllowed(As<ifaces::cITSWantInstance>(want)) && PassesCheckTree(context, want)))
            ++kept;
        else list->SetAt(i, nullptr);
    }
    return kept;
}

// 0x495650.
void cTSWantSimulator::ChooseWants(WantSimContext *context, WantRefList *candidates, WantRefList *wants, WantRefList *fears,
                                   bool replaceWants, bool replaceFears, bool detach)
{
    int32_t wantCount = KeepWants(context, wants, replaceWants);
    int32_t fearCount = KeepWants(context, fears, replaceFears);
    if (!detach) CheckResults().clear();

    for (uint32_t i = 0; i < candidates->Size(); ++i) {
        cITSWantInstance *const want = candidates->At(i);
        want->SetCheckState(0);
        if (want->GetWeight() <= 0.0f) continue;
        if (want->GetDefinition()->IsFear()) {
            if (static_cast<uint32_t>(fearCount) <= fears->Size()) PlaceWant(context, want, fears, &fearCount, &mPreviousFears);
        } else if (static_cast<uint32_t>(wantCount) <= wants->Size()) {
            PlaceWant(context, want, wants, &wantCount, &mPreviousWants);
        }
    }

    if (detach) {
        for (const WantRefList *list : {wants, fears})
            for (uint32_t i = 0; i < list->Size(); ++i)
                if (cITSWantInstance *const want = list->At(i)) want->ClearParentInstance();
    }
    CheckResults().clear();
}
