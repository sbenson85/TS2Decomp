// nTSCASCore::cTSSimOutfitData: small answers about how the Sim looks, which it remembers (slot 113).
#include "cas/cTSSimOutfitData.h"

#include "cas/OutfitHelpers.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResourceManager.h"
#include "misc/HexParse.h"
#include "misc/UtilitiesE.h" // GetCachedQueriedObject
#include "rz/cRZIniFile.h"   // cRZIniStringHelpers
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"

#include <cstdlib>
#include <vector>

namespace nTSCASCore {

using nGZSceneGraph::cIMaterialDefinition;
using nGZSceneGraph::cIResourceNode;
using nGZSceneGraph::cIShape;
using nGZSceneGraph::cIShapeRefNode;

namespace {

constexpr uint32_t kHairFlagged = 2; // a bit of cITSSkinEntryBase::GetFlags

// The game's own tones and eye colours, in the order they are numbered from kFirstKnownVariant.
constexpr uint16_t kCustomVariant = 1;
constexpr uint16_t kFirstKnownVariant = 2;
constexpr const char *kHairTones[] = {
    "00000001-0000-0000-0000-000000000000", "00000002-0000-0000-0000-000000000000",
    "00000003-0000-0000-0000-000000000000", "00000004-0000-0000-0000-000000000000",
    "00000005-0000-0000-0000-000000000000", "00000006-0000-0000-0000-000000000000",
};
constexpr const char *kSkinTones[] = {
    "00000001-0000-0000-0000-000000000000", "00000002-0000-0000-0000-000000000000",
    "00000003-0000-0000-0000-000000000000", "00000004-0000-0000-0000-000000000000",
    "6baf064a-85ad-4e37-8d81-a987e9f8da46", "b6ee1dbc-5bb3-4146-8315-02bd64eda707",
};
constexpr const char *kEyeColors[] = {
    "51c4a750-c9f4-4cfe-801c-898efc360cb7", "32dee745-b6ce-419f-9e86-ae93802d2682",
    "e43f3360-3a08-4755-8b83-a0d37a6c424b", "2d6839c5-0b7c-48a1-9c55-4bd9cc873b0f",
    "0758508c-7111-40f9-b33b-706464626ac9", "12d4f3e1-fdbe-4fe7-ace3-46dd9ff52b51",
};

template <size_t N> uint16_t VariantAmong(const char *const (&known)[N], const cGZPersistResourceKey &id)
{
    for (size_t i = 0; i < N; ++i) {
        cGZPersistResourceKey knownId;
        hexparse::ParseGuidText(&knownId, known[i]);
        if (IsSameId(id, knownId)) return static_cast<uint16_t>(kFirstKnownVariant + i);
    }
    return kCustomVariant;
}

ifaces::cITSPersistSystem *VariantPersistSystem()
{
    return CachedService<ifaces::cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
}

// What a texture or mesh overlay of the catalog is.
struct Overlay {
    uint32_t mSubtype;
    uint32_t mBin;
    uint16_t mCategory;
};
bool ReadOverlay(cIGZUnknown *entry, Overlay &overlay)
{
    cRZAutoRefCount<cITSTextureOverlayEntry> texture;
    if (entry->QueryInterface(cITSTextureOverlayEntry::kInterfaceId, texture.AsPPVoid())) {
        overlay.mSubtype = texture->GetSubtype();
        overlay.mBin = texture->GetBin();
        overlay.mCategory = texture->GetCategory();
        return true;
    }
    cRZAutoRefCount<cITSMeshOverlayEntry> mesh;
    if (entry->QueryInterface(cITSMeshOverlayEntry::kInterfaceId, mesh.AsPPVoid())) {
        overlay.mSubtype = mesh->GetSubtype();
        overlay.mBin = mesh->GetBin();
        overlay.mCategory = mesh->GetCategory();
        return true;
    }
    return false;
}

// The questions an overlay answers with yes, for clothes of `category`.
std::vector<uint32_t> VariantsShown(const Overlay &overlay, uint32_t category)
{
    const bool worn = overlay.mCategory == 0 || (overlay.mCategory & category);
    switch (overlay.mSubtype) {
    case 0: return {kVariantFacialHair};
    case 2:
    case 6:
    case 7: return {kVariantMakeup};
    case 4: return {kVariantFullFaceMakeup};
    case 5:
        if (!worn) return {};
        if (overlay.mBin == 15) return {kVariantGlasses, kVariantAccessory};
        if (overlay.mBin == 16) return {kVariantHat, kVariantAccessory};
        return {kVariantAccessory};
    case 8:
        if (!worn) return {};
        return {kVariantAccessory};
    default: return {};
    }
}

} // namespace

uint16_t &cTSSimOutfitData::CachedVariant(uint32_t category, uint32_t kind)
{
    return mVariantCache[category << 16 | kind];
}

uint16_t cTSSimOutfitData::GetPartVariant(uint32_t category, uint32_t kind)
{
    const auto cached = mVariantCache.find(category << 16 | kind);
    if (cached != mVariantCache.end()) return cached->second;

    uint16_t variant = 0;
    switch (kind) {
    case kVariantHairTone: variant = VariantAmong(kHairTones, *GetHairTone()); break;
    case kVariantSkinTone: variant = VariantAmong(kSkinTones, *GetSkinTone()); break;
    case kVariantEyeColor: variant = VariantAmong(kEyeColors, *GetEyeColor()); break;
    case kVariantFacialHair:
    case kVariantGlasses:
    case kVariantMakeup:
    case kVariantFullFaceMakeup:
    case kVariantAccessory: variant = FindFaceOverlay(category, kind); break;
    case kVariantFlaggedHair: variant = HasFlaggedHair(category); break;
    case kVariantPetPaccs:
        if (GetSpecies() != kSpeciesHuman) variant = !GetPaccNames()->empty();
        break;
    }
    CachedVariant(category, kind) = variant;
    return variant;
}

// Reads which overlays a human's face was made with ("cafOverlay0" and on, in the material of its "face" subset) and
// remembers the answers to all the overlay questions they settle; the answer to the one asked is returned.
// ORIGINAL-BUG: it stops looking at overlays once the question asked is answered, and the questions a later one would have
// answered stay remembered as 0 (0xb99960).
uint16_t cTSSimOutfitData::FindFaceOverlay(uint32_t category, uint32_t kind)
{
    if (GetSpecies() != kSpeciesHuman) return 0;
    ifaces::cITSPersistSystem *const persist = VariantPersistSystem();
    auto *const manager = As<cIGZPersistResourceManager>(persist->GetResourceManager());
    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    manager->FindSegmentWithKey(GetKey(), segment.AsOut());
    if (!segment) return 0; // not a stored outfit

    auto *const catalog = CachedService<cITSSkinCatalog, ts2_rva_10faf74, 0x4bcf1bb0, 0x0bcf1b58>();
    const ResourceKeyVector *const faces = FindPartKeys(kPartFace, kCategoryCasual1);
    if (!faces) return 0;

    cRZAutoRefCount<cIShape> faceShape;
    cRZString materialName;
    for (const cGZPersistResourceKey &key : *faces) {
        cRZAutoRefCount<cITSSkinEntry> skin;
        if (!GetSkin(persist, &key, skin)) continue;
        const cGZPersistResourceKey modelKey = skin->GetResourceKey();
        cRZAutoRefCount<cIResourceNode> model;
        if (!GetResource(persist, &modelKey, cIResourceNode::kIid, model)) continue;
        auto *const shapes = static_cast<cIShapeRefNode *>(nGZSceneGraph::ShapeRefOfNodeOrSubtree(model.Get()));
        if (!shapes) continue;
        const nGZSceneGraph::cShapeRange range = shapes->GetShapes();
        for (cIShape **at = range.mFirst; at != range.mEnd; ++at) {
            const char *const name = (*at)->MaterialNameOf("face");
            if (!name || !*name) continue;
            (*at)->QueryInterface(cIShape::kIid, faceShape.AsPPVoid());
            materialName.FromChar(name);
            break;
        }
    }
    if (materialName.Strlen() == 0 || !faceShape) return 0;

    nGZSceneGraph::cIMaterialManager *const materials = GetCachedQueriedObject();
    const nGZSceneGraph::MaterialInfo info = materials->GetInfo(materials->FindOrLoad(materialName.ToChar()));
    auto *const material = static_cast<cIMaterialDefinition *>(info.material);
    const char *const countText = material->FindPropertyNoCase("cafNumOverlays");
    if (!countText) return 0;

    for (uint32_t overlayKind : {kVariantMakeup, kVariantFullFaceMakeup, kVariantFacialHair, kVariantGlasses,
                                 kVariantHat, kVariantPetPaccs, kVariantAccessory}) {
        CachedVariant(category, overlayKind) = 0;
    }
    uint16_t variant = 0;
    const int32_t count = std::atoi(countText);
    for (int32_t i = 0; i < count; ++i) {
        cRZString property;
        property.Sprintf("%s%d", "cafOverlay", i);
        const char *const value = material->FindPropertyNoCase(property.ToChar());
        if (!value) continue;
        cRZString rest(value); // "family,..."
        cRZString familyText;
        reinterpret_cast<cRZIniStringHelpers *>(&rest)->SplitOff(&familyText, ",");
        cGZPersistResourceKey family;
        hexparse::ParseGuidText(&family, familyText.ToChar());

        SkinPtrVector overlays;
        catalog->FindOverlayProps(&overlays, 0xff, 0xff, static_cast<uint8_t>(GetSpecies()), nullptr, nullptr,
                                  AsSkinKey(&family), 0xffff);
        for (size_t j = 0; variant == 0 && j < overlays.size(); ++j) {
            Overlay overlay;
            if (!ReadOverlay(static_cast<cIGZUnknown *>(overlays[j]), overlay)) continue;
            for (uint32_t shown : VariantsShown(overlay, category)) {
                CachedVariant(category, shown) = 1;
                if (shown == kind) variant = 1;
            }
        }
    }
    return variant;
}

// Whether the hair worn in `category` (its last skin, an override before the chosen one) has the flag 2.
bool cTSSimOutfitData::HasFlaggedHair(uint32_t category)
{
    const ResourceKeyVector *hair = FindOverridePartKeys(kPartHair, category);
    if (!hair || hair->empty()) hair = FindPartKeys(kPartHair, category);
    if (!hair || hair->empty()) return false;
    cRZAutoRefCount<cITSSkinEntry> skin;
    if (!GetSkin(VariantPersistSystem(), &hair->back(), skin)) return false;
    return (skin->GetSkinEntryBase()->GetFlags() & kHairFlagged) != 0;
}

} // namespace nTSCASCore
