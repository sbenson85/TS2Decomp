#pragma once
// cTSAudioSoundStitcherInstance: one player of a band. To the sound manager it is a single endless sound: the instance is
// its data source, and the sounds the player is asked for are stitched together in it, one in each phrase. All phrases of a
// band are as long (cTSAudioSoundStitcher), so the players stay together whenever they come in. A phrase without a sound is
// silent.
//
// One player leads. The names of sounds that come in variants end in the variant and the part, "a_b": the others play the
// variant the leader's last sound was.
//
// 0x58 bytes, /O1. RVAs are 1.18.0.187; docs/subsystems/audio.md. Faces (RTTI order): +0 cIGZSndDataSource (vtable 0xdadefc,
// 17 slots), +4 cRZUnknown (0xdadf44, 6 slots).
#include "game/owned.h"
#include "gz/cIGZSndFaces.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZRefCount.h"

#include <cfloat>
#include <cstddef>
#include <cstdint>
#include <list>

class cITSAudioEvent;

TS2_OWNED_STATIC(char, 10cc780);     // the variant the leader's last sound was
TS2_OWNED_STATIC(uint32_t, 10cc784); // the object of the player that leads

class cTSAudioSoundStitcherInstance : public gzsnd::cIGZSndDataSource, public cRZUnknown {
public:
    static constexpr uint32_t kMaxQueuedEvents = 3;

    cTSAudioSoundStitcherInstance(uint32_t phraseMilliseconds, uint32_t samplesPerSecond, uint16_t channels,
                                  uint16_t bitsPerSample);           // 0x2440ac
    ~cTSAudioSoundStitcherInstance() noexcept override; // 0x244140; deleting 0x2441b7

    // ---- cIGZUnknown (both faces) ----
    bool QueryInterface(uint32_t riid, void **out) override; // 0x24479d
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }
    uint32_t Release() override { return cRZUnknown::Release(); }

    // ---- cIGZSndDataSource: always open, without an end; all but Read are folded bodies ----
    void SetStream(cIGZPersistDBSerialRecord *) override {}
    bool SetFileName(const char *) override { return false; }
    bool GetFileName(cIGZString *) override { return false; }
    bool Open() override { return true; }
    bool Close() override { return true; }
    bool IsOpen() override { return true; }
    uint32_t GetDataSize() override { return 0xffffffff; }
    uint32_t Read(void *out, uint32_t size) override; // 0x24490c
    bool Rewind() override { return false; }
    const gzsnd::SndDataFormat *GetFormat() override { return &mFormat; } // 0x2441e0
    bool IsSupported() override { return true; }
    bool SetSupported(bool) override { return true; }
    uint32_t GetPosition() override { return 0; }
    bool SetPosition(uint32_t) override { return false; }

    // ---- what the stitcher calls ----
    void SetLeader(uint32_t object) { ts2_rva_10cc784 = object; } // 0x244a23: for all players, whichever is asked
    bool Init();                            // 0x2441e4: starts the endless sound in the sound manager
    bool Shutdown();                        // 0x244a2f
    bool Start(uint32_t object);            // 0x244a5b: the object plays it from now on
    bool Stop();                            // 0x244baf
    void QueueEvent(cITSAudioEvent *event); // 0x2447c7: its sound comes after the ones that wait; the oldest beyond three go
    void Update(uint32_t now);              // 0x244c9b
    uint32_t GetPlayingObject() const { return mObject; } // folded 0x147d00
    bool IsPlaying() const { return mPlaying; }        // 0x244560

    // +0x00: the data source; +0x04: cRZUnknown
    uint32_t mPhraseMilliseconds;    // +0x0c
    uint32_t mPhraseBytes = 0;       // +0x10
    uint32_t mPhraseBytesLeft = 0;   // +0x14 of the phrase being read
    uint32_t mSoundInstance = 0;     // +0x18 the sound manager's id for it
    uint32_t mObject = 0;            // +0x1c who plays
    cRZAutoRefCount<gzsnd::cIGZSndDataSource> mSource; // +0x20 the sound of the phrase, null for silence
    gzsnd::SndDataFormat mFormat{};  // +0x24
    bool mInitialized = false;       // +0x38
    bool mPlaying = false;           // +0x39
    std::list<cRZAutoRefCount<cITSAudioEvent>> mEvents; // +0x3c what to play next
    // The seconds of the whole sound between which the player is heard; the ends of silence are far away.
    float mAudibleFrom = FLT_MAX; // +0x44
    float mAudibleTo = 0.0f;         // +0x48
    uint32_t mPhrasesRead = 0;       // +0x4c
    bool mAudible = false;           // +0x50 whether it is heard now
    cRZAutoRefCount<cIGZUnknown> mEmitter; // +0x54 the engine's sound; asked for its time

private:
    bool OpenNextSound(); // 0x244564
};
static_assert(sizeof(cTSAudioSoundStitcherInstance) == 0x58, "new 0x58 in cTSAudioSoundStitcher::StartSound");
static_assert(offsetof(cTSAudioSoundStitcherInstance, mPhraseMilliseconds) == 0x0c);
static_assert(offsetof(cTSAudioSoundStitcherInstance, mSource) == 0x20);
static_assert(offsetof(cTSAudioSoundStitcherInstance, mFormat) == 0x24);
static_assert(offsetof(cTSAudioSoundStitcherInstance, mInitialized) == 0x38);
static_assert(offsetof(cTSAudioSoundStitcherInstance, mEvents) == 0x3c);
static_assert(offsetof(cTSAudioSoundStitcherInstance, mAudibleFrom) == 0x44);
static_assert(offsetof(cTSAudioSoundStitcherInstance, mAudible) == 0x50);
static_assert(offsetof(cTSAudioSoundStitcherInstance, mEmitter) == 0x54);
