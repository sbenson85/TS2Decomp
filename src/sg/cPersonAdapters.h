#pragma once
// The hook entry points of nTSSG::cPerson (src/hook/tables/cPerson.cpp): each of the game's bodies as a function that
// takes the pointer the game hands it and calls our member on the object. RVAs are 1.18.0.187.
//
// A body takes the face its slot is in, at cPerson's own offset (the game's vtordisp thunks in front of it have undone
// any displacement).
#include "sg/cAnimatableFaces.h"
#include "sg/cObjectTemplates.h"
#include "sg/cPerson.h"
#include "sg/cPersonInternals.h"

#include <cstdint>

namespace nTSSG {

struct cPersonAdapters {
    static cIObject *__cdecl Create(); // 0x28c6f0
    static void *__fastcall DeletingDestructor(void *object, void *, uint32_t flags); // 0x28abd0 (primary 0)

    // ---- the object ----
    static uint8_t __fastcall ReadFromStream(void *object, void *, ifaces::cIGZIStream *stream); // 0x28d010
    static uint8_t __fastcall WriteToStream(void *object, void *, ifaces::cIGZOStream *stream); // 0x28e590
    static void __fastcall SetupShadowAndLayers(void *object, void *, uint8_t wasUnloaded); // 0x28d9a0
    static void __fastcall PlayIdlePose(void *object, void *); // 0x28c300
    static void __fastcall PlayNeutralFacePose(void *object, void *); // 0x28c020
    static void __fastcall ReapplyOutfit(void *object, void *); // 0x28e4a0
    static bool __fastcall ChangeAge(void *object, void *, uint32_t code); // 0x28fd40
    static int32_t __fastcall RunChangeAge(void *object, void *, void *elem, const uint8_t *operands); // 0x28fd10
    static bool __fastcall RegenerateOutfit(void *object, void *); // 0x290ab0
    static void __fastcall SetUpSkeleton(void *object, void *, uint8_t wasUnloaded, float stretch); // 0x28ace0
    static void __fastcall EnableRootIKTarget(void *object, void *, nGZSceneDBAnim::cIChoreoQueue *queue); // 0x28cd90
    static void __fastcall AddCensorBoxes(void *object, void *); // 0x290380
    static void __fastcall FollowGroundLevel(void *object, void *); // 0x290f20
    static void __fastcall ShowOnlyCurrentLevel(void *object, void *); // 0x28f5b0
    static void __fastcall PostLevelViewed(void *object, void *); // 0x28f7b0
    static void __fastcall ShowInsideObjects(void *object, void *, bool all); // 0x28f290

    // ---- the persist face (+0xc) and cISpatialDataSource (+0x74) ----
    static bool __fastcall QueryInterface(void *persist, void *, uint32_t iid, void **out); // 0x28df70
    static void __fastcall Read(void *persist, void *, ifaces::cIGZPersistReader *reader); // 0x28dff0
    static cPersistTypeInfo *__fastcall GetTypeInfo(void *persist, void *, cPersistTypeInfo *out); // 0x290360
    static uint8_t __fastcall GetHeadGrip(void *spatial, void *, float *position); // 0x28fb00

    // ---- the aggregate (+0x388) ----
    static void __fastcall Detach(void *aggregate, void *); // 0x28d350
    static uint8_t __fastcall ObjectRemoved(void *aggregate, void *, uint32_t object); // 0x28d180
    static uint8_t __fastcall PlaceAndApply(void *face, void *, uint32_t unused); // 0x28d310
    static void __fastcall Activate(void *face, void *, uint32_t unused); // 0x28d290
    static uint8_t __fastcall RunPrimitive(void *face, void *, void *elem, void *node, int32_t *result); // 0x28d380

    // ---- cIObject (+0x390) ----
    static void __fastcall OnEvent(void *face, void *, uint32_t type, uint32_t arg1, void *data, cIGZUnknown *sender); // 0x28caf0
    static uint32_t __fastcall Accept(void *face, void *, nGZSceneGraph::cICompositionTreeTraversal *traversal); // 0x28fb80
    static uint32_t __fastcall AcceptReadOnly(void *face, void *, nGZSceneGraph::cICompositionTreeTraversal *traversal); // 0x28fc50
    static uint8_t __fastcall LoadModel(void *face, void *, const char *name, uint8_t reload); // 0x28aea0
    static void __fastcall Update(void *face, void *); // 0x28d3e0

    // ---- cIPerson (+0x3b4) ----
    static void __fastcall WearOverrideHair(void *face, void *, const cGZPersistResourceKey *family); // 0x28ee10
    static void __fastcall ClearOverrideHair(void *face, void *); // 0x28e230
    static void __fastcall UpdateFitness(void *face, void *); // 0x290cb0
    static void __fastcall ToggleFaceOverlay(void *face, void *, const cGZPersistResourceKey *guid, bool on); // 0x28e720
    static void __fastcall SaveOutfit(void *face, void *); // 0x28b9a0
    static void __fastcall DropKeptSkins(void *face, void *); // 0x28b950
    static void __fastcall PrepareForAge(void *face, void *, int32_t age); // 0x28bb20
    static void __fastcall PreloadOutfit(void *face, void *, uint32_t index); // 0x28dee0
    static void __fastcall ChangeOutfit(void *face, void *, uint32_t index, bool useSpecial, uint32_t specialId,
                                        int16_t parts, bool reset); // 0x28b160
    static void __fastcall ApplyMorphs(void *face, void *); // 0x28bf50
    static void __fastcall RestartQueue(void *face, void *); // 0x28be70
    static void __fastcall StartDynamics(void *face, void *); // 0x28e060
    static void __fastcall StopDynamics(void *face, void *); // 0x28f890
    static void __fastcall SetSelected(void *face, void *, bool selected); // 0x28f720
    static void __fastcall SetLevelView(void *face, void *, bool follow, bool wallsUp, bool wallsCutaway); // 0x28e450
    static void __fastcall SetInsideObjectOnlyOnSelectedSimLevel(void *face, void *, bool on); // 0x28e410
    static ifaces::cITSPerson *__fastcall GetSimPerson(void *face, void *); // 0x28fa60
    static bool __fastcall IsRendered(void *face, void *); // 0x28cdf0

    // ---- cPersonInternals.h ----
    static void **__fastcall MakeBinCatalogRef(void **holder); // 0x28a630
    static bool __fastcall FaceFilterIsKeyIncluded(person::cFaceFilter *filter, void *, const uint32_t *key); // 0x28cf20
    static void *__fastcall FaceFilterDeletingDestructor(person::cFaceFilter *filter, void *, uint32_t flags); // 0x28aba0
};

// The game's vtordisp thunks in cPerson's tables, `sub ecx, [ecx-4]; sub ecx, N; jmp body` (14 bytes): the body's
// `this` is the face less the vtordisp word stored just before it, less N. Each forwarder hands that pointer to our
// body's entry point with the same arguments. Our compiler makes these thunks for our own tables; only the game's tables
// reach the hooked ones.
namespace cPersonThunkAdapters {

template <uint32_t N, auto Body> struct VtordispThunk;
template <uint32_t N, class R, class... A, R(__fastcall *Body)(void *, void *, A...)> struct VtordispThunk<N, Body> {
    static R __fastcall Call(void *face, void *, A... args) { return Body(Adjusted(face, N), nullptr, args...); }

private:
    static void *Adjusted(void *face, uint32_t n)
    {
        char *at = static_cast<char *>(face);
        return at - *reinterpret_cast<const int32_t *>(at - 4) - n;
    }
};

using QueryInterface = VtordispThunk<0x384, &cPersonAdapters::QueryInterface>; // 0x28df5c
using Count = VtordispThunk<0x1e0, &animatable_faces::cAnimatableAdapters::Count>; // 0x28d14c (cIAnimatable 23)
using RequestAt = VtordispThunk<0x1e0, &animatable_faces::cAnimatableAdapters::RequestAt>; // 0x28ac7b (cIAnimatable 14)
using GetWorldTransform =
    VtordispThunk<0x314, &object_templates::cObjectTemplateAdapters::BoundedGetWorldTransform>; // 0x28cace
using GetLocalTransform =
    VtordispThunk<0x314, &object_templates::cObjectTemplateAdapters::TransformGetLocalTransform>; // 0x28fb62 (cIObject 53)
using RemoveExtension =
    VtordispThunk<0x314, &object_templates::cObjectTemplateAdapters::GraphRemoveExtension>; // 0x28e20b (cIObject 23)
using MakeIterator44 =
    VtordispThunk<0x314, &object_templates::cObjectTemplateAdapters::TreeMakeIterator44>; // 0x28afd6 (cIObject 44)

} // namespace cPersonThunkAdapters
} // namespace nTSSG
