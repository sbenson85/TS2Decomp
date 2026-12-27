#pragma once
#include <cstddef>
#include <cstdint>
#include <new>

#include "rz/cRZRefCount.h"
#include "world/cSerializableMap.h"
#include "world/cWorldDB.h"

namespace nTSWorld {

// nTSWorld::cProxyManager (class 0x8ce45d10): the saved lot's table of catalog items by name or GUID, so that a lot
// whose patterns or roofs are missing on load can be given substitutes. cWorldDB makes one for a save (Init,
// CollectFrom, Write, Shutdown) and one for a load (Init, Read, ApplyTo, Shutdown). 0x1c bytes: cIWorldProxies +0,
// cRZUnknown +4, two name-to-name maps +0xc, two GUID-to-GUID maps +0x14.
class cProxyManager : public cIWorldProxies, public cRZUnknown {
public:
    static constexpr uint32_t kInterfaceId = 0x8ce45d17;
    static constexpr int32_t kMapsPerKind = 2;
    static constexpr uint32_t kClassId = 0x8ce45d10;

    cProxyManager() = default;                  // 0x81aad0: no maps until Init
    static cIWorldProxies *__cdecl Create();    // 0x81ad10: the COM director's factory
    static uint32_t __cdecl ClassId();          // 0x81ad70

    // slot 0, 0x81bbe0: a null out fails; cIWorldProxies' id gives this (counted), anything else is cRZUnknown's answer.
    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }   // 0x1dab20
    uint32_t Release() override { return cRZUnknown::Release(); } // 0x1e3970
    // 0x81ab60 (deleting form 0x81acf0): the maps released, last first.
    ~cProxyManager() noexcept override {}

    bool Init() override;                          // 0x81adc0: four empty maps
    bool Shutdown() override;                      // 0x81d070
    bool Write(void *writer) override;             // 0x81cfc0: the maps that hold something
    bool Read(void *segment) override;             // 0x81af70: all four
    void CollectFrom(cIWorldDB *world) override;   // 0x81b7e0
    bool ApplyTo(cIWorldDB *world) override;       // 0x81c2e0: true when anything was substituted

    // CollectFrom's passes, in its order: for each thing the lot uses whose catalog item names a stand-in, remember the
    // stand-in. The maps must exist (Init).
    void CollectFloorPatterns(cIWorldDB *world); // 0x81b030: mNameMaps[0]
    void CollectWallPatterns(cIWorldDB *world);  // 0x81b810: mNameMaps[1]
    void CollectWallParts(cIWorldDB *world);     // 0x81b3a0: mGuidMaps[0]
    void CollectRoofPattern(cIWorldDB *world);   // 0x81b750: mGuidMaps[1]

    // ApplyTo's passes, in its order: what the catalog lacks is replaced by the remembered stand-in. Each returns true
    // when it had something to replace.
    bool ApplyWallPatterns(cIWorldDB *world);  // 0x81cc10
    bool ApplyFloorPatterns(cIWorldDB *world); // 0x81c030
    bool ApplyWallParts(cIWorldDB *world);     // 0x81c350
    bool ApplyRoofPattern(cIWorldDB *world);   // 0x81cb40

    // The record instance each map is saved under; 0xffff for an index no caller uses.
    uint16_t NameMapInstance(int32_t index); // 0x81d0c0: 0, 1
    uint16_t GuidMapInstance(int32_t index); // 0x81ad80: 2, 3

    WorldRef<cStringPairMap> mNameMaps[kMapsPerKind]; // +0x0c
    WorldRef<cGuidMap> mGuidMaps[kMapsPerKind];       // +0x14
};
static_assert(sizeof(cProxyManager) == 0x1c, "delete 0x1c in 0x81acf0");
static_assert(offsetof(cProxyManager, mNameMaps) == 0x0c && offsetof(cProxyManager, mGuidMaps) == 0x14, "the game's layout");

// What the game's tables reach.
struct cProxyManagerAdapters {
    static cProxyManager *__fastcall Construct(void *self, void *) { return ::new (self) cProxyManager; }
    static bool __fastcall QueryInterface(cProxyManager *self, void *, uint32_t riid, void **out) { return self->cProxyManager::QueryInterface(riid, out); }
    static bool __fastcall Init(cProxyManager *self, void *) { return self->cProxyManager::Init(); }
    static bool __fastcall Shutdown(cProxyManager *self, void *) { return self->cProxyManager::Shutdown(); }
    static bool __fastcall Write(cProxyManager *self, void *, void *writer) { return self->cProxyManager::Write(writer); }
    static bool __fastcall Read(cProxyManager *self, void *, void *segment) { return self->cProxyManager::Read(segment); }
    static void __fastcall CollectFrom(cProxyManager *self, void *, cIWorldDB *world) { self->cProxyManager::CollectFrom(world); }
    static bool __fastcall ApplyTo(cProxyManager *self, void *, cIWorldDB *world) { return self->cProxyManager::ApplyTo(world); }
    static void __fastcall Destruct(cProxyManager *self, void *) { self->cProxyManager::~cProxyManager(); }
    static void *__fastcall Destroy(cProxyManager *self, void *, uint32_t flags)
    {
        self->cProxyManager::~cProxyManager();
        if (flags & 1) ::operator delete(self, sizeof(cProxyManager));
        return self;
    }
};

} // namespace nTSWorld
