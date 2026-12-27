#pragma once
// cHitTrackPlayer's functions at the RVAs the game calls them by: the slots the game's own tables hold (its
// cHitResource<cHitTrackPlayer> puts them over a player our constructor made) and the helpers. `face` is the interface the
// slot belongs to, in ecx. The calls are qualified: they run this class's body, whatever table the object has.
#include "gz/cHitTrackPlayer.h"

struct cHitTrackPlayerAdapters {
    using SourceIdSet = cIGZSndMultipleSources::SourceIdSet;

    static cHitTrackPlayer *__fastcall Construct(void *memory, void *); // 0xb334ef
    static void __fastcall Destruct(cHitTrackPlayer *player, void *); // 0xb33672
    static cHitTrackPlayer *__fastcall DeletingDestructor(cHitTrackPlayer *player, void *, uint32_t flags); // 0xb337c5
    // 0xb2d56f, cHitMan's slot 16 (cIHitMan, +0x1c): a new player, by the interface asked for.
    static bool __fastcall CreateTrackPlayer(cIHitMan *manager, void *, uint32_t riid, void **out);
    static double __cdecl Power(double base, int exponent); // 0xb334b6

    static bool __fastcall QueryInterface(cHitTrackPlayer *face, void *, uint32_t riid, void **out); // 0xb366e2
    static uint32_t __fastcall AddRef(cHitTrackPlayer *face, void *); // 0xb337e7
    static uint32_t __fastcall Release(cHitTrackPlayer *face, void *); // 0xb367c0
    static cIGZSndMultipleSources *__fastcall GetMultipleSourcesInterface(cHitTrackPlayer *face, void *); // 0xb2f12b
    static bool __fastcall SetPropertySet(cHitTrackPlayer *face, void *, cIGZUnknown *definition); // 0xb36c69
    static bool __fastcall QueryPropertySet(cHitTrackPlayer *face, void *, uint32_t riid, void **out); // 0xb35af9
    static bool __fastcall SetHitList(cHitTrackPlayer *face, void *, cIHitList *list); // 0xb36933
    static bool __fastcall QueryHitList(cHitTrackPlayer *face, void *, uint32_t riid, void **out); // 0xb359a2
    static float __fastcall GetLength(cHitTrackPlayer *face, void *); // 0xb33932
    static bool __fastcall ClearRuntimeRegisters(cHitTrackPlayer *face, void *); // 0xb36857
    static void __fastcall Update(cHitTrackPlayer *face, void *, uint32_t ticks); // 0xb37232
    static bool __fastcall Start(cHitTrackPlayer *face, void *); // 0xb3649c
    static void __fastcall SetFailed(cHitTrackPlayer *face, void *); // 0xb368f4
    static bool __fastcall SingleStep(cHitTrackPlayer *face, void *); // 0xb3700c
    static bool __fastcall GetProgramCounter(cHitTrackPlayer *face, void *, const uint8_t **out); // 0xb339f8
    static void __fastcall Advance(cHitTrackPlayer *face, void *, uint32_t ticks); // 0xb35e2a
    static bool __fastcall UnidentifiedSlot25(cHitTrackPlayer *face, void *, uint32_t a, uint32_t b); // 0xb35aec
    static bool __fastcall SetTrack(cHitTrackPlayer *face, void *, uint32_t id); // 0xb36c08
    static bool __fastcall FinishChannel(cHitTrackPlayer *face, void *); // 0xb33861
    static bool __fastcall SetFxType(cHitTrackPlayer *face, void *, uint32_t type); // 0xb308fb
    static bool __fastcall SetFxLevel(cHitTrackPlayer *face, void *, uint32_t level); // 0xb308e8
    static bool __fastcall SetPitchRegister(cHitTrackPlayer *face, void *, uint32_t pitch); // 0xb30932
    static bool __fastcall OnRegisterChanged(cHitTrackPlayer *face, void *, uint32_t property); // 0xb35b0f
    static bool __fastcall SetRegister(cIGZSndRegisterSet *face, void *, uint32_t id, uint32_t value, bool quiet); // 0xb36ad0
    static uint32_t __fastcall GetRegister(cIGZSndRegisterSet *face, void *, uint32_t id); // 0xb35a81
    static void __fastcall NotifyRegisterChanged(cIGZSndRegisterSet *face, void *, uint32_t id, bool quiet); // 0xb338b0
    static bool __fastcall HasRegister(cIGZSndRegisterSet *face, void *, uint32_t id); // 0xb36050
    static bool __fastcall SetRegisterFloat(cIGZSndRegisterSet *face, void *, uint32_t id, float value, bool quiet); // 0xb3699d
    static float __fastcall GetRegisterFloat(cIGZSndRegisterSet *face, void *, uint32_t id); // 0xb35a2a
    static void __fastcall GetPosition(gzsnd::cIGZSnd3D *face, void *, float *x, float *y, float *z); // 0xb359d1
    static bool __fastcall SetPosition(gzsnd::cIGZSnd3D *face, void *, float x, float y, float z); // 0xb36947
    static bool __fastcall Shutdown(cIGZSnd *face, void *); // 0xb36e75
    static bool __fastcall UnidentifiedSlot5(cIGZSnd *face, void *, uint32_t a, uint32_t b, uint32_t c, uint32_t d); // 0xb362d0
    static bool __fastcall Play(cIGZSnd *face, void *, uint32_t volume, uint32_t mode, uint32_t c); // 0xb3648b
    static bool __fastcall IsPlaying(cIGZSnd *face, void *); // 0xb3609b
    static bool __fastcall Stop(cIGZSnd *face, void *); // 0xb37037
    static bool __fastcall Finish(cIGZSnd *face, void *); // 0xb360c8
    static bool __fastcall Load(cIGZSnd *face, void *); // 0xb361d4
    static bool __fastcall Unload(cIGZSnd *face, void *); // 0xb37165
    static bool __fastcall IsLoaded(cIGZSnd *face, void *); // 0xb2f914
    static bool __fastcall Pause(cIGZSnd *face, void *, uint32_t pauseChannel); // 0xb3625e
    static bool __fastcall Resume(cIGZSnd *face, void *); // 0xb37182
    static bool __fastcall IsPaused(cIGZSnd *face, void *); // 0xb2f91c
    static uint32_t __fastcall GetVolume(cIGZSnd *face, void *); // 0xb2f458
    static bool __fastcall SetVolume(cIGZSnd *face, void *, uint32_t volume); // 0xb30958
    static bool __fastcall IsFading(cIGZSnd *face, void *); // 0xb2f904
    static uint32_t __fastcall GetPan(cIGZSnd *face, void *); // 0xb2f42f
    static bool __fastcall SetPan(cIGZSnd *face, void *, uint32_t pan); // 0xb3091f
    static uint32_t __fastcall UnidentifiedSlot26(cIGZSnd *face, void *); // 0xb2f419
    static bool __fastcall SetPitch(cIGZSnd *face, void *, uint32_t pitch); // 0xb368fc
    static uint32_t __fastcall UnidentifiedSlot28(cIGZSnd *face, void *); // 0xb2f424
    static uint32_t __fastcall UnidentifiedSlot31(cIGZSnd *face, void *); // 0xb2f44d
    static void __fastcall UnidentifiedSlot32(cIGZSnd *face, void *, uint32_t priority); // 0xb30945
    static bool __fastcall UnidentifiedSlot33(cIGZSnd *face, void *, uint32_t name); // 0xb3090e
    static bool __fastcall UpdateForView(cIGZSndViewUpdateTarget *face, void *); // 0xb30991
    static SourceIdSet *__fastcall GetSources(cIGZSndMultipleSources *face, void *, SourceIdSet *result); // 0xb3096b
    static bool __fastcall AddSource(cIGZSndMultipleSources *face, void *, uint32_t id); // 0xb33827
    static bool __fastcall RemoveSource(cIGZSndMultipleSources *face, void *, uint32_t id); // 0xb36825
    static bool __fastcall ClearSources(cIGZSndMultipleSources *face, void *); // 0xb3680f
    static bool __fastcall UpdateSources(cIGZSndMultipleSources *face, void *); // 0xb375ae
    static bool __fastcall SetCompletionFunction(gzsnd::cIGZSndCompletionNotification *face, void *, cIGZSndCompletionFunctionObject *function); // 0xb368c9
    static bool __fastcall ClearCompletionFunction(gzsnd::cIGZSndCompletionNotification *face, void *); // 0xb37148
    static bool __fastcall ExecuteInstruction(cHitTrackPlayer *face, void *); // 0xb33a1b
    static uint32_t __fastcall ValidRegister(cHitTrackPlayer *face, void *, int32_t number); // 0xb3388b
    static int32_t __fastcall HighWordRegister(cHitTrackPlayer *face, void *, int32_t number); // 0xb35921
    static void __fastcall CompareValues(cHitTrackPlayer *face, void *, int32_t a, int32_t b); // 0xb36867
    static void __fastcall CompareFloats(cHitTrackPlayer *face, void *, float a, float b); // 0xb3688d
    static bool __fastcall PlayNote(cHitTrackPlayer *face, void *, uint32_t note); // 0xb3620b
    static bool __fastcall StopChannel(cHitTrackPlayer *face, void *); // 0xb361f4
    static bool __fastcall LoadPatch(cHitTrackPlayer *face, void *); // 0xb37237
    static bool __fastcall ApplyPitch(cHitTrackPlayer *face, void *); // 0xb373b0
    static bool __fastcall UpdateChannel(cHitTrackPlayer *face, void *); // 0xb375b9
    static bool __fastcall PlayTrack(cHitTrackPlayer *face, void *, uint32_t idLow, uint32_t idHigh); // 0xb36ea5
};
