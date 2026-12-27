#include "simantics/FindBestAction.h"

#include "gz/cIGZUnknown.h"
#include "ifaces/PersonEnvironment.h"
#include "ifaces/ObjectTracker.h"
#include "ifaces/ObjectTrackerHost.h"
#include "ifaces/PersonServices.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeStackElem.h"
#include "rz/cRZRandom.h"
#include "simantics/AutonomyHelpers.h"
#include "simantics/PrimPerson.h"
#include "simantics/PrimPersonCommon.h"
#include "simantics/SimTraceLog.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace {

// The score comparisons of the sorts below treat scores closer than this as equal.
constexpr float kScoreTolerance = 1.0e-7f;

// Orders by score, best first: "a comes after b" when b's score is higher by more than the tolerance, "equal" when they
// differ by less (the original's chain of the two compares; an unordered difference, a NaN score, counts as equal).
int CompareScoresDescending(float a, float b)
{
    const float difference = b - a;
    if (difference > kScoreTolerance) return 1;
    return (difference < -kScoreTolerance) ? -1 : 0;
}

template <typename T, int(__cdecl *Compare)(const void *, const void *)>
int __cdecl CompareRecordPointers(const void *a, const void *b)
{
    return Compare(*static_cast<const T *const *>(a), *static_cast<const T *const *>(b));
}

// Reorders non-trivially-copyable records with the exact comparison sequence and tie order of std::qsort without
// relocating C++ objects by raw bytes (or invoking AddRef/Release on held references).
template <typename T, int(__cdecl *Compare)(const void *, const void *)>
void SortRecordsByScore(T *data, size_t count)
{
    if (count < 2) return;
    std::vector<const T *> ptrs(count);
    for (size_t i = 0; i < count; ++i) ptrs[i] = &data[i];
    std::qsort(ptrs.data(), count, sizeof(const T *), &CompareRecordPointers<T, Compare>);

    std::vector<size_t> perm(count);
    for (size_t i = 0; i < count; ++i) perm[i] = static_cast<size_t>(ptrs[i] - data);

    std::vector<uint8_t> done(count, 0);
    for (size_t i = 0; i < count; ++i) {
        if (done[i] || perm[i] == i) {
            done[i] = 1;
            continue;
        }
        size_t cur = i;
        done[cur] = 1;
        while (!done[perm[cur]]) {
            data[cur].Swap(data[perm[cur]]);
            cur = perm[cur];
            done[cur] = 1;
        }
    }
}

constexpr uint32_t kPersonDataActionStackObject = 0x35;
constexpr uint32_t kAttributeChosenEntry = 0x14;
constexpr uint32_t kPersonDataFlag = 1;
constexpr uint32_t kObjectTrackerInterface = 0x5a6216f6;

} // namespace

// 0x512d70 (__cdecl): the sort order of ActionRecords by score, best first.
int __cdecl CompareActionRecords(const void *a, const void *b)
{
    return CompareScoresDescending(static_cast<const ActionRecord *>(a)->mScore, static_cast<const ActionRecord *>(b)->mScore);
}

// 0x512db0 (__cdecl): the same order for ScoreRecords.
int __cdecl CompareScoreRecords(const void *a, const void *b)
{
    return CompareScoresDescending(static_cast<const ScoreRecord *>(a)->mScore, static_cast<const ScoreRecord *>(b)->mScore);
}

SearchSnapshot *SearchSnapshot::Assign(const SearchSnapshot *other)
{
    for (int i = 0; i < 32; ++i) mData[i] = other->mData[i];
    if (&other->mReference != &mReference) {
        void *const incoming = other->mReference;
        void *const outgoing = mReference;
        if (incoming != outgoing) {
            if (incoming) As<::cIGZUnknown>(incoming)->AddRef();
            mReference = incoming;
            if (outgoing) As<::cIGZUnknown>(outgoing)->Release();
        }
    }
    return this;
}

uint32_t PrimPersonObject::StartChosenAction()
{
    ActionRecord *const chosen = mChosen;
    if (!chosen) return 0;
    ifaces::cITSPerson *const sub = As<ifaces::cITSPerson>(mPersonFace);
    // With a minimum-score mode on, an action scoring below the tuning value (or no number at all) is not started.
    if (sub->RequiresMinimumScore() != 0 && !(chosen->mScore >= autonomy_tuning::MinimumScore())) return 0;

    As<ifaces::cTSObject>(this)->SetAttribute(kAttributeChosenEntry, chosen->mEntryIndex);
    As<ifaces::cTSTreeStackElem>(mFrame)->SetStackObjectId(chosen->mStackObjectId);
    sub->SetPersonData(kPersonDataActionStackObject, chosen->mStackObjectId, kPersonDataFlag);
    if (chosen->mArguments[3] == 0xffff) {
        std::memset(mActionArguments, 0, sizeof(mActionArguments));
    } else {
        std::memcpy(mActionArguments, chosen->mArguments, sizeof(mActionArguments));
    }
    mHasChoice = 1;

    RecentAction recent;
    recent.mExpiryTick = mSearchTick + autonomy_tuning::RecentActionTicks();

    // The id the memory files the action under: the main object of the stack object's owner when that owner forwards
    // primitives (a part of a larger object), else the stack object itself.
    // Guarded narrowing vs 0x515270: the original dereferences owner and tracker without null checks, which crashes if a
    // check tree deletes the stack object between gathering and StartChosenAction or if a forwarding part lacks a tracker.
    // Falling back to chosen->mStackObjectId avoids the null dereference while matching all valid-state executions.
    ifaces::cTSObject *const stackObject = static_cast<ifaces::cTSObject *>(
        mObjectRegistry->Find(static_cast<int16_t>(chosen->mStackObjectId)));
    ifaces::cTSObject *const owner = stackObject ? stackObject->GetResolvedObject() : nullptr;
    recent.mStackObjectId = chosen->mStackObjectId;
    if (owner && owner->ForwardsPrimitives() != 0) {
        PHeld tracker;
        tracker.mArmed = true;
        owner->QueryInterface(kObjectTrackerInterface, &tracker.mObject);
        if (tracker.mObject) {
            recent.mStackObjectId = As<ifaces::ObjectTracker>(tracker.mObject)->GetHost()->GetMainObject()->GetObjectId();
        }
        tracker.ReleaseNow();
    }
    recent.mEntryIndex = chosen->mEntryIndex;
    recent.mName.Text().assign(chosen->mName.Text().data(), chosen->mName.Text().size());

    mActionName.Text().assign(chosen->mName.Text().data(), chosen->mName.Text().size());
    mActionParameterA = chosen->mParameterA;
    mActionParameterB = chosen->mParameterB;
    mActionParameterC = chosen->mParameterC;
    mRecentActions.push_back(recent);
    return 1;
}

void PrimPersonObject::ChooseAction()
{
    const size_t choiceCount = mChoices.size();
    if (choiceCount == 0) return;

    SortRecordsByScore<ActionRecord, &CompareActionRecords>(mChoices.data(), choiceCount);
    const bool recordingScores = As<ifaces::PersonEnvironment>(mEnvironment)->IsScoreRecordingOn() != 0;
    const ActionRecord *const best = mChoices.data();
    if (recordingScores) {
        // (Both sorts use the candidate count, as the original does.)
        const size_t candidateCount = mCandidates.size();
        SortRecordsByScore<ActionRecord, &CompareActionRecords>(mCandidates.data(), candidateCount);
        SortRecordsByScore<ScoreRecord, &CompareScoreRecords>(mCandidateScores.data(), candidateCount);
    }

    // The rank to take: the best, unless the person does not insist on it and the best is not flagged; then a random one among
    // the first few.
    uint32_t wantedRank = 0;
    if (As<ifaces::cITSPerson>(mPersonFace)->PicksBestOnly() == 0 && best->mForcesChoice == 0) {
        int32_t width = autonomy_tuning::ChoiceWidth();
        if (static_cast<int32_t>(choiceCount) < width) width = static_cast<int32_t>(choiceCount);
        cRZRandom *const random = static_cast<cRZRandom *>(As<ifaces::PersonServices>(mHolder48)->GetRandom());
        wantedRank = random->RandomUint32Uniform(static_cast<uint32_t>(width));
    }

    mChosen = nullptr;
    int32_t rank = 0;
    for (ActionRecord *record = mChoices.data(); record != mChoices.data() + mChoices.size(); ++record) {
        const int32_t checkLimit = autonomy_tuning::CheckLimit();
        if (checkLimit != 0 && checkLimit < mCheckedCount && mLoopFlag == 0 && mChosen != nullptr) break;

        bool accepted;
        if (record->mChecked == 0) {
            // Interactions from the gathered list pass their check tree first, and only while the walk still needs one.
            accepted = rank <= static_cast<int32_t>(wantedRank) && CheckInteraction(record->mInteraction.Get());
        } else {
            accepted = rank <= static_cast<int32_t>(wantedRank);
        }
        if (!accepted) continue;

        mChosen = record;
        mHasChoice = 1;
        if (rank == static_cast<int32_t>(wantedRank)) {
            mChosenInput = static_cast<int32_t>(mCheckTreeRuns);
            if (!recordingScores) return;
        }
        ++rank;
    }
    if (recordingScores && SimTraceLog::Get()->mEnabled != 0) SimTraceLog::Get()->CloseSink();
}
