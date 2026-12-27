#pragma once
// cTSAudioResourceSoundPlaylist: a sound playlist (a "hit list") kept as a resource. Made by cTSAudioResourceFactory for the
// type 0x7b1acfcd. 0x60 bytes, /O1. RVAs are 1.18.0.187; docs/subsystems/audio.md.
//
// The record: a version word, the number of sounds (not looked at when read: the record's size gives it) and the sound ids,
// each its instance and resource words. Version 1 has the instances alone.
//
// Faces (RTTI order): cTSAudioSoundPlaylist's +0 (vtable 0xdadc94, 6 slots) and +8 (0xdadcb0, 15 slots), +0x48
// cIGZPersistResource (0xdadcf0, 12 slots), +0x4c cITSAudioResource (0xdadd24, 6 slots).
#include "audio/cITSAudioResource.h"
#include "audio/cTSAudioSoundPlaylist.h"
#include "gz/cIGZPersistResource.h"

#include <cstddef>
#include <cstdint>

class cTSAudioResourceSoundPlaylist : public cTSAudioSoundPlaylist, public cIGZPersistResource, public cITSAudioResource {
public:
    static constexpr uint32_t kType = 0x7b1acfcd;

    cTSAudioResourceSoundPlaylist();           // 0x242edd
    ~cTSAudioResourceSoundPlaylist() override; // 0x242f26; deleting 0x242f46

    // ---- cIGZUnknown (every face) ----
    bool QueryInterface(uint32_t riid, void **out) override; // 0x242f85
    uint32_t AddRef() override { return cTSAudioSoundPlaylist::AddRef(); }
    uint32_t Release() override { return cTSAudioSoundPlaylist::Release(); }

    // ---- cIGZPersistResource; SetKey is cITSAudioResource's too ----
    cGZPersistResourceKey GetKey() override { return mKey; }                                 // folded 0x242036
    bool SetKey(const cGZPersistResourceKey &key) override { mKey = key; return true; }      // folded 0x242862
    uint32_t GetType() override { return mKey.type; }                                        // folded 0x46390
    uint32_t GetGroup() override { return mKey.group; }                                      // folded 0x145770
    uint32_t GetInstance() override { return mKey.instance; }                                // folded 0x149cf0
    bool SetType(uint32_t type) override { mKey.type = type; return true; }                  // folded 0x1eefc0
    bool SetGroup(uint32_t group) override { mKey.group = group; return true; }              // folded 0x1eeb70
    bool SetInstance(uint32_t instance) override { mKey.instance = instance; return true; }  // folded 0x1eec40
    uint32_t GetRefCount() override { return RefCount(); }                                   // folded 0x147a30

    // ---- cITSAudioResource ----
    bool Read(cIGZIStream *stream, uint32_t a, uint32_t b) override;  // 0x242fda: the sounds go behind the ones there
    bool Write(cIGZOStream *stream, uint32_t a, uint32_t b) override; // 0x243110

    cGZPersistResourceKey mKey{}; // +0x50
};
static_assert(sizeof(cTSAudioResourceSoundPlaylist) == 0x60, "new 0x60 in cTSAudioResourceFactory::CreateInstanceByType");
static_assert(offsetof(cTSAudioResourceSoundPlaylist, mKey) == 0x50);
