#pragma once
// The two particle descriptions (ts/cTSParticlesDescription.h) for the tests of the parser's particle blocks: contents drawn at
// random, and every member listed by name for a comparison.
#include "ts/cTSParticlesDescription.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <random>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace pdesc {

// Every member of a description, given to `visit(name, member)`.
template <class D, class Visit> void EachBaseMember(D &d, Visit &&visit)
{
    visit("mLife", d.mLife);
    visit("mPreroll", d.mPreroll);
    visit("mRate", d.mRate);
    visit("mRateVary", d.mRateVary);
    visit("mRateMode", d.mRateMode);
    visit("mDelayRange", d.mDelayRange);
    visit("m30", d.m30);
    visit("mDirectionMin", d.mDirectionMin);
    visit("mDirectionMax", d.mDirectionMax);
    visit("mEmitVolume", d.mEmitVolume);
    visit("mSourceMin", d.mSourceMin);
    visit("mSourceMax", d.mSourceMax);
    visit("mSourceRing", d.mSourceRing);
    visit("mSize", d.mSize);
    visit("mSizeVary", d.mSizeVary);
    visit("mAlpha", d.mAlpha);
    visit("mAlphaVary", d.mAlphaVary);
    visit("mColors", d.mColors);
    visit("mColorVary", d.mColorVary);
    visit("mAspect", d.mAspect);
    visit("mAspectVary", d.mAspectVary);
    visit("mForce", d.mForce);
    visit("mGlobalWind", d.mGlobalWind);
    visit("mBomb", d.mBomb);
    visit("mBombCentre", d.mBombCentre);
    visit("mDrag", d.mDrag);
    visit("mAlignment", d.mAlignment);
    visit("mScrew", d.mScrew);
    visit("mWarps", d.mWarps);
    for (auto &b : d.mBloom) visit("mBloom", b);
    visit("mBounce", d.mBounce);
    for (auto &f : d.mTerrainRepel) visit("mTerrainRepel", f);
    visit("mDeath", d.mDeath);
    visit("mDeathByWater", d.mDeathByWater);
    visit("mHeightRange", d.mHeightRange);
    visit("mLimitHeight", d.mLimitHeight);
    visit("mColliders", d.mColliders);
    visit("mAttractors", d.mAttractors);
    visit("mPath.mPoints", d.mPath.mPoints);
    visit("mPath.mFlags", d.mPath.mFlags);
    visit("mFlags", d.mFlags);
}
template <class D, class Visit>
    requires std::is_same_v<std::remove_const_t<D>, cTSParticlesDescription>
void EachMember(D &d, Visit &&visit)
{
    EachBaseMember(d, visit);
    visit("mRateBySpeed", d.mRateBySpeed);
    for (auto &v : d.mRotateAxis) visit("mRotateAxis", v);
    visit("mRotateCount", d.mRotateCount);
    for (auto &v : d.mRotateVary) visit("mRotateVary", v);
    for (auto &f : d.mRotateOffset) visit("mRotateOffset", f);
    for (auto &c : d.mRotateCurve) visit("mRotateCurve", c);
    visit("mPivots", d.mPivots);
    visit("mPivotVary", d.mPivotVary);
    visit("mMaterial", d.mMaterial);
    for (auto &b : d.mTile) visit("mTile", b);
    visit("mDraw", d.mDraw);
    visit("mLayer", d.mLayer);
    visit("mFrameSpeed", d.mFrameSpeed);
    visit("mFrameStart", d.mFrameStart);
    visit("mFrameCount", d.mFrameCount);
    visit("mStretch", d.mStretch);
    visit("mScrewRadius", d.mScrewRadius);
    visit("mScrewRadiusToSpeed", d.mScrewRadiusToSpeed);
    visit("mScrewRadiusVary", d.mScrewRadiusVary);
    visit("mScrewRadiusMax", d.mScrewRadiusMax);
    visit("mScrewAngle", d.mScrewAngle);
    visit("mScrewAngleToSpeed", d.mScrewAngleToSpeed);
    visit("mScrewAngleVary", d.mScrewAngleVary);
    visit("mConstrain", d.mConstrain);
    visit("mConstrainOffset", d.mConstrainOffset);
    visit("mWalkDelay", d.mWalkDelay);
    visit("mWalkStrength", d.mWalkStrength);
    visit("mWalkTurn", d.mWalkTurn);
    visit("mDeathEffect", d.mDeathEffect);
}
template <class D, class Visit>
    requires std::is_same_v<std::remove_const_t<D>, cTSMetaParticlesDescription>
void EachMember(D &d, Visit &&visit)
{
    EachBaseMember(d, visit);
    visit("mRotateCurve", d.mRotateCurve);
    visit("mRotateVary", d.mRotateVary);
    visit("mRotateOffset", d.mRotateOffset);
    visit("mEffect", d.mEffect);
    for (auto &walk : d.mWalks) {
        visit("mWalks.mDelay", walk.mDelay);
        visit("mWalks.mStrength", walk.mStrength);
        for (auto &f : walk.mTurn) visit("mWalks.mTurn", f);
        visit("mWalks.mMix", walk.mMix);
    }
    visit("mPreferDir", d.mPreferDir);
    visit("mDamp", d.mDamp);
    visit("mBank", d.mBank);
    visit("mTractorResetSpeed", d.mTractorResetSpeed);
}

// ---- contents drawn from a generator: the two sides draw from generators of the same seed ----

inline const float kNumbers[] = {0.5f, -2.0f, 0.0f, 1.0f, -0.0f, 7.25f, 1e-7f, 0.25f, 255.0f, 2.5e-3f, 4.0f, -3.5f, 100.0f, 0.75f};
inline const char *const kNames[] = {"", "smoke", "a much longer name than fifteen", "x y", "light"};

struct Filler {
    std::mt19937 &gen;

    float Number() { return kNumbers[gen() % std::size(kNumbers)]; }
    void operator()(const char *, float &f) { f = Number(); }
    void operator()(const char *, uint8_t &b) { b = static_cast<uint8_t>(gen()); }
    void operator()(const char *, uint32_t &w) { w = gen(); }
    void operator()(const char *, uint64_t &w)
    {
        w = gen();
        w = w << 32 | gen();
    }
    void operator()(const char *, std::string &s) { s = kNames[gen() % std::size(kNames)]; }
    void operator()(const char *, fxdesc::Vector2 &v)
    {
        v.x = Number();
        v.y = Number();
    }
    void operator()(const char *, fxdesc::Vector3 &v)
    {
        v.x = Number();
        v.y = Number();
        v.z = Number();
    }
    void operator()(const char *, fxdesc::Color &c) // (a wide range: colors and pivots)
    {
        c.r = Number();
        c.g = Number();
        c.b = Number();
    }
    void operator()(const char *, cTSEffectCurve &curve)
    {
        curve.mKind = gen() % 2 ? cTSEffectCurve::kList : cTSEffectCurve::kWave;
        curve.mValues.assign(curve.mKind == cTSEffectCurve::kWave ? 4 : gen() % 4, 0.0f); // a wave has its four values (0xbdcb80)
        for (float &f : curve.mValues) f = Number();
    }
    void operator()(const char *, cTSParticleWarp &warp)
    {
        (*this)("", warp.mValue);
        (*this)("", warp.mFirst);
        (*this)("", warp.mSecond);
    }
    void operator()(const char *, cTSParticlePathPoint &point)
    {
        (*this)("", point.mPosition);
        (*this)("", point.mVelocity);
        (*this)("", point.mTime);
    }
    void operator()(const char *, cTSParticleAttractor &a)
    {
        (*this)("", a.mHasCentre);
        (*this)("", a.mCentre);
        for (float *f : {&a.mForceParamX, &a.mForceParamY, &a.mForceParamZ, &a.mStrength, &a.m30}) *f = Number();
        (*this)("", a.mCurve);
    }
    void operator()(const char *, cTSParticleCollider &c)
    {
        c.mFlags = gen();
        for (std::string *s : {&c.mName, &c.mHitEffect, &c.mKillEffect}) (*this)("", *s);
        for (fxdesc::Vector3 &v : c.mPlane) (*this)("", v);
        for (float *f : {&c.m40, &c.m44, &c.mDrag, &c.mBounce, &c.mKillChance}) *f = Number();
    }
    template <class T> void operator()(const char *, std::vector<T> &items)
    {
        items.clear();
        const uint32_t count = gen() % 4;
        items.reserve(count + gen() % 3);
        for (uint32_t i = 0; i < count; ++i) {
            items.emplace_back();
            (*this)("", items.back());
        }
    }
};
template <class D> void Fill(D &d, std::mt19937 &gen) { EachMember(d, Filler{gen}); }

// ---- a description (or another part of a case's outcome) as named words ----

class Dump {
public:
    // Whether the last collider's plane was set (the constructor leaves it as the memory was).
    bool mLastPlaneSet = true;

    void operator()(const char *name, float f)
    {
        uint32_t word;
        std::memcpy(&word, &f, sizeof word);
        Add(name, word);
    }
    void operator()(const char *name, uint8_t b) { Add(name, b); }
    void operator()(const char *name, bool b) { Add(name, b); }
    void operator()(const char *name, uint32_t w) { Add(name, w); }
    void operator()(const char *name, int32_t w) { Add(name, static_cast<uint32_t>(w)); }
    void operator()(const char *name, uint64_t w)
    {
        Add(name, static_cast<uint32_t>(w));
        Add(name, static_cast<uint32_t>(w >> 32));
    }
    void operator()(const char *name, const std::string &s)
    {
        Add(name, static_cast<uint32_t>(s.size()));
        for (const char c : s) Add(name, static_cast<uint8_t>(c));
    }
    void operator()(const char *name, const fxdesc::Vector2 &v)
    {
        for (const float f : {v.x, v.y}) (*this)(name, f);
    }
    void operator()(const char *name, const fxdesc::Vector3 &v)
    {
        for (const float f : {v.x, v.y, v.z}) (*this)(name, f);
    }
    void operator()(const char *name, const fxdesc::Color &c)
    {
        for (const float f : {c.r, c.g, c.b}) (*this)(name, f);
    }
    void operator()(const char *name, const cTSEffectCurve &curve)
    {
        Add(name, curve.mKind);
        (*this)(name, curve.mValues);
    }
    void operator()(const char *name, const cTSParticleWarp &warp)
    {
        (*this)(name, warp.mValue);
        (*this)(name, warp.mFirst);
        (*this)(name, warp.mSecond);
    }
    void operator()(const char *name, const cTSParticlePathPoint &point)
    {
        (*this)(name, point.mPosition);
        (*this)(name, point.mVelocity);
        (*this)(name, point.mTime);
    }
    void operator()(const char *name, const cTSParticleAttractor &a)
    {
        (*this)(name, a.mHasCentre);
        (*this)(name, a.mCentre);
        for (const float f : {a.mForceParamX, a.mForceParamY, a.mForceParamZ, a.mStrength, a.m30}) (*this)(name, f);
        (*this)(name, a.mCurve);
    }
    void operator()(const char *name, const cTSParticleCollider &c, bool planeSet = true)
    {
        Add(name, c.mFlags);
        for (const std::string *s : {&c.mName, &c.mHitEffect, &c.mKillEffect}) (*this)(name, *s);
        if (planeSet)
            for (const fxdesc::Vector3 &v : c.mPlane) (*this)(name, v);
        for (const float f : {c.m40, c.m44, c.mDrag, c.mBounce, c.mKillChance}) (*this)(name, f);
    }
    template <class T> void operator()(const char *name, const std::vector<T> &items)
    {
        Add(name, static_cast<uint32_t>(items.size()));
        for (const T &item : items) (*this)(name, item);
    }
    void operator()(const char *name, const std::vector<cTSParticleCollider> &items)
    {
        Add(name, static_cast<uint32_t>(items.size()));
        for (const cTSParticleCollider &item : items) (*this)(name, item, mLastPlaneSet || &item != &items.back());
    }
    void Add(const char *name, uint32_t word) { mWords.emplace_back(name, word); }

    // What the first difference from `other` is; empty when there is none.
    std::string Difference(const Dump &other) const
    {
        char text[200];
        for (size_t i = 0; i < mWords.size() && i < other.mWords.size(); ++i) {
            if (mWords[i] == other.mWords[i]) continue;
            std::snprintf(text, sizeof text, "word %zu: %s %08x, ours %s %08x", i, mWords[i].first.c_str(), mWords[i].second,
                          other.mWords[i].first.c_str(), other.mWords[i].second);
            return text;
        }
        if (mWords.size() == other.mWords.size()) return {};
        std::snprintf(text, sizeof text, "%zu words, ours %zu", mWords.size(), other.mWords.size());
        return text;
    }
    const std::vector<std::pair<std::string, uint32_t>> &Words() const { return mWords; }

private:
    std::vector<std::pair<std::string, uint32_t>> mWords;
};

} // namespace pdesc
