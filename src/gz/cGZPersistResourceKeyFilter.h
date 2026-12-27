#pragma once
#include "gz/cIGZPersistResourceKeyFilter.h"

#include <cstdint>

// cGZPersistResourceKeyFilter (8 bytes, the game's vtable 0xda52a0): the counted base of the key filters, which accepts
// every key itself. A segment's rollback lists its records with one (ts/cTSPersistDBSegmentT.cpp), and the persist
// caches' filters derive from it (ts/cTSPersistKeyFilters.h). Built with no reference; the caller takes the first.
//
// The other key filters of the game have this class's QueryInterface (0x99b760) in their tables too. AddRef (0x148fb0),
// Release (0x723ae0) and IsKeyIncluded (0x148260) are bodies folded with unrelated classes, never hooked.
class cGZPersistResourceKeyFilter : public cIGZPersistResourceKeyFilter {
public:
    static constexpr uint32_t kVTable = 0xda52a0;
    static constexpr uint32_t kIidUnknown = 1;
    static constexpr uint32_t kIid = 0x8865cd89; // cIGZPersistResourceKeyFilter

    cGZPersistResourceKeyFilter() = default;
    ~cGZPersistResourceKeyFilter() override; // 0x1d2170; slot 4 (deleting) 0x1d23e0

    bool QueryInterface(uint32_t riid, void **out) override;             // slot 0, 0x99b760
    uint32_t AddRef() override { return ++mRefCount; }                   // slot 1, folded 0x148fb0
    uint32_t Release() override;                                         // slot 2, folded 0x723ae0
    bool IsKeyIncluded(const uint32_t * /*key*/) override { return true; } // slot 3, folded 0x148260

    uint32_t mRefCount = 0; // +0x04
};
static_assert(sizeof(cGZPersistResourceKeyFilter) == 8, "cGZPersistResourceKeyFilter layout");

// RVA hook entry points (src/hook/tables/PersistKeyFilters.cpp).
struct cGZPersistResourceKeyFilterAdapters {
    // The table slot is in every key filter's vtable, so `self` may be any of them.
    static bool __fastcall QueryInterface(cIGZPersistResourceKeyFilter *self, void *, uint32_t riid, void **out);
    static void __fastcall Destruct(cGZPersistResourceKeyFilter *self);
    static cGZPersistResourceKeyFilter *__fastcall DeletingDestruct(cGZPersistResourceKeyFilter *self, void *,
                                                                    uint32_t flags);
};
