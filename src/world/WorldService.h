#pragma once
// The world DB as nTSWorld's helper module reaches it (lane RZ): the cIWorldDB face cached in game global 0x10cc45c, acquired on
// first use from the framework's service object (slot 5, service 0x4a037ee3, iid 0x49ff7d6f) and stored without keeping the
// reference (the acquiring local is released right after). Every helper inlines this; it has no RVA of its own.
#include "game/owned.h"
#include "world/cWorldDB.h"

// The cached cell itself (owned static, game/owned.h); also the cache AutonomyHelpers reads as its service D.
TS2_OWNED_STATIC(void *, 10cc45c);

namespace worldsvc {

constexpr uint32_t kWorldDbCell = 0x10cc45c;

nTSWorld::cIWorldDB *CachedWorldDB();

// 0x212e61 WorldUtils::GetWorldDB (__cdecl, lane 261126j): the same cache as a function some callers use instead of
// inlining it. When the cell is null it acquires through AcquireWorldDBRef (0x20dd6f), stores the answer and releases
// the holder (ScopedRef::ReleaseObject: the cell keeps no count). Twin of GetWorldDB 0x20e0b2 (src/rz/StaticGetters.h),
// which caches in another cell.
nTSWorld::cIWorldDB *__cdecl GetWorldDB();

} // namespace worldsvc
