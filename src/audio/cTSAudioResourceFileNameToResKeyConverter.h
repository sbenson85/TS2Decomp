#pragma once
// cTSAudioResourceFileNameToResKeyConverter (COM class 0x4df25a9d): the resource keys of loose sound files, for the directories
// the audio ini files name (cTSAudioResourceManager). A file's id is the eight hexadecimal digits its name ends or begins
// with, else a hash of the name. 8 bytes, /O1. RVAs are 1.18.0.187; docs/subsystems/audio.md.
//
// One face, cIGZFileNameToResKeyConverter (vtable 0xdabc10, 10 slots). The HIT library has the same class under a name of its
// own (cHitFileNameToResKeyConverter); the game holds two compiled copies.
#include "gz/cIGZFileNameToResKeyConverter.h"

#include <cstdint>

class cTSAudioResourceFileNameToResKeyConverter : public cIGZFileNameToResKeyConverter {
public:
    cTSAudioResourceFileNameToResKeyConverter(); // 0x233993
    static cTSAudioResourceFileNameToResKeyConverter *__cdecl Create(); // 0x233ce5

    bool QueryInterface(uint32_t riid, void **out) override;                        // 0, folded 0x234055
    uint32_t AddRef() override { return ++mRefCount; }                              // 1, folded 0x148fb0
    uint32_t Release() override;                                                    // 2, folded 0x1f6db0
    bool IsResourceFileName(const cIGZString *name, cIGZUnknown *segment) override; // 3, folded 0x1f6b00: any file will do
    bool KeyFromFileName(const cIGZString *name, cGZPersistResourceKey *key, cIGZUnknown *segment) override; // 4, 0x2339c6
    // 5, folded 0x147110: a hash does not give the name back.
    bool FileNameFromKey(const cGZPersistResourceKey *, cIGZString *, cIGZString *, cIGZUnknown *) override { return false; }

    virtual ~cTSAudioResourceFileNameToResKeyConverter(); // 6, 0x2339a7 (0x2339a0)
    virtual bool EndsInId(const cIGZString *name);                  // 7, 0x233b39: its last eight characters are hexadecimal
    virtual bool BeginsWithId(const cIGZString *name);              // 8, 0x233c13: its first eight are
    virtual uint64_t IdFromFileName(const cIGZString *name);        // 9, 0x233ea0: the number they make, 0 when neither

    uint32_t mRefCount = 0; // +4
};
static_assert(sizeof(cTSAudioResourceFileNameToResKeyConverter) == 8, "new 8 in Create");
