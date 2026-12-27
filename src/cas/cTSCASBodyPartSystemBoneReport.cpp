// nTSCASCore::cTSCASBodyPartSystem (lane KB): slot 88, the bone report. The face's `this` is the subobject at +0x1c; see
// cTSCASBodyPartSystem.h.
#include "cas/cTSCASBodyPartSystem.h"
#include "cas/BodyPartIds.h"
#include "cas/AgeBits.h"
#include "cas/cTSPartArchetypeEntry.h"
#include "cas/cTSPartModifierEntry.h"
#include "cas/cTSSkinCatalog.h"
#include "cas/cTSSkinFilters.h"

#include "gz/cIGZString.h"
#include "rz/ServiceGetters.h"

#include <cstring>
#include <map>
#include <vector>

namespace nTSCASCore {

namespace {

// The catalog's items grouped by their GUID (16 bytes in memcmp order), std::allocator nodes (0x2c bytes), vectors on
// the allocator service (growth 0x38c800); erased with 0xcdb350.
struct GuidMemLess {
    bool operator()(const CasGuid &a, const CasGuid &b) const { return std::memcmp(&a, &b, sizeof(CasGuid)) < 0; }
};
template <typename Entry> using EntryVector = std::vector<Entry *, CasAlloc<Entry *>>;
template <typename Entry> using EntriesByGuid = std::map<CasGuid, EntryVector<Entry>, GuidMemLess>;

template <typename Entry> EntriesByGuid<Entry> GroupByFamily(const SkinPtrVector &found)
{
    EntriesByGuid<Entry> groups;
    for (void *const item : found) {
        auto *const entry = static_cast<Entry *>(item);
        CasGuid family;
        std::memcpy(&family, entry->GetFamily(), sizeof(family));
        groups[family].push_back(entry);
    }
    return groups;
}

const char *IdName(uint32_t id) { return SkinNameOf(id); }

// Whether the entry is in one of the id's categories that +0x11c allows.
template <typename Entry> bool InCategories(Entry *entry, uint32_t id, uint32_t allowed)
{
    return (allowed & PartIdCategoryMask(id) & entry->GetSkinEntryBase()->GetParts()) != 0;
}

template <typename Entry> const char *EntryName(Entry *entry)
{
    return entry == nullptr ? "unknown" : entry->GetSkinEntryBase()->GetName();
}

const char *Text(const BoneAdjust &bone) { return bone.mBoneName.ToChar(); }

void GuidText(cRZString &text, const CasGuid &g)
{
    const uint32_t *w = g.mWords;
    text.Sprintf("%08x-%04x-%04x-%04x-%04x%08x", w[0], w[1] >> 16, w[1] & 0xffff, w[2] >> 16, w[2] & 0xffff, w[3]);
}

// For each bone of `bones` whose name the base part entry's bones also have (the first such), `print(bone, base)`.
template <typename Print> void MatchBones(const BoneAdjustVector &bones, const BoneAdjustVector &base, Print print)
{
    for (const BoneAdjust &bone : bones) {
        for (const BoneAdjust &candidate : base) {
            if (bone.mBoneName.mString == candidate.mBoneName.mString) {
                print(bone, candidate);
                break;
            }
        }
    }
}

} // namespace

void BodyPartSystemIface::ReportBones(void *out)
{
    auto *const report = static_cast<cIGZString *>(out);
    report->Erase(0, 0xffffffffu);
    if (mAge == 0) return;
    cRZString line;
    line.mString = "MODIFIERS...........................\n\n";
    report->Append(line);

    // Adult males (the only adults a pet species has).
    mSkinBaseFilter->Reset();
    mSkinBaseFilter->SetSpecies(AgeIndexBit(mAge));
    mSkinBaseFilter->SetAges(8);
    mSkinBaseFilter->SetGenders(2);
    cITSSkinBaseFilter *const filter = mSkinBaseFilter;
    auto *const catalog = CachedService<cITSSkinCatalog, ts2_rva_10faf74, 0x4bcf1bb0, 0x0bcf1b58>();
    cTSCASBodyPartSystem *const system = System();

    // Modifiers: per GUID and id, the bones of each of the two groups the entry has.
    SkinPtrVector modifiers;
    catalog->FindType9Matching(&modifiers, filter, false, -1);
    const auto modifiersByGuid = GroupByFamily<cITSPartModifierEntry>(modifiers);
    for (const auto &[guid, items] : modifiersByGuid) {
        cRZString guidText;
        GuidText(guidText, guid);
        for (const uint32_t id : mListC) {
            const PartModifier &modifier = *system->GetOrLoadPartModifier(guidText.ToChar(), 3, 0, id, 0, true);
            if (modifier.mOffsets[0].empty() && modifier.mOffsets[1].empty()) continue;
            const BoneAdjustVector &base = system->GetOrLoadPartMesh(3, 0, id, 0)->mBaseBones;
            for (uint32_t group = 0; group < 2; ++group) {
                if (modifier.mOffsets[group].empty()) continue;
                const uint32_t sign = modifier.mTwoSided == 0 ? ' ' : (group != 0 ? '-' : '+');
                // The first item of the GUID in the id's categories whose valid range has the group's bit.
                cITSPartModifierEntry *chosen = nullptr;
                for (cITSPartModifierEntry *const item : items) {
                    if (!InCategories(item, id, mCategoryMask)) continue;
                    const uint32_t bit = group == 0 ? 1 : 2;
                    if ((item->GetValidRange() & bit) != 0) {
                        chosen = item;
                        break;
                    }
                }
                MatchBones(modifier.mBones[group], base, [&](const BoneAdjust &bone, const BoneAdjust &b) {
                    const char *const name = EntryName(chosen);
                    const char *const part = IdName(id);
                    const char *const boneName = Text(bone);
                    line.Sprintf("MOD%c BONES: M(%s) B(%s) P(%s) = (%f, %f, %f) N(%f, %f, %f)\n", sign, name, boneName, part,
                                       static_cast<double>(b.mTranslation[0] - bone.mTranslation[0]),
                                       static_cast<double>(b.mTranslation[1] - bone.mTranslation[1]),
                                       static_cast<double>(b.mTranslation[2] - bone.mTranslation[2]),
                                       static_cast<double>(b.mTranslation[0]), static_cast<double>(b.mTranslation[1]),
                                       static_cast<double>(b.mTranslation[2]));
                    report->Append(line);
                });
            }
        }
    }

    // Archetypes: per GUID and id, the bones of the archetype entry.
    line.mString = "ARCHETYPES...........................\n\n";
    report->Append(line);
    SkinPtrVector archetypes;
    catalog->FindType8Matching(&archetypes, filter, false, -1);
    const auto archetypesByGuid = GroupByFamily<cITSPartArchetypeEntry>(archetypes);
    for (const auto &[guid, items] : archetypesByGuid) {
        cRZString guidText;
        GuidText(guidText, guid);
        for (const uint32_t id : mListC) {
            const Archetype &archetype = *system->GetOrLoadArchetype(guidText.ToChar(), 3, 0, id, 0, true, false);
            if (archetype.mPoints.empty()) continue;
            const BoneAdjustVector &base = system->GetOrLoadPartMesh(3, 0, id, 0)->mBaseBones;
            cITSPartArchetypeEntry *chosen = nullptr;
            for (cITSPartArchetypeEntry *const item : items) {
                if (InCategories(item, id, mCategoryMask)) {
                    chosen = item;
                    break;
                }
            }
            MatchBones(archetype.mBones, base, [&](const BoneAdjust &bone, const BoneAdjust &b) {
                const char *const name = EntryName(chosen);
                const char *const part = IdName(id);
                const char *const boneName = Text(bone);
                line.Sprintf("ARCH  BONES: M(%s) B(%s) P(%s) = (%f, %f, %f) N(%f, %f, %f)\n", name, boneName, part,
                                   static_cast<double>(bone.mTranslation[0]), static_cast<double>(bone.mTranslation[1]),
                                   static_cast<double>(bone.mTranslation[2]), static_cast<double>(b.mTranslation[0]),
                                   static_cast<double>(b.mTranslation[1]), static_cast<double>(b.mTranslation[2]));
                report->Append(line);
            });
        }
    }
}

} // namespace nTSCASCore
