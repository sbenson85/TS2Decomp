#pragma once
// cHitFileNameToResKeyConverter (lane 261223o): the keys of loose sound files, for the directory segments the audio code
// opens. A file's id is the eight hexadecimal digits its name ends or begins with, else a hash of the name. 8 bytes, /O1.
// RVAs 1.18.0.187. One face, cIGZFileNameToResKeyConverter (vtable 0xe81720, 10 slots).
//
// Built by the constructor 0xb2a7f6 alone: from cTSAudioResourceManager::CreateDirectorySegment (0x22c208) and from
// cHitIniFile::AddDirectory (0xb2c170).
#include "gz/cIGZFileNameToResKeyConverter.h"

#include <cstdint>

class cHitFileNameToResKeyConverter : public cIGZFileNameToResKeyConverter {
public:
    static constexpr uint32_t kVTable = 0xe81720;

    cHitFileNameToResKeyConverter() {} // 0xb2a7f6

    bool QueryInterface(uint32_t riid, void **out) override;                        // slot 0, folded 0x234055
    uint32_t AddRef() override { return ++mRefCount; }                              // slot 1, folded 0x148fb0
    uint32_t Release() override;                                                    // slot 2, folded 0x1f6db0
    bool IsResourceFileName(const cIGZString *name, cIGZUnknown *segment) override; // slot 3, folded 0x1f6b00
    bool KeyFromFileName(const cIGZString *name, cGZPersistResourceKey *key, cIGZUnknown *segment) override; // slot 4, 0xb2aeab
    bool FileNameFromKey(const cGZPersistResourceKey *, cIGZString *, cIGZString *, cIGZUnknown *) override { return false; } // slot 5

    virtual ~cHitFileNameToResKeyConverter() {}            // slot 6, 0xb2a994 (0xb2a951)
    virtual bool EndsInId(const cIGZString *name);         // slot 7, 0xb2afec: the last eight characters are hexadecimal digits
    virtual bool BeginsWithId(const cIGZString *name);     // slot 8, 0xb2b0a5: the first eight are
    virtual uint64_t IdFromFileName(const cIGZString *name); // slot 9, 0xb2b268: the number they make, 0 when neither

    uint32_t mRefCount = 0; // +0x04
};
static_assert(sizeof(cHitFileNameToResKeyConverter) == 8);

// The constructor's hook (src/hook/tables/cHitAudioResources.cpp).
struct cHitFileNameToResKeyConverterAdapters {
    static cHitFileNameToResKeyConverter *__fastcall Construct(void *memory, void *); // 0xb2a7f6
};
