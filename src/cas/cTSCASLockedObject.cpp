// nTSCASCore::cTSCASLockedObject: a mesh worn on a part, and what the body part system asks of it. See
// cTSCASBodyPartSystemTypes.h.
#include "cas/SkinTextureLayers.h" // FindMaterialName
#include "cas/cTSCASBodyPartSystemRanges.h"
#include "cas/cTSCASBodyPartSystemResources.h"
#include "cas/cTSCASLockedObjectData.h"
#include "cas/cTSSkinBase.h" // GetZeroResourceKey
#include "sg/cGeometryNode.h"

#include <map>
#include <optional>

namespace nTSCASCore {

namespace {

using nGZSceneGraph::cGeometryElementHeader;
using nGZSceneGraph::cGeometryGroupInfo;
using nGZSceneGraph::cGeometryVector;
using nGZSceneGraph::cIGeometryDataContainer;
using nGZSceneGraph::cIGeometryNode;
using nGZSceneGraph::cIShape;

constexpr uint32_t kCategoryWithoutData = 1;
constexpr uint32_t kSubtypeWithoutData = 5;
constexpr PartPoint kNormalUp = {{0.0f, 0.0f, 1.0f}};

PartPoint PointAt(const float (&xyz)[3]) { return {{xyz[0], xyz[1], xyz[2]}}; }

// `point` moved as far as `from` is from `to`.
PartPoint Moved(const PartPoint &point, const PartPoint &from, const PartPoint &to)
{
    PartPoint moved;
    for (int axis = 0; axis < 3; ++axis) moved.mXyz[axis] = point.mXyz[axis] + (to.mXyz[axis] - from.mXyz[axis]);
    return moved;
}

// Where the anchors of each point put it: in the middle of the places they give.
class AnchoredPlaces {
public:
    void Add(uint16_t point, const PartPoint &place)
    {
        const auto [found, isFirst] = mSums.try_emplace(point, Sum{place, 1});
        if (isFirst) return;
        Sum &sum = found->second;
        for (int axis = 0; axis < 3; ++axis) sum.mTotal.mXyz[axis] += place.mXyz[axis];
        ++sum.mCount;
    }

    void WriteTo(PartPointVector &points) const
    {
        for (const auto &[point, sum] : mSums) {
            for (int axis = 0; axis < 3; ++axis) points[point].mXyz[axis] = sum.mTotal.mXyz[axis] / static_cast<float>(sum.mCount);
        }
    }

private:
    struct Sum {
        PartPoint mTotal;
        uint32_t mCount;
    };
    std::map<uint16_t, Sum> mSums;
};

// The points of one vertex element of a group, by the numbers the group's corners give its vertices.
class ElementPoints {
public:
    ElementPoints(cIGeometryDataContainer *geometry, uint32_t linkage, uint32_t identity)
        : mElement(FindElement(geometry, linkage, identity, kBlockFormatPoint))
    {
        geometry->GetLinkageAliases(&mAliases.mRange, linkage, mElement.mSetFormat);
        ScopedRange<uint16_t> indices;
        geometry->GetElementIndices(&indices.mRange, mElement.mIndex);
        ReadIndices(indices, mIndices);
        ScopedRange<cGeometryVector<3>> points;
        geometry->GetElementVectors3(&points.mRange, mElement.mIndex);
        ReadPoints(points, mPoints);
    }

    void Set(uint32_t vertex, const PartPoint &point) { mPoints[mAliases.At(vertex)] = point; }

    void StoreIn(cIGeometryDataContainer *geometry) const
    {
        if (mPoints.size() != mElement.mNumber) return;
        Upload(geometry, mElement.mIndex, mPoints, mIndices);
    }

private:
    cGeometryElementHeader mElement;
    ScopedRange<uint16_t> mAliases;
    IndexList mIndices;
    PartPointVector mPoints;
};

} // namespace

// 0xcfdbc0
cTSCASLockedObject::cTSCASLockedObject() {}

// 0xcfe170
cTSCASLockedObject::~cTSCASLockedObject() noexcept {}

uint32_t cTSCASLockedObject::Category() const { return mData ? mData->mCategory : kCategoryWithoutData; }

uint32_t cTSCASLockedObject::Subtype() const { return mData ? mData->mSubtype : kSubtypeWithoutData; }

const cGZPersistResourceKey &cTSCASLockedObject::Family() const
{
    return mData ? mData->mWornBy.mPart : *GetZeroResourceKey();
}

void cTSCASLockedObject::AppendSeamPoints(LockedSeamPointVector *out) const
{
    if (!mData) return;
    for (const LockedPointLink &link : mData->mLinks) {
        if (link.mPoint >= mPositions.size()) continue;
        const PartPoint &normal = link.mPoint < mNormals.size() ? mNormals[link.mPoint] : kNormalUp;
        out->push_back({link.mSeamVertexId, link.mPoint, mPositions[link.mPoint], normal});
    }
}

void cTSCASLockedObject::SetSeamPoint(const LockedSeamPoint &point)
{
    if (!mData) return;
    if (point.mPoint < mPositions.size()) mPositions[point.mPoint] = point.mPosition;
    if (point.mPoint < mNormals.size()) mNormals[point.mPoint] = point.mNormal;
}

const LockedObjectKey &cTSCASLockedObject::WornBy() const
{
    static const LockedObjectKey kNobody;
    return mData ? mData->mWornBy : kNobody;
}

const char *cTSCASLockedObject::MaterialOf(const char *subset) const
{
    return mData ? FindMaterialOfSubset(mData->mMaterials, subset) : nullptr;
}

void cTSCASLockedObject::WearCoatColor(const cTSCASLockedObjectManager *manager, int32_t coatColor)
{
    if (!mData || manager == nullptr) return;
    const bool hasMaterials = mShape && mHasMaterials != 0;
    if (!mShape && !parts::IsZero(mData->mShapeKey)) {
        parts::PersistSystem()->GetResource(&mData->mShapeKey.type, cIShape::kIid, mShape.AsPPVoid(), 0, 0);
    }
    if (!mShape) return;
    // Those for coat colour 0 stay, whatever the coat.
    if (hasMaterials && (mCoatColor == 0 || mCoatColor == coatColor)) return;

    const auto &byCoatColor = mData->mMaterialsByCoatColor;
    auto found = byCoatColor.find(coatColor);
    if (found == byCoatColor.end()) found = byCoatColor.begin();
    if (found == byCoatColor.end()) return;
    mCoatColor = found->first;
    mHasMaterials = 1;
    for (const LockedMaterial &material : found->second) {
        cRZString name; // stays empty where there is no such material
        FindMaterialName(material.mMaterial, name);
        mShape->BindMaterial(name.ToChar(), material.mSubset.ToChar());
    }
}

void cTSCASLockedObject::FollowPart(const PartMeshEntry &part, bool move, bool refresh)
{
    if (!mData || part.mGroups.empty() || mPositions.empty()) return;
    if (move) MoveWithPart(part);
    if (refresh && mShape) WriteToShape(part.mPartId);
}

// The points that follow the part first, then the others after them.
void cTSCASLockedObject::MoveWithPart(const PartMeshEntry &part)
{
    AnchoredPlaces followers;
    for (const LockedPointAnchor &anchor : mData->mAnchors) {
        if ((anchor.mKind & kAnchorNearPoint) != 0) continue;
        if (anchor.mPoint >= mPositions.size() || anchor.mGroup >= part.mGroups.size()) continue;
        const PartMeshGroup &group = part.mGroups[anchor.mGroup];
        if (anchor.mVertex >= group.size()) continue;
        const PartMeshVertex &vertex = group[anchor.mVertex];
        if ((anchor.mKind & kAnchorOnVertex) == 0) {
            followers.Add(anchor.mPoint, Moved(mData->mPoints[anchor.mPoint], PointAt(vertex.mOrigin), PointAt(vertex.mPosition)));
            continue;
        }
        mPositions[anchor.mPoint] = PointAt(vertex.mPosition);
        if ((anchor.mKind & kAnchorTakesNormal) != 0 && !mNormals.empty()) mNormals[anchor.mPoint] = PointAt(vertex.mNormal);
    }
    followers.WriteTo(mPositions);

    AnchoredPlaces others;
    for (const LockedPointAnchor &anchor : mData->mAnchors) {
        if ((anchor.mKind & kAnchorNearPoint) == 0) continue;
        others.Add(anchor.mPoint, Moved(mData->mPoints[anchor.mPoint], mData->mPoints[anchor.mVertex], mPositions[anchor.mVertex]));
    }
    others.WriteTo(mPositions);
}

// The points put in the geometry of this level of the shape; those of one group are next to each other.
void cTSCASLockedObject::WriteToShape(uint32_t levelOfDetail)
{
    auto *const level = static_cast<cIGeometryNode *>(mShape->PartObjectAtLod2(levelOfDetail));
    if (level == nullptr) return;
    cRZAutoRefCount<cIGeometryDataContainer> geometry;
    level->GetContainer(geometry.AsOut());
    if (!geometry) return;

    const IdVector &ids = mData->mPointIds; // the vertex, then the group
    for (size_t point = 0; point < ids.size();) {
        const uint32_t group = ids[point] & 0xffff;
        cGeometryGroupInfo info;
        geometry->GetGroupInfo(&info, group);
        ElementPoints positions(geometry.Get(), info.mLinkIndex, kElementPosition);
        std::optional<ElementPoints> normals;
        if (!mNormals.empty()) normals.emplace(geometry.Get(), info.mLinkIndex, kElementNormal);
        for (; point < ids.size() && (ids[point] & 0xffff) == group; ++point) {
            const uint32_t vertex = ids[point] >> 16;
            positions.Set(vertex, mPositions[point]);
            if (normals) normals->Set(vertex, mNormals[point]);
        }
        positions.StoreIn(geometry.Get());
        if (normals) normals->StoreIn(geometry.Get());
    }
    level->SetContainer(geometry.Get());
}

} // namespace nTSCASCore
