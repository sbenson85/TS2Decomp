#pragma once
// cHitTrackPlayer (RTTI name): one running HIT sound script (a "track"). 0xd8 bytes, /O1 (cHitTrackPlayer.size.cpp, the
// script interpreter in cHitTrackPlayerVM.size.cpp). RVAs 1.18.0.187. Lane 261223c.
//
// A track is a program for a small byte-code machine (ExecuteInstruction). Its registers are properties, looked up through
// ten property sets in turn: its own ([0]), the track's definition ([1]) and the definition's parents ([2] and on). The
// player is itself a sound (cIGZSnd): the sound system updates it every 20 ticks, each update runs the script up to its next
// wait. The script plays one patch at a time on the player's channel, whose registers a sound environment model computes
// from the player's, and starts other tracks as children.
//
// Faces (RTTI order): cIHitTrackPlayer (vtable 0xe82330, 34 slots), +4 cIGZSndRegisterSet (0xe823bc, 9), +8 cIGZSnd3D
// (0xe823e4, 17), +0xc cIGZSnd (0xe8242c, 37), +0x10 cIGZSndViewUpdateTarget (0xe824c4, 4), +0x14 cIGZSndUpdateTarget
// (0xe824d8, 4), +0x18 cIGZSndMultipleSources (0xe824ec, 8), +0x1c cIGZSndCompletionNotification (0xe82510, 6).
//
// Made by the factory 0xb2a39e (class 0xa3cd96cf, registered by cHitManCOMDirector), by cHitMan's slot 16 (0xb2d56f) and as
// the base part of cHitResource<cHitTrackPlayer> (audio/cHitResource.h), whose slots follow the player's: no slot can be added.
#include "audio/AudioInterfaces.h" // cIGZSndUpdateTarget
#include "game/owned.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZSnd.h"
#include "gz/cIGZSndFaces.h"
#include "gz/cIHit.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <vector>

class cIGZSndMgr;
class cIGZSndSys;

// 0xb2d9a8 (__cdecl): the property a register number stands for (gz/HitRegisters.h), 0 for none.
uint32_t __cdecl HitRegisterProperty(uint32_t number);

class cHitTrackPlayer : public cIHitTrackPlayer,
                        public cIGZSndRegisterSet,
                        public gzsnd::cIGZSnd3D,
                        public cIGZSnd,
                        public cIGZSndViewUpdateTarget,
                        public cIGZSndUpdateTarget,
                        public cIGZSndMultipleSources,
                        public gzsnd::cIGZSndCompletionNotification {
public:
    static constexpr uint32_t kVTable = 0xe82330; // the game's primary table

    cHitTrackPlayer();                    // 0xb334ef
    ~cHitTrackPlayer() noexcept override; // 0xb33672; deleting 0xb337c5
    cHitTrackPlayer(const cHitTrackPlayer &) = delete;
    // 0xb2ee6d: every member, for cHitResource<cHitTrackPlayer>::Clone. ORIGINAL-BUG: see there.
    cHitTrackPlayer &operator=(const cHitTrackPlayer &other);

    static cIGZSnd *__cdecl Create(); // 0xb2a39e
    // What cHitMan's slot 16 does (0xb2d56f): a new player's interface `riid`.
    static bool CreateTrackPlayer(uint32_t riid, void **out);

    // ---- cIGZUnknown (every face) ----
    bool QueryInterface(uint32_t riid, void **out) override; // 0xb366e2
    uint32_t AddRef() override;                              // 0xb337e7
    uint32_t Release() override;                             // 0xb367c0

    // ---- cIHitTrackPlayer (+0) ----
    cIGZSnd *AsSnd() override { return this; }                                               // 3 (folded 0x6e70ed; also cIGZSnd3D's 3)
    gzsnd::cIGZSnd3D *AsSnd3D() override { return this; }                                    // 4 (folded 0x3a4f40)
    cIGZSndMultipleSources *GetMultipleSourcesInterface() override;                          // 5, 0xb2f12b
    cIGZSndRegisterSet *GetRegisterSet() override { return this; }                           // 6 (folded 0x1c04e0)
    bool SetPropertySet(cIGZUnknown *definition) override;                                   // 7, 0xb36c69
    bool QueryPropertySet(uint32_t riid, void **out) override;                               // 8, 0xb35af9
    bool SetHitList(cIHitList *list) override;                                               // 9, 0xb36933
    bool QueryHitList(uint32_t riid, void **out) override;                                   // 10, 0xb359a2
    float GetLength() override;                                                              // 11, 0xb33932: seconds
    bool ClearRuntimeRegisters() override;                                                   // 12, 0xb36857
    void Update(uint32_t ticks) override;                                                    // 13, 0xb37232 (also cIGZSndUpdateTarget's 3)
    bool UnidentifiedSlot14(uint32_t, uint32_t, uint32_t, uint32_t) override { return false; } // 14 (folded 0x147110)
    bool Start() override;                                                                   // 15, 0xb3649c
    void SetFailed() override;                                                               // 16, 0xb368f4
    bool HasFailed() override { return mFailed; }                                            // 17 (folded 0x67ef80)
    bool SingleStep() override;                                                              // 18, 0xb3700c
    bool GetProgramCounter(const uint8_t **out) override;                                    // 19, 0xb339f8
    bool UnidentifiedSlot21(uint32_t, uint32_t, uint32_t) override { return false; }         // 21 (folded 0x1474a0)
    bool UnidentifiedSlot22(uint32_t, uint32_t, uint32_t) override { return false; }         // 22 (folded 0x1474a0)
    uint32_t GetRefCount() override { return mRefCount; }                                    // 23 (folded 0x229b60)
    void Advance(uint32_t ticks) override;                                                   // 24, 0xb35e2a
    bool UnidentifiedSlot25(uint32_t a, uint32_t b) override;                                // 25, 0xb35aec
    bool SetTrack(uint32_t id) override;                                                     // 26, 0xb36c08
    bool UnidentifiedSlot27(uint32_t, uint32_t) override { return false; }                   // 27 (folded 0x1474b0)
    bool FinishChannel() override;                                                           // 28, 0xb33861
    bool SetFxType(uint32_t type) override;                                                  // 29, 0xb308fb
    bool SetFxLevel(uint32_t level) override;                                                // 30, 0xb308e8
    bool SetPitchRegister(uint32_t pitch) override;                                          // 31, 0xb30932
    bool OnRegisterChanged(uint32_t property) override;                                      // 32, 0xb35b0f
    uint32_t QueryRegister(uint32_t id) override { return GetRegister(id); }                 // 33 (folded 0xb359c9)

    // ---- cIGZSndRegisterSet (+4) ----
    bool SetRegister(uint32_t id, uint32_t value, bool quiet) override;   // 3, 0xb36ad0
    uint32_t GetRegister(uint32_t id) override;                           // 4, 0xb35a81
    void NotifyRegisterChanged(uint32_t id, bool quiet) override;         // 5, 0xb338b0
    bool HasRegister(uint32_t id) override;                               // 6, 0xb36050
    bool SetRegisterFloat(uint32_t id, float value, bool quiet) override; // 7, 0xb3699d
    float GetRegisterFloat(uint32_t id) override;                         // 8, 0xb35a2a

    // ---- cIGZSnd3D (+8) ----
    void GetPosition(float *x, float *y, float *z) override;                                     // 4, 0xb359d1
    bool SetPosition(float x, float y, float z) override;                                        // 5, 0xb36947
    void UnidentifiedSlot6(float *, float *, float *) override {}                                // 6 (folded 0x377e0)
    bool UnidentifiedSlot7(float, float, float) override { return false; }                       // 7 (folded 0x1474a0)
    void UnidentifiedSlot8(float *, float *, float *, float *, float *, float *) override {}     // 8 (folded 0x147130)
    bool UnidentifiedSlot9(float, float, float, float, float, float) override { return false; }  // 9 (folded 0x147490)
    void UnidentifiedSlot10(float *) override {}                                                 // 10 (folded 0x300a0)
    void GetMinDistance(float *) override {}                                                     // 11 (folded 0x300a0)
    bool SetMinDistance(float) override { return false; }                                        // 12 (folded 0x18a7a0)
    void GetMaxDistance(float *) override {}                                                     // 13 (folded 0x300a0)
    bool SetMaxDistance(float) override { return false; }                                        // 14 (folded 0x18a7a0)
    bool UnidentifiedSlot15(uint32_t) override { return false; }                                 // 15 (folded 0x18a7a0)
    bool UnidentifiedSlot16() override { return false; }                                         // 16 (folded 0x147480)

    // ---- cIGZSnd (+0xc) ----
    bool Init() override { return true; }                                                // 3 (folded 0x144910)
    bool Shutdown() override;                                                            // 4, 0xb36e75
    bool UnidentifiedSlot5(uint32_t a, uint32_t b, uint32_t c, uint32_t d) override;     // 5, 0xb362d0: plays with four arguments
    bool Play(uint32_t volume, uint32_t mode, uint32_t c) override;                      // 6, 0xb3648b
    bool IsPlaying() override;                                                           // 7, 0xb3609b
    bool Stop() override;                                                                // 8, 0xb37037: fades out when it can
    bool Finish() override;                                                              // 9, 0xb360c8: at once
    bool UnidentifiedSlot10() override { return false; }                                 // 10 (folded 0x147480)
    uint32_t UnidentifiedSlot11() override { return 0; }                                 // 11 (folded 0x6c6b0)
    uint32_t GetId() override { return mId; }                                            // 12 (folded 0x1674b0)
    void SetId(uint32_t id) override { mId = id; }                                       // 13 (folded 0x20c6f0)
    bool Load() override;                                                                // 14, 0xb361d4
    bool Unload() override;                                                              // 15, 0xb37165
    bool IsLoaded() override;                                                            // 16, 0xb2f914
    bool Pause(uint32_t pauseChannel) override;                                          // 17, 0xb3625e
    bool Resume() override;                                                              // 18, 0xb37182
    bool IsPaused() override;                                                            // 19, 0xb2f91c
    uint32_t GetVolume() override;                                                       // 20, 0xb2f458
    bool SetVolume(uint32_t volume) override;                                            // 21, 0xb30958
    bool FadeTo(uint32_t, uint32_t, uint32_t, uint32_t) override { return false; }       // 22 (folded 0x147110)
    bool IsFading() override;                                                            // 23, 0xb2f904
    uint32_t GetPan() override;                                                          // 24, 0xb2f42f
    bool SetPan(uint32_t pan) override;                                                  // 25, 0xb3091f
    uint32_t UnidentifiedSlot26() override;                                              // 26, 0xb2f419: the pitch
    bool SetPitch(uint32_t pitch) override;                                              // 27, 0xb368fc
    uint32_t UnidentifiedSlot28() override;                                              // 28, 0xb2f424: the base pitch, always 0 here
    bool UnidentifiedSlot29(uint32_t, uint32_t) override { return false; }               // 29 (folded 0x1474b0)
    bool UnidentifiedSlot30(uint32_t, uint32_t) override { return false; }               // 30 (folded 0x1474b0)
    uint32_t UnidentifiedSlot31() override;                                              // 31, 0xb2f44d: the priority
    void UnidentifiedSlot32(uint32_t priority) override;                                 // 32, 0xb30945: sets the priority
    bool UnidentifiedSlot33(uint32_t name) override;                                     // 33, 0xb3090e: sets the name
    bool UnidentifiedSlot34(int32_t *name) override;                                     // 34 (folded 0x1aedba): copies the name out
    bool UnidentifiedSlot35(const char *, uint32_t, uint32_t) override { return false; } // 35 (folded 0x1474a0)
    bool UnidentifiedSlot36(cIGZString *, uint32_t) override { return false; }           // 36 (folded 0x1474b0)

    // ---- cIGZSndViewUpdateTarget (+0x10) ----
    bool UpdateForView() override; // 3, 0xb30991

    // ---- cIGZSndMultipleSources (+0x18) ----
    SourceIdSet GetSources() override;       // 3, 0xb3096b
    bool AddSource(uint32_t id) override;    // 4, 0xb33827
    bool RemoveSource(uint32_t id) override; // 5, 0xb36825
    bool ClearSources() override;            // 6, 0xb3680f
    bool UpdateSources() override;           // 7, 0xb375ae

    // ---- cIGZSndCompletionNotification (+0x1c) ----
    bool SetCompletionFunction(cIGZSndCompletionFunctionObject *function) override; // 3, 0xb368c9
    bool ClearCompletionFunction() override;                                        // 4, 0xb37148
    uint32_t UnidentifiedSlot5() override { return 0; }                             // 5 (folded 0x6c6b0)

private:
    friend struct cHitTrackPlayerAdapters;

    // ---- the script interpreter (cHitTrackPlayerVM.size.cpp) ----
    bool ExecuteInstruction(); // 0xb33a1b: the one at the program counter; false ends the track as failed
    uint32_t ReadByte() { return *mProgramCounter++; }
    uint32_t ReadWord();
    uint32_t ReadRegister() { return ValidRegister(ReadByte()); }
    uint32_t ReadRegisterValue() { return GetRegister(ReadRegister()); }
    uint32_t ValidRegister(int32_t number);   // 0xb3388b
    int32_t HighWordRegister(int32_t number); // 0xb35921
    int32_t GetSigned(uint32_t id) { return static_cast<int32_t>(GetRegister(id)); }
    void Store(uint32_t id, uint32_t value) { SetRegister(id, value, false); }
    bool StoreOrReport(uint32_t id, uint32_t value, const char *error);
    void ReportError(const char *text);
    void JumpTo(uint32_t offset) { mProgramCounter = mCodeBase + static_cast<int32_t>(offset); }
    void JumpIf(bool condition);
    void CallTo(const uint8_t *address);
    void WaitAndRepeat(uint32_t instructionSize);
    template <class Condition> void WaitUntil(Condition condition);
    void End();
    bool TakeOverSequenceGroup();
    void JoinSequenceGroupOrFinish();
    bool ReadSequenceGroupTrack();
    void ChooseHitList();
    void EditHitList(bool add);
    void ChooseSound();
    void IndexHitList();
    void ReadSourceParameter();
    void WriteSourceParameter();
    void WriteGlobal();
    void ReadGlobal();

    // ---- the flags the script's conditional jumps test ----
    void CompareValues(int32_t a, int32_t b); // 0xb36867
    void CompareFloats(float a, float b);     // 0xb3688d

    // ---- the channel ----
    bool PlayNote(uint32_t note);                      // 0xb3620b
    bool StopChannel();                                // 0xb361f4
    bool LoadPatch();                                  // 0xb37237
    bool ApplyPitch();                                 // 0xb373b0
    bool UpdateChannel();                              // 0xb375b9
    bool PlayTrack(uint32_t idLow, uint32_t idHigh);   // 0xb36ea5
    static double __cdecl Power(double base, int exponent); // 0xb334b6

    void AdvanceFade(uint32_t ticks);
    void SelectTarget();
    template <class AnyValue> void StoreInOwnAndChildren(uint32_t id, AnyValue value, uint32_t word, bool quiet);

    using PropertySetRef = cRZAutoRefCount<cIGZPropertySetUint32>;
    static constexpr size_t kPropertySetCount = 10;

    cRZString mName; // +0x20
    // Unused: +0x40 (a counted reference) and +0x44 are zeroed by the constructor, copied by operator=, and released by
    // the destructor (+0x40); nothing fills or acts on either.
    cRZAutoRefCount<cIGZUnknown> mUnused40;
    uint32_t mUnused44 = 0;
    uint32_t mId = 0;            // +0x48
    uint32_t mLoadCount = 0;     // +0x4c
    int32_t mWaitTicks = 0;      // +0x50: until the script goes on
    int32_t mNoteUpdates = 0;    // +0x54: until the note is stopped; 0 for no limit
    uint32_t mUnused58 = 0; // unused, as +0x60: zeroed by the constructor and only copied by operator=
    uint32_t mRefCount = 0;      // +0x5c
    uint32_t mUnused60 = 0;
    bool mRunning = false;       // +0x64
    uint32_t mPaused = 0;        // +0x68
    uint8_t mUnused6c = 0; // unused: neither written by the constructor (ours clears it) nor read
    uint32_t mPatch = 0;         // +0x70: the patch the channel was made for
    const uint8_t *mCodeBase = nullptr;       // +0x74
    const uint8_t *mProgramCounter = nullptr; // +0x78
    const uint8_t *mEntryPoint = nullptr;     // +0x7c
    const uint8_t *mLoopPoint = nullptr;      // +0x80
    std::list<const uint8_t *> mReturnStack;  // +0x84: the innermost call first
    cRZAutoRefCount<cIGZSndRegisterSet> mChannelRegisters; // +0x8c: the channel; null when no patch is loaded
    cRZAutoRefCount<cIGZSnd> mChannel;                     // +0x90: its cIGZSnd face
    cRZAutoRefCount<cIGZSndRegisterSet> mTarget;           // +0x94 (see SelectTarget)
    cRZAutoRefCount<cIHitSem> mEnvironmentModel;           // +0x98
    cRZAutoRefCount<cIHitMan> mHitMan;                     // +0x9c
    cRZAutoRefCount<cIGZSndSys> mSoundSystem;              // +0xa0
    cRZAutoRefCount<cIGZSndMgr> mSoundManager;             // +0xa4
    std::list<cRZAutoRefCount<cIGZSnd>> mChildren;         // +0xa8: the tracks this one started, oldest first
    bool mEqual = false;   // +0xb0
    bool mGreater = false; // +0xb1
    bool mLess = false;    // +0xb2
    std::vector<PropertySetRef> mPropertySets;    // +0xb4: always kPropertySetCount
    cRZAutoRefCount<cIHitList> mDefaultHitList;   // +0xc0
    cRZAutoRefCount<cIHitList> mHitList;          // +0xc4: the script's current one
    SourceIdSet mSourceIds;                       // +0xc8
    cIGZSndCompletionFunctionObject *mCompletionFunction = nullptr; // +0xd0: counted
    bool mFailed = false;         // +0xd4
    bool mStoppingByFade = false; // +0xd5: Finish when the fade is over

    static void CheckLayout();
};
static_assert(sizeof(cHitTrackPlayer) == 0xd8);

// The number of players alive (0x10faec4): only counted, never read.
TS2_OWNED_STATIC(int32_t, 10faec4);

// The callbacks KillTrack and StopTrack hand to cIGZSndSys::ForEachUpdateTarget: false (stop looking) once the player made
// from the resource `id` was found and finished (0xb35823) or stopped (0xb358a2).
bool __cdecl FinishTrackWithId(cIGZUnknown *target, uint32_t id, void *context);
bool __cdecl StopTrackWithId(cIGZUnknown *target, uint32_t id, void *context);
