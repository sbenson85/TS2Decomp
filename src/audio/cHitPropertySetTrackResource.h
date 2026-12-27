#pragma once
// cHitPropertySetTrackResource (lane 261223o): the definition of a HIT track, a uint32-keyed property set (the ids are
// hittrack::Property) that is a HIT resource. Kept as a line of comma-separated numbers (type 0x0b8d821a) or as the framework's
// XML record (0x0b9eb87e). 0x2c bytes, /O1. RVAs 1.18.0.187.
//
// Faces (RTTI order): +0 the property set (vtable 0xe81c00, 21 slots: the set's 15, then the class's own), +0x18 cIHitResource
// (0xe81c58, 15 slots). Both count in the set's mRefCount.
//
// Built by the constructor 0xb2ced5 alone (hooked): from Clone, cHitMan::Init 0xb2db22 and
// cHitResourceFactory::CreateInstanceByType 0xb2f21d. So every one of them carries our vtables.
#include "audio/cIHitResource.h"
#include "gz/cGZPropertySet.h"

#include <cstddef>
#include <cstdint>

class cHitPropertySetTrackResource : public cGZPropertySetUint32, public cIHitResource {
public:
    static constexpr uint32_t kVTable = 0xe81c00;
    static constexpr uint32_t kResourceVTable = 0xe81c58; // +0x18
    static constexpr uint32_t kTextType = 0x0b8d821a;
    static constexpr uint32_t kXmlType = 0x0b9eb87e;

    explicit cHitPropertySetTrackResource(const cGZPersistResourceKey &key) : mKey(key) {} // 0xb2ced5
    // slot 13 is the deleting destructor 0xb2d244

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
    bool Read(cIGZIStream *stream, uint32_t a, uint32_t b) override;             // 0xb2fa56: a type other than text is a set record
    bool Write(cIGZOStream *stream, uint32_t a, uint32_t b) override;            // 0xb309ce
    bool Clone(uint32_t riid, void **out) override;                              // 0xb2d530

    // ---- the class's own (the set face's slots 15 to 20) ----
    // 15, 0xb2fac9: the numbers of a "TKDT" line into the set. False when the track would play itself.
    virtual bool ReadText(cIGZIStream *stream, uint32_t a, uint32_t b);
    virtual bool WriteText(cIGZOStream *stream, uint32_t a, uint32_t b);         // 16, 0xb30a8c
    virtual bool WriteXml(cIGZOStream *stream, uint32_t a, uint32_t b);          // 17, 0xb313cf (jumps to 0xb3139d)
    // Slots 18 to 20 answer false (folded 0x18a7a0, ret 4). They are the class's own, and nothing in the game calls them
    // (src/, tests/ and standalone/ searched by slot name).
    virtual bool UnidentifiedSlot18(uint32_t) { return false; }
    virtual bool UnidentifiedSlot19(uint32_t) { return false; }
    virtual bool UnidentifiedSlot20(uint32_t) { return false; }

    void SetNumber(uint32_t property, uint32_t value); // as an AnyUint32

    cGZPersistResourceKey mKey; // +0x1c
};
static_assert(sizeof(cHitPropertySetTrackResource) == 0x2c, "new 0x2c in Clone");
static_assert(offsetof(cHitPropertySetTrackResource, mKey) == 0x1c);

// The constructor's hook (src/hook/tables/cHitAudioResources.cpp).
struct cHitPropertySetTrackResourceAdapters {
    static cHitPropertySetTrackResource *__fastcall Construct(void *memory, void *, const cGZPersistResourceKey &key); // 0xb2ced5
};
