// EA iSND mixer: keeping the device fed. The mixer thread wakes every 10 ms and mixes as far ahead of the write cursor
// as it takes to get over the longest wait there has been between two services.
#include "audio/EaSoundMixerImports.h"
#include "audio/EaSoundMixerInternal.h"

#include <algorithm>

#define NOMINMAX
#include <windows.h>

#include <dsound.h>

namespace isnd {

namespace {

constexpr int kFrameGroup = 16; // the kernels work on whole groups
constexpr int kTicksPerSecond = 100;
constexpr int kTicksBeforeRestart = 30000; // the frame count starts again before it can overflow
constexpr float kClockEnd = 30.0f;
constexpr int kServiceMs = 10;
constexpr int kMaxServiceWait = 200; // ms
constexpr int kStuckLimit = 100;     // services
constexpr int kFailureLimit = 100;
constexpr uint32_t kMaxServiceGap = 300; // ms: a longer one was a halt of the whole program and doesn't count
constexpr uint16_t kGapPeriod = 3000;    // services after which the longest gap is taken afresh
constexpr uint32_t kLeastGap = 10;       // ms
constexpr float kMinMargin = 10.0f, kMaxMargin = 200.0f; // ms

int OutputChannels() { return CurrentSettings().options.channels + CurrentSettings().options.subwoofers; }

uint32_t Milliseconds() { return ImportSlot<DWORD(WINAPI *)(), &ts2_rva_d9a64c>()(); }

// The voices' changes for the next tick; returns the frames until the one after it.
int ServiceTickFrames()
{
    int *const counters = OutputCounters();
    ++counters[kTicks];
    ServiceVoices();
    ServiceClock() = ServiceRate() + ServiceClock();
    MixTime() = uint32_t(RoundToInt(ServiceClock()));
    if (ServiceClock() > kClockEnd) ServiceClock() -= kClockEnd;
    RunTimedCallbacks();
    const int frames =
        (CurrentSettings().options.sampleRate * counters[kTicks] / kTicksPerSecond - counters[kFramesTicked]) &
        0x0fffffff & -kFrameGroup;
    counters[kFramesTicked] += frames;
    if (counters[kTicks] > kTicksBeforeRestart) counters[kTicks] = counters[kFramesTicked] = 0;
    return frames;
}

// Waits out the first services after a start, in which the device hasn't moved yet, and opens a device that has stopped
// for good again. False when there is no position to go by.
bool FindWriteCursor(uint32_t *position)
{
    bool reopened = false;
    do {
        DWORD cursor;
        if (SecondaryBuffer()->GetCurrentPosition(nullptr, &cursor) < 0) return false;
        *position = cursor;
        if (cursor != LastWriteCursor()) {
            LastWriteCursor() = cursor;
            StuckCount() = 0;
            return true;
        }
        if (++StuckCount() >= kStuckLimit) {
            ReleaseSoundDevice(1, false);
            // DEVIATION(ub-fix): <0xe9e0d> goes on with a null buffer when the device doesn't open again.
            if (OpenSoundDevice(1, false) < 0) return false;
            reopened = true;
        }
    } while (reopened);
    return true;
}

// Fits the margin to the longest time a service has had to wait for its turn.
void UpdateServiceMargin()
{
    uint32_t gap = Milliseconds() - ServiceStartTime();
    if (gap > kMaxServiceGap) gap = LongestRecentGap();
    LongestRecentGap() = std::max(LongestRecentGap(), gap);
    if (gap > LongestServiceGap()) {
        LongestServiceGap() = uint16_t(gap);
        ServiceMargin() = float(gap);
    }
    if (int16_t(--ServiceGapCountdown()) <= 0) {
        LongestServiceGap() = uint16_t(std::min<uint32_t>(LongestServiceGap(), LongestRecentGap()));
        ServiceGapCountdown() = kGapPeriod;
        LongestRecentGap() = kLeastGap;
        ServiceMargin() = std::max(float(LongestServiceGap()), kMinMargin);
    }
    ServiceMargin() = std::min(ServiceMargin(), kMaxMargin);
}

} // namespace

// ---- the delay ----

// 0xe9931
int OutputDelay()
{
    DWORD play;
    if (!SoundDevice() || SecondaryBuffer()->GetCurrentPosition(&play, nullptr) < 0) return 0;
    int frames = WriteFrame() - int(play / sizeof(int16_t) / uint32_t(OutputChannels()));
    if (frames < 0) frames += BufferFrames();
    return frames * 1000 / CurrentSettings().options.sampleRate;
}

// 0xeb89c
int LockedOutputDelay()
{
    EnterCritical();
    const int delay = OutputDelay();
    LeaveCritical();
    return delay;
}

// ---- one service ----

// 0xe99a4: in pieces that end where a tick of the voices falls.
void MixAhead(int16_t **output, int frames)
{
    int16_t *out = *output;
    int &framesToTick = OutputCounters()[kFramesToTick];
    while (frames > 0) {
        if (framesToTick <= 0) framesToTick = ServiceTickFrames();
        const int count = std::min(framesToTick, frames);
        framesToTick -= count;
        frames -= count;
        MixOutput(&out, count);
        DeliverPacketEvents();
        out += count * OutputChannels();
    }
}

// 0xe9e0d
void ServiceDevice()
{
    if (!SoundDevice()) return;
    DWORD status;
    SecondaryBuffer()->GetStatus(&status);
    if (status & DSBSTATUS_BUFFERLOST || DeviceFailures() > kFailureLimit) {
        SecondaryBuffer()->Restore();
        DeviceFailures() = 0;
        return;
    }
    if (!(status & DSBSTATUS_PLAYING)) {
        SecondaryBuffer()->Play(0, 0, DSBPLAY_LOOPING);
        DeviceFailures() = 0;
        return;
    }

    uint32_t cursor;
    if (!FindWriteCursor(&cursor)) return;
    const int margin =
        int((double(Latency()) + ServiceMargin()) * 0.001f * CurrentSettings().options.sampleRate);
    int target = (margin + int(cursor / BytesPerFrame())) & 0x0fffffff & -kFrameGroup;
    if (target >= BufferFrames()) target -= BufferFrames();
    // Less than half the buffer behind or more than half ahead: what is there is enough already.
    const int ahead = target - WriteFrame();
    if (ahead > HalfBufferFrames() || (ahead < 0 && ahead > -HalfBufferFrames())) return;

    const int parts[2] = {ahead >= 0 ? ahead : BufferFrames() - WriteFrame(), ahead >= 0 ? 0 : target};
    const int outputs = OutputChannels();
    int start = WriteFrame();
    for (const int frames : parts) {
        if (frames == 0) continue;
        const DWORD bytes = DWORD(frames * outputs) * sizeof(int16_t);
        void *memory;
        DWORD lockedBytes;
        // DEVIATION(ub-fix): <0xe9e0d> mixes into a pointer it never got when the lock fails.
        if (SecondaryBuffer()->Lock(DWORD(start * outputs) * sizeof(int16_t), bytes, &memory, &lockedBytes, nullptr,
                                    nullptr, 0) < 0)
            return;
        int16_t *samples = static_cast<int16_t *>(memory);
        MixAhead(&samples, frames);
        SecondaryBuffer()->Unlock(memory, bytes, nullptr, 0);
        start = 0;
    }
    UpdateServiceMargin();
    WriteFrame() = target;
}

// 0xea0cc
void LockedServiceDevice()
{
    EnterLock()();
    ServiceDevice();
    LeaveLock()();
}

// ---- the thread ----

// 0xea0dd
unsigned long __stdcall MixerThreadMain(void * /*unused*/)
{
    ImportSlot<MMRESULT(WINAPI *)(UINT), &ts2_rva_d9a648>()(1); // timeBeginPeriod
    uint32_t next = Milliseconds();
    ServiceEndTime() = next;
    while (MixerThreadWanted()) {
        if (BeforeServiceHook()) BeforeServiceHook()();
        ServiceStartTime() = ServiceEndTime();
        ServiceEndTime() = Milliseconds();
        LockedServiceDevice();
        next += kServiceMs;
        int wait = int(next - Milliseconds());
        if (wait < 0 || wait > kMaxServiceWait) wait = 1;
        if (AfterServiceHook()) AfterServiceHook()();
        ImportSlot<void(WINAPI *)(DWORD), &ts2_rva_d9a144>()(DWORD(wait));
    }
    ImportSlot<MMRESULT(WINAPI *)(UINT), &ts2_rva_d9a63c>()(1); // timeEndPeriod
    MixerThreadRunning() = false;
    return 0;
}

} // namespace isnd
