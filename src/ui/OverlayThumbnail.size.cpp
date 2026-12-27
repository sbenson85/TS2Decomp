// The pictures of Create-a-Sim overlays (src/ui/OverlayThumbnail.h). Built /O1 as the game's.
#include "ui/OverlayThumbnail.h"

#include "cas/cTSMeshOverlayEntry.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "gz/cIGZCOM.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZString.h"
#include "ts/cTSSimDNA.h" // SkinKeyToText
#include "ui/ClothingDialogShared.h"
#include "ui/SkinThumbnail.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"

using namespace nTSCASCore;

namespace {

constexpr uint32_t kSubtype1 = 1; // of a texture overlay the eyebrows; 0x74dfc7 gives both kinds' pictures kind 7
constexpr uint32_t kSubtypePetMesh = 5;
constexpr uint32_t kSubtypeJewelry = 8;
constexpr uint32_t kPetMeshBin = 1;

// What a picture's context is told of the overlay.
struct Overlay {
    cGZPersistResourceKey family{};
    cGZPersistResourceKey hairTone{};
    uint32_t category = 0;
    uint32_t kind = 0;
};

template <class Entry> bool Load(const cGZPersistResourceKey *key, cRZAutoRefCount<Entry> &entry)
{
    // Whether it was read is the answer's low byte.
    return static_cast<uint8_t>(
               clothing::PersistSystem()->GetResource(&key->type, Entry::kInterfaceId, entry.AsPPVoid(), 0, 0)) != 0;
}

// By where the piece is worn (the bins of the jewelry shop's tabs, cTSWinProcJewelryPurchaseDialog::SelectBins).
uint32_t JewelryPictureKind(uint32_t bin, uint32_t otherwise)
{
    switch (bin) {
    case 0x32: return kPictureAccessory13;
    case 0x33: return kPictureAccessory14;
    case 0x34: return kPictureAccessory15;
    case 0x35: return kPictureAccessory17;
    case 0x36: return kPictureAccessory16;
    case 0x37:
    case 0x38:
    case 0x39: return kPictureAccessory1A;
    case 0x3a:
    case 0x3d:
    case 0x3f: return kPictureAccessory18;
    case 0x3b:
    case 0x3c:
    case 0x3e:
    case 0x40: return kPictureAccessory19;
    default: return otherwise;
    }
}

uint32_t MeshPictureKind(cITSMeshOverlayEntry *mesh, uint32_t species)
{
    const uint32_t plain = species == 0 ? kPictureFace : kPicturePet;
    switch (mesh->GetSubtype()) {
    case kSubtype1: return kPictureOverlay7;
    case kSubtypePetMesh: return species != 0 && mesh->GetBin() == kPetMeshBin ? kPicturePetOverlay : plain;
    case kSubtypeJewelry: return JewelryPictureKind(mesh->GetBin(), plain);
    default: return plain;
    }
}

bool ReadOverlay(const cGZPersistResourceKey *key, uint32_t species, Overlay &overlay)
{
    cRZAutoRefCount<cITSTextureOverlayEntry> texture;
    if (Load(key, texture)) {
        overlay.family = *texture->GetFamily();
        overlay.hairTone = *texture->GetHairTone();
        overlay.category = FirstOutfitCategory(texture->GetCategory());
        overlay.kind = species == 0 ? kPictureFace : kPicturePet;
        if (texture->GetSubtype() == kSubtype1) overlay.kind = kPictureOverlay7;
        return true;
    }
    cRZAutoRefCount<cITSMeshOverlayEntry> mesh;
    if (!Load(key, mesh)) return false;
    overlay.family = *mesh->GetFamily();
    overlay.hairTone = *mesh->GetHairTone();
    overlay.category = FirstOutfitCategory(mesh->GetCategory());
    overlay.kind = MeshPictureKind(mesh.Get(), species);
    return true;
}

} // namespace

uint64_t __cdecl OverlayThumbnailId(uint32_t age, uint32_t gender, uint32_t species, const char *family,
                                    const char *hairTone)
{
    if (family == nullptr || hairTone == nullptr) return 0;
    cRZString kind;
    SimKindName(&kind, age, gender, species, false);
    cRZString name;
    name.Sprintf("%s_%s_%s", kind.ToChar(), family, hairTone);
    return static_cast<uint64_t>(StringKeyParser::Crc24(name.ToChar(), true)) << 32 |
           StringKeyParser::Crc32(name.ToChar(), true);
}

bool __cdecl CreateOverlayThumbnailContext(const cGZPersistResourceKey *key, uint32_t age, uint32_t gender,
                                           uint32_t species, uint32_t iid, void **out)
{
    Overlay overlay;
    if (!ReadOverlay(key, species, overlay)) return false;

    cRZAutoRefCount<cITSUIThumbnailFactoryCASContext> context;
    GZCOM()->GetClassObject(cITSUIThumbnailFactoryCASContext::kClassId, cITSUIThumbnailFactoryCASContext::kIid,
                            context.AsPPVoid());
    GZServiceString family;
    GZServiceString hairTone;
    SkinKeyToText(&overlay.family, &family);
    SkinKeyToText(&overlay.hairTone, &hairTone);
    const uint64_t id = OverlayThumbnailId(age, gender, species, family.c_str(), hairTone.c_str());

    const cGZPersistResourceKey skinTone = clothing::DefaultSkinTone();
    context->SetSubject(caspicture::kOverlay);
    context->SetFraming(overlay.kind);
    context->SetOverlayFamily(&overlay.family);
    context->SetSkinTone(&skinTone);
    context->SetHairTone(&overlay.hairTone);
    context->SetAge(age);
    context->SetGender(gender);
    context->SetSpecies(species);
    context->SetThumbnailId(id);
    context->SetCategory(overlay.category);
    return context->QueryInterface(iid, out);
}

bool __cdecl GetOverlayThumbnail(const cGZPersistResourceKey *key, uint32_t age, uint32_t gender, uint32_t species,
                                 uint32_t iid, void **out)
{
    cRZAutoRefCount<cITSUIThumbnailFactoryCASContext> context;
    if (!CreateOverlayThumbnailContext(key, age, gender, species, cITSUIThumbnailFactoryCASContext::kIid,
                                       context.AsPPVoid())) {
        return false;
    }
    const cRZAutoRefCount<cITSUIThumbnailService> thumbnails(
        static_cast<cITSUIThumbnailService *>(GetUIServiceManager()->GetService3()));
    const uint64_t id = context->GetThumbnailId();
    return thumbnails->GetDefaultThumbnail(context.Get(), static_cast<uint32_t>(id), static_cast<uint32_t>(id >> 32), iid,
                                           out);
}
