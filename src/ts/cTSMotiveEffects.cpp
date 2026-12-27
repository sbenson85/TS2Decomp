#include "ts/cTSMotiveEffects.h"

#include "game/vtable.h"
#include "ifaces/cITSMotives.h"
#include "ifaces/cITSPerson.h"
#include "simantics/cTSTreeTableEntry.h"
#include "ts/cTSMotives.h"

#include <algorithm>
#include <new>
#include <vector>

namespace {

constexpr uint32_t kDefaultCurveCount = 16;
// Out of the 16 motive slots, 6 are excluded from happiness averaging: 4 structurally unused (2, 10, 11, 12),
// mood itself (4), and either pet scratch/chew (1, for humans) or room/environment (13, for pets).
constexpr int32_t kExcludedHappinessMotiveCount = 6;

struct MotiveScoreEntry {
    uint32_t mMotive;
    float mValue;
};
static_assert(sizeof(MotiveScoreEntry) == 8, "MotiveScoreEntry layout");

bool IsActiveHappinessMotive(uint32_t motive, ifaces::cITSPerson *person)
{
    if (motive == 4u) return false;
    const bool isHuman = (person->IsHuman() != 0u);
    if (!IsStructurallyValidMotive(motive)) return false;
    return isHuman ? (motive != 1u) : (motive != 13u);
}

} // namespace

// ---------------------------------------------------------------------------------------------------------------------
// cTSMotiveEffects
// ---------------------------------------------------------------------------------------------------------------------

cTSMotiveEffects::cTSMotiveEffects() : cTSMotiveCurveSet(kDefaultCurveCount), mPerson(nullptr), mMotives(nullptr) {}

cTSMotiveEffects::~cTSMotiveEffects()
{
    if (mMotives != nullptr) {
        mMotives->Release();
    }
    if (mPerson != nullptr) {
        mPerson->Release();
    }
}

bool cTSMotiveEffects::QueryInterface(uint32_t iid, void **out)
{
    if (iid != cITSMotiveEffects::kIid) {
        return cTSMotiveCurveSet::QueryInterface(iid, out);
    }
    *out = static_cast<cITSMotiveEffects *>(this);
    AddRef();
    return true;
}

uint32_t cTSMotiveEffects::AddRef()
{
    return cTSMotiveCurveSet::AddRef();
}

uint32_t cTSMotiveEffects::Release()
{
    return cTSMotiveCurveSet::Release();
}

cITSMotiveCurveSet *cTSMotiveEffects::AsCurveSet()
{
    return static_cast<cITSMotiveCurveSet *>(this);
}

bool cTSMotiveEffects::AttachPerson(ifaces::cITSPerson *person)
{
    if (person == nullptr) return false;

    if (person != mPerson) {
        person->AddRef();
        ifaces::cITSPerson *const oldPerson = mPerson;
        mPerson = person;
        if (oldPerson != nullptr) oldPerson->Release();
    }

    ifaces::cITSMotives *const motives = As<cITSPersonMotivesView>(person)->GetMotives();
    if (motives != mMotives) {
        if (motives != nullptr) motives->AddRef();
        ifaces::cITSMotives *const oldMotives = mMotives;
        mMotives = motives;
        if (oldMotives != nullptr) oldMotives->Release();
    }

    cTSPiecewiseFunction::Point minPoint{-100.0f, -100.0f};
    cTSPiecewiseFunction::Point maxPoint{100.0f, 100.0f};
    for (int32_t i = 0; i < GetCurveCount(); ++i) {
        GetCurve(i)->SetMotiveIndex(i);
        GetCurve(i)->GetFunction()->Reset(0x20);
        GetCurve(i)->GetFunction()->AddPoint(&minPoint);
        GetCurve(i)->GetFunction()->AddPoint(&maxPoint);
    }
    return true;
}

bool cTSMotiveEffects::DetachPerson()
{
    if (mPerson != nullptr) {
        ifaces::cITSPerson *const oldPerson = mPerson;
        mPerson = nullptr;
        oldPerson->Release();
    }
    if (mMotives != nullptr) {
        ifaces::cITSMotives *const oldMotives = mMotives;
        mMotives = nullptr;
        oldMotives->Release();
    }
    return true;
}

float cTSMotiveEffects::GetAverageHappiness()
{
    // Original 0x5b06d0 assumes mPerson and mMotives are attached (no null check).
    float sum = 0.0f;
    const int32_t count = GetCurveCount();
    for (int32_t i = 0; i < count; ++i) {
        const uint32_t motive = static_cast<uint32_t>(i);
        if (IsActiveHappinessMotive(motive, mPerson)) {
            cITSMotiveCurve *const curve = GetCurveConst(i);
            const float value = mMotives->GetMotive(motive);
            sum += curve->Evaluate(value);
        }
    }
    return (1.0f / static_cast<float>(count - kExcludedHappinessMotiveCount)) * sum;
}

float cTSMotiveEffects::ScoreEntry(cITSTreeTableEntry *entry)
{
    // Original 0x5b07d0 assumes mPerson and mMotives are attached (no null check).
    float sum = 0.0f;
    const int32_t count = GetCurveCount();
    for (int32_t i = 0; i < count; ++i) {
        const uint32_t motive = static_cast<uint32_t>(i);
        if (IsActiveHappinessMotive(motive, mPerson)) {
            const float current = mMotives->GetMotive(motive);
            const float delta = entry->GetAdValue(mPerson, motive);
            cITSMotiveCurve *const curve = GetCurveConst(i);
            sum += curve->Evaluate(current + delta);
        }
    }
    return (1.0f / static_cast<float>(count - kExcludedHappinessMotiveCount)) * sum;
}

uint32_t cTSMotiveEffects::SelectWorstMotiveMask(int32_t maxCount, const uint32_t *motiveEnabled,
                                                 uint32_t excludedMask)
{
    const int32_t count = GetCurveCount();
    std::vector<MotiveScoreEntry> entries;
    if (count != 0) {
        entries.reserve(static_cast<size_t>(static_cast<uint32_t>(count)));
    }

    for (int32_t i = 0; i < count; ++i) {
        const uint32_t motive = static_cast<uint32_t>(i);
        const uint32_t bit = 1u << (motive & 31u);
        if ((excludedMask & bit) == 0u && IsActiveHappinessMotive(motive, mPerson) && motive != 3u) {
            const float value = mMotives->GetMotive(motive);
            entries.push_back(MotiveScoreEntry{motive, value});
        }
    }

    std::sort(entries.begin(), entries.end(),
              [](const MotiveScoreEntry &a, const MotiveScoreEntry &b) { return a.mValue < b.mValue; });

    uint32_t resultMask = 0u;
    int32_t selected = 0;
    for (const MotiveScoreEntry &entry : entries) {
        if (selected >= maxCount) break;
        if (motiveEnabled[entry.mMotive] != 0u) {
            resultMask |= (1u << (entry.mMotive & 31u));
            ++selected;
        }
    }
    return resultMask;
}

void cTSMotiveEffects::ComputeMotiveDerivatives(ifaces::cITSMotives *out)
{
    const int32_t count = GetCurveCount();
    for (int32_t i = 0; i < count; ++i) {
        const uint32_t motive = static_cast<uint32_t>(i);
        if (out->IsMotiveValid(motive) && motive != 4u && motive != 3u) {
            cITSMotiveCurve *const curve = GetCurveConst(i);
            const float current = mMotives->GetMotive(motive);
            const float nextVal = curve->Evaluate(current + 1.0f);
            const float currVal = curve->Evaluate(current);
            out->SetMotive(motive, nextVal - currVal);
        }
    }
}

cTSMotiveEffects *__fastcall cTSMotiveEffectsAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTSMotiveEffects();
}

void __fastcall cTSMotiveEffectsAdapters::Destruct(cTSMotiveEffects *self, void *)
{
    [[msvc::forceinline_calls]] self->cTSMotiveEffects::~cTSMotiveEffects();
}
