#pragma once
// The inside of EA's iSND sound mixer (EaSoundMixer.h): the functions its files share.
#include "audio/EaSoundMixerState.h"

namespace isnd {

// ==== functions ====

// ---- EaSoundMixer.size.cpp: startup and settings ----
int MapError(int error);                                     // 0xe73e4: a library error as the game sees it
int GetSettings(Settings *settings);                         // 0xe8f6b
int ApplySettings(const Settings *settings);                 // 0xe8fe0
int ApplyOutputMode(Settings *settings, uint32_t mode);      // 0xe8b8f
int ValidateOptions();                                       // 0xe8978
int CapsProbed();                                            // 0xe8878
int ProbeCaps(uint8_t *modes);                               // 0xe887e
int QueryModes(Settings *unused, uint8_t *modes);            // 0xe894d
int ProbeCapsOnly();                                         // 0xe8969
int StartLibrary(void *buffer, int size, uint32_t flags);    // 0xe9148
int StopLibrary();                                           // 0xe901d
int AllocateVoices();                                        // 0xe90b6
int DetectCpuFeatures();                                     // 0xeb999
int HasCpuid();                                              // 0xed700
void QueryCpuid(uint32_t *registers, uint32_t leaf);         // 0xed71d: eax, ebx, ecx, edx
void CreateMixerMutex();                                     // 0xe8f31
void CloseMixerMutex();                                      // 0xe8f42
void WaitForMixerMutex();                                    // 0xe8f4f
void ReleaseMixerMutex();                                    // 0xe8f5e
void __cdecl DefaultEnterLock();                             // 0xe7358
void __cdecl DefaultLeaveLock();                             // 0xe735d
void RunTimedCallbacks();                                    // 0xe71af
void SetEffectTableBase(uint32_t base);                      // 0xecb06

// ---- EaSoundMixerTables.size.cpp: constant tables ----
extern const uint8_t kPitchTable[256]; // (2^(n/256) - 1) * 256
// [pan mode][channels - 1][channel]: where a new voice is heard from, as the high byte of the azimuth
extern const uint8_t kDefaultAzimuths[4][kMaxChannels][kMaxChannels];
extern const int8_t kSpeakerOrder[kMaxChannels + 1][kMaxChannels]; // [outputs]: the speaker each output feeds
// [layout - 1][outputs - 1][speaker - 1]: the entry of Effect::ports that feeds a speaker
extern const uint8_t kEffectPorts[kMaxChannels][kMaxChannels][kMaxChannels];
// [layout - 1][outputs - 1][output]: other outputs, by number from 1 on, that an effect made for fewer channels is heard
// from too; 0 for none
extern const uint8_t kEffectCopies[kMaxChannels][kMaxChannels][kMaxChannels][kMaxChannels];
extern const int kEffectNodeSizes[kEffectNodeTypes];
extern const int kEffectRecordSizes[kEffectNodeTypes];
extern const uint32_t kEffectTableOffsets[kEffectTables];

// ---- EaSoundMixerHeap.size.cpp ----
void InitializeHeap(void *buffer, int size);   // 0xea273
void ClampToHeap(const int *start, int *size); // 0xea252
void *HeapAllocate(int size);                  // 0xea2ce: null when there is no room
void HeapFree(void *block);                    // 0xea3d0
int HeapUsage();                               // 0xea2c9
int HeapPercentUsed();                         // 0xecc2c: the most there has been
void GrowArray(void **block, int *capacity, int wanted, int elementSize); // 0xeeba9: doubles it until it is enough
void ClearMemory(void *memory, int size);      // 0xeafd0
void *__cdecl CopyBytes(void *to, const void *from, size_t size); // 0xe975d

// ---- EaSoundMixerDevice.size.cpp: DirectSound and the mixer thread ----
int StartDriver(int device);                                // 0xea1d5
int ShutDownDriver(int device);                             // 0xe9aa8
void StartMixerThread();                                    // 0xea16a
void StopMixerThread();                                     // 0xe9780
int CreateOutputBuffer(int channels, int rate);             // 0xe979b
int ReleaseSoundDevice(int device, bool shutDownMixer);     // 0xe98cb
int CloseSoundDevice(int device);                           // 0xe991c
void *CooperativeWindow();                                  // 0xe9993
int ProbeSoundDevice(uint8_t *maxChannels, uint8_t *modes); // 0xe9acb: modes may be null
int OpenSoundDevice(int device, bool startMixer);           // 0xe9c68

// ---- EaSoundMixerService.size.cpp: keeping the device fed ----
int OutputDelay();                              // 0xe9931: ms
int LockedOutputDelay();                        // 0xeb89c
void MixAhead(int16_t **output, int frames);    // 0xe99a4
void ServiceDevice();                           // 0xe9e0d
void LockedServiceDevice();                     // 0xea0cc
unsigned long __stdcall MixerThreadMain(void *unused); // 0xea0dd

// ---- EaSoundMixerVoices.size.cpp ----
void ServiceVoices();                                       // 0xe71dc
int HighestChannel(int voice, int count);                   // 0xe78c4
void ApplyGains(int voice);                                 // 0xe8127
void UpdateLevel(int voice);                                // 0xe8783
int StopVoice(int id);                                      // 0xe8811
void GetVoiceRange(int device, int *first, int *end);       // 0xe8863
int ReleaseVoice(int voice);                                // 0xe8b6f
int ApplyPitch(int voice);                                  // 0xe8bd2
int StartVoice(int voice, int loopStart, int loopEnd, int unused4, int unused5, int lowpass, int highpass,
               const uint8_t *const *samples, const uint8_t *const *loopSamples, const uint8_t *const *streamHeaders,
               int unused11, uint8_t codecRevision);        // 0xe8c46
int CentsToRatio(int cents);                                // 0xe8e02: 0x1000 is 1
void UpdatePitch(int voice);                                // 0xe8e8f
int ApplySend(int voice, int bus);                          // 0xeb121
int LeadingVoice(int voice);                                // 0xeb1ae
int StartPacketVoice(int player, int voice, uint16_t tempo, int lowpass, int highpass, const PacketFormat *format,
                     const PacketSound *sound);             // 0xeb213
int IsSelected(int voice, int count);                       // 0xeb27d
int AllocateChannels(int count, int priority, int *id, int first, int end); // 0xeb2a1
void __cdecl VoiceFinished(int voice);                      // 0xeb551
int FindVoice(int id);                                      // 0xeb659
void SetDefaultAzimuths(const Voice *voice);                // 0xeb68d
uint32_t NextCodec(int *index, const SampleFormat *format); // 0xeb6e1
void ClampTempo(PacketControls *controls);                  // 0xeb756
int NextInGroup(int voice, int *cursor);                    // 0xeb77a
int ChannelNumber(int voice);                               // 0xeb1cc: which channel of its sound a voice plays

// ---- EaSoundMixerPackets.size.cpp ----
int FindPacketPlayer(int voice);                                                     // 0xeec05
const uint8_t *TakePacket(int player, int channel, int *frames, int *continues);     // 0xe7e32: null for none
void PacketFramesPlayed(int player, int channel, int frames);                        // 0xe7f88
void DeliverPacketEvents();                                                          // 0xe7fc8

// ---- EaSoundMixerControls.size.cpp: the controls of a voice's player ----
int SetPlayerTempo(int voice, int tempo);                       // 0xeb8b2
void SetPlayerLowpass(int voice, int cutoff);                   // 0xeb8d7
void SetPlayerHighpass(int voice, int cutoff);                  // 0xeb8fa
int AddPlayerNode(int voice, const VoiceNodeParams *params);    // 0xeb91d
int RemovePlayerNode(int voice, int order);                     // 0xeb95c

// ---- EaSoundMixerPan.size.cpp ----
void SetUpSpeakers();                                            // 0xe95d9
void BuildPanTables();                                           // 0xe928e
void FreePanTables();                                            // 0xe95c3
void PanBetween(float *gains, float from, float to, float angle); // 0xe923f
void AzimuthToGains(uint16_t azimuth, float *gains);             // 0xe956b
void ApplyPan(int voice);                                        // 0xeb7d7
void UpdatePan(int voice);                                       // 0xeb83f
int OutputForSpeaker(int speaker);                               // 0xed63d

// ---- EaSoundMixerChannels.size.cpp ----
void InitializeMixer(const MixerSetup *setup); // 0xec268
void ShutDownMixer();                          // 0xebeb1
void ChooseKernels();                          // 0xebf5d
void SetResampleQuality(uint8_t quality);      // 0xebfa8
void SetOutputLowpass(float cutoff);           // 0xebc4c: relative to half the sample rate, 1 for none
void PrepareChannel(int channel, int codec, int inMemory, const uint8_t *samples, const uint8_t *loopSamples,
                    const uint8_t *streamHeader, int channelCount, uint32_t frameCount, int loopStart, int loopEnd,
                    int unused11, int unused12, int codecRevision, int port); // 0xebfb2
void StartChannel(int channel);                                           // 0xec12e
int PrepareChannels(VoiceChannels *channels, const StartParams *params);  // 0xeca02
int StartChannels(const VoiceChannels *channels);                         // 0xecaaa
void SetChannelGain(int channel, int output, float gain);                 // 0xec216
void SetChannelSend(int channel, int bus, float level);                   // 0xec240
void SetChannelStep(int channel, int step);                               // 0xec876
void SetChannelTempo(int channel, int tempo);                             // 0xee683
void SetChannelLowpass(int channel, float cutoff);                        // 0xee6a4
void SetChannelHighpass(int channel, int cutoff);                         // 0xee764
void __cdecl SetTempo(VoiceChannels *channels, int tempo);                // 0xec94a
void __cdecl SetLowpass(VoiceChannels *channels, int cutoff);             // 0xec977
void __cdecl SetHighpass(VoiceChannels *channels, int cutoff);            // 0xec9c5
void __cdecl SetSendLevel(VoiceChannels *channels, float level, int bus); // 0xec8f8
int __cdecl GetPosition(VoiceChannels *channels);                         // 0xec9f2: of the first channel, -1 if unknown
void __cdecl StopChannels(VoiceChannels *channels);                       // 0xecad4
int ChannelPosition(int channel);                                         // 0xee800
void AddChannelNode(int channel, int index, const VoiceNodeParams *params); // 0xed661
void RemoveChannelNode(int channel, int order);                           // 0xed6b1
void InsertNode(MixNode **list, MixNode *node);                           // 0xecd01
void RemoveNode(MixNode **list, MixNode *node);                           // 0xecd41
void InitializeResampler(ResamplerNode *node, int cpuFeatures, int highQuality); // 0xee621
void SetResamplerStep(ResamplerNode *node, int step);                     // 0xee439
int InitializeStream(StreamNode *node, const uint8_t *header, int channel); // 0xede31
void SetStreamTempo(StreamNode *node, int tempo);                         // 0xedd1f
void InitializeOutput(MixNode *node);                                     // 0xedf2c
void RegisterSigned8Decoders();                                           // 0xee01d
void RegisterSigned16Decoders();                                          // 0xedfe0
void RegisterXaDecoders();                                                // 0xedfa0
void RegisterMicroTalkDecoders();                                         // 0xedf3b
void BuildByteSamples();                                                  // 0xef737
int SetDecoderCopy(CopyFn copy);                                          // 0xee05f
void SetDecoderAllocate(AllocateFn allocate);                             // 0xee06b
void SetDecoderFree(FreeFn free);                                         // 0xee075

// ---- EaSoundMixerMix.size.cpp: the mixing itself ----
void MixOutput(int16_t *const *output, int frames);             // 0xec72d: one buffer, or one for each output
void MixFrames(int16_t *const *outputs, int frames);            // 0xec475: up to kBlockFrames
int RampChannel(MixChannel *channel);                           // 0xebd01: the first kRampFrames after a gain changed
void EndChannel(int channel);                                   // 0xec18b
void ChannelFinished(int channel);                              // 0xec465
void __cdecl RunEffects(int frames);                            // 0xea442
void __cdecl SendToMixTap(int16_t *const *outputs, int frames); // 0xeaebb

// ---- EaSoundMixerKernels.size.cpp: the inner loops ----
constexpr int kRampFrames = 16; // a changed gain takes so many samples to get there, and a tail to fade out
void __cdecl MixAdd(int count, float gain, const float *in, float *out);     // 0xed750
void __cdecl MixAddSse(int count, float gain, const float *in, float *out);  // 0xed7d0
void Ramp(float from, float to, const float *in, float *out);                // 0xebb10: adds kRampFrames samples
void FadeOutTail(float *tail, float *out);                                   // 0xeba25
void __cdecl ConvertSigned16(int count, const int16_t *in, float *out);      // 0xed870
void ConvertSigned8(int count, const uint8_t *in, float *out);               // 0xf1100
void Interleave(int count, int channels, const uint8_t *order, const int16_t *planes, int16_t *out); // 0xee15d
void WriteBigEndian(uint8_t *to, uint32_t value, int size);                  // 0xed610
void __cdecl ResampleLinear(int count, const float *source, float *out, int *position, uint32_t *fraction, int step,
                            uint32_t fractionStep);    // 0xefad0
void __cdecl ResampleLinearSse(int count, const float *source, float *out, int *position, uint32_t *fraction, int step,
                               uint32_t fractionStep); // 0xefba0
void __cdecl ResampleCubic(int count, const float *source, float *out, int *position, uint32_t *fraction, int step,
                           uint32_t fractionStep);     // 0xef761
void __cdecl ResampleCubicSse(int count, const float *source, float *out, int *position, uint32_t *fraction, int step,
                              uint32_t fractionStep);  // 0xef830

// ---- EaSoundMixerNodes.size.cpp: running the nodes ----
int __cdecl ProcessBusInput(MixNode *node, int frames, float *scratch, float *out, int port);   // 0xecc50
int __cdecl ProcessSplit(MixNode *node, int frames, float *scratch, float *out, int port);      // 0xece0b
int __cdecl ProcessSum(MixNode *node, int frames, float *scratch, float *out, int port);        // 0xecef1
int __cdecl ProcessGain(MixNode *node, int frames, float *scratch, float *out, int port);       // 0xed18a
int __cdecl ProcessAllpass(MixNode *node, int frames, float *scratch, float *out, int port);    // 0xed059
int __cdecl ProcessResonator(MixNode *node, int frames, float *scratch, float *out, int port);  // 0xed2b9
int __cdecl ProcessFir(MixNode *node, int frames, float *scratch, float *out, int port);        // 0xed3dd
int __cdecl ProcessFirLowpass(MixNode *node, int frames, float *scratch, float *out, int port); // 0xed4cb
int __cdecl ProcessOnePole(MixNode *node, int frames, float *scratch, float *out, int port);    // 0xed56d
int __cdecl ProcessOutput(MixNode *node, int frames, float *scratch, float *out, int port);     // 0xedeb7
int __cdecl ProcessResampler(MixNode *node, int frames, float *scratch, float *out, int port);  // 0xee445
void SetBusInput(BusInputNode *node, float *busBuffer);                                         // 0xecc7c
void __cdecl FreeNodeBlock(MixNode *node);                                         // 0xecea9: of a split or sum node
void RunAllpass(AllpassNode *node, int count, const float *in, float *out);        // 0xecf99
void RunResonator(ResonatorNode *node, int count, const float *in, float *out);    // 0xed210
void RunFir(FirFilter *filter, int count, const float *in, float *out);            // 0xee8ce
void RunOnePole(OnePoleState *state, int count, const float *in, float *out);      // 0xeeb70

// ---- EaSoundMixerStream.size.cpp: playing at another tempo ----
int __cdecl ProcessStream(MixNode *node, int frames, float *scratch, float *out, int port); // 0xedd31
void __cdecl FreeStream(MixNode *node);                                                     // 0xede0b
int InputNeeded(const StreamNode *node, int frames);                                        // 0xedb96
int Stretch(StreamNode *node, int frames, const float *in, float *out);                     // 0xedc4e
void LoadBlock(StreamNode *node, int offset, const float **in);                             // 0xeda69
int TakeReady(StreamNode *node, float **out, int *frames);                                  // 0xedb53
int NextOffset(const uint8_t **deltas, float *position, int blockFrames, float tempo);      // 0xed973
void CrossFade(int offset, const float *from, const float *to, float *out, int count);      // 0xed8e2

// ---- EaSoundMixerEffects.size.cpp ----
void InitializeEffects();                                                       // 0xeabd6
void ShutDownEffects();                                                         // 0xeac40
Effect *CreateEffect(int rate, int bus, const EffectPreset *preset);            // 0xeac9b
int RemoveEffect(int bus, Effect *effect);                                      // 0xeadfe
void BuildEffect(int rate, const EffectPreset *preset, int bus, Effect *effect); // 0xea7a7
void DestroyEffectNodes(int bus, Effect *effect);                               // 0xea6c9
int EffectPort(int layout, int outputs, int speaker);                           // 0xea424
void SetEffectLevel(int output, float level, Effect *effect);                   // 0xeaea0
void InstallMixTap();                                                           // 0xeafb7
Effect *CreateBusEffect(const EffectBus *bus, const EffectPreset *preset);      // 0xeb0d3
int RemoveBusEffect(const EffectBus *bus);                                      // 0xeb0ff
int ApplyBusLevel(const EffectBus *bus, int speaker);                           // 0xeb151: -1 for every speaker
int ReadBigEndian(const uint8_t *bytes, int size);                              // 0xeccad: signed
int ConnectNodes(MixNode *from, MixNode *to, int output, int input);            // 0xecd85

// ---- EaSoundMixerFilters.size.cpp: setting up the nodes ----
int InitializeBusInput(BusInputNode *node);                         // 0xecc92
int InitializeSplit(SplitNode *node);                               // 0xecebc
int InitializeSum(SumNode *node);                                   // 0xecf6e
int InitializeAllpass(AllpassNode *node);                           // 0xed0ef
void SetAllpass(AllpassNode *node, const AllpassParams *params);    // 0xed11a
void __cdecl FreeAllpass(MixNode *node);                            // 0xed0d2
int InitializeGain(GainNode *node);                                 // 0xed1d6
void SetGain(GainNode *node, const GainParams *params);             // 0xed1fc
int InitializeResonator(ResonatorNode *node);                       // 0xed2ff
void SetResonator(ResonatorNode *node, const ResonatorParams *params); // 0xed32f
int InitializeFir(FirNode *node);                                   // 0xed426: a highpass or bandpass
void SetFirBandpass(FirNode *node, const FirBandParams *params);    // 0xed451
void SetFirHighpass(FirNode *node, const FirCutoffParams *params);  // 0xed499
int InitializeFirLowpass(FirNode *node);                            // 0xed50e
void SetFirLowpass(FirNode *node, const FirCutoffParams *params);   // 0xed539
int InitializeOnePole(OnePoleNode *node);                           // 0xed5b0
void SetOnePole(OnePoleNode *node, const OnePoleParams *params);    // 0xed5d6
void ClearFirHistory(FirFilter *filter);                            // 0xee8a2
void DesignFir(FirFilter *filter, int kind);                        // 0xee94f

// ---- EaSoundMixerMath.size.cpp ----
// The results are double because the original returns them unrounded in st(0).
double Cosine(float angle);           // 0xecb21
double Sine(float angle);             // 0xecb9d
double SqrtOfOnePlus(float x);        // 0xee839
int IntegerSqrt(int value);           // 0xefda1
int PrimeDelay(int rate, int ms);     // 0xefdb9
int DelayLength(int rate, int delay); // 0xee81f
int RoundToInt(float value);          // to the nearest, halves to even

} // namespace isnd
