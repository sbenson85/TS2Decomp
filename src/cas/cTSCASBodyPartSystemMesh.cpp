// nTSCASCore::cTSCASBodyPartSystem: a part's mesh, from the shape resource the skin catalog names to the vertices and faces
// the modifiers work on (lane 261222h).
//   0xcf04b0  cTSCASBodyPartSystem::GetOrLoadPartMesh
//   0xce4590  cTSCASBodyPartSystem::LoadPartMesh
//   0xcebca0  cTSCASBodyPartSystem::CollectBoneAdjusts
//   0xcf1670  cTSCASBodyPartSystem::GetPartShape
//   0xcf3520  PartShape::Load
//   0xcf1bd0  PartShape::MaterialOf
//   0xb5e330  AppendSubsetMaterials
//   0xd0aa50  PartGeometryCache::Get
//   0xcdf640  PartMeshEntry::~PartMeshEntry
//   0xce0860  PartMaterialUserLess
#include "cas/cTSCASBodyPartSystemMesh.h"

#include "cas/AgeBits.h"
#include "cas/SubsetBindings.h"
#include "cas/cTSCASBodyPartSystem.h"
#include "cas/cTSCASBodyPartSystemRanges.h"
#include "cas/cTSPartNeutralEntry.h"
#include "cas/cTSSkinBase.h"
#include "cas/cTSSkinCatalog.h"
#include "cas/cTSSkinFilters.h"
#include "gz/cIGZPersistResourceManager.h"
#include "misc/UtilitiesE.h" // GetCachedQueriedObject
#include "rz/ServiceGetters.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cDataListExtension.h"
#include "sg/cGeometryNode.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cSGResource.h"
#include "ts/cTSPersistSystem.h"

#include <cstring>

namespace nTSCASCore {

namespace {

using nGZSceneGraph::cGeometryElementHeader;
using nGZSceneGraph::cGeometryGroupInfo;
using nGZSceneGraph::cGeometryVector;
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIDataListExtension;
using nGZSceneGraph::cIGeometryDataContainer;
using nGZSceneGraph::cIGeometryNode;
using nGZSceneGraph::cIShape;
using nGZSceneGraph::cSubsetBinding;

// The data list a shape's level keeps for each bone it adjusts, and what is in it.
constexpr const char *kBoneAdjustList = "bone_adjust";
constexpr const char *kBoneTag = "bone_adjust_bone_tag";
constexpr const char *kBoneTranslation = "bone_adjust_translation";
constexpr const char *kBoneRotation = "bone_adjust_rotation";

cITSPersistSystem *PersistSystem()
{
    return CachedService<cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
}
cIGZPersistResourceManager *ResourceManager()
{
    return static_cast<cIGZPersistResourceManager *>(PersistSystem()->GetResourceManager());
}

cITSSkinCatalog *SkinCatalog()
{
    return CachedService<cITSSkinCatalog, ts2_rva_10faf74, 0x4bcf1bb0, 0x0bcf1b58>();
}

// The vertices and faces of one group of a container, read into `vertices` and `faces`. `uv` carries the last coordinates
// read from group to group: a group without any keeps them.
class GroupLoader {
public:
    explicit GroupLoader(cIGeometryDataContainer *container) : mContainer(container) {}

    void Load(uint32_t index, const cGeometryGroupInfo &info, PartMeshGroup &vertices, PartMeshFaceGroup &faces)
    {
        const uint32_t linkage = info.mLinkIndex;
        const cGeometryElementHeader uv = FindElement(mContainer, linkage, kElementUv, kBlockFormatUv);
        const cGeometryElementHeader position = FindElement(mContainer, linkage, kElementPosition, kBlockFormatPoint);
        const cGeometryElementHeader normal = FindElement(mContainer, linkage, kElementNormal, kBlockFormatPoint);
        const cGeometryElementHeader vertexId = FindElement(mContainer, linkage, kElementVertexId, kBlockFormatWord);
        const cGeometryElementHeader seamVertexId = FindElement(mContainer, linkage, kElementSeamVertexId, kBlockFormatWord);
        if (!FoundElement(position) || !FoundElement(normal)) return;

        // A corner names a vertex of the linkage, which the alias lists map to the elements' entries.
        ScopedRange<uint16_t> corner, positionAlias, normalAlias, uvAlias;
        ScopedRange<cGeometryVector<3>> positions, normals;
        ScopedRange<cGeometryVector<2>> uvs;
        ScopedRange<uint32_t> vertexIds, seamVertexIds;
        mContainer->GetGroupVertexIndices(&corner.mRange, index);
        mContainer->GetLinkageAliases(&positionAlias.mRange, linkage, position.mSetFormat);
        mContainer->GetLinkageAliases(&normalAlias.mRange, linkage, normal.mSetFormat);
        mContainer->GetElementVectors3(&positions.mRange, position.mIndex);
        mContainer->GetElementVectors3(&normals.mRange, normal.mIndex);
        if (FoundElement(uv)) {
            mContainer->GetLinkageAliases(&uvAlias.mRange, linkage, uv.mSetFormat);
            mContainer->GetElementVectors2(&uvs.mRange, uv.mIndex);
        }
        if (FoundElement(vertexId)) mContainer->GetElementWords(&vertexIds.mRange, vertexId.mIndex);
        if (FoundElement(seamVertexId)) mContainer->GetElementWords(&seamVertexIds.mRange, seamVertexId.mIndex);

        faces.reserve(info.mIndexCount);
        vertices.reserve(info.mIndexCount);
        while (!corner.AtEnd()) {
            PartMeshFace face = {};
            for (uint16_t &faceCorner : face.mCorners) {
                const uint16_t vertex = corner.Get();
                const uint16_t positionIndex = positionAlias.At(vertex);
                const uint16_t normalIndex = normalAlias.At(vertex);
                const cGeometryVector<3> at = positions.At(positionIndex);
                const cGeometryVector<3> direction = normals.At(normalIndex);
                if (FoundElement(uv)) std::memcpy(mUv, uvs.At(uvAlias.At(vertex)).v, sizeof(mUv));

                PartMeshVertex loaded = {};
                std::memcpy(loaded.mPosition, at.v, sizeof(loaded.mPosition));
                std::memcpy(loaded.mOrigin, at.v, sizeof(loaded.mOrigin));
                std::memcpy(loaded.mNormal, direction.v, sizeof(loaded.mNormal));
                std::memcpy(loaded.mLoadedNormal, direction.v, sizeof(loaded.mLoadedNormal));
                std::memcpy(loaded.mUv, mUv, sizeof(loaded.mUv));
                loaded.mPositionElement = static_cast<uint8_t>(position.mIndex);
                loaded.mPositionIndex = positionIndex;
                loaded.mNormalElement = static_cast<uint8_t>(normal.mIndex);
                loaded.mNormalIndex = normalIndex;
                if (FoundElement(vertexId)) loaded.mVertexId = vertexIds.At(positionIndex);
                if (FoundElement(seamVertexId)) loaded.mSeamVertexId = seamVertexIds.At(positionIndex);

                faceCorner = static_cast<uint16_t>(vertices.size()); // no vertex is shared
                vertices.push_back(loaded);
                corner.Next();
            }
            faces.push_back(face);
        }
    }

private:
    cIGeometryDataContainer *mContainer;
    // DEVIATION(init): 0xce4590 leaves the coordinates uninitialised until a group has some.
    float mUv[2] = {};
};

} // namespace

// ---- The shapes ---------------------------------------------------------------------------------------------------------

void __cdecl AppendSubsetMaterials(cIShape *shape, SubsetMaterialVector *out)
{
    if (shape == nullptr) return;
    nGZSceneGraph::cIMaterialManager *const manager = GetCachedQueriedObject();
    for (SubsetBindings bindings(shape); !bindings.AtEnd(); bindings.Next()) {
        const cSubsetBinding binding = bindings.Get();
        const nGZSceneGraph::MaterialInfo info = manager->GetInfo(static_cast<int32_t>(binding.mMaterial));
        if (info.material == nullptr) continue;
        const char *const name = static_cast<nGZSceneGraph::cIMaterialDefinition *>(info.material)->GetMaterialName();
        SubsetMaterial bound;
        bound.mSubset = new cRZString(binding.mName);
        bound.mMaterial = new cRZString(name);
        out->push_back(bound);
    }
}

void PartShape::Load(const cGZPersistResourceKey &key)
{
    ResourceManager()->GetPrivateResource(key, cIShape::kIid, mShape.AsPPVoid(), 0, 0);
    if (mShape.Get() == nullptr) return;
    mShape->LoadNamedParts();
    AppendSubsetMaterials(mShape.Get(), &mMaterials);
}

const char *PartShape::MaterialOf(const char *subset) const { return FindMaterialOfSubset(mMaterials, subset); }

const char *FindMaterialOfSubset(const SubsetMaterialVector &materials, const char *subset)
{
    if (subset == nullptr) return nullptr;
    for (const SubsetMaterial &bound : materials) {
        if (bound.mSubset.Get() == nullptr || !bound.mSubset->IsEqual(subset, 0xffffffff, true)) continue;
        return bound.mMaterial.Get() != nullptr ? bound.mMaterial->ToChar() : nullptr;
    }
    return nullptr;
}

PartShape *cTSCASBodyPartSystem::GetPartShape(uint32_t kind, uint32_t key, uint32_t id)
{
    const PartIdentity part(kind, key, id);
    PartShape &shape = (*mShapes)[part.TableKey()];
    if (shape.mShape.Get() != nullptr) return &shape;

    // The first neutral part of the catalog for this part and the current age.
    mSkinBaseFilter->Reset();
    mSkinBaseFilter->SetParts(PartIdCategoryMask(id) & mCategoryMask);
    mSkinBaseFilter->SetSpecies(AgeIndexBit(mAge));
    mSkinBaseFilter->SetAges(PartKindBit(part.mKind));
    mSkinBaseFilter->SetGenders(PartSubKindCode(part.mKey));
    SkinPtrVector found;
    SkinCatalog()->FindType6Matching(&found, static_cast<cITSSkinBaseFilter *>(mSkinBaseFilter), true, 1);
    if (!found.empty()) shape.Load(*static_cast<cITSPartNeutralEntry *>(found.front())->GetShapeKey());
    return &shape;
}

// ---- The geometry -------------------------------------------------------------------------------------------------------

bool PartGeometryKeyLess::operator()(const cGZPersistResourceKey &a, const cGZPersistResourceKey &b) const
{
    if (a.type != b.type) return a.type < b.type;
    if (a.group != b.group) return a.group < b.group;
    if (a.resource != b.resource) return a.resource < b.resource;
    return a.instance < b.instance;
}

cIGeometryDataContainer *PartGeometryCache::Get(const cGZPersistResourceKey &key)
{
    if (mContainers == nullptr) mContainers = new Map;
    if (const auto found = mContainers->find(key); found != mContainers->end()) return found->second.Get();

    cRZAutoRefCount<cIGeometryDataContainer> resource;
    ResourceManager()->GetPrivateResource(key, cIGeometryDataContainer::kIid, resource.AsPPVoid(), 0, 0);
    if (resource.Get() == nullptr) return nullptr;
    cRZAutoRefCount<cIGeometryDataContainer> clone;
    resource->Clone(cIGeometryDataContainer::kIid, clone.AsPPVoid());
    if (clone.Get() == nullptr) return nullptr;
    (*mContainers)[key] = clone;
    return clone.Get();
}

// ---- The meshes ---------------------------------------------------------------------------------------------------------

// 0xcdf640: the members, last to first.
PartMeshEntry::~PartMeshEntry() {}

// 0xce0860
bool PartMaterialUserLess::operator()(const PartMaterialUser &a, const PartMaterialUser &b) const
{
    if (a.mKind != b.mKind) return static_cast<int32_t>(a.mKind) < static_cast<int32_t>(b.mKind);
    if (a.mKey != b.mKey) return static_cast<int32_t>(a.mKey) < static_cast<int32_t>(b.mKey);
    if (a.mId != b.mId) return static_cast<int32_t>(a.mId) < static_cast<int32_t>(b.mId);
    if (a.mSubset.mString != b.mSubset.mString) return a.mSubset.mString < b.mSubset.mString;
    return a.mGuid < b.mGuid;
}

bool cTSCASBodyPartSystem::CollectBoneAdjusts(uint32_t id, cICompositionTreeNode *node, BoneAdjustVector *out)
{
    out->clear();
    const SurfaceSet &bones = mSurfaceSets[id];
    // One for all the lists: a translation or rotation that a list does not have is the one of the last list taken before it.
    // DEVIATION(init): with no such list 0xcebca0 leaves it uninitialised; ours is zero.
    BoneAdjust adjust;
    for (cIDataListExtension *list = nGZSceneGraph::FindDataList(node, kBoneAdjustList, nullptr); list != nullptr;
         list = nGZSceneGraph::FindDataList(node, kBoneAdjustList, list)) {
        cRZString tag;
        if (!list->GetString(kBoneTag, &tag)) continue;
        if (bones.find(tag.mString) == bones.end()) continue;
        list->GetVector3(kBoneTranslation, adjust.mTranslation);
        list->GetQuaternion(kBoneRotation, adjust.mRotation);
        adjust.mBoneName.mString = tag.mString;
        out->push_back(adjust);
    }
    return true;
}

void cTSCASBodyPartSystem::LoadPartMesh(PartMeshEntry *entry)
{
    PersistSystem(); // not used here: the call fills the service's cache, even for a part without a shape
    const PartShape *const part = GetPartShape(entry->mKind, entry->mKey, entry->mId);
    cIShape *const shape = part->mShape.Get();
    if (shape == nullptr) return;
    auto *const level = static_cast<cIGeometryNode *>(shape->PartObjectAtLod2(entry->mPartId));
    if (level == nullptr) return;
    cRZAutoRefCount<cIGeometryDataContainer> container;
    level->GetContainer(container.AsOut());
    if (container.Get() == nullptr) return;
    cGZPersistResourceKey key;
    container = mGeometry.Get(*container->GetResource()->CopyKeyTo(&key));
    if (container.Get() == nullptr) return;

    const uint32_t groupCount = container->CountGroups();
    entry->mGroupNames.clear();
    entry->mGroupNames.resize(groupCount);
    entry->mGroups.clear();
    entry->mFaceGroups.clear();
    entry->mGroups.resize(groupCount);
    entry->mFaceGroups.resize(groupCount);
    entry->mUnused30.clear();
    GetCachedQueriedObject(); // the material manager: not used here either, only cached

    // Each subset's material learns that this part uses it.
    for (SubsetBindings bindings(shape); !bindings.AtEnd(); bindings.Next()) {
        const char *const subset = bindings.Get().mName;
        uint8_t isFaceOrEye = 0;
        uint32_t group = 0;
        int32_t layer = 0;
        ClassifySubset(AgeMask(), subset, 1, &isFaceOrEye, &group, &layer);
        PartMaterial *const material =
            GetOrCreatePartMaterial(entry->mKind, entry->mKey, group, layer, part->MaterialOf(subset));
        material->mUsers.insert({entry->mKind, entry->mKey, entry->mId, cRZString(subset), CasGuid{}});
    }

    GroupLoader loader(container.Get());
    for (uint32_t i = 0; i < groupCount; ++i) {
        cGeometryGroupInfo info;
        container->GetGroupInfo(&info, i);
        entry->mGroupNames[i].mString = info.mName;
        if (info.mIndexCount != 0) loader.Load(i, info, entry->mGroups[i], entry->mFaceGroups[i]);
    }

    entry->mBones.clear();
    entry->mBaseBones.clear();
    if (entry->mPartId == 0 && !mSurfaceSets[entry->mId].empty()) {
        const cRZAutoRefCount<cICompositionTreeNode> resource(
            static_cast<cICompositionTreeNode *>(GetPartResource(entry->mKind, entry->mKey, entry->mId)));
        if (resource.Get() != nullptr) {
            CollectBoneAdjusts(entry->mId, resource.Get(), &entry->mBones);
            entry->mBaseBones = entry->mBones;
        }
    }
}

PartMeshEntry *cTSCASBodyPartSystem::GetOrLoadPartMesh(uint32_t kind, uint32_t key, uint32_t id, uint32_t partId)
{
    const PartIdentity part(kind, key, id);
    PartMeshLevelMap &levels = (*mMeshes)[part.TableKey()];
    if (const auto found = levels.find(partId); found != levels.end()) return &found->second;

    PartMeshEntry &entry = levels[partId];
    entry.mStackIndex = 0;
    entry.mKind = part.mKind;
    entry.mKey = part.mKey;
    entry.mId = id;
    entry.mPartId = partId;
    entry.mEnabled = 0;
    LoadPartMesh(&entry);
    return &entry;
}

void cTSCASBodyPartSystem::CollectMeshes(PartMeshPointers *out)
{
    out->clear();
    for (auto &[part, levels] : *mMeshes) {
        for (auto &[level, mesh] : levels) out->push_back(&mesh);
    }
}

} // namespace nTSCASCore
