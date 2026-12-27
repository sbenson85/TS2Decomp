// nTSCASCore::cTSCASBodyPartSystem: the masks that say which vertices of a part's mesh belong to a named region (lanes 261222r,
// 261222y).
//   0xcf29b0  cTSCASBodyPartSystem::GetRegionMask
//   0xce8850  cTSCASBodyPartSystem::LoadRegionMaskWeights
//   0xce1600  cTSCASBodyPartSystem::RaiseRegion
//   0xce9710  RegionCentre
//   0xce3010  FitRegionToOutfit
#include "cas/AgeBits.h"
#include "cas/cTSBodyPartData.h"
#include "cas/cTSCASBodyPartSystem.h"
#include "cas/cTSCASBodyPartSystemMesh.h"
#include "cas/cTSPartRegionMaskEntry.h"
#include "cas/cTSSkinCatalog.h"
#include "cas/cTSSkinFilters.h"
#include "rz/ServiceGetters.h"
#include "sg/cGeometryNode.h"
#include "sg/cShape.h"
#include "ts/cTSPersistSystem.h"

#include <cstdint>
#include <string>

namespace nTSCASCore {

namespace {

using nGZSceneGraph::cIGeometryDataContainer;
using nGZSceneGraph::cIGeometryNode;
using nGZSceneGraph::cIShape;

// The region a mesh has even when the catalog has no mask for it, and the part id that is all of it.
constexpr const char *kTailRegion = "tail";
constexpr uint32_t kTailId = 4;

// A vertex with less than this weight is not in the region.
constexpr float kLeastWeight = 0.0001f; // 0xda74e0
constexpr float kLeastFitWeight = 0.001f; // the same for FitRegionToOutfit

cITSPersistSystem *PersistSystem()
{
    return CachedService<cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
}
cITSSkinCatalog *SkinCatalog()
{
    return CachedService<cITSSkinCatalog, ts2_rva_10faf74, 0x4bcf1bb0, 0x0bcf1b58>();
}

// The same weight for each vertex of the mesh.
void AppendWeights(RegionMaskEntry *mask, const PartMeshEntry &mesh, float weight)
{
    for (const PartMeshGroup &group : mesh.mGroups) {
        for (size_t i = 0; i < group.size(); ++i) mask->mWeights.push_back(weight);
    }
}

} // namespace

RegionMaskEntry *cTSCASBodyPartSystem::GetRegionMask(uint32_t kind, uint32_t key, uint32_t id, uint32_t partId, const char *region)
{
    const PartIdentity part(kind, key, id);
    RegionMaskMap &masks = *GetOrCreateRegionMaskMap(part.mKind, part.mKey, id, partId);
    const std::string name(region);
    if (const auto known = masks.find(name); known != masks.end()) return &known->second;

    RegionMaskEntry *const mask = &masks[name];
    mask->mRegion.mString = name;
    mask->mKind = part.mKind;
    mask->mKey = part.mKey;
    mask->mId = id;
    mask->mPartId = partId;

    cITSSkinCatalog *const catalog = SkinCatalog();
    SkinPtrVector found;
    const uint32_t categories = mAge == 0 ? 0 : PartIdCategoryMask(id) & mCategoryMask;
    mSkinBaseFilter->Reset();
    mSkinBaseFilter->SetSpecies(AgeIndexBit(mAge));
    mSkinBaseFilter->SetAges(PartKindBit(kind));
    mSkinBaseFilter->SetGenders(PartSubKindCode(key));
    mSkinBaseFilter->SetName(region);
    catalog->FindType7Matching(&found, static_cast<cITSSkinBaseFilter *>(mSkinBaseFilter), false, -1);

    if (!found.empty()) {
        mask->mInCatalog = 1;
        cITSPersistSystem *const persist = PersistSystem();
        for (void *const each : found) {
            auto *const entry = static_cast<cITSPartRegionMaskEntry *>(each);
            if ((entry->GetSkinEntryBase()->GetParts() & categories) != categories) continue;
            mask->mCoversPart = 1;
            cRZAutoRefCount<cIShape> shape;
            persist->GetResource(&entry->GetShapeKey()->type, cIShape::kIid, shape.AsPPVoid(), 0, 0);
            if (!shape) {
                mask->mLoadFailed = 1;
                continue;
            }
            shape->LoadNamedParts();
            auto *const level = static_cast<cIGeometryNode *>(shape->PartObjectAtLod2(partId));
            if (level == nullptr) {
                mask->mLoadFailed = 1;
                continue;
            }
            // The first with the level is the one, whether or not it loads.
            if (!LoadRegionMaskWeights(mask, level)) mask->mLoadFailed = 1;
            break;
        }
    }

    if (!mask->mInCatalog) {
        if (name == kTailRegion) {
            const PartMeshEntry *const mesh = GetOrLoadPartMesh(kind, key, id, partId);
            AppendWeights(mask, *mesh, id == kTailId ? 1.0f : 0.0f);
        }
    } else if (!mask->mCoversPart) {
        AppendWeights(mask, *GetOrLoadPartMesh(kind, key, id, partId), 0.0f);
    }
    return mask;
}

bool cTSCASBodyPartSystem::LoadRegionMaskWeights(RegionMaskEntry *mask, cIGeometryNode *level)
{
    if (level == nullptr) return false;
    cRZAutoRefCount<cIGeometryDataContainer> container;
    level->GetContainer(container.AsOut());
    if (!container) return false;
    const PartMeshEntry *const mesh = GetOrLoadPartMesh(mask->mKind, mask->mKey, mask->mId, mask->mPartId);
    if (mesh->mGroups.empty()) return false;

    AppendWeights(mask, *mesh, 0.0f);
    mask->mHasVertexIdElement = HasVertexIdElement(container.Get());
    mask->mTotalIndices = 0;
    mask->mNonZeroVertexIds = 0;
    mask->mMatchedVertexIds = 0;
    const bool read = mAge == 0 ? FillRegionMaskWeightsByUv(mask, mesh, container.Get())
                                : FillRegionMaskWeightsByVertexId(mask, mesh, container.Get());
    if (!read) mask->mWeights.clear();
    return read;
}

bool cTSCASBodyPartSystem::RaiseRegion(const RegionMaskEntry *mask, PartMeshEntry *mesh, float amount)
{
    if (mask->mWeights.empty()) return false;
    auto weight = mask->mWeights.begin();
    for (PartMeshGroup &group : mesh->mGroups) {
        for (PartMeshVertex &vertex : group) {
            if (weight == mask->mWeights.end()) return true;
            if (!(*weight < kLeastWeight)) vertex.mPosition[2] += *weight * amount;
            ++weight;
        }
    }
    return true;
}

bool RegionCentre(const RegionMaskEntry &mask, float leastWeight, const PartMeshEntry &mesh, float centre[3])
{
    float sum[3] = {};
    int32_t count = 0;
    size_t vertex = 0;
    for (const PartMeshGroup &group : mesh.mGroups) {
        for (const PartMeshVertex &v : group) {
            if (vertex >= mask.mWeights.size()) break;
            if (mask.mWeights[vertex++] < leastWeight) continue;
            for (int i = 0; i < 3; ++i) sum[i] += v.mPosition[i];
            ++count;
        }
    }
    if (count == 0) return false;
    const float share = 1.0f / static_cast<float>(count);
    for (int i = 0; i < 3; ++i) centre[i] = sum[i] * share;
    return true;
}

bool FitRegionToOutfit(const RegionMaskEntry &mask, PartMeshEntry *mesh, cITSBodyPartData *outfit)
{
    // The outfit's shape of the part: a position and a normal by vertex, group after group.
    const uint32_t shape =
        outfit->MakeId(mesh->mKind, static_cast<uint8_t>(mesh->mKey), static_cast<uint8_t>(mesh->mPartId), mesh->mId, true);
    const PartPointVector *const points = outfit->GetPoints(shape);
    if (points == nullptr) return false;
    size_t vertex = 0;
    for (PartMeshGroup &group : mesh->mGroups) {
        for (PartMeshVertex &v : group) {
            if (vertex >= mask.mWeights.size()) break;
            const float weight = mask.mWeights[vertex];
            if (!(weight < kLeastFitWeight)) {
                const PartPoint &target = points->at(vertex * 2);
                for (int i = 0; i < 3; ++i) v.mPosition[i] = (1.0f - weight) * v.mPosition[i] + weight * target.mXyz[i];
            }
            ++vertex;
        }
    }
    return true;
}

} // namespace nTSCASCore
