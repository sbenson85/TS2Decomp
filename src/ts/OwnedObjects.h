#pragma once
// Objects the object tool and its undo records leave behind for another object: the effects of placing and selling one.
#include "game/owned.h"
#include "world/cWorldDB.h"

#include <cstdint>

namespace ifaces {
class cTSObject;
}

// The name of the tree that tells an object whose it is (.data).
TS2_OWNED_STATIC(const char *, 10ded58);

namespace objecttool {

// The definitions the tool has such objects made from.
constexpr uint32_t kPlacementEffect = 0x4c859106; // at an object that was placed (slot 78 of the tool, 0x67f76a)
constexpr uint32_t kDeletionEffect = 0xacc53dff;  // where one was sold (slot 70, 0x67ff5e)

// 0x7979df (__cdecl, 1.18.0.187): makes an object of the definition at the position and tells it that it is `owner`'s.
// Nothing without an owner, outside the world, or when there is no such definition.
void __cdecl CreateOwnedObject(uint32_t guid, ifaces::cTSObject *owner, const nTSWorld::WorldPoint *position);

} // namespace objecttool
