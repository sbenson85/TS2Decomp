#pragma once
// cTSAudioSoundStitcherManager (COM class 0xef73718f, a service of the audio system): the bands. The sounds an object plays in
// a band come one after the other without a gap and in time with the other players'. Which sounds are a band's, and how many
// can play in it, the "Stitchers" text of the "StitcherManager" property set tells: "prefix,count,prefix,count,...". A last
// stitcher takes every other sound.
//
// Sounds that go to a stitcher come as the event kStitcherStart (cEMStitcherModifier) through the sound system, which also
// updates the stitchers. 0x2c bytes, /O1. RVAs are 1.18.0.187; docs/subsystems/audio.md.
//
// Faces (RTTI order): +0 cITSAudioSoundStitcherManager (vtable 0xdabaa8, 5 slots), +4 cIGZSndEventHandler (0xdabac0), +8
// cIGZSndUpdateTarget (0xdabad4), +0xc cIGZMessageTarget2 (0xdabae8), +0x10 cRZUnknown (0xdabafc, 6 slots).
#include "audio/AudioInterfaces.h"
#include "audio/cTSAudioSoundStitcher.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "rz/cRZRefCount.h"

#include <cstddef>
#include <cstdint>
#include <list>

class cIGZSndSys;
class cITSAudioEvent;

class cITSAudioSoundStitcherManager : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x0f737196;
    virtual bool Init() = 0;     // 3
    virtual bool Shutdown() = 0; // 4
};

class cTSAudioSoundStitcherManager : public cITSAudioSoundStitcherManager,
                                     public cIGZSndEventHandler,
                                     public cIGZSndUpdateTarget,
                                     public cIGZMessageTarget2,
                                     public cRZUnknown {
public:
    static constexpr uint32_t kEventHandlerIid = 0xbb523bb2;

    cTSAudioSoundStitcherManager();                    // 0x232f11
    ~cTSAudioSoundStitcherManager() noexcept override; // 0x232fc3; deleting 0x233044
    static cTSAudioSoundStitcherManager *__cdecl Create(); // 0x2332ee

    // ---- cIGZUnknown (every face) ----
    bool QueryInterface(uint32_t riid, void **out) override; // 0x233698
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }
    uint32_t Release() override { return cRZUnknown::Release(); }

    bool Init() override;                          // 0x233326: false without the property set or a sound system
    bool Shutdown() override;                      // 0x233728
    bool HandleEvent(cIGZUnknown *event) override; // 0x233111: only the start of a sound is handled for all
    void Update(uint32_t now) override;            // 0x233820
    bool DoMessage(void *message) override;        // 0x2331be: false

    void ClearStitchers();                    // 0x233098
    void StopAllSounds();                     // 0x233784: at once on the sound system's thread, else through an event
    void StopAllStitchers();                  // 0x2338ca
    bool StopSound(uint32_t object);          // 0x23392b: in every stitcher
    bool StartSound(cITSAudioEvent *event);   // 0x233840: in the first stitcher that takes it

    // +0x00 to +0x0f: the four faces; +0x10: cRZUnknown
    cRZAutoRefCount<cIGZSndSys> mSoundSystem;                    // +0x18 from Init to Shutdown
    std::list<cRZAutoRefCount<cTSAudioSoundStitcher>> mStitchers; // +0x1c
    MessageIdSet mMessageIds;                                    // +0x24
};
static_assert(sizeof(cTSAudioSoundStitcherManager) == 0x2c, "new 0x2c in Create");
static_assert(offsetof(cTSAudioSoundStitcherManager, mSoundSystem) == 0x18);
static_assert(offsetof(cTSAudioSoundStitcherManager, mStitchers) == 0x1c);
static_assert(offsetof(cTSAudioSoundStitcherManager, mMessageIds) == 0x24);
