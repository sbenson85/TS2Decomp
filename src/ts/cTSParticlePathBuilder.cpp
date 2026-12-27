#include "ts/cTSParticlePathBuilder.h"

#include "gz/CommandParser.h"
#include "ts/EffectArguments.h"

#include <algorithm>

using fxdesc::Vector3;
using nGZCommandParser::cError;

cTSParticlePathBuilder::cTSParticlePathBuilder() : mEnded(true) {}
cTSParticlePathBuilder::~cTSParticlePathBuilder() {}

void cTSParticlePathBuilder::Clear()
{
    mPositions.clear();
    mSpeeds.clear();
    mVelocities.clear();
    mTimes.clear();
    mEnded = true;
}

void cTSParticlePathBuilder::BeginPath()
{
    Clear();
    mEnded = false;
}

void cTSParticlePathBuilder::CheckBegun(const char *function) const
{
    if (mEnded) throw cError("Invalid call to cPath::%s(). cPath::BeginPath() must be called first.", function);
}

void cTSParticlePathBuilder::AddPosition(const Vector3 &position)
{
    CheckBegun("AddPosition");
    mPositions.push_back(position);
}

void cTSParticlePathBuilder::AddDeltaPosition(const Vector3 &delta)
{
    CheckBegun("AddPosition");
    mPositions.push_back(mPositions.empty() ? delta : mPositions.back() + delta);
}

void cTSParticlePathBuilder::AddVelocity(const Vector3 &velocity)
{
    CheckBegun("AddVelocity");
    if (!mSpeeds.empty()) throw cError("can't mix speeds and velocities");
    mVelocities.push_back(velocity);
}

void cTSParticlePathBuilder::AddSpeed(float speed)
{
    CheckBegun("AddSpeed");
    if (!mVelocities.empty()) throw cError("can't mix speeds and velocities");
    mSpeeds.push_back(speed);
}

void cTSParticlePathBuilder::AddTime(float time)
{
    CheckBegun("AddTime");
    if (!mTimes.empty() && time < mTimes.back()) throw cError("Times must be ascending!");
    mTimes.push_back(time);
}

void cTSParticlePathBuilder::AddDeltaTime(float delta)
{
    CheckBegun("AddTime");
    if (delta <= 0.0f) throw cError("Delta time negative or 0");
    if (mTimes.empty()) mTimes.push_back(0.0f);
    mTimes.push_back(delta + mTimes.back());
}

void cTSParticlePathBuilder::Check() const
{
    const size_t positions = mPositions.size();
    const auto inconsistent = [positions](size_t count) { return count > 1 && count != positions; };
    if (positions < 2) throw cError("need at least one position"); // (two, in fact)
    if (inconsistent(mVelocities.size())) throw cError("inconsistent number of velocities");
    if (inconsistent(mSpeeds.size())) throw cError("inconsistent number of speeds");
    if (inconsistent(mTimes.size())) throw cError("inconsistent number of times");
    if (mTimes.empty() && mSpeeds.empty()) throw cError("need at least one of time or speed");
    if (!mSpeeds.empty() && !mVelocities.empty()) throw cError("can't mix speeds and velocities");
}

float cTSParticlePathBuilder::SegmentLength(size_t end) const { return Length(mPositions[end] - mPositions[end - 1]); }

float cTSParticlePathBuilder::TotalLength() const
{
    float length = 0.0f;
    for (size_t i = 1; i < mPositions.size(); ++i) length = SegmentLength(i) + length;
    return length;
}

void cTSParticlePathBuilder::EndPath()
{
    if (mEnded) throw cError("Invalid call to cPath::EndPath() without the matching cPath::BeginPath()");
    Check();
    if (mTimes.empty()) {
        if (mSpeeds.size() == 1) {
            mTimes.push_back(TotalLength() / mSpeeds[0]);
        } else { // each segment at the average of its ends' speeds
            float time = 0.0f;
            mTimes.push_back(time);
            for (size_t i = 1; i < mPositions.size(); ++i) {
                const float speed = (mSpeeds[i - 1] + mSpeeds[i]) * 0.5f;
                if (speed > 0.0f) time = SegmentLength(i) / speed + time;
                mTimes.push_back(time);
            }
        }
    }
    if (mTimes.size() == 1) { // the whole path's time shared out by length
        const float duration = mTimes[0];
        const float total = TotalLength();
        mTimes[0] = 0.0f;
        float length = 0.0f;
        for (size_t i = 1; i < mPositions.size(); ++i) {
            length = SegmentLength(i) + length;
            mTimes.push_back(length * duration / total);
        }
    }
    if (mSpeeds.empty() && mVelocities.empty()) {
        const float duration = mTimes.back();
        mSpeeds.push_back(duration > 0.0f ? TotalLength() / duration : 0.0f);
    }
    mEnded = true;
}

void cTSParticlePathBuilder::GetPoints(std::vector<cTSParticlePathPoint> *points) const
{
    Check();
    const size_t last = mPositions.size() - 1;
    for (size_t i = 0; i <= last; ++i) {
        cTSParticlePathPoint point{mPositions[i], {0.0f, 0.0f, 0.0f}, mTimes[i]};
        if (!mSpeeds.empty()) { // a speed: along the line between the positions around this one
            const float speed = mSpeeds.size() == 1 ? mSpeeds[0] : mSpeeds[i];
            const Vector3 direction = mPositions[std::min(i + 1, last)] - mPositions[i == 0 ? 0 : i - 1];
            const float length = Length(direction);
            if (length > 1e-6f) point.mVelocity = direction * (speed / length);
        } else if (!mVelocities.empty()) {
            point.mVelocity = mVelocities.size() == 1 ? mVelocities[0] : mVelocities[i];
        }
        points->push_back(point);
    }
}
