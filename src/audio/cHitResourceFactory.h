#pragma once
// cHitResourceFactory (RTTI name; COM class 0x5b945038, registered by cHitManCOMDirector): makes the HIT resources (cIHitResource)
// and reads and writes them. 8 bytes, /O1. RVAs 1.18.0.187. Lane 261223zf.
//
// One face, cIGZPersistResourceFactory (vtable 0xe81ca4, 10 slots). Made only by Create (0xb2a35c, hooked), so every factory
// carries our vtable.
#include "gz/cIGZPersistResourceFactory.h"

#include <cstddef>
#include <cstdint>

class cHitResourceFactory : public cIGZPersistResourceFactory {
public:
    static constexpr uint32_t kVTable = 0xe81ca4;
    static constexpr uint32_t kIid = 0xa56b8f17; // cIGZPersistResourceFactory

    cHitResourceFactory() {}                  // 0xb2ed40
    static cHitResourceFactory *__cdecl Create(); // 0xb2a35c

    bool QueryInterface(uint32_t riid, void **out) override; // 0, 0xb2f9e9
    uint32_t AddRef() override { return ++mRefCount; }       // 1, folded 0x148fb0
    uint32_t Release() override;                             // 2, folded 0x1a84c0

    // 3, 0xb2f14d. ORIGINAL-BUG: `out` keeps its counted resource when reading it failed (0xb2f1dc), though the answer is false.
    bool CreateInstance(ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out, uint32_t a, uint32_t b) override;
    // 4, 0xb2f21d. A new track is keyed and named "Track"; its script is still to come.
    bool CreateInstanceByType(uint32_t type, uint32_t riid, void **out, uint32_t a, uint32_t b) override;
    bool Read(cIGZUnknown *, cIGZUnknown *) override { return false; } // 5, folded 0x1474b0: CreateInstance reads
    bool Write(cIGZUnknown *resource, cIGZUnknown *record) override;   // 6, 0xb309fb

    virtual ~cHitResourceFactory() {} // 7, 0xb2f0bc (0xb2ed93)
    // 8, 0xb2f135: slot 3 without its last two arguments, 0 for each
    virtual bool CreateFromRecord(ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out);
    // 9, 0xb2f205: slot 4 the same way
    virtual bool CreateFromType(uint32_t type, uint32_t riid, void **out);

    uint32_t mRefCount = 0; // +4
};
static_assert(sizeof(cHitResourceFactory) == 8, "new 8 in Create");
