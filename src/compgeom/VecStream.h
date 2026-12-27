// The compgeom vector stream operators: a Vec2 or Vec3 written to or read from a GZ stream as its three floats in order
// (x, y, z), each through the stream's 32-bit float accessor (slot 12). The stream's answers are not looked at; the
// stream comes back so calls can chain, as the game's operator<< / operator>> do. Lane 261124f.
#pragma once

#include "compgeom/CompGeom.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "misc/Quaternion.h"

namespace nGZCompGeom {

// 0x1a81c0: reads x, y (GetFloat32 into each) and returns the stream (lane 261204am).
ifaces::cIGZIStream *__cdecl ReadVec2(ifaces::cIGZIStream *stream, Vec2 *v);
// 0x1a8260: writes x, y (SetFloat32 with each) and returns the stream (lane 261204am).
ifaces::cIGZOStream *__cdecl WriteVec2(ifaces::cIGZOStream *stream, const Vec2 *v);

// 0x1a81f0: reads x, y, z (GetFloat32 into each) and returns the stream.
ifaces::cIGZIStream *__cdecl ReadVec3(ifaces::cIGZIStream *stream, Vec3 *v);
// 0x1a82a0: writes x, y, z (SetFloat32 with each) and returns the stream.
ifaces::cIGZOStream *__cdecl WriteVec3(ifaces::cIGZOStream *stream, const Vec3 *v);

// The quaternion pair (lane 261126t): the four floats x, y, z, w in order, the same way.
// 0x1a8220: reads straight into q and returns the stream.
ifaces::cIGZIStream *__cdecl ReadQuaternion(ifaces::cIGZIStream *stream, math::Quaternion *q);
// 0x1a82f0: writes x, y, z, w and returns the stream.
ifaces::cIGZOStream *__cdecl WriteQuaternion(ifaces::cIGZOStream *stream, const math::Quaternion *q);
// 0x1a67f0 / 0x1a6820: the same two for the rotation of a transform (a second type around the quaternion, inlined to a
// copy): the read fills a quaternion of its own and only then copies all four floats to q; the write hands q on.
ifaces::cIGZIStream *__cdecl ReadRotation(ifaces::cIGZIStream *stream, math::Quaternion *q);
ifaces::cIGZOStream *__cdecl WriteRotation(ifaces::cIGZOStream *stream, const math::Quaternion *q);

} // namespace nGZCompGeom
