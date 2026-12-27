#pragma once
#include "gz/cGZPersistResourceKeyFilter.h"

#include <cstdint>

// The key filters of the persist system's three caches (cTSPersistSystem::Init 0x1e0d60 gives each cache its own): each
// accepts the resource types its cache keeps. cGZPersistResourceKeyFilter with their own IsKeyIncluded.
namespace ts {

// cTSPersistSmallObjectKeyFilter (the game's vtable 0xda5d20): the string sets.
class SmallObjectKeyFilter : public cGZPersistResourceKeyFilter {
public:
    static constexpr uint32_t kVTable = 0xda5d20;
    bool IsKeyIncluded(const uint32_t *key) override; // slot 3, 0x1f6b90
};

// cTSPersistLongTermObjectKeyFilter (the game's vtable 0xda5d38): the resources kept for a whole session.
class LongTermObjectKeyFilter : public cGZPersistResourceKeyFilter {
public:
    static constexpr uint32_t kVTable = 0xda5d38;
    bool IsKeyIncluded(const uint32_t *key) override; // slot 3, 0x1f6b20
};

// cTSPersistSimKeyFilter (the game's vtable 0xda5d50): the behaviours and their constants and tables.
class SimKeyFilter : public cGZPersistResourceKeyFilter {
public:
    static constexpr uint32_t kVTable = 0xda5d50;
    bool IsKeyIncluded(const uint32_t *key) override; // slot 3, 0x1f6b60
};

// RVA hook entry points (src/hook/tables/PersistKeyFilters.cpp).
struct PersistKeyFilterAdapters {
    static bool __fastcall SmallObjectIsKeyIncluded(SmallObjectKeyFilter *self, void *, const uint32_t *key);
    static bool __fastcall LongTermObjectIsKeyIncluded(LongTermObjectKeyFilter *self, void *, const uint32_t *key);
    static bool __fastcall SimIsKeyIncluded(SimKeyFilter *self, void *, const uint32_t *key);
};

} // namespace ts
