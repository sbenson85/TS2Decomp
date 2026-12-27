#pragma once
// What the sources that move the parts' meshes share (cTSCASBodyPartSystemPartModifiers, ...Archetypes and ...ModifierStack.cpp):
// vertices of a mesh and of a shape matched by their vertex id or texture coordinates, and a bone moved by a change.
#include "cas/cTSCASBodyPartSystemTypes.h"
#include "compgeom/QuatSlerp4.h"
#include "misc/Quaternion.h"
#include "sg/cGeometryDataContainerClass.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <utility>

namespace nTSCASCore {

// Texture coordinates closer than this are the same, and offsets shorter than this are none.
constexpr float kTolerance = 0.0001f;

inline bool IsNegligible(float value)
{
    return std::fabs(value) < kTolerance;
}

template <class Key, class Value, class Less = std::less<Key>>
using VertexMap = std::map<Key, Value, Less, CasAlloc<std::pair<const Key, Value>>>;

struct CoordinateLess {
    bool operator()(float a, float b) const { return !IsNegligible(a - b) && a < b; }
};
// By texture coordinates: u, then v.
template <class Value> using UvMap = VertexMap<float, VertexMap<float, Value, CoordinateLess>, CoordinateLess>;

template <class Value> const Value *Find(const VertexMap<uint32_t, Value> &byId, uint32_t id)
{
    const auto found = byId.find(id);
    return found != byId.end() ? &found->second : nullptr;
}
template <class Value> const Value *Find(const UvMap<Value> &byUv, const nGZSceneGraph::cGeometryVector<2> &uv)
{
    const auto column = byUv.find(uv.v[0]);
    if (column == byUv.end()) return nullptr;
    const auto found = column->second.find(uv.v[1]);
    return found != column->second.end() ? &found->second : nullptr;
}

// The archetype's points from a shape: the mesh's own, but for the vertices that correspond to the shape's.
// 0xce3580 (ret 0xc, `this` unused): correspondence by texture coordinates.
void LoadPointsByUv(Archetype *archetype, const PartMeshEntry &mesh, nGZSceneGraph::cIGeometryDataContainer *container);
// 0xce3f40 (ret 0xc, `this` unused): by vertex id; also counts how well the shape matches.
void LoadPointsByVertexId(Archetype *archetype, const PartMeshEntry &mesh, nGZSceneGraph::cIGeometryDataContainer *container);

// Moves a bone by `weight` times a change: its translation, and its rotation that far towards the one with the change's put
// before it.
inline void MoveBone(BoneAdjust &bone, const BoneAdjust &change, float weight)
{
    for (int axis = 0; axis < 3; ++axis) bone.mTranslation[axis] += change.mTranslation[axis] * weight;
    math::Quaternion rotation, changeRotation;
    std::memcpy(&rotation, bone.mRotation, sizeof(rotation));
    std::memcpy(&changeRotation, change.mRotation, sizeof(changeRotation));
    rotation.PreMultiplyNormalised(&changeRotation);
    nGZCompGeom::QuatSlerp4(bone.mRotation, weight, bone.mRotation, &rotation.x);
}

} // namespace nTSCASCore
