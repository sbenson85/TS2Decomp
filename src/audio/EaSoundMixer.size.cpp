// EA iSND mixer: starting and stopping the library, its lock, its settings, and the calls the game makes on effect
// buses. EaSoundMixer.h has the overview.
#include "audio/EaSoundMixerInternal.h"

#include "game/import_slots.h"

#include <algorithm>
#include <cstring>

#define NOMINMAX
#include <windows.h>

#include <intrin.h>

namespace isnd {

// ---- errors ----

// 0xe73e4
int MapError(int error)
{
    switch (error) {
    case 0: return 0;
    case -9:
    case -6: return kStatusNoMemory;
    case -7: return -11;
    case -8: return kStatusNotStarted;
    case kErrorNoDriver: return -9;
    case kErrorNotRunning: return -4;
    case kErrorBadDevice: return -8;
    case kErrorDeviceInUse: return -7;
    case -19: return -1;
    default: return kStatusFailed;
    }
}

// ---- the lock ----

// 0xe8f31
void CreateMixerMutex()
{
    MixerMutex() =
        ImportSlot<HANDLE(WINAPI *)(LPSECURITY_ATTRIBUTES, BOOL, LPCSTR), &ts2_rva_d9a3ec>()(nullptr, FALSE, nullptr);
}

// 0xe8f42
void CloseMixerMutex() { ImportSlot<BOOL(WINAPI *)(HANDLE), &ts2_rva_d9a17c>()(MixerMutex()); }

// 0xe8f4f
void WaitForMixerMutex() { ImportSlot<DWORD(WINAPI *)(HANDLE, DWORD), &ts2_rva_d9a184>()(MixerMutex(), INFINITE); }

// 0xe8f5e
void ReleaseMixerMutex() { ImportSlot<BOOL(WINAPI *)(HANDLE), &ts2_rva_d9a3f0>()(MixerMutex()); }

// What EnterLock and LeaveLock point to unless a program supplies a lock of its own.
// 0xe7358
void __cdecl DefaultEnterLock() { WaitForMixerMutex(); }

// 0xe735d
void __cdecl DefaultLeaveLock() { ReleaseMixerMutex(); }

// 0xe7362
void EnterCritical()
{
    EnterLock()();
    ++LockDepth();
}

// 0xe7370
void LeaveCritical()
{
    --LockDepth();
    LeaveLock()();
}

// ---- timed callbacks ----

// 0xe71af: once for each new mix time. A callback may unlink itself.
void RunTimedCallbacks()
{
    if (MixTime() == TimedCallbacksTime()) return;
    TimedCallbacksTime() = MixTime();
    for (TimedCallback *entry = TimedCallbacks(); entry;) {
        TimedCallback *const next = entry->next;
        entry->call(entry->context);
        entry = next;
    }
}

// ---- the processor ----

// 0xed700: whether the processor lets the ID flag change, which means it has CPUID.
int HasCpuid()
{
    constexpr unsigned kIdFlag = 0x200000;
    const unsigned before = __readeflags();
    __writeeflags(before ^ kIdFlag);
    const unsigned after = __readeflags();
    __writeeflags(before);
    return int(after ^ before);
}

// 0xed71d
void QueryCpuid(uint32_t *registers, uint32_t leaf)
{
    int values[4];
    __cpuid(values, int(leaf));
    std::memcpy(registers, values, sizeof values);
}

// 0xeb999: Windows 95 doesn't save the SSE registers, so SSE counts for nothing there.
int DetectCpuFeatures()
{
    constexpr uint32_t kEdxSse = 1u << 25, kEdx3DNow = 1u << 31;

    OSVERSIONINFOA version{};
    version.dwOSVersionInfoSize = sizeof version;
    ImportSlot<BOOL(WINAPI *)(LPOSVERSIONINFOA), &ts2_rva_d9a138>()(&version);
    const bool isWindows95 = version.dwPlatformId == VER_PLATFORM_WIN32_WINDOWS && version.dwMinorVersion == 0;

    int features = kCpuBase;
    if (!HasCpuid()) return features;
    uint32_t registers[4];
    QueryCpuid(registers, 0);
    if (registers[0] < 1) return features;
    QueryCpuid(registers, 1);
    if ((registers[3] & kEdxSse) && !isWindows95) features |= kCpuSse;
    QueryCpuid(registers, 0x80000001);
    if (registers[3] & kEdx3DNow) features |= kCpu3DNow;
    return features;
}

// ---- what the device can do ----

// 0xe8878
int CapsProbed() { return CapsProbedFlag(); }

// 0xe887e: asks DirectSound the first time and sets every option to its default then; modes, which may be null, gets
// the output modes it found.
int ProbeCaps(uint8_t *modes)
{
    if (CapsProbedFlag()) {
        if (modes) std::memcpy(modes, ProbedModes(), kOutputModeCount);
        return 0;
    }
    std::memset(ProbedModes(), 0, kOutputModeCount);
    CapsProbedFlag() = 1;
    DeviceCaps &caps = CurrentSettings().caps;
    const int status = ProbeSoundDevice(&caps.maxChannels, ProbedModes());
    if (status < 0) return status;
    if (modes) std::memcpy(modes, ProbedModes(), kOutputModeCount);

    caps.maxVoices = 255;
    caps.minRate = 11025;
    caps.maxRate = 48000;
    caps.minChannels = 1;
    Options &options = CurrentSettings().options;
    options.useSse = 1;
    options.codecCount = 1;
    options.codecs[0] = 0x24;
    options.voices = 32;
    options.maxStreams = 16;
    options.sampleRate = 44100;
    options.channels = 2;
    options.quality = 25;
    CpuFeatures() = uint8_t(DetectCpuFeatures());
    return 0;
}

// 0xe894d
int QueryModes(Settings * /*unused*/, uint8_t *modes)
{
    std::memset(modes, 0, kOutputModeCount);
    return std::min(ProbeCaps(modes), 0);
}

// 0xe8969
int ProbeCapsOnly() { return std::min(ProbeCaps(nullptr), 0); }

// ---- settings ----

// 0xe8f6b: the current settings, made from the defaults the first time. The status is that of the first probe.
int GetSettings(Settings *settings)
{
    if (!SettingsReady()) {
        Options &options = CurrentSettings().options;
        options.packetSlots = 16;
        options.unidentified27 = 0x5a;
        options.stealEqualPriority = 1;
        options.latencyPreset = kLatencyDefault;
        options.serviceInterval = -1.0f;
        AppliedOptions() = options;
        if (CapsProbed() != 1) ProbeStatus() = ProbeCapsOnly();
        SettingsReady() = 1;
    }
    const int status = ProbeStatus();
    std::memmove(settings, &CurrentSettings(), sizeof *settings);
    return status;
}

// 0xe8fe0: the caps are the device's, so they aren't taken over.
int ApplySettings(const Settings *settings)
{
    Settings &current = CurrentSettings();
    std::memmove(&current.options, &settings->options, sizeof current.options);
    std::memmove(current.unidentifiedB8, settings->unidentifiedB8, sizeof current.unidentifiedB8);
    ValidateOptions();
    AppliedOptions() = current.options;
    return 0;
}

namespace {

// Speaker layouts have 1, 2, 4 or 6 outputs, the last as 5 and a subwoofer.
void ValidateLayout(Options &options)
{
    if (options.channels == 4 || options.channels == 2) {
        options.subwoofers = 0;
    } else if (options.channels == 6 && options.subwoofers == 0) {
        options.channels = 5;
        options.subwoofers = 1;
    }
}

void DropEmptyCodecs(Options &options)
{
    for (int i = 0; i < options.codecCount;) {
        if (options.codecs[i] != 0) {
            ++i;
            continue;
        }
        --options.codecCount;
        for (int j = i; j < options.codecCount; ++j) options.codecs[j] = options.codecs[j + 1];
    }
}

} // namespace

// 0xe8978: brings the options within what the device and the library can do. While the library runs only the resample
// quality may change.
int ValidateOptions()
{
    const DeviceCaps &caps = CurrentSettings().caps;
    Options &options = CurrentSettings().options;
    SetResampleQuality(options.quality);
    if (Initialized()) {
        const uint8_t quality = options.quality;
        options = AppliedOptions();
        options.quality = quality;
        return 0;
    }

    options.channels = std::min(std::max(options.channels, caps.minChannels), caps.maxChannels);
    options.sampleRate = std::min(std::max(options.sampleRate, caps.minRate), caps.maxRate);
    options.voices = std::min(options.voices, caps.maxVoices);
    options.maxStreams = std::min(options.maxStreams, uint8_t(kMaxPacketPlayers));
    if (!caps.allowsOption1a) options.option1a = 0;
    ValidateLayout(options);
    VoiceCount() = options.voices;
    DropEmptyCodecs(options);

    float interval = options.serviceInterval;
    if (interval == -1.0f) interval = 20.0f;
    interval = std::min(std::max(interval, 10.0f), 100.0f);
    ServiceInterval() = interval;
    ServiceRate() = float(10.0 / interval);

    if (options.useSse && (DetectCpuFeatures() & kCpuSse)) {
        CpuFeatures() |= kCpuSse;
    } else {
        CpuFeatures() &= uint8_t(~kCpuSse);
        options.useSse = 0;
    }
    return 0;
}

// 0xe8b8f
int ApplyOutputMode(Settings *settings, uint32_t mode)
{
    Options &options = settings->options;
    switch (mode) {
    case kOutputMono: options.channels = 1; break;
    case kOutputStereo:
    case kOutputStereoAlternate: options.channels = 2; break;
    case kOutputQuad: options.channels = 4; break;
    case kOutput5Point1:
        options.channels = 5;
        options.subwoofers = 1;
        break;
    default: break;
    }
    return 0;
}

// 0xe737d
int SetMasterVolume(int volume)
{
    if (!Initialized()) return kStatusNotStarted;
    EnterCritical();
    MasterVolume() = float(volume * double(1.0f / 127.0f));
    for (int i = 0; i < VoiceCount(); ++i) {
        if (Voices()[i].state != kVoicePlaying) continue;
        UpdateLevel(i);
        ApplyGains(i);
    }
    LeaveCritical();
    return 0;
}

// 0xe7442
int SetMaxStreams(uint32_t count)
{
    Settings settings;
    GetSettings(&settings);
    settings.options.maxStreams = uint8_t(count);
    ApplySettings(&settings);
    return 0;
}

// 0xe746e
int QueryOutputMode(uint32_t mode, uint8_t *supported)
{
    Settings settings;
    *supported = 0;
    const int status = QueryModes(&settings, QueriedModes());
    if (status < 0) return MapError(status);
    if (QueriedModes()[mode] == 1) *supported = 1;
    return 0;
}

// 0xe74b2
int SetOutputMode(uint32_t mode)
{
    uint8_t supported;
    QueryOutputMode(mode, &supported);
    if (!supported) return kStatusBadArgument;
    if (Initialized())
        DeferredOutputMode() = {mode, 1};
    else
        CurrentOutputMode() = mode;
    return 0;
}

// 0xe74f7
int GetOutputMode(uint32_t *mode)
{
    *mode = CurrentOutputMode();
    return 0;
}

// 0xe7506: the nearest rate the device has.
int ClampSampleRate(uint32_t device, int rate, int *clamped)
{
    Settings settings;
    GetSettings(&settings);
    if (device != 0) return kStatusBadArgument;
    const int lowest = settings.caps.minRate, highest = settings.caps.maxRate;
    *clamped = rate < lowest ? lowest : rate > highest ? highest : rate;
    return 0;
}

// 0xe754c
int SetSampleRate(uint32_t device, int rate)
{
    Settings settings;
    GetSettings(&settings);
    const uint16_t newRate = uint16_t(std::min(rate, 0xffff));
    if (device != 0) return kStatusBadArgument;
    if (Initialized()) {
        DeferredSampleRate().value = newRate;
        DeferredSampleRate().pending = 1;
    } else {
        settings.options.sampleRate = newRate;
        ApplySettings(&settings);
    }
    return 0;
}

// 0xe75ab
int GetSampleRate(uint32_t device, uint32_t *rate)
{
    Settings settings;
    *rate = 0;
    GetSettings(&settings);
    if (device != 0) return kStatusBadArgument;
    *rate = settings.options.sampleRate;
    return 0;
}

// 0xe75e1
int GetDeviceMaxVoices(uint32_t device, uint32_t *count)
{
    Settings settings;
    *count = 0;
    GetSettings(&settings);
    if (device != 0) return kStatusBadArgument;
    *count = settings.caps.maxVoices;
    return 0;
}

// 0xe7617
int SetVoiceCount(uint32_t device, uint32_t count)
{
    Settings settings;
    GetSettings(&settings);
    if (device != 0) return kStatusBadArgument;
    if (Initialized()) {
        DeferredVoiceCount().value = uint8_t(count);
        DeferredVoiceCount().pending = 1;
    } else {
        settings.options.voices = uint8_t(count);
        ApplySettings(&settings);
    }
    return 0;
}

// 0xe7668
int GetVoiceCount(uint32_t device, uint32_t *count)
{
    Settings settings;
    GetSettings(&settings);
    if (device != 0) return kStatusBadArgument;
    *count = settings.options.voices;
    return 0;
}

// 0xe7768
int SetMixCallback(MixCallback callback)
{
    InstallMixTap();
    CurrentMixCallback() = callback;
    return 0;
}

// ---- start and stop ----

// 0xe7748
int SetWorkBuffer(uint32_t device, void *buffer, uint32_t size)
{
    if (device != 0) return kStatusBadArgument;
    WorkBuffer() = buffer;
    WorkBufferSize() = size;
    return 0;
}

// 0xe772c
bool IsInitialized() { return Initialized(); }

// 0xe7699
int Initialize(uint32_t flags)
{
    Settings settings;
    const int status = MapError(GetSettings(&settings));
    // ORIGINAL-BUG: 0xe7699 maps the error a second time, so the game sees the public code of a public code.
    if (status < 0) return MapError(status);

    for (int i = 0; i < kDeferredSettings; ++i) {
        DeferredVoiceSettings()[i].pending = 0;
        DeferredRateSettings()[i].pending = 0;
    }
    DeferredOutputMode().pending = 0;
    Recording() = false;
    CurrentMixCallback() = nullptr;
    settings.options.codecCount = 1;
    settings.options.codecs[0] = 0x24;
    ApplyOutputMode(&settings, CurrentOutputMode());
    ApplySettings(&settings);
    // ORIGINAL-BUG: 0xe7699 drops the status of the start; IsInitialized tells whether it worked.
    StartLibrary(WorkBuffer(), int(WorkBufferSize()), flags);
    return 0;
}

// 0xe7739
int Terminate()
{
    StopLibrary();
    WorkBuffer() = nullptr;
    return 0;
}

// 0xecb06
void SetEffectTableBase(uint32_t base)
{
    for (int i = 0; i < kEffectTables; ++i) EffectTables()[i] = kEffectTableOffsets[i] + base;
}

// 0xe90b6: one block for the voices and, after them, each one's effect sends.
int AllocateVoices()
{
    const int bytes = VoiceCount() * int(sizeof(Voice) + EffectBusCount() * sizeof(float));
    Voices() = static_cast<Voice *>(HeapAllocate(bytes));
    ClearMemory(Voices(), bytes);
    float *sends = reinterpret_cast<float *>(Voices() + VoiceCount());
    for (int i = 0; i < VoiceCount(); ++i) {
        Voices()[i].sends = sends;
        for (int bus = 0; bus < EffectBusCount(); ++bus) sends[bus] = 1.0f;
        sends += EffectBusCount();
    }
    return 0;
}

// 0xe9148
int StartLibrary(void *buffer, int size, uint32_t /*flags*/)
{
    AuthorText() = 'S';
    if (Initialized()) return 0;
    ClearMemory(buffer, size);
    InitializeHeap(buffer, size);
    if (VoiceCount() == 0) {
        const int status = GetSettings(&CurrentSettings());
        if (status < 0) return status;
        ApplySettings(&CurrentSettings());
    }
    const Options &options = CurrentSettings().options;
    SetEffectTableBase(options.effectTableBase);
    CreateMixerMutex();
    Initialized() = true;

    EnterCritical();
    AllocateVoices();
    PacketBuffer() = HeapAllocate(options.packetSlots * 8);
    LeaveCritical();

    MasterVolume() = 1.0f;
    ServiceTick() = 0;
    Unidentified10feb0e() = 0;
    ServiceCallbackCount() = 0;
    Unidentified10feb0b() = 0;
    const int status = StartDriver(0);
    if (status < 0) {
        ShutDownDriver(0);
        CloseMixerMutex();
        Initialized() = false;
        return status;
    }
    OutputCount() = uint8_t(options.subwoofers + options.channels);
    SetUpSpeakers();
    BuildPanTables();
    return 0;
}

// 0xe901d: returns the share of the work buffer that was in use at the worst moment, in percent.
int StopLibrary()
{
    if (!IsInitialized()) return kErrorNotRunning;
    for (int i = 0; i < kShutdownHooks; ++i)
        if (ShutdownHooks()[i]) ShutdownHooks()[i]();
    if (StreamShutdownHook()) StreamShutdownHook()();
    if (LateShutdownHook()) LateShutdownHook()();
    FreePanTables();
    if (ShutdownPlayersHook()) ShutdownPlayersHook()(-1);
    ShutDownDriver(0);

    EnterCritical();
    HeapFree(Voices());
    HeapFree(PacketBuffer());
    LeaveCritical();
    const int percentUsed = HeapUsage();
    Initialized() = false;
    CloseMixerMutex();
    return percentUsed;
}

// ---- effect buses ----

// 0xe7779
int GetEffectBusCount(uint32_t *count)
{
    *count = uint32_t(EffectBusCount());
    return 0;
}

// 0xe7788
int SetEffectBusCount(uint32_t count)
{
    if (!Initialized()) EffectBusCount() = int(count);
    return 0;
}

// 0xe779d: the original clears the new bus before it checks for a full heap and crashes then; this reports it.
int OpenEffectBus(uint32_t device, uint32_t index, EffectBus **bus)
{
    EnterCritical();
    EffectBus *const opened = static_cast<EffectBus *>(HeapAllocate(sizeof(EffectBus)));
    LeaveCritical();
    if (!opened) return kStatusNoMemory;
    ClearMemory(opened, sizeof *opened);
    opened->magic = EffectBus::kMagic;
    opened->index = index;
    for (float &level : opened->level) level = 1.0f;
    opened->device = device;
    opened->idle = 1;
    *bus = opened;
    return 0;
}

// 0xe77f9
int EffectBus::Detach()
{
    RemoveBusEffect(this);
    effect = nullptr;
    idle = 1;
    return 0;
}

// 0xe7811
int EffectBus::SetLevel(float newLevel)
{
    if (newLevel > 1.0f) newLevel = 1.0f;
    if (newLevel < 0.0f) newLevel = 0.0f;
    for (float &portLevel : level) portLevel = newLevel;
    ApplyBusLevel(this, -1);
    return 0;
}

// 0xe7895
int EffectBus::SetPreset(const void *preset)
{
    if (!idle) Detach();
    effect = CreateBusEffect(this, static_cast<const EffectPreset *>(preset));
    idle = 0;
    return 0;
}

// 0xe785d: the magic number keeps a bus from being destroyed twice.
void EffectBus::Destroy()
{
    if (magic != kMagic) return;
    if (!idle) Detach();
    ClearMemory(this, sizeof *this);
    EnterCritical();
    HeapFree(this);
    LeaveCritical();
}

// 0xe78bc
int EffectBus::Close()
{
    Destroy();
    return 0;
}

} // namespace isnd
