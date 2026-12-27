// nTSSG::cBaseSGRoofSnow's grid slots (src/sg/SnowRoofFaces.h). Built for speed (/O2), as the original.
#include "sg/SnowRoofFaces.h"

#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "misc/ClassesRound3.h"
#include "numerics/PerlinNoise.h"
#include "sg/RoofGlobals.h"
#include "sg/SgSystemService.h"
#include "sg/SnowLayer.h"
#include "world/RoofMath.h"
#include "world/WorldService.h"
#include "world/cBaseDiagonalRoof.h"
#include "world/cBaseRoofType.h"

#include <cstring>
#include <vector>
#include "ifaces/cIIndexedMeshBuilder.h"
#include "sg/cRoofManager.h"
#include "ifaces/cTSSGSystem.h"
#include "ifaces/tRoofObject.h"

namespace nTSSG {

cBaseSGRoofSnow::cBaseSGRoofSnow() = default;

namespace {

using nGZNumerics::cIPerlinNoise;
using nGZSceneGraph::cIIndexedMeshBuilder;
using nTSWorld::tRoofObject;
using nTSWorld::roof::AddS;
using nTSWorld::roof::MulS;
using nTSWorld::roof::SubS;

constexpr float kHalf = 0.5f;          // 0xd9c694
constexpr float kOne = 1.0f;           // 0xd9c698
constexpr float kRootTwo = 1.4142135f; // 0xdc1f38 (0x3fb504f3)
constexpr float kDiagonalDrop = 0.14f; // 0xdc1f2c (0x3e0f5c29)
constexpr float kSnowCap = 3.4f;       // 0xdc1f48 (0x4059999a)
constexpr float kNormalNoise = 0.45f;  // 0x3ee66666, the immediate handed to 0x3f3060

// Fractal3's fixed arguments here (immediates).
constexpr float kNoiseAmplitude = 1.0f;
constexpr float kNoiseGain = 0.5f;
constexpr int32_t kNoiseOctaves = 2;

// The roof type whose snow is capped at kSnowCap (tRoofObject +0x20).
constexpr int32_t kCappedRoofType = 6;

// An index's fade over the two rings outside the grid: 1 inside, (i + 2) / 2 before it, (count - i + 1) / 2 past it.
float Fade(int32_t i, int32_t count)
{
    if (i < 0) return MulS(static_cast<float>(i + 2), kHalf);
    if (i >= count) return MulS(static_cast<float>(count - i + 1), kHalf);
    return kOne;
}

// An index clamped into the grid (count 0 gives -1).
int32_t Clamp(int32_t i, int32_t count)
{
    const int32_t low = i < 0 ? 0 : i;
    return low <= count - 1 ? low : count - 1;
}

// A float's bits as an ordered integer (negatives below zero by their magnitude), wrapping as the image's does.
uint32_t Ordered(float f)
{
    uint32_t bits;
    std::memcpy(&bits, &f, sizeof(bits));
    return (bits >> 31) ? 0u - (bits & 0x7fffffffu) : bits;
}

// Whether `f` is within [-32, 31] ulps of kSnowCap (on the ordered integer line, wrapping).
bool NearCap(float f)
{
    const uint32_t d = Ordered(f) - Ordered(kSnowCap);
    return d + 32u < 64u;
}

// The noise the roof manager holds (the SG system's slot 58, then its slot 11).
cIPerlinNoise *RoofNoise()
{
    void *system = GetCachedStateService();
    // receiver: nTSSG::cTSSGSystem (the cell 0x10cc458's word): slot 58 returns its nTSSG::cRoofManager (+0xb8).
    void *manager = As<ifaces::cTSSGSystem>(system)->GetRoofManager();
    // receiver: nTSSG::cRoofManager (vtable 0xdb7cb8): slot 11 (shared_vf_229b60, its +0x5c) the noise, not counted.
    return static_cast<cIRoofManager *>(manager)->GetNoise();
}

void EmitTexCoord(cIIndexedMeshBuilder *mesh, int32_t column, int32_t row)
{
    float coord[2] = {static_cast<float>(column), static_cast<float>(row)};
    // receiver: nGZSceneGraph::cIIndexedMeshBuilder (the face handed in): slot 11 AddTexCoord
    As<ifaces::cIIndexedMeshBuilder>(mesh)->AddTexCoord(coord, 1u);
}

// The grid's vertex counts per side (count + 4), wrapping.
int32_t Span(int32_t count) { return static_cast<int32_t>(static_cast<uint32_t>(count) + 4u); }

void MoveAlongNormals(int32_t xs, int32_t ys, SnowPoints &points, cIIndexedMeshBuilder *mesh, cIPerlinNoise *noise)
{
    SnowNoiseAlongNormals(static_cast<uint32_t>(Span(xs)), static_cast<uint32_t>(Span(ys)), &points, mesh, noise,
                          kNormalNoise);
}

void AddFaces(int32_t xs, int32_t ys, SnowPoints &points, cIIndexedMeshBuilder *mesh, int32_t level)
{
    AddSnowGridFaces(static_cast<uint32_t>(Span(xs)), static_cast<uint32_t>(Span(ys)), &points, mesh, level);
}

// The loop end past the grid (count + 2), wrapping.
int32_t PastEnd(int32_t count) { return static_cast<int32_t>(static_cast<uint32_t>(count) + 2u); }

} // namespace

void cBaseSGRoofSnow::AddGridPositions(cIIndexedMeshBuilder *mesh, float x, float y, float z)
{
    // ORIGINAL-BUG: 0x3d5633 asks the world database for its roof manager without a null test (a failed lookup leaves the
    // reference null).
    // receiver: nTSWorld::cIWorldDB (the cell 0x10cc45c's word): slot 36 GetRoofs, its answer unused.
    worldsvc::CachedWorldDB()->GetRoofs();
    // receiver: nTSSG::cBaseSGRoofSnow (this, through the subclass's own vtable): slot 18 its roof object.
    const tRoofObject *roofObject = GetRoofObject();
    const float minX = roofObject->GetMinX();
    const float minY = roofObject->GetMinY();
    const int32_t xs = As<ifaces::tRoofObject>(roofObject)->XVertexCount(); // receiver: nTSWorld::tRoofObject (its own vtable)
    const int32_t ys = As<ifaces::tRoofObject>(roofObject)->YVertexCount(); // receiver: nTSWorld::tRoofObject
    const float pitch = roofObject->mPitch;
    cIPerlinNoise *noise = RoofNoise();
    // receiver: nTSSG::cBaseSGRoofSnow (this, through the subclass's own vtable): slot 17 the heights, a record whose
    // first word is the vertex heights (x fastest), read again for every vertex.
    const auto *heights = GetHeights();
    const float drop = static_cast<float>(nTSWorld::RoofEavesDrop(pitch));

    SnowPoints points;
    const int32_t rowEnd = PastEnd(ys);
    const int32_t columnEnd = PastEnd(xs);
    for (int32_t row = -2; row < rowEnd; ++row) {
        const float rowFade = Fade(row, ys);
        const int32_t rowC = Clamp(row, ys);
        const float py = SubS(AddS(MulS(static_cast<float>(rowC), kHalf), minY), y);
        for (int32_t column = -2; column < columnEnd; ++column) {
            const float columnFade = Fade(column, xs);
            const int32_t columnC = Clamp(column, xs);
            const int32_t index = static_cast<int32_t>(static_cast<uint32_t>(columnC) +
                                                       static_cast<uint32_t>(rowC) * static_cast<uint32_t>(xs));
            const float px = SubS(AddS(MulS(static_cast<float>(columnC), kHalf), minX), x);
            const float pz = AddS(SubS(MulS(pitch, (*heights)[index]), z), drop);
            const float n = noise->Fractal3(px, py, pz, kNoiseAmplitude, kNoiseGain, kNoiseOctaves);
            float lift = MulS(AddS(MulS(n, kHalf), kHalf), MulS(columnFade, rowFade));
            // The roof's type (read again after the noise): type 6's snow top stops at kSnowCap.
            if (roofObject->mType == kCappedRoofType) {
                const float height = MulS(pitch, (*heights)[index]);
                const float top = AddS(height, lift);
                const float capped = kSnowCap < top ? kSnowCap : top; // minss: a NaN top passes through
                if (NearCap(capped)) lift = SubS(kSnowCap, height);
            }
            points.push_back(SnowPoint{px, py, AddS(lift, pz)});
            EmitTexCoord(mesh, column, row);
        }
    }
    MoveAlongNormals(xs, ys, points, mesh, noise);
    // The level is read after the noise along the normals.
    AddFaces(xs, ys, points, mesh, static_cast<int32_t>(roofObject->mLevel));
}

void cBaseSGRoofSnow::AddDiagonalGridPositions(const nTSWorld::cBaseRoofType *roofType,
                                                   cIIndexedMeshBuilder *mesh, float x, float y, float z)
{
    const nTSWorld::cBaseDiagonalRoof *diagonal = static_cast<const nTSWorld::cBaseDiagonalRoof *>(roofType);
    const tRoofObject *roofObject = roofType; // the roof type's roof object base
    const int32_t xs = As<ifaces::tRoofObject>(roofObject)->XVertexCount(); // receiver: nTSWorld::tRoofObject (its own vtable)
    const int32_t ys = As<ifaces::tRoofObject>(roofObject)->YVertexCount(); // receiver: nTSWorld::tRoofObject
    const float scale = MulS(MulS(roofObject->mPitch, kRootTwo), kHalf);
    const int32_t level = static_cast<int32_t>(roofObject->mLevel); // read at the start
    cIPerlinNoise *noise = RoofNoise();
    // receiver: nTSSG::cBaseSGRoofSnow (this, through the subclass's own vtable): slot 17 the heights (as above).
    const auto *heights = GetHeights();
    const float drop = static_cast<float>(nTSWorld::RoofEavesDrop(scale));
    const float *matrix = roofdata::kDiagonalStep;

    SnowPoints points;
    const int32_t rowEnd = PastEnd(ys);
    const int32_t columnEnd = PastEnd(xs);
    for (int32_t row = -2; row < rowEnd; ++row) {
        const float rowFade = Fade(row, ys);
        const int32_t rowC = Clamp(row, ys);
        const float rowF = static_cast<float>(rowC);
        for (int32_t column = -2; column < columnEnd; ++column) {
            const float columnFade = Fade(column, xs);
            const int32_t columnC = Clamp(column, xs);
            const int32_t index = static_cast<int32_t>(static_cast<uint32_t>(columnC) +
                                                       static_cast<uint32_t>(rowC) * static_cast<uint32_t>(xs));
            const float columnF = static_cast<float>(columnC);
            // The diagonal roof type's origin (past cBaseRoofType's 0x50 bytes) and the matrix, read for every vertex.
            const float px = SubS(AddS(AddS(MulS(columnF, matrix[0]), diagonal->mCorner[1][0]), MulS(rowF, matrix[2])), x);
            const float py = SubS(AddS(AddS(MulS(columnF, matrix[1]), diagonal->mCorner[1][1]), MulS(rowF, matrix[3])), y);
            const float pz = SubS(AddS(SubS(MulS(scale, (*heights)[index]), z), drop), kDiagonalDrop);
            const float n = noise->Fractal3(px, py, pz, kNoiseAmplitude, kNoiseGain, kNoiseOctaves);
            const float lift = MulS(AddS(MulS(n, kHalf), kHalf), MulS(columnFade, rowFade));
            points.push_back(SnowPoint{px, py, AddS(lift, pz)});
            EmitTexCoord(mesh, column, row);
        }
    }
    MoveAlongNormals(xs, ys, points, mesh, noise);
    AddFaces(xs, ys, points, mesh, level);
}

} // namespace nTSSG
