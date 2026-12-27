// nTSCASCore::cTSCASBodyPartSystem: slots of the cITSCASBodyPartSystem face that copy state in from another object or
// add part records (lane JA). The face's `this` is the subobject at +0x1c; see cTSCASBodyPartSystem.h.
#include "cas/cTSCASBodyPartSystem.h"
#include "cas/AgeBits.h"
#include "cas/cTSMeshOverlayEntry.h"
#include "cas/cTSSimOutfitData.h"
#include "cas/cTSSkinBase.h"
#include "cas/cTSSkinCatalog.h"
#include "cas/cTSSkinFilters.h"
#include "cas/cTSTextureOverlayEntry.h"

#include "gz/cRZAutoRefCount.h"
#include "rz/ServiceGetters.h"
#include "ts/cTSSimDNA.h"

#include <algorithm>
#include <cstring>
#include <string>

namespace nTSCASCore {

namespace {

bool SameKey(const cGZPersistResourceKey *a, const cGZPersistResourceKey *b) { return std::memcmp(a, b, sizeof(*a)) == 0; }

} // namespace

void BodyPartSystemIface::CopyFrom(void *source, uint8_t resetBlocks, uint8_t copyWord, uint8_t copyKeys, uint8_t copyNamed,
                                   uint8_t copyItems, uint8_t copyNames5)
{
    auto *const outfit = static_cast<cITSSimOutfitData *>(source);
    cITSCASBodyPartSystem *const face = Face();
    if (outfit->GetSpecies() == 1) return;
    if (resetBlocks) {
        face->ClearStacks();
        face->StoreBlockB8(GetZeroResourceKey());
        face->StoreBlockC8(GetZeroResourceKey());
        face->StoreBlockD8(GetZeroResourceKey());
    }
    if (copyWord) face->StoreDword108(outfit->GetCoatFlags());
    if (copyKeys) {
        for (uint32_t index = 0; index < 2; ++index) face->StoreKey(index, outfit->GetPetBodyOption(index));
    }
    if (copyNamed) {
        face->PushKind6(reinterpret_cast<const NamedWeight *>(outfit->GetCoatShapeMod())); // the same name and float
        face->ApplyModifierTexts(outfit->GetPsdNames());
        face->ApplyNamesValue0B(outfit->GetPbdNames());
    }
    if (copyNames5) face->ApplyNamesValue5(outfit->GetPaccNames());
    if (!copyItems) return;
    face->PushKind5(outfit->GetCoatLayers());
    // The eye colour as text, applied as a part.
    GZServiceString text;
    SkinKeyToText(outfit->GetEyeColor(), &text);
    face->ApplyGuidText(text.c_str(), 1, 0);
    // Block D8 gets the other eye's colour, unless it is zero or the same as the first.
    const cGZPersistResourceKey *otherEye;
    if (SameKey(outfit->GetAltEyeColor(), GetZeroResourceKey())) {
        otherEye = GetZeroResourceKey();
    } else {
        const cGZPersistResourceKey *const second = outfit->GetAltEyeColor();
        const cGZPersistResourceKey *const first = outfit->GetEyeColor();
        otherEye = SameKey(first, second) ? GetZeroResourceKey() : outfit->GetAltEyeColor();
    }
    face->StoreBlockD8(otherEye);
}

namespace {

// The bin, subtype and priority of the face `Overlay` of an entry.
template <typename Overlay> bool PlacementOf(cITSSkinEntryBase *entry, uint32_t *bin, uint32_t *subtype, uint16_t *priority)
{
    cRZAutoRefCount<Overlay> overlay;
    entry->QueryInterface(Overlay::kInterfaceId, overlay.AsPPVoid());
    if (overlay.Get() == nullptr) return false;
    *bin = overlay->GetBin();
    *subtype = overlay->GetSubtype();
    *priority = static_cast<uint16_t>(overlay->GetSkinEntryBase()->GetPriority());
    return true;
}

} // namespace

bool __cdecl GetOverlayPlacement(cITSSkinEntryBase *entry, uint32_t *bin, uint32_t *subtype, uint16_t *priority)
{
    if (entry == nullptr) return false;
    switch (entry->GetSkinType()) {
    case cTSTextureOverlayEntry::kSkinTypeTextureOverlay: return PlacementOf<cITSTextureOverlayEntry>(entry, bin, subtype, priority);
    case cTSMeshOverlayEntry::kSkinTypeMeshOverlay: return PlacementOf<cITSMeshOverlayEntry>(entry, bin, subtype, priority);
    default: return false;
    }
}

void BodyPartSystemIface::ApplyPartGuid(const uint32_t *guid, uint8_t on, uint8_t asNew)
{
    // The skin catalog's first entry of this family for the current age.
    mSkinBaseFilter->Reset();
    mSkinBaseFilter->SetSpecies(AgeIndexBit(mAge));
    mSkinBaseFilter->SetFamily(*reinterpret_cast<const cGZPersistResourceKey *>(guid));
    auto *const catalog = CachedService<cITSSkinCatalog, ts2_rva_10faf74, 0x4bcf1bb0, 0x0bcf1b58>();
    SkinPtrVector matches;
    catalog->FindOverlayPropsMatching(&matches, static_cast<cITSSkinBaseFilter *>(mSkinBaseFilter), true, 1);
    if (matches.empty()) return;
    uint32_t bin = 0, subtype = 5;
    uint16_t priority = 0;
    if (!GetOverlayPlacement(static_cast<cITSSkinEntryBase *>(matches.front()), &bin, &subtype, &priority)) return;

    BodyPartEntry entry;
    entry.mKind = 3;
    entry.mShortA = static_cast<int16_t>(bin);
    entry.mShortB = static_cast<int16_t>(priority);
    entry.mValue = static_cast<int32_t>(subtype);
    entry.mWeight = on ? 1.0f : 0.0f;
    entry.mName.Sprintf("%08x-%04x-%04x-%04x-%04x%08x", guid[0], guid[1] >> 16, guid[1] & 0xffff, guid[2] >> 16, guid[2] & 0xffff,
                        guid[3]);
    // It takes the place of the first overlay in the same bin and subtype (at age 0, in the same bin) that is not above it.
    const auto replaced = std::find_if(mStack->begin(), mStack->end(), [&](const BodyPartEntry &at) {
        return at.mKind == 3 && (mAge == 0 || at.mValue == entry.mValue) && !asNew && at.mShortA == entry.mShortA &&
               at.mShortB <= entry.mShortB;
    });
    if (replaced != mStack->end()) {
        *replaced = entry;
    } else {
        mStack->push_back(entry);
    }
}

} // namespace nTSCASCore
