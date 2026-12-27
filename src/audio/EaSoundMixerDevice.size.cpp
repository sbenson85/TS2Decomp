// EA iSND mixer: the DirectSound output device and the thread that keeps it fed. The mixer writes half a second of
// 16-bit samples ahead into one looping secondary buffer.
#include "audio/EaSoundMixerImports.h"
#include "audio/EaSoundMixerInternal.h"

#include <algorithm>
#include <cstdlib>

#define NOMINMAX
#include <windows.h>

#include <mmreg.h>

#include <dsound.h>

#include <ks.h>
#include <ksmedia.h>

#pragma comment(lib, "dsound.lib")

namespace isnd {

namespace {

constexpr int kBufferMs = 500;

template <class Interface> void ReleaseAndClear(Interface *&object)
{
    if (!object) return;
    object->Release();
    object = nullptr;
}

int DeviceError(HRESULT result)
{
    switch (result) {
    case DSERR_ALLOCATED: return kErrorDeviceInUse;
    case DSERR_NODRIVER: return kErrorNoDriver;
    default: return kErrorGeneric;
    }
}

void TakeCooperativeLevel()
{
    SoundDevice()->SetCooperativeLevel(static_cast<HWND>(CooperativeWindow()), DSSCL_PRIORITY);
}

HRESULT CreatePrimaryBuffer()
{
    DSBUFFERDESC description;
    ClearMemory(&description, sizeof description);
    description.dwSize = sizeof description;
    description.dwFlags = DSBCAPS_PRIMARYBUFFER;
    return SoundDevice()->CreateSoundBuffer(&description, &PrimaryBuffer(), nullptr);
}

void __cdecl StopAtExit() { Terminate(); }

void ReleaseBuffersAndDevice()
{
    ReleaseAndClear(SecondaryBuffer());
    ReleaseAndClear(PrimaryBuffer());
    ReleaseAndClear(SoundDevice());
}

} // namespace

// ---- the mixer thread ----

// 0xea16a
void StartMixerThread()
{
    MixerThreadRunning() = true;
    MixerThreadWanted() = true;
    using CreateThreadFn =
        HANDLE(WINAPI *)(LPSECURITY_ATTRIBUTES, SIZE_T, LPTHREAD_START_ROUTINE, LPVOID, DWORD, LPDWORD);
    const HANDLE thread =
        ImportSlot<CreateThreadFn, &ts2_rva_d9a2e8>()(nullptr, 0, &MixerThreadMain, nullptr, 0, &MixerThreadId());
    MixerThread() = thread;
    ImportSlot<BOOL(WINAPI *)(HANDLE, int), &ts2_rva_d9a198>()(thread, THREAD_PRIORITY_TIME_CRITICAL);
}

// 0xe9780: the thread clears its running flag as the last thing it does.
void StopMixerThread()
{
    MixerThreadWanted() = false;
    while (*const_cast<volatile bool *>(&MixerThreadRunning()))
        ImportSlot<void(WINAPI *)(DWORD), &ts2_rva_d9a144>()(0);
}

// ---- the device ----

// 0xe9993: the window DirectSound ties the device to.
void *CooperativeWindow()
{
    const HWND window = ImportSlot<HWND(WINAPI *)(), &ts2_rva_d9a4ac>()(); // GetForegroundWindow
    return window ? window : ImportSlot<HWND(WINAPI *)(), &ts2_rva_d9a5d0>()();
}

// 0xe979b: gives the primary buffer the format and makes the looping buffer the mixer writes to.
int CreateOutputBuffer(int channels, int rate)
{
    const uint16_t blockAlign = uint16_t(channels * int(sizeof(int16_t)));
    BytesPerFrame() = uint8_t(blockAlign);

    WAVEFORMATEXTENSIBLE format{};
    format.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
    format.Format.nChannels = uint16_t(channels);
    format.Format.nSamplesPerSec = DWORD(rate);
    format.Format.nAvgBytesPerSec = DWORD(blockAlign * rate);
    format.Format.nBlockAlign = blockAlign;
    format.Format.wBitsPerSample = 16;
    format.Format.cbSize = sizeof(WAVEFORMATEXTENSIBLE) - sizeof(WAVEFORMATEX);
    format.Samples.wValidBitsPerSample = 16;
    format.SubFormat = KSDATAFORMAT_SUBTYPE_PCM;
    if (uint16_t(channels) == 6) {
        format.dwChannelMask = KSAUDIO_SPEAKER_5POINT1;
    } else if (uint16_t(channels) == 4) {
        format.dwChannelMask = KSAUDIO_SPEAKER_QUAD;
    } else if (uint16_t(channels) <= 2) {
        format.Format.wFormatTag = WAVE_FORMAT_PCM;
        format.Format.cbSize = 0;
    }
    const HRESULT formatResult = PrimaryBuffer()->SetFormat(&format.Format);
    if (formatResult < 0) return formatResult;
    ReleaseAndClear(SecondaryBuffer());

    DSBUFFERDESC description;
    ClearMemory(&description, sizeof description);
    description.dwSize = sizeof description;
    description.dwFlags = DSBCAPS_GETCURRENTPOSITION2 | DSBCAPS_GLOBALFOCUS;
    description.lpwfxFormat = &format.Format;
    for (int i = 0; i < kOutputCounters; ++i) OutputCounters()[i] = 0;
    const int frames = int(uint32_t(rate * kBufferMs) / 1000) & ~15;
    BufferFrames() = frames;
    HalfBufferFrames() = frames / 2;
    BufferBytes() = blockAlign * frames;
    description.dwBufferBytes = DWORD(BufferBytes());
    return SoundDevice()->CreateSoundBuffer(&description, &SecondaryBuffer(), nullptr);
}

// 0xe98cb
int ReleaseSoundDevice(int /*device*/, bool shutDownMixer)
{
    ReleaseBuffersAndDevice();
    if (shutDownMixer) ShutDownMixer();
    return 0;
}

// 0xe991c
int CloseSoundDevice(int device)
{
    StopMixerThread();
    ReleaseSoundDevice(device, true);
    return 0;
}

// 0xe9acb: tries each speaker layout on the default device and leaves it closed again.
int ProbeSoundDevice(uint8_t *maxChannels, uint8_t *modes)
{
    struct Layout {
        int outputs;
        uint8_t maxChannels;
    };
    static constexpr Layout kLayouts[] = {{1, 1}, {2, 2}, {4, 4}, {6, 5}}; // in the order of OutputMode

    PrimaryBuffer() = nullptr;
    SecondaryBuffer() = nullptr;
    int status;
    const HRESULT created = ::DirectSoundCreate(nullptr, &SoundDevice(), nullptr);
    if (created != DS_OK) {
        status = DeviceError(created);
        SoundDevice() = nullptr;
    } else {
        TakeCooperativeLevel();
        DSCAPS caps;
        caps.dwSize = sizeof caps;
        if (SoundDevice()->GetCaps(&caps) != DS_OK) {
            status = kErrorGeneric;
        } else {
            status = CreatePrimaryBuffer();
            if (status >= 0) {
                uint32_t rate = caps.dwMaxSecondarySampleRate;
                rate = rate == 0 ? 11025 : std::min(rate, 44100u);
                *maxChannels = 0;
                for (int i = 0; i < int(std::size(kLayouts)); ++i) {
                    if (CreateOutputBuffer(kLayouts[i].outputs, int(rate)) < 0) continue;
                    if (modes) modes[i] = 1;
                    *maxChannels = kLayouts[i].maxChannels;
                }
            }
        }
    }
    ReleaseBuffersAndDevice();
    return status;
}

namespace {

// Everything between setting up the mixer and the first sound; the caller releases what a failure leaves behind.
int OpenAndPlay()
{
    PrimaryBuffer() = nullptr;
    SecondaryBuffer() = nullptr;
    const HRESULT created = ::DirectSoundCreate(nullptr, &SoundDevice(), nullptr);
    if (created != DS_OK) {
        SoundDevice() = nullptr;
        return DeviceError(created);
    }
    TakeCooperativeLevel();
    if (CreatePrimaryBuffer() < 0) return kErrorGeneric;
    const Options &options = CurrentSettings().options;
    if (CreateOutputBuffer(options.subwoofers + options.channels, options.sampleRate) < 0) return kErrorGeneric;

    void *memory;
    DWORD bytes;
    if (SecondaryBuffer()->Lock(0, DWORD(BufferBytes()), &memory, &bytes, nullptr, nullptr, 0) >= 0) {
        ClearMemory(memory, BufferBytes());
        SecondaryBuffer()->Unlock(memory, DWORD(BufferBytes()), nullptr, 0);
    }
    return SecondaryBuffer()->Play(0, 0, DSBPLAY_LOOPING) < 0 ? kErrorGeneric : 0;
}

} // namespace

// 0xe9c68: startMixer is false when the service loop reopens a device that stopped moving.
int OpenSoundDevice(int device, bool startMixer)
{
    Latency() = 30.0f;
    ServiceStartTime() = 0;
    ServiceEndTime() = 0;
    ServiceMargin() = 15.0f;
    WriteFrame() = 0;
    LongestServiceGap() = 15;
    ServiceGapCountdown() = 1000;
    if (startMixer) {
        const Options &options = CurrentSettings().options;
        MixerSetup setup;
        setup.sampleRate = options.sampleRate;
        setup.voiceFinished = &VoiceFinished;
        setup.channels = options.voices;
        setup.outputs = uint8_t(options.subwoofers + options.channels);
        setup.interleaved = setup.outputs > 1;
        InitializeMixer(&setup);
    }
    const int status = OpenAndPlay();
    if (status < 0) {
        ReleaseSoundDevice(device, true);
        return status;
    }
    return 0;
}

// ---- the driver: the device, the thread and the voice players ----

// 0xea1d5, which goes on at 0xea19d: opens the device and starts the thread.
int StartDriver(int device)
{
    EnterCritical();
    const int bytes = VoiceCount() * int(sizeof(VoicePlayer));
    VoicePlayers() = static_cast<VoicePlayer *>(HeapAllocate(bytes));
    ClearMemory(VoicePlayers(), bytes);
    LeaveCritical();

    // ORIGINAL-BUG: 0xea1d5 adds the preset to the latency, which 0xe9c68 then sets back to 30 ms.
    switch (CurrentSettings().options.latencyPreset) {
    case kLatencyShort: Latency() -= 10.0f; break;
    case kLatencyLong: Latency() += 20.0f; break;
    case kLatencyLongest: Latency() += 50.0f; break;
    default: break;
    }
    if (!ExitHandlerRegistered()) {
        std::atexit(&StopAtExit);
        ExitHandlerRegistered() = true;
    }
    const int status = OpenSoundDevice(device, true);
    if (status >= 0) StartMixerThread();
    return status;
}

// 0xe9aa8
int ShutDownDriver(int device)
{
    CloseSoundDevice(device);
    EnterCritical();
    HeapFree(VoicePlayers());
    LeaveCritical();
    return 0;
}

} // namespace isnd
