#pragma once
// cTSAudioEventHandler: what the sound system gives the sound events to (audio/cTSAudioSoundEvents.h) once the event
// modifiers have named the sound; it starts and stops the sounds through the sound manager. It also lowers the other
// sounds for a while ("dipping") and tells the sounds the game's speed. A COM class (class id 0x1c45c26d, registered with
// the audio COM director). docs/subsystems/audio.md, "Sound events and their modifiers". RVAs are 1.18.0.187.
//
// Faces: +0 cIGZSndEventHandler (vtable 0xda8750), +4 cIGZMessageTarget2 (0xda8768), +8 cIGZInitShutdown (0xda877c).
// Standalone shape (docs/standalone-shape.md): the factory is hooked; the constructor is called only by it, and the
// vtables are stored by the constructor and the destructor only, so every slot is ours in effect through it.
#include "audio/AudioInterfaces.h"            // cIGZSndEventHandler
#include "audio/cTSAudioAmbienceProperties.h" // NameHash
#include "game/owned.h"
#include "gz/cGZSndMgr.h"
#include "gz/cGZSndSys.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"

#include <cstddef>
#include <cstdint>

class cITSAudioEvent;
class cRZString;

// The sounds that are commands, by the hashes of their names.
TS2_OWNED_STATIC(audioambience::NameHash, 10cc470); // "stopallsounds"
TS2_OWNED_STATIC(audioambience::NameHash, 10cc478); // "startmusicdipping"
TS2_OWNED_STATIC(audioambience::NameHash, 10cc480); // "stopmusicdipping"

class cIGZInitShutdown : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x89e51472;
    virtual bool Init() = 0;     // 3
    virtual bool Shutdown() = 0; // 4
};

class cTSAudioEventHandler : public cIGZSndEventHandler, public cIGZMessageTarget2, public cIGZInitShutdown {
public:
    static constexpr uint32_t kClassId = 0x1c45c26d;
    static constexpr uint32_t kHandlerIid = 0xbb523bb2; // cIGZSndEventHandler

    cTSAudioEventHandler();                   // 0x212eb1
    virtual ~cTSAudioEventHandler() noexcept; // 0x212f56; slot 4 of the first face, deleting 0x212fe8
    cTSAudioEventHandler(const cTSAudioEventHandler &) = delete;
    cTSAudioEventHandler &operator=(const cTSAudioEventHandler &) = delete;

    static cTSAudioEventHandler *__cdecl Create(); // 0x2136d9

    // ---- cIGZUnknown (every face) ----
    bool QueryInterface(uint32_t riid, void **out) override; // 0x2137aa
    uint32_t AddRef() override;                              // folded 0x15e520
    uint32_t Release() override;                             // folded 0x213a7f

    bool HandleEvent(cIGZUnknown *event) override; // 0x213007
    bool DoMessage(void *message) override;        // 0x213600: the game's speed has changed; never handled (false)
    bool Init() override;                          // 0x213711: false without the sound system or the sound library
    bool Shutdown() override;                      // 0x213aaa

    bool LoadTuning(); // 0x21380d: the "EventHandler" property set; false when it could not be loaded

    cIGZMessageTarget2 *MessageTarget() { return this; }

    // +0x00 .. +0x0b: the three faces
    uint32_t mRefs = 0;                           // 0x0c
    cRZAutoRefCount<cIGZSndSys> mSoundSystem;     // 0x10 Init to Shutdown
    cRZAutoRefCount<cIGZSndMgr> mSoundLibrary;    // 0x14 Init to Shutdown; only held
    cRZAutoRefCount<cIGZUnknown> mUnidentified18; // 0x18 never set
    cRZAutoRefCount<cIGZUnknown> mUnidentified1C; // 0x1c never set
    MessageIdSet mMessageIds;                     // 0x20
    // DEVIATION(init): 0x212eb1 leaves the next two as they were; Init sets them.
    bool mNormalSpeed = false;                    // 0x28 footsteps are heard at this speed only,
    bool mFootstepsEnabled = false;               // 0x29 and while this is set (off at the lowest performance level)
    float mVoiceDippingVolume = 0.5f;             // 0x2c
    float mSfxDippingVolume = 0.5f;               // 0x30
    float mMusicDippingVolume = 0.1f;             // 0x34
    float mDippingStartTime = 0.5f;               // 0x38 seconds
    float mDippingStopTime = 5.0f;                // 0x3c

private:
    bool OnSoundEvent(cITSAudioEvent &event);
    void StartSound(cITSAudioEvent &event, const cRZString &name, audioambience::NameHash hash, uint32_t instance,
                    uint32_t objectId);
    void StartDipping();
    void StopDipping();
};
static_assert(sizeof(cTSAudioEventHandler) == 0x40, "cTSAudioEventHandler size");
static_assert(offsetof(cTSAudioEventHandler, mRefs) == 0x0c);
static_assert(offsetof(cTSAudioEventHandler, mSoundSystem) == 0x10);
static_assert(offsetof(cTSAudioEventHandler, mMessageIds) == 0x20);
static_assert(offsetof(cTSAudioEventHandler, mNormalSpeed) == 0x28);
static_assert(offsetof(cTSAudioEventHandler, mVoiceDippingVolume) == 0x2c);
static_assert(offsetof(cTSAudioEventHandler, mDippingStopTime) == 0x3c);

struct cTSAudioEventHandlerAdapters {
    static cTSAudioEventHandler *__fastcall Construct(void *memory, void *edx); // 0x212eb1 (tests; not hooked)
};
