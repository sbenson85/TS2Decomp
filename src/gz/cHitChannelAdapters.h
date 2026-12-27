#pragma once
// cHitChannel's functions at the RVAs the game calls them by. Our constructor is hooked, so the game's tables are on no
// object; the slots are hooked too, as cHitTrackPlayer's are. `face` is the interface the slot belongs to, in ecx. The calls
// are qualified: they run this class's body, whatever table the object has.
#include "gz/cHitChannel.h"

struct cHitChannelAdapters {
    static cHitChannel *__fastcall Construct(void *memory, void *); // 0xb31c80
    static void __fastcall Destruct(cHitChannel *channel, void *); // 0xb31d48
    static cHitChannel *__fastcall DeletingDestructor(cHitChannel *channel, void *, uint32_t flags); // 0xb31df6

    static bool __fastcall QueryInterface(cHitChannel *face, void *, uint32_t riid, void **out); // 0xb32945
    static uint32_t __fastcall Release(cHitChannel *face, void *); // 0xb32a01
    static bool __fastcall Shutdown(cHitChannel *face, void *); // 0xb32f05
    static bool __fastcall UnidentifiedSlot5(cHitChannel *face, void *, uint32_t a, uint32_t b, uint32_t c, uint32_t d); // 0xb3292f
    static bool __fastcall Play(cHitChannel *face, void *, uint32_t volume, uint32_t mode, uint32_t c); // 0xb3293a
    static bool __fastcall IsPlaying(cHitChannel *face, void *); // 0xb32869
    static bool __fastcall Stop(cHitChannel *face, void *); // 0xb32f12
    static bool __fastcall Finish(cHitChannel *face, void *); // 0xb32871
    static uint32_t __fastcall GetId(cHitChannel *face, void *); // 0xb32104
    static void __fastcall SetId(cHitChannel *face, void *, uint32_t id); // 0xb32bd7
    static bool __fastcall Load(cHitChannel *face, void *); // 0xb32879
    static bool __fastcall Unload(cHitChannel *face, void *); // 0xb32f1a
    static bool __fastcall IsLoaded(cHitChannel *face, void *); // 0xb3284a
    static bool __fastcall Pause(cHitChannel *face, void *, uint32_t a); // 0xb3291c
    static bool __fastcall Resume(cHitChannel *face, void *); // 0xb32f29
    static bool __fastcall IsPaused(cHitChannel *face, void *); // 0xb32859
    static uint32_t __fastcall GetVolume(cHitChannel *face, void *); // 0xb3232a
    static bool __fastcall SetVolume(cHitChannel *face, void *, uint32_t volume); // 0xb32eef
    static uint32_t __fastcall GetPan(cHitChannel *face, void *); // 0xb32142
    static bool __fastcall SetPan(cHitChannel *face, void *, uint32_t pan); // 0xb32cfa
    static uint32_t __fastcall UnidentifiedSlot26(cHitChannel *face, void *); // 0xb320e3
    static bool __fastcall SetPitch(cHitChannel *face, void *, uint32_t pitch); // 0xb32b63
    static uint32_t __fastcall UnidentifiedSlot28(cHitChannel *face, void *); // 0xb32133
    static bool __fastcall Start(cHitChannel *face, void *); // 0xb328c6
    static bool __fastcall FinishSound(cHitChannel *face, void *); // 0xb328b7
    static bool __fastcall IsSoundPlaying(cHitChannel *face, void *); // 0xb328a8
    static bool __fastcall ApplyPitch(cHitChannel *face, void *); // 0xb32f6d
    static bool __fastcall UpdateSound(cHitChannel *face, void *); // 0xb33037
    static void __fastcall SetExtent(cHitChannel *face, void *, float extent); // 0xb32e15
    static void __fastcall GetExtentLength(cHitChannel *face, void *, float *length); // 0xb32288
    static bool __fastcall SetDryLevel(cHitChannel *face, void *, float level); // 0xb32be6
    static bool __fastcall SetWetLevel(cHitChannel *face, void *, float level); // 0xb32c34
    static bool __fastcall SetLowPass(cHitChannel *face, void *, uint32_t cutoff); // 0xb32c82
    static bool __fastcall SetHighPass(cHitChannel *face, void *, uint32_t cutoff); // 0xb32b91
    static bool __fastcall SetUnidentifiedEffect(cHitChannel *face, void *, float value); // 0xb32e58
    static void __fastcall GetPosition(gzsnd::cIGZSnd3D *face, void *, float *x, float *y, float *z); // 0xb32150
    static bool __fastcall SetPosition(gzsnd::cIGZSnd3D *face, void *, float x, float y, float z); // 0xb32d10
    static void __fastcall UnidentifiedSlot6(gzsnd::cIGZSnd3D *face, void *, float *a, float *b, float *c); // 0xb322c3
    static bool __fastcall UnidentifiedSlot7(gzsnd::cIGZSnd3D *face, void *, float a, float b, float c); // 0xb32ea6
    static void __fastcall UnidentifiedSlot8(gzsnd::cIGZSnd3D *face, void *, float *x, float *y, float *z, float *a, float *b, float *c); // 0xb31fc4
    static bool __fastcall UnidentifiedSlot9(gzsnd::cIGZSnd3D *face, void *, float x, float y, float z, float a, float b, float c); // 0xb32a53
    static void __fastcall GetMinDistance(gzsnd::cIGZSnd3D *face, void *, float *distance); // 0xb32123
    static bool __fastcall SetMinDistance(gzsnd::cIGZSnd3D *face, void *, float distance); // 0xb32ce1
    static void __fastcall GetMaxDistance(gzsnd::cIGZSnd3D *face, void *, float *distance); // 0xb32113
    static bool __fastcall SetMaxDistance(gzsnd::cIGZSnd3D *face, void *, float distance); // 0xb32cc8
    static bool __fastcall UnidentifiedSlot15(gzsnd::cIGZSnd3D *face, void *, uint32_t flag); // 0xb32b79
    static bool __fastcall UnidentifiedSlot16(gzsnd::cIGZSnd3D *face, void *); // 0xb320f1
    static bool __fastcall SetRegister(cIGZSndRegisterSet *face, void *, uint32_t id, uint32_t value, bool quiet); // 0xb32db9
    static uint32_t __fastcall GetRegister(cIGZSndRegisterSet *face, void *, uint32_t id); // 0xb32224
    static void __fastcall NotifyRegisterChanged(cIGZSndRegisterSet *face, void *, uint32_t id, bool quiet); // 0xb31e3d
    static bool __fastcall HasRegister(cIGZSndRegisterSet *face, void *, uint32_t id); // 0xb32813
    static bool __fastcall SetRegisterFloat(cIGZSndRegisterSet *face, void *, uint32_t id, float value, bool quiet); // 0xb32d59
    static float __fastcall GetRegisterFloat(cIGZSndRegisterSet *face, void *, uint32_t id); // 0xb321b7
    static bool __fastcall SetDataSource(cIGZSndDataSourceHolder *face, void *, cIGZUnknown *source, uint32_t unused); // 0xb32b52
    static cIGZUnknown *__fastcall GetDataSource(cIGZSndDataSourceHolder *face, void *); // 0xb32095
    static bool __fastcall GetElapsedTime(cIGZSndGetElapsedTime *face, void *, uint32_t *elapsed); // 0xb3209d
    static void __fastcall UnidentifiedSlot3(cIGZSndStreamed *face, void *, uint32_t value); // 0xb32ad4
    static void __fastcall UnidentifiedSlot4(cIGZSndStreamed *face, void *, float value); // 0xb32b0f
    static bool __fastcall CreateSound(cHitChannel *face, void *); // 0xb31e70
    static bool __fastcall PrepareSound(cHitChannel *face, void *); // 0xb32f3a
    static bool __fastcall OnRegisterChanged(cHitChannel *face, void *, uint32_t property); // 0xb32338
};
