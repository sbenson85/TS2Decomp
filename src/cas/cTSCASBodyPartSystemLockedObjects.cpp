// nTSCASCore::cTSCASBodyPartSystem: the meshes worn on a Sim's parts (cTSCASLockedObject). The kind-3 records of the modifier
// stack say which; each level of each part gets an object for each of them, which follows the part's mesh.
//   0xcf8960  UpdateLockedObjects
//   0xcfb180  MoveLockedObjects
//   0xcfc1f0  UpdateMaterialUsers
//   0xced350  GetCoatColor
#include "cas/cTSCASBodyPartSystem.h"

#include "cas/AgeBits.h"
#include "cas/SkinTextureLayers.h"
#include "cas/SubsetBindings.h"
#include "cas/cTSCASBodyPartSystemResources.h"
#include "cas/cTSMeshOverlayEntry.h"
#include "cas/cTSSimOutfitData.h" // OutfitPart
#include "misc/UtilitiesE.h"      // GetCachedQueriedObject

#include <algorithm>

namespace nTSCASCore {

namespace {

using nGZSceneGraph::cIShape;

constexpr int32_t kPartByGuid = 3;    // BodyPartEntry::mKind: an overlay by its family's GUID text
constexpr float kLeastWeight = 0.5f;  // an overlay is on above it
constexpr uint32_t kSecondPart = 1;   // the part id that accessories go on
constexpr uint32_t kAnyone = 0xff;    // for a query's ages or genders
constexpr int32_t kFirstFurLayer = 4; // the composite materials with a pet's fur (ClassifySubset)

// The subtype of a mesh that has the part's own composite materials on, as a pet's fur on what it wears.
constexpr uint32_t kSubtypeWithPartMaterials = 0xb;

const SkinKey *AsSkinKey(const uint8_t (&guid)[16]) { return reinterpret_cast<const SkinKey *>(guid); }
const cGZPersistResourceKey &AsKey(const uint8_t (&guid)[16]) { return reinterpret_cast<const cGZPersistResourceKey &>(guid); }

} // namespace

int32_t cTSCASBodyPartSystem::GetCoatColor()
{
    // Colour 4 is the plain coat's, that of the species' third default gene (DefaultGeneGuid).
    if (mUsesPlainCoat != 0) return 4;
    if (mAge == 0) return 0;
    const BodyPartEntry *const genes = FindNewestKind5();
    if (genes == nullptr) return 0;
    const TextureWearer wearer{kAnyone, kAnyone, AgeIndexBit(mAge), mCoatFlags};
    return static_cast<int32_t>(CoatColorOfGenes(genes->mItems, wearer, mCategoryMask));
}

void cTSCASBodyPartSystem::UpdateMaterialUsers(const PartMeshEntry &mesh, const cTSCASLockedObject &object, bool wearsThem)
{
    if (!object.mShape || object.Subtype() != kSubtypeWithPartMaterials) return;
    GetCachedQueriedObject(); // the material manager: not used here, only cached
    for (SubsetBindings bindings(object.mShape.Get()); !bindings.AtEnd(); bindings.Next()) {
        const char *const subset = bindings.Get().mName;
        uint8_t isFaceOrEye = 0;
        uint32_t group = 0;
        int32_t layer = 0;
        ClassifySubset(AgeMask(), subset, 0, &isFaceOrEye, &group, &layer);
        if (layer < kFirstFurLayer) continue;
        PartMaterial *const material = GetOrCreatePartMaterial(mesh.mKind, mesh.mKey, group, layer, object.MaterialOf(subset));
        PartMaterialUser user{mesh.mKind, mesh.mKey, mesh.mId, cRZString(subset), CasGuid{}};
        std::memcpy(&user.mGuid, &object.Family(), sizeof(user.mGuid));
        if (wearsThem) {
            material->mUsers.insert(user);
        } else {
            material->mUsers.erase(user);
        }
    }
}

void cTSCASBodyPartSystem::UpdateLockedObjects(uint32_t kind, uint32_t key)
{
    const int32_t coatColor = mAge != 0 ? GetCoatColor() : 0;
    for (const uint32_t id : mListC) {
        auto *const shape = static_cast<cIShape *>(GetPart(kind, key, id));
        if (shape == nullptr) continue;
        nGZSceneGraph::ShapeLodVector levels;
        shape->GetPartLods(&levels);
        for (const int32_t level : levels) {
            PartMeshEntry &mesh = *GetOrLoadPartMesh(kind, key, id, level);
            for (const auto &object : mesh.mLinks) {
                if (object) object->mEnabled = 0;
            }
            for (const BodyPartEntry &record : *mStack) {
                if (record.mKind == kPartByGuid && record.mWeight > kLeastWeight) {
                    WearOverlay(mesh, parts::GuidOf(record.Name()), coatColor);
                }
            }
            for (const auto &object : mesh.mLinks) {
                if (!object || !object->mShape || object->mEnabled != 0) continue;
                UpdateMaterialUsers(mesh, *object.Get(), false);
                object->mShape = nullptr;
            }
        }
    }
}

// The overlays of the family that suit the mesh, worn on it as one object: the one it had already, or a new one.
void cTSCASBodyPartSystem::WearOverlay(PartMeshEntry &mesh, const cGZPersistResourceKey &family, int32_t coatColor)
{
    const uint32_t age = PartKindBit(mesh.mKind);
    const uint32_t gender = PartSubKindCode(mesh.mKey);
    const uint32_t species = AgeIndexBit(mAge);
    SkinPtrVector found;
    parts::SkinCatalog()->FindType5(&found, static_cast<uint8_t>(age), static_cast<uint8_t>(gender), static_cast<uint8_t>(species),
                                    AsSkinKey(mGuids[0]), AsSkinKey(mGuids[1]), reinterpret_cast<const SkinKey *>(&family), 0, 0);

    // One for the part and a pet's ears comes before one for the part alone.
    const uint32_t ownParts = PartIdCategoryMask(mesh.mId) & mCategoryMask;
    const uint32_t partsWithEars = (PartIdCategoryMask(mesh.mId) | kEarParts) & mCategoryMask;
    MeshOverlayVector forPart, forPartWithEars;
    for (void *const each : found) {
        auto *const overlay = static_cast<cITSMeshOverlayEntry *>(each);
        if (overlay == nullptr) continue;
        const uint32_t overlayParts = overlay->GetSkinEntryBase()->GetParts();
        if (overlayParts == partsWithEars) {
            forPartWithEars.push_back(overlay);
        } else if (mAge == 0 || overlayParts == ownParts || (overlayParts == kPartAccessory && mesh.mId == kSecondPart)) {
            forPart.push_back(overlay);
        }
    }
    const bool withEars = !forPartWithEars.empty();
    const MeshOverlayVector &worn = withEars ? forPartWithEars : forPart;
    if (worn.empty()) return;

    const LockedObjectKey wornBy(age, gender, species, withEars ? partsWithEars : ownParts, mesh.mPartId, AsKey(mGuids[0]),
                                 AsKey(mGuids[1]), family);
    const auto known = std::find_if(mesh.mLinks.begin(), mesh.mLinks.end(),
                                    [&wornBy](const auto &object) { return object && object->WornBy() == wornBy; });
    if (known != mesh.mLinks.end()) {
        cTSCASLockedObject &object = *known->Get();
        const bool wasWorn = static_cast<bool>(object.mShape);
        object.WearCoatColor(&mLockedObjects, coatColor);
        object.mEnabled = 1;
        if (!wasWorn) UpdateMaterialUsers(mesh, object, true);
        return;
    }
    cRZAutoRefCount<cTSCASLockedObject> object;
    if (!mLockedObjects.CreateLockedObject(mesh, wornBy, worn, object.AsOut())) return;
    object->WearCoatColor(&mLockedObjects, coatColor);
    mesh.mLinks.push_back(object);
    UpdateMaterialUsers(mesh, *object.Get(), true);
}

void cTSCASBodyPartSystem::MoveLockedObjects(const PartMeshEntry *mesh, bool move, bool refresh)
{
    for (const auto &object : mesh->mLinks) {
        if (object && object->mEnabled != 0 && object->mShape) object->FollowPart(*mesh, move, refresh);
    }
}

} // namespace nTSCASCore
