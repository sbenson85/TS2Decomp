#pragma once
// cTSAudioEventModManager: receives the game's sound events (audio/cTSAudioSoundEvents.h) as messages, runs the
// modifiers (audio/cEventModifierBase.h) the event map names for the sound, and posts the event to the sound manager. The
// event map is the "events" property set: for each sound's name the names of its modifiers. A COM class (class id
// 0x0c0d3773, registered with the audio COM director). docs/subsystems/audio.md, "Sound events and their modifiers".
// RVAs are 1.18.0.187.
//
// Standalone shape (docs/standalone-shape.md): the factory is hooked; the constructor is called only by it, and the
// vtables (0xdaa5b0, +4 0xdaa5d4) are stored by the constructor and the destructor only, so every slot is ours in effect
// through it.
#include "audio/cEventModifierBase.h"
#include "audio/cTSAudioAmbienceProperties.h" // NameHash
#include "game/owned.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cGZSndSys.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

class cIGZMessage2;
class cRZString;

TS2_OWNED_STATIC(audioambience::NameHash, 10cc570); // "events", hashed at start-up

class cITSAudioEventModManager : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xec0d3755;
    virtual bool Init() = 0;     // 3
    virtual bool Shutdown() = 0; // 4
    // 5: false when `id` has a modifier already or is not below kEventModifierCount, or the modifier's Init failed.
    virtual bool AddModifier(uint32_t id, cITSAudioEventModifier *modifier) = 0;
    virtual bool RemoveModifier(uint32_t id) = 0;           // 6: false when there was none
    virtual ~cITSAudioEventModManager() noexcept = default; // 7
};

class cTSAudioEventModManager : public cITSAudioEventModManager, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kClassId = 0x0c0d3773;

    cTSAudioEventModManager();                    // 0x225ed3
    ~cTSAudioEventModManager() noexcept override; // 0x225f6d; deleting 0x226010
    cTSAudioEventModManager(const cTSAudioEventModManager &) = delete;
    cTSAudioEventModManager &operator=(const cTSAudioEventModManager &) = delete;

    static cTSAudioEventModManager *__cdecl Create(); // 0x226057

    // ---- cIGZUnknown (both faces) ----
    bool QueryInterface(uint32_t riid, void **out) override; // 0x226878
    uint32_t AddRef() override;                              // folded 0x145260
    uint32_t Release() override;                             // 0x22691d

    // ---- cITSAudioEventModManager ----
    bool Init() override;                                                     // 0x22608f
    bool Shutdown() override;                                                 // 0x226940
    bool AddModifier(uint32_t id, cITSAudioEventModifier *modifier) override; // 0x2268d3
    bool RemoveModifier(uint32_t id) override;                                // 0x226974

    // ---- cIGZMessageTarget2 (+4) ----
    bool DoMessage(void *message) override; // 0x22602f

    bool ModifyAndPost(cIGZMessage2 *message);           // 0x226efa: false when the message is not a sound event
    bool LoadEventMap();                                 // 0x2270a4: the "events" property set
    bool ReadEventMap(const cGZPersistResourceKey &key); // 0x2270d3
    void RemoveModifiers();                              // 0x2272e3
    // 0x2269ac: the ModifierBit of each name in "name,name,...", that of kUnknownModifier for a name that is none. The
    // text is used up.
    uint32_t ParseEventModifier(cRZString *names);

    cIGZMessageTarget2 *MessageTarget() { return this; }

    // +0x00 cITSAudioEventModManager, +0x04 cIGZMessageTarget2
    uint32_t mRefs = 0;                                              // 0x08
    cRZAutoRefCount<cIGZSndSys> mSoundSystem;                        // 0x0c Init to Shutdown; only held
    std::vector<cRZAutoRefCount<cITSAudioEventModifier>> mModifiers; // 0x10 by EventModifierId
    std::map<uint64_t, uint32_t> mEventMap;                          // 0x1c the modifiers' bits by the sound's music::IdOf
    MessageIdSet mMessageIds;                                        // 0x24
};
static_assert(sizeof(cTSAudioEventModManager) == 0x2c, "cTSAudioEventModManager size");
static_assert(offsetof(cTSAudioEventModManager, mRefs) == 0x08);
static_assert(offsetof(cTSAudioEventModManager, mSoundSystem) == 0x0c);
static_assert(offsetof(cTSAudioEventModManager, mModifiers) == 0x10);
static_assert(offsetof(cTSAudioEventModManager, mEventMap) == 0x1c);
static_assert(offsetof(cTSAudioEventModManager, mMessageIds) == 0x24);

struct cTSAudioEventModManagerAdapters {
    static cTSAudioEventModManager *__fastcall Construct(void *memory, void *edx); // 0x225ed3 (tests; not hooked)
};
