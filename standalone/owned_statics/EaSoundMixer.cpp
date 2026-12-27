// Owned statics of EA's iSND mixer (standalone/owned_statics/README.md): its state (audio/EaSoundMixerState.h) and the
// import slots only it uses (audio/EaSoundMixerImports.h). The values are the ones the library starts out with.
#include "audio/EaSoundMixerImports.h"
#include "audio/EaSoundMixerInternal.h"

#include <cstring>

#include <windows.h>

#include <mmsystem.h>

// ---- library ----
TS2_OWNED_STATIC(bool, 10feb08){};
TS2_OWNED_STATIC(uint8_t, 10feb09){};
TS2_OWNED_STATIC(isnd::LockFn, 108328c) = &isnd::DefaultEnterLock;
TS2_OWNED_STATIC(isnd::LockFn, 1083290) = &isnd::DefaultLeaveLock;
TS2_OWNED_STATIC(void *, 10febd4){};
TS2_OWNED_STATIC(void *, 10fe5fc){};
TS2_OWNED_STATIC(uint32_t, 10fe5a4){};
TS2_OWNED_STATIC(isnd::Heap *, 10feb74){};
TS2_OWNED_STATIC(char, 1083a18) = 'S';
TS2_OWNED_STATIC(uint32_t, 10feb10){};
TS2_OWNED_STATIC(uint8_t, 10feb0f){};
TS2_OWNED_STATIC(int8_t, 10feb0a){};
TS2_OWNED_STATIC(isnd::LibraryHook, 10feb14)[16]{};
TS2_OWNED_STATIC(uint8_t, 10feb0b){};
TS2_OWNED_STATIC(uint8_t, 10feb0e){};
TS2_OWNED_STATIC(isnd::LibraryHook, 10feb54)[isnd::kShutdownHooks]{};
TS2_OWNED_STATIC(isnd::ShutdownPlayerHook, 10feb60){};
TS2_OWNED_STATIC(isnd::LibraryHook, 10feb64){};
TS2_OWNED_STATIC(isnd::LibraryHook, 10feb68){};
TS2_OWNED_STATIC(isnd::TimedCallback *, 10fe59c){};
TS2_OWNED_STATIC(uint32_t, 10fe598){};
TS2_OWNED_STATIC(uint32_t, 10fe5a0){};
// ---- settings ----
TS2_OWNED_STATIC(isnd::Settings, 10fe9a0){};
TS2_OWNED_STATIC(isnd::Options, 10fea6c){};
TS2_OWNED_STATIC(int, 10febf4){};
TS2_OWNED_STATIC(int, 10fe99c){};
TS2_OWNED_STATIC(int, 10febf8){};
TS2_OWNED_STATIC(uint8_t, 10fe984)[isnd::kOutputModeCount]{};
TS2_OWNED_STATIC(uint8_t, 10fe5a8)[isnd::kOutputModeCount]{};
TS2_OWNED_STATIC(uint32_t, 1083294) = isnd::kOutputStereo;
TS2_OWNED_STATIC(float, 10fe594){};
TS2_OWNED_STATIC(float, 10fe990){};
TS2_OWNED_STATIC(float, 1083398) = 1.0f;
TS2_OWNED_STATIC(isnd::Deferred<uint32_t>, 10fe5b4)[isnd::kDeferredSettings]{};
TS2_OWNED_STATIC(isnd::Deferred<uint32_t>, 10fe5dc)[isnd::kDeferredSettings]{};
TS2_OWNED_STATIC(isnd::Deferred<uint32_t>, 10fe5d4){};
// ---- voices ----
TS2_OWNED_STATIC(int16_t, 10feb0c){};
TS2_OWNED_STATIC(isnd::Voice *, 10feb6c){};
TS2_OWNED_STATIC(isnd::VoicePlayer *, 10fe998){};
TS2_OWNED_STATIC(int16_t, 10ff8a8)[isnd::kMaxChannels]{};
TS2_OWNED_STATIC(int, 10ff8b4){};
TS2_OWNED_STATIC(void *, 10feb70){};
TS2_OWNED_STATIC(isnd::PacketPlayer *, 10fe904)[isnd::kMaxPacketPlayers]{};
TS2_OWNED_STATIC(int, 10fe600){};
TS2_OWNED_STATIC(isnd::PacketEvent, 10fe604)[isnd::kPacketEvents]{};
// ---- pan ----
TS2_OWNED_STATIC(int, 10febf0){};
TS2_OWNED_STATIC(float, 10febd8)[5]{};
TS2_OWNED_STATIC(uint8_t, 10febec){};
TS2_OWNED_STATIC(uint8_t *, 10febfc)[isnd::kMaxChannels]{};
TS2_OWNED_STATIC(uint8_t *, 10fec14){};
TS2_OWNED_STATIC(isnd::AzimuthRow, 10feb78)[isnd::kMaxChannels]{};
// ---- device ----
TS2_OWNED_STATIC(float, 10833a0) = 30.0f;
TS2_OWNED_STATIC(uint16_t, 10833a4) = 15;
TS2_OWNED_STATIC(uint16_t, 10833a8) = 1000;
TS2_OWNED_STATIC(float, 10833b0) = 15.0f;
TS2_OWNED_STATIC(float, 10833b4) = 0.1f;
TS2_OWNED_STATIC(uint32_t, 10833b8) = 10;
TS2_OWNED_STATIC(bool, 10fe994){};
TS2_OWNED_STATIC(bool, 10fe995){};
TS2_OWNED_STATIC(bool, 10fe996){};
TS2_OWNED_STATIC(int, 10fec18){};
TS2_OWNED_STATIC(uint8_t, 10fec1c){};
TS2_OWNED_STATIC(uint32_t, 10fec20){};
TS2_OWNED_STATIC(uint32_t, 10fec24){};
TS2_OWNED_STATIC(int, 10fec28){};
TS2_OWNED_STATIC(int, 10fec2c){};
TS2_OWNED_STATIC(uint32_t, 10fec30){};
TS2_OWNED_STATIC(IDirectSound *, 10fec38){};
TS2_OWNED_STATIC(IDirectSoundBuffer *, 10fec3c){};
TS2_OWNED_STATIC(IDirectSoundBuffer *, 10fec40){};
TS2_OWNED_STATIC(int, 10fec44){};
TS2_OWNED_STATIC(int, 10fec48){};
TS2_OWNED_STATIC(int, 10fec4c)[isnd::kOutputCounters]{};
TS2_OWNED_STATIC(void *, 10fec78){};
TS2_OWNED_STATIC(unsigned long, 10fec7c){};
TS2_OWNED_STATIC(int, 10fec80){};
TS2_OWNED_STATIC(isnd::LibraryHook, 10febc0){};
TS2_OWNED_STATIC(isnd::LibraryHook, 10febc4){};
// ---- mixer ----
TS2_OWNED_STATIC(isnd::MixerSetup, 10ff8b8){};
TS2_OWNED_STATIC(uint16_t, 10ff8c4){};
TS2_OWNED_STATIC(uint8_t, 10ff8c6){};
TS2_OWNED_STATIC(isnd::MixChannel *, 10ffac8){};
TS2_OWNED_STATIC(isnd::DecoderInitRow, 10ff8d0)[isnd::kDecoderFamilies]{};
TS2_OWNED_STATIC(isnd::DecoderSizeRow, 10ff930)[isnd::kDecoderFamilies]{};
TS2_OWNED_STATIC(float *, 10ff990)[isnd::kScratchBuffers]{};
TS2_OWNED_STATIC(float *, 10ff998)[isnd::kScratchBuffers]{};
TS2_OWNED_STATIC(float *, 10ff9a0)[isnd::kMaxChannels]{};
TS2_OWNED_STATIC(float *, 10ff9b8)[isnd::kMaxChannels]{};
TS2_OWNED_STATIC(void *, 10ff9d0){};
TS2_OWNED_STATIC(float, 10ff9d4)[isnd::kMaxChannels]{};
TS2_OWNED_STATIC(isnd::MixNode *, 10ff9f0)[isnd::kMaxChannels]{};
TS2_OWNED_STATIC(isnd::OnePoleNode *, 10ffa08)[isnd::kMaxChannels]{};
TS2_OWNED_STATIC(isnd::MixNode, 10ffa20)[isnd::kMaxChannels]{};
TS2_OWNED_STATIC(float, 10ffb08)[256]{};
TS2_OWNED_STATIC(isnd::MixAddKernelFn, 10ffacc){};
TS2_OWNED_STATIC(isnd::ConvertKernelFn, 10ffad0){};
TS2_OWNED_STATIC(isnd::CopyFn, 1083a80) = &std::memcpy;
TS2_OWNED_STATIC(isnd::AllocateFn, 10ffaf8){};
TS2_OWNED_STATIC(isnd::FreeFn, 10ffb00){};
TS2_OWNED_STATIC(uint32_t, 10ffafc){}; // runtime-null: InitialiseStatics() (standalone/static_init.h) asks the processor, as slot 765 does
TS2_OWNED_STATIC(bool, 10febc9){};
TS2_OWNED_STATIC(isnd::LibraryHook, 10ffad4){};
TS2_OWNED_STATIC(isnd::LibraryHook, 10ffadc){};
TS2_OWNED_STATIC(isnd::MixCallback, 10febcc){};
TS2_OWNED_STATIC(isnd::MixTapFn, 10ffad8){};
TS2_OWNED_STATIC(void *, 10feca0){};
TS2_OWNED_STATIC(int, 10feca4){};
TS2_OWNED_STATIC(uint8_t, 10feca8)[isnd::kMixTapBytes]{};
// ---- effect buses ----
TS2_OWNED_STATIC(int, 108339c) = 1;
TS2_OWNED_STATIC(int, 10fec98){};
TS2_OWNED_STATIC(float **, 10fec84){};
TS2_OWNED_STATIC(int *, 10ff8cc){};
TS2_OWNED_STATIC(float *, 10ff9ec){};
TS2_OWNED_STATIC(isnd::Effect **, 10fec8c){};
TS2_OWNED_STATIC(int, 10fec88){};
TS2_OWNED_STATIC(const isnd::EffectConnection *, 10fec90){};
TS2_OWNED_STATIC(const uint8_t *, 10fec94){};
TS2_OWNED_STATIC(isnd::EffectProcessorFn, 10ff8c8){};
TS2_OWNED_STATIC(uint32_t, 10ffae0)[isnd::kEffectTables]{};

// KERNEL32
TS2_OWNED_STATIC(void *, d9a2e8) = reinterpret_cast<void *>(::CreateThread);
// USER32
TS2_OWNED_STATIC(void *, d9a4ac) = reinterpret_cast<void *>(::GetForegroundWindow);
// WINMM
#pragma comment(lib, "winmm.lib")
TS2_OWNED_STATIC(void *, d9a63c) = reinterpret_cast<void *>(::timeEndPeriod);
TS2_OWNED_STATIC(void *, d9a648) = reinterpret_cast<void *>(::timeBeginPeriod);
TS2_OWNED_STATIC(void *, d9a64c) = reinterpret_cast<void *>(::timeGetTime);
