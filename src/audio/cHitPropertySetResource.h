#pragma once
// cHitPropertySetResource (lane 261223o): a uint32-keyed property set that is a HIT resource, read and written as the framework's
// property set records (XML or binary). 0x2c bytes, /O1. RVAs 1.18.0.187.
//
// Faces (RTTI order): +0 the property set (vtable 0xe81b64, 22 slots: the set's 15, then the class's own), +0x18 cIHitResource
// (0xe81bc0, 15 slots). Both count in the set's mRefCount.
//
// Built by the constructor 0xb2ceab alone (hooked): from Clone, cHitMan::Init 0xb2db22 and
// cHitResourceFactory::CreateInstanceByType 0xb2f21d. So every one of them carries our vtables.
#include "audio/cIHitResource.h"
#include "gz/cGZPropertySet.h"

#include <cstddef>
#include <cstdint>

class cHitPropertySetResource : public cGZPropertySetUint32, public cIHitResource {
public:
    static constexpr uint32_t kVTable = 0xe81b64;
    static constexpr uint32_t kResourceVTable = 0xe81bc0; // +0x18
    static constexpr uint32_t kXmlType = 0xebfee345;
    static constexpr uint32_t kBinaryType = 0xebfee349;

    explicit cHitPropertySetResource(const cGZPersistResourceKey &key) : mKey(key) {} // 0xb2ceab
    // slot 13 is the deleting destructor 0xb2d218

    // ---- cIGZUnknown (both faces) ----
    bool QueryInterface(uint32_t riid, void **out) override;                     // 0xb2e226, thunk 0xb2e25e
    uint32_t AddRef() override { return cGZPropertySetUint32::AddRef(); }        // folded 0x148fb0
    uint32_t Release() override { return cGZPropertySetUint32::Release(); }      // folded 0x1bf485

    // ---- cIHitResource ----
    cGZPersistResourceKey GetKey() override { return mKey; }                     // folded 0xb2d97e
    bool SetKey(const cGZPersistResourceKey &key) override { mKey = key; return true; }  // folded 0xb2e573
    uint32_t GetType() override { return mKey.type; }                            // folded 0x147a30
    uint32_t GetGroup() override { return mKey.group; }                          // folded 0x46390
    uint32_t GetInstance() override { return mKey.instance; }                    // folded 0x145770
    bool SetType(uint32_t type) override { mKey.type = type; return true; }      // folded 0x437fc0
    bool SetGroup(uint32_t group) override { mKey.group = group; return true; }  // folded 0x1eefc0
    bool SetInstance(uint32_t instance) override { mKey.instance = instance; return true; } // folded 0x1eeb70
    uint32_t GetRefCount() override { return mRefCount; }                        // folded 0x242060
    bool Read(cIGZIStream *stream, uint32_t a, uint32_t b) override;             // 0xb2fa29
    bool Write(cIGZOStream *stream, uint32_t a, uint32_t b) override;            // 0xb309a1
    bool Clone(uint32_t riid, void **out) override;                              // 0xb2d4f1

    // ---- the class's own (the set face's slots 15 to 21) ----
    virtual bool ReadBinary(cIGZIStream *stream, uint32_t a, uint32_t b);        // 15, 0xb30853
    virtual bool ReadXml(cIGZIStream *stream, uint32_t a, uint32_t b);           // 16, 0xb30853 too: the serializer tells them apart
    virtual bool WriteXml(cIGZOStream *stream, uint32_t a, uint32_t b);          // 17, 0xb3139d
    virtual bool WriteBinary(cIGZOStream *stream, uint32_t a, uint32_t b);       // 18, 0xb30a5a
    // Slots 19 to 21 answer false (folded 0x18a7a0, ret 4). They are the class's own, and nothing in the game calls them
    // (src/, tests/ and standalone/ searched by slot name).
    virtual bool UnidentifiedSlot19(uint32_t) { return false; }
    virtual bool UnidentifiedSlot20(uint32_t) { return false; }
    virtual bool UnidentifiedSlot21(uint32_t) { return false; }

    cGZPersistResourceKey mKey; // +0x1c
};
static_assert(sizeof(cHitPropertySetResource) == 0x2c, "new 0x2c in Clone");
static_assert(offsetof(cHitPropertySetResource, mKey) == 0x1c);

// The constructor's hook (src/hook/tables/cHitAudioResources.cpp).
struct cHitPropertySetResourceAdapters {
    static cHitPropertySetResource *__fastcall Construct(void *memory, void *, const cGZPersistResourceKey &key); // 0xb2ceab
};
