// nTSCASCore::cTSCASBodyPartSystem (lane KB): slot 63, the region pair check, and the pairs and limits it reads. The face's `this` is the subobject at +0x1c;
// see cTSCASBodyPartSystem.h.
#include "cas/cTSCASBodyPartSystem.h"

#include "cas/cTSCASBodyPartSystemMesh.h" // PartIdentity
#include "cas/cTSBodyPartData.h"
#include "rz/ServiceGetters.h"
#include "rz/cRZIniFile.h" // rzini::SplitOff
#include "sg/cShape.h"

#include <cstdlib>
#include <cstring>
#include <map>
#include <string>

namespace nTSCASCore {

namespace {

constexpr float kNoLimitLow = -9999.0f;  // 0xeba940
constexpr float kNoLimitHigh = 9999.0f;  // 0xeba93c
constexpr float kCentreWeight = 0.9f;    // 0x3f666666: a vertex counts for a region's centre from this weight up

// Region names (any case) to a flag.
using NameFlags = std::map<std::string, bool, RegionNameNoCaseLess, CasAlloc<std::pair<const std::string, bool>>>;

// The part a pair is checked on: its entry (0xcf04b0) and the keys the region lookups take.
struct PartKey {
    cTSCASBodyPartSystem *system;
    PartMeshEntry *entry;
    uint32_t kind, key, id, partId;
    const RegionMaskEntry *Mask(const std::string &region) const
    {
        return system->GetRegionMask(kind, key, id, partId, region.c_str());
    }
};

// Fits a region to the outfit its flag picks (A when the name has no flag) once per part; false when that outfit lacks it.
bool Fit(const PartKey &at, const RegionMaskEntry *mask, const std::string &region, cITSBodyPartData *outfitA,
         cITSBodyPartData *outfitB, const NameFlags &useA, NameFlags &fitted)
{
    if (fitted.find(region) != fitted.end()) return true;
    bool a = true;
    const auto flag = useA.find(region);
    if (flag != useA.end()) a = flag->second;
    if (!FitRegionToOutfit(*mask, at.entry, a ? outfitA : outfitB)) return false;
    fitted[region] = true;
    return true;
}

// The height of a region's centre on the part; 0 without one.
float CentreHeight(const PartKey &at, const RegionMaskEntry *mask)
{
    float centre[3] = {};
    return RegionCentre(*mask, kCentreWeight, *at.entry, centre) ? centre[2] : 0.0f;
}

// Moves the region by `amount`; false for one without weights.
bool Correct(const PartKey &at, const std::string &region, float amount)
{
    return at.system->RaiseRegion(at.Mask(region), at.entry, amount);
}

// One record's pair (regions 0 and 1; 2 and 3 the regions moved when the offset is above / below the limits).
// Without `checkLimits` every offset is within them.
void CheckPair(const PartKey &at, const SurfaceRecord &record, bool checkLimits, cITSBodyPartData *outfitA,
               cITSBodyPartData *outfitB, const NameFlags &useA, NameFlags &fitted, ServiceStringVector *out)
{
    const std::string &first = record.mText[0], &second = record.mText[1];
    const RegionMaskEntry *const maskA = at.Mask(first);
    if (maskA->mWeights.empty()) return;
    const RegionMaskEntry *const maskB = at.Mask(second);
    if (maskB->mWeights.empty()) return;
    if (!Fit(at, maskA, first, outfitA, outfitB, useA, fitted)) return;
    if (!Fit(at, maskB, second, outfitA, outfitB, useA, fitted)) return;
    const float heightA = CentreHeight(at, maskA);
    const float heightB = CentreHeight(at, maskB);
    const float offset = heightA - heightB;
    float low = kNoLimitLow, high = kNoLimitHigh;
    if (checkLimits) at.system->GetPartOffsetLimits(at.kind, at.key, at.id, first.c_str(), second.c_str(), &low, &high);
    uint32_t verdict;
    if (low > offset) {
        if (!Correct(at, record.mText[3], offset - low)) return;
        verdict = 0;
    } else if (offset > high) {
        if (!Correct(at, record.mText[2], offset - high)) return;
        verdict = 1;
    } else {
        verdict = 2;
    }
    cRZString line;
    line.Sprintf("%d,%d,%s,%s,%d,%f", at.kind, at.key, first.c_str(), second.c_str(), verdict,
                       static_cast<double>(offset));
    out->push_back(ServiceString(line.ToChar()));
}

} // namespace

void cTSCASBodyPartSystem::AddRegionPair(const char *first, const char *second, const char *movedAbove, const char *movedBelow)
{
    SurfaceRecord &pair = mRecords->emplace_back();
    const char *const names[] = {first, second, movedAbove, movedBelow};
    for (int i = 0; i < 4; ++i) {
        if (names[i] != nullptr) pair.mText[i] = names[i];
    }
}

void cTSCASBodyPartSystem::SetPartOffsetLimits(uint32_t kind, uint32_t key, uint32_t id, const char *first, const char *second,
                                               float low, float high)
{
    (*mOffsetLimits)[first][second][PartIdentity(kind, key, id).TableKey()] = {low, high};
}

void cTSCASBodyPartSystem::GetPartOffsetLimits(uint32_t kind, uint32_t key, uint32_t id, const char *first, const char *second,
                                               float *low, float *high) const
{
    *low = kNoLimitLow;
    *high = kNoLimitHigh;
    const auto regions = mOffsetLimits->find(first);
    if (regions == mOffsetLimits->end()) return;
    const auto parts = regions->second.find(second);
    if (parts == regions->second.end()) return;
    const auto limits = parts->second.find(PartIdentity(kind, key, id).TableKey());
    if (limits == parts->second.end()) return;
    *low = limits->second[0];
    *high = limits->second[1];
}

void BodyPartSystemIface::CheckRegionPairs(void *outfitA, void *outfitB, const ServiceStringVector *flags, ServiceStringVector *out)
{
    out->clear();
    CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();

    // "name,flag" texts: a flag of 1 picks outfit A for the name's region, anything else outfit B.
    NameFlags useA;
    for (const ServiceString &text : *flags) {
        cRZString rest, name;
        rest.mString.assign(text.c_str(), text.size());
        rzini::SplitOff(rest, ",", name);
        useA[name.mString] = std::atoi(rest.mString.c_str()) == 1;
    }

    auto *const pointsA = static_cast<cITSBodyPartData *>(outfitA);
    auto *const pointsB = static_cast<cITSBodyPartData *>(outfitB);
    cTSCASBodyPartSystem *const system = System();
    for (const uint32_t kind : mListA) {
        for (const uint32_t key : mListB) {
            for (const uint32_t id : mListC) {
                nGZSceneGraph::cIShape *const part = ShapeOf(kind, key, id);
                if (part == nullptr) continue;
                nGZSceneGraph::ShapeLodVector partIds;
                part->GetPartLods(&partIds);
                for (const uint32_t partId : partIds) {
                    PartMeshEntry *const entry = system->GetOrLoadPartMesh(kind, key, id, partId);
                    system->LoadPartMesh(entry); // as loaded, without the modifiers
                    entry->mStackIndex = 0;
                    if (entry->mGroups.empty()) continue;
                    // Both outfits must have the part.
                    const auto hasPart = [&](cITSBodyPartData *outfit) {
                        const uint32_t shape = outfit->MakeId(kind, static_cast<uint8_t>(key), static_cast<uint8_t>(partId), id, true);
                        return outfit->GetPoints(shape) != nullptr;
                    };
                    if (!hasPart(pointsA) || !hasPart(pointsB)) continue;
                    NameFlags fitted; // the regions fitted to an outfit (0xce3010) for this part
                    const PartKey at{system, entry, kind, key, id, partId};
                    for (const SurfaceRecord *record = mRecords->data(); record != mRecords->data() + mRecords->size(); ++record) {
                        CheckPair(at, *record, mCheckOffsetLimits != 0, pointsA, pointsB, useA, fitted, out);
                    }
                    system->RecomputeNormals(entry);
                    Face()->RefreshGeometry(kind, key, id, partId);
                }
            }
        }
    }
}

} // namespace nTSCASCore
