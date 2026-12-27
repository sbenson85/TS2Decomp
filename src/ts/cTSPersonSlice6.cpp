// cTSPerson, slice 6 (lane 261221l): leaf prerequisites of cTSPerson::OnRunFinished (slot 343, 0x51e320) —
// the mood-entry partial-sort helpers (0x50e8f0, 0x50f340, 0x510530), UpdateMoodFromEntries (0x5200d0),
// ActionStatsRecord constructor (0x526240), UpdateClosePeople (slot 359, 0x522e40), UpdateVisiblePeople
// (slot 360, 0x523fe0), and cTSLearnedBehaviors::TickTargetCooldown (0x55d360).
// Facts from the disassembly of 1.18.0.187; RVAs are given at each declaration in ts/cTSPerson.h and
// ts/cTSLearnedBehavior.h.
#include "ts/cTSPerson.h"
#include "ts/cTSLearnedBehavior.h"

#include "game/vtable.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/ObjectModule.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSPerson.h"
#include "simantics/SimGeometry.h"
#include "simantics/cEdithObjectModule.h"
#include "simantics/cTSTreeTable.h"
#include "simantics/cTSTreeTableEntry.h"
#include "ts/DataTableValue.h"
#include "ts/cITSDataTables.h"
#include "ts/cITSGlobals.h"
#include "world/WorldService.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace {

constexpr float kMoodMatchFactor = 1.2f;
constexpr float kMoodScaleOffset = 500.0f;
constexpr float kMoodCeiling = 100.0f;

constexpr float kCloseEnterDistance = 2.5f;
constexpr float kCloseLeaveDistance = 3.0f;
constexpr float kFixedToFloat = 1.0f / 65536.0f;
constexpr float kPi = 3.14159265f;
constexpr double kTwoPi = 2.0 * static_cast<double>(kPi);
constexpr float kVisibleHalfAngle = 3.0f * kPi / 8.0f; // 1.178097248f (0xdd0450)

constexpr uint32_t kCooldownSkipOwner2Index = 0x18;
constexpr uint16_t kCooldownSkipBit = 0x200;
constexpr int32_t kCooldownTableId = 7;
constexpr int32_t kCooldownEnabledKey = 1;
constexpr int32_t kCooldownCounterKey = 2;

inline int32_t SignedScoreKey(int32_t score, int32_t sign)
{
    return static_cast<int32_t>(static_cast<uint32_t>(score) * static_cast<uint32_t>(sign));
}

} // namespace

// ---- MoodEntry heap / partial_sort_copy helpers ----

// 0x50e8f0 (__cdecl)
void __cdecl MakeMoodEntryHeap(MoodEntry *first, MoodEntry *last, int32_t sign)
{
    const int32_t count = static_cast<int32_t>(last - first);
    int32_t top = count >> 1;
    if (top <= 0) return;

    const int32_t mid = (count - 1) >> 1;
    do {
        --top;
        const MoodEntry value = first[top];
        int32_t hole = top;
        while (hole < mid) {
            const int32_t left = hole * 2 + 1;
            const int32_t right = left + 1;
            const int32_t child =
                SignedScoreKey(first[right].mScore, sign) >= SignedScoreKey(first[left].mScore, sign) ? right : left;
            first[hole] = first[child];
            hole = child;
        }
        if (hole == mid && (count & 1) == 0) {
            first[hole] = first[count - 1];
            hole = count - 1;
        }
        const int32_t valueKey = SignedScoreKey(value.mScore, sign);
        while (top < hole) {
            const int32_t parent = (hole - 1) >> 1;
            if (SignedScoreKey(first[parent].mScore, sign) >= valueKey) break;
            first[hole] = first[parent];
            hole = parent;
        }
        first[hole] = value;
    } while (top > 0);
}

// 0x50f340 (__cdecl)
void __cdecl PopMoodEntryHeapHole(MoodEntry *first, int32_t hole, int32_t bottom, const MoodEntry *value, int32_t sign)
{
    const int32_t top = hole;
    const int32_t mid = (bottom - 1) >> 1;
    while (hole < mid) {
        const int32_t left = hole * 2 + 1;
        const int32_t right = left + 1;
        const int32_t child =
            SignedScoreKey(first[right].mScore, sign) >= SignedScoreKey(first[left].mScore, sign) ? right : left;
        first[hole] = first[child];
        hole = child;
    }
    if (hole == mid && (bottom & 1) == 0) {
        first[hole] = first[bottom - 1];
        hole = bottom - 1;
    }
    const int32_t valueKey = SignedScoreKey(value->mScore, sign);
    while (top < hole) {
        const int32_t parent = (hole - 1) >> 1;
        if (SignedScoreKey(first[parent].mScore, sign) >= valueKey) break;
        first[hole] = first[parent];
        hole = parent;
    }
    first[hole] = *value;
}

// 0x510530 (__cdecl)
MoodEntry **__cdecl PartialSortCopyMoodEntries(MoodEntry **outEnd, const MoodEntry *first, const MoodEntry *last,
                                               MoodEntry *destFirst, MoodEntry *destLast, int32_t sign)
{
    MoodEntry *destCur = destFirst;
    if (first != last && destFirst != destLast) {
        do {
            if (destCur == destLast) break;
            *destCur++ = *first++;
        } while (first != last);

        MakeMoodEntryHeap(destFirst, destCur, sign);

        const int32_t destCount = static_cast<int32_t>(destCur - destFirst);
        for (; first != last; ++first) {
            if (SignedScoreKey(first->mScore, sign) < SignedScoreKey(destFirst->mScore, sign)) {
                PopMoodEntryHeapHole(destFirst, 0, destCount, first, sign);
            }
        }

        for (MoodEntry *end = destCur; end - destFirst >= 2; --end) {
            const MoodEntry tail = *(end - 1);
            *(end - 1) = *destFirst;
            PopMoodEntryHeapHole(destFirst, 0, static_cast<int32_t>((end - 1) - destFirst), &tail, sign);
        }
    }
    *outEnd = destCur;
    return outEnd;
}

// ---- cTSPerson::UpdateMoodFromEntries (0x5200d0) ----

void cTSPerson::UpdateMoodFromEntries()
{
    float score = 0.0f;
    ifaces::cITSPerson *const personFace = As<ifaces::cITSPerson>(&mITS);
    const MoodEntry *const begin = mITS.mUnidentified5BC.data();
    const MoodEntry *const end = begin + mITS.mUnidentified5BC.size();

    if (begin != end) {
        const int16_t rawMask = static_cast<int16_t>(personFace->GetPersonData(cTSPersonITS::kPersonMoodMask, 1));
        const uint32_t mask = static_cast<uint32_t>(static_cast<int32_t>(rawMask));

        MoodEntryVector top(3);
        float posWeight = 0.0f;
        float negWeight = 0.0f;

        MoodEntry *endPos = nullptr;
        PartialSortCopyMoodEntries(&endPos, begin, end, top.data(), top.data() + top.size(), -1);
        for (const MoodEntry *it = top.data(); it != endPos; ++it) {
            if (it->mScore > 0) {
                float value = static_cast<float>(it->mScore);
                if ((it->mMask & mask) != 0) {
                    value *= kMoodMatchFactor;
                    posWeight += kMoodMatchFactor;
                } else {
                    posWeight += 1.0f;
                }
                score += value;
            }
        }

        MoodEntry *endNeg = nullptr;
        PartialSortCopyMoodEntries(&endNeg, begin, end, top.data(), top.data() + top.size(), 1);
        for (const MoodEntry *it = top.data(); it != endNeg; ++it) {
            if (it->mScore < 0) {
                float value = static_cast<float>(it->mScore);
                if ((it->mMask & mask) != 0) {
                    value *= kMoodMatchFactor;
                    negWeight += kMoodMatchFactor;
                } else {
                    negWeight += 1.0f;
                }
                score += value;
            }
        }

        const float denom = negWeight > posWeight ? negWeight : posWeight;
        score /= denom;

        float totalBonus = 0.0f;
        for (const MoodEntry *it = begin; it != end; ++it) {
            float bonus = static_cast<float>(it->mBonus);
            if ((it->mMask & mask) != 0) bonus += bonus;
            totalBonus += bonus;
        }

        if (totalBonus > 0.0f) {
            score = ((kMoodCeiling - score) * totalBonus) / (totalBonus + kMoodScaleOffset) + score;
        } else {
            score = score - ((score + kMoodCeiling) * totalBonus) / (totalBonus + kMoodScaleOffset);
        }
    }

    personFace->SetPersonData(cTSPersonITS::kPersonMoodScore, static_cast<uint16_t>(static_cast<int32_t>(score)), 1);
}

// ---- ActionStatsRecord::ActionStatsRecord (0x526240) ----

ActionStatsRecord::ActionStatsRecord(const ActionStatsSource *source)
    : mObjectGuid(source->mObjectGuid), mInteractionIndex(source->mInteractionIndex)
{
    ifaces::GscObjectDefTable *const defTable = TSGlobals()->GetObjectDefTable();
    auto *const selector = static_cast<ifaces::cITSObjectSelector *>(defTable->FindRecord(mObjectGuid));
    if (!selector) {
        mObjectName.mString = "Self";
        mInteractionName.mString = "Idle";
        return;
    }

    cRZString catalogName;
    auto *const master = static_cast<ifaces::cITSObjectSelector *>(selector->GetMaster());
    master->CopyCatalogName(&catalogName);
    mObjectName.mString = catalogName.mString;

    auto *const treeTable = static_cast<cITSTreeTable *>(selector->GetTreeTable(true));
    if (!treeTable) return;
    cITSTreeTableEntry *const entry = treeTable->FindEntryByIndex(mInteractionIndex);
    if (!entry) return;

    cIGZString *const entryName = entry->GetNameString();
    const uint32_t length = entryName->Strlen();
    const char *const text = entryName->Data();
    cRZString copy(text, length);
    mInteractionName.mString = copy.mString;
}

// ---- cTSPerson::UpdateClosePeople (slot 359, 0x522e40) ----

void cTSPerson::UpdateClosePeople()
{
    ifaces::cTSObject *const self = As<ifaces::cTSObject>(this);
    if (!self->IsAvailable()) return;

    const auto *const persons =
        static_cast<const cEdithObjectModule::PersonFaceList *>(self->GetObjectModule()->GetPersons());
    const int16_t myLevel = self->GetCategory();
    const float wallHeight = worldsvc::CachedWorldDB()->GetWallHeight();

    ifaces::cITSPerson *const personFace = As<ifaces::cITSPerson>(&mITS);
    ifaces::cTSPerson *const selfPerson = As<ifaces::cTSPerson>(this);

    for (ifaces::cITSPerson *const *it = persons->mBegin; it != persons->mEnd; ++it) {
        ifaces::cITSPerson *const otherFace = *it;
        ifaces::cTSObject *const mySim = personFace->GetSimObject();
        if (otherFace->GetSimObject() == mySim) continue;

        const uint16_t otherId = otherFace->GetSimObject()->GetObjectId();
        const int16_t key = static_cast<int16_t>(otherId);
        const auto found = mITS.mClosePeople.find(key);

        if (!otherFace->GetSimObject()->IsAvailable()) {
            if (found != mITS.mClosePeople.end()) {
                mITS.mClosePeople.erase(found);
                if (mITS.mUnidentified33C) selfPerson->OnClosePeopleChanged(otherId, 0, 1);
            }
            continue;
        }

        const float dist = self->GetDistanceScale(otherFace->GetSimObject(), wallHeight);
        const int16_t otherLevel = otherFace->GetSimObject()->GetCategory();
        if (found == mITS.mClosePeople.end()) {
            if (dist < kCloseEnterDistance && otherLevel == myLevel) {
                mITS.mClosePeople.insert(key);
                if (mITS.mUnidentified33C) selfPerson->OnClosePeopleChanged(otherId, 1, 0);
            }
        } else {
            const bool levelChanged = otherLevel != myLevel;
            if (dist > kCloseLeaveDistance || levelChanged) {
                mITS.mClosePeople.erase(found);
                if (mITS.mUnidentified33C) selfPerson->OnClosePeopleChanged(otherId, 0, levelChanged ? 1u : 0u);
            }
        }
    }
}

// ---- cTSPerson::UpdateVisiblePeople (slot 360, 0x523fe0) ----

void cTSPerson::UpdateVisiblePeople()
{
    ifaces::cTSObject *const self = As<ifaces::cTSObject>(this);
    if (!self->IsAvailable()) return;

    const auto *const persons =
        static_cast<const cEdithObjectModule::PersonFaceList *>(self->GetObjectModule()->GetPersons());

    ifaces::cITSPerson *const personFace = As<ifaces::cITSPerson>(&mITS);
    ifaces::cTSPerson *const selfPerson = As<ifaces::cTSPerson>(this);

    for (ifaces::cITSPerson *const *it = persons->mBegin; it != persons->mEnd; ++it) {
        ifaces::cTSObject *const otherSim = (*it)->GetSimObject();
        if (otherSim == personFace->GetSimObject()) continue;

        const uint16_t otherId = otherSim->GetObjectId();
        const int16_t key = static_cast<int16_t>(otherId);
        const auto found = mITS.mVisiblePeople.find(key);

        if (!otherSim->IsAvailable()) {
            if (found != mITS.mVisiblePeople.end()) {
                mITS.mVisiblePeople.erase(found);
                if (mITS.mUnidentified33D) selfPerson->OnVisiblePeopleChanged(otherId, 0, 1);
            }
            continue;
        }

        const int16_t myLevel = self->GetCategory();
        const int16_t otherLevel = otherSim->GetCategory();
        const int32_t *const myPos = static_cast<const int32_t *>(self->GetFixedPosition());
        const int32_t myX = myPos[0];
        const int32_t myY = myPos[1];
        const int32_t *const otherPos = static_cast<const int32_t *>(otherSim->GetFixedPosition());

        const float dy = static_cast<float>(otherPos[1]) * kFixedToFloat - static_cast<float>(myY) * kFixedToFloat;
        const float dx = static_cast<float>(otherPos[0]) * kFixedToFloat - static_cast<float>(myX) * kFixedToFloat;
        const float facing = simgeom::NotchAngle(personFace->GetSimObject()->GetAttribute(1));
        const double heading = std::atan2(static_cast<double>(-dx), static_cast<double>(dy));
        const float turn = static_cast<float>(heading) - facing + kPi;
        const float angle = static_cast<float>(std::fmod(static_cast<double>(turn), kTwoPi)) - kPi;
        const float dist = static_cast<float>(std::sqrt(static_cast<double>(dy * dy + dx * dx)));

        if (found == mITS.mVisiblePeople.end()) {
            if (dist < kCloseEnterDistance && otherLevel == myLevel && std::fabs(angle) < kVisibleHalfAngle) {
                mITS.mVisiblePeople.insert(key);
                if (mITS.mUnidentified33D) selfPerson->OnVisiblePeopleChanged(otherId, 1, 0);
            }
        } else {
            const bool levelChanged = otherLevel != myLevel;
            if (dist > kCloseLeaveDistance || levelChanged || std::fabs(angle) >= kVisibleHalfAngle) {
                mITS.mVisiblePeople.erase(found);
                if (mITS.mUnidentified33D) selfPerson->OnVisiblePeopleChanged(otherId, 0, levelChanged ? 1u : 0u);
            }
        }
    }
}

// ---- cTSLearnedBehaviors::TickTargetCooldown (0x55d360) ----

void cTSLearnedBehaviors::TickTargetCooldown()
{
    if (!mTarget.Get()) return;

    void *rawObject = nullptr;
    const bool ok = mTarget->QueryInterface(cTSObject::kIidITSObject, &rawObject);
    fx::CountedRef<ifaces::cTSObject> object;
    object.Adopt(static_cast<ifaces::cTSObject *>(rawObject));
    if (!ok) return;

    if ((static_cast<uint16_t>(object->GetOwner2Word(kCooldownSkipOwner2Index)) & kCooldownSkipBit) != 0) return;

    auto *const tables = static_cast<cITSDataTables *>(object->GetDataTables());
    if (!tables->HasTable(kCooldownTableId)) return;

    DataTableValue key(kCooldownEnabledKey);
    DataTableValue value;
    if (tables->GetValue(kCooldownTableId, key, &value) && value.AsInt() != 0) {
        key.SetInt(kCooldownCounterKey);
        if (tables->GetValue(kCooldownTableId, key, &value) && value.AsInt() > 0) {
            const int32_t next = std::max(0, value.AsInt() - 1);
            value.SetInt(next);
            tables->SetValue(kCooldownTableId, key, value);
        }
    }
}

void __fastcall cTSLearnedBehaviorsAdapters::TickTargetCooldown(cTSLearnedBehaviors *self, void *)
{
    [[msvc::forceinline_calls]] self->cTSLearnedBehaviors::TickTargetCooldown();
}
