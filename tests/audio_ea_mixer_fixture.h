#pragma once
// The fixture of the differential tests for EA's iSND mixer (src/audio/EaSoundMixer*.cpp): tests/audio_ea_mixer_l0.cpp,
// audio_ea_mixer_dsp.cpp, audio_ea_mixer_decoders.cpp and audio_ea_mixer_play.cpp.
//
// The library's state is a handful of globals of the image and the work buffer its own heap lives in, so every
// comparison is the same (Check): run the original, keep all of that memory, the result and the log of the fakes, put
// the memory back, run ours, and compare everything bit for bit. The original's state is what the next step goes on
// with. Both sides work on the same addresses, so pointers compare as they are; one of our functions that the library
// stores counts as the original's (Canonical).
//
// The memory outside our reach is faked: DirectSound's device and buffers, the Win32 calls (through the import table),
// atexit, and the lock functions the library calls through its own pointers.
#include "code_patch.h"
#include "difftest.h"
#include "fuzz_helpers.h"
#include "test_helpers.h"

#include "audio/EaSoundMixerDecoders.h"

#include <windows.h>

#include <mmreg.h>

#include <dsound.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <optional>
#include <random>
#include <span>
#include <type_traits>
#include <vector>

namespace ea_mixer_test {

using namespace isnd;
using difftest::Context;

constexpr int kHeapBytes = 0x60000;
constexpr int kSampleBytes = 0x18000;
constexpr int kPresetBytes = 0x3000;
constexpr int kFloats = 0x900;
constexpr int kPlayers = 4, kPlayerPackets = 4;

// Everything outside the image that the library touches.
struct Arena {
    alignas(16) uint8_t nodes[8][0x1840]; // nodes and filters for the direct tests
    alignas(64) float floats[6][kFloats]; // sample buffers
    uint32_t out[16];
    EffectBus *buses[2];
    Settings settings;
    int8_t curves[4][256]; // 0..127
    EnvelopePoint envelope[16];
    uint8_t samples[kSampleBytes];
    alignas(4) uint8_t preset[kPresetBytes];
    alignas(4) uint8_t players[kPlayers][sizeof(PacketPlayer) + kPlayerPackets * sizeof(PacketPlayer::Slot)];
    PacketFormat packetFormat;
    PacketSound packetSound;
    PacketControls packetControls;
    Packet packet;
    SampleFormat sampleFormat;
    StartParams startParams;
    VoiceChannels channels;
    TimedCallback timed[3];
    const uint8_t *samplePointers[kMaxChannels];
    const uint8_t *loopSamples[kMaxChannels];
    const uint8_t *streamHeaders[kMaxChannels];
    alignas(64) uint8_t before[0x100]; // stays 0: the voice before the first (see the narrowing for 0xeb551)
    alignas(64) uint8_t heap[kHeapBytes]; // last: a session keeps and compares only as much as its test uses
};
inline Arena gArena;
inline size_t gArenaBytes = sizeof gArena;

struct Region {
    uint8_t *at;
    size_t size;
};
inline std::vector<Region> Regions()
{
    return {{GameAddress<uint8_t>(0x10fe580), 0x10fff08 - 0x10fe580},
            {GameAddress<uint8_t>(0x1083280), 0x1083a90 - 0x1083280},
            {reinterpret_cast<uint8_t *>(&gArena), gArenaBytes}};
}

struct Memory {
    std::vector<uint8_t> bytes;
    void Save()
    {
        bytes.clear();
        for (const Region &region : Regions()) bytes.insert(bytes.end(), region.at, region.at + region.size);
    }
    void Load() const
    {
        const uint8_t *from = bytes.data();
        for (const Region &region : Regions()) {
            std::memcpy(region.at, from, region.size);
            from += region.size;
        }
    }
};

// Our functions the library stores a pointer to, as the original's address.
uint32_t Canonical(uint32_t word);

// Whether the words differ only in what a function pointer left there, original or ours, before a smaller field was
// written over its low bytes: the padding of a node in memory that another node used before.
bool IsStalePointer(uint32_t original, uint32_t ours);

// ---- the log of the fakes, and their answers: the same random stream on each side ----

inline std::vector<uint32_t> gLog;
inline std::mt19937 gAnswers;
inline uint32_t gFailRate; // DirectSound calls fail one time in so many; 0 for never
inline uint32_t gRunningPolls; // how often the mixer thread's running flag is still set
inline bool gWindows95;
inline bool gPositionFails, gPositionWorks; // whatever the rate says
inline bool gLocksFail;
inline bool gNoFormats; // the device takes no output format
inline void (*gAtexitHandler)();
inline uint32_t gPlayPosition; // bytes; the device plays on by itself at each look
inline uint32_t gPlayStep;
inline uint32_t gBufferStatus = DSBSTATUS_PLAYING | DSBSTATUS_LOOPING;
inline uint32_t gMilliseconds; // the clock, which each look moves on by up to gClockStep
inline uint32_t gClockStep = 4;
inline int gThreadRounds; // Sleeps until the mixer thread is told to end; 0 for never

template <class... Words> void Log(Words... words) { (gLog.push_back(uint32_t(words)), ...); }
template <class T> uint32_t Address(T *pointer) { return reinterpret_cast<uint32_t>(pointer); }

inline HRESULT Answer()
{
    if (gFailRate && gAnswers() % gFailRate == 0) {
        constexpr HRESULT kFailures[] = {DSERR_ALLOCATED, DSERR_NODRIVER, DSERR_GENERIC, 1};
        return kFailures[gAnswers() % 4];
    }
    return DS_OK;
}

alignas(16) inline uint8_t gDeviceMemory[0x60000];

struct FakeBuffer final : IDirectSoundBuffer {
    HRESULT __stdcall QueryInterface(REFIID, void **) override { return Unexpected(1); }
    ULONG __stdcall AddRef() override { return ULONG(Unexpected(2)); }
    ULONG __stdcall Release() override { return Log(0xb0, Address(this)), 0; }
    HRESULT __stdcall GetCaps(DSBCAPS *) override { return Unexpected(3); }
    HRESULT __stdcall GetCurrentPosition(DWORD *play, DWORD *write) override
    {
        Log(0xb5, play != nullptr, write != nullptr);
        const HRESULT result = gPositionFails ? DSERR_BUFFERLOST : gPositionWorks ? DS_OK : Answer();
        if (result < 0) return result;
        if (play) *play = gPlayPosition;
        if (write) *write = gPlayPosition;
        gPlayPosition = BufferBytes() ? (gPlayPosition + gPlayStep) % uint32_t(BufferBytes()) : 0;
        return result;
    }
    HRESULT __stdcall GetFormat(WAVEFORMATEX *, DWORD, DWORD *) override { return Unexpected(5); }
    HRESULT __stdcall GetVolume(LONG *) override { return Unexpected(6); }
    HRESULT __stdcall GetPan(LONG *) override { return Unexpected(7); }
    HRESULT __stdcall GetFrequency(DWORD *) override { return Unexpected(8); }
    HRESULT __stdcall GetStatus(DWORD *status) override { return Log(0xb6), *status = gBufferStatus, DS_OK; }
    HRESULT __stdcall Initialize(IDirectSound *, const DSBUFFERDESC *) override { return Unexpected(10); }
    HRESULT __stdcall Lock(DWORD offset, DWORD bytes, void **first, DWORD *firstBytes, void **second,
                           DWORD *secondBytes, DWORD flags) override
    {
        Log(0xb1, offset, bytes, second != nullptr, secondBytes != nullptr, flags);
        const HRESULT result = gLocksFail ? DSERR_BUFFERLOST : Answer();
        if (result < 0) return result;
        std::memset(gDeviceMemory, 0xcd, sizeof gDeviceMemory);
        *first = gDeviceMemory;
        *firstBytes = bytes;
        return result;
    }
    HRESULT __stdcall Play(DWORD a, DWORD b, DWORD flags) override { return Log(0xb2, a, b, flags), Answer(); }
    HRESULT __stdcall SetCurrentPosition(DWORD) override { return Unexpected(11); }
    HRESULT __stdcall SetFormat(const WAVEFORMATEX *format) override
    {
        Log(0xb3, Address(this), format->wFormatTag, format->nChannels, format->nSamplesPerSec, format->nAvgBytesPerSec,
            format->nBlockAlign, format->wBitsPerSample, format->cbSize);
        if (format->wFormatTag == WAVE_FORMAT_EXTENSIBLE) {
            const auto *extended = reinterpret_cast<const WAVEFORMATEXTENSIBLE *>(format);
            uint32_t guid[4];
            std::memcpy(guid, &extended->SubFormat, sizeof guid);
            Log(extended->Samples.wValidBitsPerSample, guid[0], guid[1], guid[2], guid[3]);
            if (format->nChannels == 4 || format->nChannels == 6) Log(extended->dwChannelMask);
        }
        return Answer();
    }
    HRESULT __stdcall SetVolume(LONG) override { return Unexpected(12); }
    HRESULT __stdcall SetPan(LONG) override { return Unexpected(13); }
    HRESULT __stdcall SetFrequency(DWORD) override { return Unexpected(14); }
    HRESULT __stdcall Stop() override { return Unexpected(15); }
    HRESULT __stdcall Unlock(void *first, DWORD firstBytes, void *second, DWORD secondBytes) override
    {
        uint32_t cleared = 0;
        while (cleared < sizeof gDeviceMemory && gDeviceMemory[cleared] == 0) ++cleared;
        Log(0xb4, Address(first), firstBytes, Address(second), secondBytes, cleared);
        uint32_t hash = 2166136261u; // of the samples
        for (uint32_t i = 0; i < std::min<uint32_t>(firstBytes, sizeof gDeviceMemory); ++i)
            hash = (hash ^ gDeviceMemory[i]) * 16777619u;
        Log(hash);
        return DS_OK;
    }
    HRESULT __stdcall Restore() override { return Log(0xb7), DS_OK; }

private:
    static HRESULT Unexpected(int slot) { return Log(0xbad0000 + slot), E_NOTIMPL; }
};
inline FakeBuffer gPrimary, gSecondary;

struct FakeDevice final : IDirectSound {
    HRESULT __stdcall QueryInterface(REFIID, void **) override { return Unexpected(1); }
    ULONG __stdcall AddRef() override { return ULONG(Unexpected(2)); }
    ULONG __stdcall Release() override { return Log(0xd0), 0; }
    HRESULT __stdcall CreateSoundBuffer(const DSBUFFERDESC *description, IDirectSoundBuffer **buffer,
                                        IUnknown *outer) override
    {
        uint32_t words[sizeof(DSBUFFERDESC) / 4];
        std::memcpy(words, description, sizeof words);
        words[4] = words[4] != 0; // the format, in the caller's frame
        for (const uint32_t word : words) Log(word);
        Log(0xd1, Address(buffer), Address(outer));
        const HRESULT result = Answer();
        if (gNoFormats && !(description->dwFlags & DSBCAPS_PRIMARYBUFFER)) return DSERR_BADFORMAT;
        if (result >= 0) *buffer = description->dwFlags & DSBCAPS_PRIMARYBUFFER ? &gPrimary : &gSecondary;
        return result;
    }
    HRESULT __stdcall GetCaps(DSCAPS *caps) override
    {
        Log(0xd2, caps->dwSize);
        const HRESULT result = Answer();
        if (result != DS_OK) return result;
        std::memset(&caps->dwFlags, 0xa5, sizeof *caps - 4);
        constexpr DWORD kRates[] = {0, 100, 11025, 22050, 44100, 48000, 200000, 0x80000000};
        caps->dwMaxSecondarySampleRate = kRates[gAnswers() % 8];
        return DS_OK;
    }
    HRESULT __stdcall DuplicateSoundBuffer(IDirectSoundBuffer *, IDirectSoundBuffer **) override
    {
        return Unexpected(3);
    }
    HRESULT __stdcall SetCooperativeLevel(HWND window, DWORD level) override
    {
        return Log(0xd3, Address(window), level), Answer();
    }
    HRESULT __stdcall Compact() override { return Unexpected(4); }
    HRESULT __stdcall GetSpeakerConfig(DWORD *) override { return Unexpected(5); }
    HRESULT __stdcall SetSpeakerConfig(DWORD) override { return Unexpected(6); }
    HRESULT __stdcall Initialize(const GUID *) override { return Unexpected(7); }

private:
    static HRESULT Unexpected(int slot) { return Log(0xbad1000 + slot), E_NOTIMPL; }
};
inline FakeDevice gDevice;

inline HRESULT __stdcall FakeDirectSoundCreate(const GUID *guid, IDirectSound **device, IUnknown *outer)
{
    Log(0xc0, Address(guid), Address(device), Address(outer));
    const HRESULT result = Answer();
    if (result >= 0) *device = &gDevice;
    return result;
}

inline HANDLE __stdcall FakeCreateMutex(SECURITY_ATTRIBUTES *security, BOOL owned, const char *name)
{
    Log(0xc1, Address(security), owned, Address(name));
    return HANDLE(0x4a000000 + gAnswers() % 0x1000 * 4);
}
inline BOOL __stdcall FakeReleaseMutex(HANDLE handle) { return Log(0xcb, Address(handle)), TRUE; }
inline BOOL __stdcall FakeCloseHandle(HANDLE handle) { return Log(0xc2, Address(handle)), TRUE; }
inline DWORD __stdcall FakeWait(HANDLE handle, DWORD ms) { return Log(0xc3, Address(handle), ms), 0; }
inline BOOL __stdcall FakeGetVersion(OSVERSIONINFOA *version)
{
    Log(0xc4, version->dwOSVersionInfoSize);
    std::memset(&version->dwMajorVersion, 0, sizeof *version - 4);
    version->dwMajorVersion = 4;
    version->dwMinorVersion = gWindows95 ? 0 : gAnswers() % 3;
    version->dwPlatformId = gWindows95 ? 1 : version->dwMinorVersion == 0 ? 2 : gAnswers() % 3;
    return TRUE;
}
inline HANDLE __stdcall FakeCreateThread(SECURITY_ATTRIBUTES *security, SIZE_T stack, LPTHREAD_START_ROUTINE start,
                                  void *parameter, DWORD flags, DWORD *id)
{
    Log(0xc5, Address(security), stack, Canonical(Address(start)), Address(parameter), flags, Address(id));
    *id = 0x7101;
    return HANDLE(0x4b000000 + gAnswers() % 0x1000 * 4);
}
inline BOOL __stdcall FakeSetThreadPriority(HANDLE thread, int priority)
{
    return Log(0xc6, Address(thread), priority, MixerThreadRunning(), MixerThreadWanted()), TRUE;
}
inline void __stdcall FakeSleep(DWORD ms)
{
    Log(0xc7, ms, MixerThreadWanted());
    if (gThreadRounds > 0 && --gThreadRounds == 0) MixerThreadWanted() = false;
    if (gLog.size() > 100000 || gAnswers() % (gRunningPolls + 1) == 0) MixerThreadRunning() = false;
}
inline HWND __stdcall FakeGetForegroundWindow() { return Log(0xc8), gAnswers() % 2 ? HWND(0x5c0004) : nullptr; }
inline HWND __stdcall FakeGetDesktopWindow() { return Log(0xc9), HWND(0x5c0008); }
inline DWORD __stdcall FakeMilliseconds() { return Log(0xcc), gMilliseconds += gAnswers() % (gClockStep + 1); }
inline UINT __stdcall FakeBeginPeriod(UINT ms) { return Log(0xcd, ms), 0; }
inline UINT __stdcall FakeEndPeriod(UINT ms) { return Log(0xce, ms, MixerThreadRunning()), 0; }
inline size_t __cdecl FakeWrite(const void *from, size_t size, size_t count, FILE *file)
{
    uint32_t sum = 0;
    for (size_t i = 0; i < size * count; ++i) sum = sum * 31 + static_cast<const uint8_t *>(from)[i];
    Log(0xcf, Address(from), size, count, Address(file), sum);
    return count;
}
inline int __cdecl FakeAtexit(void (*handler)())
{
    uint32_t latency; // opening the device sets it again
    std::memcpy(&latency, &Latency(), sizeof latency);
    Log(0xca, ExitHandlerRegistered(), latency);
    gAtexitHandler = handler;
    return 0;
}

// With some of what the lock guards, so that a change outside of it shows.
inline void LogLock(int code)
{
    const int heapBlocks = MixerHeap() ? -MixerHeap()->last : 0;
    Log(code, LockDepth(), heapBlocks, Initialized(), int(MasterVolume() * 1000.0f), CurrentMixer().channels);
}
inline void __cdecl LogEnter() { LogLock(0xe0); }
inline void __cdecl LogLeave() { LogLock(0xe1); }
template <int N> void __cdecl LogHook() { Log(0xe2, N); }
inline void __cdecl LogPlayers(int player) { Log(0xe3, player); }
inline void __cdecl LogTimed(void *context) { Log(0xe4, Address(context)); }
inline void __cdecl UnlinkTimed(void *context)
{
    Log(0xe5, Address(context));
    TimedCallback *const entry = static_cast<TimedCallback *>(context);
    TimedCallbacks() = entry->next;
    entry->next = nullptr;
}
inline void __cdecl LogMix(uint32_t channels, int frames, uint32_t rate, const int16_t *samples)
{
    uint32_t sum = 0;
    for (uint32_t i = 0; i < channels * uint32_t(frames); ++i) sum = sum * 31 + uint16_t(samples[i]);
    Log(0xea, channels, frames, rate, Address(samples), sum);
}
inline void __cdecl LogReleased(const uint8_t *samples, void *context) { Log(0xe6, Address(samples), Address(context)); }
inline void __cdecl LogFrames(int player, int frames, void *context) { Log(0xeb, player, frames, Address(context)); }
inline void __cdecl LogStop(VoiceChannels *channels) { Log(0xe7, Address(channels)); }
inline int __cdecl LogPosition(const MixNode *) { return Log(0xe9), 0; }
inline void __cdecl LogDecoder(MixNode *node, DecoderParams *params)
{
    params->getPosition = &LogPosition;
    uint32_t words[sizeof *params / 4];
    std::memcpy(words, params, sizeof words);
    Log(0xe8, node->order, node->port, Address(node->destroy));
    for (const uint32_t word : words) Log(word);
}

// The source of the node under test: gives what it was asked for, or at times fewer samples, none, or its end.
struct SourceOptions {
    uint32_t stopRate = 12;  // it stops one time in so many; 0 for never
    uint32_t shortRate = 0;  // the same for fewer samples than asked for
};
inline SourceOptions gSource;
inline int __cdecl FakeSource(MixNode *node, int frames, float *scratch, float *out, int port)
{
    Log(0xf0, Address(node), frames, Address(scratch), Address(out), port);
    const uint32_t noise = gAnswers();
    const auto stops = [](uint32_t rate) { return rate && gAnswers() % rate == 0; };
    int made = frames;
    if (stops(gSource.stopRate))
        made = -int(noise % 2);
    else if (frames > 0 && stops(gSource.shortRate))
        made = 1 + int(noise % uint32_t(frames));
    std::minstd_rand quick(noise | 1);
    for (int i = -2; i < frames; ++i) { // the XA decoder writes in front, too
        out[i] = float(int(quick() % 60001) - 30000);
        if (i >= 0) scratch[i] = float(i);
    }
    return made;
}

struct ImportPatch {
    void **slot;
    void *saved;
    template <class Fn> ImportPatch(uint32_t rva, Fn *fake) : slot(GameAddress<void *>(rva)), saved(*slot)
    {
        *slot = reinterpret_cast<void *>(fake);
    }
    ~ImportPatch() { *slot = saved; }
    ImportPatch(const ImportPatch &) = delete;
    ImportPatch &operator=(const ImportPatch &) = delete;
};

// ---- the comparison ----

struct FunctionPair {
    void *ours;
    uint32_t original;
};
inline std::span<const FunctionPair> StoredFunctions()
{
    static const FunctionPair kPairs[] = {
        {reinterpret_cast<void *>(&SetTempo), 0xec94a},
        {reinterpret_cast<void *>(&SetLowpass), 0xec977},
        {reinterpret_cast<void *>(&SetHighpass), 0xec9c5},
        {reinterpret_cast<void *>(&SetSendLevel), 0xec8f8},
        {reinterpret_cast<void *>(&GetPosition), 0xec9f2},
        {reinterpret_cast<void *>(&StopChannels), 0xecad4},
        {reinterpret_cast<void *>(&VoiceFinished), 0xeb551},
        {reinterpret_cast<void *>(&HeapAllocate), 0xebea7},
        {reinterpret_cast<void *>(&isnd::HeapFree), 0xebeac},
        {reinterpret_cast<void *>(&CopyBytes), 0xe975d},
        {reinterpret_cast<void *>(&MixAdd), 0xed750},
        {reinterpret_cast<void *>(&MixAddSse), 0xed7d0},
        {reinterpret_cast<void *>(&ConvertSigned16), 0xed870},
        {reinterpret_cast<void *>(&ResampleLinear), 0xefad0},
        {reinterpret_cast<void *>(&ResampleLinearSse), 0xefba0},
        {reinterpret_cast<void *>(&ResampleCubic), 0xef761},
        {reinterpret_cast<void *>(&ResampleCubicSse), 0xef830},
        {reinterpret_cast<void *>(&RunEffects), 0xea442},
        {reinterpret_cast<void *>(&SendToMixTap), 0xeaebb},
        {reinterpret_cast<void *>(&MixerThreadMain), 0xea0dd},
        {reinterpret_cast<void *>(&ProcessBusInput), 0xecc50},
        {reinterpret_cast<void *>(&ProcessSplit), 0xece0b},
        {reinterpret_cast<void *>(&ProcessSum), 0xecef1},
        {reinterpret_cast<void *>(&ProcessGain), 0xed18a},
        {reinterpret_cast<void *>(&ProcessAllpass), 0xed059},
        {reinterpret_cast<void *>(&ProcessResonator), 0xed2b9},
        {reinterpret_cast<void *>(&ProcessFir), 0xed3dd},
        {reinterpret_cast<void *>(&ProcessFirLowpass), 0xed4cb},
        {reinterpret_cast<void *>(&ProcessOnePole), 0xed56d},
        {reinterpret_cast<void *>(&ProcessOutput), 0xedeb7},
        {reinterpret_cast<void *>(&ProcessResampler), 0xee445},
        {reinterpret_cast<void *>(&ProcessStream), 0xedd31},
        {reinterpret_cast<void *>(&FreeAllpass), 0xed0d2},
        {reinterpret_cast<void *>(&FreeNodeBlock), 0xecea9},
        {reinterpret_cast<void *>(&FreeStream), 0xede0b},
        {reinterpret_cast<void *>(&InitializePcmOnce), 0xef708},
        {reinterpret_cast<void *>(&InitializePcmLoop), 0xef64b},
        {reinterpret_cast<void *>(&InitializePcmPackets), 0xef599},
        {reinterpret_cast<void *>(&InitializeXaOnce), 0xef476},
        {reinterpret_cast<void *>(&InitializeXaLoop), 0xef384},
        {reinterpret_cast<void *>(&InitializeXaPackets), 0xef182},
        {reinterpret_cast<void *>(&InitializeMicroTalkOnce), 0xeefd5},
        {reinterpret_cast<void *>(&InitializeMicroTalkLoop), 0xeecdc},
        {reinterpret_cast<void *>(&InitializeMicroTalkPackets), 0xeef04},
        {reinterpret_cast<void *>(&ProcessPcmOnce), 0xef67c},
        {reinterpret_cast<void *>(&ProcessPcmLoop), 0xef5e0},
        {reinterpret_cast<void *>(&ProcessPcmPackets), 0xef4d6},
        {reinterpret_cast<void *>(&ProcessXaOnce), 0xef417},
        {reinterpret_cast<void *>(&ProcessXaLoop), 0xef1ef},
        {reinterpret_cast<void *>(&ProcessXaPackets), 0xef078},
        {reinterpret_cast<void *>(&ProcessMicroTalkOnce), 0xeef72},
        {reinterpret_cast<void *>(&ProcessMicroTalkLoop), 0xeec47},
        {reinterpret_cast<void *>(&ProcessMicroTalkPackets), 0xeed74},
        {reinterpret_cast<void *>(&PositionOf<PcmOnceNode>), 0xeec3f},
        {reinterpret_cast<void *>(&PositionOf<PcmLoopNode>), 0xeec3f},
        {reinterpret_cast<void *>(&PositionOf<XaLoopNode>), 0xeec3f},
        {reinterpret_cast<void *>(&PositionOf<MicroTalkOnceNode>), 0xeec3f},
        {reinterpret_cast<void *>(&PositionOf<MicroTalkLoopNode>), 0xeec3f},
        {reinterpret_cast<void *>(&PositionOf<XaOnceNode>), 0xef46e},
        {reinterpret_cast<void *>(&FreeDecoder<XaOnceNode>), 0xeecc9},
        {reinterpret_cast<void *>(&FreeDecoder<XaLoopNode>), 0xeecc9},
        {reinterpret_cast<void *>(&FreeDecoder<XaPacketsNode>), 0xeecc9},
        {reinterpret_cast<void *>(&FreeDecoder<MicroTalkLoopNode>), 0xeecc9},
        {reinterpret_cast<void *>(&FreeDecoder<MicroTalkOnceNode>), 0xeefc2},
        {reinterpret_cast<void *>(&FreeDecoder<MicroTalkPacketsNode>), 0xeeef1},
        {reinterpret_cast<void *>(&DecodeXaBlocks), 0xf0fd0},
        {reinterpret_cast<void *>(&DecodeXaBlocksSse), 0xf0edb},
    };
    return kPairs;
}
inline uint32_t Canonical(uint32_t word)
{
    for (const FunctionPair &pair : StoredFunctions())
        if (word == Address(pair.ours)) return Address(GameAddress<void>(pair.original));
    return word;
}
inline bool IsStalePointer(uint32_t original, uint32_t ours)
{
    for (const uint32_t stale : {0xffff0000u, 0xffffff00u})
        for (const FunctionPair &pair : StoredFunctions())
            if ((original & ~stale) == (ours & ~stale) && (ours & stale) == (Address(pair.ours) & stale) &&
                (original & stale) == (Address(GameAddress<void>(pair.original)) & stale))
                return true;
    return false;
}

inline bool IsUnwrittenVoiceField(const uint8_t *address)
{
    const auto *players = reinterpret_cast<const uint8_t *>(VoicePlayers());
    const ptrdiff_t offset = address - players;
    if (!players || offset < 0 || offset >= VoiceCount() * ptrdiff_t(sizeof(VoicePlayer))) return false;
    constexpr size_t kField = offsetof(VoicePlayer, channels) + offsetof(VoiceChannels, unidentified10);
    const size_t field = size_t(offset) % sizeof(VoicePlayer);
    return field >= kField && field < kField + sizeof(VoiceChannels::unidentified10);
}

class Session {
public:
    explicit Session(Context &context, int heapBytes = 0) : ctx(context)
    {
        gArenaBytes = offsetof(Arena, heap) + heapBytes;
        pristine_.Save();
    }
    ~Session() { pristine_.Load(); }

    // Back to the image as loaded, with new random contents of the arena; false once a comparison failed.
    bool Reset(uint32_t newSeed)
    {
        if (!ctx.failures.empty()) return false;
        seed = newSeed;
        rng.seed(newSeed * 7919 + 13);
        pristine_.Load();
        uint8_t *const bytes = reinterpret_cast<uint8_t *>(&gArena);
        for (size_t i = 0; i + 4 <= gArenaBytes; i += 4) {
            const uint32_t word = rng();
            std::memcpy(bytes + i, &word, 4);
        }
        std::memset(gArena.before, 0, sizeof gArena.before);
        for (auto &curve : gArena.curves)
            for (int8_t &value : curve) value = int8_t(rng() % 128);
        for (EnvelopePoint &point : gArena.envelope) point = {Draw(5) == 0 ? -1 : int(1 + Draw(4)), int(Draw(128))};
        for (EffectBus *&bus : gArena.buses) bus = nullptr;
        EnterLock() = &LogEnter;
        LeaveLock() = &LogLeave;
        ExitHandlerRegistered() = true;
        gFailRate = 0;
        gPositionFails = gPositionWorks = gLocksFail = false;
        gRunningPolls = 1;
        gWindows95 = false;
        gPlayPosition = gPlayStep = gMilliseconds = 0;
        gBufferStatus = DSBSTATUS_PLAYING | DSBSTATUS_LOOPING;
        gClockStep = 4;
        gThreadRounds = 0;
        return true;
    }

    // Random bytes in the first half of an empty heap: what blocks held before.
    void SoilHeap()
    {
        const Heap &heap = *MixerHeap();
        for (int i = 0; i < heap.limit / 2; ++i) heap.base[i] = uint8_t(rng());
    }

    uint32_t Draw(uint32_t n) { return rng() % n; }
    int Between(int low, int high) { return low + int(rng() % uint32_t(high - low + 1)); }
    // The arena's place for a function's results.
    template <class T> static T *Out() { return reinterpret_cast<T *>(gArena.out); }
    float Unit() { return float(rng() % 100001) / 100000.0f; }

    template <class R, class... A> R Check(uint32_t rva, R(__cdecl *ours)(A...), std::type_identity_t<A>... args)
    {
        const auto original = ctx.Original<R(__cdecl *)(A...)>(rva);
        return Compare(rva, [&] { return original(args...); }, [&] { return ours(args...); });
    }
    template <class R, class C, class... A>
    R Check(uint32_t rva, R (C::*ours)(A...), C *object, std::type_identity_t<A>... args)
    {
        const auto original = ctx.Original<R(__thiscall *)(C *, A...)>(rva);
        return Compare(rva, [&] { return original(object, args...); }, [&] { return (object->*ours)(args...); });
    }

    template <class Original, class Ours> auto Compare(uint32_t rva, Original &&original, Ours &&ours)
    {
        using R = decltype(original());
        ++ctx.cases;
        const uint32_t answers = rng();
        before_.Save();
        const Device device = {gPlayPosition, gMilliseconds, gBufferStatus, gThreadRounds};
        std::vector<uint32_t> originalLog, originalResult;
        if constexpr (std::is_void_v<R>) {
            Run(answers, originalLog, [&] { original(); });
            device.Restore();
            Finish(rva, answers, originalLog, [&] { ours(); });
        } else {
            std::optional<R> originalValue, ourValue;
            Run(answers, originalLog, [&] { originalValue = original(); });
            device.Restore();
            Finish(rva, answers, originalLog, [&] { ourValue = ours(); });
            const R a = *originalValue, b = *ourValue;
            if (std::memcmp(&a, &b, sizeof a) != 0) {
                uint32_t wordsA[2] = {}, wordsB[2] = {};
                std::memcpy(wordsA, &a, sizeof a);
                std::memcpy(wordsB, &b, sizeof b);
                ctx.Fail("%s seed %u 0x%x: result %08x %08x, ours %08x %08x", label, seed, rva, wordsA[1], wordsA[0],
                         wordsB[1], wordsB[0]);
            }
            return a;
        }
    }

    Context &ctx;
    std::mt19937 rng;
    uint32_t seed = 0;
    const char *label = "";
    bool startsVoices = false; // the calls compared may include 0xe8c46 (IsUnwrittenVoiceField)
    // The two sides may differ in stale pointers, and in the sign of a zero: 0xeeb70 keeps its sum in a register, where a
    // sound that has died away goes on below what a double can hold; ours ends in +0 or -0.
    bool wholeSession = false;

private:
    // The fakes' own state, the same at the start of each side.
    struct Device {
        uint32_t position, milliseconds, status;
        int rounds;
        void Restore() const
        {
            gPlayPosition = position;
            gMilliseconds = milliseconds;
            gBufferStatus = status;
            gThreadRounds = rounds;
        }
    };

    template <class Call> void Run(uint32_t answers, std::vector<uint32_t> &log, Call &&call)
    {
        gAnswers.seed(answers);
        gLog.clear();
        call();
        log = gLog;
    }

    template <class Call>
    void Finish(uint32_t rva, uint32_t answers, const std::vector<uint32_t> &originalLog, Call &&call)
    {
        after_.Save();
        before_.Load();
        std::vector<uint32_t> ourLog;
        Run(answers, ourLog, call);
        if (originalLog != ourLog) {
            size_t i = 0;
            while (i < originalLog.size() && i < ourLog.size() && originalLog[i] == ourLog[i]) ++i;
            ctx.Fail("%s seed %u 0x%x: log %zu entries, ours %zu; at %zu %08x, ours %08x", label, seed, rva,
                     originalLog.size(), ourLog.size(), i, i < originalLog.size() ? originalLog[i] : 0,
                     i < ourLog.size() ? ourLog[i] : 0);
        }
        CompareMemory(rva);
        after_.Load();
    }

    void CompareMemory(uint32_t rva)
    {
        const uint8_t *expected = after_.bytes.data();
        int reported = 0;
        for (const Region &region : Regions()) {
            if (std::memcmp(expected, region.at, region.size) != 0)
                for (size_t i = 0; i + 4 <= region.size && reported < 4; i += 4) {
                    uint32_t want, got;
                    std::memcpy(&want, expected + i, 4);
                    std::memcpy(&got, region.at + i, 4);
                    if (region.at + i == &CurrentMixer().channels) got = (got & 0xffffff) | (want & 0xff000000);
                    if (want == got || want == Canonical(got)) continue;
                    if (wholeSession && (IsStalePointer(want, got) || ((want | got) & 0x7fffffff) == 0)) continue;
                    if (startsVoices || rva == 0xe8c46 || rva == 0xeb213)
                        if (IsUnwrittenVoiceField(region.at + i)) continue;
                    ++reported;
                    uint32_t old;
                    std::memcpy(&old, before_.bytes.data() + (expected - after_.bytes.data()) + i, 4);
                    ctx.Fail("%s seed %u 0x%x: %s+0x%zx is %08x, ours %08x (was %08x)", label, seed, rva,
                             region.at == reinterpret_cast<uint8_t *>(&gArena) ? "arena" : "image", i, want, got, old);
                }
            expected += region.size;
        }
    }

    Memory pristine_, before_, after_;

    ImportPatch createMutex_{0xd9a3ec, &FakeCreateMutex};
    ImportPatch closeHandle_{0xd9a17c, &FakeCloseHandle};
    ImportPatch wait_{0xd9a184, &FakeWait};
    ImportPatch getVersion_{0xd9a138, &FakeGetVersion};
    ImportPatch createThread_{0xd9a2e8, &FakeCreateThread};
    ImportPatch setThreadPriority_{0xd9a198, &FakeSetThreadPriority};
    ImportPatch sleep_{0xd9a144, &FakeSleep};
    ImportPatch getForegroundWindow_{0xd9a4ac, &FakeGetForegroundWindow};
    ImportPatch getDesktopWindow_{0xd9a5d0, &FakeGetDesktopWindow};
    ImportPatch releaseMutex_{0xd9a3f0, &FakeReleaseMutex};
    ImportPatch milliseconds_{0xd9a64c, &FakeMilliseconds};
    ImportPatch beginPeriod_{0xd9a648, &FakeBeginPeriod};
    ImportPatch endPeriod_{0xd9a63c, &FakeEndPeriod};
    shape::StandIn directSoundCreate_{0xd1802b, &::DirectSoundCreate, &FakeDirectSoundCreate};
    shape::StandIn atexit_{0x824cbe, &::atexit, &FakeAtexit};
    shape::StandIn write_{0x839fd2, &::fwrite, &FakeWrite};
};

template <class T> T *Node(int index) { return reinterpret_cast<T *>(gArena.nodes[index]); }

// A sample buffer with room in front, as the mixer's own have.
inline float *Samples(int index) { return gArena.floats[index] + 16; }
constexpr int kMaxSamples = kFloats - 32;

inline void PutBigEndian(uint8_t *at, uint32_t value, int size)
{
    for (int i = size - 1; i >= 0; --i, value >>= 8) at[i] = uint8_t(value);
}

inline void FillSamples(Session &s, float *at, int count, float scale = 1.0f)
{
    for (int i = 0; i < count; ++i) at[i] = float(int(s.Draw(65536)) - 32768) * scale;
}

inline void SetUpHeap(Session &s)
{
    s.Check(0xeafd0, &ClearMemory, gArena.heap, kHeapBytes);
    InitializeHeap(gArena.heap, kHeapBytes);
    s.SoilHeap();
}

// ---- functions that take arguments in registers ----

struct RegisterCall {
    uint32_t eax = 0, ecx = 0, ebx = 0, esi = 0, edi = 0;
    uint32_t count = 0;
    uint32_t stack[6] = {};
    const void *function = nullptr;
};

__declspec(naked) inline uint32_t __cdecl CallWithRegisters(const RegisterCall *)
{
    __asm {
        push ebp
        mov ebp, esp
        push ebx
        push esi
        push edi
        mov edx, [ebp + 8]
        mov ecx, [edx + 20]
    next:
        dec ecx
        js pushed
        push dword ptr [edx + 24 + ecx * 4]
        jmp next
    pushed:
        mov eax, [edx]
        mov ecx, [edx + 4]
        mov ebx, [edx + 8]
        mov esi, [edx + 12]
        mov edi, [edx + 16]
        call dword ptr [edx + 48]
        lea esp, [ebp - 12]
        pop edi
        pop esi
        pop ebx
        pop ebp
        ret
    }
}

inline uint32_t Call(const RegisterCall &call) { return CallWithRegisters(&call); }

template <class T> uint32_t Word(T value)
{
    static_assert(sizeof value == 4);
    uint32_t word;
    std::memcpy(&word, &value, sizeof word);
    return word;
}

// ---- voices and effects ----

// Everything ServiceVoices and the gains go by, for one channel of a sound.
inline void RandomControls(Session &s, Voice &voice)
{
    voice.azimuth = uint16_t(s.rng());
    voice.volume = int8_t(s.Draw(128));
    voice.dryLevel = int8_t(s.Draw(128));
    voice.codecBits = uint8_t(s.rng());
    voice.subwooferOnly = uint8_t(OutputCount() == 6 && s.Draw(5) == 0);
    voice.fadeLevel = s.Unit();
    constexpr float kFadeSteps[] = {0.0f, 0.0f, 0.3f, -0.3f};
    voice.fadeStep = kFadeSteps[s.Draw(4)];
    voice.fadeTarget = voice.fadeStep < 0.0f ? (s.Draw(2) ? -0.5f : voice.fadeLevel * 0.5f) : 1.0f;
    voice.envelope = gArena.envelope + s.Draw(8);
    voice.envelopeCount = int8_t(1 + s.Draw(8));
    voice.envelopeIndex = 0;
    voice.envelopeTicks = int(1 + s.Draw(4));
    voice.envelopeLevel = int(s.Draw(128)) << 16;
    voice.envelopeStep = s.Draw(2) ? 0 : (int(s.Draw(128) << 16) - voice.envelopeLevel) / voice.envelopeTicks;
    const auto curve = [&](int index) { return s.Draw(2) ? gArena.curves[index] : nullptr; };
    voice.volumeCurve = curve(0);
    voice.bendCurve = curve(1);
    voice.tremolo = curve(2);
    voice.vibrato = curve(3);
    voice.tremoloLength = uint8_t(1 + s.Draw(4));
    voice.vibratoLength = uint8_t(1 + s.Draw(4));
    voice.tremoloPosition = uint8_t(s.Draw(voice.tremoloLength));
    voice.vibratoPosition = uint8_t(s.Draw(voice.vibratoLength));
    voice.bend = int8_t(s.Draw(128));
    voice.bendRange = int16_t(s.Draw(2) ? s.Between(-2400, 2400) : 0);
    voice.detune = int16_t(s.Between(-1300, 1300));
    voice.vibratoDepth = int16_t(s.Between(-600, 600));
    voice.basePitch = uint16_t(s.Between(0x200, 0x4000));
    voice.pitchRatio = uint16_t(s.Draw(3) ? 0 : 0x1000);
    for (int bus = 0; bus < EffectBusCount(); ++bus) voice.sends[bus] = s.Unit();
}

// One node, with parameters the game's own effects could have.
inline uint8_t *MakeRecord(Session &s, uint8_t *record, int type)
{
    const int size = kEffectRecordSizes[type];
    for (int i = 0; i < size; ++i) record[i] = uint8_t(s.rng());
    record[0] = uint8_t(type);
    record[1] = uint8_t(s.Draw(2) ? 0 : 1 + s.Draw(kMaxChannels));
    const auto param = [record](int offset, int value) { PutBigEndian(record + offset, uint32_t(value), 2); };
    switch (type) {
    case kNodeOnePole: param(4, s.Between(20, 20000)), param(6, s.Between(-300, 300)); break;
    case kNodeFirLowpass:
    case kNodeFirHighpass: param(2, s.Between(20, 4000)); break;
    case kNodeFirBandpass: param(4, s.Between(20, 2000)), param(6, s.Between(2100, 4000)); break;
    case kNodeResonator:
        param(2, s.Between(20, 4000)), param(4, s.Between(10, 900)), param(6, s.Between(-300, 300));
        break;
    case kNodeGain: param(2, s.Between(-300, 300)); break;
    case kNodeAllpass: param(2, int(s.Draw(256))), param(4, s.Between(0, 60)); break;
    case kNodeSplit:
        if (record[1]) record[1] = uint8_t(record[1] | (1 + s.Draw(kMaxChannels)) << 4);
        break;
    default: break;
    }
    return record + size;
}

inline uint8_t *PutConnection(uint8_t *at, int from, int output, int to, int input)
{
    EffectConnection &connection = *reinterpret_cast<EffectConnection *>(at);
    PutBigEndian(connection.from, uint32_t(from), 4);
    PutBigEndian(connection.to, uint32_t(to), 4);
    connection.output = uint8_t(output);
    connection.input = uint8_t(input);
    return at + sizeof connection;
}

// The speakers an effect made for so many channels can name, each with a port of its own on the running device.
inline std::vector<int> SpeakersOf(int layout)
{
    if (layout > OutputCount()) return {1}; // never built
    std::vector<int> speakers;
    uint32_t taken = 1; // port 0 is nobody's
    for (int speaker = 1; speaker <= kMaxChannels; ++speaker) {
        const int port = EffectPort(layout, OutputCount(), speaker);
        if (port > OutputCount() || taken >> port & 1) continue;
        taken |= 1u << port;
        speakers.push_back(speaker);
    }
    return speakers;
}

// A graph as the mixer can run it: from the bus on, every input is connected to a node before it, and every output is
// used once in a block, by a node or by a speaker. Otherwise it would hear what lies behind the bus (0xecc50 goes on
// when it is asked twice) or in a new block of a split that nobody has filled (0xece0b, asked once).
inline uint8_t *MakeRunningGraph(Session &s, uint8_t *at, int nodes, int layout, uint8_t *connectionCount)
{
    struct Output {
        int node, output;
    };
    struct Connection {
        Output from;
        int to, input;
    };
    const std::vector<int> speakers = SpeakersOf(layout);
    std::vector<Output> free;
    std::vector<Connection> connections;
    uint8_t *records[8] = {};
    for (int i = 0; i < nodes; ++i) {
        const size_t room = speakers.size() + size_t(nodes - 1 - i); // the later nodes can add up one output each
        int type = i == 0 ? int(kNodeBusInput) : int(1 + s.Draw(9));
        if (free.size() > room) type = kNodeSum;
        if ((type == kNodeSum && free.size() < 2) || (type == kNodeSplit && free.size() + 1 > room)) type = kNodeGain;
        for (int input = 1; i > 0 && input <= (type == kNodeSum ? 2 : 1); ++input) {
            const size_t taken = s.Draw(uint32_t(free.size()));
            connections.push_back({free[taken], i, input});
            free.erase(free.begin() + ptrdiff_t(taken));
        }
        records[i] = at;
        at = MakeRecord(s, at, type);
        records[i][1] = 0;
        free.push_back({i, 1});
        if (type == kNodeSplit) free.push_back({i, 2});
    }
    for (size_t i = 0; i < free.size(); ++i) {
        uint8_t *const record = records[free[i].node];
        const int speaker = speakers[i];
        if (record[0] != kNodeSplit)
            record[1] = uint8_t(speaker);
        else // one speaker for each output, or the same twice when a node has the other
            record[1] = uint8_t(record[1] ? (record[1] & 0xf) | speaker << 4 : speaker | speaker << 4);
    }
    for (const Connection &connection : connections)
        at = PutConnection(at, connection.from.node, connection.from.output, connection.to, connection.input);
    PutBigEndian(connectionCount, uint32_t(connections.size()), 4);
    return at;
}

// Random graphs for some numbers of outputs, always one for the lowest number there can be. Without
// `runs` they are only good to be built and destroyed.
inline void MakePreset(Session &s, bool runs)
{
    EffectPreset &preset = *reinterpret_cast<EffectPreset *>(gArena.preset);
    uint8_t *at = gArena.preset + sizeof preset;
    for (int layout = 0; layout < kMaxChannels; ++layout) {
        const int nodes = layout == 0 || s.Draw(2) ? int(1 + s.Draw(7)) : 0;
        const int connections = nodes ? int(s.Draw(8)) : 0;
        PutBigEndian(preset.nodeCounts[layout], uint32_t(nodes), 4);
        PutBigEndian(preset.connectionCounts[layout], uint32_t(connections), 4);
        if (runs) {
            at = MakeRunningGraph(s, at, nodes, layout + 1, preset.connectionCounts[layout]);
            continue;
        }
        const int busInput = nodes ? int(s.Draw(uint32_t(nodes))) : 0;
        for (int i = 0; i < nodes; ++i) at = MakeRecord(s, at, i == busInput ? int(kNodeBusInput) : int(s.Draw(10)));
        for (int i = 0; i < connections; ++i, at += sizeof(EffectConnection)) {
            EffectConnection &connection = *reinterpret_cast<EffectConnection *>(at);
            PutBigEndian(connection.from, s.Draw(uint32_t(nodes)), 4);
            PutBigEndian(connection.to, s.Draw(uint32_t(nodes)), 4);
            connection.output = uint8_t(s.Draw(4));
            connection.input = uint8_t(s.Draw(4));
        }
    }
}

} // namespace ea_mixer_test
