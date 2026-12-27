// The image's 2D dot product on the x87. See the header.
#include "compgeom/Dot2.h"

#include "compgeom/ConvexMath.h"

namespace nGZCompGeom {

double __cdecl Dot2X87(const float *a, const float *b)
{
    // Each product loads a's component and multiplies by b's in memory; the y product is the one kept below.
    const double y = convex::Mul87(a[1], b[1]);
    const double x = convex::Mul87(a[0], b[0]);
    return convex::Add87(y, x);
}

} // namespace nGZCompGeom
