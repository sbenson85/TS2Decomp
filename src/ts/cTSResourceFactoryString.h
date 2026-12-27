#pragma once
// cTSResourceFactoryString (COM 0xdb5cb1ab, vtable 0xda68f0) and cTSResourceFactoryStringDescription
// (COM 0xed45f777, vtable 0xda691c): persistence resource factories that synthesize a cRZStringResource
// from a STR# (cTSStringSet) entry's text or comment/description, encoding the string-table instance in
// the upper 16 bits of key.instance and the 1-based string index in the lower 16 bits.
#include "ts/cITSPersistResourceFactory.h"

#include <cstddef>
#include <cstdint>

class cTSResourceFactoryString : public cITSPersistResourceFactory {
public:
    static constexpr uint32_t kVTable = 0xda68f0;
    static constexpr uint32_t kClassId = 0xdb5cb1ab;
    static constexpr uint32_t kPersistFactoryIid = 0xa56b8f17;
    static constexpr uint32_t kTsPersistFactoryIid = 0xa56b8e23;
    static constexpr uint32_t kSize = 8;

    cTSResourceFactoryString() : mRefCount(0) {}
    static cTSResourceFactoryString *__cdecl Create(); // 0x1eb9e0

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, folded 0x1ee220 (unhooked)
    uint32_t AddRef() override { return ++mRefCount; }       // slot 1, folded 0x148fb0
    uint32_t Release() override;                             // slot 2, folded 0x1ee2f0 (unhooked)
    bool CreateInstance(ifaces::cIGZPersistDBRecord *, uint32_t, void **, uint32_t, uint32_t) override { return false; }
    bool CreateInstanceByType(uint32_t, uint32_t, void **, uint32_t, uint32_t) override { return false; }
    bool Read(cIGZUnknown *, cIGZUnknown *) override { return false; }
    bool Write(cIGZUnknown *, cIGZUnknown *) override { return false; }
    cGZRawBool GetResource(const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t a4,
                           uint32_t a5) override; // slot 7, folded 0x1ebf10 (unhooked)
    cGZRawBool GetPrivateResource(const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t a4,
                                  uint32_t a5) override; // slot 8, 0x1ebc00
    virtual ~cTSResourceFactoryString() = default;       // slot 9, 0x1eb1a0

    cTSResourceFactoryString *DeletingDestructor(uint32_t flags); // non-virtual body for 0x1eb1a0 hook

    uint32_t mRefCount; // +4
};
static_assert(sizeof(cTSResourceFactoryString) == cTSResourceFactoryString::kSize,
              "cTSResourceFactoryString layout");

class cTSResourceFactoryStringDescription : public cITSPersistResourceFactory {
public:
    static constexpr uint32_t kVTable = 0xda691c;
    static constexpr uint32_t kClassId = 0xed45f777;
    static constexpr uint32_t kPersistFactoryIid = 0xa56b8f17;
    static constexpr uint32_t kTsPersistFactoryIid = 0xa56b8e23;
    static constexpr uint32_t kSize = 8;

    cTSResourceFactoryStringDescription() : mRefCount(0) {}
    static cTSResourceFactoryStringDescription *__cdecl Create(); // 0x1eba10

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, folded 0x1ee220 (unhooked)
    uint32_t AddRef() override { return ++mRefCount; }       // slot 1, folded 0x148fb0
    uint32_t Release() override;                             // slot 2, folded 0x1ee2f0 (unhooked)
    bool CreateInstance(ifaces::cIGZPersistDBRecord *, uint32_t, void **, uint32_t, uint32_t) override { return false; }
    bool CreateInstanceByType(uint32_t, uint32_t, void **, uint32_t, uint32_t) override { return false; }
    bool Read(cIGZUnknown *, cIGZUnknown *) override { return false; }
    bool Write(cIGZUnknown *, cIGZUnknown *) override { return false; }
    cGZRawBool GetResource(const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t a4,
                           uint32_t a5) override; // slot 7, folded 0x1ebf10 (unhooked)
    cGZRawBool GetPrivateResource(const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t a4,
                                  uint32_t a5) override; // slot 8, 0x1ebd90
    virtual ~cTSResourceFactoryStringDescription() = default; // slot 9, 0x1eb1d0

    cTSResourceFactoryStringDescription *DeletingDestructor(uint32_t flags); // non-virtual body for 0x1eb1d0 hook

    uint32_t mRefCount; // +4
};
static_assert(sizeof(cTSResourceFactoryStringDescription) == cTSResourceFactoryStringDescription::kSize,
              "cTSResourceFactoryStringDescription layout");

struct cTSResourceFactoryStringAdapters {
    static cGZRawBool __fastcall StringGetPrivateResource(cTSResourceFactoryString *self, void *,
                                                          const cGZPersistResourceKey &key, uint32_t riid, void **out,
                                                          uint32_t a4, uint32_t a5);
    static cTSResourceFactoryString *__fastcall StringDeletingDestructor(cTSResourceFactoryString *self, void *,
                                                                         uint32_t flags);
    static cGZRawBool __fastcall DescriptionGetPrivateResource(cTSResourceFactoryStringDescription *self, void *,
                                                               const cGZPersistResourceKey &key, uint32_t riid,
                                                               void **out, uint32_t a4, uint32_t a5);
    static cTSResourceFactoryStringDescription *__fastcall DescriptionDeletingDestructor(
        cTSResourceFactoryStringDescription *self, void *, uint32_t flags);
};
