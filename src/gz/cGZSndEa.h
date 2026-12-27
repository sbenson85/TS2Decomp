#pragma once
// cGZSndEa: the engine's sound object (class 0xa99b181a), a data source played through EA's iSND mixer as a packet player
// (audio/EaSoundMixer.h). cGZSndEa3d (gz/cGZSndEa3d.h) adds a place in the world. RVAs 1.18.0.187; /O1.
//
// A short sound is loaded whole: one packet, submitted again each time it ends when the sound loops. A long one is
// streamed: Update, which the sound system calls every 20 ms while the sound plays, keeps a queue of loaded packets filled
// from the data source and up to eight of them submitted. The mixer hands a packet back once it has played it.
//
// Every sound comes from the factories (0xb12bcd here, 0xb12bb4 for the 3D one), which are hooked, so every sound carries
// our vtables and the slots need no hooks of their own.
#include "audio/AudioInterfaces.h" // cIGZSndUpdateTarget
#include "audio/EaSoundMixer.h"
#include "gz/cGZSndEaRenderer.h"
#include "gz/cGZSndSys.h"
#include "gz/cIGZSnd.h"
#include "gz/cIGZSndFaces.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZCriticalSection.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"

#include <bitset>
#include <cstddef>
#include <cstdint>
#include <list>
#include <unordered_map>
#include <vector>

// A block of samples on its way to the mixer, counted by the sound's two lists. Blocks of the two usual sizes come from
// pools shared by all sounds.
class cGZSndEaPacket : public cIGZUnknown {
public:
    cGZSndEaPacket();                                       // 0xb15ec3
    cGZSndEaPacket(const cGZSndEaPacket &) = delete;
    cGZSndEaPacket &operator=(const cGZSndEaPacket &) = delete;

    bool QueryInterface(uint32_t iid, void **out) override; // folded 0x237da7
    uint32_t AddRef() override;                             // folded 0x1b914d
    uint32_t Release() override;                            // 0xb1602d
    virtual ~cGZSndEaPacket();                              // 0xb15edd; deleting 0xb15ee8 (slot 3)

    // 0xb16052: makes room for so many bytes; what is there is kept when it is large enough. False without memory.
    bool SetSize(uint32_t size);
    uint8_t *Data() const { return mData; }
    uint32_t Size() const { return mSize; }
    // Where a stereo packet's right channel goes when the two are taken apart: the second half of the block.
    uint8_t *RightChannel() const { return mRightChannel; }

private:
    void Allocate(); // 0xb15f07
    void Free();     // 0xb15fb5

    volatile int32_t mRefCount = 0;   // +0x04
    uint8_t *mData = nullptr;         // +0x08
    uint8_t *mRightChannel = nullptr; // +0x0c
    uint32_t mCapacity = 0;           // +0x10
    uint32_t mSize = 0;               // +0x14
};
static_assert(sizeof(cGZSndEaPacket) == 0x18);

class cGZSndEa : public cIGZSnd,
                 public cIGZSndUpdateTarget,
                 public cIGZSndDataSourceHolder,
                 public cIGZSndEaEffects,
                 public cIGZSndGetElapsedTime,
                 public cIGZSndStreamed,
                 public gzsnd::cIGZSndCompletionNotification {
public:
    static constexpr uint32_t kFullVolume = 0x400; // also the pan's right end
    static constexpr uint32_t kCentre = 0x200;

    static cIGZSnd *__cdecl Create(); // 0xb12bcd: the factory

    cGZSndEa(); // 0xb13e57
    cGZSndEa(const cGZSndEa &) = delete;
    cGZSndEa &operator=(const cGZSndEa &) = delete;

    // ---- cIGZUnknown (every face) ----
    bool QueryInterface(uint32_t iid, void **out) override; // 0xb146c1
    uint32_t AddRef() override;                             // 0xb14128
    uint32_t Release() override;                            // 0xb14787

    // ---- cIGZSnd (+0) ----
    bool Init() override;                                                           // 3, 0xb142c5
    bool Shutdown() override;                                                       // 4, 0xb14a8d
    bool UnidentifiedSlot5(uint32_t, uint32_t, uint32_t, uint32_t) override { return false; } // 5 (folded 0x147110)
    bool Play(uint32_t volume, uint32_t looping, uint32_t mode) override;           // 6, 0xb145c4
    bool IsPlaying() override;                                                      // 7, 0xb14392
    bool Stop() override;                                                           // 8, 0xb14b10
    bool Finish() override;                                                         // 9, 0xb143d2
    bool UnidentifiedSlot10() override;                                             // 10 (folded 0x15e580): Stop
    uint32_t UnidentifiedSlot11() override { return 0; }                            // 11 (folded 0x6c6b0)
    uint32_t GetId() override { return mId; }                                       // 12
    void SetId(uint32_t id) override { mId = id; }                                  // 13
    bool Load() override;                                                           // 14, 0xb1445e
    bool Unload() override;                                                         // 15, 0xb14b32
    bool IsLoaded() override;                                                       // 16, 0xb1436b
    bool Pause(uint32_t unused) override;                                           // 17, 0xb14580
    bool Resume() override;                                                         // 18, 0xb14b90
    bool IsPaused() override;                                                       // 19, 0xb14387
    uint32_t GetVolume() override;                                                  // 20, 0xb14284
    bool SetVolume(uint32_t volume) override;                                       // 21, 0xb14a5f
    bool FadeTo(uint32_t from, uint32_t to, uint32_t ms, uint32_t unused) override; // 22, 0xb14169
    bool IsFading() override;                                                       // 23, 0xb14337
    uint32_t GetPan() override { return mPan; }                                     // 24
    bool SetPan(uint32_t pan) override;                                             // 25, 0xb148ca
    uint32_t UnidentifiedSlot26() override { return mPitch; }                       // 26: the pitch
    bool SetPitch(uint32_t pitch) override;                                         // 27, 0xb14888
    uint32_t UnidentifiedSlot28() override;                                         // 28, 0xb1427f: the sample rate
    bool UnidentifiedSlot29(uint32_t, uint32_t) override { return true; }           // 29 (folded 0x1477b0)
    bool UnidentifiedSlot30(uint32_t, uint32_t) override { return true; }           // 30 (folded 0x1477b0)
    uint32_t UnidentifiedSlot31() override { return mPriority; }                    // 31: the priority
    void UnidentifiedSlot32(uint32_t priority) override { mPriority = priority; }   // 32
    bool UnidentifiedSlot33(uint32_t name) override;                                // 33, 0xb148b6: sets the name
    bool UnidentifiedSlot34(int32_t *name) override;                                // 34, 0xb14266: copies the name out
    bool UnidentifiedSlot35(const char *file, uint32_t unused, uint32_t kind) override; // 35, 0xb14a16: as slot 36
    // 36, 0xb148f8: takes a sound file as the data source, by the class the sound system has for its extension.
    bool UnidentifiedSlot36(cIGZString *file, uint32_t kind) override;

    // ---- the class's own slots: what the setters keep, given to the voice that plays ----
    virtual ~cGZSndEa();                            // 37, 0xb14026; deleting 0xb140ee
    virtual void ApplySettings();                   // 38, 0xb14e2e: all of them
    virtual bool ApplyPitch(int32_t pitch);         // 39, 0xb14d05
    virtual bool ApplyPan(int32_t pan);             // 40, 0xb14d77
    virtual bool ApplyVolume(int32_t volume);       // 41, 0xb14dc8
    virtual bool ApplyFade(int32_t volume, int32_t ms); // 42, 0xb14c90
    virtual bool ApplyDryLevel(float level);        // 43, 0xb165a4
    virtual bool ApplyWetLevel(float level);        // 44, 0xb165e4
    virtual bool ApplyLowPass(uint32_t cutoff);     // 45, 0xb16627
    virtual bool ApplyHighPass(uint32_t cutoff);    // 46, 0xb16574
    virtual bool ApplyTempo(float tempo);           // 47, 0xb16657

    // ---- cIGZSndUpdateTarget (+4) ----
    void Update(uint32_t now) override; // 3, 0xb14bcb

    // ---- cIGZSndDataSourceHolder (+8) ----
    bool SetDataSource(cIGZUnknown *source, uint32_t kind) override; // 3, 0xb1481c
    cIGZUnknown *GetDataSource() override { return mSource.Get(); }  // 4

    // ---- cIGZSndEaEffects (+0xc) ----
    bool SetDryLevel(float level) override;                               // 3, 0xb1647c
    bool SetWetLevel(float level) override;                               // 4, 0xb164bd
    bool SetLowPass(uint32_t cutoff) override;                            // 5, 0xb164fe
    bool SetHighPass(uint32_t cutoff) override;                           // 6, 0xb16447
    bool UnidentifiedSlot7(float tempo) override;                         // 7, 0xb16533: sets the tempo
    bool AddFilterOfClass(uint32_t classId, uint32_t order) override;     // 8, 0xb16126
    bool AddFilter(cIGZUnknown *filter, uint32_t order) override;         // 9, 0xb16195
    bool RemoveFilter(uint32_t order) override;                           // 10, 0xb163b0
    bool GetFilter(uint32_t order, uint32_t iid, void **out) override;    // 11, 0xb16321

    // ---- cIGZSndGetElapsedTime (+0x10) ----
    bool GetElapsedTime(uint32_t *elapsed) override; // 3, 0xb141e1: ms

    // ---- cIGZSndStreamed (+0x14) ----
    void UnidentifiedSlot3(uint32_t size) override { mStreamPacketSize = size; } // 3 (folded 0x1cdbb8)
    void UnidentifiedSlot4(float count) override;                                // 4, 0xb147e2: packets loaded ahead

    // ---- cIGZSndCompletionNotification (+0x18) ----
    bool SetCompletionFunction(cIGZSndCompletionFunctionObject *function) override; // 3, 0xb147f1
    bool ClearCompletionFunction() override;                                        // 4, 0xb14b15: false all the same
    uint32_t UnidentifiedSlot5() override { return 0; }                             // 5 (folded 0x6c6b0)

    // The two services the sounds share, held while any sound is initialised. (The original's are the statics 0x10fac40,
    // 0x10fac48 and 0x10fac4c, which nothing but this class uses.)
    struct SharedServices {
        int32_t users = 0;
        cRZAutoRefCount<cIGZSndSys> system;
        cRZAutoRefCount<cIGZSndRenderer> renderer;

        bool Acquire(); // 0xb153b8
        void Release(); // 0xb15420
    };
    static SharedServices &Services();

protected:
    enum Flag { kLooping, kPlaying, kLoaded, kStopAfterFade, kInitialized, kEndOfData, kFlags };
    enum SourceKind : uint32_t { kStreamed = 1, kWhole = 2 };

    bool IsLooping() const { return mFlags.test(kLooping); }     // 0xb14379
    bool IsStreamed() const { return mSourceKind == kStreamed; } // 0xb143c7

    // The mixer's side of the sound, zero until Init asks the mixer for its defaults.
    isnd::PacketControls mControls{};     // +0x1c
    isnd::PacketFormat mPacketFormat{};   // +0x34
    isnd::PacketSound mPacketSound{};     // +0x38
    int mPlayer = -1;                     // +0xa0
    int mVoice = -1;                      // +0xa4: the voice's id; an error of the mixer's when there is none
    uint32_t mId = 0;                     // +0xa8
    gzsnd::SndDataFormat mSourceFormat{}; // +0xac
    uint32_t mBytesPerFrame = 0;          // +0xc0
    uint32_t mFramesPlayed = 0;           // +0xc4 (DEVIATION(init): 0xb13e57 leaves it; CreatePlayer sets it)

    using PacketRef = cRZAutoRefCount<cGZSndEaPacket>;
    cRZCriticalSection mPacketLock;       // +0xc8: of the two lists
    std::vector<char> mPlayerMemory;      // +0xd0
    std::list<PacketRef> mLoadedPackets;  // +0xdc: the one packet of a sound that is not streamed stays here
    std::list<PacketRef> mSubmittedPackets; // +0xe4: the mixer has them
    // UNKNOWN: not set by the constructor (0xb13e57), and no function of the two classes uses it.
    uint32_t mUnidentifiedEc = 0;         // +0xec
    int32_t mSubmittedCount = 0;          // +0xf0
    // UNKNOWN: 0 from the constructor on; no function of the two classes uses it.
    uint32_t mUnidentifiedF4 = 0;         // +0xf4
    int32_t mLoadedCount = 0;             // +0xf8
    int32_t mMaxLoaded = 16;              // +0xfc: a streamed sound loads ahead up to so many packets
    cRZAutoRefCount<gzsnd::cIGZSndDataSource> mSource; // +0x100
    uint32_t mSourceKind = kWhole;        // +0x104: SourceKind
    uint32_t mPlayMode = 0;               // +0x108: Play's last one; nothing reads it
    volatile int32_t mRefCount = 0;       // +0x10c
    int32_t mPauseCount = 0;              // +0x110
    cRZString mName;                      // +0x114
    std::bitset<kFlags> mFlags;           // +0x134
    uint32_t mStreamPacketSize = 0x8000;  // +0x138
    // UNKNOWN: not set by the constructor (0xb13e57), and no function of the two classes uses it.
    uint32_t mUnidentified13c = 0;        // +0x13c
    uint32_t mPitch = 0;                  // +0x140
    uint32_t mVolume = 0;                 // +0x144
    uint32_t mPan = 0;                    // +0x148
    uint32_t mPriority = 0;               // +0x14c
    uint32_t mFadeEnd = 0;                // +0x150: by clock()
    // +0x154: counted by hand. ORIGINAL-BUG: 0xb14026 does not release it, so an owner that never clears it leaves one
    // reference on the function's object behind.
    cIGZSndCompletionFunctionObject *mCompletionFunction = nullptr;
    alignas(8) cRZStopwatch mSinceProgress; // +0x158: since mFramesPlayed changed last, in microseconds
    using FilterMap = std::unordered_map<uint32_t, cRZAutoRefCount<cIGZSndEaFilter>>;
    FilterMap mFilters;                   // +0x170: by their order
    cRZCriticalSection mFilterLock;       // +0x190
    float mDryLevel = 1.0f;               // +0x198
    float mWetLevel = 0;                  // +0x19c
    uint32_t mLowPass = 0xffff;           // +0x1a0
    uint32_t mHighPass = 0;               // +0x1a4
    float mTempo = 1.0f;                  // +0x1a8

private:
    friend struct cGZSndEaLayout;
    struct FilterNode;

    bool IsReservedOrder(uint32_t order) const; // 0xb16694

    bool SetFormat(const gzsnd::SndDataFormat &format); // 0xb1536c
    bool CreatePlayer();                                // 0xb14ec9
    bool ReleasePlayer();                               // 0xb15038
    bool LoadPacket();                                  // 0xb1507e
    bool SubmitNextPacket();                            // 0xb1543b
    bool ClearPackets();                                // 0xb15267
    void PreparePacket(cGZSndEaPacket &packet);         // 0xb15204
    void OnFramesPlayed(int frames);                    // 0xb14110
    void OnPacketReleased(const uint8_t *samples);      // 0xb152f4

    // What the mixer calls, with the sound as the context.
    static void __cdecl PacketReleased(const uint8_t *samples, void *sound); // 0xb1456d
    static void __cdecl FramesPlayed(int player, int frames, void *sound);   // 0xb141d3
};
static_assert(sizeof(cGZSndEa) == 0x1b0);
