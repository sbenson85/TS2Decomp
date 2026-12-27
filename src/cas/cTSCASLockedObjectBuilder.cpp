// nTSCASCore::cTSCASLockedObjectData::Build (/O2): working out how a mesh hangs on the part it is worn on. See
// cas/cTSCASLockedObjectData.h.
//
// Each point of the worn mesh gets anchors: the vertex of the part it lies on, or the few nearest ones; a point outside the
// mesh's mask, the few nearest points that have some. The body part system moves the point as its anchors move.
#include "cas/cTSCASBodyPartSystem.h" // PartIdCategoryMask
#include "cas/cTSCASBodyPartSystemRanges.h"
#include "cas/cTSCASBodyPartSystemResources.h"
#include "cas/cTSCASLockedObjectData.h"
#include "cas/cTSMeshOverlayEntry.h"
#include "cas/cTSSimOutfitData.h" // OutfitPart, OutfitSpecies
#include "gz/cIGZPersistResourceManager.h"
#include "sg/cGeometryNode.h"
#include "sg/cSGResource.h"
#include "sg/cShape.h"

#include <cmath>
#include <set>

namespace nTSCASCore {

namespace {

using nGZSceneGraph::cGeometryElementHeader;
using nGZSceneGraph::cGeometryGroupInfo;
using nGZSceneGraph::cGeometryVector;
using nGZSceneGraph::cIGeometryDataContainer;
using nGZSceneGraph::cIGeometryNode;
using nGZSceneGraph::cIShape;

constexpr size_t kNearestVertices = 3;
constexpr size_t kNearestPoints = 5;
constexpr float kOnVertexDistanceSquared = 1e-6f;
constexpr float kOnVertexNormalAngle = 0.5235988f; // 30 degrees
constexpr float kMaskPointTolerance = 0.0001f;     // on each axis

// The subtypes of overlay whose normals are kept: two of the meshes a pet wears; 0xb is the one with the pet's own fur
// on it (kSubtypeWithPartMaterials).
constexpr uint32_t kSubtypesWithNormals[] = {0, 0xb};

cIGZPersistResourceManager *ResourceManager()
{
    return static_cast<cIGZPersistResourceManager *>(parts::PersistSystem()->GetResourceManager());
}

cRZAutoRefCount<cIShape> LoadShape(const cGZPersistResourceKey &key)
{
    cRZAutoRefCount<cIShape> shape;
    ResourceManager()->GetPrivateResource(key, cIShape::kIid, shape.AsPPVoid(), 0, 0);
    if (shape) shape->LoadNamedParts();
    return shape;
}

cRZAutoRefCount<cIGeometryDataContainer> GeometryOf(cIShape *shape, uint32_t levelOfDetail)
{
    cRZAutoRefCount<cIGeometryDataContainer> container;
    auto *const level = static_cast<cIGeometryNode *>(shape->PartObjectAtLod2(levelOfDetail));
    if (level != nullptr) level->GetContainer(container.AsOut());
    return container;
}

PartPoint PointOf(const cGeometryVector<3> &vector) { return {{vector.v[0], vector.v[1], vector.v[2]}}; }

float DistanceSquared(const float (&a)[3], const float (&b)[3])
{
    const float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return x * x + y * y + z * z;
}

float Dot(const float (&a)[3], const float (&b)[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

bool IsNear(const PartPoint &a, const PartPoint &b)
{
    return std::abs(a.mXyz[0] - b.mXyz[0]) < kMaskPointTolerance && std::abs(a.mXyz[1] - b.mXyz[1]) < kMaskPointTolerance &&
           std::abs(a.mXyz[2] - b.mXyz[2]) < kMaskPointTolerance;
}

// The mask covers no points at all, or one of them is here.
bool IsMasked(const MaskPointMap &mask, const PartPoint &point)
{
    if (mask.empty()) return true;
    for (const auto &[place, masked] : mask) {
        if (IsNear(masked, point)) return true;
    }
    return false;
}

// The anchors nearest to a point, the nearest first.
class NearestAnchors {
public:
    explicit NearestAnchors(size_t limit) : mLimit(limit) {}

    void Offer(float distanceSquared, const LockedPointAnchor &anchor)
    {
        size_t at = 0;
        while (at < mFound.size() && !(distanceSquared < mFound[at].mDistanceSquared)) ++at;
        if (at == mLimit) return;
        if (at == mFound.size()) {
            mFound.push_back({distanceSquared, anchor});
            return;
        }
        // ORIGINAL-BUG: the farthest one goes even while there is room for it (0xcffcdb and 0xd002b9), so the list only gets
        // longer by an anchor that is farther than all the others.
        mFound.insert(mFound.begin() + at, {distanceSquared, anchor});
        mFound.pop_back();
    }

    template <class Anchors> void AppendTo(Anchors &anchors) const
    {
        for (const Found &found : mFound) anchors.push_back(found.mAnchor);
    }

private:
    struct Found {
        float mDistanceSquared;
        LockedPointAnchor mAnchor;
    };
    size_t mLimit;
    std::vector<Found> mFound;
};

} // namespace

bool __cdecl IsAnchorSubset(uint32_t species, uint32_t parts, const cIGZString *subset)
{
    if (species == kSpeciesHuman || parts != kPartFace) return true;
    for (const char *const name : {"teeth", "tongue", "teethtongue", "eyel", "eyer", "leye", "reye"}) {
        if (subset->IsEqual(name, static_cast<uint32_t>(std::strlen(name)), false)) return false;
    }
    return true;
}

void cTSCASLockedObjectData::Clear()
{
    mPoints.clear();
    mNormals.clear();
    mPointIds.clear();
    mAnchors.clear();
    mLinks.clear();
    mMaterialsByCoatColor.clear();
}

void cTSCASLockedObjectData::Build(const PartMeshEntry &part, const MeshOverlayVector &worn)
{
    Clear();
    if (worn.empty() || worn.front() == nullptr) return;

    cITSMeshOverlayEntry *const overlay = worn.front();
    mFamily = *overlay->GetFamily();
    mCategory = overlay->GetCategory();
    mShapeKey = overlay->GetShapeKey();
    mSubtype = overlay->GetSubtype();
    CollectMaterials(worn);

    if (parts::IsZero(mShapeKey)) return;
    const cRZAutoRefCount<cIShape> shape = LoadShape(mShapeKey);
    if (!shape) return;
    nGZSceneGraph::cShapeLodInfo info = {};
    shape->GetRenderInfo(&info);
    if (info.mPartCount == 0) return;
    AppendSubsetMaterials(shape.Get(), &mMaterials);

    MaskPointMap mask;
    if (!CollectMaskPoints(overlay->GetMaskShapeKey(), &mask)) return;
    const bool isHuman = mWornBy.mSpecies == kSpeciesHuman;
    const bool wantsNormals = !isHuman && (mSubtype == kSubtypesWithNormals[0] || mSubtype == kSubtypesWithNormals[1]);
    PointFlags follows;
    PartPointVector normals;
    if (!CollectPoints(shape.Get(), mask, &follows, wantsNormals ? &normals : nullptr)) return;

    std::vector<bool> groups(part.mGroups.size(), true);
    if (!isHuman) {
        const uint32_t outfitPart = PartIdCategoryMask(part.mId);
        for (size_t i = 0; i < groups.size(); ++i) groups[i] = IsAnchorSubset(mWornBy.mSpecies, outfitPart, &part.mGroupNames[i]);
    }
    for (size_t point = 0; point < mPoints.size(); ++point) {
        if (follows[point]) AnchorToVertices(static_cast<uint16_t>(point), part, groups, normals);
    }
    for (size_t point = 0; point < mPoints.size(); ++point) {
        if (!follows[point]) AnchorToPoints(static_cast<uint16_t>(point), follows);
    }
}

// Every coat colour of the object and the materials it replaces for it.
void cTSCASLockedObjectData::CollectMaterials(const MeshOverlayVector &worn)
{
    for (cITSMeshOverlayEntry *const overlay : worn) {
        if (overlay == nullptr) continue;
        std::vector<LockedMaterial> &materials = mMaterialsByCoatColor[static_cast<int32_t>(overlay->GetCoatColor())];
        materials.clear();
        MaterialOverrideList overrides;
        overlay->GetMaterialOverrides(overrides);
        for (cITSSkinMaterialOverride *const replaced : overrides) {
            LockedMaterial material;
            material.mMaterial = replaced->GetResourceKey();
            material.mSubset = replaced->GetSubset();
            materials.push_back(material);
        }
    }
}

bool cTSCASLockedObjectData::CollectMaskPoints(const cGZPersistResourceKey &key, MaskPointMap *out) const
{
    if (parts::IsZero(key)) return true;
    const cRZAutoRefCount<cIShape> shape = LoadShape(key);
    if (!shape) return true;
    const cRZAutoRefCount<cIGeometryDataContainer> geometry = GeometryOf(shape.Get(), mWornBy.mLevelOfDetail);
    if (!geometry) return false;

    const uint32_t groupCount = geometry->CountGroups();
    for (uint32_t group = 0; group < groupCount; ++group) {
        cGeometryGroupInfo info;
        geometry->GetGroupInfo(&info, group);
        if (info.mIndexCount == 0) continue;
        const uint32_t linkage = info.mLinkIndex;
        const cGeometryElementHeader mask = FindElement(geometry.Get(), linkage, kElementMask, kBlockFormatWord);
        const cGeometryElementHeader position = FindElement(geometry.Get(), linkage, kElementPosition, kBlockFormatPoint);
        if (!FoundElement(mask) || !FoundElement(position)) continue;

        ScopedRange<uint16_t> corner, maskAlias, positionAlias;
        ScopedRange<uint32_t> masks;
        ScopedRange<cGeometryVector<3>> positions;
        geometry->GetGroupVertexIndices(&corner.mRange, group);
        geometry->GetLinkageAliases(&maskAlias.mRange, linkage, mask.mSetFormat);
        geometry->GetLinkageAliases(&positionAlias.mRange, linkage, position.mSetFormat);
        geometry->GetElementWords(&masks.mRange, mask.mIndex);
        geometry->GetElementVectors3(&positions.mRange, position.mIndex);
        for (; !corner.AtEnd(); corner.Next()) {
            const uint16_t vertex = corner.Get();
            const uint32_t alpha = masks.At(maskAlias.At(vertex)) >> 24;
            if (!(static_cast<float>(alpha) / 255.0f > 0.5f)) continue;
            const uint16_t index = positionAlias.At(vertex);
            (*out)[position.mIndex << 16 | index] = PointOf(positions.At(index));
        }
    }
    return true;
}

bool cTSCASLockedObjectData::CollectPoints(cIShape *shape, const MaskPointMap &mask, PointFlags *follows, PartPointVector *normals)
{
    const cRZAutoRefCount<cIGeometryDataContainer> own = GeometryOf(shape, mWornBy.mLevelOfDetail);
    if (!own) return false;
    // The same geometry again, by its key.
    cRZAutoRefCount<cIGeometryDataContainer> geometry;
    cGZPersistResourceKey key;
    ResourceManager()->GetPrivateResource(*own->GetResource()->CopyKeyTo(&key), cIGeometryDataContainer::kIid, geometry.AsPPVoid(),
                                          0, 0);
    if (!geometry) return false;

    std::set<uint32_t> known; // the ids met; many corners share a vertex
    bool allHaveNormals = true;
    const uint32_t groupCount = geometry->CountGroups();
    for (uint32_t group = 0; group < groupCount; ++group) {
        cGeometryGroupInfo info;
        geometry->GetGroupInfo(&info, group);
        if (info.mIndexCount == 0) continue;
        const uint32_t linkage = info.mLinkIndex;
        const cGeometryElementHeader position = FindElement(geometry.Get(), linkage, kElementPosition, kBlockFormatPoint);
        if (!FoundElement(position)) continue;
        const cGeometryElementHeader normal = FindElement(geometry.Get(), linkage, kElementNormal, kBlockFormatPoint);
        const cGeometryElementHeader seamVertexId = FindElement(geometry.Get(), linkage, kElementSeamVertexId, kBlockFormatWord);

        ScopedRange<uint16_t> corner, positionAlias, normalAlias;
        ScopedRange<cGeometryVector<3>> positions, directions;
        ScopedRange<uint32_t> seamVertexIds;
        geometry->GetGroupVertexIndices(&corner.mRange, group);
        geometry->GetLinkageAliases(&positionAlias.mRange, linkage, position.mSetFormat);
        geometry->GetElementVectors3(&positions.mRange, position.mIndex);
        if (FoundElement(normal)) {
            geometry->GetLinkageAliases(&normalAlias.mRange, linkage, normal.mSetFormat);
            geometry->GetElementVectors3(&directions.mRange, normal.mIndex);
        } else {
            allHaveNormals = false;
        }
        if (FoundElement(seamVertexId)) geometry->GetElementWords(&seamVertexIds.mRange, seamVertexId.mIndex);

        for (; !corner.AtEnd(); corner.Next()) {
            const uint16_t vertex = corner.Get();
            const uint32_t id = static_cast<uint32_t>(vertex) << 16 | group;
            if (!known.insert(id).second) continue;

            const uint16_t index = positionAlias.At(vertex);
            const PartPoint point = PointOf(positions.At(index));
            if (FoundElement(seamVertexId)) {
                const uint32_t seam = seamVertexIds.At(index);
                if (seam != 0) mLinks.push_back({static_cast<uint32_t>(mPoints.size()), seam});
            }
            mPoints.push_back(point);
            mPointIds.push_back(id);
            follows->push_back(IsMasked(mask, point));
            if (FoundElement(normal) && normals != nullptr) normals->push_back(PointOf(directions.At(normalAlias.At(vertex))));
        }
    }
    if (!allHaveNormals && normals != nullptr) normals->clear();
    return true;
}

// The vertex of the part under a point, else the nearest few. `groups`: which of the part's to look at.
void cTSCASLockedObjectData::AnchorToVertices(uint16_t point, const PartMeshEntry &part, const std::vector<bool> &groups,
                                              const PartPointVector &normals)
{
    NearestAnchors nearest(kNearestVertices);
    std::set<uint32_t> seen; // the positions looked at; many vertices share one
    for (size_t group = 0; group < part.mGroups.size(); ++group) {
        if (!groups[group]) continue;
        const PartMeshGroup &vertices = part.mGroups[group];
        for (size_t i = 0; i < vertices.size(); ++i) {
            const PartMeshVertex &vertex = vertices[i];
            if (!seen.insert(static_cast<uint32_t>(vertex.mPositionIndex) << 16 | vertex.mPositionElement).second) continue;
            LockedPointAnchor anchor{point, kAnchorNearVertex, static_cast<uint8_t>(group), static_cast<uint16_t>(i)};
            const float distanceSquared = DistanceSquared(mPoints[point].mXyz, vertex.mOrigin);
            if (!(distanceSquared < kOnVertexDistanceSquared)) {
                nearest.Offer(distanceSquared, anchor);
                continue;
            }
            anchor.mKind = kAnchorOnVertex;
            if (!normals.empty() && std::cos(kOnVertexNormalAngle) <= Dot(normals[point].mXyz, vertex.mLoadedNormal)) {
                anchor.mKind = kAnchorOnVertexNormal;
                if (mNormals.empty()) mNormals = normals;
            }
            mAnchors.push_back(anchor);
            return;
        }
    }
    nearest.AppendTo(mAnchors);
}

// The nearest few of the points that have anchors.
void cTSCASLockedObjectData::AnchorToPoints(uint16_t point, const PointFlags &anchored)
{
    NearestAnchors nearest(kNearestPoints);
    for (size_t other = 0; other < mPoints.size(); ++other) {
        if (!anchored[other]) continue;
        nearest.Offer(DistanceSquared(mPoints[other].mXyz, mPoints[point].mXyz),
                      {point, kAnchorNearPoint, 0, static_cast<uint16_t>(other)});
    }
    nearest.AppendTo(mAnchors);
}

} // namespace nTSCASCore
