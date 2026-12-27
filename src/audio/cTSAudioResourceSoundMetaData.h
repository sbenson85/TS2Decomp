#pragma once
// cTSAudioResourceSoundMetaData: a sound's definition (volume, pitch, priority...), a property set kept as a resource. Made by
// cTSAudioResourceFactory for the type 0x0b9eb87e. 0x30 bytes, /O1. RVAs are 1.18.0.187; docs/subsystems/audio.md.
//
// Faces (RTTI order): +0 the uint32-keyed property set (vtable 0xdadb94, 15 slots), +0x18 cIGZPersistResource (0xdadbd4,
// 12 slots), +0x1c cITSAudioResource (0xdadc08, 6 slots).
#include "audio/cITSAudioResource.h"
#include "gz/cGZPropertySet.h"
#include "gz/cIGZPersistResource.h"

#include <cstddef>
#include <cstdint>

class cTSAudioResourceSoundMetaData : public cGZPropertySetUint32, public cIGZPersistResource, public cITSAudioResource {
public:
    static constexpr uint32_t kType = 0x0b9eb87e;

    cTSAudioResourceSoundMetaData();           // 0x241eea
    ~cTSAudioResourceSoundMetaData() override; // 0x241fb0; deleting 0x242007

    // ---- cIGZUnknown (every face) ----
    bool QueryInterface(uint32_t riid, void **out) override; // 0x2424fa
    uint32_t AddRef() override { return cGZPropertySetUint32::AddRef(); }
    uint32_t Release() override { return cGZPropertySetUint32::Release(); }

    // ---- cIGZPersistResource; SetKey is cITSAudioResource's too ----
    cGZPersistResourceKey GetKey() override { return mKey; }                                 // folded 0x242036
    bool SetKey(const cGZPersistResourceKey &key) override { mKey = key; return true; }      // folded 0x242862
    uint32_t GetType() override { return mKey.type; }                                        // folded 0x46390
    uint32_t GetGroup() override { return mKey.group; }                                      // folded 0x145770
    uint32_t GetInstance() override { return mKey.instance; }                                // folded 0x149cf0
    bool SetType(uint32_t type) override { mKey.type = type; return true; }                  // folded 0x1eefc0
    bool SetGroup(uint32_t group) override { mKey.group = group; return true; }              // folded 0x1eeb70
    bool SetInstance(uint32_t instance) override { mKey.instance = instance; return true; }  // folded 0x1eec40
    uint32_t GetRefCount() override { return mRefCount; }                                    // folded 0x242060

    // ---- cITSAudioResource ----
    bool Read(cIGZIStream *stream, uint32_t a, uint32_t b) override;  // 0x2427be: XML or binary, as the stream has it
    bool Write(cIGZOStream *stream, uint32_t a, uint32_t b) override; // 0x242e50: XML

    cGZPersistResourceKey mKey{}; // +0x20
};
static_assert(sizeof(cTSAudioResourceSoundMetaData) == 0x30, "new 0x30 in cTSAudioResourceFactory::CreateInstanceByType");
static_assert(offsetof(cTSAudioResourceSoundMetaData, mKey) == 0x20);
