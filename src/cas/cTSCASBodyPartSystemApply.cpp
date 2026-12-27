// nTSCASCore::cTSCASBodyPartSystem: slot 24 of the cITSCASBodyPartSystem face (lane JA), which pushes a part's entries
// through the system's entry helpers. The face's `this` is the subobject at +0x1c; see cTSCASBodyPartSystem.h.
#include "cas/cTSCASBodyPartSystem.h"

#include "sg/cShape.h"

namespace nTSCASCore {

void BodyPartSystemIface::ApplyPart(uint32_t kind, uint32_t key, uint32_t id, uint8_t allKinds, uint8_t allKeys, uint8_t allIds,
                                    uint8_t rebuild, uint8_t refresh, uint8_t firstPass, uint8_t resetIndex)
{
    nGZSceneGraph::cIShape *const part = ShapeOf(kind, key, id);
    if (part == nullptr) return;
    const uint32_t partKind = kind == 7 ? 3 : kind; // kind 7 shares kind 3's entries
    const uint32_t partKey = id == 0 ? key : 0;
    nGZSceneGraph::ShapeLodVector partIds;
    IdVector kinds;
    if (allKinds) {
        kinds = mListA;
    } else {
        kinds.push_back(partKind);
    }
    IdVector keys;
    if (allKeys) {
        keys = mListB;
    } else {
        keys.push_back(partKey);
    }
    if (allIds) {
        part->GetPartLods(&partIds);
    } else {
        partIds.push_back(part->GetShownLod());
    }
    for (const uint32_t partId : partIds) {
        if (part->PartObjectAtLod2(partId) == nullptr) continue;
        for (const uint32_t k : kinds) {
            for (const uint32_t b : keys) {
                PartMeshEntry *const entry = System()->GetOrLoadPartMesh(k, b, id, partId);
                if (rebuild) {
                    if (resetIndex) entry->mStackIndex = -1;
                    System()->ApplyModifierStack(entry);
                    System()->RecomputeNormals(entry);
                }
                if (firstPass) System()->MoveLockedObjects(entry, true, false);
                if (refresh) {
                    Face()->RefreshGeometry(k, b, id, partId);
                    System()->MoveLockedObjects(entry, false, true);
                }
            }
        }
        mLastKind = partKind;
        mLastKey = partKey;
        mLastPartId = partId;
    }
}

bool BodyPartSystemIface::AverageWeightedOffset(uint32_t kind, uint32_t key, uint32_t id, const char *region, float *out)
{
    if (region == nullptr) return false;
    const PartMeshEntry *const entry = System()->GetOrLoadPartMesh(kind, key, id, 0);
    const auto &weights = System()->GetRegionMask(entry->mKind, entry->mKey, id, 0, region)->mWeights;
    if (weights.empty()) return false;
    float sum[3] = {0.0f, 0.0f, 0.0f};
    uint32_t count = 0;
    uint32_t index = 0;
    for (const PartMeshGroup &group : entry->mGroups) {
        for (const PartMeshVertex &v : group) {
            if (weights.at(index) == 1.0f) {
                ++count;
                for (int k = 0; k < 3; ++k) sum[k] = (v.mPosition[k] - v.mOrigin[k]) + sum[k];
            }
            ++index;
        }
    }
    if (count == 0) return false;
    const float n = static_cast<float>(static_cast<double>(count));
    for (int k = 0; k < 3; ++k) out[k] = sum[k] / n;
    return true;
}

} // namespace nTSCASCore
