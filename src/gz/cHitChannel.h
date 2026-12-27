#pragma once
// cHitChannel (RTTI name): the voice a HIT track player plays its patch on. 0x44 bytes, /O1 (cHitChannel.size.cpp). RVAs
// 1.18.0.187. Lane 261223t.
//
// The channel is a sound (cIGZSnd) around another one: mSound, made when it is first needed, of the sound manager's 2D or 3D
// class. What it plays is described by registers (gz/HitRegisters.h), kept as properties: its own set, then the patch's
// definition and the definition's parents. A changed register is handed on to the sound at once (OnRegisterChanged).
//
// Faces (RTTI order): cIGZSnd (vtable 0xe82164, 54 slots), +4 cIGZSnd3D (0xe82240, 17), +8 cIGZSndUpdateTarget (0xe82288, 4),
// +0xc cIGZSndRegisterSet (0xe8229c, 9), +0x10 cIGZSndViewUpdateTarget (0xe822c4, 4), +0x14 cIGZSndDataSourceHolder
// (0xe822d8, 5), +0x18 cIGZSndGetElapsedTime (0xe822f0, 4), +0x1c cIGZSndStreamed (0xe82304, 5).
//
// Made by cHitMan's slot 18 (0xb2d42c, still the game's), which calls the constructor 0xb31c80, and by the class factory
// 0xb2a2f6 (class 0x3b1ea5be): both hooked, so every channel has our tables.
#include "audio/AudioInterfaces.h" // cIGZSndUpdateTarget
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZSnd.h"
#include "gz/cIGZSndFaces.h"
#include "gz/cRZAutoRefCount.h"

#include <cstddef>
#include <cstdint>
#include <list>

class cIGZSndMgr;

class cHitChannel : public cIGZSnd,
                    public gzsnd::cIGZSnd3D,
                    public cIGZSndUpdateTarget,
                    public cIGZSndRegisterSet,
                    public cIGZSndViewUpdateTarget,
                    public cIGZSndDataSourceHolder,
                    public cIGZSndGetElapsedTime,
                    public cIGZSndStreamed {
public:
    static constexpr uint32_t kVTable = 0xe82164; // the game's primary table

    static cIGZSnd *__cdecl Create(); // 0xb2a2f6: the factory of class 0x3b1ea5be

    cHitChannel(); // 0xb31c80
    cHitChannel(const cHitChannel &) = delete;
    cHitChannel &operator=(const cHitChannel &) = delete;

    // ---- cIGZUnknown (every face) ----
    bool QueryInterface(uint32_t riid, void **out) override; // 0xb32945
    uint32_t AddRef() override { return ++mRefCount; }       // (folded 0x85c074)
    uint32_t Release() override;                             // 0xb32a01

    // ---- cIGZSnd (+0) ----
    bool Init() override { return true; }                                                // 3 (folded 0x144910)
    bool Shutdown() override;                                                            // 4, 0xb32f05: lets the sound go
    bool UnidentifiedSlot5(uint32_t a, uint32_t b, uint32_t c, uint32_t d) override;     // 5, 0xb3292f: Start
    bool Play(uint32_t volume, uint32_t mode, uint32_t c) override;                      // 6, 0xb3293a: Start
    bool IsPlaying() override;                                                           // 7, 0xb32869
    bool Stop() override;                                                                // 8, 0xb32f12
    bool Finish() override;                                                              // 9, 0xb32871
    bool UnidentifiedSlot10() override { return false; }                                 // 10 (folded 0x147480)
    uint32_t UnidentifiedSlot11() override { return 0; }                                 // 11 (folded 0x6c6b0)
    uint32_t GetId() override;                                                           // 12, 0xb32104: the sound's
    void SetId(uint32_t id) override;                                                    // 13, 0xb32bd7
    bool Load() override;                                                                // 14, 0xb32879
    bool Unload() override;                                                              // 15, 0xb32f1a
    bool IsLoaded() override;                                                            // 16, 0xb3284a
    bool Pause(uint32_t a) override;                                                     // 17, 0xb3291c
    bool Resume() override;                                                              // 18, 0xb32f29
    bool IsPaused() override;                                                            // 19, 0xb32859
    uint32_t GetVolume() override;                                                       // 20, 0xb3232a
    bool SetVolume(uint32_t volume) override;                                            // 21, 0xb32eef
    bool FadeTo(uint32_t, uint32_t, uint32_t, uint32_t) override { return false; }       // 22 (folded 0x147110)
    bool IsFading() override { return false; }                                           // 23 (folded 0x147480)
    uint32_t GetPan() override;                                                          // 24, 0xb32142
    bool SetPan(uint32_t pan) override;                                                  // 25, 0xb32cfa
    uint32_t UnidentifiedSlot26() override;                                              // 26, 0xb320e3: the pitch
    bool SetPitch(uint32_t pitch) override;                                              // 27, 0xb32b63
    uint32_t UnidentifiedSlot28() override;                                              // 28, 0xb32133: the sound's
    bool UnidentifiedSlot29(uint32_t, uint32_t) override { return false; }               // 29 (folded 0x1474b0)
    bool UnidentifiedSlot30(uint32_t, uint32_t) override { return false; }               // 30 (folded 0x1474b0)
    uint32_t UnidentifiedSlot31() override { return 0; }                                 // 31 (folded 0x6c6b0)
    void UnidentifiedSlot32(uint32_t) override {}                                        // 32 (folded 0x300a0)
    bool UnidentifiedSlot33(uint32_t) override { return false; }                         // 33 (folded 0x18a7a0)
    bool UnidentifiedSlot34(int32_t *) override { return false; }                        // 34 (folded 0x18a7a0)
    bool UnidentifiedSlot35(const char *, uint32_t, uint32_t) override { return false; } // 35 (folded 0x1474a0)
    bool UnidentifiedSlot36(cIGZString *, uint32_t) override { return false; }           // 36 (folded 0x1474b0)
    // The class's own.
    virtual ~cHitChannel();                                              // 37: 0xb31d48; deleting 0xb31df6
    virtual cIGZSndUpdateTarget *AsUpdateTarget() { return this; }       // 38 (folded 0x3a4f40)
    virtual cIGZSndRegisterSet *GetRegisterSet() { return this; }        // 39 (folded 0x6e70ed)
    virtual bool Start();                                                // 40, 0xb328c6
    virtual bool StopSound();                                            // 41 (0xb32871, as Finish)
    virtual bool FinishSound();                                          // 42, 0xb328b7
    virtual bool IsSoundPlaying();                                       // 43, 0xb328a8
    virtual bool ApplyPitch();                                           // 44, 0xb32f6d
    virtual bool UpdateSound();                                          // 45, 0xb33037: the volume, and the pan or the place
    virtual bool UnidentifiedSlot46(uint32_t, uint32_t) { return true; } // 46 (folded 0x1477b0); nothing calls it
    virtual void SetExtent(float extent);                                // 47, 0xb32e15
    virtual void GetExtentLength(float *length);                         // 48, 0xb32288
    virtual bool SetDryLevel(float level);                               // 49, 0xb32be6
    virtual bool SetWetLevel(float level);                               // 50, 0xb32c34
    virtual bool SetLowPass(uint32_t cutoff);                            // 51, 0xb32c82
    virtual bool SetHighPass(uint32_t cutoff);                           // 52, 0xb32b91
    virtual bool SetUnidentifiedEffect(float value);                            // 53, 0xb32e58 (cIGZSndEaEffects slot 7)

    // ---- cIGZSnd3D (+4): the registers, whole numbers ----
    cIGZSnd *AsSnd() override { return this; }                                                   // 3 (folded 0x142700)
    void GetPosition(float *x, float *y, float *z) override;                                     // 4, 0xb32150
    bool SetPosition(float x, float y, float z) override;                                        // 5, 0xb32d10
    void UnidentifiedSlot6(float *a, float *b, float *c) override;                               // 6, 0xb322c3
    bool UnidentifiedSlot7(float a, float b, float c) override;                                  // 7, 0xb32ea6
    void UnidentifiedSlot8(float *x, float *y, float *z, float *a, float *b, float *c) override; // 8, 0xb31fc4: 4 and 6
    bool UnidentifiedSlot9(float x, float y, float z, float a, float b, float c) override;       // 9, 0xb32a53: 5 and 7
    void UnidentifiedSlot10(float *) override {}                                                 // 10 (folded 0x300a0)
    void GetMinDistance(float *distance) override;                                               // 11, 0xb32123
    bool SetMinDistance(float distance) override;                                                // 12, 0xb32ce1
    void GetMaxDistance(float *distance) override;                                               // 13, 0xb32113
    bool SetMaxDistance(float distance) override;                                                // 14, 0xb32cc8
    bool UnidentifiedSlot15(uint32_t flag) override;                                             // 15, 0xb32b79
    bool UnidentifiedSlot16() override;                                                          // 16, 0xb320f1

    // ---- cIGZSndUpdateTarget (+8) ----
    void Update(uint32_t) override {} // 3 (folded 0x300a0)

    // ---- cIGZSndRegisterSet (+0xc) ----
    bool SetRegister(uint32_t id, uint32_t value, bool quiet) override;   // 3, 0xb32db9
    uint32_t GetRegister(uint32_t id) override;                           // 4, 0xb32224
    void NotifyRegisterChanged(uint32_t id, bool quiet) override;         // 5, 0xb31e3d: the channel forgets its own value
    bool HasRegister(uint32_t id) override;                               // 6, 0xb32813: a value of its own
    bool SetRegisterFloat(uint32_t id, float value, bool quiet) override; // 7, 0xb32d59
    float GetRegisterFloat(uint32_t id) override;                         // 8, 0xb321b7

    // ---- cIGZSndViewUpdateTarget (+0x10) ----
    // 3 (folded 0x140fe0): the original only returns, with whatever was in eax; ours answers false, for the bool the
    // interface has.
    bool UpdateForView() override { return false; }

    // ---- cIGZSndDataSourceHolder (+0x14) ----
    bool SetDataSource(cIGZUnknown *source, uint32_t unused) override; // 3, 0xb32b52: for the sound's next use
    cIGZUnknown *GetDataSource() override;                             // 4, 0xb32095: the sound's

    // ---- cIGZSndGetElapsedTime (+0x18) ----
    bool GetElapsedTime(uint32_t *elapsed) override; // 3, 0xb3209d

    // ---- cIGZSndStreamed (+0x1c) ----
    void UnidentifiedSlot3(uint32_t value) override; // 3, 0xb32ad4
    void UnidentifiedSlot4(float value) override;    // 4, 0xb32b0f

private:
    friend struct cHitChannelAdapters;
    using PropertySetRef = cRZAutoRefCount<cIGZPropertySetUint32>;

    bool CreateSound();                        // 0xb31e70
    bool PrepareSound();                       // 0xb32f3a
    bool OnRegisterChanged(uint32_t property); // 0xb32338
    void CollectDefinitions();
    void ChangeExtent(uint32_t property);
    template <class Face> cRZAutoRefCount<Face> SoundFace();
    float GetRegisterAsFloat(uint32_t id) { return static_cast<float>(static_cast<int32_t>(GetRegister(id))); }
    void SetRegisterTruncated(uint32_t id, float value)
    {
        SetRegister(id, static_cast<uint32_t>(static_cast<int32_t>(value)), false);
    }

    int32_t mRefCount = 0;        // +0x20: compared as signed
    uint32_t mVolume = 0x400;     // +0x24: the last one given to the sound
    bool mUnused28 = false; // unused: +0x28 is cleared by the constructor and never read
    cRZAutoRefCount<cIGZSnd> mSound;                  // +0x2c: null until it is needed
    cRZAutoRefCount<cIGZSndDataSourceHolder> mHolder; // +0x30: its data source face
    cRZAutoRefCount<cIGZUnknown> mDataSource;         // +0x34: what it is to play
    cRZAutoRefCount<cIGZSndMgr> mSoundManager;        // +0x38
    std::list<PropertySetRef> mPropertySets;          // +0x3c: the channel's own, the definition, its parents

    static void CheckLayout();
};
static_assert(sizeof(cHitChannel) == 0x44);
