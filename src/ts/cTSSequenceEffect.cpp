#include "ts/cTSSequenceEffect.h"

#include "ts/ParticleMath.h"
#include "ts/cTSCompDescription.h"

#include <bit>
#include <cstring>
#include <new>

// (no local cast struct needed: cITSVisualEffect declares slots 9-10 UpdateInside / UpdateFrom)

cTSSequenceEffect::cTSSequenceEffect(const cTSSequenceDescription *description)
    : mDescription(description), mRunning(false), mRestart(true), mElapsed(0), mIndex(0), mNext(0), mWaitForEffect(false),
      mHidden(true)
{
    // The two placements start as the identity; the padding byte after each one's flags stays as it was.
    for (fx::EffectsTransform *t : {&mLocal, &mParent}) {
        t->flags = 0;
        t->pad[1] = 0;
        t->pad[2] = 0;
        std::memset(t->m, 0, sizeof(t->m));
        t->m[0][0] = t->m[1][1] = t->m[2][2] = 1.0f;
        t->scale = 1.0f;
        t->translation = fx::Vector3{0, 0, 0};
    }
    mLoop = (description->mFlags >> 1) & 1;
    mStopOld = (description->mFlags >> 2) & 1;
}

cTSSequenceEffect::~cTSSequenceEffect()
{
    cTSSequenceEffect::Stop(1);
}

cITSComponentEffect *__cdecl cTSSequenceEffect::Create(const cTSSequenceDescription *description)
{
    return new (std::nothrow) cTSSequenceEffect(description);
}

void cTSSequenceEffect::Attach(cIGZUnknown *factory) { mFactory.Assign(static_cast<cITSEffectsManager *>(factory)); }

void cTSSequenceEffect::Start(uint32_t a)
{
    if (mDescription->mEntries.begin() == mDescription->mEntries.end()) {
        mRunning = false;
        return;
    }
    mRunning = true;
    // ORIGINAL-BUG: a nonzero a without mRestart keeps mIndex, which can be past the end of mEntries after the
    // sequence ran out, and AddToScene then reads past the end.
    if (a == 0 || mRestart) {
        mElapsed = 0;
        mIndex = 0;
        mNext = 0;
        mWaitForEffect = false;
    }
    mRestart = false;
}

void cTSSequenceEffect::Stop(uint32_t how)
{
    if (mCurrent.Get()) {
        mCurrent->StopEffect(how);
        mCurrent.Reset();
    }
    if (how == 0) {
        mRunning = false;
        return;
    }
    if (!mFinishing.empty()) {
        for (size_t i = 0; i < mFinishing.size(); ++i)
            if (mFinishing[i]->IsEffectRunning()) mFinishing[i]->StopEffect(how);
        mFinishing.clear();
    }
    mRunning = false;
}

bool cTSSequenceEffect::IsRunning() { return mRunning || !mFinishing.empty(); }

void cTSSequenceEffect::DropFinished()
{
    size_t keep = 0;
    for (size_t i = 0; i < mFinishing.size(); ++i) {
        if (!mFinishing[i]->IsEffectRunning()) continue;
        if (i > keep) mFinishing[keep].Assign(mFinishing[i].Get());
        ++keep;
    }
    mFinishing.erase(mFinishing.begin() + keep, mFinishing.end());
}

void cTSSequenceEffect::AddToScene(void *step, void *)
{
    if (!mRunning) {
        DropFinished();
        return;
    }
    const float elapsed = fx::Add(std::bit_cast<float>(step), mElapsed);
    mElapsed = elapsed;
    float next;
    bool due;
    if (!mWaitForEffect) {
        next = mNext;
        due = elapsed >= next;
    } else if (!mCurrent.Get() || !mCurrent->IsEffectRunning()) {
        next = elapsed;
        mNext = elapsed;
        due = true;
    } else {
        mNext = elapsed;
        return;
    }
    if (!due) return;
    if (next > 0.0f) {
        ++mIndex;
        const auto &entries = mDescription->mEntries;
        if (mIndex >= entries.size()) {
            if (!(mDescription->mFlags & 1)) {
                Stop(mStopOld);
                return;
            }
            mIndex = 0;
        }
        if (mCurrent.Get() && mCurrent->IsEffectRunning()) {
            bool keep = true;
            if (!((mDescription->mFlags >> 3) & 1)) {
                mCurrent->StopEffect(mStopOld);
                keep = mStopOld == 0;
            }
            if (keep) {
                mFinishing.push_back(mCurrent);
                DropFinished();
            }
            mCurrent.Reset();
        }
    }
    const auto &entry = mDescription->mEntries[mIndex];
    const float wait = entry.mPosition.x;
    bool waits;
    if (wait >= 0.0f) {
        const float random = static_cast<float>(fx::GameRandom().RandomDoubleRangeUniform(wait, entry.mPosition.y));
        mNext = fx::Add(random, mNext);
        waits = false;
    } else {
        waits = true;
    }
    mWaitForEffect = waits;
    if (entry.mName.empty() || !mFactory.Get()) return;
    mCurrent.Reset();
    if (!mFactory->CreateVisualEffect(entry.mName.c_str(), mCurrent.Address())) return;
    cITSVisualEffect *const effect = mCurrent.Get();
    effect->UpdateFrom(&mLocal);
    effect->UpdateInside(&mParent);
    effect->StartEffect(mLoop);
    mCurrent->SetHidden(!mHidden);
}

void cTSSequenceEffect::Update(const fx::EffectsTransform *local, const fx::EffectsTransform *parent)
{
    std::memcpy(&mLocal, local, sizeof(mLocal));
    std::memcpy(&mParent, parent, sizeof(mParent));
    if (mCurrent.Get()) {
        mCurrent->UpdateFrom(&mLocal);
        mCurrent->UpdateInside(&mParent);
    }
}

void cTSSequenceEffect::SetFlagged(bool value)
{
    mHidden = value;
    const bool shown = !value;
    if (mCurrent.Get()) mCurrent->SetHidden(shown);
    for (size_t i = 0; i < mFinishing.size(); ++i) mFinishing[i]->SetHidden(shown);
}
