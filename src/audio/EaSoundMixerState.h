#pragma once
// EA's iSND sound mixer (EaSoundMixer.h): the library's state, one accessor for each variable. The objects are owned
// statics (game/owned.h): the image's own in the game, and standalone/owned_statics/EaSoundMixer.cpp otherwise.
#include "audio/EaSoundMixerTypes.h"
#include "game/owned.h"

// ---- library ----
TS2_OWNED_STATIC(bool, 10feb08);
TS2_OWNED_STATIC(uint8_t, 10feb09);
TS2_OWNED_STATIC(isnd::LockFn, 108328c);
TS2_OWNED_STATIC(isnd::LockFn, 1083290);
TS2_OWNED_STATIC(void *, 10febd4);
TS2_OWNED_STATIC(void *, 10fe5fc);
TS2_OWNED_STATIC(uint32_t, 10fe5a4);
TS2_OWNED_STATIC(isnd::Heap *, 10feb74);
TS2_OWNED_STATIC(char, 1083a18);
TS2_OWNED_STATIC(uint32_t, 10feb10);
TS2_OWNED_STATIC(uint8_t, 10feb0f);
TS2_OWNED_STATIC(int8_t, 10feb0a);
TS2_OWNED_STATIC(isnd::LibraryHook, 10feb14)[16];
TS2_OWNED_STATIC(uint8_t, 10feb0b);
TS2_OWNED_STATIC(uint8_t, 10feb0e);
TS2_OWNED_STATIC(isnd::LibraryHook, 10feb54)[isnd::kShutdownHooks];
TS2_OWNED_STATIC(isnd::ShutdownPlayerHook, 10feb60);
TS2_OWNED_STATIC(isnd::LibraryHook, 10feb64);
TS2_OWNED_STATIC(isnd::LibraryHook, 10feb68);
TS2_OWNED_STATIC(isnd::TimedCallback *, 10fe59c);
TS2_OWNED_STATIC(uint32_t, 10fe598);
TS2_OWNED_STATIC(uint32_t, 10fe5a0);
// ---- settings ----
TS2_OWNED_STATIC(isnd::Settings, 10fe9a0);
TS2_OWNED_STATIC(isnd::Options, 10fea6c);
TS2_OWNED_STATIC(int, 10febf4);
TS2_OWNED_STATIC(int, 10fe99c);
TS2_OWNED_STATIC(int, 10febf8);
TS2_OWNED_STATIC(uint8_t, 10fe984)[isnd::kOutputModeCount];
TS2_OWNED_STATIC(uint8_t, 10fe5a8)[isnd::kOutputModeCount];
TS2_OWNED_STATIC(uint32_t, 1083294);
TS2_OWNED_STATIC(float, 10fe594);
TS2_OWNED_STATIC(float, 10fe990);
TS2_OWNED_STATIC(float, 1083398);
TS2_OWNED_STATIC(isnd::Deferred<uint32_t>, 10fe5b4)[isnd::kDeferredSettings];
TS2_OWNED_STATIC(isnd::Deferred<uint32_t>, 10fe5dc)[isnd::kDeferredSettings];
TS2_OWNED_STATIC(isnd::Deferred<uint32_t>, 10fe5d4);
// ---- voices ----
TS2_OWNED_STATIC(int16_t, 10feb0c);
TS2_OWNED_STATIC(isnd::Voice *, 10feb6c);
TS2_OWNED_STATIC(isnd::VoicePlayer *, 10fe998);
TS2_OWNED_STATIC(int16_t, 10ff8a8)[isnd::kMaxChannels];
TS2_OWNED_STATIC(int, 10ff8b4);
TS2_OWNED_STATIC(void *, 10feb70);
TS2_OWNED_STATIC(isnd::PacketPlayer *, 10fe904)[isnd::kMaxPacketPlayers];
TS2_OWNED_STATIC(int, 10fe600);
TS2_OWNED_STATIC(isnd::PacketEvent, 10fe604)[isnd::kPacketEvents];
// ---- pan ----
TS2_OWNED_STATIC(int, 10febf0);
TS2_OWNED_STATIC(float, 10febd8)[5];
TS2_OWNED_STATIC(uint8_t, 10febec);
TS2_OWNED_STATIC(uint8_t *, 10febfc)[isnd::kMaxChannels];
TS2_OWNED_STATIC(uint8_t *, 10fec14);
TS2_OWNED_STATIC(isnd::AzimuthRow, 10feb78)[isnd::kMaxChannels];
// ---- device ----
TS2_OWNED_STATIC(float, 10833a0);
TS2_OWNED_STATIC(uint16_t, 10833a4);
TS2_OWNED_STATIC(uint16_t, 10833a8);
TS2_OWNED_STATIC(float, 10833b0);
TS2_OWNED_STATIC(float, 10833b4);
TS2_OWNED_STATIC(uint32_t, 10833b8);
TS2_OWNED_STATIC(bool, 10fe994);
TS2_OWNED_STATIC(bool, 10fe995);
TS2_OWNED_STATIC(bool, 10fe996);
TS2_OWNED_STATIC(int, 10fec18);
TS2_OWNED_STATIC(uint8_t, 10fec1c);
TS2_OWNED_STATIC(uint32_t, 10fec20);
TS2_OWNED_STATIC(uint32_t, 10fec24);
TS2_OWNED_STATIC(int, 10fec28);
TS2_OWNED_STATIC(int, 10fec2c);
TS2_OWNED_STATIC(uint32_t, 10fec30);
TS2_OWNED_STATIC(IDirectSound *, 10fec38);
TS2_OWNED_STATIC(IDirectSoundBuffer *, 10fec3c);
TS2_OWNED_STATIC(IDirectSoundBuffer *, 10fec40);
TS2_OWNED_STATIC(int, 10fec44);
TS2_OWNED_STATIC(int, 10fec48);
TS2_OWNED_STATIC(int, 10fec4c)[isnd::kOutputCounters];
TS2_OWNED_STATIC(void *, 10fec78);
TS2_OWNED_STATIC(unsigned long, 10fec7c);
TS2_OWNED_STATIC(int, 10fec80);
TS2_OWNED_STATIC(isnd::LibraryHook, 10febc0);
TS2_OWNED_STATIC(isnd::LibraryHook, 10febc4);
// ---- mixer ----
TS2_OWNED_STATIC(isnd::MixerSetup, 10ff8b8);
TS2_OWNED_STATIC(uint16_t, 10ff8c4);
TS2_OWNED_STATIC(uint8_t, 10ff8c6);
TS2_OWNED_STATIC(isnd::MixChannel *, 10ffac8);
TS2_OWNED_STATIC(isnd::DecoderInitRow, 10ff8d0)[isnd::kDecoderFamilies];
TS2_OWNED_STATIC(isnd::DecoderSizeRow, 10ff930)[isnd::kDecoderFamilies];
TS2_OWNED_STATIC(float *, 10ff990)[isnd::kScratchBuffers];
TS2_OWNED_STATIC(float *, 10ff998)[isnd::kScratchBuffers];
TS2_OWNED_STATIC(float *, 10ff9a0)[isnd::kMaxChannels];
TS2_OWNED_STATIC(float *, 10ff9b8)[isnd::kMaxChannels];
TS2_OWNED_STATIC(void *, 10ff9d0);
TS2_OWNED_STATIC(float, 10ff9d4)[isnd::kMaxChannels];
TS2_OWNED_STATIC(isnd::MixNode *, 10ff9f0)[isnd::kMaxChannels];
TS2_OWNED_STATIC(isnd::OnePoleNode *, 10ffa08)[isnd::kMaxChannels];
TS2_OWNED_STATIC(isnd::MixNode, 10ffa20)[isnd::kMaxChannels];
TS2_OWNED_STATIC(float, 10ffb08)[256];
TS2_OWNED_STATIC(isnd::MixAddKernelFn, 10ffacc);
TS2_OWNED_STATIC(isnd::ConvertKernelFn, 10ffad0);
TS2_OWNED_STATIC(isnd::CopyFn, 1083a80);
TS2_OWNED_STATIC(isnd::AllocateFn, 10ffaf8);
TS2_OWNED_STATIC(isnd::FreeFn, 10ffb00);
TS2_OWNED_STATIC(uint32_t, 10ffafc);
TS2_OWNED_STATIC(bool, 10febc9);
TS2_OWNED_STATIC(isnd::LibraryHook, 10ffad4);
TS2_OWNED_STATIC(isnd::LibraryHook, 10ffadc);
TS2_OWNED_STATIC(isnd::MixCallback, 10febcc);
TS2_OWNED_STATIC(isnd::MixTapFn, 10ffad8);
TS2_OWNED_STATIC(void *, 10feca0);
TS2_OWNED_STATIC(int, 10feca4);
TS2_OWNED_STATIC(uint8_t, 10feca8)[isnd::kMixTapBytes];
// ---- effect buses ----
TS2_OWNED_STATIC(int, 108339c);
TS2_OWNED_STATIC(int, 10fec98);
TS2_OWNED_STATIC(float **, 10fec84);
TS2_OWNED_STATIC(int *, 10ff8cc);
TS2_OWNED_STATIC(float *, 10ff9ec);
TS2_OWNED_STATIC(isnd::Effect **, 10fec8c);
TS2_OWNED_STATIC(int, 10fec88);
TS2_OWNED_STATIC(const isnd::EffectConnection *, 10fec90);
TS2_OWNED_STATIC(const uint8_t *, 10fec94);
TS2_OWNED_STATIC(isnd::EffectProcessorFn, 10ff8c8);
TS2_OWNED_STATIC(uint32_t, 10ffae0)[isnd::kEffectTables];

namespace isnd {

// ==== state ====

// ---- library ----
inline bool &Initialized() { return ts2_rva_10feb08; }
inline uint8_t &LockDepth() { return ts2_rva_10feb09; }
inline LockFn &EnterLock() { return ts2_rva_108328c; }
inline LockFn &LeaveLock() { return ts2_rva_1083290; }
inline void *&MixerMutex() { return ts2_rva_10febd4; }
inline void *&WorkBuffer() { return ts2_rva_10fe5fc; }
inline uint32_t &WorkBufferSize() { return ts2_rva_10fe5a4; }
inline Heap *&MixerHeap() { return ts2_rva_10feb74; }
// The first letter of a line of text about the library that nothing prints.
inline char &AuthorText() { return ts2_rva_1083a18; }
inline uint32_t &ServiceTick() { return ts2_rva_10feb10; }
inline uint8_t &CpuFeatures() { return ts2_rva_10feb0f; }

// Called at every service tick; nothing seen registers any.
inline int8_t &ServiceCallbackCount() { return ts2_rva_10feb0a; }
inline LibraryHook *ServiceCallbacks() { return ts2_rva_10feb14; }
inline uint8_t &Unidentified10feb0b() { return ts2_rva_10feb0b; } // UNKNOWN: 0xe9148 clears it
inline uint8_t &Unidentified10feb0e() { return ts2_rva_10feb0e; } // UNKNOWN: 0xe9148 clears it

// Parts of the library this game leaves out would register themselves here to be shut down, in this order.
inline LibraryHook *ShutdownHooks() { return ts2_rva_10feb54; } // [kShutdownHooks]
inline ShutdownPlayerHook &ShutdownPlayersHook() { return ts2_rva_10feb60; }
inline LibraryHook &LateShutdownHook() { return ts2_rva_10feb64; }
inline LibraryHook &StreamShutdownHook() { return ts2_rva_10feb68; }

inline TimedCallback *&TimedCallbacks() { return ts2_rva_10fe59c; }
inline uint32_t &MixTime() { return ts2_rva_10fe598; }
inline uint32_t &TimedCallbacksTime() { return ts2_rva_10fe5a0; }

// ---- settings ----
inline Settings &CurrentSettings() { return ts2_rva_10fe9a0; }
inline Options &AppliedOptions() { return ts2_rva_10fea6c; }
inline int &SettingsReady() { return ts2_rva_10febf4; }
inline int &CapsProbedFlag() { return ts2_rva_10fe99c; }
inline int &ProbeStatus() { return ts2_rva_10febf8; }
inline uint8_t *ProbedModes() { return ts2_rva_10fe984; }  // [kOutputModeCount]
inline uint8_t *QueriedModes() { return ts2_rva_10fe5a8; } // [kOutputModeCount], of the last query
inline uint32_t &CurrentOutputMode() { return ts2_rva_1083294; }
inline float &ServiceInterval() { return ts2_rva_10fe594; } // ms
inline float &ServiceRate() { return ts2_rva_10fe990; }     // 10 / ServiceInterval
inline float &MasterVolume() { return ts2_rva_1083398; }    // 0..1
// Two arrays of settings kept for later. The voice count is the first of one, the sample rate the first of the other.
inline Deferred<uint32_t> *DeferredVoiceSettings() { return ts2_rva_10fe5b4; }
inline Deferred<uint32_t> *DeferredRateSettings() { return ts2_rva_10fe5dc; }
inline Deferred<uint8_t> &DeferredVoiceCount() { return reinterpret_cast<Deferred<uint8_t> &>(ts2_rva_10fe5b4[0]); }
inline Deferred<uint16_t> &DeferredSampleRate() { return reinterpret_cast<Deferred<uint16_t> &>(ts2_rva_10fe5dc[0]); }
inline Deferred<uint32_t> &DeferredOutputMode() { return ts2_rva_10fe5d4; }

// ---- voices ----
inline int16_t &VoiceCount() { return ts2_rva_10feb0c; }
inline Voice *&Voices() { return ts2_rva_10feb6c; }
inline VoicePlayer *&VoicePlayers() { return ts2_rva_10fe998; }
inline int16_t *SelectedVoices() { return ts2_rva_10ff8a8; } // [kMaxChannels]
inline int &VoiceGeneration() { return ts2_rva_10ff8b4; }
inline void *&PacketBuffer() { return ts2_rva_10feb70; }
inline PacketPlayer **PacketPlayers() { return ts2_rva_10fe904; } // [kMaxPacketPlayers]
inline int &PacketEventCount() { return ts2_rva_10fe600; }
inline PacketEvent *PacketEvents() { return ts2_rva_10fe604; } // [kPacketEvents]

// ---- pan ----
inline int &CurrentPanMode() { return ts2_rva_10febf0; }
inline float *SpeakerAngles() { return ts2_rva_10febd8; }     // [5], degrees
inline uint8_t &OutputCount() { return ts2_rva_10febec; }  // channels and subwoofers
inline uint8_t **PanTables() { return ts2_rva_10febfc; }  // [kMaxChannels]: 256 gains
inline uint8_t *&PanTableMemory() { return ts2_rva_10fec14; }
// [channels - 1][channel]: where each channel of a sound of several channels is heard from
inline AzimuthRow *ChannelAzimuths() { return ts2_rva_10feb78; }

// ---- device ----
inline float &Latency() { return ts2_rva_10833a0; } // ms
inline uint16_t &LongestServiceGap() { return ts2_rva_10833a4; } // ms
inline uint16_t &ServiceGapCountdown() { return ts2_rva_10833a8; }
inline float &ServiceMargin() { return ts2_rva_10833b0; } // ms
inline float &ServiceClock() { return ts2_rva_10833b4; }  // in steps of ServiceRate, back to 0 at 30; MixTime is this
inline uint32_t &LongestRecentGap() { return ts2_rva_10833b8; } // ms, since ServiceGapCountdown began
inline bool &MixerThreadRunning() { return ts2_rva_10fe994; }
inline bool &MixerThreadWanted() { return ts2_rva_10fe995; }
inline bool &ExitHandlerRegistered() { return ts2_rva_10fe996; }
inline int &HalfBufferFrames() { return ts2_rva_10fec18; }
inline uint8_t &BytesPerFrame() { return ts2_rva_10fec1c; }
inline uint32_t &ServiceStartTime() { return ts2_rva_10fec20; }
inline uint32_t &ServiceEndTime() { return ts2_rva_10fec24; }
inline int &WriteFrame() { return ts2_rva_10fec28; }
inline int &StuckCount() { return ts2_rva_10fec2c; } // services in a row that found the device at LastWriteCursor
inline uint32_t &LastWriteCursor() { return ts2_rva_10fec30; }
inline IDirectSound *&SoundDevice() { return ts2_rva_10fec38; }
inline IDirectSoundBuffer *&PrimaryBuffer() { return ts2_rva_10fec3c; }
inline IDirectSoundBuffer *&SecondaryBuffer() { return ts2_rva_10fec40; }
inline int &BufferBytes() { return ts2_rva_10fec44; }
inline int &BufferFrames() { return ts2_rva_10fec48; }
inline int *OutputCounters() { return ts2_rva_10fec4c; } // [kOutputCounters], by OutputCounter
inline void *&MixerThread() { return ts2_rva_10fec78; }
inline unsigned long &MixerThreadId() { return ts2_rva_10fec7c; }
inline int &DeviceFailures() { return ts2_rva_10fec80; } // since the device was restored; nothing counts them
// Called around each service of the mixer thread; nothing seen sets them.
inline LibraryHook &BeforeServiceHook() { return ts2_rva_10febc0; }
inline LibraryHook &AfterServiceHook() { return ts2_rva_10febc4; }

// ---- mixer ----
inline MixerSetup &CurrentMixer() { return ts2_rva_10ff8b8; }
inline uint16_t &SamplesPerBlock() { return ts2_rva_10ff8c4; }
inline uint8_t &ResampleQuality() { return ts2_rva_10ff8c6; }
inline MixChannel *&MixChannels() { return ts2_rva_10ffac8; }
inline DecoderInitRow *DecoderInits() { return ts2_rva_10ff8d0; } // [kDecoderFamilies]
inline DecoderSizeRow *DecoderSizes() { return ts2_rva_10ff930; } // [kDecoderFamilies]
inline float **ScratchMemory() { return ts2_rva_10ff990; }  // [kScratchBuffers]
inline float **ScratchBuffers() { return ts2_rva_10ff998; } // the same, 64-byte aligned
inline float **OutputMemory() { return ts2_rva_10ff9a0; }   // [kMaxChannels]
inline float **OutputBuffers() { return ts2_rva_10ff9b8; }  // the same, 64-byte aligned
inline void *&InterleaveBuffer() { return ts2_rva_10ff9d0; }
// What the channels that ended left each output at; it fades out over the next block, so that no click is heard.
inline float *OutputTails() { return ts2_rva_10ff9d4; } // [kMaxChannels]
inline MixNode **OutputNodeLists() { return ts2_rva_10ff9f0; }         // [kMaxChannels]
inline OnePoleNode **OutputLowpasses() { return ts2_rva_10ffa08; } // [kMaxChannels]
inline MixNode *OutputNodes() { return ts2_rva_10ffa20; }                // [kMaxChannels]
inline float *ByteSamples() { return ts2_rva_10ffb08; } // [256]: signed 8-bit samples as floats
inline MixAddKernelFn &MixAddKernel() { return ts2_rva_10ffacc; }
inline ConvertKernelFn &ConvertKernel() { return ts2_rva_10ffad0; }
inline CopyFn &DecoderCopy() { return ts2_rva_1083a80; }
inline AllocateFn &DecoderAllocate() { return ts2_rva_10ffaf8; }
inline FreeFn &DecoderFree() { return ts2_rva_10ffb00; }
inline uint32_t &DecoderCpuFeatures() { return ts2_rva_10ffafc; } // CpuFeature bits, set by a static initialiser

// A recorder of the mix that this game leaves out.
inline bool &Recording() { return ts2_rva_10febc9; }
inline LibraryHook &StopRecording() { return ts2_rva_10ffad4; }
inline LibraryHook &StartRecording() { return ts2_rva_10ffadc; }
inline MixCallback &CurrentMixCallback() { return ts2_rva_10febcc; }
inline MixTapFn &MixTap() { return ts2_rva_10ffad8; }
inline void *&RecordingFile() { return ts2_rva_10feca0; } // a FILE *
inline int &RecordedFrames() { return ts2_rva_10feca4; }
inline uint8_t *MixTapBuffer() { return ts2_rva_10feca8; } // [kMixTapBytes]: a mixed block for the two above

// ---- effect buses ----
inline int &EffectBusCount() { return ts2_rva_108339c; }
inline int &EffectsReady() { return ts2_rva_10fec98; }
inline float **&BusBuffers() { return ts2_rva_10fec84; } // also the start of the next two's memory
inline int *&BusActive() { return ts2_rva_10ff8cc; }
inline float *&BusTails() { return ts2_rva_10ff9ec; }
inline Effect **&BusEffects() { return ts2_rva_10fec8c; }
inline int &IdleBlocks() { return ts2_rva_10fec88; }
inline const EffectConnection *&ConnectionRecords() { return ts2_rva_10fec90; }
inline const uint8_t *&NodeRecords() { return ts2_rva_10fec94; }
inline EffectProcessorFn &EffectProcessor() { return ts2_rva_10ff8c8; }
inline uint32_t *EffectTables() { return ts2_rva_10ffae0; }                   // [kEffectTables]

} // namespace isnd
