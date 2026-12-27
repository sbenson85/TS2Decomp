#pragma once

namespace ifaces {
class cTSObject;
}

namespace nTSWorld {

struct WorldPoint; // world/cWorldDB.h

// 0x5416a0 (stdcall, ret 12): tells the world that the support `supporter` gives the tile above `position` appeared or
// went away: a message carrying a cSupportChanged. Nothing for no object, an object that supports no floor (cTSObject
// slot 116) or a position outside the world. Posted by the create and delete primitives.
// The object's id goes along only when its support went away.
void __stdcall PostObjectSupportChange(ifaces::cTSObject *supporter, const WorldPoint *position, bool added);

} // namespace nTSWorld
