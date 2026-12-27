#pragma once
// The caches behind a Create-a-Sim part's mesh: the shape the skin catalog names for a part (PartShape) and the system's own
// copies of the shapes' geometry (PartGeometryCache). cTSCASBodyPartSystem::GetOrLoadPartMesh builds a PartMeshEntry from them.
#include "cas/cITSCASBodyPartSystem.h" // CasAlloc
#include "gz/cGZPersistResourceManager.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "sg/cGeometryDataContainerClass.h"
#include "sg/cShape.h"

#include <cstdint>
#include <functional>
#include <map>
#include <utility>
#include <vector>

namespace nTSCASCore {

// A part as the tables know it: kind 7 shares kind 3's entries, and only id 0 has a key of its own.
struct PartIdentity {
    uint32_t mKind, mKey, mId;
    PartIdentity(uint32_t kind, uint32_t key, uint32_t id) : mKind(kind == 7 ? 3 : kind), mKey(id == 0 ? key : 0), mId(id) {}
    int32_t TableKey() const
    {
        return static_cast<int32_t>(((mId & 0xff) << 7 | (mKind & 0x7f)) << 1 | (mKey & 1));
    }
};

// A subset of a shape and the name of the material bound to it.
struct SubsetMaterial {
    cRZAutoRefCount<cRZString> mSubset;
    cRZAutoRefCount<cRZString> mMaterial;
};
using SubsetMaterialVector = std::vector<SubsetMaterial, CasAlloc<SubsetMaterial>>; // growth 0xb5b400
static_assert(sizeof(SubsetMaterial) == 8, "SubsetMaterial size");

// The name of the material bound to `subset`, or null.
const char *FindMaterialOfSubset(const SubsetMaterialVector &materials, const char *subset);

// 0xb5e330 (cdecl): the shape's subsets whose material the material manager knows, appended to `out` (nothing without a
// shape).
void __cdecl AppendSubsetMaterials(nGZSceneGraph::cIShape *shape, SubsetMaterialVector *out);

// A part's shape resource and what its subsets were bound to when it was loaded.
struct PartShape {
    SubsetMaterialVector mMaterials;                   // +0x00
    cRZAutoRefCount<nGZSceneGraph::cIShape> mShape;    // +0x0c  null until loaded

    // 0xcf3520 (ret 4): a shape of our own (the persist system's private copy) with its parts loaded, and its subsets'
    // materials.
    void Load(const cGZPersistResourceKey &key);
    // 0xcf1bd0 (ret 4): the name of the material bound to `subset`, or null.
    const char *MaterialOf(const char *subset) const;
};
static_assert(sizeof(PartShape) == 0x10, "PartShape size");
// System +0x28: the shapes by part (PartTableKey); nodes from 0xcfca50, erase 0xcdb5e0.
using PartShapeMap = std::map<int32_t, PartShape, std::less<int32_t>, CasAlloc<std::pair<const int32_t, PartShape>>>;
static_assert(sizeof(PartShapeMap) == 8 && sizeof(std::_Tree_node<PartShapeMap::value_type, void *>) == 0x24,
              "PartShapeMap layout");

// The order of the resource keys in the original's maps: type, group, resource, instance (0x1d5d10).
struct PartGeometryKeyLess {
    bool operator()(const cGZPersistResourceKey &a, const cGZPersistResourceKey &b) const;
};

// The geometry of the parts' shapes: a clone of each container, which slot 31 (RefreshGeometry) may write to without
// changing the resource. System +0x158.
struct PartGeometryCache {
    using Map = std::map<cGZPersistResourceKey, cRZAutoRefCount<nGZSceneGraph::cIGeometryDataContainer>, PartGeometryKeyLess,
                         CasAlloc<std::pair<const cGZPersistResourceKey, cRZAutoRefCount<nGZSceneGraph::cIGeometryDataContainer>>>>;

    Map *mContainers = nullptr; // null until the first use

    PartGeometryCache() {}                       // 0xd0a970
    ~PartGeometryCache() { delete mContainers; } // 0xd0a980
    PartGeometryCache(const PartGeometryCache &) = delete;
    PartGeometryCache &operator=(const PartGeometryCache &) = delete;

    // 0xd0a9e0
    void Clear()
    {
        delete mContainers;
        mContainers = nullptr;
    }
    // 0xd0aa50 (ret 4): the system's copy of the container with this key, cloned from the resource the first time. The cache
    // holds the reference. Null when there is no such resource or it does not clone.
    nGZSceneGraph::cIGeometryDataContainer *Get(const cGZPersistResourceKey &key);
};
static_assert(sizeof(PartGeometryCache) == 4 && sizeof(PartGeometryCache::Map) == 8 &&
                  sizeof(std::_Tree_node<PartGeometryCache::Map::value_type, void *>) == 0x24, // erase 0xd0a8e0
              "PartGeometryCache layout");

} // namespace nTSCASCore
