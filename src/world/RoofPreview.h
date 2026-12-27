#pragma once
// What the roof tool draws of a roof before it is put up (0x7a30aa and 0x7a52fe-0x7a58d2 of the world module; RVAs
// 1.18.0.187): the heights of the hipped shapes and the texture coordinates of the tool's grid. Free __cdecl functions.
//
// Heights are one per vertex of a grid of xs by ys (both odd: a vertex every half tile), x fastest. The roofs themselves have
// builders of their own (src/world/cBaseRoofType.h, cBaseDiagonalRoof.h), which these follow.
#include <cstdint>
#include <vector>

namespace nGZSceneGraph {
class cIIndexedMeshBuilder;
}

namespace roofpreview {

// 0x7a5415: a hip: each ring of vertices one higher than the one outside it, all a little above the ground. The third
// argument is not used.
void __cdecl BuildHipHeights(uint32_t xs, uint32_t ys, uint32_t unused, std::vector<float> *heights);
// 0x7a5612: the same with the pagoda's curve for a slope (the settings pagodaSlopeControlX and Y), not raised. The third
// argument is not used.
void __cdecl BuildHippedPagodaHeights(uint32_t xs, uint32_t ys, uint32_t unused, std::vector<float> *heights);
// 0x7a52fe: half of a hip that is twice as long, along x or else along y: the near half, which rises along that axis, or the
// far one. It is raised twice as far.
void __cdecl BuildHalfHipHeights(uint32_t xs, uint32_t ys, bool alongX, std::vector<float> *heights, bool risesX,
                                 bool risesY);

// 0x7a30aa: the texture coordinates of the corners of the texture's five by five pictures, a texel in from their edges: ten
// by ten, u fastest.
void __cdecl AddTextureCorners(nGZSceneGraph::cIIndexedMeshBuilder *mesh);

} // namespace roofpreview
