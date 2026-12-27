#pragma once
// cTSAudioResourceFactory (COM class 0xeea60a40): makes the audio system's resources, the sound playlists
// (cTSAudioResourceSoundPlaylist) and the sounds' definitions (cTSAudioResourceSoundMetaData), and reads and writes them
// (cITSAudioResource). The audio ini files name it for their record types (cTSAudioResourceManager::RegisterResourceFactories).
// 0xc bytes, /O1. RVAs are 1.18.0.187; docs/subsystems/audio.md.
//
// Faces (RTTI order): +0 cRZUnknown (vtable 0xdab434, 6 slots), +8 cIGZPersistResourceFactory (0xdab450, 7 slots).
#include "gz/cIGZPersistResourceFactory.h"
#include "rz/cRZRefCount.h"

#include <cstdint>

class cTSAudioResourceFactory : public cRZUnknown, public cIGZPersistResourceFactory {
public:
    static constexpr uint32_t kFactoryIid = 0xa56b8f17; // cIGZPersistResourceFactory

    cTSAudioResourceFactory();           // 0x22eabc
    ~cTSAudioResourceFactory() override; // 0x22eae2; deleting 0x22eaf4
    static cIGZPersistResourceFactory *__cdecl Create(); // 0x22ecd9

    bool QueryInterface(uint32_t riid, void **out) override; // 0x22ed1c
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }
    uint32_t Release() override { return cRZUnknown::Release(); }

    // 0x22eb13. ORIGINAL-BUG: `out` keeps its counted resource when reading it failed (0x22eb9e), though the answer is false.
    bool CreateInstance(ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out, uint32_t a, uint32_t b) override;
    bool CreateInstanceByType(uint32_t type, uint32_t riid, void **out, uint32_t a, uint32_t b) override; // 0x22ebd8
    bool Read(cIGZUnknown *, cIGZUnknown *) override { return false; } // folded 0x1474b0: CreateInstance reads
    bool Write(cIGZUnknown *resource, cIGZUnknown *record) override;   // 0x22ed4f
};
static_assert(sizeof(cTSAudioResourceFactory) == 0xc, "new 0xc in Create");
