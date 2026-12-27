#pragma once
// The image's 2D dot product on the x87 (lane 261116b; called by the roof types, the lighting manager's edges and room
// portals, and the wall diffusion's light step).

namespace nGZCompGeom {

// 0x19d250 (__cdecl, the result in st0): a.y * b.y + a.x * b.x, each operation at the thread's x87 precision, with the
// x87's choice between two NaNs.
double __cdecl Dot2X87(const float *a, const float *b);

} // namespace nGZCompGeom
