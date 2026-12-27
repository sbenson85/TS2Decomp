// nTSCASCore::cTSCASBodyPartSystem (lane KA): slot 40, which asks the resource catalog whether a GUID's item is among
// the enabled parts of the modifier stack. The face's `this` is the subobject at +0x1c; see cTSCASBodyPartSystem.h.
#include "cas/cTSCASBodyPartSystem.h"
#include "cas/AgeBits.h"
#include "cas/cTSHairToneEntry.h"
#include "cas/cTSMeshOverlayEntry.h"
#include "cas/cTSSkinCatalog.h"
#include "cas/cTSSkinFilters.h"
#include "cas/cTSTextureOverlayEntry.h"

#include "gz/cRZAutoRefCount.h"
#include "misc/HexParse.h"
#include "rz/ServiceGetters.h"

#include <cstring>
#include <map>
#include <set>
#include <string>

namespace nTSCASCore {

namespace {

constexpr float kEnabledWeight = 0.5f;     // a kind-3 record above it counts as worn

cITSSkinCatalog *Catalog() { return CachedService<cITSSkinCatalog, ts2_rva_10faf74, 0x4bcf1bb0, 0x0bcf1b58>(); }

// A 16-byte block of the system or a GUID, as the filters take their keys.
const cGZPersistResourceKey &AsKey(const void *block) { return *static_cast<const cGZPersistResourceKey *>(block); }

// The catalog's overlays for the filter; when there are none and the skin base's GUID differs from the hair tone (+0xc8),
// asked again with it as the hair tone (put back after).
void FindOverlays(cITSSkinCatalog *catalog, cTSOverlayFilter *filter, SkinPtrVector *out, const uint8_t *skinBase,
                  const uint8_t *blockC8)
{
    cITSSkinBaseFilter *const accepts = filter;
    catalog->FindOverlayPropsMatching(out, accepts, true, 1);
    if (!out->empty() || std::memcmp(skinBase, blockC8, 16) == 0) return;
    filter->SetHairTone(AsKey(skinBase));
    catalog->FindOverlayPropsMatching(out, accepts, true, 1);
    filter->SetHairTone(AsKey(blockC8));
}

// The bin of the entry's face `Overlay`; false without that face, or (with `family`) one of another family.
template <typename Overlay> bool BinOf(cITSSkinEntryBase *entry, const void *family, uint32_t *bin)
{
    cRZAutoRefCount<Overlay> overlay;
    entry->QueryInterface(Overlay::kInterfaceId, overlay.AsPPVoid());
    if (!overlay) return false;
    if (family != nullptr && std::memcmp(overlay->GetFamily(), family, sizeof(cGZPersistResourceKey)) != 0) return false;
    *bin = overlay->GetBin();
    return true;
}

// The first overlay's bin; false for none, an entry of another type, or (with `family`) one of another family.
bool FirstBin(const SkinPtrVector &overlays, const void *family, uint32_t *bin)
{
    if (overlays.empty()) return false;
    auto *const entry = static_cast<cITSSkinEntryBase *>(overlays.front());
    switch (entry->GetSkinType()) {
    case cTSTextureOverlayEntry::kSkinTypeTextureOverlay: return BinOf<cITSTextureOverlayEntry>(entry, family, bin);
    case cTSMeshOverlayEntry::kSkinTypeMeshOverlay: return BinOf<cITSMeshOverlayEntry>(entry, family, bin);
    default: return false;
    }
}

// The game's case-insensitive order of names (_stricmp).
struct NoCaseLess {
    bool operator()(const std::string &a, const std::string &b) const { return _stricmp(a.c_str(), b.c_str()) < 0; }
};

} // namespace

cITSHairToneEntry *cTSCASBodyPartSystem::FindHairTone()
{
    mSkinBaseFilter->Reset();
    mSkinBaseFilter->SetSpecies(AgeIndexBit(mAge));
    mSkinBaseFilter->SetFamily(AsKey(mGuids[1]));
    SkinPtrVector found;
    Catalog()->FindType3Matching(&found, static_cast<cITSSkinBaseFilter *>(mSkinBaseFilter), true, 1);
    return found.empty() ? nullptr : static_cast<cITSHairToneEntry *>(found.front());
}

uint32_t BodyPartSystemIface::IsGuidApplied(uint32_t a, uint32_t b, const char *guidText)
{
    cITSSkinCatalog *const catalog = Catalog();
    uint32_t guid[4];
    hexparse::ParseGuidText(guid, guidText);
    uint8_t skinBase[16];
    std::memcpy(skinBase, mBlockC8, sizeof(skinBase));
    if (cITSHairToneEntry *const hairTone = System()->FindHairTone()) {
        std::memcpy(skinBase, hairTone->GetProxy(), sizeof(skinBase));
    }

    mOverlayFilter->Reset();
    mOverlayFilter->SetAges(PartKindBit(a));
    mOverlayFilter->SetGenders(PartSubKindCode(b));
    mOverlayFilter->SetSpecies(AgeIndexBit(mAge));
    mOverlayFilter->SetSkinTone(AsKey(mBlockB8));
    mOverlayFilter->SetHairTone(AsKey(mBlockC8));
    mOverlayFilter->SetFamily(AsKey(guid));

    SkinPtrVector matches;
    FindOverlays(catalog, mOverlayFilter, &matches, skinBase, mBlockC8);
    uint32_t bin = 0;
    if (!FirstBin(matches, nullptr, &bin)) return 0;

    // Which part names are worn: the last kind-3 record of each name (compared without case) decides.
    std::map<std::string, bool, NoCaseLess> worn;
    for (const BodyPartEntry &e : *mStack) {
        if (e.mKind == 3) worn[e.Name()] = e.mWeight > kEnabledWeight;
    }
    // The bins of the worn parts whose first match has this GUID.
    std::set<uint32_t> bins;
    for (const BodyPartEntry &e : *mStack) {
        if (e.mKind != 3 || !worn.find(e.Name())->second) continue;
        // ORIGINAL-BUG (not reproduced): the original parses the name inline with no limit of four words, so a name
        // with more than 32 characters other than '-', '{' and '}' writes past its 16-byte GUID into its locals.
        uint32_t partGuid[4];
        hexparse::ParseGuidText(partGuid, e.Name());
        mOverlayFilter->SetFamily(AsKey(partGuid));
        SkinPtrVector parts;
        FindOverlays(catalog, mOverlayFilter, &parts, skinBase, mBlockC8);
        uint32_t partBin;
        if (FirstBin(parts, guid, &partBin)) bins.insert(partBin);
    }
    return bins.count(bin) != 0 ? 1u : 0u;
}

} // namespace nTSCASCore
