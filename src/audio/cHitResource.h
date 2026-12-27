#pragma once
// cHitResource<T> (RTTI name): a HIT object that is also a resource, with the key it goes by. Lane 261223zf. RVAs 1.18.0.187, /O1.
//
//   cHitResource<cHitList>         0x34 bytes: +0 the list (vtable 0xe81f18, 24 slots), +0x20 cIHitResource (0xe81f7c), +0x24 the key.
//                                  Read and written as the list is.
//   cHitResource<cHitTrackPlayer>  0xec bytes: the player's eight faces (0xe81cd0 (37 slots), 0xe81d68, 0xe81d90, 0xe81dd8, 0xe81e70,
//                                  0xe81e84, 0xe81e98, 0xe81ebc), +0xd8 cIHitResource (0xe81ed8), +0xdc the key. Neither read nor
//                                  written.
//
// Made only by cHitResourceFactory::CreateInstanceByType (0xb2f21d) and Clone, so every one of them carries our vtables. (The two
// property set resources are classes of their own: cHitPropertySetResource.h, cHitPropertySetTrackResource.h.)
#include "audio/cIHitResource.h"
#include "gz/cHitList.h"
#include "gz/cHitTrackPlayer.h"

#include <cstddef>
#include <cstdint>

template <class T> class cHitResource : public T, public cIHitResource {
public:
    explicit cHitResource(const cGZPersistResourceKey &key) : mKey(key) // 0xb2ecb5 for the list, 0xb2ecdf for the player
    {
    }
    ~cHitResource() override // 0xb2ed4d for the list; the player's is part of its deleting one (0xb2f09a)
    {
    }

    // ---- cIGZUnknown (every face) ----
    bool QueryInterface(uint32_t riid, void **out) override   // 0xb2f92b, 0xb2f96b
    {
        if (riid != cIHitResource::kIid && riid != cIHitResource::kPersistResourceIid) return T::QueryInterface(riid, out);
        *out = static_cast<cIHitResource *>(this);
        AddRef();
        return true;
    }
    uint32_t AddRef() override // the list's folded 0x148fb0, the player's 0xb2f0db
    {
        return T::AddRef();
    }
    uint32_t Release() override // 0xb30883, 0xb30890
    {
        return T::Release();
    }

    // ---- cIHitResource ----
    cGZPersistResourceKey GetKey() override { return mKey; }                     // folded 0xb2d97e
    bool SetKey(const cGZPersistResourceKey &key) override { mKey = key; return true; }  // folded 0xb2e573
    uint32_t GetType() override { return mKey.type; }                            // folded 0x147a30
    uint32_t GetGroup() override { return mKey.group; }                          // folded 0x46390
    uint32_t GetInstance() override { return mKey.instance; }                    // folded 0x145770
    bool SetType(uint32_t type) override { mKey.type = type; return true; }      // folded 0x437fc0
    bool SetGroup(uint32_t group) override { mKey.group = group; return true; }  // folded 0x1eefc0
    bool SetInstance(uint32_t instance) override { mKey.instance = instance; return true; } // folded 0x1eeb70
    uint32_t GetRefCount() override // 0xb2f43a, 0xb2f442
    {
        return T::GetRefCount();
    }
    bool Read(cIGZIStream *stream, uint32_t a, uint32_t b) override;             // 0xb2fa21; the player's folded 0x1474a0
    bool Write(cIGZOStream *stream, uint32_t a, uint32_t b) override;            // 0xb30999; the player's folded 0x1474a0
    bool Clone(uint32_t riid, void **out) override;                              // 0xb2f395, 0xb2f3d4

    // ---- the class's own, after T's ----
    // Three slots that answer false (folded 0x18a7a0, ret 4), as the property set resources have. Nothing calls them (src/,
    // tests/ and standalone/ searched by slot name).
    virtual bool UnidentifiedResourceSlot0(uint32_t) { return false; }
    virtual bool UnidentifiedResourceSlot1(uint32_t) { return false; }
    virtual bool UnidentifiedResourceSlot2(uint32_t) { return false; }

    cGZPersistResourceKey mKey;
};

using cHitListResource = cHitResource<cHitList>;
using cHitTrackPlayerResource = cHitResource<cHitTrackPlayer>;
extern template class cHitResource<cHitList>;
extern template class cHitResource<cHitTrackPlayer>;

static_assert(sizeof(cHitListResource) == 0x34, "new 0x34 in cHitResourceFactory::CreateInstanceByType");
static_assert(sizeof(cHitTrackPlayerResource) == 0xec, "new 0xec in cHitResourceFactory::CreateInstanceByType");
static_assert(offsetof(cHitListResource, mKey) == 0x24 && offsetof(cHitTrackPlayerResource, mKey) == 0xdc);
