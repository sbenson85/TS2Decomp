#pragma once
// Where a sim sent to a point can stand: the point moved out of the objects and off the walls around it. RVAs are
// 1.18.0.187.

namespace ifaces {
class cITSPerson;
class cTSObject;
} // namespace ifaces
namespace nTSWorld {
struct WorldPoint;
} // namespace nTSWorld

namespace gohere {

// 0x7e9e40 (__cdecl, returns `out`): the point moved out of the footprints of the objects on the 3x3 tiles around it, each
// footprint grown by `margin`. An object is passed by when it and `subject` say they do not mind each other, and a person
// also with `ignorePeople`. `avoidDoors` adds the doors and windows of the 5x5 tiles, with the room it takes to use them.
// The point stays as it is for a subject that stands anywhere.
nTSWorld::WorldPoint *__cdecl PushClearOfObjects(nTSWorld::WorldPoint *out, ifaces::cTSObject *subject,
                                                 const nTSWorld::WorldPoint *point, float margin, bool ignorePeople,
                                                 bool avoidDoors);

// 0x68d50e (__cdecl, returns `out`): the point moved away from the walls on its tile that are closer than `margin`. The
// person is not looked at.
nTSWorld::WorldPoint *__cdecl PushClearOfWalls(nTSWorld::WorldPoint *out, ifaces::cITSPerson *person,
                                               const nTSWorld::WorldPoint *point, float margin);

} // namespace gohere
