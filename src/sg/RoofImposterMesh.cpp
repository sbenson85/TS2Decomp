// The lot imposter's roof shells (src/sg/RoofImposterMesh.h; lanes 261129j, 261129k and 261129l, row LT2a2d). Built for speed
// (/O2), as the original; the floats in the image's SSE operand order (world/RoofMath.h), RoofEavesDrop's x87 answer
// either stored as a float first or added to a float on the x87 and then stored, as each writer does.
#include "sg/RoofImposterMeshParts.h"

#include "game/vtable.h" // As<>: the roof object's vertex counts dispatch through its image table
#include "ifaces/tRoofObject.h"

namespace nTSSG {
namespace ImposterRoof {

using namespace detail;

namespace {

constexpr float kMansardInset = 3.5f;   // 0xdc1f4c
constexpr float kMansardTopZ = 3.0f;    // the mansard's top (an immediate)

} // namespace

void __cdecl DrawGable(const tRoofObject *roof, cIIndexedMeshBuilder *mesh)
{
    const Footprint f(roof);
    const bool ridgeAlongX = roof->mRidgeAlongX != 0;
    const float run = ridgeAlongX ? SubS(f.maxY, f.minY) : SubS(f.maxX, f.minX);
    const float pitch = PitchOf(roof);
    const float drop = static_cast<float>(nTSWorld::RoofEavesDrop(pitch));
    const float ridge = SubS(MulS(AddS(pitch, pitch), MulS(run, kHalf)), AddS(drop, drop));

    AddEaveCorners(mesh, f);
    if (ridgeAlongX) {
        const float midY = MulS(AddS(f.maxY, f.minY), kHalf);
        const float top = SubS(ridge, kHalf);
        AddPoint(mesh, f.maxX, midY, top); // 4
        AddPoint(mesh, f.minX, midY, top); // 5
        AddNormal(mesh, 0.0f, -kSlope, kSlope);
        AddNormal(mesh, 0.0f, kSlope, kSlope);
        AddFace(mesh, {4, 5, 0, 1}, 0); // the -y slope
        AddFace(mesh, {5, 4, 3, 2}, 1); // the +y slope
    } else {
        const float midX = MulS(AddS(f.maxX, f.minX), kHalf);
        const float top = SubS(ridge, kHalf);
        AddPoint(mesh, midX, f.maxY, top); // 4
        AddPoint(mesh, midX, f.minY, top); // 5
        AddNormal(mesh, -kSlope, 0.0f, kSlope);
        AddNormal(mesh, kSlope, 0.0f, kSlope);
        AddFace(mesh, {5, 4, 2, 0}, 0); // the -x slope
        AddFace(mesh, {4, 5, 1, 3}, 1); // the +x slope
    }
}

void __cdecl DrawHalfGable(const tRoofObject *roof, cIIndexedMeshBuilder *mesh)
{
    const Footprint f(roof);
    const bool slopeAlongY = roof->mRidgeAlongX != 0;
    const bool highAtMaxX = roof->mNoEavesX != 0;
    const bool highAtMaxY = roof->mNoEavesY != 0;
    const float run = slopeAlongY ? SubS(f.maxY, f.minY) : SubS(f.maxX, f.minX);
    const float pitch = PitchOf(roof);
    // The x87 sum of the drop (st0) and the float rise, stored as a float.
    const float height = static_cast<float>(nTSWorld::RoofEavesDrop(pitch) + static_cast<double>(MulS(AddS(pitch, pitch), run)));
    const float top = SubS(height, kHalf);

    if (slopeAlongY) {
        const float lowY = highAtMaxY ? kEavesZ : top;  // the z at min y
        const float highY = highAtMaxY ? top : kEavesZ; // the z at max y
        AddPoint(mesh, f.minX, f.minY, lowY);
        AddPoint(mesh, f.maxX, f.minY, lowY);
        AddPoint(mesh, f.maxX, f.maxY, highY);
        AddPoint(mesh, f.minX, f.maxY, highY);
        AddNormal(mesh, 0.0f, highAtMaxY ? -kSlope : kSlope, kSlope);
    } else {
        const float lowX = highAtMaxX ? kEavesZ : top;  // the z at min x
        const float highX = highAtMaxX ? top : kEavesZ; // the z at max x
        AddPoint(mesh, f.minX, f.minY, lowX);
        AddPoint(mesh, f.maxX, f.minY, highX);
        AddPoint(mesh, f.maxX, f.maxY, highX);
        AddPoint(mesh, f.minX, f.maxY, lowX);
        AddNormal(mesh, highAtMaxX ? -kSlope : kSlope, 0.0f, kSlope);
    }
    AddFace(mesh, {0, 1, 2, 3}, 0);
}

void __cdecl DrawHipped(const tRoofObject *roof, cIIndexedMeshBuilder *mesh)
{
    const Footprint f(roof);
    const bool ridgeAlongX = roof->mRidgeAlongX != 0;
    const float halfRun = MulS(ridgeAlongX ? SubS(f.maxY, f.minY) : SubS(f.maxX, f.minX), kHalf);
    const float pitch = PitchOf(roof);
    // The x87 sum of the drop (st0) and the float rise, stored as a float.
    const float height = static_cast<float>(nTSWorld::RoofEavesDrop(pitch) + static_cast<double>(MulS(AddS(pitch, pitch), halfRun)));

    AddEaveCorners(mesh, f);
    if (ridgeAlongX) {
        const float midY = MulS(AddS(f.maxY, f.minY), kHalf);
        const float top = SubS(height, kHalf);
        AddPoint(mesh, SubS(f.maxX, halfRun), midY, top); // 4
        AddPoint(mesh, AddS(halfRun, f.minX), midY, top); // 5
        AddNormal(mesh, -kSlope, 0.0f, kSlope);
        AddNormal(mesh, kSlope, 0.0f, kSlope);
        AddNormal(mesh, 0.0f, -kSlope, kSlope);
        AddNormal(mesh, 0.0f, kSlope, kSlope);
        AddFace(mesh, {5, 2, 0}, 0);    // the -x end
        AddFace(mesh, {4, 1, 3}, 1);    // the +x end
        AddFace(mesh, {4, 5, 0, 1}, 2); // the -y slope
        AddFace(mesh, {5, 4, 3, 2}, 3); // the +y slope
    } else {
        const float midX = MulS(AddS(f.maxX, f.minX), kHalf);
        const float top = SubS(height, kHalf);
        AddPoint(mesh, midX, SubS(f.maxY, halfRun), top); // 4
        AddPoint(mesh, midX, AddS(halfRun, f.minY), top); // 5
        AddNormal(mesh, 0.0f, -kSlope, kSlope);
        AddNormal(mesh, 0.0f, kSlope, kSlope);
        AddNormal(mesh, -kSlope, 0.0f, kSlope);
        AddNormal(mesh, kSlope, 0.0f, kSlope);
        // Only this orientation sets a colour (set 0, magenta): it looks like a debugging leftover. The imposter's
        // material decides whether the colour shows.
        mesh->AddColour(kMagenta, 0u);
        AddFace(mesh, {5, 0, 1}, 0);    // the -y end
        AddFace(mesh, {4, 3, 2}, 1);    // the +y end
        AddFace(mesh, {5, 4, 2, 0}, 2); // the -x slope
        AddFace(mesh, {4, 5, 1, 3}, 3); // the +x slope
    }
}

void __cdecl DrawMansard(const tRoofObject *roof, cIIndexedMeshBuilder *mesh)
{
    const Footprint f(roof);
    const float width = SubS(f.maxX, f.minX);
    const float depth = SubS(f.maxY, f.minY);
    if (kOne > width || kOne > depth) return; // NaN sizes draw

    AddEaveCorners(mesh, f);
    const float insetMinX = AddS(f.minX, kMansardInset);
    const float insetMinY = AddS(f.minY, kMansardInset);
    const float insetMaxX = SubS(f.maxX, kMansardInset);
    const float insetMaxY = SubS(f.maxY, kMansardInset);
    AddPoint(mesh, insetMinX, insetMinY, kMansardTopZ); // 4
    AddPoint(mesh, insetMaxX, insetMinY, kMansardTopZ); // 5
    AddPoint(mesh, insetMinX, insetMaxY, kMansardTopZ); // 6
    AddPoint(mesh, insetMaxX, insetMaxY, kMansardTopZ); // 7
    AddNormal(mesh, 0.0f, -kSlope, kSlope);
    AddNormal(mesh, -kSlope, 0.0f, kSlope);
    AddNormal(mesh, 0.0f, kSlope, kSlope);
    AddNormal(mesh, kSlope, 0.0f, kSlope);
    AddFace(mesh, {0, 1, 5, 4}, 0); // the -y slope
    AddFace(mesh, {0, 4, 6, 2}, 1); // the -x slope
    AddFace(mesh, {2, 6, 7, 3}, 2); // the +y slope
    AddFace(mesh, {3, 7, 5, 1}, 3); // the +x slope
}

void __cdecl DrawFlatBox(cIIndexedMeshBuilder *mesh, float x0, float y0, float x1, float y1)
{
    const float width = SubS(x1, x0);
    const float depth = SubS(y1, y0);
    if (width >= depth) { // the ridge along x; NaN extents take the other way
        const float height = MulS(depth, kHalf);
        const float midY = MulS(AddS(y0, y1), kHalf);
        AddPoint(mesh, x0, y0, 0.0f);
        AddPoint(mesh, x1, y0, 0.0f);
        AddPoint(mesh, x0, y1, 0.0f);
        AddPoint(mesh, x1, y1, 0.0f);
        AddPoint(mesh, x1, midY, height); // 4
        AddPoint(mesh, x0, midY, height); // 5
        AddTexCoord(mesh, x0, y0);
        AddTexCoord(mesh, x1, y0);
        AddTexCoord(mesh, x0, y1);
        AddTexCoord(mesh, x1, y1);
        AddTexCoord(mesh, x1, midY);
        AddTexCoord(mesh, x0, midY);
        AddTexCoord(mesh, SubS(x1, height), midY); // 6: the +x end's apex, pulled in
        AddTexCoord(mesh, AddS(height, x0), midY); // 7: the -x end's
        AddNormal(mesh, 0.0f, -kSlope, kSlope);
        AddNormal(mesh, 0.0f, kSlope, kSlope);
        AddNormal(mesh, -1.0f, 0.0f, 0.0f);
        AddNormal(mesh, 1.0f, 0.0f, 0.0f);
        AddTexturedFace(mesh, {4, 5, 0, 1}, 0, {4, 5, 0, 1}); // the -y slope
        AddTexturedFace(mesh, {5, 4, 3, 2}, 1, {5, 4, 3, 2}); // the +y slope
        AddTexturedFace(mesh, {0, 5, 2}, 2, {0, 7, 2});       // the -x end
        AddTexturedFace(mesh, {1, 3, 4}, 3, {1, 3, 6});       // the +x end
    } else {
        const float height = MulS(width, kHalf);
        const float midX = MulS(AddS(x0, x1), kHalf);
        AddPoint(mesh, x0, y0, 0.0f);
        AddPoint(mesh, x1, y0, 0.0f);
        AddPoint(mesh, x0, y1, 0.0f);
        AddPoint(mesh, x1, y1, 0.0f);
        AddPoint(mesh, midX, y1, height); // 4
        AddPoint(mesh, midX, y0, height); // 5
        AddTexCoord(mesh, x0, y0);
        AddTexCoord(mesh, x1, y0);
        AddTexCoord(mesh, x0, y1);
        AddTexCoord(mesh, x1, y1);
        AddTexCoord(mesh, midX, y1);
        AddTexCoord(mesh, midX, y0);
        AddTexCoord(mesh, midX, SubS(y1, height)); // 6: the +y end's apex, pulled in
        AddTexCoord(mesh, midX, AddS(height, y0)); // 7: the -y end's
        AddNormal(mesh, -kSlope, 0.0f, kSlope);
        AddNormal(mesh, kSlope, 0.0f, kSlope);
        AddNormal(mesh, 0.0f, -1.0f, 0.0f);
        AddNormal(mesh, 0.0f, 1.0f, 0.0f);
        AddTexturedFace(mesh, {5, 4, 2, 0}, 0, {5, 4, 2, 0}); // the -x slope
        AddTexturedFace(mesh, {4, 5, 1, 3}, 1, {4, 5, 1, 3}); // the +x slope
        AddTexturedFace(mesh, {0, 1, 5}, 2, {0, 1, 7});       // the -y end
        AddTexturedFace(mesh, {4, 3, 2}, 3, {6, 3, 2});       // the +y end
    }
}

void __cdecl DrawFlat(const tRoofObject *roof, cIIndexedMeshBuilder *mesh)
{
    const Footprint f(roof);
    DrawFlatBox(mesh, f.minX, f.minY, f.maxX, f.maxY);
}

void __cdecl DrawHalfHipped(const tRoofObject *roof, cIIndexedMeshBuilder *mesh)
{
    const Footprint f(roof);
    // A hipped roof cut along its ridge: the cut (the wall without eaves) on an x side (+0x25 set) or a y side, at the
    // max end when that axis' flag is set. The ridge runs along the cut, or (too short a roof) from the cut's middle in.
    const bool cutOnX = roof->mRidgeAlongX != 0;
    const bool cutAtMaxX = roof->mNoEavesX != 0;
    const bool cutAtMaxY = roof->mNoEavesY != 0;
    const uint32_t xs = static_cast<uint32_t>(As<ifaces::tRoofObject>(roof)->XVertexCount()); // receiver: nTSWorld::tRoofObject
    const uint32_t ys = static_cast<uint32_t>(As<ifaces::tRoofObject>(roof)->YVertexCount()); // receiver: nTSWorld::tRoofObject

    // The rise: the larger of the two halved vertex counts, capped by the smaller count less 1. Below the cap the
    // ridge is long (along the cut, ending a hip's run in from each end).
    const float countX = nTSWorld::roof::FromUnsigned(xs);
    const float countY = nTSWorld::roof::FromUnsigned(ys);
    const float shortRun = SubS(countY < countX ? countY : countX, kOne);
    const float halfY = nTSWorld::roof::FromUnsigned(ys >> 1);
    const float halfX = nTSWorld::roof::FromUnsigned(xs >> 1);
    const float halfRun = halfY > halfX ? halfY : halfX;
    const float pitch = PitchOf(roof);
    const float rise = MulS(halfRun < shortRun ? halfRun : shortRun, pitch);
    // The x87 sum of the drop (st0) and the float rise, stored as a float.
    const float height = static_cast<float>(nTSWorld::RoofEavesDrop(pitch) + static_cast<double>(rise));
    const float inset = height / AddS(pitch, pitch); // a hip's run
    const bool longRidge = halfRun > shortRun;
    const float top = SubS(height, kHalf);

    AddPoint(mesh, f.minX, f.minY, kEavesZ); // 0
    AddPoint(mesh, f.maxX, f.minY, kEavesZ); // 1
    AddPoint(mesh, f.maxX, f.maxY, kEavesZ); // 2
    AddPoint(mesh, f.minX, f.maxY, kEavesZ); // 3
    if (cutOnX) {
        const float midY = MulS(AddS(f.maxY, f.minY), kHalf);
        if (cutAtMaxX) {
            if (longRidge) {
                AddPoint(mesh, f.maxX, AddS(inset, f.minY), top); // 4
                AddPoint(mesh, f.maxX, SubS(f.maxY, inset), top); // 5
            } else {
                AddPoint(mesh, AddS(inset, f.minX), midY, top); // 4
                AddPoint(mesh, f.maxX, midY, top);              // 5
            }
            AddNormal(mesh, 0.0f, -kSlope, kSlope);
            AddNormal(mesh, 0.0f, kSlope, kSlope);
            AddNormal(mesh, -kSlope, 0.0f, kSlope);
            if (longRidge) {
                AddFace(mesh, {0, 1, 4}, 0);    // the -y end
                AddFace(mesh, {2, 3, 5}, 1);    // the +y end
                AddFace(mesh, {0, 4, 5, 3}, 2); // the -x slope
            } else {
                AddFace(mesh, {0, 1, 5, 4}, 0); // the -y slope
                AddFace(mesh, {2, 3, 4, 5}, 1); // the +y slope
                AddFace(mesh, {0, 4, 3}, 2);    // the -x hip
            }
        } else {
            if (longRidge) {
                AddPoint(mesh, f.minX, SubS(f.maxY, inset), top); // 4
                AddPoint(mesh, f.minX, AddS(inset, f.minY), top); // 5
            } else {
                AddPoint(mesh, SubS(f.maxX, inset), midY, top); // 4
                AddPoint(mesh, f.minX, midY, top);              // 5
            }
            AddNormal(mesh, 0.0f, -kSlope, kSlope);
            AddNormal(mesh, 0.0f, kSlope, kSlope);
            AddNormal(mesh, kSlope, 0.0f, kSlope);
            if (longRidge) {
                AddFace(mesh, {0, 1, 5}, 0);    // the -y end
                AddFace(mesh, {2, 3, 4}, 1);    // the +y end
                AddFace(mesh, {1, 2, 4, 5}, 2); // the +x slope
            } else {
                AddFace(mesh, {0, 1, 4, 5}, 0); // the -y slope
                AddFace(mesh, {2, 3, 5, 4}, 1); // the +y slope
                AddFace(mesh, {1, 2, 4}, 2);    // the +x hip
            }
        }
    } else {
        const float midX = MulS(AddS(f.maxX, f.minX), kHalf);
        if (cutAtMaxY) {
            if (longRidge) {
                AddPoint(mesh, AddS(inset, f.minX), f.maxY, top); // 4
                AddPoint(mesh, SubS(f.maxX, inset), f.maxY, top); // 5
            } else {
                AddPoint(mesh, midX, AddS(inset, f.minY), top); // 4
                AddPoint(mesh, midX, f.maxY, top);              // 5
            }
            AddNormal(mesh, -kSlope, 0.0f, kSlope);
            AddNormal(mesh, kSlope, 0.0f, kSlope);
            AddNormal(mesh, 0.0f, -kSlope, kSlope);
            if (longRidge) {
                AddFace(mesh, {0, 4, 3}, 0);    // the -x end
                AddFace(mesh, {1, 2, 5}, 1);    // the +x end
                AddFace(mesh, {0, 1, 5, 4}, 2); // the -y slope
            } else {
                AddFace(mesh, {0, 4, 5, 3}, 0); // the -x slope
                AddFace(mesh, {1, 2, 5, 4}, 1); // the +x slope
                AddFace(mesh, {0, 1, 4}, 2);    // the -y hip
            }
        } else {
            if (longRidge) {
                AddPoint(mesh, AddS(inset, f.minX), f.minY, top); // 4
                AddPoint(mesh, SubS(f.maxX, inset), f.minY, top); // 5
            } else {
                AddPoint(mesh, midX, SubS(f.maxY, inset), top); // 4
                AddPoint(mesh, midX, f.minY, top);              // 5
            }
            AddNormal(mesh, -kSlope, 0.0f, kSlope);
            AddNormal(mesh, kSlope, 0.0f, kSlope);
            AddNormal(mesh, 0.0f, kSlope, kSlope);
            if (longRidge) {
                AddFace(mesh, {0, 4, 3}, 0);    // the -x end
                AddFace(mesh, {1, 2, 5}, 1);    // the +x end
                AddFace(mesh, {2, 3, 4, 5}, 2); // the +y slope
            } else {
                AddFace(mesh, {0, 5, 4, 3}, 0); // the -x slope
                AddFace(mesh, {1, 2, 4, 5}, 1); // the +x slope
                AddFace(mesh, {2, 3, 4}, 2);    // the +y hip
            }
        }
    }
}

} // namespace ImposterRoof
} // namespace nTSSG
