#include "ts/cTSSimLoopProbe.h"

#include "rz/Singleton_20ddfb.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSSimulator.h"

namespace {

constexpr int32_t kStopwatchMode = 3;

} // namespace

cTSSimLoopProbe *__cdecl cTSSimLoopProbe::Create() { return new cTSSimLoopProbe; }

cTSSimLoopProbe::cTSSimLoopProbe()
{
    mObjectWatch.Construct(kStopwatchMode);
    mLoopWatch.Construct(kStopwatchMode);
}

bool cTSSimLoopProbe::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSSimLoopProbe::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

void cTSSimLoopProbe::BeginLoop()
{
    const auto index = static_cast<uint32_t>(mLoopNumber % kMaxLoops);
    if (index >= mLoops.size()) mLoops.push_back(Loop());
    mLoops[index].mSamples.clear();
    auto *const simulator = static_cast<cITSSimulator *>(TSGlobals()->GetSimulator());
    mLoops[index].mTicks = simulator->GetSimulationTicks();
    mLoopWatch.Restart();
}

void cTSSimLoopProbe::EndLoop()
{
    mLoopWatch.Stop();
    ++mLoopNumber;
}

void cTSSimLoopProbe::BeginObject(int16_t) { mObjectWatch.Restart(); }

void cTSSimLoopProbe::EndObject(int16_t objectId)
{
    mObjectWatch.Stop();
    Loop &loop = mLoops[static_cast<uint32_t>(mLoopNumber) % mLoops.size()];
    loop.mSamples.push_back({objectId, mObjectWatch.Elapsed()});
}

const cITSSimLoopProbe::Loop *cTSSimLoopProbe::GetLoop(int32_t index)
{
    return &mLoops[static_cast<uint32_t>(mLoopNumber + index) % mLoops.size()];
}
