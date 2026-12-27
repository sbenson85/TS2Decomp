#pragma once
// The lot imposter's roof shells' shared parts (src/sg/RoofImposterMesh.h): the mesh builder's points and faces, the
// footprint and the diagonal writers' type. Internal to src/sg/RoofImposterMesh*.cpp, one file per family (plain,
// round, diagonal, pagoda).
#include "sg/RoofImposterMesh.h"

#include "gz/cIGZUnknown.h"
#include "misc/ClassesRound3.h"
#include "sg/cIndexedMeshBuilder.h"
#include "world/RoofMath.h"
#include "world/cBaseDiagonalRoof.h"
#include "world/cBaseRoofType.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <new>

namespace nTSSG {
namespace ImposterRoof {
namespace detail {

using nGZSceneGraph::cIIndexedMeshBuilder;
using nTSWorld::tRoofObject;
using nTSWorld::roof::AddS;
using nTSWorld::roof::MulS;
using nTSWorld::roof::SubS;

constexpr float kHalf = 0.5f;           // 0xd9c694
constexpr float kOne = 1.0f;            // 0xd9c698
constexpr float kEavesZ = -0.5f;        // the eaves' height (an immediate)
constexpr float kSlope = 0.70710677f;   // 0x3f3504f3: the normals' components, 45 degrees
constexpr float kMagenta[4] = {1.0f, 0.0f, 1.0f, 0.0f}; // 0xdc20a0
constexpr float kDiagonalSlope = 0.57735026f; // 0x3f13cd3a: 1 / sqrt(3), its normal's components
// The roof type numbers the diagonal writers' types are built as (the half hipped's Construct takes none).
constexpr int32_t kDiagonalGable = 0xa;
constexpr int32_t kDiagonalHipped = 0xc;
constexpr int32_t kDiagonalHalfGable = 0xd;

// The roof's pitch (+0x28, a float).
inline float PitchOf(const tRoofObject *roof)
{
    float pitch;
    std::memcpy(&pitch, &roof->mPitch, sizeof pitch);
    return pitch;
}

// The footprint the writers draw (the roof object's getters, the eaves included).
struct Footprint {
    float minX, maxX, minY, maxY;
    explicit Footprint(const tRoofObject *roof)
        : minX(roof->GetMinX()), maxX(roof->GetMaxX()), minY(roof->GetMinY()), maxY(roof->GetMaxY())
    {
    }
};

// Every mesh call below is on the builder face the caller hands in (nGZSceneGraph::cIIndexedMeshBuilder,
// sg/cIndexedMeshBuilder.h).
inline void AddPoint(cIIndexedMeshBuilder *mesh, float x, float y, float z)
{
    const float point[3] = {x, y, z};
    mesh->AddPosition(point);
}

// The four eave corners, in the order every writer uses: (min, min), (max, min), (min, max), (max, max).
inline void AddEaveCorners(cIIndexedMeshBuilder *mesh, const Footprint &f)
{
    AddPoint(mesh, f.minX, f.minY, kEavesZ);
    AddPoint(mesh, f.maxX, f.minY, kEavesZ);
    AddPoint(mesh, f.minX, f.maxY, kEavesZ);
    AddPoint(mesh, f.maxX, f.maxY, kEavesZ);
}

inline void AddNormal(cIIndexedMeshBuilder *mesh, float x, float y, float z)
{
    const float normal[3] = {x, y, z};
    mesh->AddNormal(normal);
}

// One flat face: its corners' position indices, then the one normal for each corner, as a group of its own.
template <size_t N> void AddFace(cIIndexedMeshBuilder *mesh, const uint32_t (&corners)[N], uint32_t normal)
{
    mesh->MarkUnknown();
    for (uint32_t corner : corners) mesh->AddPositionIndex(corner);
    for (size_t i = 0; i < N; ++i) mesh->AddNormalIndex(normal);
    mesh->CommitGroup();
}

// A face whose corners each have their own normal, at the same index as the corner's position (the round shells).
template <size_t N> void AddSmoothFace(cIIndexedMeshBuilder *mesh, const uint32_t (&corners)[N])
{
    mesh->MarkUnknown();
    for (uint32_t corner : corners) mesh->AddPositionIndex(corner);
    for (uint32_t corner : corners) mesh->AddNormalIndex(corner);
    mesh->CommitGroup();
}

// DrawFlatBox's texture coordinates, all in set 0.
inline void AddTexCoord(cIIndexedMeshBuilder *mesh, float u, float v)
{
    const float coord[2] = {u, v};
    mesh->AddTexCoord(coord, 0u);
}

// AddFace with a texture coordinate index (set 0) for each corner after the normals.
template <size_t N>
inline void AddTexturedFace(cIIndexedMeshBuilder *mesh, const uint32_t (&corners)[N], uint32_t normal, const uint32_t (&coords)[N])
{
    mesh->MarkUnknown();
    for (uint32_t corner : corners) mesh->AddPositionIndex(corner);
    for (size_t i = 0; i < N; ++i) mesh->AddNormalIndex(normal);
    for (uint32_t coord : coords) mesh->AddTexCoordIndex(coord, 0u);
    mesh->CommitGroup();
}

// The diagonal writers' roof type: one of the diagonal types built on the roof's two corners (with the type number
// where its constructor takes one) for the diamond's corners and cell counts, referenced for the writer's run and let go
// on the way out, by a throw too. Our operator new throws rather than returning null, so the original's null check
// before AddRef has nothing to skip.
template <class Type> class DiagonalType {
public:
    template <class... TypeNumber> DiagonalType(const tRoofObject *roof, TypeNumber... typeNumber)
    {
        void *const memory = ::operator new(sizeof(Type));
        try {
            mType = ::new (memory) Type(0, roof->Corner0(), roof->Corner1(), typeNumber...);
        } catch (...) {
            ::operator delete(memory, sizeof(Type)); // the sized form, as the originals' unwind
            throw;
        }
        mType->AddRef();
    }
    ~DiagonalType() { mType->Release(); }
    DiagonalType(const DiagonalType &) = delete;
    DiagonalType &operator=(const DiagonalType &) = delete;
    Type *operator->() const { return mType; }

private:
    Type *mType;
};

} // namespace detail
} // namespace ImposterRoof
} // namespace nTSSG
