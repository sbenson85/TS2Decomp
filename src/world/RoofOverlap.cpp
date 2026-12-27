// The overlap of two roofs' ground (src/world/RoofOverlap.h). Built for speed, as the original is.
#include "world/RoofOverlap.h"

#include "compgeom/Dot2.h"

namespace roofoverlap {

namespace {

float Dot(const float *a, const float *b) { return static_cast<float>(nGZCompGeom::Dot2X87(a, b)); }

// How far the way from one corner to another goes in the direction.
float Advance(const float *direction, const float *from, const float *to)
{
    const float way[] = {to[0] - from[0], to[1] - from[1]};
    return Dot(direction, way);
}

// Whether one of the quad's own edges has all of the other quad on its outer side.
bool HasSeparatingEdge(const float (*quad)[2], const float (*other)[2])
{
    const float *previous = quad[kQuadCorners - 1];
    for (int32_t i = 0; i < kQuadCorners; ++i) {
        const float *const corner = quad[i];
        const float outward[] = {corner[1] - previous[1], -(corner[0] - previous[0])};
        const float inward[] = {-outward[0], -outward[1]};
        if (Advance(outward, corner, other[FurthestCorner(other, inward)]) > 0.0f) return true;
        previous = corner;
    }
    return false;
}

} // namespace

bool __cdecl ConvexQuadsOverlap(const float (*a)[2], const float (*b)[2])
{
    return !HasSeparatingEdge(a, b) && !HasSeparatingEdge(b, a);
}

int32_t __cdecl FurthestCorner(const float (*quad)[2], const float *direction)
{
    int32_t first = 0;
    int32_t last = 0;
    for (;;) {
        const int32_t middle = MiddleCorner(first, last, kQuadCorners);
        const float *const corner = quad[middle];
        if (Advance(direction, corner, quad[(middle + 1) % kQuadCorners]) > 0.0f) {
            if (middle == first) return last;
            first = middle;
        } else if (Advance(direction, quad[(middle + kQuadCorners - 1) % kQuadCorners], corner) < 0.0f) {
            last = middle;
        } else {
            return middle;
        }
    }
}

int32_t __cdecl MiddleCorner(int32_t from, int32_t to, int32_t count)
{
    if (from < to) return (from + to) / 2;
    return (from + to + count) / 2 % count;
}

} // namespace roofoverlap
