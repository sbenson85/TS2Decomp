#pragma once
// cGZSndPropertyCache (lane 261225zr): the sound system's property cache (class 0x9d4c6b95, iid 0x5d4c6b90): named values,
// global or of one object, that the game and the HIT scripts share. An object's values are a property set resource
// (0xebfee345, group 0xac31543d) kept in the resource manager's cache under the object's id; the global ones are those of
// the made-up object 0xcc3014ee. 0x14 bytes, /O1, vtable 0xe81238. RVAs 1.18.0.187.
//
// Only the constructor and the destructor name the vtable, and only the factory calls the constructor.
#include "game/owned.h"
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cIGZSndFaces.h"
#include "gz/cRZAutoRefCount.h"

#include <cstdint>
#include <map>

class cIGZSndSys;

// The sound system the cache posts its events with, uncounted, once it has been found; and whether it wasn't there when
// it was asked for (it isn't asked for again).
TS2_OWNED_STATIC(cIGZSndSys *, 10fad8c);
TS2_OWNED_STATIC(bool, 10fad90);

class cGZSndPropertyCache : public cIGZSndPropertyCache {
public:
    static constexpr uint32_t kVTable = 0xe81238; // the game's

    cGZSndPropertyCache(); // 0xb26d75
    cGZSndPropertyCache(const cGZSndPropertyCache &) = delete;
    cGZSndPropertyCache &operator=(const cGZSndPropertyCache &) = delete;

    static cGZSndPropertyCache *__cdecl Create(); // 0xb2234c: the class's COM factory

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0xb26ff5
    uint32_t AddRef() override { return ++mRefCount; }       // slot 1, folded 0x148fb0
    uint32_t Release() override;                             // slot 2, 0xb27027

    bool AddObject(uint32_t object) override;                                       // slot 3, 0xb26df3
    bool RemoveObject(uint32_t object) override;                                    // slot 4, 0xb27068
    bool HasObject(uint32_t object) override;                                       // slot 5, 0xb26f05
    bool SetObjectValue(uint32_t object, uint32_t key, uint32_t value) override;    // slot 6, 0xb271a1
    bool SetObjectProperty(uint32_t object, uint32_t key, cIGZAny *value) override; // slot 7, 0xb2713f
    bool GetObjectProperty(uint32_t object, uint32_t key, cIGZAny *out) override;   // slot 8, 0xb26e92
    bool HasObjectProperty(uint32_t object, uint32_t key) override;                 // slot 9, 0xb26f33
    bool RemoveObjectValue(uint32_t object, uint32_t key) override;                 // slot 10, 0xb270b6
    bool SetGlobalValue(uint32_t key, uint32_t value) override;                     // slot 11, 0xb2711d
    bool SetGlobalProperty(uint32_t key, cIGZAny *value) override;                  // slot 12, 0xb270e9
    bool GetGlobalValue(uint32_t key, cIGZAny *out) override;                       // slot 13, 0xb26e7d
    bool HasGlobalProperty(uint32_t key) override;                                  // slot 14, 0xb26ef4
    bool RemoveGlobalValue(uint32_t key) override;                                  // slot 15, 0xb2703c

    virtual ~cGZSndPropertyCache();                                                 // slot 16, 0xb26dd4 (0xb26db4)
    // Tells the sound system's event handlers of a change.
    virtual void PostChange(uint32_t event, uint32_t d1, uint32_t d2, uint32_t d3, uint32_t d4); // slot 17, 0xb26f92

private:
    uint32_t mRefCount = 0;                                             // +0x04
    cRZAutoRefCount<cIGZPersistResourceManager> mResources;             // +0x08
    std::map<uint32_t, cRZAutoRefCount<cIGZPersistResource>> mObjects;  // +0x0c: the sets AddObject made

    static void CheckLayout();
};
static_assert(sizeof(cGZSndPropertyCache) == 0x14);
