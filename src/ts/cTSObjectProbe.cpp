#include "ts/cTSObjectProbe.h"

#include "game/vtable.h"
#include "ifaces/cTSSimulator.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cITSGlobals.h"

#include <algorithm>
#include <cstring>
#include <new>

namespace {
constexpr int32_t kStopwatchMode = 3;
constexpr size_t kReservedEntries = 50; // trees of a frame, steps of a tree

// Ends the running call of `tree`.
void StopTree(ObjectProbeTree &tree)
{
    tree.mTimer.Stop();
    const uint32_t elapsed = tree.mTimer.Elapsed();
    tree.mStats.mElapsed += elapsed;
    tree.mStats.mLongest = std::max(tree.mStats.mLongest, static_cast<int32_t>(elapsed));
}
} // namespace

ObjectProbeTree::ObjectProbeTree()
{
    mStepTimer.Construct(kStopwatchMode);
    mTimer.Construct(kStopwatchMode);
    mSteps.reserve(kReservedEntries);
}

ObjectProbeFrame::ObjectProbeFrame()
{
    mUnidentified10.Construct(kStopwatchMode);
    mUnidentified28.Construct(kStopwatchMode);
    mTrees.reserve(kReservedEntries);
    ObjectProbeTree unknown;
    unknown.mStats.mName.mString = "unknown tree";
    mTrees.push_back(unknown);
}

cTSObjectProbe::cTSObjectProbe() : mFrameTimes(new double[kFrames]), mFrames(kFrames)
{
    mFrameTimer.Construct(kStopwatchMode);
}

cTSObjectProbe *cTSObjectProbe::Create()
{
    return new (std::nothrow) cTSObjectProbe;
}

bool cTSObjectProbe::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kIid) return false;
    *out = static_cast<cITSObjectProbe *>(this);
    AddRef();
    return true;
}

uint32_t cTSObjectProbe::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

void cTSObjectProbe::BeginFrame()
{
    if (mDisabled) return;
    CurrentFrame().mTime = As<ifaces::cTSSimulator>(TSGlobals()->GetSimulator())->GetSimulationTicks();
    mFrameTimer.Start();
}

void cTSObjectProbe::EndFrame()
{
    if (mDisabled) return;
    mFrameTimer.Stop();
    mFrameTimes[mFrameTimeCount++ % mFrameTimeCapacity] = mFrameTimer.Elapsed();
    mFrameTimer.Restart();
    mAverageStale = true;
    for (ObjectProbeTree &tree : CurrentFrame().mTrees) StopTree(tree);
    ++mFrameIndex;
}

double cTSObjectProbe::GetAverageFrameTime()
{
    if (mAverageStale) {
        const int32_t count = std::min(mFrameTimeCount, mFrameTimeCapacity);
        double average = 0.0;
        for (int32_t i = 0; i < count; ++i) average += mFrameTimes[i];
        if (count > 0) average /= count;
        mAverageStale = false;
        mAverageFrameTime = average;
    }
    return static_cast<int32_t>(mAverageFrameTime);
}

void cTSObjectProbe::RestartUnidentified28()
{
    if (!mDisabled) CurrentFrame().mUnidentified28.Restart();
}

void cTSObjectProbe::RestartUnidentified28Again()
{
    if (!mDisabled) CurrentFrame().mUnidentified28.Restart();
}

void cTSObjectProbe::RestartUnidentified10()
{
    if (!mDisabled) CurrentFrame().mUnidentified10.Restart();
}

void cTSObjectProbe::StopUnidentified10()
{
    if (!mDisabled) CurrentFrame().mUnidentified10.Stop();
}

void cTSObjectProbe::BeginStep()
{
    if (!mDisabled) CurrentFrame().CurrentTree().mStepTimer.Restart();
}

void cTSObjectProbe::EndStep(int32_t id)
{
    if (mDisabled) return;
    ObjectProbeTree &tree = CurrentFrame().CurrentTree();
    tree.mStepTimer.Stop();
    auto step = std::find_if(tree.mSteps.begin(), tree.mSteps.end(),
                             [id](const ObjectProbeStats &known) { return known.mId == id; });
    if (step == tree.mSteps.end()) {
        ObjectProbeStats added;
        added.mId = id;
        tree.mSteps.push_back(added);
        step = tree.mSteps.end() - 1;
    }
    ++step->mCount;
    step->mElapsed += tree.mStepTimer.Elapsed();
}

void cTSObjectProbe::BeginTree(const cRZString *name, uint16_t unidentified34, uint16_t unidentified36, bool flagged)
{
    if (mDisabled) return;
    ObjectProbeFrame &frame = CurrentFrame();
    const auto count = static_cast<int32_t>(frame.mTrees.size());
    frame.mCurrentTree = 0;
    while (frame.mCurrentTree < count && std::strcmp(name->ToChar(), frame.CurrentTree().mStats.mName.ToChar()) != 0)
        ++frame.mCurrentTree;
    if (frame.mCurrentTree == count) {
        ObjectProbeTree added;
        added.mStats.mName.mString = name->mString;
        added.mStats.mUnidentified34 = unidentified34;
        added.mStats.mUnidentified36 = unidentified36;
        frame.mTrees.push_back(added);
    }
    ObjectProbeTree &tree = frame.CurrentTree();
    ++(flagged ? tree.mStats.mFlaggedCalls : tree.mStats.mCalls);
    tree.mTimer.Restart();
}

void cTSObjectProbe::EndTree()
{
    if (mDisabled) return;
    ObjectProbeFrame &frame = CurrentFrame();
    if (frame.mCurrentTree != 0) StopTree(frame.CurrentTree());
}

ObjectProbeFrame *cTSObjectProbe::GetFrame(int32_t offset)
{
    return &mFrames[static_cast<uint32_t>(mFrameIndex + offset) % mFrames.size()];
}
