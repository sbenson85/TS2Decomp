#pragma once
// cTSUIThumbnailFactoryCAS: the pictures of Create-a-Sim: clothes, hair, faces, make-up and jewellery, and the parts, coats
// and markings of pets, each worn by a Sim the factory dresses for it. RVAs are 1.18.0.187.
//
// What to draw is a picture description (cITSUIThumbnailFactoryCASContext) handed to RenderWithProperties. The Sim is made
// from an outfit of the factory's own, put together from the description with the help of the body part system, which also
// holds the Sim the player is working on: its state is changed on the way.
//
// The COM director makes the factory through Create (src/rz/COMDirectorData.cpp has the class id).
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/cITSUIThumbnailFactoryCASContext.h"
#include "ui/cTSUIThumbnailFactorySceneBased.h"

#include <cstddef>
#include <cstdint>

class cIGZString;

namespace nTSCASCore {
class cITSCASBodyPartSystem;
class cITSSimOutfitData;
} // namespace nTSCASCore

class cTSUIThumbnailFactoryCAS : public cTSUIThumbnailFactorySceneBased {
public:
    static constexpr uint32_t kVTable = 0xdf4eb0;        // the game's
    static constexpr uint32_t kFactoryVTable = 0xdf4f40; // and its cITSUIThumbnailFactory face's
    static constexpr uint32_t kClassId = 0x0c7ea87b;
    static const void *OwnVTable();
    static const void *OwnFactoryVTable();
    static cITSUIThumbnailFactory *__cdecl Create(); // 0x739616: the director's factory

    using cPicture = cITSUIThumbnailFactoryCASContext;

    cTSUIThumbnailFactoryCAS();                    // 0x73899a
    ~cTSUIThumbnailFactoryCAS() noexcept override; // 0x738b00; slot 7 the deleting destructor 0x738bdf

    // Slot 12: false (folded 0x1474b0): a key alone does not say what to draw.
    bool AddSubject(uint32_t instance, uint32_t resource) override;

    // ---- cITSUIThumbnailFactory (+0x10) ----
    bool Init() override;     // slot 4 (0x73993a): makes the outfit
    bool Shutdown() override; // slot 5 (0x73ab1b)
    // Slot 8 (0x738ef5): `properties` is the picture's description.
    bool RenderWithProperties(uint32_t loadFlags, cIGZUnknown *properties, uint32_t instance, uint32_t resource,
                              uint32_t iid, void **out) override;

    // 0x739b9d: dresses the outfit for the picture and hangs the Sim's model under `parent`. Nothing without both.
    void DressSim(nGZSceneGraph::cITransformNode *parent, cPicture *picture);
    // 0x73969f: the name of the viewer that frames the picture; false without a picture.
    bool GetViewerName(cPicture *picture, cIGZString *name);
    // 0x738c23: starts the animation `name` on the Sim's queue; false when there is no such animation or nothing to play
    // it on.
    bool PlayPose(const cIGZString *name, nGZSceneDBAnim::cIChoreoQueue *queue);

private:
    void LoadRoom();
    bool DrawPicture(cPicture *picture, uint32_t iid, void **out);
    bool TakePicture(cPicture *picture, nGZSceneGraph::cITransformNode *parent, uint32_t iid, void **out);
    void PoseSim(cPicture *picture, nGZSceneGraph::cITransformNode *parent);

    // DressSim's steps.
    struct Look;
    void SetSimKind(cPicture *picture);
    void ResetOutfit(cPicture *picture);
    void WearSubject(cPicture *picture, nTSCASCore::cITSCASBodyPartSystem *body, Look *look);
    void ClearBody(nTSCASCore::cITSCASBodyPartSystem *body);
    void WearHumanOutfit(cPicture *picture, Look *look);
    void WearPetOutfit(cPicture *picture, Look *look);
    void WearPetBodyOption(cPicture *picture);
    void SetHumanBody(cPicture *picture, nTSCASCore::cITSCASBodyPartSystem *body);
    void SetPetBody(cPicture *picture, nTSCASCore::cITSCASBodyPartSystem *body, const Look &look);
    void ShowOnPlainCoat(cPicture *picture, nTSCASCore::cITSCASBodyPartSystem *body);
    void SuitPetMeshOverlay(const cGZPersistResourceKey &family, nTSCASCore::cITSCASBodyPartSystem *body);

    bool mBodyCleared = false; // +0x70: the body part system was emptied for this picture
    cRZAutoRefCount<nGZSceneDBAnim::cIChoreoQueue> mSimQueue;        // +0x74: only while a picture is taken
    cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> mSimModel; // +0x78: the last picture's Sim
    cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> mRoom;     // +0x7c: the viewers and the lights
    cRZAutoRefCount<nTSCASCore::cITSSimOutfitData> mOutfit;          // +0x80: what the Sim wears
};
static_assert(sizeof(cTSUIThumbnailFactoryCAS) == 0x84, "cTSUIThumbnailFactoryCAS: 0x84 bytes");

namespace nTSCASCore {
// 0xb60780 (__cdecl): the families of the first ears and the first tail in the catalogue that fit `parts` (OutfitPart bits)
// of a pet of `species`, by PetBodyOption; the zero key where there is none.
__declspec(noinline) void __cdecl FindPetBodyOptions(uint32_t species, uint32_t parts, cGZPersistResourceKey *families);
} // namespace nTSCASCore
