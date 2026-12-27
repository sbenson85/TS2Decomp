#pragma once
// The lot imposter's roof shells (scenegraph row LT2a2d, docs/subsystems/scenegraph/ntssg-lot-imposter.md "LT2a2d
// scout"): the free writers 0x400d60 DrawRoof switches to by the roof kind. Each draws one nTSWorld::tRoofObject as a
// few flat faces into the imposter's mesh builder, in world units relative to the transform DrawRoof has set: the
// footprint is the roof object's GetMinX / GetMaxX / GetMinY / GetMaxY (the eaves included), the eaves sit at z -0.5,
// and the ridge rises by the pitch (+0x28) over the run, less nTSWorld::RoofEavesDrop(pitch). Every face is one group
// (MarkUnknown, its position indices, one normal index per corner, CommitGroup); only DrawFlatBox adds texture
// coordinates. The round shells (conical, dome, octagonal) stand at z 0 rather than on the eaves and ignore the
// orientation and the eaves drop.
//
// The orientation byte (+0x25) picks the ridge's direction: set, the ridge runs along x and the slopes face -y / +y;
// clear, along y with the slopes facing -x / +x. Normals are unit vectors tilted 45 degrees (components +-0.70710677).

namespace nTSWorld {
struct tRoofObject;
}
namespace nGZSceneGraph {
class cIIndexedMeshBuilder;
}

namespace nTSSG {
namespace ImposterRoof {

// 0x400d60 (src/sg/RoofImposterMeshDraw.cpp), called by cLotImposterManager::DrawRoofs: one roof into the mesh as the
// group `groupName`. Reset(true), a transform lifting the shell to the ground height under the roof's first corner
// (+8) plus 0.275, the group name, the writer for the roof's kind (+0x20; none for an unknown kind), then the identity
// transform back and Finish.
void __cdecl DrawRoof(const nTSWorld::tRoofObject *roof, nGZSceneGraph::cIIndexedMeshBuilder *mesh,
                      const char *groupName);

// 0x3fc400, kinds 3 and 4 (gable): the four eave corners and two ridge ends at the middle of the run, two slopes.
void __cdecl DrawGable(const nTSWorld::tRoofObject *roof, nGZSceneGraph::cIIndexedMeshBuilder *mesh);

// 0x3fc930, kind 1 (half gable): one slope across the whole footprint, rising by twice the pitch over the run (plus
// the eaves drop). The slope runs along y with the orientation set, along x with it clear; its high edge is the max
// side when that axis's no-eaves byte (+0x27 for y, +0x26 for x) is set, else the min side.
void __cdecl DrawHalfGable(const nTSWorld::tRoofObject *roof, nGZSceneGraph::cIIndexedMeshBuilder *mesh);

// 0x3fe400, kind 5 (hipped): the gable's ridge pulled in by half the run at both ends, two end triangles and two
// slopes. With the orientation clear it also sets the mesh's colour set 0 to magenta (1, 0, 1, 0) first.
void __cdecl DrawHipped(const nTSWorld::tRoofObject *roof, nGZSceneGraph::cIIndexedMeshBuilder *mesh);

// 0x3ff530, kind 6 (mansard): four slopes up to a flat top inset 3.5 from each eave at z 3 (the top itself is not
// drawn); nothing at all when the footprint is under 1 along either axis.
void __cdecl DrawMansard(const nTSWorld::tRoofObject *roof, nGZSceneGraph::cIIndexedMeshBuilder *mesh);

// 0x3feac0: a gable over the box (x0, y0)-(x1, y1) at z 0, its ridge along the longer side (along x when the x extent
// is at least the y extent, else along y, NaN extents included) at half the shorter side's height: two slopes and two
// gable-end triangles. The only writer with texture coordinates (set 0): each corner's plan (x, y), the end triangles'
// apexes pulled in by the height. Also called by 0x6a5980.
void __cdecl DrawFlatBox(nGZSceneGraph::cIIndexedMeshBuilder *mesh, float x0, float y0, float x1, float y1);

// 0x3fc8b0, kind 15 (flat): DrawFlatBox over the roof object's footprint.
void __cdecl DrawFlat(const nTSWorld::tRoofObject *roof, nGZSceneGraph::cIIndexedMeshBuilder *mesh);

// 0x3f8bd0, kind 7 (conical): a 32-sided cone around the footprint's middle at z 0, its radius half the footprint's diagonal,
// its apex the radius times the pitch high, with a flat 32-sided floor; the side's normals are per ring point.
void __cdecl DrawConical(const nTSWorld::tRoofObject *roof, nGZSceneGraph::cIIndexedMeshBuilder *mesh);

// 0x3fdfe0, kind 8 (dome): a hemisphere around the footprint's middle, radius half the diagonal, as nine rings of 32 points
// (the equator up to the pole, pi/16 apart) with a normal per point. Its floor is drawn wrongly (see the source).
void __cdecl DrawDome(const nTSWorld::tRoofObject *roof, nGZSceneGraph::cIIndexedMeshBuilder *mesh);

// 0x3ff980, kinds 9 and 22 (octagonal): an eight-sided pyramid around the footprint's middle at z 0, its ring sized from the x extent
// alone, its apex half the x extent's diagonal times the pitch high, with an eight-sided floor.
void __cdecl DrawOctogonal(const nTSWorld::tRoofObject *roof, nGZSceneGraph::cIIndexedMeshBuilder *mesh);

// 0x3fcda0, kind 2 (half hipped): a hipped roof cut along its ridge, the cut on an x side (orientation set) or a y side,
// at the max end when that axis's no-eaves byte (+0x26 for x, +0x27 for y) is set. The rise is the larger halved vertex
// count (the roof's slots 0 / 1) capped by the smaller count less 1, times the pitch, plus the eaves drop; below the
// cap the ridge lies along the cut, a hip's run (height / twice the pitch) in from each end, with a hip triangle at
// each end; otherwise it runs from the cut's middle a hip's run in, between two slopes and one hip.
void __cdecl DrawHalfHipped(const nTSWorld::tRoofObject *roof, nGZSceneGraph::cIIndexedMeshBuilder *mesh);

// 0x3f94a0, kind 0xd (diagonal half gable): one quad over the diamond of a cDiagonalHalfGableRoofType it builds on the
// roof's corners (and releases), rising along axis1 (orientation set) or axis0 from z -1 to the cells along that axis
// times twice the pitch times sqrt(2), plus the eaves drop, less 1; the high edge by that axis's no-eaves byte.
void __cdecl DrawDiagonalHalfGable(const nTSWorld::tRoofObject *roof, nGZSceneGraph::cIIndexedMeshBuilder *mesh);

// 0x3f8f50, kinds 0xa and 0xb (diagonal gable and tall gable): the diamond of a cDiagonalGableRoofType (built and released as the half gable's)
// at z -1 and a ridge joining the middles of its edges 2-3 and 0-1 (orientation set) or 0-3 and 1-2, half the cells
// across times twice the pitch times sqrt(2) high, less twice the eaves drop, less 1: two slopes.
void __cdecl DrawDiagonalGable(const nTSWorld::tRoofObject *roof, nGZSceneGraph::cIIndexedMeshBuilder *mesh);

// 0x3faa20, kind 0xc (diagonal hipped): the diagonal gable's shape on a cDiagonalHippedRoofType with the ridge pulled in
// at both ends by half the cells across times sqrt(2), two end triangles and two slopes. With the orientation clear it
// also sets the mesh's colour set 0 to magenta, as DrawHipped.
void __cdecl DrawDiagonalHipped(const nTSWorld::tRoofObject *roof, nGZSceneGraph::cIIndexedMeshBuilder *mesh);

// 0x3f98e0, kind 0xe (diagonal half hipped): DrawHalfHipped on the diamond of a cDiagonalHalfHippedRoofType, the cut on
// edge 2-3 / 0-1 (orientation set, by +0x26) or 0-3 / 1-2 (by +0x27), the vertex counts worked out from the type's cell
// counts (two per cell plus one) and the rise times sqrt(2). One of its four shapes pulls the ridge in at the cut too
// (see the source).
void __cdecl DrawDiagonalHalfHipped(const nTSWorld::tRoofObject *roof, nGZSceneGraph::cIIndexedMeshBuilder *mesh);

// The pagodas (src/sg/RoofImposterMeshPagoda.cpp): six rings of four points, from the eaves up, at the heights of a
// Bezier curve (nTSWorld::RoofBezierPoint) whose control point is the settings' "pagodaSlopeControlX" / "Y" (1 each
// without the settings service) times the curve's run and rise, and the bands of quads between the rings. Their heights
// and curve buffers leak when a call throws, as the original's.

// 0x400880 (pagoda hipped): the rings a fifth of the half run (across the ridge: y with the orientation set) further in
// on all four sides each, the curve rising from -0.5 to the hipped top; four sides per band, normals -x, +x, -y, +y.
void __cdecl DrawPagodaHipped(const nTSWorld::tRoofObject *roof, nGZSceneGraph::cIIndexedMeshBuilder *mesh);

// 0x3ffe20 (pagoda gable): as the hipped, the rings drawn in across the ridge only and the curve from -0.8 to the top
// less 0.8; the two long sides per band.
void __cdecl DrawPagodaGable(const nTSWorld::tRoofObject *roof, nGZSceneGraph::cIIndexedMeshBuilder *mesh);

// 0x400350 (pagoda half gable): one slope over the whole run, eleven heights sampled a tenth apart: each ring's high end
// (by +0x26 / +0x27) at sample i and its low end at 10 - i, the ring a tenth of the run in at both ends; one normal.
void __cdecl DrawPagodaHalfGable(const nTSWorld::tRoofObject *roof, nGZSceneGraph::cIIndexedMeshBuilder *mesh);

// 0x3fbeb0 (diagonal pagoda hipped): the hipped pagoda on the diamond of a cDiagonalHippedRoofType it builds (and
// releases), the pitch capped at 0.5, each ring's corners a fifth of the way along their edges.
void __cdecl DrawDiagPagodaHipped(const nTSWorld::tRoofObject *roof, nGZSceneGraph::cIIndexedMeshBuilder *mesh);

// 0x3fb1b0 (diagonal pagoda gable): the gable pagoda on a cDiagonalGableRoofType's diamond, the curve from 0 to the top
// plus 1, the rings a tenth of the diamond's side in across the ridge.
void __cdecl DrawDiagPagodaGable(const nTSWorld::tRoofObject *roof, nGZSceneGraph::cIIndexedMeshBuilder *mesh);

// 0x3fb7f0 (diagonal pagoda half gable): the half gable pagoda on a cDiagonalHalfGableRoofType's diamond, the curve from
// 0.8; its bands start on the second ring, so the lowest is missing (an original bug).
void __cdecl DrawDiagPagodaHalfGable(const nTSWorld::tRoofObject *roof, nGZSceneGraph::cIIndexedMeshBuilder *mesh);

} // namespace ImposterRoof
} // namespace nTSSG
