// nTSCASCore::cTSCASBodyPartSystem (lane JY): the vertex-id reports (slots 85, 86): one line per id of the list at +0x78
// saying whether the part entry has data and vertex ids, handed to the caller's string.
#include "cas/cTSCASBodyPartSystem.h"
#include "cas/BodyPartIds.h"

#include "gz/cIGZString.h"
#include "rz/cRZIniFile.h" // rzini::SplitOff

#include <cstring>

namespace nTSCASCore {

namespace {

const char *IdName(uint32_t id) { return SkinNameOf(id); }

// A line of text for each part id (`line` makes it).
template <typename Line> cRZString ReportParts(const IdVector &ids, Line line)
{
    cRZString report;
    for (const uint32_t id : ids) {
        cRZString text;
        line(id, text);
        report.mString.append(text.mString.c_str(), text.mString.size());
    }
    return report;
}

// The id's name, then whether the entry has points (`first` / `last` of its vector), then (`hasIds`) the counts.
void ReportLine(cRZString &text, uint32_t id, bool hasData, bool hasIds, uint32_t a, uint32_t b, uint32_t c)
{
    text.Sprintf("\nPart %s", IdName(id));
    if (!hasData) {
        text.mString += " has no data.";
    } else if (!hasIds) {
        text.mString += " has no vertex id's. ***";
    } else {
        text.mString += " has vertex id's.";
        if (c < b) {
            cRZString counts;
            counts.Sprintf(" (%d, %d, matching %d) ", a, b, c);
            text.mString.append(counts.mString.c_str(), counts.mString.size());
        }
    }
}

} // namespace

void BodyPartSystemIface::ReportVertexIds(const char *name, void *out)
{
    auto *const report = static_cast<cIGZString *>(out);
    report->Erase(0, 0xffffffffu);
    if (mAge == 0) return;
    *report = ReportParts(mListC, [&](uint32_t id, cRZString &text) {
        const Archetype &archetype = *System()->GetOrLoadArchetype(name, 3, 0, id, 0, true, false);
        ReportLine(text, id, !archetype.mPoints.empty(), archetype.mHasVertexIdElement != 0, archetype.mNonZeroVertexIds,
                   archetype.mTotalIndices, archetype.mMatchedVertexIds);
    });
}

void BodyPartSystemIface::ReportGroupVertexIds(const char *name, uint32_t group, void *out)
{
    auto *const report = static_cast<cIGZString *>(out);
    report->Erase(0, 0xffffffffu);
    if (mAge == 0) return;
    *report = ReportParts(mListC, [&](uint32_t id, cRZString &text) {
        const PartModifier &modifier = *System()->GetOrLoadPartModifier(name, 3, 0, id, 0, true);
        const PartModifier::MatchCounts &counts = modifier.mCounts[group];
        // ORIGINAL-BUG: 0xcee680 tests the address of mHasVertexIdElement, not the group's flag, so no group is ever reported to
        // be without vertex ids.
        const bool hasIds = true;
        ReportLine(text, id, !modifier.mOffsets[group].empty(), hasIds, counts.mNonZeroVertexIds, counts.mTotalIndices,
                   counts.mMatchedVertexIds);
    });
}

// ---- Slot 87 (lane JZ): the region mask report -------------------------------------------------------------------------

namespace {

// The start of the names of the regions a part without a mask of its own (mCoversPart clear) is expected to cover. ("sno": the
// original compares three characters of "snout".)
constexpr const char *kHeadRegions[] = {"face", "brow", "eye", "cranium", "ear", "sno"};
constexpr const char *kBodyRegion = "body";
constexpr const char *kTailRegion = "tail";

bool StartsWithAny(const cRZString &region, const char *const *prefixes, size_t count)
{
    for (size_t i = 0; i < count; ++i) {
        if (region.StartsWith(prefixes[i], static_cast<uint32_t>(std::strlen(prefixes[i])), false)) return true;
    }
    return false;
}

// Whether the region is one part `id` must have a mask for: id 2 any of the six head regions, id 3 the first five,
// id 1 the body, id 4 the tail.
bool RegionExpected(const cRZString &region, uint32_t id)
{
    switch (id) {
    case 2: return StartsWithAny(region, kHeadRegions, 6);
    case 3: return StartsWithAny(region, kHeadRegions, 5);
    case 1: return StartsWithAny(region, &kBodyRegion, 1);
    case 4: return StartsWithAny(region, &kTailRegion, 1);
    default: return false;
    }
}

} // namespace

void BodyPartSystemIface::ReportRegionMasks(const char *regions, void *out)
{
    auto *const text = static_cast<cIGZString *>(out);
    text->Erase(0, 0xffffffffu);
    if (mAge == 0) return;
    cRZString report;
    std::string &r = report.mString;
    cRZString rest(regions);
    cRZString region;
    rzini::SplitOff(rest, ";", region);
    const std::string &name = region.mString;
    while (!name.empty()) {
        for (const uint32_t id : mListC) {
            const RegionMaskEntry &mask = *System()->GetRegionMask(3, 0, id, 0, name.c_str());
            if (mask.mWeights.empty()) continue;
            const auto missing = [&](const char *what) { r += "\nRegion mask '" + name + what + IdName(id) + " ***"; };
            if (!mask.mCoversPart) {
                if (RegionExpected(region, id)) missing("' missing for part ");
            } else if (!mask.mHasVertexIdElement) {
                missing("' missing vertex id's for part ");
            } else if (mask.mMatchedVertexIds < mask.mTotalIndices) {
                cRZString counts;
                counts.Sprintf("\nRegion mask '%s' has %d of %d vertex id's (%d matching) for part %s", name.c_str(),
                               mask.mNonZeroVertexIds, mask.mTotalIndices, mask.mMatchedVertexIds, IdName(id));
                r.append(counts.mString.c_str(), counts.mString.size());
            }
        }
        rzini::SplitOff(rest, ";", region);
    }
    *text = report;
}

} // namespace nTSCASCore
