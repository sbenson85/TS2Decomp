// cHitResource<T> (lane 261223zf): see cHitResource.h. The game built this module for size (/O1).
#include "audio/cHitResource.h"

#include "gz/cIGZIStream.h"

// 0xb2fa21
template <> bool cHitResource<cHitList>::Read(cIGZIStream *stream, uint32_t a, uint32_t b)
{
    return cHitList::Read(stream, a, b);
}

// 0xb30999
template <> bool cHitResource<cHitList>::Write(cIGZOStream *stream, uint32_t a, uint32_t b)
{
    return cHitList::Write(stream, a, b);
}

template <> bool cHitResource<cHitTrackPlayer>::Read(cIGZIStream *, uint32_t, uint32_t)
{
    return false;
}

template <> bool cHitResource<cHitTrackPlayer>::Write(cIGZOStream *, uint32_t, uint32_t)
{
    return false;
}

// 0xb2f395, 0xb2f3d4. The assignment is the compiler's: 0xb2edb9 with the list's 0xb2ee24, 0xb2edda with the player's.
// ORIGINAL-BUG: the copy takes over the count as well (0xb2ee2c, 0xb2eebc), so it is never deleted while the first was counted;
// a player's copy also shares the first one's own property set (0xb2effe), and its completion function without counting it
// (0xb2f043).
template <class T> bool cHitResource<T>::Clone(uint32_t riid, void **out)
{
    auto *const copy = new cHitResource(mKey);
    *copy = *this;
    return copy->QueryInterface(riid, out);
}

template class cHitResource<cHitList>;
template class cHitResource<cHitTrackPlayer>;
