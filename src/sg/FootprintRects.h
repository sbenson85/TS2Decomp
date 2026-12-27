#pragma once
// The rectangle list of a FootprintCache (ts/cTSObjectFootprint.h) as what it is in the original: a
// std::vector<FootprintRect> over the allocator service (its growing insert is the library's _Emplace_reallocate,
// instantiated at 0x255f70 and reached from the footprint builders: cObject's GetFootprint and AddCellRects,
// cTSObject's BuildFootprint and slot 65). The cache keeps the vector's three pointers as raw members, so the vector is
// a view of them.
#include "rz/GameAllocator.h"
#include "ts/cTSObjectFootprint.h"

#include <vector>

struct FootprintRect {
    float x1, y1, x2, y2;
};
static_assert(sizeof(FootprintRect) == 16, "one rectangle is four floats");

using FootprintRects = std::vector<FootprintRect, GZServiceAllocator<FootprintRect>>;
static_assert(sizeof(FootprintRects) == 12, "the vector is the cache's first three pointers");

inline FootprintRects &RectsOf(FootprintCache *cache)
{
    return *reinterpret_cast<FootprintRects *>(&cache->mBegin);
}
inline const FootprintRects &RectsOf(const FootprintCache *cache)
{
    return *reinterpret_cast<const FootprintRects *>(&cache->mBegin);
}

// One rectangle appended (the vector grows through the allocator service when it is full).
inline void AppendFootprintRect(FootprintCache *cache, float x1, float y1, float x2, float y2)
{
    RectsOf(cache).push_back(FootprintRect{x1, y1, x2, y2});
}
