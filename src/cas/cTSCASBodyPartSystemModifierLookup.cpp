// nTSCASCore::cTSCASBodyPartSystem: a part's modifier by name, made from the skin catalog's entries the first time (lane 261222y).
//   0xcf07a0  cTSCASBodyPartSystem::GetOrLoadPartModifier
#include "cas/AgeBits.h"
#include "cas/cTSCASBodyPartSystem.h"
#include "cas/cTSCASBodyPartSystemMesh.h"
#include "cas/cTSCASBodyPartSystemResources.h"
#include "cas/cTSPartModifierEntry.h"
#include "cas/cTSSkinCatalog.h"
#include "cas/cTSSkinFilters.h"
#include "misc/Quaternion.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cGeometryNode.h"
#include "sg/cShape.h"

#include <cstdint>
#include <cstring>

namespace nTSCASCore {

using namespace parts;

namespace {

using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIGeometryNode;
using nGZSceneGraph::cIShape;

// The part kind (an age) whose modifiers do nothing: babies.
constexpr uint32_t kBabyKind = 5;

// Which directions of a modifier a catalog entry's shape is for (cITSPartModifierEntry::GetValidRange).
constexpr uint32_t kPositiveRange = 1;
constexpr uint32_t kNegativeRange = 2;
constexpr uint32_t kFullRange = kPositiveRange | kNegativeRange;

// A modifier without its second side serves both directions with the first.
void ClearNegativeSide(PartModifier &modifier)
{
    modifier.mOffsets[1].clear();
    modifier.mBones[1].clear();
}

// The way back from where a shape puts a bone to where the part has it, as the vertices' offsets are.
BoneAdjust ChangeFrom(const BoneAdjust &shape, const BoneAdjust &base)
{
    BoneAdjust change;
    change.mBoneName.mString = shape.mBoneName.mString;
    for (int axis = 0; axis < 3; ++axis) change.mTranslation[axis] = base.mTranslation[axis] - shape.mTranslation[axis];
    const auto &[x, y, z, w] = shape.mRotation;
    math::Quaternion rotation = {-x, -y, -z, w};
    math::Quaternion baseRotation;
    std::memcpy(&baseRotation, base.mRotation, sizeof(baseRotation));
    rotation.PreMultiplyNormalised(&baseRotation);
    std::memcpy(change.mRotation, &rotation, sizeof(rotation));
    return change;
}

// The changes for those of the shape's bones that the part has too.
void AppendBoneChanges(BoneAdjustVector &changes, const BoneAdjustVector &shapeBones, const BoneAdjustVector &baseBones)
{
    for (const BoneAdjust &shape : shapeBones) {
        for (const BoneAdjust &base : baseBones) {
            if (shape.mBoneName.mString != base.mBoneName.mString) continue;
            changes.push_back(ChangeFrom(shape, base));
            break;
        }
    }
}

} // namespace

PartModifier *cTSCASBodyPartSystem::GetOrLoadPartModifier(const char *name, uint32_t kind, uint32_t key, uint32_t id,
                                                          uint32_t partId, bool load)
{
    const PartIdentity part(kind, key, id);
    const auto tableKey = static_cast<uint32_t>(part.TableKey());
    const SurfaceName text(name, std::strlen(name));
    if (const auto parts = mModifiers.find(text); parts != mModifiers.end()) {
        if (const auto levels = parts->second.find(tableKey); levels != parts->second.end()) {
            if (const auto known = levels->second.find(partId); known != levels->second.end()) return &known->second;
        }
    }

    PartModifier &modifier = mModifiers[text][tableKey][partId]; // all zero but for:
    modifier.mName.mString = text.mText.mString;
    modifier.mShapeKind = modifier.mKind = part.mKind;
    modifier.mShapeKey = modifier.mKey = part.mKey;
    modifier.mId = id;
    modifier.mPartId = partId;
    modifier.mPositiveScale = modifier.mNegativeScale = part.mKind == kBabyKind ? 0.0f : 1.0f;
    if (!load || *name == '\0') return &modifier;

    // A modifier's name is the text of the family its catalog entries are in.
    mSkinBaseFilter->Reset();
    mSkinBaseFilter->SetParts(PartIdCategoryMask(id) & mCategoryMask);
    mSkinBaseFilter->SetSpecies(AgeIndexBit(mAge));
    mSkinBaseFilter->SetAges(PartKindBit(part.mKind));
    mSkinBaseFilter->SetGenders(PartSubKindCode(part.mKey));
    mSkinBaseFilter->SetFamily(GuidOf(name));
    SkinPtrVector found;
    SkinCatalog()->FindType9Matching(&found, static_cast<cITSSkinBaseFilter *>(mSkinBaseFilter), false, -1);
    if (found.empty()) return &modifier;

    if (part.mKind != kBabyKind) {
        auto *const first = static_cast<cITSPartModifierEntry *>(found.front());
        modifier.mPositiveScale = first->GetPositiveScale();
        modifier.mNegativeScale = first->GetNegativeScale();
    }

    // One entry for the full range, or one for each direction; whichever loads first.
    bool hasFull = false, hasPositive = false, hasNegative = false;
    cITSPersistSystem *const persist = PersistSystem();
    for (void *const each : found) {
        auto *const entry = static_cast<cITSPartModifierEntry *>(each);
        const uint32_t range = entry->GetValidRange() & kFullRange;
        if (hasPositive && (range & kNegativeRange) == 0) continue;
        if (hasNegative && (range & kPositiveRange) == 0) continue;

        // An entry without a shape or without the level ends it all: what was loaded before stays, on the side it was loaded on.
        const cRZAutoRefCount<cIShape> shape = LoadResource<cIShape>(persist, *entry->GetShapeKey());
        if (!shape) return &modifier;
        shape->LoadNamedParts();
        auto *const level = static_cast<cIGeometryNode *>(shape->PartObjectAtLod2(partId));
        if (level == nullptr) return &modifier;

        modifier.mShapeKind = AgeFlagsToCode(entry->GetCompareAge());
        modifier.mShapeKey = GenderFlagsToCode(entry->GetCompareGender());
        uint32_t side = 0;
        if (range == kFullRange) {
            ClearNegativeSide(modifier);
            hasFull = true;
        } else if (range == kNegativeRange) {
            side = 1;
        }
        LoadModifierOffsets(&modifier, level, side);
        const bool hasOffsets = !modifier.mOffsets[side].empty();
        if (hasOffsets && range == kPositiveRange) hasPositive = true;
        if (hasOffsets && range == kNegativeRange) hasNegative = true;

        // Only level 0 has bones, and only a part with bones stops at a complete modifier: for the others the entries that
        // follow are loaded over it.
        modifier.mBones[side].clear();
        if (partId != 0 || !hasOffsets || mSurfaceSets[id].empty()) continue;
        if (const cGZPersistResourceKey skeleton = *entry->GetSkelKey(); !IsZero(skeleton)) {
            const auto resource = LoadResource<cICompositionTreeNode>(persist, skeleton);
            if (resource) {
                const PartMeshEntry *const mesh = GetOrLoadPartMesh(part.mKind, part.mKey, id, 0);
                BoneAdjustVector shapeBones;
                CollectBoneAdjusts(id, resource.Get(), &shapeBones);
                AppendBoneChanges(modifier.mBones[side], shapeBones, mesh->mBaseBones);
            }
        }
        if (hasFull || (hasPositive && hasNegative)) break;
    }

    if (hasFull) {
        ClearNegativeSide(modifier);
    } else if (hasPositive && hasNegative) {
        modifier.mTwoSided = 1;
    } else if (hasPositive) {
        ClearNegativeSide(modifier);
    } else if (hasNegative) { // the only side there is
        modifier.mOffsets[0] = modifier.mOffsets[1];
        modifier.mBones[0] = modifier.mBones[1];
        ClearNegativeSide(modifier);
    }
    return &modifier;
}

} // namespace nTSCASCore
