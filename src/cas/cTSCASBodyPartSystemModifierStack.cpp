// nTSCASCore::cTSCASBodyPartSystem: the modifier stack applied to the parts' meshes, and the meshes' points handed over (lane
// 261224s).
//   0xcfbbb0  cTSCASBodyPartSystem::ApplyModifierStack
//   0xce18c0  cTSCASBodyPartSystem::ApplyArchetype
//   0xced3b0  cTSCASBodyPartSystem::GetActiveRegion
//   0xceab00  cTSCASBodyPartSystem::RegionMovesBone
//   0xce5830  cTSCASBodyPartSystem::ExportPartPoints
//   0xcf31d0  PartModifier::ScaledWeight
#include "cas/cTSBodyPartData.h"
#include "cas/cTSCASBodyPartSystem.h"
#include "cas/cTSCASBodyPartSystemMesh.h"
#include "cas/cTSCASBodyPartSystemVertexMaps.h"
#include "rz/cRZIniFile.h" // rzini::SplitOff
#include "sg/cShape.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

namespace nTSCASCore {

namespace {

// The kinds of the stack's records that change a mesh (BodyPartEntry::mKind).
constexpr int32_t kRegionRecord = 0;       // the regions the records above it work on
constexpr int32_t kArchetypeRecord = 1;
constexpr int32_t kMergedModifierRecord = 2;
constexpr int32_t kModifierRecord = 7;

constexpr const char *kRegionSeparator = ";"; // between the regions of a group
constexpr const char *kHairNeckRegion = "hairneck";

BoneAdjust *FindBone(BoneAdjustVector &bones, const cRZString &name)
{
    const auto found = std::find_if(bones.begin(), bones.end(),
                                    [&](const BoneAdjust &bone) { return bone.mBoneName.mString == name.mString; });
    return found != bones.end() ? &*found : nullptr;
}

// Moves a bone the fraction `weight` of the way to where `target` has it.
void MoveBoneTowards(BoneAdjust &bone, const BoneAdjust &target, float weight)
{
    for (int axis = 0; axis < 3; ++axis) {
        bone.mTranslation[axis] += weight * (target.mTranslation[axis] - bone.mTranslation[axis]);
    }
    nGZCompGeom::QuatSlerp4(bone.mRotation, weight, bone.mRotation, target.mRotation);
}

// Adds a region's weights to the active region's, up to 1; the first region's mask is taken over whole.
void AddRegion(RegionMaskEntry &active, const RegionMaskEntry &region)
{
    if (active.mWeights.empty()) {
        if (!region.mWeights.empty()) active = region;
        return;
    }
    for (size_t i = 0; i < region.mWeights.size(); ++i) {
        active.mWeights[i] = (std::min)(region.mWeights[i] + active.mWeights[i], 1.0f);
    }
}

} // namespace

float PartModifier::ScaledWeight(float weight) const
{
    return weight * (weight >= 0.0f ? mPositiveScale : mNegativeScale);
}

RegionMaskEntry *cTSCASBodyPartSystem::GetActiveRegion(uint32_t kind, uint32_t key, uint32_t id, uint32_t partId)
{
    const PartIdentity part(kind, key, id);
    const auto [at, isNew] = (*mActiveRegions)[static_cast<uint32_t>(part.TableKey())].try_emplace(partId);
    RegionMaskEntry &region = at->second;
    if (isNew) {
        region.mKind = part.mKind;
        region.mKey = part.mKey;
        region.mId = id;
        region.mPartId = partId;
    }
    return &region;
}

bool cTSCASBodyPartSystem::RegionMovesBone(const RegionMaskEntry &region, const BoneAdjust &bone) const
{
    if (region.mRegion.IsEmpty() || mAge == 0) return true;
    const auto surface = mSurfaceMap.find(bone.mBoneName.mString);
    return surface == mSurfaceMap.end() || region.mRegion.Find(surface->second.mText, 0, true) != -1;
}

void cTSCASBodyPartSystem::ApplyArchetype(const BodyPartEntry *record, PartMeshEntry *mesh)
{
    if (mesh->mGroups.empty()) return;
    mesh->mEnabled = 1;
    const Archetype &archetype =
        *GetOrLoadArchetype(record->Name(), mesh->mKind, mesh->mKey, mesh->mId, mesh->mPartId, true, false);

    // The archetypes are of the fitness 0 body: the newest kind-6 record's weight goes off with them.
    const PartModifier *modifier = nullptr;
    float modifierWeight = 0.0f;
    if (!archetype.mImported && mAge != 0) {
        const BodyPartEntry *const fitness = FindNewestKind6();
        if (fitness != nullptr && fitness->mWeight != 0.0f) {
            modifier = GetOrLoadPartModifier(fitness->Name(), mesh->mKind, mesh->mKey, mesh->mId, mesh->mPartId, true);
            modifierWeight = -modifier->ScaledWeight(fitness->mWeight);
        }
    }

    if (archetype.mPoints.empty()) {
        for (PartMeshGroup &group : mesh->mGroups) {
            for (PartMeshVertex &vertex : group) std::memcpy(vertex.mBase, vertex.mPosition, sizeof(vertex.mBase));
        }
        mesh->mBones = mesh->mBaseBones;
        return;
    }

    const RegionMaskEntry &region = *GetActiveRegion(mesh->mKind, mesh->mKey, mesh->mId, mesh->mPartId);
    const auto &hairNeck = GetRegionMask(mesh->mKind, mesh->mKey, mesh->mId, mesh->mPartId, kHairNeckRegion)->mWeights;
    const PartPoint *const offsets =
        modifier != nullptr && !modifier->mOffsets[0].empty() ? modifier->mOffsets[0].data() : nullptr;
    size_t next = 0;
    for (PartMeshGroup &group : mesh->mGroups) {
        for (PartMeshVertex &vertex : group) {
            const size_t index = next++;
            std::memcpy(vertex.mBase, vertex.mPosition, sizeof(vertex.mBase));
            if (index < hairNeck.size() && hairNeck[index] > 0.0f) continue;
            float weight = index < region.mWeights.size() ? region.mWeights[index] : 1.0f;
            if (weight == 0.0f) continue;
            weight *= record->mWeight;
            const PartPoint &target = archetype.mPoints[2 * index]; // each is followed by its normal
            for (int axis = 0; axis < 3; ++axis) {
                vertex.mPosition[axis] += (target.mXyz[axis] - vertex.mPosition[axis]) * weight;
                if (offsets != nullptr) vertex.mPosition[axis] += offsets[index].mXyz[axis] * (weight * modifierWeight);
            }
        }
    }

    if (mesh->mPartId != 0) return;
    for (const BoneAdjust &target : archetype.mBones) {
        if (!RegionMovesBone(region, target)) continue;
        if (BoneAdjust *const bone = FindBone(mesh->mBones, target.mBoneName)) MoveBoneTowards(*bone, target, record->mWeight);
    }
    if (modifier == nullptr) return;
    for (const BoneAdjust &change : modifier->mBones[0]) {
        if (!RegionMovesBone(region, change)) continue;
        if (BoneAdjust *const bone = FindBone(mesh->mBones, change.mBoneName)) {
            MoveBone(*bone, change, modifierWeight * record->mWeight);
        }
    }
}

void cTSCASBodyPartSystem::ApplyModifierStack(PartMeshEntry *mesh)
{
    if (mesh->mStackIndex == -1) {
        LoadPartMesh(mesh);
        mesh->mStackIndex = 0;
    }
    if (mesh->mGroups.empty()) return;

    // (The original also notes which kind-3 records are on, and never looks at it.)
    for (; static_cast<uint32_t>(mesh->mStackIndex) < mStack->size(); ++mesh->mStackIndex) {
        const BodyPartEntry &record = (*mStack)[static_cast<uint32_t>(mesh->mStackIndex)];
        switch (record.mKind) {
        case kRegionRecord: {
            RegionMaskEntry &active = *GetActiveRegion(mesh->mKind, mesh->mKey, mesh->mId, mesh->mPartId);
            if (active.mRegion.mString == record.Name()) break;
            active.mWeights.clear();
            mRegion.mString = record.Name();
            cRZString rest(record.Name()), region;
            for (rzini::SplitOff(rest, kRegionSeparator, region); !region.IsEmpty(); rzini::SplitOff(rest, kRegionSeparator, region)) {
                AddRegion(active, *GetRegionMask(mesh->mKind, mesh->mKey, mesh->mId, mesh->mPartId, region.ToChar()));
            }
            active.mRegion.mString = record.Name();
            break;
        }
        case kArchetypeRecord: ApplyArchetype(&record, mesh); break;
        case kMergedModifierRecord:
        case kModifierRecord:
            ChangeNamedModifierWeight(&record, mesh, record.mExtra, record.mExtra + record.mWeight);
            break;
        default: break;
        }
    }
}

bool cTSCASBodyPartSystem::ExportPartPoints(cITSBodyPartData *target, uint32_t kind, uint32_t key, uint32_t id, bool apply, bool write)
{
    if (target == nullptr) return false;
    auto *const shape = static_cast<nGZSceneGraph::cIShape *>(GetPart(kind, key, id));
    if (shape == nullptr) return false;
    nGZSceneGraph::ShapeLodVector levels;
    shape->GetPartLods(&levels);
    for (const int32_t level : levels) {
        PartMeshEntry *const mesh = GetOrLoadPartMesh(kind, key, id, level);
        if (apply) {
            ApplyModifierStack(mesh);
            RecomputeNormals(mesh);
        }
        if (!write) continue;
        const uint32_t pointsId = target->MakeId(kind, static_cast<uint8_t>(key), static_cast<uint8_t>(level), id, true);
        PartPointVector points;
        for (const PartMeshGroup &group : mesh->mGroups) {
            for (const PartMeshVertex &vertex : group) {
                points.push_back({vertex.mPosition[0], vertex.mPosition[1], vertex.mPosition[2]});
                points.push_back({vertex.mNormal[0], vertex.mNormal[1], vertex.mNormal[2]});
            }
        }
        target->SetPoints(pointsId, &points);
    }
    return true;
}

} // namespace nTSCASCore
