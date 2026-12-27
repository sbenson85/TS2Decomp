// nGZCompGeom's vector stream operators: ReadVec2 / WriteVec2 (0x1a81c0 / 0x1a8260, lane 261204am), ReadVec3 /
// WriteVec3 (0x1a81f0 / 0x1a82a0, lane 261124f). See compgeom/VecStream.h.
#include "compgeom/VecStream.h"

namespace nGZCompGeom {

ifaces::cIGZIStream *__cdecl ReadVec2(ifaces::cIGZIStream *stream, Vec2 *v)
{
    stream->GetFloat32(&v->x);
    stream->GetFloat32(&v->y);
    return stream;
}

ifaces::cIGZOStream *__cdecl WriteVec2(ifaces::cIGZOStream *stream, const Vec2 *v)
{
    stream->SetFloat32(v->x);
    stream->SetFloat32(v->y);
    return stream;
}

ifaces::cIGZIStream *__cdecl ReadVec3(ifaces::cIGZIStream *stream, Vec3 *v)
{
    stream->GetFloat32(&v->x);
    stream->GetFloat32(&v->y);
    stream->GetFloat32(&v->z);
    return stream;
}

ifaces::cIGZOStream *__cdecl WriteVec3(ifaces::cIGZOStream *stream, const Vec3 *v)
{
    stream->SetFloat32(v->x);
    stream->SetFloat32(v->y);
    stream->SetFloat32(v->z);
    return stream;
}

ifaces::cIGZIStream *__cdecl ReadQuaternion(ifaces::cIGZIStream *stream, math::Quaternion *q)
{
    stream->GetFloat32(&q->x);
    stream->GetFloat32(&q->y);
    stream->GetFloat32(&q->z);
    stream->GetFloat32(&q->w);
    return stream;
}

ifaces::cIGZOStream *__cdecl WriteQuaternion(ifaces::cIGZOStream *stream, const math::Quaternion *q)
{
    stream->SetFloat32(q->x);
    stream->SetFloat32(q->y);
    stream->SetFloat32(q->z);
    stream->SetFloat32(q->w);
    return stream;
}

ifaces::cIGZIStream *__cdecl ReadRotation(ifaces::cIGZIStream *stream, math::Quaternion *q)
{
    math::Quaternion read;
    ReadQuaternion(stream, &read);
    *q = read;
    return stream;
}

ifaces::cIGZOStream *__cdecl WriteRotation(ifaces::cIGZOStream *stream, const math::Quaternion *q)
{
    WriteQuaternion(stream, q);
    return stream;
}

} // namespace nGZCompGeom
